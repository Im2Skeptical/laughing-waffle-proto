# Native work plan

## Handoff

**15 Dec 2026 · Pixel controls and gamepieces · Ready for device playtest, unclaimed on `t3/polish-native-strategy-ux`**

- Work from `744ebb74` on Regional Stages. Cover the HUD and offer tier,
  consistent gamepieces with separate shop prices, tap for a quick read,
  explicit expansion, mobile controls and chooser entry from the forecast.
  Keep simulation, saves, RNG and replay unchanged. Pixel 6 Pro first.
  Coordination and evidence in `artifacts/ux/day/STATUS.md`.
- 11:23 candidate. Regional stages set the offer ceiling. Research still
  affects odds, so the Library retains its explanation. Corrected inherited
  button line heights and portrait resampling of square and wide art.
  One printed face now travels from the market to the board. Tap the card
  for a reading, tap Full details to expand, or use the price to place it.
  Opening the chooser restores Present. Tap outside it to dismiss.
- Checked all 275 catalogue faces and readings at four sizes, compared 279
  exported rule records byte for byte across the grouping change, and
  exercised the clock and reload at Pixel and compact. Fresh Regional
  Dev reopens and touch captures under `artifacts/ux/regional/day12/pixel6pro`.
  Superseded by the review pass below.
- 11:28 review pass. Independent Opus and Astra reviews identified duplicate
  pieces, incompatible quotes, clipped names, and offer comparisons hidden
  by their own readings. The staged card now occupies its destination and
  leaves a receipt. Compare two paintings without dismissing the first
  reading. Tap a board piece for Full details or Move. Dragging and tapping
  an active placement target remain direct. The Library explains development
  and base quality. Upgraded readings show their gains. The new inlays and
  price plates are documented in [card-inlays.md](assets/card-inlays.md).
- Reopen Practice Reform at second 0 and Court at 1247 in Development.
  Exercise price, replacement, recovery, Undo, cancellation and blocked
  choices. Pixel and compact captures are in `artifacts/ux/regional/day22`
  and `day22-stress`. All five extra Court fixtures passed on both layouts.
  Optimized checks also cover payments with multiple currencies, all 275
  catalogue faces and readings, large Structures and the time controls.
- 12:23 Android pass. Reopen Practice Reform and tap adjacent cards to
  compare quick readings. The dragged piece now leaves its socket and
  previews the destination, displaced card or required stage. Confirm and
  visit the Food Shop to check the full price including Monster pressure.
  The Library tracks the viewed Vassal. Choose Vassal also works over a
  projected ending, restores Present and supports outside dismissal.
- Tested on a private Pixel 6 Pro Android 14 x86_64 emulator with 145 px
  left inset. See `artifacts/ux/day/PIXEL.md` for touch sequences and
  limitations. No physical ARM test. Day28 passed the 16 Regional checks
  across Pixel and compact, Pixel reload and all 31 native Quick checks.
- The release emulator run found a line crossing the Prowess frame.
  Both founders now state the per-point unit once in their heading.
  The Pixel Vassal check reproduced the overflow and now checks both
  attribute descriptions against their frames. In a new run choose
  Warlord and compare with Philosopher before appointing.
- Release preflight passed `npm run verify` and the full native verifier
  with `-Dev -Package` (123 passed, no skips). See
  `artifacts/verify-native/20261215T021538885Z-b0070b9b/summary.json`.
  Both compilers agreed on forecasts through second 32000. The matching
  build, cases and final verification are indexed in
  `artifacts/ux/day/PLAYTEST.md` and `artifacts/ux/day/STATUS.md`.
  On a physical Pixel check the first launch in landscape, drag precision
  and the lever. Compare the two affected Practices by scrolling the
  market rail after placing the Granary. The emulator returned to the
  launcher once during initial rotation. Later cold starts succeeded.

**15 Dec 2026 · Overnight Pixel pass · Regional Stages ready for local playtest, unclaimed on `t3/polish-native-strategy-ux`**

- Windows full verification passed 100/100 with no skips on the overnight
  game sources at `91f95a07`. Both compilers passed 71 CTests each,
  153 step comparisons and 34 replay journals. Three forecasts matched
  through second 32000. See
  `artifacts/verify-native/20261214T210038589Z-55382b2a/summary.json`.
  The additional Development reload check revealed that the folio header
  style took precedence over the test edit. The temporary test rule now
  targets the HUD header in the layout frame. With seed 42, stylesheet,
  markup, glossary and art reload passed at second 8 on the Pixel preset,
  1120×640 and 640×360, preserving the open panel and run state.
  Final revision, package checks, LAN downloads and captures are indexed in
  `artifacts/ux/night/STATUS.md` in the playtest checkout.
- The Android 14 x86_64 Pixel 6 Pro emulator held the same detail in
  all three reference patches across 39 painted samples of a cold launch.
  Physical Pixel performance and the reported drop after the first frame
  still need a hardware check. Install **Laughing Waffle Dev** from the
  LAN page and use **Open on phone** beside `atlas-villages` and
  `relic-comparison`. Compare the first painted map with the idle map,
  then test zoom, the return from Town to Village and Brooch selection.
  For a regular saved run, start a new game in the Player app.

