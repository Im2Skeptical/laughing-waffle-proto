# Native work plan

## Handoff

**14 Dec 2026 · Illustrated Regional Stages · `t3/polish-native-strategy-ux` · ready for playtest, unclaimed.**

- Twelve original image sheets in `assets/ui/folio-*.png` cover the opening,
  controls, card frames, available paths, Mandates and settlement art. The
  shared stylesheet is `assets/ui/connected-folio.rcss`. The existing card
  paintings, terrain, crests and clock are still in use. No rules, RNG, save
  format, forecast or replay changes. Regional Stages remains the default.
- Open `artifacts/native-cases/regional/atlas-villages.waffle-case.json` in
  Development. Scrub the Atlas from second 777 to 801. R18 in the southwest
  replaces its windmill with a walled Town. Compare 1650 with 1696 when R19
  enters unrest. Scrub back to verify the art follows the requested second.
  Stage never demotes. Population affects footprint, unrest adds smoke,
  ruins use damaged art and monster occupation uses the existing monster art.
  Unclaimed Hamlets retain their local market buildings and the Crown keeps
  its modular architecture.
- Open `village-proving` at 777 to see the three completed proving moons,
  `town-advancement` at 3100 to see supply shortages and `court-offers` at
  1247 to compare a Mandate in court with installed art on the Realm board.
  Use `--case FILE --case-check --fit-smoke --device phone20x9 --capture DIR`
  with an existing capture directory. Also checked pixel6pro and 640×360.
- Windows verification passed 100 checks in
  `artifacts/verify-native/20261214T000140514Z-3944208c/summary.json`.
  After the final map and decision changes the optimized quick suite passed
  31 checks in `artifacts/verify-native/20261214T001026029Z-6c6a70a4/summary.json`.
  Next playtest on hardware for small text, touch feedback, cold load and
  memory pressure. The sheets add about 34 MiB of PNGs.

**14 Dec 2026 · Regional Stages on `t3/polish-native-strategy-ux` · ready for playtest, unclaimed.**
The prototype tip `7f2beba5` and its squash merge `4ae98e31` have identical
trees. This branch restores the prototype's New game profile. Existing
saves keep their rules. Use **New game** for Regional Stages and
**Developer tools → New game · Standard rules** for the original game.

- The Regional Life Map shows illustrated cards for the available nodes.
  Generation still determines the count. Entry opens the existing confirmation.
  Keep this branch profile out of main unless the default ruleset changes.
- In the Windows Development build, run `--profile-new-game-smoke --fit-smoke --device pixel6pro`
  to check the title, both slot books, prototype launch and reload. Reopen
  `--case artifacts/native-cases/regional/life-next-choices.waffle-case.json --case-check --fit-smoke --device phone20x9 --capture artifacts/ux/regional/reopen`
  with an existing capture folder. Seed 10, second 361 shows Crossroads,
  Patronage and Food Shop. Each card opened the correct confirmation and
  Back preserved the digest at 640×360 and both phone presets.
- All nine Regional Stages example states matched their original content,
  RNG and state digests on re-export. Next check card readability and touch
  on a physical phone. Whether to guarantee three offers per depth remains
  an open design decision.
- `powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1`
  passed all 100 checks on Windows. See
  `artifacts/verify-native/20261213T231509086Z-83a4b8ba/summary.json`.

**14 Dec 2026 · `t3/polish-native-strategy-ux` · ready for playtest, unclaimed.**
The branch revises the native menu, HUD, settlement, Library, card readings,
shop and Life Map. It preserves the illustrated assets, screen arrangement,
rules, RNG, saves and replay. Compare the 16 paired captures in the local
`artifacts/ux/index.html`. The follow-up is a physical phone check of small
modifiers, graph targets and longer decision previews.

- `powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1`
  passed all 100 checks on Windows. The first run caught undersized graph tabs.
  The corrected run is in `artifacts/verify-native/20261213T213010971Z-b3436a10/summary.json`.
  Both compilers matched three forecast seeds through second 32000.
- With the [Dev build](README.md#native-cases), export
  `--seed 42 --export-case artifacts/native-cases/Strategy-UX.waffle-case.json --case-second 0 --case-panel settlement --case-tab overview`.
  Reopen with `--case artifacts/native-cases/Strategy-UX.waffle-case.json --case-check --device phone20x9 --capture artifacts/ux/reopen`.
  Settlement R12 opened at second 0 and replayed to 1. Inspect Fallow Fields
  and open the Grain symbol. Windows captures and APK packaging only.

Native is the active game. The next milestone is **physical phone testing**.
Earlier hardware evidence includes the Pixel 6 Pro headless benchmark and
[updater tests](WORKLOG.md#n02d---in-app-dev-updater-over-tailscale-device-verified).
The integrated game still needs touch, frame timing, memory and recovery
checks on a physical phone.

Standard rules are the default on main. The Regional Stages prototype and
the UX work from the parity audit landed together in [the December
merge](WORKLOG.md#handoff). In a Development build, use **Developer tools →
New game · Regional Stages** for the prototype. A branch can switch the
default through its [build profile](README.md#phone-iteration).

## Open work

| Area | Next check | Evidence to keep |
| --- | --- | --- |
| Phone playtest | Use [Dev Builds](README.md#desktop-updates-no-cable) or the [LAN installer](README.md#test-on-your-phone). Check both rulesets, the Builds picker, touch targets, saves and background/resume. Watch for failures during a surface change. | Build, device, OS, steps and logs. Separate installed-device results from fitted Windows captures. |
| Layout | Check the Life HUD against the recap title on compact and Pixel 6 Pro layouts. Resolve dock stacking before expanding the recap. | [Layout spec](docs/layout-parity.md), [N07j-11](WORKLOG.md#n07j-11-outcome-recap-and-decision-proportions-7-dec-2026) and a reopened case. |
| Regional Stages | Play through the supply chain to City. The bot didn't reach City in the tuning pass. Check whether the stage requirements and Mandate income are legible before tuning. | [Design](proto/regional-stages/DESIGN.md), [playable cases](proto/regional-stages/history/2026-12-07-step-4.md), seed and choices. |
| Performance | Measure forecast, random restore, loaded scrubs, input latency, memory and thermals on hardware. | [Latency fixture](docs/input-latency-fixture.md), optimized build and frame time distribution. |
| Update store | Reproduce publishing over a retired slot and retiring during a download in an isolated store. A duplicate manifest can block retire/restore. Old objects can be collected during transfer. | [Merge notes](WORKLOG.md#handoff), manifest state and reproduction commands. |

## Active work

Record each active owner and objective here. Remove the entry at handoff. Check with the owning session before taking over
a claim. This file is local to each checkout.

## Recording a result

Keep this page short. Replace resolved items with the next decision or
action. Include the command, result, evidence location and remaining gaps.
Record browser defects here with their reproduction and native impact.
Keep long measurements with their subsystem or in the PR.

## Earlier evidence

The [engineering log](WORKLOG.md) retains the original N01–N08 records,
including [Windows packaging](WORKLOG.md#n05a---windows-full-game-package),
[Android](WORKLOG.md#n05c---android-full-game-package-and-emulator-validation),
[phone fit](WORKLOG.md#n07i---phone-landscape-fit) and
[UX audit](WORKLOG.md#n07j---browser-ux-parity-audit-and-first-fixes).
The [coverage inventory](docs/coverage-inventory.md) and
[cutover assessment](docs/cutover-assessment.md) are dated baselines.
