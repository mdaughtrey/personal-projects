#!/usr/bin/python3
"""Bluetooth source selection and HTTP control service for PipeWire/BlueZ."""

import argparse
import json
import logging
import os
from pathlib import Path
import signal
import subprocess
import threading
import time
import tomllib
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlsplit

from gi.repository import Gio, GLib


LOG = logging.getLogger("bmux")
BLUEZ = "org.bluez"
DEVICE = "org.bluez.Device1"
PLAYER = "org.bluez.MediaPlayer1"
AUDIO_SOURCE = "0000110a-0000-1000-8000-00805f9b34fb"
AUDIO_SINK = "0000110b-0000-1000-8000-00805f9b34fb"
AUDIO_SERVICES = {
    f"0000{number:04x}-0000-1000-8000-00805f9b34fb"
    for number in (0x110A, 0x110B, 0x110C, 0x110D, 0x110E, 0x110F)
}
AGENT_XML = """<node>
  <interface name="org.bluez.Agent1">
    <method name="Release"/>
    <method name="RequestPinCode"><arg type="o" direction="in"/><arg type="s" direction="out"/></method>
    <method name="DisplayPinCode"><arg type="o" direction="in"/><arg type="s" direction="in"/></method>
    <method name="RequestPasskey"><arg type="o" direction="in"/><arg type="u" direction="out"/></method>
    <method name="DisplayPasskey"><arg type="o" direction="in"/><arg type="u" direction="in"/><arg type="q" direction="in"/></method>
    <method name="RequestConfirmation"><arg type="o" direction="in"/><arg type="u" direction="in"/></method>
    <method name="RequestAuthorization"><arg type="o" direction="in"/></method>
    <method name="AuthorizeService"><arg type="o" direction="in"/><arg type="s" direction="in"/></method>
    <method name="Cancel"/>
  </interface>
</node>"""


class ServiceError(Exception):
    def __init__(self, message, status=503):
        super().__init__(message)
        self.status = status


def command(*args):
    try:
        result = subprocess.run(args, text=True, capture_output=True, timeout=10)
    except (OSError, subprocess.TimeoutExpired) as exc:
        raise ServiceError(f"{args[0]} failed: {exc}") from exc
    if result.returncode:
        raise ServiceError(f"{args[0]} failed: {result.stderr.strip()}")
    return result.stdout


class BlueZ:
    def __init__(self, adapter):
        self.adapter = adapter
        self.bus = Gio.bus_get_sync(Gio.BusType.SYSTEM, None)

    def call(self, path, interface, method, parameters=None, reply=None):
        try:
            result = self.bus.call_sync(
                BLUEZ, path, interface, method, parameters,
                GLib.VariantType.new(reply) if reply else None,
                Gio.DBusCallFlags.NONE, 5000, None,
            )
        except GLib.Error as exc:
            raise ServiceError(f"BlueZ {method} failed: {exc.message}") from exc
        return result.unpack() if result else None

    def objects(self):
        return self.call(
            "/", "org.freedesktop.DBus.ObjectManager", "GetManagedObjects",
            reply="(a{oa{sa{sv}}})",
        )[0]

    def configure(self, name):
        path = f"/org/bluez/{self.adapter}"
        for prop, variant in (
            ("Powered", GLib.Variant("b", True)),
            ("Alias", GLib.Variant("s", name)),
            ("Pairable", GLib.Variant("b", True)),
            ("DiscoverableTimeout", GLib.Variant("u", 0)),
            ("Discoverable", GLib.Variant("b", True)),
        ):
            self.call(path, "org.freedesktop.DBus.Properties", "Set",
                      GLib.Variant("(ssv)", ("org.bluez.Adapter1", prop, variant)))

    def transport(self, objects, device_path, action):
        players = sorted(path for path, interfaces in objects.items()
                         if path.startswith(device_path + "/") and PLAYER in interfaces)
        if not players:
            raise ServiceError("The source does not expose an AVRCP player", 409)
        self.call(players[0], PLAYER, action)

    def trust(self, device_path):
        self.call(device_path, "org.freedesktop.DBus.Properties", "Set",
                  GLib.Variant("(ssv)", (DEVICE, "Trusted", GLib.Variant("b", True))))


