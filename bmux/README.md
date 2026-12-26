# bmux

Python REST service and client for selecting a Bluetooth audio source on a
Raspberry Pi. BlueZ handles Bluetooth and AVRCP; PipeWire and WirePlumber
provide audio. Up to four paired A2DP source devices receive persistent slots.
Selection creates a PipeWire loopback for the selected source without asking
BlueZ to disconnect the others. When a selected source reconnects, routing is
retried automatically.

The Bluetooth controller, firmware, radio bandwidth, phones and audio stack must
all support concurrent connections. Four simultaneous A2DP sources have not
yet been verified on the target hardware. A Pi Zero W needs a supported
external audio output; it has no built-in headphone jack. The `bmux` host
inspected during development is a Raspberry Pi 3 Model B with headphone and
HDMI outputs, not a Zero W.

On this host, testing with a Pixel and a Mac showed both could pair, and each
could connect its audio profile separately. With one classic audio link active,
connecting the other's audio profile failed with `br-connection-create-socket`.
An administrative request to switch the Pixel link to the central role failed
with an I/O error, and the kernel logged Bluetooth UART frame-reassembly
errors. The cause and support for simultaneous audio links remain unverified. A generic
Bluetooth connection (including LE/GATT) is not necessarily an A2DP audio
connection; `/sources` reports these separately as `connected` and
`audio_connected`. The four-source, no-disconnect acceptance criterion is not
yet met.

## Requirements

On Raspberry Pi OS / Debian, install these system packages:

```sh
sudo -A apt-get update
sudo -A apt-get install bluez pipewire pipewire-bin wireplumber \
  libspa-0.2-bluetooth python3 python3-gi
```

The server requires Python 3.11 or newer for `tomllib` and uses the
distribution's PyGObject package (`/usr/bin/python3`). The client requires
Python 3 and only its standard library. `curl` is optional for API checks.
Versions and audio-device support may differ between Pi OS releases; the
WirePlumber configuration supplied here targets WirePlumber 0.5.

## Install on the Pi

The commands below assume the SSH alias is `bmux`, the remote user is the
intended audio user, and the project is in the current local directory.
Choose an unused directory or adjust the systemd unit if installing elsewhere.

```sh
ssh bmux 'mkdir -p ~/dev/bmux'
scp bmux_server.py bmux_client.py bmux.example.toml bmux.service \
  51-bmux.conf test_bmux.py bmux:dev/bmux/
ssh -t bmux 'bash -l'
```

On the Pi, configure the service. Set `bind` to the Pi's address on the trusted
LAN (find it with `hostname -I`). The shipped example binds only to localhost.
Set `device_name` to the desired name, such as `MultiSpeaker_1` through
`MultiSpeaker_4`; `slots` can be 1 through 4. Set `sink` to a PipeWire sink
node name from `pw-dump` to override the default output. Use a reserved or
static LAN address, or update the configuration if the address changes.

```sh
mkdir -p ~/.config/bmux ~/.config/systemd/user \
  ~/.config/wireplumber/wireplumber.conf.d
cp ~/dev/bmux/bmux.example.toml ~/.config/bmux/config.toml
# Edit ~/.config/bmux/config.toml, particularly bind.
cp ~/dev/bmux/bmux.service ~/.config/systemd/user/bmux.service
cp ~/dev/bmux/51-bmux.conf ~/.config/wireplumber/wireplumber.conf.d/51-bmux.conf
loginctl enable-linger "$(id -un)"
systemctl --user daemon-reload
systemctl --user restart wireplumber
systemctl --user enable --now bmux.service
systemctl --user status bmux.service
```

If enabling linger requires administrator approval, run
`sudo -A loginctl enable-linger <user>`. Restarting WirePlumber interrupts
existing audio. The WirePlumber configuration changes Bluetooth source
handling for this entire user session and disables Bluetooth seat monitoring
for headless operation; do not install it for an account whose audio setup
must remain unchanged. It limits Bluetooth audio to the A2DP sink role and
the mandatory SBC codec for compatibility. The service sets the adapter's
alias, power, pairability, and discoverability
at startup. It registers a BlueZ `NoInputNoOutput` pairing agent that
automatically accepts pairing and confirmation requests; legacy devices that
require a PIN or passkey are not supported. Service authorization is limited
to Bluetooth audio and AVRCP. Paired audio sources assigned to slots are also
trusted for reconnection. The service does not undo adapter settings or trust
when stopped.

There is **no authentication or TLS**. Anyone who can reach the configured
address and port can control playback and see Bluetooth peer information;
restrict access using network isolation or firewall rules. Binding to a LAN
address alone does not prevent access from other routed networks. The adapter
is discoverable and automatically accepts pairing from nearby devices; use
this only where that behavior is acceptable.

## Pairing and operation

Choose the configured speaker name on each phone and accept any prompts on the
phone. The server supplies the pairing agent. Repeat for other sources. Do not
remove existing pairings just to switch sources. Sources are assigned to
available slots and trusted for reconnection when
BlueZ reports them as paired A2DP sources. Existing assignments are stored in
`~/.local/state/bmux/state.json`; backing up this file preserves slot numbers.
To change assignments, stop `bmux.service`, edit the state file carefully, and
restart the service. Do not assign the same address to multiple slots.

On the local machine:

```sh
python3 bmux_client.py sources
python3 bmux_client.py select 1
python3 bmux_client.py play
python3 bmux_client.py pause
python3 bmux_client.py next
python3 bmux_client.py previous
python3 bmux_client.py up
python3 bmux_client.py down
python3 bmux_client.py health
```

The default server URL is `http://bmux:8765`; override it with `--url
http://<address>:8765` if the SSH alias is not also a resolvable host name.
Volume changes apply to the selected output sink in 5% steps. Play, pause,
next and previous require an AVRCP player exposed by the source. Selection requires a
connected A2DP audio profile; a generic Bluetooth connection alone is not
sufficient. Selection may succeed with `routing: false` until
the phone starts an A2DP stream and PipeWire exposes its input node. `routing:
true` means the loopback process is running, not that audible output has been
independently verified.

## API

All paths start with `/api/v1` and responses are JSON:

| Method | Path | Purpose |
| --- | --- | --- |
| GET | `/health` | Service and routing status |
| GET | `/sources` | Slots, active slot, Bluetooth/A2DP connection and routing status |
| POST | `/sources/{slot}/select` | Select a connected slot |
| POST | `/transport/{play,pause,next,previous}` | Control the active source |
| POST | `/volume/{up,down}` | Adjust output volume |

`last_seen` records the most recent observed connection or disconnection in
UTC, not a continuously updated presence timestamp. Errors are returned as
`{"error": "..."}`; unavailable sources or unsupported player controls
return 409. BlueZ, PipeWire and other backend failures return 503. Check logs
with `journalctl --user -u bmux.service -b` or `systemctl --user status
bmux.service`. Depending on journal permissions, an administrator may need to
inspect the system journal.

## Testing

Run the isolated tests on the Pi:

```sh
cd ~/dev/bmux
python3 -m unittest -v test_bmux
```

Then test with real phones and speakers: pair and connect four sources, verify
each is listed, start audio on each, switch among them, confirm that only the
selected source is audible and that the others remain connected, exercise
every supported transport and volume command, and test reconnect and reboot.
The isolated tests do not establish radio capacity or prove audible output.