- Atlas test on a Pixel 6 Pro landscape viewport (3120×1440, 145 px inset).
  Open `atlas-villages` at 777 s, zoom and reset, then switch through
  Resources, Chaos and Population. Scrub past 801 s and return to Present.
  The same island gains a gate, a street and a fourth Practice slot, then
  returns to the Village. Select Development, close its detail and pan at
  maximum zoom to check the stock icons, crest and settlement name.
- The camera clears the calendar. Weather now shifts the underlying ocean
  colour without replacing its texture. A portrait startup or window resize
  can request the dense map while retaining the existing one. The occupation
  layer only stores rows around the playable polygons. Each site gets a
  fixed, terrain-fitted plan for all stages. The two new sheets and prompts
  are recorded in `native/docs/illustrated-realm.json`. Case captures read before
  the buffer swap so rapid changes are visible on the right frame.
- Five alternating 600-frame optimized Windows runs on the Pixel preset,
  Standard seed 42, vs ab56ab9e with shared assets. Median map texture
  bytes 46,838,912 → 39,145,600 and upload 8.75 → 7.01 ms. Median bake
  815 → 841 ms, steady draw p95 0.224 → 0.228 ms. A browser renderer
  using a low-resolution animated layer should keep its source colour
  detail and measure the first settled frame after a pinch. Browser frozen.
  Repeated Android x86_64 emulator captures matched on the island after
  idle, zoom reset, a forecast round trip and a cold reopen. The original
  first-frame report on physical hardware remains unverified.
- Windows quick verification passed twice. Latest 31/31 including 62 CTest
  tests and replay parity in `artifacts/verify-native/20261214T162215775Z-e9dbedae/summary.json`.
  See `artifacts/ux/night/atlas-group-matrix.json` for 29 fit/replay checks
  across three sizes, six additional worlds and four synthetic stage cases.
  Six further Pixel and compact checks passed after correcting the minimum
  physical gap between a pinned crest and its label.
- Relics use a painted vault, one column each for offers, equipment and bag,
  and a reversible destination before confirmation. A full bag now exposes
  both legal discard paths. The displaced item can itself be discarded.
  A carried item is inactive. A Crossroads reward uses the same view.
  Age risk reads the simulator's fraction as a percentage. The search and
  age rolls are separate. No changes to simulation, RNG, saves or replay.
- Test on Pixel 6 Pro landscape. In the seed 11 Regional Stages Life
  decision cases try the Hourglass at 207 s (prepared full inventory),
  compare offers at 744 s, reopen the pending receipt at 777 s and look for
  the equipped boots at 818 s. At 892 s the special offer quotes 35%
  immediate risk and 2% at age 51. Minimize and return, change offers, use
  Back, then confirm. Only the final action commits. The original two
  second-zero relic fixtures were Standard and are archived separately.
  In the Vassal smoke, try the twelve-item overflow and the out-of-order
  successor picks. Confirm the visible slot labels and loss markers,
  hold a row for its condition and use Return to vault before appointment.
- Windows Quick passed all 31 checks, including 62 CTests, 153 step
  comparisons and 34 replay journals. See
  `artifacts/verify-native/20261214T172139312Z-f2a08363/summary.json`.
  Then shortened the level-up wording. Repeated 82 Vassal and 32 Life
  fit checks on Pixel, 20:9, desktop and compact. The two Life decisions
  at 207 and 744 s replay to 355 and 818 s. The 892 s special search
  can be fatal without advancing time. The separate 892 s Life Map case
  starts at successor equipment. Android touch results are from the
  isolated Pixel 6 Pro emulator. Physical hardware remains untested.
- At 04:40 two independent reviews compared twelve captures from the
  Pixel 6 Pro preset. The relic vault, Practice Reform and Court now use
  the lower band for decisions. Minimize restores the chart without
  committing. The chosen relic appears at both destinations. Offer art
  opens inspection, the price selects the offer, and a valid destination
  stages it. Inspect for conditions, modifiers and additional effects.
  The short reading compares the base result.
- Reopen `practice-shop` at 0 s in Life Decision. Inspect Dry Farming,
  tap a blocked price for the reason, undo Foraging, choose Dry Farming
  and switch Insert and Replace. Only valid slots light up. A purchase
  waits for placement or cancellation. Check the displaced card, Undo,
  Minimize and return, then review the total. Try both empty and occupied
  seats in `court-offers` at 1247 s. A selected Mandate stays in its place
  and the replacement names the previous occupant. Compare `relic-comparison`
  at 744 s and `relic-full-bag` at 207 s. Use `--case-check --fit-smoke
  --device pixel6pro` for the Development case checks.
