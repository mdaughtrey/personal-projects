import json
import tempfile
import threading
import unittest
from pathlib import Path
from urllib.error import HTTPError
from urllib.request import Request, urlopen
from http.server import ThreadingHTTPServer

from gi.repository import GLib

from bmux_server import AUDIO_SINK, AUDIO_SOURCE, Controller, PairingAgent, ServiceError, handler_for


ADDRESS = "00:11:22:33:44:55"
DEVICE_PATH = "/org/bluez/hci0/dev_00_11_22_33_44_55"


class FakeBlueZ:
    adapter = "hci0"

    def __init__(self):
        self.connected = True
        self.calls = []
        self.trusted = True
        self.trust_calls = []

    def objects(self):
        return {
            DEVICE_PATH: {"org.bluez.Device1": {
                "Address": ADDRESS, "Name": "Phone", "Paired": True,
                "Connected": self.connected, "Trusted": self.trusted, "UUIDs": [AUDIO_SOURCE],
            }},
            DEVICE_PATH + "/player0": {"org.bluez.MediaPlayer1": {}},
            DEVICE_PATH + "/fd0": {"org.bluez.MediaTransport1": {
                "Device": DEVICE_PATH, "UUID": AUDIO_SINK,
            }},
        }

    def transport(self, objects, device_path, action):
        self.calls.append((device_path, action))

    def trust(self, device_path):
        self.trust_calls.append(device_path)
        self.trusted = True


class FakeAudio:
    def __init__(self):
        self.routed = None
        self.commands = []
        self.available = True

    def route(self, address):
        self.routed = address if self.available else None
        return self.available

    def stop(self):
        self.routed = None

    def volume(self, direction):
        self.commands.append(direction)


class ControllerTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.bluez = FakeBlueZ()
        self.audio = FakeAudio()
        self.state = Path(self.temp.name) / "state.json"
        self.control = Controller(self.bluez, self.audio, self.state, 4)

    def test_select_disconnect_reconnect_and_persist(self):
        self.bluez.trusted = False
        status = self.control.status()
        self.assertEqual(self.bluez.trust_calls, [DEVICE_PATH])
        self.assertEqual(len(status["sources"]), 4)
        self.assertEqual(status["sources"][0]["peer_name"], "Phone")
        self.assertTrue(status["sources"][0]["audio_connected"])
        self.assertIsNotNone(status["sources"][0]["last_seen"])
        self.control.select(1)
        self.assertEqual(self.audio.routed, ADDRESS)
        self.bluez.connected = False
        self.control.reconcile()
        self.assertIsNone(self.audio.routed)
        status = self.control.status()
        self.assertEqual(status["active_slot_id"], 1)
        self.assertFalse(status["sources"][0]["audio_connected"])
        self.bluez.connected = True
        self.control.reconcile()
        self.assertEqual(self.audio.routed, ADDRESS)
        restored = Controller(self.bluez, self.audio, self.state, 4)
        self.assertEqual(restored.status()["active_slot_id"], 1)

    def test_selection_and_transport_errors(self):
        with self.assertRaises(ServiceError) as error:
            self.control.select(5)
        self.assertEqual(error.exception.status, 404)
        with self.assertRaises(ServiceError) as error:
            self.control.action("play")
        self.assertEqual(error.exception.status, 409)
        self.audio.available = False
        status = self.control.select(1)
        self.assertFalse(status["routing"])
        self.control.action("next")
        self.control.action("up")
        self.assertEqual(self.bluez.calls, [(DEVICE_PATH, "Next")])
        self.assertEqual(self.audio.commands, ["up"])

    def test_generic_bluetooth_connection_is_not_an_audio_source(self):
        original = self.bluez.objects

        def objects():
            return {path: interfaces for path, interfaces in original().items()
                    if "org.bluez.MediaTransport1" not in interfaces}

        self.bluez.objects = objects
        status = self.control.status()
        self.assertTrue(status["sources"][0]["connected"])
        self.assertFalse(status["sources"][0]["audio_connected"])
        with self.assertRaises(ServiceError) as error:
            self.control.select(1)
        self.assertEqual(error.exception.status, 409)
        self.assertIsNone(self.control.state["active_slot_id"])

    def test_switch_keeps_both_sources_connected(self):
        second = "11:22:33:44:55:66"
        original = self.bluez.objects

        def objects():
            return {**original(), "/org/bluez/hci0/dev_11_22_33_44_55_66": {
                "org.bluez.Device1": {"Address": second, "Name": "Second",
                                      "Paired": True, "Connected": True, "Trusted": True,
                                      "UUIDs": [AUDIO_SOURCE]},
            }, "/org/bluez/hci0/dev_11_22_33_44_55_66/fd0": {
                "org.bluez.MediaTransport1": {
                    "Device": "/org/bluez/hci0/dev_11_22_33_44_55_66",
                    "UUID": AUDIO_SINK,
                },
            }}

        self.bluez.objects = objects
        self.control.select(1)
        status = self.control.select(2)
        self.assertEqual(self.audio.routed, second)
        self.assertTrue(status["sources"][0]["connected"])
        self.assertTrue(status["sources"][1]["connected"])
        self.assertEqual(status["active_slot_id"], 2)

    def test_http_endpoints(self):
        server = ThreadingHTTPServer(("127.0.0.1", 0), handler_for(self.control))
        thread = threading.Thread(target=server.serve_forever)
        thread.start()
        self.addCleanup(thread.join)
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        url = f"http://127.0.0.1:{server.server_port}/api/v1"
        with urlopen(url + "/sources") as response:
            self.assertEqual(json.load(response)["sources"][0]["peer_address"], ADDRESS)
        request = Request(url + "/sources/1/select", method="POST")
        with urlopen(request) as response:
            self.assertTrue(json.load(response)["routing"])
        request = Request(url + "/transport/pause", method="POST")
        with urlopen(request) as response:
            self.assertTrue(json.load(response)["ok"])
        with self.assertRaises(HTTPError) as error:
            urlopen(Request(url + "/sources/4/select", method="POST"))
        self.assertEqual(error.exception.code, 409)
        with self.assertRaises(HTTPError) as error:
            urlopen(url + "/missing")
        self.assertEqual(error.exception.code, 404)


class PairingAgentTest(unittest.TestCase):
    def test_auto_pair_but_reject_non_audio_services_and_interactive_pin(self):
        class Invocation:
            def __init__(self):
                self.error = None
                self.value = None

            def return_dbus_error(self, name, message):
                self.error = (name, message)

            def return_value(self, value):
                self.value = value

        agent = PairingAgent(None)
        for method, parameters, rejected in (
            ("RequestAuthorization", GLib.Variant("(o)", (DEVICE_PATH,)), False),
            ("RequestConfirmation", GLib.Variant("(ou)", (DEVICE_PATH, 123456)), False),
            ("AuthorizeService", GLib.Variant("(os)", (DEVICE_PATH, AUDIO_SOURCE)), False),
            ("AuthorizeService", GLib.Variant("(os)", (DEVICE_PATH, "unknown")), True),
            ("RequestPinCode", GLib.Variant("(o)", (DEVICE_PATH,)), True),
        ):
            with self.subTest(method=method, rejected=rejected):
                invocation = Invocation()
                agent.handle(None, None, None, None, method, parameters, invocation)
                self.assertEqual(invocation.error is not None, rejected)
                self.assertEqual(invocation.value is not None, not rejected)


if __name__ == "__main__":
    unittest.main()
