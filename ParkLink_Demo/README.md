# ParkLink_Demo — Unreal side

UE 5.8 C++ project. All ParkLink code is in `Source/ParkLink_Demo/ParkLink/`, all ParkLink
assets in `Content/ParkLink/`. Unreal only reads the bridge's normalized JSON (see `Tools/README.md`).

## Run the live demo

1. Start the Python side (`Tools/README.md`): broker, `python -m bridge`, `python -m simulator`.
2. Open `ParkLink_Demo.uproject`. It opens **`/Game/ParkLink/Maps/Lvl_ParkLink`** (also the game default map).
3. Press **Play**. The HUD shows **LIVE** and free spaces per floor; bays turn red/green as cars come and go.
   Press `c` in the simulator window to bring a car in on cue.

Unreal can start before or after the bridge: it reconnects every 2 s and gets a full snapshot on connect.

### The building

`Lvl_ParkLink` is a two-storey car park: **GF** (street level, entrance with barriers + LPR cameras) and
**B1** below it, connected by a ramp along the far wall. Each floor has walls, columns, ceiling lights and
60 bays. Cars are Epic's template models (concept car + sports car), painted per plate.
Surfaces use ParkLink materials (asphalt floor, concrete walls/columns/ceiling) and painted markings:
white bay lines, wheel stops, one-way arrows in the aisles, yellow/black hazard bands on columns,
a zebra crossing and lane divider at the entrance, and a hatched strip where the ramp starts.
Device labels always face the camera and grow with distance; in the orbit view only the shown floor is labelled,
in walk mode only devices within 25 m.

### Two ways to look around

**Orbit view** (default) — a cutaway: the chosen floor and the floors below are shown, floors above are hidden,
walls drop to a low parapet and the roof is removed so you can see in.

| Input | Action |
|-------|--------|
| WASD / arrows | pan |
| Q / E | rotate |
| Right mouse drag | orbit + tilt |
| Middle mouse drag | pan |
| Mouse wheel | zoom |
| `1` / `2` (or PageDown / PageUp, or click a floor in the HUD) | show B1 / GF |
| Left click a device | select it: camera flies to it, info panel bottom-left (click again / empty space / Esc to deselect) |
| F | fly to selected device |
| Home | overview of the shown floor |
| **V** | **walk inside** (starts in the nearest aisle) |
| **Enter** | **Find My Car**: type a plate, Enter to search (empty Enter = the suggested plate), Esc to clear |
| **T** | start / stop the **demo tour** (2:20, captions) |
| Esc | close the CCTV panel, then the route, then the selection |

**Walk mode** — first person inside the building, full walls and ceiling, all floors present.

| Input | Action |
|-------|--------|
| WASD + mouse | walk + look |
| Shift | run |
| Space | jump |
| Look at a device | tooltip next to the crosshair |
| Left click | select the device in the crosshair (info panel) |
| `1` / `2` (PageDown / PageUp) | teleport to B1 / GF (or walk down the ramp) |
| **V** | back to the orbit view, on the floor you were on |
| Enter | Find My Car (the route is drawn on the floor) |

## Day 3 features

**Alarm flow** — a CO spike or panic press (simulator keys `o` / `p`):
1. the orbit camera switches to the sensor's floor and flies to it, the info panel opens;
2. a red translucent pulse expands around the sensor (plus the pulsing status lamp);
3. the **nearest CCTV on that floor turns towards the incident** and its live feed opens bottom-right,
   framed red with the reason ("CO alarm at B1-CO-002"). It closes when the alarm clears.
Overstays stay quiet (amber bay + alarm list only). Turn auto-focus off with `bAutoFocusAlarms` on the controller.

**CCTV feed** — click any camera to see what it sees. By default this is a **virtual feed**: the camera renders
the twin live with a CCTV look (desaturated, grain, vignette). For real video (MediaMTX HLS) see
`Tools/mediamtx/README.md` and enable **Project Settings → ParkLink → CCTV → Use Video Streams**.

