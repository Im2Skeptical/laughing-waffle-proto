# Windows verification and packaging

Start with the [Windows build](README.md#windows-build). For common checks,
run the [verifier](#pre-integration-verification). For a distributable folder
or ZIP, use the [package target](#full-game-package). The presentation demo
is a separate benchmark.

## Pre-integration verification

From the repository root, with `native/.tools` provisioned or linked to the
shared toolchain, run the Windows verifier in PowerShell.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1
```

The default builds `optimized` and `optimized-clang` and runs CTest, release
CLI checks, step and replay parity, and the cross-compiler forecast
comparison. It runs the full app and device-fit matrices on `optimized`.
Add `-Exhaustive` to run both matrices on every selected preset. Use `-Quick`
for one preset with core app checks at 1120 × 640, the quick device-fit
matrix, desktop CTest, and step and replay parity. `-Preset optimized-clang`
selects Clang alone. From a PowerShell session, use
`& native/tools/verify-native.ps1 -Preset optimized,optimized-clang` to pass
both explicitly.

App and fit checks run four at a time by default. Set `-Jobs <n>` to
change the pool size. The shell smoke and its preference restart run in
sequence with the same capture directory. Automated GPU windows stay hidden
in the verifier and in plain CTest. Add `-ShowWindows` to the verifier to
inspect them on the desktop. This defaults to one matrix job, and the windows
open without activating. The rendered smokes still require a Windows desktop
session with SDL video support. Sample visible game windows with
`native/tools/watch-test-windows.ps1 -ParentId <pid> -LogPath <file>`. The
watcher exits with its window count when that process exits or on Ctrl+C.
Use `native/tools/compare-test-captures.ps1` to count pixel differences between
matching shown and hidden PNG captures.

The verifier caches the browser reference corpus under
`%LOCALAPPDATA%\WaffleDev\reference-cache`, keyed by both source trees and
the Node version. A clean matching checkout can reuse it across worktrees.
Dirty reference inputs bypass the cache. `-FreshReference` regenerates the
corpus and refreshes its cache entry when no other run is using it. UI
fixtures are regenerated every full run.
To reuse a corpus generated from matching browser and reference sources, pass
`-ReferenceDirectory <directory>` or set `WAFFLE_NATIVE_REFERENCE_DIR` for the
invocation. Supply the directory containing `traces` and `windows`. This
bypasses the cache. Replay results go into the new run directory.

Add `-Dev` to build Development and run the reload check in CTest and at the
selected window sizes. It uses `dev-clang` when Clang alone was selected and
`dev` otherwise. Add `-Package` to stage a ZIP for each selected optimized
preset, extract it, and run the version and launch checks with a system-only
`PATH`. The two switches can be combined with either mode.

Each invocation writes logs, captures, generated fixtures and `summary.json`
under its own `artifacts/verify-native/<timestamp>/`. The optimized builds
reuse their worktree-local CMake directories. A check failure is reported
with its exit status or diagnostic, and subsequent independent checks still
run. The summary records check commands, elapsed times, skips, window mode,
job count, cache outcome and whether the matrices were exhaustive. Exit `0`
means all requested checks passed, `1` means verification failed, and `2`
means Quick was given more than one preset. A Development flag rejected by
an optimized executable with usage and exit `2` passes its negative check.

A future Windows CI job would run both optimized presets, the app matrix and
all parity checks, archive the run directory on failure, and add `-Dev` for
reload coverage and `-Package` for the portable ZIP check. Native CI is
pending Cam's decision.

## Full game package

Run the following PowerShell command from the repository root in a clean checkout.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/package-windows.ps1
```

The script runs the pinned Windows bootstrap, configures the optimized build
and builds the `waffle_full_game` CMake target. Pass `-Preset optimized-clang`
to use the pinned llvm-mingw compiler. If the toolchain and configure step are
already in place, run `cmake --build --preset optimized --target waffle_full_game`
from `native/`. Dependency versions and digests are recorded in
[THIRD_PARTY.md](THIRD_PARTY.md).

Open `native/build/optimized/package/Laughing-Waffle/` or extract the adjacent
`Laughing-Waffle-win64.zip` anywhere on a Windows x64 machine and double-click
`waffle_native_game.exe`. Keep its `assets/` directory and DLLs beside the
executable. Play is offline. The first build may download tools and sources.
SDL3, RmlUi, FreeType and WebP are statically linked in the pinned builds.
The MSVC package includes the app-local Visual C++ runtime DLLs.

The package uses the optimized connected executable. CMake stages only the
native game's approved browser artwork, declared in
[`assets/browser-art.txt`](assets/browser-art.txt), alongside the RML, styles,
font and opening configuration. The app assembles its atlases from those
read-only copies. Optimized assets resolve from the executable's directory.
The game checks the staged files on startup and reports the path of a missing
or empty asset. The title shows the version and abbreviated build commit.
`waffle_native_game.exe --version` prints the version and full commit.
Normal play uses SDL's per-user directory, typically
`%APPDATA%\Laughing Waffle\Native Game\`. It stores saves in the `saves`
subdirectory and writes `preferences.json` alongside it.

Run `waffle_native_game.exe --profile-startup report.json --seed 42 --size 1120 640`
for a fresh-process startup and texture report. It presents the title, sends
New Game input, waits for the illustrated atlas, selects the capital and
exits. Texture bytes are resident RGBA8 payloads. Working set and private
bytes are process counters sampled after each screen presents.

### Local diagnostics

**Copy diagnostics** on the title screen creates a ZIP in the `diagnostics`
folder beside `saves` and `preferences.json`. It contains the retained logs,
available crash notes and minidumps, and a `preferences.json` snapshot of the
current device settings. Save files stay outside the ZIP. The game creates
and keeps the archive on the device.

On Windows, use **Open diagnostics folder** or browse to
`%APPDATA%\Laughing Waffle\Native Game\diagnostics\`. Windows unhandled
exceptions write a text note and attempt a normal minidump, including for
failures during asset loading and renderer startup. The next interactive
launch offers **Show crash folder** and **Dismiss**. The crash notice appears
once per acknowledged crash. Inspect minidumps before sharing them. They can
contain incidental stack data and module paths.

Android writes to the app-private SDL preferences directory, typically
`/data/user/0/org.waffle.nativedemo/files/diagnostics/`. To retrieve a ZIP
from the debug APK, list the folder and substitute the archive name below.

```batch
adb shell run-as org.waffle.nativedemo ls files/diagnostics
adb exec-out run-as org.waffle.nativedemo cat files/diagnostics/ARCHIVE.zip > diagnostics.zip
```

Warnings and errors also appear under the `WaffleDiagnostics` logcat tag.
Android native faults use the platform tombstone and logcat workflow.

The game retains four session logs, each capped at 256 KiB, and three recent
Windows crash reports. It writes on startup, shutdown, saves, lifecycle and
graphics recovery events. Logs identify the build and device graphics without
recording user, machine or file names. ZIP creation runs on a background worker.

### Clean-checkout proof

Run from a local repository with the revision to verify on `main`. This
creates a separate checkout with its own tool and build directories.

```powershell
$source = (Get-Location).Path
$clone = Join-Path $env:TEMP ("Waffle package " + [guid]::NewGuid().ToString("N").Substring(0,8))
git clone --local --no-hardlinks --single-branch --branch main -- $source $clone
Push-Location $clone
try {
    powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/bootstrap-windows.ps1
    powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/package-windows.ps1
} finally {
    Pop-Location
}
```

With an empty tool cache, bootstrap downloads SHA-256-pinned CMake and
Ninja archives. It also downloads the pinned llvm-mingw archive when
requested or when MSVC is absent. CMake fetches and checks the SHA-256
of five source archives on the first configure. The checked-in artwork
manifest and game fixture supply the rest of the package. RmlUi supplies the
font. The package build uses Git for the source revision and needs no
browser build or npm install. See [tool and library pins](THIRD_PARTY.md)
and [CMake download URLs](cmake/dependencies.cmake).

Extract the resulting ZIP outside the clone and launch with a system-only
`PATH` to exercise the app-local runtime files.

```powershell
$extract = New-Item -ItemType Directory (Join-Path $env:TEMP ("Waffle portable " + [guid]::NewGuid()))
$zip = "$clone/native/build/optimized/package/Laughing-Waffle-win64.zip"
tar.exe -xf $zip -C $extract.FullName
$savedPath = $env:Path
Push-Location "$($extract.FullName)/Laughing-Waffle"
try {
    $env:Path = "$env:SystemRoot\System32;$env:SystemRoot"
    .\waffle_native_game.exe --version
    .\waffle_native_game.exe --smoke --seed 42
} finally {
    Pop-Location
    $env:Path = $savedPath
}
```

Remove the temporary clone after verification. See
[N05d](WORKLOG.md#n05d---clean-checkout-and-profile-parity) for the
measured build and download record.

## Presentation demo

From `native/` launch `.\build\optimized\waffle_native_demo.exe` to explore. Drag to pan the map, use its +/− buttons
or the wheel to zoom, and select a Practice card to inspect it. The inspector
accepts wheel and finger scrolling. `--touch` routes desktop mouse presses and
drags through SDL's finger events. Escape closes the window.

From `native/`, run `.\build\optimized\waffle_native_demo.exe --bench 1200` for
JSON on stdout, or append a JSON output path. It reports time from entry to
first present and frame tails with SDL vsync set to zero while the script pans, zooms,
scrolls and visits the nested ledger. CPU frame time is elapsed frame work
through SDL submission, excluding present. Working set and private bytes are
sampled after the run. Texture estimates count live RGBA8 art/font pixel storage
and exclude driver overhead, swapchains and staging memory. These measurements
describe the Windows presentation workload.

## Presentation renderer

N02a extends the app's SDL_Renderer bridge with premultiplied PNG textures and
2D affine transforms. The map transforms its contents inside a stationary
rectangular viewport. The map and inspector use axis-aligned scissors. The
headless renderer records those calls and verifies the document requests zero
clip masks, layers or filters. The card frames supply the decorative edges.
Rounded or transformed clip boundaries would need RmlUi clip masks. Live blur
and drop shadows would need layer targets and filter passes.

SDL_GPU offers stencil and shader pipelines for those effects on D3D12 and
Vulkan. It requires matching shader binaries and explicit pass and resource
management. RmlUi 6.3's SDL_GPU sample supplies geometry, textures, transforms
and scissors, leaving masks and filters to the app. The same SDL_Renderer
bridge passed Windows smoke on the default D3D11 driver and on the `gpu`
driver with `SDL_GPU_DRIVER` set to `direct3d12` and `vulkan`. Retaining the
bridge covers this screen's requirements with the existing API. Revisit the
choice with Pixel 6 driver, frame-tail, memory and lifecycle evidence in N02b.
[SDL GPU platform requirements](https://wiki.libsdl.org/SDL3/CategoryGPU) and
[RmlUi 6.3 SDL GPU renderer](https://github.com/mikke89/RmlUi/blob/6.3/Backends/RmlUi_Renderer_SDL_GPU.h).

On the i9-10900K / RTX 3080 Windows host, three optimized 1,200-frame runs at
1120×510 put D3D11 p95 at 2.23–2.36 ms. One run each of the GPU-backed driver
gave 7.04 ms on D3D12 and 6.53 ms on Vulkan. SDL's GPU-backed renderer prefers
mailbox presentation at vsync zero. D3D12's median was near the display's
144 Hz interval, so this comparison includes presentation pacing.

The slice uses the PNG-only build of stb_image. It decodes the five existing PNG
sheets from SDL's UTF-8 file reads without adding a separate decoder library or
toolchain. The Windows demo reads the checkout's art in place. The five
cards share a full atlas upload, which accounts for about 60 MiB of estimated
texture storage in this slice.

Dependency versions and licenses: [THIRD_PARTY.md](THIRD_PARTY.md).

## Windows profile parity

| Profile | Build preset | Verification binaries |
| --- | --- | --- |
| Development, MSVC | `dev` | `waffle_parity`, connected game |
| Development, llvm-mingw | `dev-clang` | `waffle_parity`, connected game |
| Performance, MSVC | `optimized` | `waffle_parity`, connected game |
| Performance, llvm-mingw | `optimized-clang` | `waffle_parity`, connected game |
| Windows Full game | `optimized` package target | `waffle_parity` built in the package build tree, extracted connected game |

Provision Clang with `-WithClang` on an MSVC host. Configure and build each
preset from `native/` with `cmake --preset` and `cmake --build --preset`.
From the repo root, run `node native/reference/trace.mjs` once to create the
browser corpus, then run each profile through the same checks:

```powershell
$preset = "optimized" # Change per row.
$build = "native/build/$preset"
$parity = "$build/src/sim/waffle_parity.exe"
node native/reference/step-windows.mjs $parity
node native/reference/replay-windows.mjs $parity --out-dir "artifacts/native-profile-replay/$preset"
& "$build/waffle_native_game.exe" --smoke --seed 42
```

For the package row, build `waffle_parity` with
`cmake --build --preset optimized --target waffle_parity` from `native/`
in the same clone and build tree that produced the ZIP. The parity CLI
and packaged game link the same compiled core, sim and timegraph. Run the fixture
scripts with that CLI and run the smoke with the extracted game. The ZIP
contains the player executable, its assets and notices, and any runtime DLLs.

Run `ctest --preset dev --output-on-failure` from `native/` for the full
Development suite. The Debug presets allow 300 seconds per connected
smoke because they execute unoptimized forecasts. Optimized CTest budgets
use their existing limits.

After building both optimized presets, compare the forecast worker builds
from the repo root:

```powershell
node native/tools/check-forecast-compiler-parity.mjs `
    native/build/optimized/src/sim/waffle_parity.exe `
    native/build/optimized-clang/src/sim/waffle_parity.exe `
    artifacts/native-forecast-parity
```

The check uses seeds 42, 1867 and 7 with the longevity fixture settings.
Each worker compares all 32,001 per-second summary digests and restored
state digests at the 501 fixed anchor seconds against the same serial
oracle through year 1,000.