class PairingAgent:
    path = "/org/bmux/agent"

    def __init__(self, bluez):
        self.bluez = bluez
        self.loop = GLib.MainLoop()
        self.registration = None
        self.thread = None

    def handle(self, _connection, _sender, _path, _interface, method, parameters, invocation):
        if method in ("RequestPinCode", "RequestPasskey"):
            invocation.return_dbus_error("org.bluez.Error.Rejected",
                                         "Interactive PIN/passkey entry is not supported")
        elif method == "AuthorizeService" and parameters.unpack()[1].lower() not in AUDIO_SERVICES:
            invocation.return_dbus_error("org.bluez.Error.Rejected", "Not an audio service")
        else:
            invocation.return_value(GLib.Variant("()", ()))

    def start(self):
        interface = Gio.DBusNodeInfo.new_for_xml(AGENT_XML).interfaces[0]
        self.registration = self.bluez.bus.register_object(
            self.path, interface, self.handle, None, None)
        if not self.registration:
            raise ServiceError("Could not register Bluetooth pairing agent")
        self.thread = threading.Thread(target=self.loop.run, daemon=True)
        self.thread.start()
        try:
            self.bluez.call("/org/bluez", "org.bluez.AgentManager1", "RegisterAgent",
                            GLib.Variant("(os)", (self.path, "NoInputNoOutput")))
            self.bluez.call("/org/bluez", "org.bluez.AgentManager1", "RequestDefaultAgent",
                            GLib.Variant("(o)", (self.path,)))
        except ServiceError:
            self.stop()
            raise

    def stop(self):
        if self.registration:
            self.bluez.bus.unregister_object(self.registration)
            self.registration = None
        self.loop.quit()
        if self.thread:
            self.thread.join(timeout=5)


class PipeWire:
    def __init__(self, sink):
        self.sink = sink
        self.process = None
        self.source = None

    def source_node(self, address):
        try:
            nodes = json.loads(command("pw-dump"))
        except json.JSONDecodeError as exc:
            raise ServiceError(f"Invalid pw-dump output: {exc}") from exc
        prefix = "bluez_input." + address.replace(":", "_").lower()
        for node in nodes:
            props = node.get("info", {}).get("props", {})
            name = props.get("node.name", "")
            if name.lower().startswith(prefix) and props.get("media.class") == "Audio/Source":
                return name
        return None

    def stop(self):
        if self.process is not None:
            if self.process.poll() is None:
                self.process.terminate()
                try:
                    self.process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    self.process.kill()
                    self.process.wait(timeout=5)
            self.process = None
            self.source = None

    def route(self, address):
        node = self.source_node(address)
        if not node:
            self.stop()
            return False
        if self.source == node and self.process and self.process.poll() is None:
            return True
        self.stop()
        args = ["pw-loopback", "--capture", node, "--name", "bmux-loopback"]
        if self.sink:
            args.extend(["--playback", self.sink])
        try:
            proc = subprocess.Popen(args, stdout=subprocess.DEVNULL)
            time.sleep(0.25)
            if proc.poll() is not None:
                raise ServiceError(f"pw-loopback exited with status {proc.returncode}; see journal")
        except OSError as exc:
            raise ServiceError(f"Could not start pw-loopback: {exc}") from exc
        self.process = proc
        self.source = node
        return True

    def volume(self, direction):
        sink = "@DEFAULT_AUDIO_SINK@"
        if self.sink:
            try:
                nodes = json.loads(command("pw-dump"))
            except json.JSONDecodeError as exc:
                raise ServiceError(f"Invalid pw-dump output: {exc}") from exc
            sink = next((str(node["id"]) for node in nodes
                         if node.get("info", {}).get("props", {}).get("node.name") == self.sink
                         and node.get("info", {}).get("props", {}).get("media.class") == "Audio/Sink"),
                        None)
            if sink is None:
                raise ServiceError(f"Audio output {self.sink} not found")
        command("wpctl", "set-volume", "-l", "1.0", sink,
                "5%+" if direction == "up" else "5%-")