**Find My Car** — press Enter, type a plate (the box suggests one that is parked right now), Enter.
The bay is highlighted blue with a marker, the camera flies there, and an animated route is drawn from the
entrance: along the side lane and aisles, and down the ramp for Basement 1. Esc clears it. Works in walk mode too.

**Demo tour** — press `T` (or run `Tools/record_demo.ps1`, which also drives the simulator and records the
video with Game Bar): overview → car at the gate → its bay turns red → floors → CO alarm + CCTV →
Find My Car → walk GF / B1 → panic → closing line.

## Settings

**Project Settings → Game → ParkLink** (stored in `Config/DefaultGame.ini`):

- `BridgeUrl` — default `ws://127.0.0.1:8765/ws`. Use `127.0.0.1`, **not** `localhost`: Windows may resolve
  `localhost` to IPv6 and the bridge listens on IPv4. If Unreal runs on another PC, use the bridge PC's IP.
- `bAutoConnect`, `ReconnectDelaySeconds`, `bVerboseLogging`, `bUseVideoStreams` (real CCTV video instead of the virtual feed).

> In `.ini` files, keep URLs in quotes (`BridgeUrl="ws://..."`): unquoted, `//` starts a comment and the URL is cut off.

HUD size: select the HUD class in a `BP_ParkLinkGameMode` child (or edit `AParkLinkHUD::HUDScale`, default 1.35).

Log category: `LogParkLink` (connection, snapshot summary, alarms, missing DeviceIds).

## C++ classes

| Class | What it does |
|-------|--------------|
| `UParkLinkSubsystem` | GameInstance subsystem. WebSocket connect + auto-reconnect, JSON parsing, device state cache, `DeviceId → actor` registry, selection. Blueprint events: `OnDeviceUpdated`, `OnAlarm`, `OnAlarmCleared`, `OnSnapshotReceived`, `OnConnectionChanged`, `OnSensorSelected`. Queries: `GetDeviceState`, `GetDevices`, `GetFloorSummaries`, `GetActiveAlarms`, `FindBayByPlate`, `FindSensor`. |
| `FParkLinkDeviceState` | Mirrors the JSON: `DeviceId, Type, Zone, Floor, Status, Values (map), Timestamp` + shortcuts `Plate, Since, Ppm`. |
| `FParkLinkAlarm` | `DeviceId, Reason (co_high/panic/overstay), Message, Timestamp, Device`. |
| `AParkLinkSensorBase` | Base for every device actor. Set **DeviceId**; registers itself on BeginPlay. Status lamp + light + label, pulses in alarm. Click/hover. Overridable events: `OnDataReceived`, `OnAlarm`, `OnAlarmCleared`, `OnHoverChanged`, `OnSelectedChanged`, `GetInfoText`, `GetFocusLocation`. |
| `AParkLinkParkingBay` | Floor marking green/red (amber on overstay), car drives in/out, plate on hover. `CarModels` = list of car looks (static mesh + optional glass + wheels, paint parameter), picked per plate. `SetHighlighted()` for Find My Car. |
| `AParkLinkCOSensor`, `AParkLinkCCTV`, `AParkLinkPanicButton`, `AParkLinkBarrierGate`, `AParkLinkLPRCamera` | The other device types (`ParkLinkDevices.h`). CCTV exposes `GetHlsUrl/GetRtspUrl` for Day 3. Gate arm swings open; LPR flashes and shows the plate. |
| `AParkLinkLayoutBuilder` | Builds the whole car park: stacked floors (`Floors[].Offset.Z`), a `AParkLinkFloorShell` per floor, ramps between stacked floors, bays/sensors/cameras/panic/gates/LPR with auto IDs (`GF-BAY-001`…). At runtime: `SetFocusedFloor` (cutaway), `SetInteriorMode` (walk mode look), `GetFloorCenter`, `GetFloorSpawnPoint`, `GetNearestAislePoint`. Defaults match `Tools/config.yaml`. |
| `AParkLinkFloorShell` | One floor's concrete: slab (with ramp hole), full + parapet walls, columns, railings, roof, ceiling light fixtures + 16 point lights, floor name. Instanced cubes with collision. |
| `AParkLinkRouteLine` | Find My Car route: animated glowing dashes along a polyline + bobbing marker. Route points come from `AParkLinkLayoutBuilder::GetRouteTo`. |
| `AParkLinkWalker` | First-person character for walk mode (CharacterMovement: walks ramps, collides with walls and cars). Crosshair picking. |
| `AParkLinkCameraPawn` / `AParkLinkPlayerController` / `AParkLinkHUD` / `AParkLinkGameMode` | Orbit camera; controller (cursor + clicks, floor keys, orbit/walk switch with camera blend); canvas HUD (clickable floor list, alarms, selection, walk crosshair); game mode that wires them up. |

