# ParkLink_Demo — Unreal side

UE 5.8 C++ project. All ParkLink code is in `Source/ParkLink_Demo/ParkLink/`, all ParkLink
assets in `Content/ParkLink/`. Unreal only reads the bridge's normalized JSON (see `Tools/README.md`).

## Run the live demo

1. Start the Python side (`Tools/README.md`): broker, `python -m bridge`, `python -m simulator`.
2. Open `ParkLink_Demo.uproject`. It opens **`/Game/ParkLink/Maps/Lvl_ParkLink`** (also the game default map).
3. Press **Play**. The HUD shows **LIVE** and free spaces per floor; bays turn red/green as cars come and go.
   Press `c` in the simulator window to bring a car in on cue.

Unreal can start before or after the bridge: it reconnects every 2 s and gets a full snapshot on connect.

### Controls

| Input | Action |
|-------|--------|
| WASD / arrows | pan |
| Q / E | rotate |
| Right mouse drag | orbit + tilt |
| Middle mouse drag | pan |
| Mouse wheel | zoom |
| Left click a device | select it: camera flies to it, info panel bottom-left (click again / empty space / Esc to deselect) |
| F | fly to selected device |
| Home | overview |

## Settings

**Project Settings → Game → ParkLink** (stored in `Config/DefaultGame.ini`):

- `BridgeUrl` — default `ws://127.0.0.1:8765/ws`. Use `127.0.0.1`, **not** `localhost`: Windows may resolve
  `localhost` to IPv6 and the bridge listens on IPv4. If Unreal runs on another PC, use the bridge PC's IP.
- `bAutoConnect`, `ReconnectDelaySeconds`, `bVerboseLogging`.

> In `.ini` files, keep URLs in quotes (`BridgeUrl="ws://..."`): unquoted, `//` starts a comment and the URL is cut off.

Log category: `LogParkLink` (connection, snapshot summary, alarms, missing DeviceIds).

## C++ classes

| Class | What it does |
|-------|--------------|
| `UParkLinkSubsystem` | GameInstance subsystem. WebSocket connect + auto-reconnect, JSON parsing, device state cache, `DeviceId → actor` registry, selection. Blueprint events: `OnDeviceUpdated`, `OnAlarm`, `OnAlarmCleared`, `OnSnapshotReceived`, `OnConnectionChanged`, `OnSensorSelected`. Queries: `GetDeviceState`, `GetDevices`, `GetFloorSummaries`, `GetActiveAlarms`, `FindBayByPlate`, `FindSensor`. |
| `FParkLinkDeviceState` | Mirrors the JSON: `DeviceId, Type, Zone, Floor, Status, Values (map), Timestamp` + shortcuts `Plate, Since, Ppm`. |
| `FParkLinkAlarm` | `DeviceId, Reason (co_high/panic/overstay), Message, Timestamp, Device`. |
| `AParkLinkSensorBase` | Base for every device actor. Set **DeviceId**; registers itself on BeginPlay. Status lamp + light + label, pulses in alarm. Click/hover. Overridable events: `OnDataReceived`, `OnAlarm`, `OnAlarmCleared`, `OnHoverChanged`, `OnSelectedChanged`, `GetInfoText`, `GetFocusLocation`. |
| `AParkLinkParkingBay` | Floor marking green/red (amber on overstay), car drives in/out, plate above the car. `SetHighlighted()` for Find My Car. |
| `AParkLinkCOSensor`, `AParkLinkCCTV`, `AParkLinkPanicButton`, `AParkLinkBarrierGate`, `AParkLinkLPRCamera` | The other device types (`ParkLinkDevices.h`). CCTV exposes `GetHlsUrl/GetRtspUrl` for Day 3. Gate arm swings open; LPR flashes and shows the plate. |
| `AParkLinkLayoutBuilder` | Places bays in rows + sensors, cameras, panic buttons, gates, LPR, with auto IDs (`GF-BAY-001`…). Defaults match `Tools/config.yaml`. |
| `AParkLinkCameraPawn` / `AParkLinkPlayerController` / `AParkLinkHUD` / `AParkLinkGameMode` | Orbit camera, mouse cursor + click, canvas HUD, game mode that wires them up. |

All visuals are placeholder engine shapes so the demo works with zero art.

## Layout builder (place bays + auto IDs)

The level has one **ParkLinkLayoutBuilder** actor. Select it → Details → **ParkLink | Layout**:

- Edit `Floors` (FloorId, Offset, BayCount, BaysPerRow, sensor counts, gates) and bay/aisle sizes.
- Click **Build Layout** (or **Clear Layout**). Generated actors go into the Outliner folder `ParkLink/<Floor>`
  and are attached to the builder: move the builder to move the whole car park.
- Swap the spawned classes under **ParkLink | Classes** for your Blueprint children (see below), then Build again.

If a level has no ParkLink devices at all, `AParkLinkGameMode` spawns a builder at runtime, so any level with
GameMode Override = `ParkLinkGameMode` works.

To regenerate the level from scratch (overwrites it), close the editor and run from `ParkLink_Demo/`:

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\ParkLink_Demo.uproject" -run=pythonscript "-script=$PWD\Scripts\create_parklink_level.py" -unattended -nosplash
```

## Blueprint children (BP_ParkingBay, BP_COSensor, BP_CCTV)

Logic is in C++; make Blueprint children only to restyle:

1. Content Browser → `Content/ParkLink/Blueprints` → right-click → **Blueprint Class** → search `ParkLinkParkingBay`
   → name it `BP_ParkingBay`. Same for `ParkLinkCOSensor` → `BP_COSensor`, `ParkLinkCCTV` → `BP_CCTV`.
2. In the BP: replace the `CarBody` / `CarCabin` meshes with a real car mesh, change colours
   (`FreeColor`, `OccupiedColor`, ...), or set `ColorMaterial` / `LampMaterial` (needs a vector parameter `Color`).
3. For custom reactions, override **On Data Received** (call the parent node first to keep the default behaviour)
   and read `State.Status`, `State.Plate`, `State.Values`.
4. Select the LayoutBuilder → set `BayClass = BP_ParkingBay` etc. → **Build Layout** → save the level.

## HUD

`AParkLinkHUD` draws with Canvas (no assets): connection status, free/total per floor with bars, active alarms
(top-right), selected device info (bottom-left). For a branded UMG HUD on Day 3, bind to the subsystem
(`Get Game Instance → Get Subsystem (ParkLinkSubsystem)`) and use `GetFloorSummaries` / `OnDeviceUpdated` / `OnAlarm`,
then set the HUD class in a `BP_ParkLinkGameMode` child.
