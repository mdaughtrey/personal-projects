## Project Overview
Build a Raspberry Pi Zero W Bluetooth audio hub that:
- accepts up to 4 simultaneously paired and connected Bluetooth source devices
- exposes one active source to the Pi audio output at a time
- lets users switch active source without disconnecting paired peers
- exposes control/status through a REST API
- includes a local client on this development machine to call the API

## Platform and Constraints
- Target hardware: Raspberry Pi Zero W
- Target host alias: `bmux` (SSH/SCP access)
- The currently connected `bmux` host is a Raspberry Pi 3 Model B; the Zero W
  requires a compatible external audio output
- Remote-first workflow: all source updates, config changes, builds, and runtime commands are executed on the Pi via SSH; files copied with SCP
- Repeatability goal: setup must be documented so this can be reproduced on any compatible Raspberry Pi

## Functional Requirements
1. Device identity
   - Bluetooth discoverable name supports `MultiSpeaker_1` through `MultiSpeaker_4` (configurable per deployment)

2. Source management
   - Maintain up to 4 Bluetooth audio source slots
   - Preserve pair/bond and connection info for each source
   - Keep inactive sources connected when feasible
   - Switch active source routing without requiring re-pairing

3. Playback and transport controls
   - Select active source
   - Play
   - Pause
   - Next track
   - Previous track
   - Volume up
   - Volume down

4. Status visibility
   - Show source slot list and active slot
   - Show peer name, device address, and connection state for each slot
   - Show last-seen timestamp and control capability flags if available

## Non-Functional Requirements
- Service should auto-start on boot
- API should recover from transient Bluetooth disconnects
- Switching should complete quickly and predictably
- Logs should be available for troubleshooting (systemd journal)
- API should be bound to local network scope only unless explicitly configured otherwise
- API authentication is not required for this deployment
- HTTPS/TLS termination is not required for this deployment

## Proposed High-Level Architecture
1. Bluetooth layer
   - BlueZ for pairing, trust, and A2DP source connections
   - D-Bus interaction for connection state and media control integration
   - Automatically accept nearby "Just Works" pairing requests; assigned
     audio sources are trusted for reconnection

2. Audio routing layer
   - PipeWire and WirePlumber, using SBC for Bluetooth audio
   - Logical mapping from active source slot -> output sink

3. Control service (REST server on Pi)
   - Implemented in Python
   - Maintains source registry/state
   - Handles source switching requests
   - Exposes transport and volume operations
   - Provides health and status endpoints

4. Local client (runs on this machine)
   - Implemented in Python
   - CLI or lightweight TUI
   - Calls Pi REST API for status and control actions

## REST API Draft (v1)
Base URL: `http://<pi-host>:<port>/api/v1`

Security posture for current scope:
- No authentication layer
- No HTTPS requirement (HTTP only on trusted/local network)

### Health
- `GET /health`
  - returns service health and bluetooth/audio subsystem summary

### Source listing and selection
- `GET /sources`
  - returns all source slots with metadata:
    - `slot_id` (1-4)
    - `peer_name`
    - `peer_address`
    - `connected` (bool)
    - `active` (bool)
    - `transport_supported` (bool)
- `POST /sources/{slot_id}/select`
  - sets active source to selected slot

### Transport controls (applies to active source unless slot specified)
- `POST /transport/play`
- `POST /transport/pause`
- `POST /transport/next`
- `POST /transport/previous`

### Volume controls
- `POST /volume/up`
- `POST /volume/down`
- optional future endpoint:
  - `POST /volume/set` with absolute target percentage

## State Model
- `configured_slots`: max allowed source slots (default 4)
- `slots[]`: per-slot metadata and runtime state
- `active_slot_id`: currently routed slot
- `device_name`: chosen Bluetooth advertised name
- `backend`: selected audio routing backend

Persist minimal config (device name, max slots, service port, backend) in a config file.

## Deployment and Operations
1. Install required system packages on Pi
2. Copy project files via SCP
3. Install/start systemd unit(s):
   - Bluetooth control service
   - REST API service
4. Validate:
   - Pi advertises configured `MultiSpeaker_*` name
   - 4 peers can pair/connect
   - source switch works without bond loss
   - transport controls work for active source
   - local client can read status and send commands

## Package and Dependency Inventory (to maintain)
Maintain an explicit install list in this document (and later as executable setup script).

### System packages (expected baseline)
- `bluez`
- `pipewire`
- `pipewire-bin`
- `wireplumber`
- `libspa-0.2-bluetooth`
- `python3`
- `python3-gi`
- `curl` for API verification (optional)

The server requires Python 3.11 or newer. See [README.md](./README.md) for
installation steps and current hardware limitations.

## Deliverables
- Pi-side Bluetooth/audio control service
- Pi-side REST API service
- Local control client for this machine
- systemd service definitions
- reproducible setup/install guide and package list

## Acceptance Criteria
- Pi can be discovered as configured `MultiSpeaker_*` name
- 4 Bluetooth peers can remain paired and reconnect reliably
- Active source can be switched through API without manual re-pair
- API returns peer metadata and connection status for each slot
- API control commands (play/pause/next/previous/volume up/down) function on active source
- Project can be recreated on a fresh Pi using documented package/setup steps

## Implementation Status
- The Python API and client are installed on `bmux`; a Pixel has paired and
  played audible audio through the Pi's headphone output.
- Both a Pixel and a Mac paired, but attempts to establish both classic audio
  connections at once failed. Four connected sources and switching without
  disconnecting remain unverified and are not yet acceptance-complete.
- An administrative Bluetooth link-role switch failed with an I/O error; the
  Pi also logged Bluetooth UART frame-reassembly errors. Further investigation
  is needed before attributing the connection failure to a specific cause.
- `connected` reports a general Bluetooth connection; `audio_connected` reports
  whether BlueZ has an A2DP audio transport for that source.