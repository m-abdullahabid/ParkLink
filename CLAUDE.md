# ParkLink — Project Brief for Claude Code

## What this is
ParkLink is a **live digital twin for shopping-mall parking**. It is a bridge between real
parking hardware (bay sensors, LPR cameras, CCTV, CO/smoke sensors, barrier gates, EV chargers)
and a 3D visualization in **Unreal Engine 5.8**. Every sensor is an interactable actor in the
level that shows live data.

**Current goal:** build an **investor demo in 3 days**. No real hardware is used: everything is
driven by a **Python device simulator**. Real hardware can replace the simulator later without
changing Unreal.

Developer: Abdullah, senior UE gameplay developer (C++ + Blueprints). Keep explanations simple.

---

## Architecture

```
[Simulator / real hardware] --MQTT--> [Bridge server] --WebSocket/REST--> [Unreal client]
                                         |  normalize to one JSON format
                                         |  alarm rules
                                         |  SQLite history
[Looping parking video] --> MediaMTX (fake RTSP camera) --> HLS/WebRTC --> Unreal Media Texture
```

Key rule: **Unreal only ever reads the normalized JSON format.** New hardware = new adapter in
the bridge, never changes in Unreal.

### Normalized device message (single source of truth)
```json
{
  "deviceId": "B1-BAY-045",
  "type": "parking_bay",
  "zone": "B1-ZoneC",
  "status": "occupied",
  "value": { "plate": "LEA-1234", "since": "2026-11-28T10:12:00Z" },
  "timestamp": "2026-11-28T10:12:03Z"
}
```
- `type`: `parking_bay` | `lpr_camera` | `cctv` | `co_sensor` | `panic_button` | `barrier_gate`
- `status`: `free` | `occupied` (bays), `ok` | `warning` | `alarm` (sensors), `online` | `offline`
- Alarm events use the same shape with `"event": "alarm"` and a `"reason"` field
  (`co_high`, `panic`, `overstay`).

### Device ID convention
`<Floor>-<TYPE>-<NNN>` e.g. `B1-BAY-001`, `B1-CO-002`, `B1-CAM-001`, `GF-GATE-IN`.
The Unreal level uses the **same IDs** so each message maps to one actor.

### Ports / topics (defaults, put in a config file)
- MQTT broker (Mosquitto): `localhost:1883`
- MQTT topics: `parklink/raw/<type>/<deviceId>`
- Bridge WebSocket: `ws://localhost:8765/ws`
- Bridge REST: `http://localhost:8765` → `GET /devices`, `GET /devices/{id}`, `GET /history?deviceId=&from=&to=`
- MediaMTX: RTSP `:8554`, HLS `:8888`, WebRTC `:8889`

---

## Repo layout (target)
```
ParkLink/                      <- git root (github.com/m-abdullahabid/ParkLink)
  CLAUDE.md
  .gitignore                   <- TODO: standard UE gitignore (see below)
  Tools/
    simulator/                 <- Python: fake devices publishing to MQTT
    bridge/                    <- Python FastAPI: MQTT in -> normalized JSON -> WebSocket/REST
    mediamtx/                  <- config + sample video for fake CCTV
    requirements.txt
    README.md                  <- how to run everything
  ParkLink_Demo/               <- UE 5.8 C++ project
    Source/ParkLink_Demo/
      ParkLink/                <- ALL our C++ goes here (keep separate from template code)
    Content/ParkLink/          <- ALL our assets go here
```

## Environment
- Windows, UE **5.8** (C++ project created from the Third Person template).
- Project currently lives under **OneDrive** — may move to `C:\Projects\ParkLink`. Never rely on absolute paths.
- Python 3.12+ for Tools.
- Template variant code (`Variant_Combat`, `Variant_Platforming`, `Variant_SideScrolling`) is not used by the demo. Leave it alone unless asked to remove it.

## Immediate TODOs
1. Add a UE `.gitignore` at repo root. Ignore: `Binaries/`, `Intermediate/`, `DerivedDataCache/`,
   `Saved/`, `.vs/`, `*.sln`, `*.slnx`, `*.VC.db`, `*.opensdf`, `*.sdf`, `*.suo`, `__pycache__/`,
   `.venv/`, `*.db` (SQLite history). Keep `Source/`, `Config/`, `Content/`, `*.uproject`.
