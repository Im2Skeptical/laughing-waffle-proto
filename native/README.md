# Native game runtime

## Accepted direction

Cam selected a game-specific runtime built on **C++ + SDL3 + RmlUi** in the
architecture discussion on 13 November 2026. Windows and Android are the first
installed targets; the Pixel 6 is the phone performance floor. Browser delivery
is deferred. This directory is the home for the successor, developed alongside
the independently playable browser game.

Reuse the existing artwork and intended gameplay/interactions. Design the native
implementation afresh: the JavaScript/Pixi implementation is a behavioral
reference, not a required architecture or a dependency of the native executable.
Differences between intended rules and observed bugs must be recorded explicitly.

Port design and verification: [ARCHITECTURE](ARCHITECTURE.md).

**Current state:** The connected game packages locally for Windows and Android.
It includes the illustrated Atlas, Settlement, Life Map and forecast inspection.
Start with the [agent instructions](AGENTS.md) and the [work plan](WORKPLAN.md).

## Windows build

Use 64-bit Windows with Git, PowerShell, `curl.exe` and `tar.exe`. Use Node.js
24 for the browser reference fixtures and the full CTest suite. For MSVC,
install the Visual Studio Build Tools C++ desktop workload with the Windows
SDK and Visual C++ redistributable files. The bootstrap uses the installed
MSVC toolset and SDK. It can also provision the pinned llvm-mingw compiler.

From the repository root in PowerShell:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/bootstrap-windows.ps1
. native/tools/env.ps1
Set-Location native
cmake --preset dev
cmake --build --preset dev
ctest --preset dev --output-on-failure
.\build\dev\waffle_native_demo.exe --smoke
cmake --preset optimized
cmake --build --preset optimized
ctest --preset optimized --output-on-failure
.\build\optimized\waffle_native_demo.exe --smoke
```

`bootstrap-windows.ps1` only fills `native/.tools`, which git ignores. It
downloads CMake and Ninja. It does not install them for the machine. If
`vswhere` finds Visual Studio Build Tools, that MSVC is the compiler and
the default bootstrap skips llvm-mingw. Pass `-WithClang` to provision the
two Clang presets on an MSVC host. If MSVC is absent, bootstrap downloads
the same pinned llvm-mingw UCRT toolchain and the default presets use it.
`env.ps1` imports `vcvars64` or the llvm-mingw binaries into the current
PowerShell process only.

`--smoke` checks mouse and SDL finger input, nested inspection and scroll
restoration, clipped map readback, counters, and window resize, then exits.
Add `--capture <existing-directory>` to save the overview and ledger as BMPs.
The three headless tests cover the RmlUi document, UTF-8 RML/font paths, map
camera math, and frame-time percentiles. They run without a window or SDL.
Fetched dependencies build under each preset's binary directory.

### Pre-integration verification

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

### Full game package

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

#### Local diagnostics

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

#### Clean-checkout proof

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
[N05d](WORKPLAN.md#n05d---clean-checkout-and-profile-parity) for the
measured build and download record.

### Presentation demo

Launch without arguments to explore. Drag to pan the map, use its +/− buttons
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

### Presentation renderer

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

## Test on your phone

On the Windows PC, run this from the checkout in PowerShell with Node.js on PATH.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone-build.ps1
```

1. Keep the PowerShell window open. On the Pixel, connect to the same local
   network as the PC and open the printed URL. The page shows the version,
   commit and build time.
2. Tap **Download APK**, then open the APK from your browser's **Downloads**.
3. Tap **Install** for a first install or **Update** if the game is already
   installed. Leave the old install in place to keep your saves. Open the game
   and check the version and commit on the title screen.

