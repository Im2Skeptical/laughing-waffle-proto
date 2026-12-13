# Native game

Windows and Android share a C++20 simulation, SDL3 renderer and RmlUi
interface. The browser supplies reference behavior and art. Installed builds
play offline. See [architecture](ARCHITECTURE.md), [work plan](WORKPLAN.md)
or [source map](../ai/repository-map.md).

| I want to | Start here |
| --- | --- |
| Run the game on Windows | [Build from source](#windows-build) or [package a ZIP](#full-game-package) |
| Try a phone build | [First install](#test-on-your-phone), [adb](#phone-iteration), [Dev Builds](#desktop-updates-no-cable) |
| Reproduce a moment | [Capture or open a native case](#native-cases) |
| Iterate on visuals | [Windows reload](#development-iteration-on-windows) and [phone sizing](docs/layout-parity.md) |
| Check a change | [Verifier](#pre-integration-verification), [parity](reference/README.md), [performance](#performance-handoff-between-runtimes) |
| Investigate a crash | [Local diagnostics](WINDOWS.md#local-diagnostics) |

Start commands in PowerShell at the repository root unless a command
changes directory. See [dependency pins and licenses](THIRD_PARTY.md).

## Windows build

Use 64-bit Windows with Git, PowerShell, `curl.exe` and `tar.exe`. Use
Node.js 24 for the browser fixtures and full test suite. With Visual Studio
Build Tools, install the C++ desktop workload, Windows SDK and redistributables.
The bootstrap uses MSVC when available and provisions llvm-mingw otherwise.
Pass `-WithClang` for the full two-compiler verifier on an MSVC machine.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/bootstrap-windows.ps1 -WithClang
. native/tools/env.ps1
Push-Location native
cmake --preset dev
cmake --build --preset dev
ctest --preset dev --output-on-failure
.\build\dev\waffle_native_game.exe
Pop-Location
```

Tools live in ignored `native/.tools`. The environment script affects only
that PowerShell process. Substitute `optimized` for `dev` throughout for
performance testing. The [presentation demo](WINDOWS.md#presentation-demo)
uses a different executable.

### Pre-integration verification

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1
```

The default runs both optimized compilers, CTest, CLI and parity checks,
cross-compiler forecast comparison and the main app and fit matrices.
Use `-Quick` while iterating, `-Dev` for reload and `-Package` for ZIP checks.
Look for exit 0 and `artifacts/verify-native/<run>/summary.json`.
See [verifier options and cache](WINDOWS.md#pre-integration-verification)
for preset selection, visible windows, job count and fresh references.
Passing on Windows leaves physical phone performance unmeasured.

### Full game package

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/package-windows.ps1
```

Open `native/build/optimized/package/Laughing-Waffle/waffle_native_game.exe`
or extract the adjacent ZIP. Keep the assets and DLLs with the executable.
Use `--version` to check the version and commit. See [packaging and clean
checkout checks](WINDOWS.md#full-game-package).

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

Add `-Dev` for the Development APK and case page. For a connected device
see [adb pairing and install](ANDROID.md#optional-usb-or-wireless-debugging).

### Phone iteration

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1 -Lane status
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1
```

Status reports differences. The second command updates stale code, UI and
art on the attached Dev app and restarts it. Use `-Lane player` to build
and install the player app. See [lanes and build profiles](ANDROID.md#phone-iteration)
or [APK and emulator setup](ANDROID.md#android-full-game-debug-package).

### Desktop updates (no cable)

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1 -Lane publish
```

This publishes both APKs and assets to the local desktop store. Use **Builds**
from the configured Dev app's title or launcher shortcut. For first-time
server setup, signing keys, slot management and network access, follow
[desktop updates](ANDROID.md#desktop-updates-no-cable).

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

## Shared core and build profiles

Development provides diagnostics and authoring conveniences. Optimized
builds are for measurement and packaging. Both use the same simulation.
The optional [branch profile](ANDROID.md#phone-iteration) selects the
title's default ruleset independently of compiler preset. With no profile,
**New game** starts standard rules. Development offers the other ruleset
in **Developer tools**. On main that is [Regional Stages](proto/regional-stages/DESIGN.md).

### Development iteration on Windows

Build and run `native/build/dev/waffle_native_game.exe`. Development opens the
checkout's UI, artwork and opening configuration directly. The running game checks
for edits to `native/assets/ui/connected.rml` and the [registered styles and fragments](src/app/connected_layout.hpp)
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
asset copies in a run scrubbed to second 8. See the [N05b results](WORKLOG.md#n05b---development-iteration-loop)
for build and reload timings.

## Performance handoff between runtimes

For simulation, time inspection or performance work, start with the
[timegraph guardrails](../docs/timegraph-optimisation-guardrails.md).
Reuse relevant [browser measurements](../docs/research/) and fixtures.
Keep the frozen browser unchanged. Record whether an earlier result applies
to native, needs new measurement or depends on browser implementation details.

For a substantial finding, add a short **Cross-runtime handoff** in the report
or PR. Give the revision, build, hardware, seed, captured settings, actions,
horizon, command and correctness checks, or link the fixture. Explain what
transfers, which ordering or invalidation constraints matter, and the
smallest test in the other runtime. Record browser defects in the
[work plan](WORKPLAN.md).

Use optimized native builds. Measure forecast and restore separately, plus
frame time tails and input-to-visible latency under load. Check startup,
memory, heat and background recovery on the physical phone. Aim for 60 FPS
on Pixel 6 and keep scrubbing responsive before extending the horizon.
[Latency fixture](docs/input-latency-fixture.md) · [Performance priorities](ARCHITECTURE.md#priorities)