class Controller:
    def __init__(self, bluez, audio, state_path, slots):
        self.bluez = bluez
        self.audio = audio
        self.state_path = state_path
        self.count = slots
        self.lock = threading.RLock()
        self.state = {"slots": {}, "active_slot_id": None, "last_seen": {}}
        if state_path.exists():
            with state_path.open(encoding="utf-8") as file:
                self.state = json.load(file)
        self.state.setdefault("last_seen", {})
        if (not isinstance(self.state.get("slots"), dict)
                or not all(str(i).isdigit() and 1 <= int(i) <= slots
                           for i in self.state["slots"])
                or self.state.get("active_slot_id") not in [None, *range(1, slots + 1)]):
            raise ValueError("Invalid or incompatible bmux state file")
        self.routed = False
        self.error = None
        self.connected = set()

    def save(self):
        self.state_path.parent.mkdir(parents=True, exist_ok=True)
        temp = self.state_path.with_suffix(".tmp")
        with temp.open("w", encoding="utf-8") as file:
            json.dump(self.state, file, indent=2)
            file.write("\n")
        os.replace(temp, self.state_path)

    @staticmethod
    def has_audio_transport(objects, device_path):
        return any(
            transport.get("Device") == device_path
            and str(transport.get("UUID", "")).lower() == AUDIO_SINK
            for interfaces in objects.values()
            if (transport := interfaces.get("org.bluez.MediaTransport1")) is not None
        )

    def refresh(self):
        objects = self.bluez.objects()
        devices = {}
        adapter_prefix = f"/org/bluez/{self.bluez.adapter}/"
        for path, interfaces in objects.items():
            device = interfaces.get(DEVICE)
            if not device or not path.startswith(adapter_prefix):
                continue
            address = device.get("Address")
            if address:
                devices[address] = (path, device)
        assigned = set(self.state["slots"].values())
        changed = False
        for address, (path, device) in sorted(devices.items()):
            if (not device.get("Paired")
                    or AUDIO_SOURCE not in [uuid.lower() for uuid in device.get("UUIDs", [])]):
                continue
            if address not in assigned:
                free = next((str(i) for i in range(1, self.count + 1)
                             if str(i) not in self.state["slots"]), None)
                if free is None:
                    continue
                self.state["slots"][free] = address
                assigned.add(address)
                changed = True
            if not device.get("Trusted"):
                self.bluez.trust(path)
        connected = {address for address in assigned
                     if devices.get(address, (None, {}))[1].get("Connected")}
        for address in connected.symmetric_difference(self.connected):
            self.state["last_seen"][address] = datetime.now(timezone.utc).isoformat()
            changed = True
        self.connected = connected
        if changed:
            self.save()
        return objects, devices

    def status(self):
        with self.lock:
            objects, devices = self.refresh()
            slots = []
            for number in range(1, self.count + 1):
                address = self.state["slots"].get(str(number))
                path, device = devices.get(address, (None, {}))
                player = bool(path and any(
                    p.startswith(path + "/") and PLAYER in interfaces
                    for p, interfaces in objects.items()
                ))
                audio_connected = bool(path and device.get("Connected")
                                       and self.has_audio_transport(objects, path))
                slots.append({
                    "slot_id": number,
                    "peer_name": device.get("Alias") or device.get("Name"),
                    "peer_address": address,
                    "paired": bool(device.get("Paired")),
                    "connected": bool(device.get("Connected")),
                    "audio_connected": audio_connected,
                    "last_seen": self.state["last_seen"].get(address),
                    "active": self.state["active_slot_id"] == number,
                    "transport_supported": player,
                })
            return {"sources": slots, "active_slot_id": self.state["active_slot_id"],
                    "routing": self.routed, "routing_error": self.error}

    def select(self, slot):
        with self.lock:
            if not 1 <= slot <= self.count:
                raise ServiceError("Source slot does not exist", 404)
            objects, devices = self.refresh()
            address = self.state["slots"].get(str(slot))
            path, device = devices.get(address, (None, {}))
            if not path or not device.get("Connected"):
                raise ServiceError("Source is not connected", 409)
            if not self.has_audio_transport(objects, path):
                raise ServiceError("Source has no connected Bluetooth audio profile", 409)
            self.state["active_slot_id"] = slot
            self.save()
            self.reconcile()
            if self.error:
                raise ServiceError(self.error)
            return self.status()

    def reconcile(self):
        with self.lock:
            try:
                _, devices = self.refresh()
                slot = self.state["active_slot_id"]
                address = self.state["slots"].get(str(slot)) if slot else None
                if address and devices.get(address, (None, {}))[1].get("Connected"):
                    self.routed = self.audio.route(address)
                else:
                    self.audio.stop()
                    self.routed = False
                self.error = None
            except (ServiceError, OSError) as exc:
                self.audio.stop()
                self.routed = False
                self.error = str(exc)
                LOG.warning("Audio reconciliation failed: %s", exc)

    def action(self, action):
        with self.lock:
            objects, devices = self.refresh()
            slot = self.state["active_slot_id"]
            address = self.state["slots"].get(str(slot)) if slot else None
            path, device = devices.get(address, (None, {}))
            if not path or not device.get("Connected"):
                raise ServiceError("No connected active source", 409)
            if action in ("up", "down"):
                self.audio.volume(action)
            else:
                self.bluez.transport(objects, path, {
                    "play": "Play", "pause": "Pause",
                    "next": "Next", "previous": "Previous",
                }[action])