If Android blocks the app that opened the APK, tap **Settings** on the prompt
and enable **Allow from this source**. Go back to the installer and tap
**Install** or **Update**. You can also find the permission under
**Settings → Apps → Special app access → Install unknown apps**. [Pixel Help](https://support.google.com/pixelphone/answer/7391672)

If the installer still refuses the update, leave the existing game installed
and note the exact error. For a signing conflict, rebuild with the same
project-local signing key used for the installed APK. [Android app signing](https://developer.android.com/studio/publish/app-signing#considerations)

The server uses port 5200 and stops with **Ctrl+C**. If Windows Firewall
prompts, allow Node.js on private networks so the phone can reach the page.
Use `-Port <number>` if that port is busy. Use `-BuildOnly` to build the named
APK without starting the server. The script prints the APK path.

### Optional USB or wireless debugging

With Android SDK Platform Tools available, enable **USB debugging** in the
phone's Developer options, plug it in, and accept the debugging prompt. For
Wi-Fi, enable **Wireless debugging**, select **Pair device with pairing code**,
and run these commands from the checkout. Enter the pairing code at the
`adb pair` prompt. If ADB doesn't find the phone automatically, use the
address and connection port on the main Wireless debugging screen.

```powershell
$adb = 'native/.tools/android-sdk/platform-tools/adb.exe'
& $adb pair '<phone-ip>:<pairing-port>'
& $adb devices -l
# If the phone is missing from the list:
& $adb connect '<phone-ip>:<connection-port>'
```

Once the phone is listed as a device, append `-Install` to the phone build
command. It installs the update with `adb install -r` and opens the game.
Add `-Serial <serial>` to select your phone if several devices are connected.
See [Android's ADB setup guide](https://developer.android.com/tools/adb#connect-to-a-device-over-wi-fi).

## Native cases

A case captures the displayed GameState and the Atlas, Settlement tab or
Life Map node that was open. It carries the source version and commit, second,
seed, RNG, and content and snapshot digests. Reopening creates a paused,
disposable run with save-slot writes disabled. Use a Development executable
or APK built from the case's source revision.

Open **Developer tools** from the title or from **Save & menu** during play.
Choose a starter, use **Open case** to select a JSON file, or enter a world
seed for a disposable run. **Copy case/build details** includes the build
identity and the case's second, panel and digests when a case is active.
On Android, **Opened from a link** keeps the five most recent distinct LAN
cases available while the app is running.

On Windows, build with the `dev` preset. Press **F6** in the game to capture
the displayed moment, including a loaded forecast second. The capture appears
in `artifacts/native-cases/`. To export from a seed or compatible browser
`--load` JSON, or reopen and capture evidence in a fresh process, run from
the repository root:

```powershell
$game = 'native/build/dev/waffle_native_game.exe'
& $game --make-starter-cases artifacts/native-cases
& $game --seed 42 --export-case artifacts/native-cases/forecast.waffle-case.json --case-second 6 --case-panel settlement --case-tab census --case-label 'Capital Census'
& $game --case artifacts/native-cases/forecast.waffle-case.json
& $game --case artifacts/native-cases/forecast.waffle-case.json --case-check --capture artifacts/case-reopen
```

The export panel names are `atlas`, `settlement`, `life-map` and
`life-decision`. Use `--case-region ID` for a specific region and
`--case-node ID` for a specific Life Map node. Settlement defaults to the
capital and `overview`. Use `--case-tab census` for Demographics.
The generator ships seed 42 Atlas, Capital Census
and the founder's open Practice Reform.

Run `powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone-build.ps1 -Dev`
to serve both APKs and the case list. Install **Laughing Waffle Dev** alongside
the player app, then tap **Open on phone** on the private LAN address printed
by the script. Case links point to the IP and port that served the install
page. To open a bundled case offline, touch and hold the Dev app icon and
choose one of the three shortcuts.

When reporting a native case, include its file path, the LAN page link, the
expected authoritative second and panel, and a screenshot from a fresh reopen.
Use a case filename ending in `.waffle-case.json` to list it on the LAN page.

## Android Full game debug package

From the repository root in PowerShell:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/bootstrap-android.ps1
# For an x86_64 emulator:
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/bootstrap-android.ps1 -Abi x86_64
```

The script downloads and verifies pinned JDK/SDK/NDK and build tools into
ignored `native/.tools`, accepts SDK licenses in that local SDK, generates a
local debug key, and builds the optimized connected game as `libmain.so`.
`tools/android-stage.ps1` stages the same [UI](assets/game-ui.txt) and
[artwork](assets/browser-art.txt) used by the Windows package, plus the font
and opening configuration, under ignored `native/build/android-assets/`. The
package reuses the source PNG sprite sheets and WebP terrain atlases. The
game loads these local assets through `gameAssetPath()` and SDL's Android
asset manager. Play works offline. The title shows the native version and
abbreviated source commit. Diagnostics record the full commit. Android uses
the root `package.json` version as its version name and orders player updates
by the major, minor and patch numbers. The minor and patch fields each support
values through 999. Legacy APKs used version code 1. The dev flavor keeps a
fixed version code (2000000000) so switching to an older branch's build is
never a downgrade.

Each invocation builds the `player` flavor (`-Dev` builds `dev`) at
`native/android/app/build/outputs/apk/<flavor>/debug/app-<flavor>-debug.apk` and
copies the verified APK to `artifacts/native-android/<abi>/app-debug.apk`
alongside the asset inventory and signature report. Use `-OutputDirectory`
to direct the copy and logs elsewhere. `-SetupOnly` stops after the toolchain,
staging and signing setup (`phone.ps1` uses it).
First setup needs network access and several GB of disk space. An existing native
workspace cache can be reused with `-ToolsRoot <absolute-path-to-native/.tools>`;
the selected tools path is recorded only in ignored `android/local.properties`.
A worktree can also link `native/.tools` to the primary checkout's cache.
Set `WAFFLE_ANDROID_GRADLE_HOME` to use a separate writable Gradle cache.

Use the SDK's `adb` with the matching booted device or emulator. Android
API 31 is the minimum, with compile/target API 35. The default APK is arm64.

```powershell
$adb = 'native/.tools/android-sdk/platform-tools/adb.exe'
$serial = 'emulator-5554' # Use the matching serial from adb devices -l.
$activity = 'org.waffle.nativedemo/.WaffleActivity'
& $adb -s $serial install -r artifacts/native-android/x86_64/app-debug.apk
& $adb -s $serial shell am start -W -n $activity
```

For the debug connected smoke, force-stop the activity and launch it with
`--ez waffle_smoke true`. It runs the desktop connected smoke with seed 42
and writes its captures to an app-private cache directory. The `WaffleSmoke`
logcat tag reports the exit status and capture directory. The normal launch
opens the title and keeps saves in the app's internal files directory.

For the emulator timegraph benchmark, configure the CMake `android` preset
for x86_64 in a separate build directory, then run the harness with `-Emulator`.
The arm64 preset and the harness without `-Emulator` remain the phone path.

```powershell
. native/tools/env.ps1
Push-Location native
cmake --preset android -DANDROID_ABI=x86_64 -B build/android-x86_64
cmake --build build/android-x86_64 --target waffle_parity
Pop-Location
& native/tools/benchmark-android-timegraph.ps1 -Emulator -Serial $serial
```

See [N05c](WORKPLAN.md#n05c---android-full-game-package-and-emulator-validation)
for the emulator results. Physical Pixel 6 Pro validation remains open.

### Phone iteration

Two apps install side by side. Both pack every asset and follow the root
`package.json` for their version name:

| Flavor | Package | Launcher name | Notes |
|---|---|---|---|
| `player` | `org.waffle.nativedemo` | Laughing Waffle | The regular game. Offline, and the build for honest startup and memory timings. |
| `dev` | `org.waffle.nativedemo.dev` | Laughing Waffle Dev | Developer cases and links (above). Reads UI and art from `/sdcard/Android/data/org.waffle.nativedemo.dev/files/overlay/` first, and pulls builds from the desktop. |

`android-stage.ps1` writes ignored `native/build/android-assets/base/` (UI, font,
opening config) and `art/` (shared artwork, read-only), and Gradle packs both
into each APK. In the dev flavor (`WAFFLE_ASSET_OVERLAY`), each relative asset
read checks the overlay first and falls back to the APK. Saves stay per app.

A branch can add `native/build-profile.json` with a `title` (up to 40
characters), an optional `note` (up to 160), and a `newGame` of `standard` or
`regional-stages`. With a Regional Stages profile, both apps and the Windows
build show the prototype title and open the Regional Stages slot book when
you choose **New game**. In Dev, **Developer tools → New game · Standard rules**
opens the standard slot book with the seed you enter there. With a standard
profile or no profile file, **New game** starts the standard rules and
Developer tools offers **New game · Regional Stages**. Windows automation can
pin the title button's ruleset with `--new-game-ruleset standard`.

`tools/phone.ps1` deploys the dev app over adb and picks the fastest lane. It
reads the phone's `overlay/deploy.json` and redeploys only the stale lanes:

| Lane | Inputs | Action |
|---|---|---|
| `code` | `native/src`, `native/cmake`, `CMakeLists.txt`, `build-profile.json`, `android/` Gradle/Java/resources, `package.json` | Regenerate the starter cases, incremental `assembleDevDebug` on the Gradle daemon, then `adb install -r` |
| `ui` | staged `base/` | Push only the changed files |
| `art` | staged `art/` | Push only the changed files (everything on first deploy or beyond 24 changes) |

```powershell
# Sync every stale lane, restart the dev app, capture its log.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1
# Compare local inputs with the phone; changes nothing.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1 -Lane status
# One lane only (-Force redeploys even when it matches).
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1 -Lane art
# Build, archive and install the player app.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1 -Lane player
# Wireless debugging: pair once, then connect with the port the phone shows.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1 -Pair <ip>:<pair-port> -NoLaunch
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1 -Connect <ip>:<port>
```

The starter cases come from `native/build/dev/waffle_native_game.exe
--make-starter-cases`; the script builds the Windows game once if it is
missing. `-Lane launch` restarts the dev app and `-Lane logs` captures its log.
Each run writes `gradle-*.log`, `logcat.txt` (filtered), `logcat-full.txt` and
the pushed `deploy.json` to `artifacts/phone/<timestamp>/`. The run exits 1
when the app is not running after `-LogSeconds` (default 10) or its log shows a
fatal error. Player APKs are archived as
`artifacts/phone/apks/v<version>-<code>-<art>-player.apk`. The dev title
screen shows the build title and version, with the channel, branch, commit and
deployed lane hashes below.
Uninstalling either app deletes its saves, so the script never uninstalls.
Stop Huawei HiSuite before using adb; it holds the interface.

Wireless debugging works only while the phone is on Wi-Fi. Over Tailscale, use
the phone's tailnet address with `-Connect`. On mobile data use the desktop
updates below, not adb.

Screen fit: Android reports only the display cutout as unsafe
(`WaffleSurface`); SDL's default also counted the gesture edges and system bars.
Each change of window size or safe area is logged as
`Viewport <w>x<h> px, <ratio> px/dp, safe ...`.

### Desktop updates (no cable)

The dev app can also pull builds from the always-on desktop over Tailscale (or
the LAN at home), and install the player app from them:

```powershell
# Build both apps and publish them, with UI and art, for this branch.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1 -Lane publish
# One time: serve %LOCALAPPDATA%\WaffleDev on port 5190 from a logon task.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/dev-update-server.ps1 -Install
# Task state, health, and the published and retired slots. -Remove unregisters the task.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/dev-update-server.ps1 -Status
# Hide a slot from Builds or bring it back while its objects are still available.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/dev-update-server.ps1 -Retire <slot>
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/dev-update-server.ps1 -Restore <slot>
```

Each branch publishes to its own slot. `-Slot` sets a different slot name and
`-SkipPlayer` publishes the Dev app only. Labels come from the build profile
or the readable branch name, with `Main game` for `main`. Use `-Title` and
`-Note` to override the published labels. Builds show when the source tree
had uncommitted changes.

Files are stored once by SHA-256 under `objects/`, so slots share unchanged
art. A publish cleans up objects over an hour old that no active slot lists.
Retiring moves the manifest to `retired-slots/`. Restore checks that every
object is still present. If cleanup has removed an object, republish from the
branch. Publishers and slot maintenance take turns through `publish.lock`.
Use matching `-Store <path>` and `-Port <port>` on both scripts for a separate
test store and foreground server.
The server gzips downloads when that helps. Every request needs the random key
in `key.txt`. `phone.ps1` bakes the key, the desktop's Tailscale and LAN
addresses and the code hash into its dev APKs as `assets/dev/update.json`
(Gradle `-PwaffleUpdateConfig`). Other builds, including the LAN install page's,
leave it out, so the key stays on Cam's phone.

The connection is plain HTTP. Over Tailscale, WireGuard encrypts it; the LAN
fallback is unencrypted, so use it only on a trusted home network. The phone
checks that every downloaded APK is the expected package, signed with the same
debug key as the dev app, before it installs it.

That key is `native/.tools/android-debug.keystore`. Bootstrap keeps a copy at
`%LOCALAPPDATA%\WaffleDev\signing\` and restores it if the original goes
missing. A new key means uninstalling both apps from the phone, because Android
refuses updates signed with a different key. Worktrees often link `native/.tools`
to the primary checkout as a junction. `git worktree remove --force` follows that
junction and deletes the shared tools, so `rmdir` the junction first.

APKs are published as recipes (`tools/apk-recipe.mjs`): each zip entry of 32 KB
or more is a separate object, and the rest (headers, small files, signing block,
central directory) is one small glue object. The phone rebuilds the APK from
entries it already has in either installed app or the overlay, downloads the
rest, and checks every piece and the whole file against the published SHA-256.
A code change downloads about 5 MB (gzipped `libmain.so`); an art change, only
the changed images. Android still installs the whole rebuilt APK.

When the dev app comes to the front (at most every 30 s), it compares its slot
with the desktop and offers an update:

- UI and art: every changed file is downloaded and checked (SHA-256) before
  any is placed in the overlay, then the game restarts. About a second end to
  end. If placing fails partway, the deploy record marks those lanes stale, so
  the next update or adb push redoes them.
- Code: rebuilds and installs its APK through Android's package installer, then
  restarts. On Cam's Pixel each install needs Android's confirmation, and
  Google Play Protect flags it ("Install anyway" or "Install without scanning",
  which asks for the fingerprint). adb installs skip both, so prefer `phone.ps1`
  for code when the phone is reachable.

"Not now" hides that exact build until something newer is published. Open
**Builds** from the Dev title screen or by long-pressing the Dev app icon.
The current build appears first, followed by recent publishes. **Show N older
builds** reveals slots published more than 14 days ago. Use **Play in Dev** to
switch slots or **Update** to refresh the current one. The same screen can
install or update **Laughing Waffle** from a slot's player APK. Android shows
older APKs as "older than installed" and blocks downgrades. In-app and adb
deploys share `overlay/deploy.json`.

N08b's LAN install page (`phone-build.ps1`, above) serves whole APKs to a phone
browser on the same network and is still the way to share a build with someone
whose phone is not set up for desktop updates.

## What we own

- Simulation: deterministic rules, captured content definitions, actions and
  serializable state, runnable without a window or graphics libraries.
- Time inspection: forecasting, summaries, independently restorable previews,
  scrubbing and cancellation of obsolete forecast work.
- Presentation: illustrated map composition, timegraph rendering and the
  game's UI composition in RmlUi.
- Application: loading, input routing, saves, lifecycle and build profiles.

Use established libraries for platform integration, graphics backends, text and
font handling, audio and image decoding. Add dependencies when a concrete slice
needs them. A general engine editor, custom font/layout system, bespoke graphics
driver layer and mandatory ECS are outside the initial scope.

The graphics backend remains an implementation decision. Prove Windows and
Pixel 6 compatibility, clipping, compositing and resource recovery before
committing the renderer. SDL platform support alone does not establish that a
particular GPU backend works on the target phone.

## Shared core and build profiles

All profiles use the same gameplay rules and content definitions:

- Development: diagnostics, quick builds and reloadable assets/layout/content.
- Performance: optimized simulation and rendering, timing instrumentation and
  selectable minimal/full artwork. Debug-build timings do not establish speed.
- Full game: optimized installed build with the complete local artwork package
  and offline startup.

Minimal artwork changes presentation only. Full artwork on disk does not require
all textures to be resident in memory. Keep source artwork shared with the
browser project; produce native packages under ignored native build output.
Content changes must respect captured per-run definitions and replay. Reloading
a definition is not permission to silently change an existing run's rules.

The bootstrap and CMake pin downloaded tools and libraries. Keep build
outputs and native saves separate from browser outputs and saves. Fresh
native saves are acceptable. Obsolete-save migration is outside this rebuild.

### Windows profile parity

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

### Development iteration on Windows

Build and run `native/build/dev/waffle_native_game.exe`. Development opens the
checkout's UI, artwork and opening configuration directly. The running game checks
for edits to `native/assets/ui/connected.rml` and the five RCSS files beside it
every 500 ms. It also checks the shared sprite sheets and the runtime map
atlases. **F5** reloads immediately and repacks the artwork on a background
thread. The current screen, selection, viewed second and scroll positions stay
in place. Retain the existing control IDs, element types and data bindings
when rearranging the RML. Scroll offsets are clamped if the edited content
becomes shorter. Art sources remain shared with the browser.

Edit `native/assets/ui/presentation.json` for the shared glossary and named
help topics. Help uses a control's `data-id` as the topic key. These edits show
up in the open inspector and help panel. Card descriptions and other fields in
the opening `gameConfig` are captured by each New Game. The development build
shows a New Game notice when `native/reference/fixtures/seed-1/state-0.json`
changes. Existing saves and forecasts continue to use their captured definitions.

**F8** toggles the development overlay. It measures application update, time
spent in RmlUi updates that include layout, render submission and the preceding
present. It also shows the latest successful preview request-to-ready latency,
published forecast coverage, estimated resident texture bytes, RmlUi update
count and control ID cache misses. The optimized presets read these assets
on launch. They compile out the file polling, reload hotkey and diagnostics.

`ctest --preset dev -R connected_dev_reload --output-on-failure` edits temporary
asset copies in a run scrubbed to second 8. See the [N05b results](WORKPLAN.md#n05b---development-iteration-loop)
for build and reload timings.

## First playable target

Regional map -> settlement -> inspect/change a Practice -> forecast -> scrub
the result, using existing artwork and representative simulation work.

The first milestone must exercise long text, nested inspection, scrolling,
touch, map layers/clipping and changing numbers. A sprite demo or a synthetic
simulation alone cannot establish that this game's runtime is viable.

Success means:

- Deterministic behavior and authoritative replay, with cross-platform fixtures.
- A 60 FPS interaction target on Pixel 6 while forecasting, measured with frame
  time tails and input-to-visible scrub latency rather than average FPS alone.
- Separate measurements for full opening forecast and random-access restore.
- Measured CPU/GPU memory, cold/warm startup and sustained thermal behavior.
- Offline startup, reliable save/load and Android background/resume recovery.
- A practical edit/build/run cycle on Windows and Android.

Precise latency and memory budgets need a baseline and are an early work item,
not measured achievements. Smooth scrubbing takes priority over forecast reveal
speed or horizon. The existing full-opening-forecast requirement remains in
force; the long-horizon near-instant forecast goal is aspirational.

## Performance handoff between runtimes

Browser performance work and the native rebuild share workloads, behavioral
contracts and engineering findings. Keep implementation choices and timing
claims specific to the runtime being measured.

Before browser performance work, including a hillclimb, read the native scope
above and the relevant item in [WORKPLAN.md](WORKPLAN.md). Before native
simulation, time-inspection or performance work, consult the relevant browser
performance reports and PRs. Start timegraph investigations with the
[guardrails](../docs/timegraph-optimisation-guardrails.md), which link the
existing measurements; follow only references relevant to the bounded task.

For each substantial finding, add a short **Cross-runtime handoff** to the
existing performance report, hillclimb final pack or PR. Include:

- Evidence: source revision, reproducible workload/commands and correctness
  checks. Link existing harness/proof artifacts for seed, captured configuration,
  actions, horizon, device/build and measurement details instead of duplicating them.
- Applicability: the algorithm or contract the other runtime can use, a
  runtime-specific result, or an explicitly untested hypothesis. Explain the
  relevant ownership, invalidation, ordering or replay constraint.
- Next use: the affected native work item or browser subsystem and the smallest
  validation needed there. Link a reusable fixture or regression when available.

One paragraph with links is enough for a small finding. Keep this handoff in the
existing evidence/task record; WORKPLAN remains the native status index and
PRs own task scope. Browser-only improvements remain worthwhile and
can finish independently of native work.

When consuming a finding, link it from the native task/session record and state
whether it is adopted, needs a fresh measurement, or is inapplicable, with a
reason. Feed native discoveries relevant to the browser back into the shared
report or a linked browser PR. This is a handoff of evidence, not a requirement
to preserve JavaScript architecture or share implementation code.

Preserve the source revision of behavioral fixtures and separate observed bugs
from intended rules. A performance-only change must retain the expected semantic
state, RNG and replay results. Record intentional rule changes separately before
refreshing expectations. Browser timings, prepared-start gains and desktop CPU
throttling do not establish native or physical Pixel 6 performance; validate
native gains with optimized native builds on the stated hardware.

## Authority and evidence

This page records the selected direction. The [work plan](WORKPLAN.md) owns
execution status; [AI context](../ai/ai-context.md) owns current invariants.
[Game design](../docs/game-design.md) and [aesthetic/UX guidance](../docs/aesthetic-ux-design.md)
own intent. Read [timegraph guardrails](../docs/timegraph-optimisation-guardrails.md)
and its required references before simulation/timegraph work.

Earlier research explains the choices, but its tentative engine recommendations
do not override the accepted stack:

- [Focused runtime/library options](../docs/research/focused-2d-runtime-options.md)
- [Firsthand custom-runtime accounts](../docs/research/custom-runtime-developer-experience.md)
- [Axmol support and experience](../docs/research/axmol-maintenance-experience.md)
- [Earlier clean-rebuild assessment](../docs/research/clean-rebuild-assessment.md)

## Resuming later

Assign a session: **"Continue the native runtime from native/AGENTS.md; complete
the next ready work item and leave a verified handoff."** Add a time/compute
budget if desired. This workspace does not schedule agents or consume spare
usage automatically. Each invocation takes one bounded item and records its
result so another session can resume.
