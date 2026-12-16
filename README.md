# ParkLink

**A live 3D digital twin for shopping-mall parking.** Every bay sensor, plate (LPR) camera, CCTV camera,
CO sensor, panic button and barrier gate appears in Unreal Engine 5 and updates the moment the device reports.
Operators get one screen for occupancy, alarms and live camera views; drivers get Find My Car.

The current build is an investor demo: a two-floor car park (GF + B1, 120 bays, 140 devices) driven by a
Python device simulator. Real hardware replaces the simulator later without any change to Unreal.

```
[Simulator / real devices] --MQTT--> [ParkLink bridge] --WebSocket/REST--> [Unreal 5 digital twin]
                                       normalize to one JSON format
                                       alarm rules (CO, panic, overstay)
                                       SQLite history
[CCTV video] --> MediaMTX (optional) --HLS--> Unreal media player
```

Key rule: **Unreal only reads the bridge's normalized JSON.** New hardware = a new adapter in the bridge.

## Features

| Feature | What it does |
| --- | --- |
| Live occupancy | Bays turn green / red as sensors report; free spaces per floor in the HUD |
| Entry and exit | The LPR camera reads the plate, the barrier opens, the car drives into its bay |
| Alarm flow | CO or panic alarm: camera switches floor and flies to the sensor, red pulse, nearest CCTV turns to the incident and its feed opens |
| CCTV feed | Click a camera to see its view (virtual in-engine feed; real HLS video optional) |
| Overstay | Cars over the limit (3 h) turn amber and are listed |
| Find My Car | Type a plate: the bay lights up and an animated route is drawn from the entrance, down the ramp for B1 |
| Building | Stacked floors with walls, columns, ramp, lighting, asphalt and painted markings; floor cutaway view |
| Walk mode | First-person walk inside the car park with live device tooltips |
| History | Every change and alarm stored in SQLite and served over REST |
| Demo tour | A 2:20 captioned tour (`T`) and a script that records it to video |

## Repository layout

```
ParkLink/
  README.md              this file
  CLAUDE.md              project brief and conventions
  Tools/                 Python side: simulator, bridge, fallback broker, MediaMTX config, recording script
    README.md            how to install and run the Python side, bridge API, device IDs
  ParkLink_Demo/         Unreal Engine 5.8 C++ project
    README.md            controls, C++ classes, layout builder, Blueprint setup
    Source/ParkLink_Demo/ParkLink/   all ParkLink C++ code
    Content/ParkLink/                ParkLink maps and materials
    Scripts/                         editor Python scripts (generate the level and materials)
  Recordings/            demo videos (git-ignored)
```

## Quick start (Windows)

Requirements: Python 3.12+, Unreal Engine 5.8, Visual Studio 2022 with the C++ game workload, Git LFS.

1. Clone with LFS (the Unreal assets are stored in Git LFS):
   ```powershell
   git lfs install
   ```
   ```powershell
   git clone https://github.com/m-abdullahabid/ParkLink.git
   ```
2. Set up the Python side, from `Tools/`:
   ```powershell
   python -m venv .venv
   ```
   ```powershell
   .venv\Scripts\pip install -r requirements.txt
   ```
3. Start the data side, each in its own terminal from `Tools/` (skip the broker if Mosquitto is installed and running):
   ```powershell
   .venv\Scripts\python -m broker
   ```
   ```powershell
   .venv\Scripts\python -m bridge
   ```
   ```powershell
   .venv\Scripts\python -m simulator
   ```
   Check http://localhost:8765/ for the live test page.
4. Open `ParkLink_Demo/ParkLink_Demo.uproject` (build when asked), then press **Play**. The HUD shows **LIVE**.

Full details: [Tools/README.md](Tools/README.md) and [ParkLink_Demo/README.md](ParkLink_Demo/README.md).

## Running the demo

**Simulator keys** (in the simulator window): `c` car arrives, `l` car leaves, `o` CO spike, `p` panic,
`v` force an overstay, `r` reset alarms, `s` status, `q` quit.

**In Unreal:**

| Input | Action |
| --- | --- |
| WASD, right-drag, wheel | pan, orbit, zoom |
| `1` / `2`, PageUp / PageDown | show B1 / GF |
| Click a device | info panel; a camera opens its feed |
| `Enter` | Find My Car |
| `V` | walk inside / back to the overview |
| `T` | guided demo tour |
| `Esc` | close feed, route, selection |

**Record the backup video** (starts everything, runs the tour, records with Windows Game Bar into `Recordings/`):

```powershell
powershell -ExecutionPolicy Bypass -File Tools\record_demo.ps1
```

## Ports

| Service | Address |
| --- | --- |
| MQTT broker | `localhost:1883`, topics `parklink/raw/<type>/<deviceId>` |
| Bridge WebSocket | `ws://127.0.0.1:8765/ws` (snapshot on connect, then live updates) |
| Bridge REST | `http://localhost:8765` (`/devices`, `/history`, `/alarms`, `/summary`, `/find`) |
| MediaMTX (optional) | RTSP `:8554`, HLS `:8888`, WebRTC `:8889` |

All hosts, ports, device counts and alarm thresholds are in [Tools/config.yaml](Tools/config.yaml);
Unreal's bridge address is under Project Settings → Game → ParkLink.

## Status

- Done: data backbone, live link, two-floor building, real car models, alarm flow, CCTV (virtual feed),
  Find My Car, walk mode, demo tour and recording.
- Not yet tested: the real CCTV stream path (MediaMTX + HLS), which needs MediaMTX and ffmpeg installed.
- Next: a pilot on one real floor with live sensors (see the proposal document).
