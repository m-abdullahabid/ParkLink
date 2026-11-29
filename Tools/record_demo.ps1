<#
.SYNOPSIS
  Records the ParkLink demo video: starts broker + bridge + simulator, launches the game fullscreen,
  starts Windows Game Bar recording (Win+Alt+R), runs the in-game demo tour (key T) and presses the
  simulator keys at the matching moments. The finished MP4 is copied to <repo>\Recordings\.

  Don't touch the mouse/keyboard while it runs (about 2.5 minutes).

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File Tools\record_demo.ps1
  powershell -ExecutionPolicy Bypass -File Tools\record_demo.ps1 -NoRecord    # just run the tour (record it yourself)
#>
param(
    [switch]$NoRecord,
    [switch]$Fullscreen,          # default is a 1600x900 window: Game Bar captures windows reliably, borderless fullscreen can freeze
    [string]$EngineDir = "C:\Program Files\Epic Games\UE_5.8",
    [int]$TourSeconds = 124
)

$ErrorActionPreference = "Stop"
$Tools = $PSScriptRoot
$Repo = Split-Path $Tools -Parent
$Project = Join-Path $Repo "ParkLink_Demo\ParkLink_Demo.uproject"
$Python = Join-Path $Tools ".venv\Scripts\python.exe"
$LogDir = Join-Path $env:TEMP "parklink_record"
$GameLog = Join-Path $Repo "ParkLink_Demo\Saved\Logs\ParkLinkRecord.log"
New-Item -ItemType Directory -Force $LogDir | Out-Null

Add-Type -AssemblyName System.Windows.Forms
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class PLKeys {
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
  const uint UP = 2;
  public static void Combo(byte[] keys) {
    foreach (var k in keys) keybd_event(k, 0, 0, UIntPtr.Zero);
    System.Threading.Thread.Sleep(60);
    for (int i = keys.Length - 1; i >= 0; i--) keybd_event(keys[i], 0, UP, UIntPtr.Zero);
  }
  public static void Focus(IntPtr h) {
    keybd_event(0x12, 0, 0, UIntPtr.Zero); keybd_event(0x12, 0, UP, UIntPtr.Zero); // ALT tap unlocks SetForegroundWindow
    ShowWindow(h, 9); SetForegroundWindow(h);
  }
  public static void PostKey(IntPtr h, int vk) {
    PostMessage(h, 0x0100, (IntPtr)vk, (IntPtr)1);
    System.Threading.Thread.Sleep(80);
    PostMessage(h, 0x0101, (IntPtr)vk, unchecked((IntPtr)(int)0xC0000001));
  }
}
"@

function Write-Step($Text) { Write-Host ("[{0:HH:mm:ss}] {1}" -f (Get-Date), $Text) }

# ------------------------------------------------------------------ Python side
Write-Step "Starting broker, bridge, simulator"
$broker = Start-Process $Python -ArgumentList "-m", "broker" -WorkingDirectory $Tools -WindowStyle Hidden -PassThru `
    -RedirectStandardOutput "$LogDir\broker.log" -RedirectStandardError "$LogDir\broker.err"
Start-Sleep 3
# The bridge gets its own config with overstay alarms off, so the video's alarm panel only shows the scripted
# CO / panic moments (the simulator seeds two cars that would overstay during the recording).
$bridgeConfig = Join-Path $LogDir "config_record.yaml"
(Get-Content (Join-Path $Tools "config.yaml") -Raw) -replace "overstay_minutes:\s*\d+", "overstay_minutes: 1000000" |
    Set-Content $bridgeConfig -Encoding utf8
$bridge = Start-Process $Python -ArgumentList "-m", "bridge", "--config", "`"$bridgeConfig`"" -WorkingDirectory $Tools -WindowStyle Hidden -PassThru `
    -RedirectStandardOutput "$LogDir\bridge.log" -RedirectStandardError "$LogDir\bridge.err"
Start-Sleep 3

$psi = New-Object System.Diagnostics.ProcessStartInfo
$psi.FileName = $Python
$psi.Arguments = "-u -m simulator"
$psi.WorkingDirectory = $Tools
$psi.UseShellExecute = $false
$psi.RedirectStandardInput = $true
$psi.RedirectStandardOutput = $true
$psi.RedirectStandardError = $true
$psi.CreateNoWindow = $true
$sim = [System.Diagnostics.Process]::Start($psi)
$sim.BeginOutputReadLine(); $sim.BeginErrorReadLine()
function Send-SimKey($Key) { $sim.StandardInput.WriteLine($Key); $sim.StandardInput.Flush(); Write-Step "  simulator key '$Key'" }

