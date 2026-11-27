# ParkLink Tools

Python side of the ParkLink demo: a **device simulator**, an **MQTT broker**, and the
**bridge** that turns raw device messages into the one normalized JSON format Unreal reads.

```
simulator --MQTT parklink/raw/<type>/<id>--> broker (:1883) --> bridge --WebSocket/REST (:8765)--> Unreal / test page
```

All settings (ports, device counts, rates, alarm thresholds, demo clock) live in
[`config.yaml`](config.yaml). Every tool takes `--config <file>` to use another one.

---

## 1. One-time setup

Needs Python 3.12+ (tested on 3.15). From the `Tools` folder:

```powershell
python -m venv .venv
```
```powershell
.venv\Scripts\Activate.ps1
```
```powershell
pip install -r requirements.txt
```

### MQTT broker: Mosquitto (recommended)

```powershell
winget install EclipseFoundation.Mosquitto
```

The installer adds a Windows service that listens on `localhost:1883`. Default settings work.
If the service is not running: `net start mosquitto` (admin terminal), or run it in a console:
`& "C:\Program Files\mosquitto\mosquitto.exe" -v`.

> If Unreal runs on another PC, Mosquitto 2.x only accepts local clients by default. Only the
> bridge talks to MQTT, so this normally does not matter.

### No Mosquitto? Use the built-in fallback broker

```powershell
python -m broker
```

Pure-Python broker (amqtt) on the same port. Fine for development and as a backup on demo day.

---

## 2. Run (3 terminals, all from `Tools` with the venv active)

```powershell
python -m broker        # skip if the Mosquitto service is running
```
```powershell
python -m bridge
```
```powershell
python -m simulator
```

Then open **http://localhost:8765/** — the live test page (bays per floor, alarms, raw JSON events).
Start order does not matter: everything reconnects, and device state is sent as MQTT *retained*
messages, so a bridge started late still gets the full picture.

### Simulator keys (live demo control)

Press in the simulator window:

| Key | Action |
|-----|--------|
| `c` | a car arrives: LPR reads plate at `GF-LPR-IN`, `GF-GATE-IN` opens, car parks a few seconds later |
| `l` | a random car leaves (bay frees, then `GF-LPR-OUT` + `GF-GATE-OUT`) |
| `o` | CO spike on a random sensor → `co_high` alarm (holds ~45 s, then decays) |
| `p` | panic button pressed → `panic` alarm (auto-releases after 60 s) |
| `v` | force an overstay on a random parked car → `overstay` alarm |
| `r` | reset: all CO back to normal, panic buttons released |
| `s` / `h` / `q` | status / help / quit |

Background traffic keeps running on its own: cars arrive and leave so occupancy stays near
`target_occupancy`. Two seeded cars hit the 3 h overstay limit 1–3 minutes after start.

### Demo clock

`clock.speed` (default `10`) speeds up parking time for both simulator and bridge:
1 real minute = 10 simulated minutes, so the 3 h overstay rule fires after 18 real minutes.
Real hardware: set it to `1`.

---

## 3. Bridge API

Base URL `http://localhost:8765` (interactive docs at `/docs`).

### WebSocket `ws://localhost:8765/ws`

1. On connect you get **one snapshot**:
   ```json
   { "event": "snapshot", "devices": [ ...all devices... ], "alarms": [ ...active alarms... ], "timestamp": "..." }
   ```
2. Then live messages, one per change. Every message is the normalized format plus `event`:
   ```json
   {
     "deviceId": "B1-BAY-045", "type": "parking_bay", "zone": "B1-ZoneC", "floor": "B1",
     "status": "occupied", "value": { "plate": "LEA-1234", "since": "2026-11-28T10:12:00Z" },
     "timestamp": "2026-11-28T10:12:03Z", "event": "update"
   }
   ```
   - `"event": "alarm"` adds `"reason"` (`co_high` | `panic` | `overstay`) and a human `"message"`.
   - `"event": "alarm_cleared"` is sent when the alarm condition ends (use it to stop VFX).
3. Send the text `snapshot` any time to get a fresh snapshot (e.g. after a level reload).

Heartbeats with no change are **not** broadcast, so the stream stays small.

### Device types and values

| type | status | value |
|------|--------|-------|
| `parking_bay` | `free` / `occupied` | `plate`, `since` |
| `co_sensor` | `ok` / `warning` / `alarm` | `ppm`, `unit` |
| `panic_button` | `ok` / `alarm` | `pressed` |
| `cctv` | `online` / `offline` | `rtspUrl`, `hlsUrl`, `webrtcUrl` |
| `barrier_gate` | `online` / `offline` | `state` (`open`/`closed`), `lastPlate` |
| `lpr_camera` | `online` / `offline` | `plate`, `direction` (`in`/`out`), `confidence`, `readAt`, `gateId` |

### Device IDs (match the actor IDs in the Unreal level)

| Devices | IDs |
|---------|-----|
| Bays (60 per floor) | `B1-BAY-001` … `B1-BAY-060`, `GF-BAY-001` … `GF-BAY-060` (15 per zone, `ZoneA`–`ZoneD`) |
| CO sensors | `B1-CO-001` … `B1-CO-004`, `GF-CO-001` … `GF-CO-002` |
| CCTV | `B1-CAM-001` … `004`, `GF-CAM-001` … `004` |
| Panic buttons | `B1-PANIC-001`, `GF-PANIC-001` |
| Gates / LPR | `GF-GATE-IN`, `GF-GATE-OUT`, `GF-LPR-IN`, `GF-LPR-OUT` |

### REST

| Endpoint | Returns |
|----------|---------|
| `GET /devices` | all devices; filter with `?type=parking_bay&floor=B1` |
| `GET /devices/{id}` | one device (404 if unknown) |
| `GET /history?deviceId=&from=&to=&event=&limit=` | logged changes/alarms, oldest first (`from`/`to` ISO-8601, `limit` default 1000) |
| `GET /alarms` | active alarms |
| `GET /summary` | free / occupied per floor + totals |
| `GET /find?plate=LEA-1234` | the bay a plate is parked in (404 if not parked) — for *Find My Car* |
| `GET /health` | bridge status, MQTT connection, client count |

History is stored in SQLite at `bridge/parklink_history.db` (git-ignored). Delete it to start fresh.

---

## 4. Adding real hardware

Raw device payloads are vendor-specific; the bridge converts them in
[`bridge/adapters.py`](bridge/adapters.py). New hardware = publish to
`parklink/raw/<type>/<deviceId>` and add/adjust one adapter function. Unreal does not change.

## Layout

```
Tools/
  config.yaml          shared settings
  common/              config loader, time helpers
  simulator/           fake devices (world.py = car park model, __main__.py = loop + keys)
  bridge/              FastAPI app, adapters, alarm rules, SQLite history, test_client.html
  broker/              fallback MQTT broker (amqtt)
  mediamtx/            (Day 3) fake RTSP CCTV stream
```
