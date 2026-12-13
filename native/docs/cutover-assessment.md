# Native cutover assessment

This is the assessment at the listed revisions. Native is now the active
game. For current phone testing and update tooling use the
[work plan](../WORKPLAN.md) and [Android guide](../ANDROID.md).

## Summary

Native covers the ordinary game from a fresh opening through Vassal succession,
settlement and Shop decisions, read-only time inspection and the end of a run.
Windows has a verified offline ZIP. The native app opens the atlas faster in
the desktop tests and completes the long forecast in about half a second with
same-frame scrubs. The browser keeps the existing link-based access and release
path.

The Windows evidence supports evaluating a desktop beta. A replacement that
serves phone players still needs a full-art physical-device run. Release
signing, updates, reproducible builds and support also need owners. Cam can
choose a rollout independently of the coverage milestone. Coverage includes
N04z and N04aa. The baseline performance and package measurements use `44043640`
(v1.1.91). [N06 scope](../WORKLOG.md#n06---expand-coverage-and-assess-cutover-pending-n05)

## Player coverage

These are inventory rows. Journal rows overlap the screens that expose their
actions. The ordinary player subtotal excludes developer and legacy rows.
[Coverage inventory](coverage-inventory.md)

| Area | Done | Partial | Missing |
| --- | ---: | ---: | ---: |
| Entry, saves, menus and guidance | 8 | 0 | 0 |
| HUD and atlas | 15 | 0 | 0 |
| Settlement and cards | 12 | 0 | 0 |
| Vassal selection, Life Map and Shop | 13 | 0 | 0 |
| Ordinary journal actions | 15 | 0 | 0 |
| Time controls, forecasts, outcome and feedback | 11 | 0 | 0 |
| **Ordinary player subtotal** | **74** | **0** | **0** |
| Excluded journal actions | 0 | 0 | 4 |
| Excluded developer and legacy surfaces | 0 | 0 | 4 |

No player-facing inventory row remains Partial. N04aa closed the atlas gap
with directional mountain contacts, material foundations, road and bridge
stencils at close zoom, and viewed-time ferries. N04z closed the Stock
animation gap by restoring the previous batch with a cancellable background
request after a scrub settles. Device coverage is a separate question.
Install, touch, safe areas, the system file picker and
resume could block a phone player if they fail. The excluded actions are
direct legacy Practice install and uninstall, debug cap and debug slot
overrides. Excluded surfaces cover developer labs, the live workshop,
browser-only diagnostics and test links, and archived boards and save formats.
[Native relief](../src/app/connected_terrain.cpp),
[native packet rendering](../src/app/connected_crests.cpp),
[browser packet gate](../../src/views/ui-root/edge-transfer-scrub-gate.js),
[N04aa atlas evidence](../WORKLOG.md#n04aa---atlas-composition-fidelity),
[N04z Stock packet recovery](../WORKLOG.md#n04z---transfer-packets-at-an-overwritten-stock-boundary)

## Performance evidence

### Desktop baseline harnesses (N06a)

Windows 11 Home, Intel Core i9-10900K, GeForce RTX 3080 and 32 GiB RAM.
This was a shared machine with concurrent builds. Reports use the median
of repeated runs and give the minimum to maximum across runs. Times are in
milliseconds unless noted. Frame p50 is the median, and p95 and p99 describe
the slower frames. Working set measures resident process memory. Private
bytes measure committed memory private to the process.

| Measurement | Native Windows | Chromium on Windows |
| --- | --- | --- |
| Full 1,000-year forecast | **542.7** (488.1–553.8) for 32,000 simulated seconds, with the app rendering and accepting scrubs | The stock browser probe ended at second 1,146, with terminal coverage in **2,980.8** (2,679.0–3,180.5) from the first worker request. Its run is shorter and uses a different world. |
| Frame p50 / p95 / p99 | **4.88 / 5.62 / 5.92** (3.86–4.95 / 4.35–5.92 / 4.72–6.74) during forecasting | **7.90 / 8.50 / 31.10** (7.80–7.90 / 8.50–8.50 / 31.00–31.90) during forecast, reveal and the settled tail |
| Scrub latency and frames | p95 **5.62** (4.35–5.92) from request to SDL present while forecasting. All **348** measured loaded scrubs took **one** harness frame. | p95 **55.10** (52.30–60.10) for restore plus forced render after reveal. All **60** requested seconds matched. Presented-frame count is unmeasured. |
| Startup to interactive | **1,729** (1,216–1,848) from process entry to the accepting title. First illustrated atlas **2,845** (2,310–2,944). | **2,860** (2,327–3,107) from page navigation to the accepting title. Atlas after the guided opening **86,711** (83,563–89,388). |
| Atlas memory | **198** (198–199) MiB working set and **259** (259–260) MiB private. Estimated texture payload **33.7** MiB in each run. | Across Chromium processes, **2,516** (2,459–2,743) MiB working set and **3,153** (3,037–3,342) MiB private. |

The long native workload uses the seed-1 longevity config, with slower Moon
phases and a higher Monster expansion threshold, then stages a Practice
reorder. It times publication of the replacement forecast for 32,000
simulated seconds. The normal game calendar puts that horizon at 1,000 years.
The browser timegraph harness exercises its shipped forecast and reveal on a
debug opening fixture. Its animation callback interval has display pacing.
The native benchmark records application work through SDL present with
vertical sync off. The browser's synchronous scrub probe times restore plus
forced render on revealed data. Its script has no compositor timestamp or
frame count for that operation. These measurements establish how each harness
behaves on this desktop. The shared test below uses consistent input and
timeline boundaries. The browser's synchronous scrub p95 exceeded the
guardrail probe's 33 ms threshold in each run. Its steady animation callback
maximum ranged from 39.1 to 92.7 ms against the 50 ms probe threshold.
The startup tests use fresh processes and different seeds. The browser's
atlas mark includes the opening tour. The native mark waits for the forecast
and illustrated terrain.
[Architecture priorities](../ARCHITECTURE.md#priorities),
[browser timegraph guardrails](../../docs/timegraph-optimisation-guardrails.md)

The browser validator rejected the native longevity fixture's two stress
settings. On a seed-1 fixture with settings accepted by both runtimes, the
native headless forecast published 32,000 seconds in **659.6 ms**
(652.5–726.6). The browser's JavaScript projection code covered the same
32,000 seconds in **191.3 s** in a single Node run during build contention.
Node runs the browser's stepping, summaries and anchor serialization. Worker
transport, cache retention, reveal and rendering are outside that timing.
Treat it as a scale check. A full 1,000-year forecast in the installed browser
game remains unmeasured.

**Cross-runtime handoff.** Preserve the guardrail that revealed coverage bounds
scrubbing. Time compute completion, reveal completion and the first visible
frame independently when building a shared test. Seed 42 at second 2 has
consecutive Stock batches and exercises packet recovery independently of the
foreground scrub.

### Shared scrub fixture (N06b)

The full-art atlases use one GameState v53 opening with the ordinary seed-42
settings and an empty action journal. Each runtime displays the same
settled 0–5634 s timeline in a 1120 × 640 window or viewport. The 48
synthetic pointer moves include three visits to the overwritten Stock
boundary at second 2. The measurement covers the first frame showing
the restored second during the held drag.

The SDL measurement runs from the mouse-motion event timestamp through
the return of the first correct `SDL_RenderPresent`. Chrome starts at the
DOM pointer-event timestamp and records the first animation callback after
the correct Pixi stage draw. The compositor trace can also identify
presentation feedback for that draw. Both clocks start at software input.
The physical display panel is outside the measurement boundary.
[Fixture and desktop/Pixel commands](input-latency-fixture.md)

Five alternating Windows runs per runtime each restored all 48 requested
seconds. The shared machine ran Windows 11 Home build 26200 on an i9-10900K,
RTX 3080 and 32 GiB RAM while other builds and tests ran. Native used MSVC
`optimized`, D3D11 and vsync interval 1 at 144.01 Hz. Headed Chrome
158.0.8127.88 used ANGLE/D3D11 and normal compositor pacing at DPR 1. Its
1104 × 492 canvas backing buffer sat inside the 1120 × 640 viewport. Native
rendered 1120 × 640. Chromium tracing matched all 240 inputs to presentation
feedback. The first pair was a pilot before trace capture was enabled.

Each cell is the across-run median of the indicated percentile, with the
minimum and maximum across the five runs in parentheses. The nearest-rank
p99 is the highest sample in each 48-move run.

| Input endpoint | p50 (ms) | p95 (ms) | p99 (ms) | Application frames p50 / p95 / p99 |
| --- | ---: | ---: | ---: | ---: |
| Native SDL present return | **13.71** (13.50–13.76) | **14.03** (13.95–15.81) | **14.54** (14.04–28.86) | 2 / 2 / 2 |
| Chrome compositor presentation | **223.88** (191.83–251.53) | **283.44** (246.12–306.81) | **418.71** (352.18–440.45) | 1 / 1 / 1 |
| Chrome next animation callback | 220.30 (188.40–244.70) | 274.40 (248.20–300.30) | 411.80 (344.10–438.50) | Same stage draws |

At these endpoints Chrome took **16.3×** as long at p50 and **20.2×** at p95.
The ratio covers this full-atlas held drag. SDL returns from the present
call before any further Windows composition, while Chrome uses compositor
presentation feedback. An application frame can span several display
refresh intervals. Chrome drew all targets in its first application frame
after input. Native restored 109 in one frame and 131 in two.

| Pacing and process memory | Native Windows | Chrome on Windows |
| --- | ---: | ---: |
| Frame spacing p50 / p95 / p99 (ms) | 6.95 / 7.11 / 7.17 | 7.80 / 218.20 / 268.70 |
| Settled working set (MiB) | 190.3 (185.7–195.8) | 2586.1 (2552.2–2665.6) |
| Settled private bytes (MiB) | 236.4 (231.2–241.8) | 2706.7 (2597.7–2839.6) |

Frame spacing is time between successive SDL presents or Pixi stage draws.
Native memory covers its single process. Chrome sums the browser,
renderers, GPU process and other helpers reported by DevTools. Shared
pages can appear in several Chrome working sets. GPU residency and peak
memory are outside these samples.

**Cross-runtime handoff.** Use this fixture to check the first restored
frame separately from forecast construction, reveal, or Stock recovery
after release. The illustrated browser's long stage draws dominate the
traced input-to-presentation times. The median draw-to-feedback p50 was
6.39 ms. Test a physical Pixel with the same
fixture before applying the desktop ratios to phone cutover. Raw runs and
compositor traces are in `artifacts/n06b/final/`.

### Phone and emulator

The current full-art Pixel 6 Pro app run is pending. The earlier v53 phone
session did run the headless native core over USB. Its seed-1 longevity
forecast covered 32,000 simulated seconds in 296–362 ms over three runs and
its 2,048-second native hash stream matched Windows byte for byte. That run
used an earlier build and exercised simulation and restore. Current
full-art frame tails, input-to-visible latency, memory, startup, touch,
thermal behaviour and graphics recovery remain open. Desktop emulation can
check Android install and interaction paths. A physical phone is needed for
the app's GPU, memory and thermal evidence. [Physical-device handoff](../WORKLOG.md#handoff)

## Correctness evidence

| Check | Evidence at the review baseline |
| --- | --- |
| Step parity | The native runtime starts at a browser checkpoint and advances the same seconds. The two optimized Windows x64 compilers, MSVC and Clang, matched 30 windows and 153 comparisons with zero masked paths. |
| Replay parity | The same Windows compilers matched 34 action journals, 18 accepted action kinds and 252 checkpoints. The test uses continuous play, rebuild from an intermediate checkpoint and rebuild from the initial state. The 55 expected rejections also matched without state changes. The frozen reference came from browser revision `9123ed72` and GameState v53. |
| App and platform | The supervisor recorded 67 passing CTests per Windows compiler and 80 app smoke runs across the two builds. Android arm64 has the earlier physical-device digest match above. The current release-candidate cross-platform run remains open. |

The replay count includes legacy and debug actions from the journal table.
The step and replay suites cover state, RNG and authoritative history on
their fixtures. This assessment also reran all 67 optimized MSVC CTests.
App smokes exercise scripted UI flows. Input ergonomics,
layout and art comprehension, ordinary OS file-dialog interaction, audio
behaviour, application lifecycle and real GPU recovery need separate checks.
[v1.1.91 verification](../WORKLOG.md#handoff),
[compiler matrix and rejection counts](../WORKLOG.md#n05b---development-iteration-loop),
[oracle metadata](../reference/BASELINE),
[parity contract](../ARCHITECTURE.md#parity-levels)

## Platform and operations

| Area | Available | Open before wider distribution |
| --- | --- | --- |
| Windows | N05a builds an approximately 79 MiB offline x64 ZIP with local art, UI and libraries. The supervisor launched the extracted package from Temp with a Windows-only PATH and passed installed smokes. Saves and preferences live in per-user AppData. | Validate on a second representative PC, including install or extraction, file dialogs, save/relaunch, an update and recovery. |
| Android | An optimized arm64 debug APK has been built and package-inspected. N05c is working on emulator validation of the full-art build. | Finish emulator validation, then test on the physical Pixel 6 Pro. Exercise offline launch, Android touch, safe areas, backup picker, save/relaunch, background/resume, GPU recovery and sustained forecasting in full art. |
| Clean builds and CI | The optimized build and verification commands exist. N05d is checking clean-checkout reproducibility. | Finish reproducibility and add automated native build, parity and package checks once Cam decides on GitHub runner use. |
| Signing and distribution | Windows ZIP packaging and Android debug signing support local installs. | Choose distribution channels and signing identities, protect the keys and verify the exact distributed packages. |
| Updates and rollback | Windows exposes version and source commit in the title and CLI. | Define how players obtain, verify and install updates and roll back while preserving saves. Exercise a real version-to-version upgrade and a failed update. |
| Save continuity | Fresh native saves use the native format. N04v can import supported browser runner v33 JSON or raw GameState v53 for supported generated worlds after replay validation and slot choice. Native backups can be exported and re-imported. | Exercise actual exports and file pickers on both platforms. Document the one-way browser import and rollback limits. Players rolling back to the browser need their browser save or export. |
| Crash reporting | The game identifies its build and provides local diagnostics and save-failure recovery. | Define a report and log collection path, preserve symbols per build and test whether a crash can be reproduced or symbolicated from a player report. |

[N05a package evidence](../WORKLOG.md#n05a---windows-full-game-package),
[Android debug build and device limits](../WORKLOG.md#n04g---integrated-native-app-windows-verified-raven-blocked-at-usb),
[N04v backup, import and recovery](../WORKLOG.md#n04v---shell-saves-help-and-onboarding),
[N05 scope](../WORKLOG.md#n05---iteration-and-installed-profiles-pending-n04)

## Rollout choices

Sizes are estimates. S is a focused change, M is a bounded work item and L
spans several workflows or platforms.

| Option | Prerequisites | Effort and risk |
| --- | --- | --- |
| Browser primary, Windows native beta download | Verify a clean offline install, provide backup/import instructions and a way to report problems. Establish the signing and download path for the intended audience. | M. Lets volunteers test native without disrupting the browser audience. Early data skews toward Windows and testers willing to install a ZIP. |
| Dual-run for a defined period | Verify supported platforms and signed builds, agree on where to start a run and how to transfer a supported save, and set an end criterion based on player evidence. | L. Gives players a choice while devices and updates are exercised. Requires two release and support paths. Saves may diverge after players move to native. |
| Native-first with browser reference build | Close the phone, reproducibility, rollout, update and support checks. Verify the target cohort can install and bring supported saves, and agree on a fallback for players who cannot. | L. Puts the native forecast and offline build in the default path. Changes the access model for link-based players and makes platform failures and rollback more consequential. |

## Remaining work in risk order

| Priority | Worker scope | Size | Completion evidence |
| ---: | --- | --- | --- |
| 1 | Run the installed full-art build on the Pixel 6 Pro. N05c already validated the APK on an emulator, and the arm64 debug APK is ready. | M | Record offline launch, touch, safe-area, resume, graphics recovery, file picker and a sustained forecast session. Capture startup, atlas memory, frame tails, scrub-to-visible latency and current native hash agreement with Windows. |
| 2 | Decide on native CI. N05d proved clean-checkout packaging and profile parity, and N05g's `native/tools/verify-native.ps1` is the matrix a job would run. | S | Cam chooses runner use and triggers. A job runs `verify-native.ps1 -Quick` or the full matrix and keeps `summary.json`. |
| 3 | Verify the Windows system picker in the installed game. | S | [N05f](../WORKLOG.md#n05f---save-portability-upgrade-and-rollback) verified cross-version saves, browser import, backup recovery, Android system pickers, and APK reinstall. Repeat export and import through the Windows dialogs on an extracted build. |
| 4 | Define distribution, signing and crash support for the chosen rollout. | M per channel | Verify a signed test package and an upgrade. Trace a controlled crash to the version, symbols and a useful report. |
| 5 | Run the shared browser/native input-to-visible fixture on the Pixel 6 Pro. | M | Repeat the Windows fixture on the physical phone. Record display pacing, latency and memory scope for Chrome and the native APK. |
| 6 | Use playtest evidence to decide on further presentation fidelity (browser route geometry, individual scenery placement). | L | Identify what players miss. Check additional rendering against the frame and memory budgets. |

## Appendix — commands and raw evidence

Run from the repository root in PowerShell. The review baseline was the
`main` commit printed by `git rev-parse main HEAD`. Host details are in
`artifacts/n06a/host.txt`.

```powershell
git rev-parse main HEAD
Get-CimInstance Win32_Processor
Get-CimInstance Win32_VideoController
Get-CimInstance Win32_OperatingSystem
Get-CimInstance Win32_ComputerSystem
node --version
npm ci
node -p "require('playwright/package.json').version"
New-Item -ItemType Directory -Force artifacts/n06a | Out-Null
cmd /c mklink /J native\.tools "D:\Misc\IdleGameIdea - Civilization Survivor\laughing-waffle-proto\native\.tools"
. native/tools/env.ps1
Push-Location native
cmake --preset optimized
cmake --build --preset optimized --parallel 4
ctest --preset optimized --output-on-failure
Pop-Location
npm run build
npm run check:docs
npm run verify
npm run test:build-preview
```

The desktop build, documentation check and all optimized MSVC CTests passed.
Full browser verification stopped at a preview HTTP timeout, and the focused
retry hit the same timeout. Logs are in `artifacts/n06a/npm-verify.log`,
`artifacts/n06a/build-preview-retry.log` and `artifacts/n06a/native-ctest.log`.
The local browser preview served the assessed game build via `npm start`
and was closed at handoff. Its metadata is in
`artifacts/n06a/local-preview-lan-build.json`.

Run in this order within each repetition. The browser scripts write their
reports and screenshots directly under `artifacts/`. Move those raw files
to `artifacts/n06a/` after each run. The raw native files already land there.

```powershell
$out = 'artifacts/n06a'
$game = 'native/build/optimized/waffle_native_game.exe'
foreach ($i in 1..3) {
    & $game --seed 42 --size 1120 640 --bench 2400 "$out/native-bench-$i.json" --long-benchmark
    & $game --profile-startup "$out/native-startup-$i.json" --seed 42 --size 1120 640
    node scripts/timegraph-performance-probe.mjs "n06a-$i"
}
```

Native forecast duration is `replacement_forecast_ms`. Forecast frame and
loaded scrub values come from `frame_ms` and `loaded_scrub_to_present_*`.
Native startup and memory come from `first_interactive_ms` and `atlas`.
Browser frame tails use the probe's `frames` over its full sample window. Its
scrub p95 is the sorted `restore[].ms` at index `floor(0.95 * n)`, capped at
the last element. The browser terminal forecast duration is the last done
worker message at the final computed second minus the first timed worker
request with a numeric base second. Round after taking each median and range.
Read the bench, startup and timegraph reports under `artifacts/n06a/`.

The startup and memory comparison uses a separate alternating series. The
browser harness uses a fresh headless Chromium process and ordinary seed-123
New Game at its 844 × 390 viewport, with the desktop CPU unthrottled. The [Windows measurement
preload](../tools/measure-browser-atlas.mjs) gives the existing harness more
time to finish on the shared host and samples process counters immediately
after its opening-complete mark. It leaves the game and browser script files
unchanged.

```powershell
foreach ($i in 1..4) {
    $label = "n06a-entry-$i"
    & $game --profile-startup "$out/native-entry-$i.json" --seed 42 --size 1120 640
    node --import ./native/tools/measure-browser-atlas.mjs scripts/settlement-entry-performance-probe.mjs $label
    $report = "artifacts/settlement-entry-$label.json"
    if (Test-Path -LiteralPath $report) {
        Move-Item -LiteralPath $report -Destination "$out/browser-entry-$i.json"
    }
}
```

Browser title time is `marks.new` from page navigation. The atlas was
sampled at `marks.openingComplete`. Browser memory sums
`WorkingSet64` and `PrivateMemorySize64` over the Chromium process IDs
reported by DevTools. Summed working set can count shared pages multiple
times. The counters describe process memory. Total GPU residency needs
separate measurement.
The paired results use attempts 1, 3 and 4. Attempt 2 timed out waiting for
the title while the browser build was being regenerated. The browser and
native startup reports and memory samples are in `artifacts/n06a/`.

The headless comparison uses the checked-in seed-1 snapshot. The run with
the original native overrides `64` and `1e9` failed the JS config validator
and is recorded in `artifacts/n06a/js-forecast-check.json`. The valid fixture
uses the following commands. The matching JS timing came from the
feasibility run and appears in `artifacts/n06a/js-forecast-valid-check.json`.
Native headless results are in `artifacts/n06a/native-common-longevity.log`.

```powershell
node -e "const fs=require('node:fs'),s=JSON.parse(fs.readFileSync('native/reference/fixtures/seed-1/state-0.json')); Object.assign(s.gameConfig.settings.values,{phaseDurationSec:20,monsterExpansionThreshold:100000,primordialBasePressure:0}); fs.writeFileSync('artifacts/n06a/common-longevity.json',JSON.stringify(s));"
& native/build/optimized/src/sim/waffle_parity.exe timegraph --from "$out/common-longevity.json" --seconds 32000 --repeats 3 --samples 0
@'
import { readFileSync } from 'node:fs';
import { streamProjectionChunkFromStateData as project } from './src/model/projection-chunk.js';
const state = JSON.parse(readFileSync('artifacts/n06a/common-longevity.json', 'utf8'));
const start = performance.now();
const result = project(state, 0, 32000, { emitSliceSec: 256 });
console.log(JSON.stringify({ ms: performance.now() - start, ok: result.ok,
  terminal: result.terminal, endSec: result.endSec }));
if (!result.ok || result.terminal || result.endSec !== 32000) process.exitCode = 1;
'@ | node --input-type=module
```

To reproduce the supervisor's full parity counts on either optimized
compiler, generate the browser reference captures and run the two comparators.
The pinned revision and schema are in [oracle metadata](../reference/BASELINE).
The [N05b matrix](../WORKLOG.md#n05b---development-iteration-loop) records
the app smoke commands.

```powershell
node native/reference/trace.mjs
foreach ($preset in 'optimized','optimized-clang') {
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}
```

To reproduce the coverage counts, count status markers in inventory rows
only. Split the Journal table by player scope.

```powershell
$area = ''
$rows = foreach ($row in Get-Content -Encoding UTF8 native/docs/coverage-inventory.md) {
    if ($row -match '^## (.*)$') { $area = $Matches[1] }
    if ($row -match '^\|.*\*\*(Done|Partial|Missing)\*\*') {
        [pscustomobject]@{ Area = $area; Status = $Matches[1] }
    }
}
$rows | Group-Object Area,Status | Select-Object Count,Name
```
