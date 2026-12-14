# Native work plan

## Handoff

**15 Dec 2026 · Overnight Pixel pass · claimed on `t3/polish-native-strategy-ux`**
Repair Atlas detail and scale, inspect relic decisions and iterate on landscape UI. Native views and rendering only.

**14 Dec 2026 · Illustrated realm on `t3/polish-native-strategy-ux` · ready for playtest, unclaimed.**

- Native presentation experiment on the Regional Stages prototype. The
  browser, rules, saves, RNG, simulation and replay are unchanged. This
  branch intentionally explores new layouts. Keep it off main pending review.
- The shared type, ink, stage emblems, card frames and menu treatments
  are in `native/assets/ui/connected-folio.rcss` and the corresponding screen
  styles. `native/docs/illustrated-realm.json` records the prompts and source
  references for twelve new sheets. Four earlier sheets remain. The full
  folio art is about 38 MiB of PNGs. Existing Practice paintings, terrain,
  the compass and portrait art remain in use.
- `native/src/ui/connected_model.cpp` projects the unlock sequence from the
  regional settings for the Atlas, settlement and Practice Reform.
  `native/src/app/connected_map.cpp` adds the hall, works, walls and spire
  around a stable biome landmark. Scrubbing resolves the selected second
  immediately. Stages never demote. Population, control, smoke and ruins
  communicate decline. The graph reads the selected scope and second.
- Open `artifacts/native-cases/regional/atlas-villages.waffle-case.json`
  in Development at 777. Inspect the southwestern island. Tap the
  objective for the supplier, four proving moons and reward. Scrub to 801
  and back. The lighthouse stays, the walls change. Compare `village-board`
  at 777 and `town-board` at 801 for the new fourth slot, capacity 500
  and Gold offers. Compare `before-fall` at 1650 and `the-fall` at 1696
  for unrest in the eastern holding. Also check `life-next-choices` at 361,
  `practice-shop` at 0, `court-offers` at 1247 and `town-advancement` at 3100.
- Reopen with `--case FILE --case-check --fit-smoke --device phone20x9 --capture DIR`
  using an existing capture directory. The Atlas probe checks the projected
  buildings, plot samples, return to live and Development touch path.
  All 16 situations and the title passed at 640×360, 1280×720, Pixel 6 Pro
  and 20:9 in Windows Development. See `artifacts/ux/regional/recast12/`.
  All 100 Windows pre-integration checks passed. See
  `artifacts/verify-native/20261214T074946487Z-6d6cb3d1/summary.json`.
  `npm run verify` also passed.
- Next, play on a physical phone. Check the smallest card yields, empty
  slot targets, map contrast, memory pressure during scrubs and whether
  the always-visible graph earns its space. No device or emulator result yet.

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