def handler_for(controller):
    class Handler(BaseHTTPRequestHandler):
        def send_json(self, status, value):
            body = json.dumps(value).encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def handle_request(self):
            path = urlsplit(self.path).path
            if self.command == "GET" and path == "/api/v1/health":
                status = controller.status()
                self.send_json(200 if not status["routing_error"] else 503,
                               {"status": "ok" if not status["routing_error"] else "degraded",
                                "routing": status["routing"],
                                "routing_error": status["routing_error"]})
            elif self.command == "GET" and path == "/api/v1/sources":
                self.send_json(200, controller.status())
            elif self.command == "POST":
                parts = path.strip("/").split("/")
                if (len(parts) == 5 and parts[:3] == ["api", "v1", "sources"]
                        and parts[3].isdigit() and parts[4] == "select"):
                    self.send_json(200, controller.select(int(parts[3])))
                elif len(parts) == 4 and parts[:2] == ["api", "v1"] and (
                    (parts[2] == "transport" and parts[3] in
                     ("play", "pause", "next", "previous"))
                    or (parts[2] == "volume" and parts[3] in ("up", "down"))
                ):
                    controller.action(parts[3])
                    self.send_json(200, {"ok": True})
                else:
                    self.send_json(404, {"error": "Endpoint not found"})
            else:
                self.send_json(404, {"error": "Endpoint not found"})

        def dispatch(self):
            try:
                self.handle_request()
            except ServiceError as exc:
                self.send_json(exc.status, {"error": str(exc)})
            except (OSError, ValueError) as exc:
                LOG.exception("Request failed")
                self.send_json(500, {"error": str(exc)})

        do_GET = dispatch
        do_POST = dispatch

        def log_message(self, fmt, *args):
            LOG.info("%s - %s", self.address_string(), fmt % args)

    return Handler


def load_config(path):
    with path.open("rb") as file:
        config = tomllib.load(file)
    slots = config.get("slots", 4)
    port = config.get("port", 8765)
    if (type(slots) is not int or not 1 <= slots <= 4
            or type(port) is not int or not 1 <= port <= 65535):
        raise ValueError("slots must be 1-4 and port must be 1-65535")
    return config


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", type=Path,
                        default=Path.home() / ".config/bmux/config.toml")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    config = load_config(args.config)
    bluez = BlueZ(config.get("adapter", "hci0"))
    audio = PipeWire(config.get("sink", ""))
    controller = Controller(bluez, audio, Path.home() / ".local/state/bmux/state.json",
                            config.get("slots", 4))
    server = ThreadingHTTPServer((config.get("bind", "127.0.0.1"),
                                  config.get("port", 8765)), handler_for(controller))
    agent = PairingAgent(bluez)
    agent.start()
    bluez.configure(config.get("device_name", "MultiSpeaker_1"))
    stop = threading.Event()

    def monitor():
        while not stop.is_set():
            controller.reconcile()
            stop.wait(2)

    threading.Thread(target=monitor, daemon=True).start()

    def shutdown(_signum, _frame):
        threading.Thread(target=server.shutdown, daemon=True).start()

    signal.signal(signal.SIGTERM, shutdown)
    signal.signal(signal.SIGINT, shutdown)
    LOG.info("Listening on %s:%s", *server.server_address)
    try:
        server.serve_forever()
    finally:
        stop.set()
        server.server_close()
        with controller.lock:
            audio.stop()
        agent.stop()


if __name__ == "__main__":
    main()