- The Atlas now fits a larger footprint to the same ground for every stage.
  Two gold arcs mark the holding named by the development panel. City
  spires check the northern border even on a perfect footprint. Compare
  the Village at 777 s with the Town at 801 s. The settlement Development
  reader pairs the landscape and stage road with progress and sources.
  The narrower Atlas reader leaves its selected region board visible.
- Ten Pixel map checks passed across six seeds and four controlled
  same-map stage fixtures. Development, Atlas and both markets passed
  on Pixel, 20:9 and compact at `artifacts/ux/regional/portrait11/`.
  Windows Quick passed 31 checks, including 62 CTests, 153 step comparisons
  and 34 replay journals. See
  `artifacts/verify-native/20261214T181516838Z-471bc5ed/summary.json`.
- The last market iterations added a seasonal range to the base yield
  reading and made discard and recovery explicit. A vacant slot uses the
  scaffold painting from the settlement board. The new touch probe also
  selects an installed card, discards and recovers it, and undoes both.
  See `artifacts/ux/regional/portrait14/pixel6pro/practice-shop/` for
  `market-discard.png` and `market-recover.png`. The same touch sequence
  passed on 20:9 and 640×360. The Android emulator also exercised Undo
  and placement in Practice Reform, then both prices in Court.
- The 05:45 pass gives the ordinary Regional board a continuous skyline.
  The holding keeps its biome and landmarks as new buildings appear.
  Open `village-board` at 777 s, then `town-board` at 801 s. Compare the
  gate, fourth Practice socket and current capacity. Tap City on either
  board. A distant stage shows its rules. Only today's stage and the
  immediate goal show live supplies. Tap any supplier count to cycle the
  sources. The last upkeep check and next stage's needs are separate.
- Practice Reform uses the same skyline and lock details without losing
  the draft. In Court the Realm board gives last Moon's payout, prices
  and missing holdings. Five seats use rows so the last stays reachable.
  In `life-next-choices` at 361 s, tap each path and back out. The same
  painting and consequence carry into the confirmation. No run state,
  rules, replay or save changes.
- Windows Quick passed 31 checks, including 62 CTests, 153 step comparisons
  and 34 journals. See
  `artifacts/verify-native/20261214T191334080Z-6476cb4a/summary.json`.
  Further trials split three suppliers per row into independent controls
  after the old ledger overflowed. The `domain-trade11` cycle and return
  checks passed on Pixel and compact. The 24 Regional checks in `domain11`
  passed across Pixel, 20:9 and compact. The last trial adds goal and
  supply column labels, precise inactive seat instructions and an Atlas
  stage preview check. See `artifacts/ux/night/settlement-review/README.md`
  for the paired captures. All 21 checks in `domain12` passed across
  those sizes. Optimized Windows Standard fixtures also passed 13
  Settlement, 32 Life and 82 Vassal checkpoints at each of four sizes.
- Five Court seats still crowded Cancel on compact in two placement
  states. Keeping the hit heights and trimming the margins fixed both.
  All 15 Court checks in `domain13` passed. Test 32 Prestige against a
  30 Prestige installation and 40 Prestige replacement. At zero Prestige,
  tapping the price explains the shortfall and Leave Court stays enabled.
  See `domain-funds14`.
- On the isolated Pixel 6 Pro emulator, a cold Atlas could show raw
  polygons before the map was painted. A second effect faded the ground
  in separately from the settlements. The illustrated opening now lasts
  through the initial Atlas bake and the first map uses both textures
  together. Other panels and subsequent camera changes keep their normal
  behaviour. Back works while a saved world finishes loading.
- Reopen `atlas-villages` at 777 s, zoom twice, reset, scrub to 1032 s
  and return. In the Android x86_64 trial, all 21 Atlas samples from a
  44-sample cold launch matched the detailed reference in the island,
  inland and water patches. Each zoom also retained its own detail.
  The reported sharp-to-blurry sequence did not reproduce on this device.
  Physical hardware remains unverified. See
  `artifacts/ux/night/android/README.md` for captures and limitations.
- Start a fresh slot. Skip no longer obscures the regional goal. The
  projected ending offers Browse history and Return to Present. Try Tab
  in both directions and a touch return. Actual endings retain New game.
  Empty Load slots no longer offer Continue. The full-width Back stays
  below all three slots.
- In `relic-comparison` at 744 s, select the Brooch, Carry, minimize and
  reopen. The finger that tapped Review choice no longer lights Equip.
  Check the separate mortality and immediate risk percentages, pressure,
  level-up and carry consequence. In `practice-shop` at 0 s, undo Foraging
  and tap the Dry Farming price. Amounts now stay beside their units.
  All changes are in presentation, input and probes. Rules, RNG, saves,
  simulation and replay are unchanged.
- Windows Quick passed 31 checks with 62 CTests, 153 step comparisons
  and 34 replay journals. See
  `artifacts/verify-native/20261214T201712369Z-c07732f3/summary.json`.
  The subsequent price wrapping change passed the Practice, Court and
  Brooch checks at Pixel, 20:9 and compact sizes (`sun7`), plus the
  paged market and caravan fixtures on Pixel and compact (`sun7-extra`).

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