$game = $null
try {
    Start-Sleep 4
    $health = Invoke-RestMethod "http://127.0.0.1:8765/health"
    Write-Step "Bridge: $($health.devices) devices, MQTT connected: $($health.mqttConnected)"
    Send-SimKey "r"

    # -------------------------------------------------------------- game
    Write-Step "Launching the game"
    if (Test-Path $GameLog) { Remove-Item $GameLog -Force }
    $editor = Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor.exe"
    $mode = if ($Fullscreen) { @("-fullscreen", "-ResX=1920", "-ResY=1080") } else { @("-windowed", "-ResX=1600", "-ResY=900", "-WinX=40", "-WinY=40") }
    $game = Start-Process $editor -PassThru -ArgumentList (@("`"$Project`"", "/Game/ParkLink/Maps/Lvl_ParkLink", "-game") + $mode + @("-nosplash", "-log=ParkLinkRecord.log"))

    $deadline = (Get-Date).AddMinutes(3)
    while (-not ((Test-Path $GameLog) -and (Select-String -Path $GameLog -Pattern "Snapshot:" -Quiet))) {
        if ((Get-Date) -gt $deadline) { throw "The game did not connect to the bridge within 3 minutes" }
        Start-Sleep 2
    }
    while ($game.MainWindowHandle -eq [IntPtr]::Zero) { Start-Sleep 1; $game.Refresh() }
    $hwnd = $game.MainWindowHandle
    Write-Step "Game connected; letting it settle"
    Start-Sleep 6

    # -------------------------------------------------------------- record + tour
    $recordStart = Get-Date
    if (-not $NoRecord) {
        [PLKeys]::Focus($hwnd); Start-Sleep 1
        [PLKeys]::Combo([byte[]](0x5B, 0x12, 0x52))   # Win + Alt + R : Game Bar start recording
        Write-Step "Game Bar recording started (Win+Alt+R)"
        Start-Sleep 3
    }
    [PLKeys]::PostKey($hwnd, 0x54)   # T : start the demo tour
    $t0 = Get-Date
    Write-Step "Tour started"

    # Simulator cues, in seconds after the tour starts (keep in sync with ParkLinkTour::Steps in C++).
    $cues = @( @{ T = 15; K = "c" }, @{ T = 53; K = "o" }, @{ T = 65; K = "r" }, @{ T = 94; K = "p" }, @{ T = 106; K = "r" } )
    foreach ($cue in ($cues | Where-Object { $_.T -lt $TourSeconds })) {
        $wait = $cue.T - ((Get-Date) - $t0).TotalSeconds
        if ($wait -gt 0) { Start-Sleep -Milliseconds ([int]($wait * 1000)) }
        Send-SimKey $cue.K
    }
    $wait = $TourSeconds - ((Get-Date) - $t0).TotalSeconds
    if ($wait -gt 0) { Start-Sleep -Milliseconds ([int]($wait * 1000)) }

    if (-not $NoRecord) {
        [PLKeys]::Focus($hwnd); Start-Sleep 1
        [PLKeys]::Combo([byte[]](0x5B, 0x12, 0x52))   # stop recording
        Write-Step "Game Bar recording stopped; waiting for the file"
        Start-Sleep 8
        $captures = Join-Path ([Environment]::GetFolderPath("MyVideos")) "Captures"
        $clip = Get-ChildItem $captures -Filter *.mp4 -ErrorAction SilentlyContinue |
            Where-Object { $_.LastWriteTime -gt $recordStart } | Sort-Object LastWriteTime -Descending | Select-Object -First 1
        if ($clip) {
            $outDir = Join-Path $Repo "Recordings"
            New-Item -ItemType Directory -Force $outDir | Out-Null
            $out = Join-Path $outDir ("ParkLink_Demo_{0:yyyy-MM-dd_HHmm}.mp4" -f (Get-Date))
            Copy-Item $clip.FullName $out
            Write-Step "Video saved: $out ($([math]::Round($clip.Length / 1MB, 1)) MB)"
        } else {
            Write-Warning "No new MP4 in $captures - Game Bar did not record (enable it in Settings > Gaming > Captures), or record with -NoRecord + your own recorder."
        }
    }
}
finally {
    Write-Step "Cleaning up"
    if ($game -and -not $game.HasExited) { Stop-Process -Id $game.Id -Force -ErrorAction SilentlyContinue }
    if ($sim -and -not $sim.HasExited) { $sim.Kill() }
    foreach ($p in @($bridge, $broker)) { if ($p -and -not $p.HasExited) { Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue } }
}