Devices and the building are built from engine shapes and template materials; cars are Epic template meshes
copied into `Content/ConceptCar` and `Content/Vehicles` (from the UE 5.8 Automotive and Vehicle templates).

## Layout builder (building + bays + auto IDs)

The level has one **ParkLinkLayoutBuilder** actor. Select it → Details:

- **ParkLink | Layout**: `Floors` (FloorId, DisplayName, Offset — use Z to stack, BayCount, BaysPerRow, sensor counts,
  gates) and bay/aisle sizes.
- **ParkLink | Building**: floor height, slab/wall thickness, margin, ramp size, column spacing, `bBuildShell`.
- Click **Build Layout** (or **Clear Layout**). Generated actors go into the Outliner folder `ParkLink/<Floor>`
  and are attached to the builder: move the builder to move the whole car park.
- Swap the spawned classes under **ParkLink | Classes** for your Blueprint children (see below), then Build again.

In the editor every floor is visible; the cutaway only applies in play.

If a level has no ParkLink devices at all, `AParkLinkGameMode` spawns a builder at runtime, so any level with
GameMode Override = `ParkLinkGameMode` works.

Building materials live in `Content/ParkLink/Materials` (master `M_PL_Surface` with world-space noise +
`MI_PL_*` instances, `M_PL_Glow` for lights and the route, `M_PL_GlowTranslucent` for the alarm pulse).
Materials used on the building must have **Used with Instanced Static Meshes** ticked, otherwise the game (not the editor)
shows the default material; the script sets it. Recreate / retune them with `Scripts/create_parklink_materials.py` (same command as below,
different script). Tweak colours on the `MI_PL_*` instances in the editor.

To regenerate the level from scratch (overwrites it), close the editor and run from `ParkLink_Demo/`:

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\ParkLink_Demo.uproject" -run=pythonscript "-script=$PWD\Scripts\create_parklink_level.py" -unattended -nosplash
```

## Blueprint children (BP_ParkingBay, BP_COSensor, BP_CCTV)

Logic is in C++; make Blueprint children only to restyle:

1. Content Browser → `Content/ParkLink/Blueprints` → right-click → **Blueprint Class** → search `ParkLinkParkingBay`
   → name it `BP_ParkingBay`. Same for `ParkLinkCOSensor` → `BP_COSensor`, `ParkLinkCCTV` → `BP_CCTV`.
2. In the BP: edit `CarModels` (add your own car meshes, set `PaintParameter` to the body material's colour
   parameter, `Rotation` yaw -90 for meshes facing +X), change colours
   (`FreeColor`, `OccupiedColor`, ...), or set `ColorMaterial` / `LampMaterial` (needs a vector parameter `Color`).
3. For custom reactions, override **On Data Received** (call the parent node first to keep the default behaviour)
   and read `State.Status`, `State.Plate`, `State.Values`.
4. Select the LayoutBuilder → set `BayClass = BP_ParkingBay` etc. → **Build Layout** → save the level.

## HUD

`AParkLinkHUD` draws with Canvas (no assets): connection status, free/total per floor with bars, active alarms
(top-right), selected device info (bottom-left). For a branded UMG HUD on Day 3, bind to the subsystem
(`Get Game Instance → Get Subsystem (ParkLinkSubsystem)`) and use `GetFloorSummaries` / `OnDeviceUpdated` / `OnAlarm`,
then set the HUD class in a `BP_ParkLinkGameMode` child.
