# Fake CCTV stream (optional)

Out of the box Unreal shows a **virtual CCTV feed**: each camera actor renders its live view of the twin
(with a CCTV look) when its panel opens. No extra software needed.

To show **real video** instead (closer to production, where cameras are RTSP/HLS):

1. Download into this folder (both git-ignored):
   - `mediamtx.exe` — https://github.com/bluenviron/mediamtx/releases (Windows amd64 zip)
   - `ffmpeg.exe` on PATH — e.g. `winget install Gyan.FFmpeg`
2. Put any parking video here as `parking.mp4` (git-ignored).
3. Run from this folder:
   ```powershell
   .\mediamtx.exe mediamtx.yml
   ```
   Check http://localhost:8888/parking/ in a browser.
4. Unreal: **Project Settings → Game → ParkLink → CCTV → Use Video Streams** = on.

Every camera gets its stream URL from the bridge (`hlsUrl`, set by `simulator.cctv` in `Tools/config.yaml`);
by default all cameras show the `parking` path — map cameras to their own paths with `cctv.paths`.
If the URL can't be opened at all the panel falls back to the virtual feed; if MediaMTX isn't running the panel
stays black, so only switch the setting on when the stream is up. (This path is wired but has not been tested here,
because neither MediaMTX nor ffmpeg is installed on this machine.)

Real hardware later: point `cctv` URLs at the cameras' own RTSP (via MediaMTX as a relay for HLS).