2. Do **not** commit until `.gitignore` is in place (Intermediate is ~2.7 GB).

---

## 3-day demo plan

### Day 1 — Data backbone (Tools/)
- Mosquitto install notes in Tools/README.md.
- **Simulator** (`Tools/simulator/`):
  - 120 bays across 2 floors (B1, GF), cars arrive/leave with fake Pakistani-style plates (e.g. `LEA-1234`, `LHR-5678`).
  - LPR events at entry/exit gates, CO sensors with normal drift + occasional spikes, panic button.
  - **Keyboard triggers** for live demo control: `c` spawn car, `o` CO spike, `p` panic, `r` reset, `q` quit.
  - Config file for counts, rates, broker address.
- **Bridge** (`Tools/bridge/`, FastAPI + paho-mqtt + asyncio):
  - Subscribe to `parklink/raw/#`, normalize to the JSON above, keep live state in memory.
  - Log every change to SQLite. Broadcast to all WebSocket clients.
  - On new WebSocket connect: send a full **snapshot** of all devices first, then live updates.
  - REST endpoints listed above. Rules: CO above threshold, car parked > 3h (use a sped-up clock option for demo).
- **Done when:** a browser WebSocket test page (`Tools/bridge/test_client.html`) shows live JSON events.

### Day 2 — Unreal scene + live link
- Add `WebSockets`, `Json`, `JsonUtilities` to `ParkLink_Demo.Build.cs`.
- `UParkLinkSubsystem` (GameInstanceSubsystem, C++): connects to the bridge, auto-reconnects,
  parses JSON, broadcasts `OnDeviceUpdated(FParkLinkDeviceState)` and `OnAlarm(...)` (BlueprintAssignable).
- `FParkLinkDeviceState` USTRUCT (BlueprintType) mirroring the JSON.
- Device registry: map `deviceId -> AActor*`. Actors register themselves on BeginPlay.
- `AParkLinkSensorBase` (C++ base, Blueprintable): `DeviceId` property, `BlueprintImplementableEvent OnDataReceived`, `OnAlarm`, click/hover interaction to show an info widget.
- Children (Blueprint): `BP_ParkingBay` (green/red light, car mesh show/hide), `BP_COSensor`, `BP_CCTV`.
- A tool/editor utility to place bays in rows and auto-assign IDs.
- HUD: free spaces per floor.
- **Done when:** a simulator car arrives and its bay turns red in Unreal.

### Day 3 — Wow features + polish
- **CCTV feed:** loop a parking video via MediaMTX as a fake RTSP camera → Unreal Media Player/Media Texture on widget or 3D screen.
- **Alarm flow:** CO/panic → camera flies to the sensor, red pulse VFX, nearest CCTV panel opens.
- **Find My Car:** type a plate → highlight the bay + draw a path (spline/NavMesh).
- Sequencer flyover intro, lighting, branded UI.
- Record a 3-min backup video; rehearse.
- Stretch: time-scrub replay using `/history`.
- **Done when:** the full demo runs start to finish without touching code.

## Investor demo script (~5 min)
1. Flyover intro → 2. Live occupancy per floor → 3. Car enters, LPR reads plate, bay turns red →
4. Find My Car → 5. CO alarm triggered live (auto fly-to + CCTV) → 6. Architecture: "any hardware plugs in".

---

## Coding conventions
- C++: Epic coding standard; prefix classes `ParkLink` (e.g. `AParkLinkSensorBase`). Expose what designers tweak as `UPROPERTY(EditAnywhere, BlueprintReadWrite)`. Logic in C++, visuals in Blueprint.
- Log category `LogParkLink`.
- Python: typed, small modules, config in YAML/JSON, no hard-coded hosts/ports.
- Prefer simple, readable code over clever code — this is a demo that must not break live.
- Blueprint (.uasset) files are binary: describe Blueprint setup steps in markdown when needed instead of trying to edit them.
