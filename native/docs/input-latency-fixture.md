# Shared timegraph input latency

N06b drives a held timegraph drag over the same captured GameState v53 in
the full-art native and browser atlases. The fixture uses v1.1.93 ordinary
seed 42 settings, an empty action journal, a committed frontier of zero,
and a settled forecast through terminal second 5634. Restore second 16
before timing, then send the 48 moves in the [fixture](../tools/input-latency-fixture.json)
at approximately 173 ms intervals. Seconds 1 and 2 have consecutive Stock
batches. The moves into second 2 cross that boundary during the drag. The
delayed work on pointer release belongs to a separate test.

The preparation command serializes the browser's seed-42 opening, checks
the validator round trip and proves that both Stock batches exist. Native
imports that file through its existing browser-save adapter. Chrome uses
the existing disposable test-link entry and panel restoration. Its view
template is pinned to the running preview build. Both runs require the
same revealed coverage and every target to restore exactly while the
frontier and action count stay fixed.

## Timing

- Native starts at the queued SDL mouse-motion timestamp and ends on return
  from `SDL_RenderPresent` for the first drawn frame with the requested
  preview. The report also records the time just before the present call.
  The timed mode runs in a dedicated loop. The ordinary frame loop contains
  no probe or per-frame benchmark branch.
- Chrome starts at the DOM `PointerEvent.timeStamp`. The pointer event
  drives the installed Pixi input handler at fractional CSS coordinates.
  The harness observes the stage render that carries the restored state
  and records the next `requestAnimationFrame` callback. The report
  also records the earlier stage-render return. The timed observer matches
  the painted calendar wheels against the expected angles for each move.
  The harness reads the exact restored second and atlas state after the
  timing endpoint. Browser Event Timing omits pointer moves. A Chromium
  trace joins the marked stage draw to its main-frame ID, compositor draw
  and presentation feedback. It reports any missing joins. [W3C Event Timing](https://www.w3.org/TR/event-timing/),
  [Chromium frame pipeline](https://chromium.googlesource.com/chromium/src.git/+/refs/heads/main/docs/life_of_a_frame.md)
- Frames are counted from the input through the first native present or
  browser stage draw with the restored second. Browser callback latency
  includes the following animation callback. The frame count describes
  application frames. The physical panel's scan-out is outside these
  observations.

The desktop uses a 1120 × 640 SDL window and Chrome CSS viewport at DPR 1.
Chrome letterboxes its fixed aspect ratio inside that viewport. Native
records its render output, backend, refresh rate and vsync setting. Chrome
runs foreground with default compositor pacing. Both scripts record the
distribution of successive draws or presents. The Windows memory sample
after the final move counts native process working set and private bytes,
and the same counters summed across the Chrome process group listed by
DevTools. Shared pages can appear in multiple working sets. GPU
residency and peak memory require separate measurements.

## Desktop

Use the repository root in PowerShell, with Chrome and Node 24 installed.
Run `npm ci` if browser tooling dependencies are missing. Start the checkout's
LAN preview using `npm start`. On a heavily shared machine, the command that
discovers a detached preview may time out during the first content hash.
In that case run the same server directly in a separate terminal with
`node scripts/local-preview.mjs --serve 5337` and wait for its ready line.
Use the matching local URL below. Leave the benchmark windows foreground.

```powershell
. native/tools/env.ps1
Push-Location native
cmake --preset optimized
cmake --build --preset optimized --parallel 4
Pop-Location

$preview = 'http://127.0.0.1:5337/'
$out = 'artifacts/n06b'
$game = 'native/build/optimized/waffle_native_game.exe'
node native/tools/input-latency.mjs prepare
node native/tools/input-latency.mjs browser-view $preview
foreach ($i in 1..5) {
    & $game --input-latency "$out/fixture.json" "$out/native-$i.json" --size 1120 640
    if ($LASTEXITCODE -ne 0) { throw "Native sample $i failed" }
    node native/tools/input-latency.mjs browser $preview "browser-$i"
    if ($LASTEXITCODE -ne 0) { throw "Browser sample $i failed" }
}
node native/tools/input-latency.mjs summary
```

Each Chromium run saves its compositor trace. Set `N06B_TRACE=0` to run
without the trace when checking instrumentation cost or when a device lacks
presentation events. Keep the instrumentation consistent within a series.
Stop the preview you started after the run.

For the dormant native probe check, keep a v1.1.93 executable built from
`2c62cb24` and run it next to the candidate with the same MSVC optimization,
renderer and assets. This uses the historical native forecast benchmark
and its vsync-off settings.

```powershell
$control = 'native/build/optimized/waffle_native_game_n06b_control.exe'
$candidate = 'native/build/optimized/waffle_native_game.exe'
$paired = 'artifacts/n06b/paired-balanced'
New-Item -ItemType Directory -Force $paired | Out-Null
$binaries = @{ control = $control; candidate = $candidate }
foreach ($i in 1..8) {
    $order = if ($i % 2 -eq 1) { 'control', 'candidate' } else { 'candidate', 'control' }
    foreach ($label in $order) {
        & $binaries[$label] --seed 42 --size 1120 640 --bench 2400 "$paired/$label-$i.json" --long-benchmark
        if ($LASTEXITCODE -ne 0) { throw "$label sample $i failed" }
    }
}
```

## Pixel

The phone procedure uses the same fixture with the arm64 debug APK and
Chrome on the LAN preview. Install the APK using [Test on your phone](../README.md#test-on-your-phone),
then connect ADB for the measurements. The same phone build command accepts
`-Install -Serial <serial>` if ADB is already connected.
Keep the screen unlocked, in landscape, and the current benchmark foreground.
Use a stable refresh setting and record it,
the OS and Chrome versions, power mode, thermal state and attached charger.
Select the matching device serial from `adb devices -l`. Open Chrome once
and leave it running for DevTools. Close unrelated Chrome tabs before
taking a package-wide memory sample.

```powershell
$adb = 'native/.tools/android-sdk/platform-tools/adb.exe'
$serial = '<Pixel serial from adb devices -l>'
$preview = 'http://<checkout LAN address>:5337/'
& $adb -s $serial forward tcp:9222 localabstract:chrome_devtools_remote
$env:N06B_OUTPUT = 'artifacts/n06b/pixel'
$env:N06B_ADB = $adb
$env:N06B_SERIAL = $serial
node native/tools/input-latency.mjs prepare
node native/tools/input-latency.mjs browser-view $preview

foreach ($i in 1..5) {
    node native/tools/input-latency.mjs pixel-native $adb $serial "native-$i"
    if ($LASTEXITCODE -ne 0) { throw "Native sample $i failed" }
    $native = Get-Content -Raw "$env:N06B_OUTPUT/native-$i.json" | ConvertFrom-Json
    $env:N06B_WIDTH = [string]$native.width
    $env:N06B_HEIGHT = [string]$native.height
    node native/tools/input-latency.mjs browser $preview "browser-$i" http://127.0.0.1:9222
    if ($LASTEXITCODE -ne 0) { throw "Browser sample $i failed" }
}
node native/tools/input-latency.mjs summary
& $adb -s $serial forward --remove tcp:9222
```

The Chrome driver uses USB for commands and the LAN for the actual game
page. It opens the capture in a temporary Chrome tab. The driver selects
Full graphics on the orientation gate, and continues in landscape when
Chrome offers that fallback. Chrome matches the native application's
reported viewport through DevTools at DPR 1. Report both actual backing
sizes because the runtimes use different raster scaling. Android native
reports the app's resident set from `/proc/self/status`. The browser writes
the Android Chrome package's `dumpsys meminfo` snapshot outside the timed
window. Report the memory counters with their separate scopes.

The APK mode is selected through a debug-activity extra and stores the
fixture and report in its own app-private directory. If startup fails, read
the application diagnostics with `adb -s <serial> logcat -d`. A physical
Pixel run remains pending.
