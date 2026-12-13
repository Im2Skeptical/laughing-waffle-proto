# Native engineering record through the Regional Stages merge

This is the evidence behind [the current work plan](WORKPLAN.md). Search by
item ID, date, or commit. Entries describe the checkout at the time. Old
assignments, next steps, local URLs and pending labels have expired.
Artifact paths refer to the recording machine. Use the [runbook](README.md)
for current commands.

## Handoff

- **13 Dec 2026, Regional Stages merged to `main`** (v1.1.102). The
  `proto/stops-simple-moon` branch lands with the Native UX Port Gaps
  snapshot, build profiles, the Dev Builds picker and the faster verifier.
  `native/build-profile.json` was removed, so the title's **New game** stays
  on standard rules. Development builds reach the prototype through
  Developer tools > **New game · Regional Stages**. The UX snapshot came from
  the uncommitted `t3/audit-native-ux-parity` worktree; that thread should
  rebase on `main` before committing the same files.
  - Pre-merge review: the Android signing-key backup now always lives in
    `%LOCALAPPDATA%\WaffleDev\signing`, independent of `phone.ps1 -Store`.
    Open tooling follow-ups: republishing a retired slot leaves both
    manifests, so neither `-Retire` nor `-Restore` works until one is
    removed by hand; retiring a slot doesn't refresh its object timestamps,
    so a publish right after can collect objects a phone is still
    downloading.
  - WORKPLAN links to artifacts that only existed in the UX worktree are
    now plain paths.

- **13 Dec 2026, Native verification speed** (`proto/stops-simple-moon`).
  Windows verification completed on `c6b6a79a`. The serial baseline took
  2,262.856 s with 174 passes. The new full run took 1,235.202 s on a
  cache miss and 534.842 s on a hit. Both passed 100 checks with four
  matrix jobs. Clang retained CTest, release CLI checks and parity.
  - `ctest --preset dev` passed 74 of 74 in 1,753.23 s. Its watcher and
    the full cache-hit watcher both reported zero visible game windows.
  - `native/tools/verify-native.ps1 -Quick` passed 31 checks in 144.51 s.
    `-ShowWindows -Jobs 1 -Quick` passed the same checks in 201.50 s,
    with 21 visible windows observed. Both reused the reference cache.
  - Hidden SDL windows rendered on Direct3D 11, including the
    time-inspection audio smoke. The Regional Stages card-art frame
    matched all 4,492,800 pixels against the shown control in both the
    serial and four-job Development checks. The other capture sets
    retained timing-dependent animation and save-text differences
    also seen in shown repeats.
  - The corpus hash and both seed-42 state and content digests matched.
    The browser source diff was empty. Reuse cuts browser reference
    capture time for native verification across worktrees.
  - Reproduction commands, PNG counts, watcher logs and run summaries
    are recorded in `artifacts/verify-speed/report.md`.

- **13 Dec 2026, Native build profiles and Dev Builds picker**
  (`proto/stops-simple-moon`). CMake validates the optional
  `native/build-profile.json`. The title's **New game** opens its configured
  ruleset through the same seed and slot flow. On this branch it opens
  Regional Stages, with **New game · Standard rules** in Developer tools.
  The generic tooling and title flow can ship with the standard default.
  **Remove `build-profile.json` or set `newGame` to `standard` before merging
  a prototype branch to `main`.**
  - The Dev title and launcher both open **Builds**. The current slot stays
    first, and slots over 14 days old can be revealed below the newer ones.
    Published slots carry titles, notes and dirty status. `-Retire` hides a
    slot and `-Restore` checks its objects before bringing it back.
  - Both Android debug APKs built through `phone.ps1 -Lane publish -Store
    <temp-store> -Port 55190`. The temporary Node server verified metadata,
    explicit title and note overrides, retire and restore, garbage collection,
    and refusal to restore a slot with missing objects. The Builds activity
    has no phone runtime or 891×411 dp capture evidence.
  - Windows `--profile-new-game-smoke --device pixel6pro --fit-smoke --capture
    <directory>` checked four screens, the alternate standard slot book and a
    Regional Stages seed-42 save and reload. Capture in
    `artifacts/native-build-profile/pixel6pro-final/`. Seed-42 state and content
    hashes matched the pre-change build for both rulesets. Configure fixtures
    cover missing, valid and invalid profiles.
  - `powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -Quick`
    passed 31 stages, including 62 optimized CTests, the layout matrix, step
    parity and replay parity. Summary in
    `artifacts/verify-native/20261213T023018056Z-6d737b36/summary.json`.
    After `. native/tools/env.ps1`, `cmake --preset dev`,
    `cmake --build --preset dev --parallel 6` and
    `ctest --preset dev --parallel 4 --output-on-failure` passed in
    `native/` with 74 of 74 tests, including the title-button profile smoke.
  - The save summary header has no ruleset field. A slot badge would require
    extracting the prototype extension from the save payload during listing
    or adding a header field.

- **13 Dec 2026, Regional Stages with the UX pass** (`proto/stops-simple-moon`).
  Cam's playtest build lacked the Native UX Port Gaps work, which was
  still uncommitted in the `t3/audit-native-ux-parity` worktree. A
  snapshot commit of that tree (`52e6a72e`, branch
  `snapshot/ux-port-gaps-2026-12-06`) was made without touching the
  worktree and merged here. That worktree's own branch is unchanged; if it
  later commits the same files, merging it here should be routine.
  - Added `native/cmake/.gitattributes`: the RmlUi tracking patch failed
    `git apply` on autocrlf checkouts once it was checked out as CRLF.
  - The new UI font clipped the foreseen-outcome title beside Prestige,
    and the new Vassal crest covered the one-page Life Map heading. Both
    were fixed in CSS.
  - All nine Regional Stages cases, regenerated for the merged build, pass
    the fit check at Pixel 6 Pro and 20:9. Card art renders with the GPU
    renderer; under `SDL_VIDEODRIVER=dummy` card faces now draw black,
    probably because the software renderer can't create the larger card
    atlas. Captures are in artifacts/regional-stages/ux-merge/.
  - CTest 73/73. Full native verify 174 passed, 0 failed:
    artifacts/verify-native/20261213T002928300Z-ff14ca13/summary.json.

- **7 Dec 2026, Regional Stages step 4** (`proto/stops-simple-moon`).
  The [playable slice report](proto/regional-stages/history/2026-12-07-step-4.md)
  covers the Development New Game option, stage and supply readings, Realm
  and Court, the six-phase Moon, single-population Demographics, and the
  next-choice Life Map. Both Windows phone presets passed fresh opens for
  eleven cases and the New Game and slot reload flow. The arm64 Development
  APK and replay-derived cases are served at http://192.168.1.103:5205/.
  Development CTest passed 71 tests and full native verification passed
  166 checks. Summary at
  artifacts/verify-native/20261206T214355415Z-ba0fcec9/summary.json.
  Work remains uncommitted for parent review.

- **7 Dec 2026, Regional Stages step 3c** (`proto/stops-simple-moon`).
  The [investigation and audit](proto/regional-stages/history/2026-12-07-step-3c.md)
  show why small allegiance cohorts rarely aged into elders. The prototype
  now uses the existing transition draws per cohort. All 192 journals
  replayed and all 48 default hashes and journals matched the prior audit.
  Recommend proportional emigrate for playtest. All 48 runs reached year
  120 and greedy reached Town by 60 in 19/24 seeds. Defect remains the
  default. The seed-11 R18 Demographics case reopened at second 3,680 on
  Windows. The arm64 Development install page is http://192.168.1.103:5204/.
  Development CTest passed 71 tests and full verification passed 166 checks.
  Summary at artifacts/verify-native/20261206T142144121Z-acea133b/summary.json.
  Committed locally after independent re-verification.

- **6 Dec 2026, regional stages prototype step 3b** (`proto/stops-simple-moon`).
  The [tuning report](proto/regional-stages/history/2026-12-06-step-3b.md)
  records the prototype's three Bronze-collapse modes, holding-loss
  decomposition, and the longer bot forecast with multi-purchase checkouts.
  All 192 paired tuning journals replayed. Greedy territorial endings were
  8/24 for defect, 21/24 for emigrate, and 3/24 for return. Return is the
  playtest recommendation. Defect remains the default and D remains 900.
  City reach and high Prestige held at Vassal death remain open. The
  200-seed acceptance sweep is pending. Development CTest passed 71 tests
  and full native verification passed 166 checks. Its summary is
  artifacts/verify-native/20261206T124229285Z-36ec3976/summary.json.
  Both seed-5 cases reopened at second 215 on the Atlas with R09 selected.
  Their captures are under artifacts/regional-stages/step-3b/ and the
  verified LAN install page is http://192.168.1.103:5203/. Changes are
  uncommitted for the parent's review in this worktree.

- **6 Dec 2026, regional stages prototype step 3** (`proto/stops-simple-moon`).
  Native Growth reserves reachable Edible in authored region order, then caps
  births by food and stage while retaining the existing draws. Mandates carry
  per-slot remainders in the schema-1 prototype extension and clear carry on
  replacement. D=900 yielded 3.49 Prestige per year versus 3.23 for default
  greedy on tuning seeds 1–24. The headless bot uses the staged Life Map actions
  and can verify its journal against authoritative replay.

  By year 60 all six no-action default runs and five prototype runs reached
  the horizon. Prototype seed 5 lost all holdings at second 216 after
  Bronze-faith defections. The [tuning report](proto/regional-stages/history/2026-12-06-step-3.md)
  records the 24-seed audit and rerun commands. Six greedy runs reached a Town
  by year 60, none reached City. The next acceptance run is the parent's
  200 fresh seeds. Browser simulation sources remained unchanged.

  Development configuration, build and CTest passed all 71 tests. The focused
  stage, bot and timegraph suite passed again after pinning the scripted bot's
  action journal. MSVC and Clang matched 401 state digests from the seed 5
  greedy journal, including seven replay anchors. Both L0 adapters matched
  307 browser trace states and 3,154 schema snapshots. Four generated default
  case payloads matched the earlier run after excluding source-build metadata.
  Full `powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1`
  passed 166 checks, including 30 default step windows and 252 browser
  replay checkpoints on each compiler. Summary:
  artifacts/verify-native/20261206T110603310Z-8b3a37ac/summary.json.
  Both Android arm64 APK profiles built. No Android device was attached.
  Seed 5 reopened in a fresh Windows Development process at second 215 on
  the Atlas with R09 selected. The case and screenshot are in
  artifacts/regional-stages/step-3-case/. The private LAN install page listed
  the case and served its matching snapshot digest.

- **6 Dec 2026, regional stages prototype step 2** (`proto/stops-simple-moon`).
  The native prototype compiles eight Mandates, pays the realm board in Rite,
  replaces the territory term of node Prestige, and adds Court through staged
  purchases. Faith and defection use the ordinary player/Unrest scope. Court
  purchases use `toIndex` for the active board slot and default to the first
  empty slot. Learning and Arms count the interval ending at Rite, so Arms
  includes Reckoning's defence from the preceding lunar cycle.

  Run `waffle_parity new-game --seed <n> --years 60 --out <path>` with and
  without `--ruleset full-map-stages-v1`. The paired runs for seeds 1–6 are in
  artifacts/regional-stages/step-2/. Every default run reached second 1920.
  Prototype runs lost territory at 492, 240, 474, 522, 240 and 504. All stayed
  at Village. The region loss records show Bronze-faith defection or
  starvation. None of the lost player holdings was attacked by a Monster.
  The provisional divisor is 115. Both seed-level and pooled medians for
  years 0–30 were 0 Prestige/year. The default runs completed zero nodes.
  Contented Realm earned 34 Prestige across nine run-years in five prototype
  seeds. Divisor 114 would pay in twelve seeds and yield a positive
  seed-level median. Revisit calibration with the step 3 bot so the default
  territory term has a positive comparison. Phone UI and Android runtime
  verification remain later work.

  From the repo root, `. native/tools/env.ps1`, then `cmake --preset dev`,
  `cmake --build --preset dev`, and `ctest --preset dev --output-on-failure`
  in `native/` passed all 70 tests. The separate Development case suite
  passed its reopen, replay, and save-isolation checks. All four generated
  default cases matched the step 1 payloads apart from build metadata.
  MSVC and Clang matched the 200-second prototype digest stream and all six
  60-year prototype summaries. Both L0 adapters matched 307 browser trace
  states and 3,154 schema snapshots. `cmake --preset android` and
  `cmake --build --preset android --target waffle_parity --parallel 6`
  built the Android arm64 parity executable. No Android device was connected.
  Full `powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1`
  passed 166 checks, including 30 default step windows and 252 replay
  checkpoints on each Windows compiler. Summary:
  artifacts/verify-native/20261206T093642397Z-bbeda1a0/summary.json.
  `git diff --stat -- src/` was empty.

- **6 Dec 2026, regional stages prototype step 1** (`proto/stops-simple-moon`).
  [Design](proto/regional-stages/DESIGN.md) sections 1–4, 6–7 and the matching
  state and replay plumbing are implemented in the native simulation. The
  prototype uses an opt-in native save extension with schema 1. Practice
  purchases resolve at the Vassal's location throughout the current shop flow.
  The realm board, Court and presentation remain later prototype steps.
  Run this command from the repository root after a native build to simulate
  without player actions.

  ```powershell
  .\native\build\dev\src\sim\waffle_parity.exe new-game --seed 1 --ruleset full-map-stages-v1 --years 60 --out artifacts/regional-stages/seed-1.json
  ```

  The three 60-year no-action runs ended at seconds 534, 240 and 528
  for seeds 1–3, respectively. Each stayed at its opening Village stage.
  Development configuration, build and CTest passed (70/70). Both native
  L0 adapters matched 307 browser trace states and 3,154 schema snapshots.
  Full Windows verification passed all 166 checks with both optimized
  compilers (local summary
  `artifacts/verify-native/20261206T080706050Z-c60682d6/summary.json`; an
  independent re-run also passed 166/166).
  The separate Development case suite passed its reopen, replay and
  occupied-save isolation checks.
  MSVC and Clang matched all prototype hashes through second 128 and
  produced byte-identical annual summaries for the three seeds.
  The Android arm64 parity executable built. Runtime hash agreement still
  needs an Android arm64 device.

- **5 Dec 2026: [N07j browser UX parity](#n07j---browser-ux-parity-audit-and-first-fixes).**
  Cam reported that browser UX had not carried over. The cause: N07a and
  N07i compared native against the art-less performance-graphics browser.
  Full-art references and paired sheets are in `artifacts/ux-audit/`.
  - Done: direct commits after dock Confirm, checkout, Delve, reroll and
    loadout; Life Map node double-tap; the browser Hold lever in place of
    the ±256× buttons; browser-width graph traces with series emphasis.
    Advance Live was removed (Cam).
  - Done (N07j-2): one browser card face across board, construction, Shop,
    Library and inspector.
  - Done (N07j-3): the browser's Vassal crest replaces the text row above
    the Life Map. Cam skipped the Life Map item (5 Dec 2026): that system
    is likely to change.
  - Next: choice surfaces and serif typography.

- **1 Dec 2026, v1.1.101: [N07i phone landscape fit](#n07i---phone-landscape-fit).**
  Cam's first Pixel run of the rebuilt layout found screens that scrolled or
  clipped. The cause was that Android used the display scale (about 891×411 dp
  on the Pixel 6 Pro), while Windows fitted a 1120×640 design. No capture had
  shown the phone.
  - Phone landscape is now the first-class design space (root `AGENTS.md`).
  - Windows and Android fit the same 2424×1080 design space inside the safe
    area. `--device pixel6pro` and `--device phone20x9` reproduce the phone on
    Windows, and an API 34 Pixel 6 Pro AVD matched them (2.455 px/dp).
  - A region tap opens the browser-style regional board on the Atlas, and a
    second tap opens Settlement.
  - The `--fit-smoke` check fails on primary overflow at both phone presets
    and at 640×360. The per-screen audit is in `layout-parity.md`.
  - Phone text is no smaller than the browser's at 892×412 DPR 3.5.
  - Explicit scrubs now wait for their replay before drawing. All loaded
    scrubs presented in the requesting frame: 934 at desktop size, 672 at
    Pixel size.
  - Android records exception text and retries one frame interrupted by a
    surface change. The single emulator fatal from the first pass did not
    reproduce in 29 cold launches, so its cause is unconfirmed. Watch for it
    on the phone.
  - Supervisor restored the console output of RmlUi warnings on desktop.
  - Pending for Cam: the Pixel check of v1.1.101 through the Dev app.

- **1 Dec 2026, v1.1.100:** [N02c phone iteration lanes](#n02c---phone-iteration-lanes-device-verified)
  and [N02d desktop updates](#n02d---in-app-dev-updater-over-tailscale-device-verified)
  merged from `t3/mobile-build-iteration` (PR #110), with the landscape-phone screen
  fit from N02b. The branch includes main v1.1.99 (layout rebuild, N08b
  developer cases and N07h). N08b's dev flavor and N02c/N02d's dev flavor are now one
  app, "Laughing Waffle Dev": case links, starter shortcuts, overlay, updater
  and the Builds shortcut. Both APKs pack all art. Laughing Waffle (player)
  updates from the dev app's Builds screen, downloading only changed APK
  entries (6.4 MB on the phone for a 104 MB APK). The LAN install page stays
  for native case links. Main releases should run `phone.ps1 -Lane publish`.
  The debug signing key was lost and replaced on 1 Dec, so the phone needs a
  one-time uninstall and reinstall of both apps (N02d).
- **Layout rebuild (v1.1.95–v1.1.99, 30 Nov 2026).** Cam flagged that native had
  drifted into a generic desktop layout. Native layout now follows the
  browser's arrangement (root `AGENTS.md`).
  - N07a audited 33 screens at three sizes. The spec and rebuild plan are in
    [layout-parity.md](docs/layout-parity.md).
  - Cam approved the rebuild and decided the three browser issues:
    - match the letterbox;
    - replace the graph series picker with exclusive Chaos, Resources and
      Population tabs, each with a fixed series basket and regional map
      overlay;
    - fix the compact save-slot page.
  - The tabs design is Cam's 16 November browser iteration, which was never
    committed. It is preserved as local branch
    `wip/graph-tabs-map-overlays-20261116`.
  - Order: N07b (Atlas, HUD, dock and transport) first. Then, in parallel:
    Settlement, Vassal and Life Map, Shop and Library, Shell and outcome, and
    graph tabs with overlays.
  - N08a scoped native developer tools in
    [developer-tools-scope.md](docs/developer-tools-scope.md). Phase 1 is
    native case files (the test-link counterpart) and a Development-only
    launcher after N07b and N07f. Cam answered on 30 Nov: Windows and Android,
    cases open directly on the phone, the three proposed starters, and
    browser-side authoring stays with authored maps deferred.
  - **The browser game is frozen (Cam, 30 Nov).** No browser work from now on;
    native phone testing is next. N08a's browser checks found these known
    browser issues. They are recorded here and left unfixed:
    - Node Sandbox raises a Pixi rotation error when probed;
    - `probe:test-links` fails its own setup at `assert.ok(ledgerPractice)`;
    - the menu-profile probe's IndexedDB reader misses a store;
    - the Map Lab, Development Lab and Prototypes probes assert outdated counts.
  - **v1.1.97 integrated N07b and N05h** after the pause (30 Nov):
    - **N07b** (`a5692295`): full-width atlas, slim HUD, map-local region
      reader, shared dock, parchment graph with three exclusive tabs
      (interim baskets) and the layout contract. Full `verify-native
      -Package` passed 118/118 on both compilers. Supervisor re-measured seven
      alternating pairs on a quiet machine against the v1.1.96 build:
      frame p50 2.57 vs 2.66 ms, p99 3.74 vs 3.90 ms (spread 1.26), one-frame
      loaded scrubs. Evidence: `artifacts/int-n07b/bench/`.
    - **N05h** (`cd30f7d8`): `native/tools/phone-build.ps1` builds the arm64
      APK and serves a LAN install page; Android version codes now follow
      the game version. `verify-native -Quick -Package` passed. See
      [Test on your phone](README.md#test-on-your-phone). Pending: Cam's
      physical Pixel 6 Pro install and first launch.
    - Next: the five parallel N07 items (N07c Settlement, N07d Vassal and
      Life Map, N07e Shop and Library, N07f Shell and outcome with the
      save-slot fix, N07g graph tabs and regional overlays).
  - **v1.1.98 integrated the five parallel N07 items and N08b** (30 Nov). Each
    was reviewed against its browser/native sheets; N07d, N07e and N07f took a
    supervisor revision pass for arrangement parity.
    - **N07g** (`9adfa16b`): fixed Chaos/Resources/Population baskets, single
      line key with overlap cycling, regional atlas overlays. Region summaries
      grew to 176 bytes (five Stock types per region; more types in a custom
      market are not shown).
    - **N07c** (`8e2d2aac`): full-width Settlement Overview and Demographics;
      native's extra readings moved into card, tile and Moon contexts.
    - **N07f** (`5e28fb68`): Chronicle Gate title, pause and loading; slot book
      three across with full-width Back and an overflow cue only on genuine
      overflow; outcomes over the graph.
    - **N07e** (`714e6881`): Shop/Public Works in the browser's arrangement,
      Research Library sheet, anchored inspector and nested glossary, and the
      shared round dock action (`View::setDockAction`).
    - **N07d** (`414397e5`): Choose Vassal drawer, founder flow, full-width Life
      Map, illustrated decisions, centred recap, Commission/Level-up/Heirlooms;
      Enter, Confirm and Choose Vassal use the dock action.
    - **N08b** (`f6a80545`): versioned native case files; F6 capture and
      Developer tools on title/pause in Windows Development; a side-by-side
      Android dev app (`org.waffle.nativedemo.dev`, `phone-build.ps1 -Dev`)
      that opens cases from LAN page links, three bundled starters and the
      file picker. Player builds compile none of it. See
      [Native cases](README.md#native-cases).
    - Supervisor resolved merge conflicts in `connected_controls.cpp`,
      `connected_view.cpp` and `connected_card_view.cpp` (see the merge
      commits). Full `verify-native -Dev -Package` passed 126/126.
    - **Performance regression, recorded and being fixed.** Seven quiet pairs
      against the v1.1.97 build: frame p50 2.31 vs 2.26 ms, p95 2.80 vs 2.62,
      p99 3.16 vs 2.79 (control spread .05/.03/.12). Loaded scrubs still
      present in one frame. Summary transfer p95 rose from 0.14 to 0.44 ms and
      chart bytes from 8.05 to 9.86 MB, both from N07g's region summaries.
      Recovered in v1.1.99 (N07h, below).
      Evidence: `artifacts/int-v198/bench/`.
    - Pending for Cam: physical Pixel install of the player and dev APKs.
  - **v1.1.99 integrated N07h** (`69223151`, astra worker, supervisor-audited).
    The chart reads only regions whose page record changed and keeps sparse
    16-second envelopes for wide views. Close zoom and exact readouts still
    use the per-second store, and population badges update their count text
    only. Worker's quiet pairs: frame p50/p95/p99 2.10/2.44/2.63 ms against
    v1.1.97's 2.22/2.55/2.95, and summary transfer p95 0.086 against 0.143.
    Chart bytes fell from 9.86 MB (v1.1.98) to 1.58 MB. All loaded scrubs
    presented in one frame. Supervisor re-ran full `verify-native -Dev
    -Package` (126/126). A first supervisor set ran under external load and
    was discarded. The quiet re-run (seven pairs against v1.1.97, in
    `artifacts/int-n07h/bench/`): frame p50/p95/p99 2.37/3.06/3.48 ms against
    2.43/3.10/3.69 (spread .04/.04/.35), summary transfer p50 0.049 against
    0.117, chart bytes 1.58 against 8.05 MB, one-frame loaded scrubs.
- **Wave 9 (v1.1.94, 29 Nov 2026)** reduces cutover risk.
  - **Standard pre-integration check:**
    `powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1`
    runs both compilers (about 22–28 min). Add `-Quick` (about 3 min),
    `-Dev` and `-Package` as needed. Results go to
    `artifacts/verify-native/<timestamp>/summary.json`. Pass presets one per
    switch; a comma string is rejected (N05g).
  - N05f save portability:
    - v1.1.85, v1.1.88, v1.1.92 and v1.1.93 read each other's saves (Save 1),
      with state, journal and continuation digests matching, including
      mid-resolution saves;
    - a Save 2 fixture is rejected cleanly with its bytes preserved;
    - browser JSON and snapshot-only imports, backup restore and corrupt-file
      handling all work;
    - Android SAF import and `adb install -r` preserve slots;
    - the Windows system picker remains a manual check.
  - N06b shared input-to-visible fixture (`native/docs/input-latency-fixture.md`):
    - same seed-42 timeline, 240 targets and 1120×640 window in both runtimes;
    - native was 13.7 ms p50 from input to `SDL_RenderPresent` return (vsync
      at 144 Hz), against 224 ms to Chrome compositor presentation;
    - Chrome measured 16× native at p50 and 20× at p95 at these endpoints;
    - the Pixel recipe is ready for Cam.
  - Supervisor checks of the v1.1.94 tip:
    - `verify-native.ps1 -Package`: 118 passed, 0 failed;
    - seven quiet pairs against the v1.1.93 package showed median paired
      deltas of +0.021 / +0.037 / +0.010 ms at p50 / p95 / p99, within spread,
      with every scrub presented in one frame;
    - `npm run verify` and `check:docs`.
  - The assessment's remaining-work list is refreshed. Every remaining item
    except presentation fidelity needs Cam:
    - the Pixel run (APK and recipe ready);
    - native CI (the matrix exists);
    - the Windows picker check;
    - signing, distribution and crash symbols;
    - the cutover choice.

- **Wave 8 (v1.1.93, 29 Nov 2026)** closes the last player-facing Partial
  rows. The inventory now has 74 Done, 0 Partial and 0 Missing player rows.
  - N04aa atlas composition:
    - mountain relief joined along shared borders, with painted feet blended
      into local terrain;
    - terrain-kit road and bridge stencils at close zoom, with continuous ink
      kept at overview for compact legibility;
    - Motion-aware ferries on viewed time, with no idle pose updates.
  - N04z Stock-boundary transfers: after a scrub settles (the requested second
    has presented and 150 ms without input), a cancellable background restore
    recovers the overwritten previous batch.
    - The timegraph gained `backgroundStateAtSecond`. It yields to any
      interactive restore and checks for cancellation between replay seconds.
    - The foreground restore path is unchanged.
  - N05e local diagnostics:
    - rotating logs, Windows minidumps with a next-launch crash notice, and
      **Copy diagnostics** (logs, crash notes, dumps and preferences, never
      saves);
    - Android mirrors warnings to logcat;
    - logs carry only application-owned text, with no paths or error
      strings;
    - nothing is sent anywhere. Locations are in `native/README.md`.
  - Supervisor checks of the v1.1.93 tip:
    - both compilers' full matrix (68/68 CTests, 80 smoke runs, parity);
    - the dev reload smokes and the compiler forecast parity check;
    - seven quiet pairs against the v1.1.92 package showed median paired
      deltas of +0.020 / +0.071 / +0.145 ms at p50 / p95 / p99, against
      spreads of 0.032 / 0.159 / 0.355, with every scrub presented in one
      frame (`artifacts/int-wave8/bench-wave8/`);
    - `npm run verify` and `check:docs`.
  - Waiting on Cam:
    - the Pixel 6 Pro full-art run;
    - native CI;
    - the cutover choice (see `native/docs/cutover-assessment.md`);
    - release signing and distribution;
    - Windows symbol archiving for minidumps, which depends on distribution.

- **Wave 7 (v1.1.92, 29 Nov 2026)** completes the desktop N05 evidence and
  adds the cutover assessment.
  - N05c Android full-art package:
    - debug-signed arm64-v8a and x86_64 APKs (about 88–89 MiB) with the same
      88 assets as the Windows package;
    - an emulator (API 34 x86_64, WHPX) checked offline launch, touch
      scrubbing, Settlement, Life Map, low-memory trim, Home and foreground,
      the landscape lock and save survival;
    - it found and fixed a resume bug in which a held preview fell back to an
      earlier second while the chart was still paging in;
    - the emulator timegraph matched all 2,048 reference hashes;
    - the APK build command is in `native/README.md`. The emulator is
      additive in the shared SDK.
  - N05d reproducibility:
    - a cold local clone bootstrapped and packaged with its own toolchain:
      about 130 s clone, 375 s bootstrap and 577 s package, with every
      download pinned;
    - `dev`, `dev-clang`, `optimized`, `optimized-clang` and the packaged
      build all match step and replay parity;
    - `native/tools/check-forecast-compiler-parity.mjs` shows MSVC and clang
      forecasts identical for seeds 42, 1867 and 7 through second 32,000;
    - Debug connected smokes now have a 300 s CTest budget.
  - N06a cutover assessment: `native/docs/cutover-assessment.md` (72 Done,
    2 Partial, 0 Missing player rows, desktop native and browser measurements,
    and rollout options). The decision is Cam's.
  - Supervisor checks of the v1.1.92 tip:
    - both compilers' full matrix (67/67 CTests, 80 smoke runs, parity);
    - the dev reload smokes;
    - the compiler forecast parity check (clang ran 32,000 sim-s in 195 ms);
    - the rebuilt package's smoke from Temp with only system `PATH`;
    - `npm run verify` and `check:docs`.
  - Waiting on Cam:
    - the physical Pixel 6 Pro full-art run (the arm64 APK is ready);
    - native CI;
    - the cutover choice;
    - release signing and distribution.

- **Wave 6 (v1.1.90, 29 Nov 2026)** starts N05.
  - N05a Windows Full game package: run
    `powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/package-windows.ps1`.
    It writes a self-contained folder and `Laughing-Waffle-win64.zip` (about
    79 MiB) to `native/build/optimized/package/`. Assets resolve beside the
    executable, with a named-file error when the package is incomplete.
    Saves and preferences stay in per-user AppData, and the title and
    `--version` show the version and commit. The supervisor extracted the zip
    into Temp with only system folders on `PATH`; `--version`, the connected
    smoke and the compact settlement smoke passed.
  - N04y coverage finish and polish:
    - the context-aware Atlas/Life Map/Settlement/Locate dock;
    - shared cost icons on Life Map choices;
    - a Motion-aware forecast reveal that keeps the previous scope and series;
    - swaying Creep sprites;
    - the 640×360 Coming Dark overlap fixed;
    - dimmed graph and wheels kept behind modals;
    - toolbar layout trimmed.
  - Verification of the v1.1.90 tip, on MSVC and clang:
    - 67/67 CTests;
    - 80 app smoke runs;
    - 30 windows / 153 comparisons and 34 journals / 252 checkpoints;
    - `npm run verify` and `check:docs`.
  - Seven MSVC pairs against a `0d7f4c0e` (v1.1.89) control, with a worker
    building concurrently so spreads were wide: median paired frame deltas of
    −0.341 / −0.308 / −0.331 ms at p50 / p95 / p99. Every scrub presented in
    its requesting frame. This recovers wave 5's p50 cost. Raw reports are in
    `artifacts/int-wave6/bench-wave6/`.
  - v1.1.91 adds N05b, the development iteration loop, after its worker
    reconciled it with N05a.
    - The `dev` build live-reloads RML, RCSS, artwork, glossary and help.
      **F5** forces a reload and **F8** toggles the diagnostics overlay.
    - Reload keeps the screen, selection, viewed second and scroll positions.
      Edits to captured rule definitions apply on New Game, with a notice.
    - `gameAssetPath()` reads checkout sources in Development and `assets/`
      beside the executable in packaged and optimized builds.
    - Median incremental rebuilds: a UI `.cpp` takes 12–14 s and a sim `.cpp`
      10 s. RCSS reloads in about 0.7–0.9 s and presentation JSON in about
      0.1 s.
    - Supervisor checks:
      - the full two-compiler matrix (67/67 CTests, 80 smoke runs, parity);
      - the dev build's `--reload-smoke` at both sizes;
      - the optimized build rejects `--reload-smoke`;
      - seven pairs against the v1.1.90 package showed median paired deltas of
        −0.279 / −0.232 / −0.019 ms (p50/p95/p99), within spread, with every
        scrub presented in one frame. Absolute times were about 5 ms for both
        builds because of other machine load.
    - A full Debug CTest run times out seven UI smokes against their 60 s
      limit. The optimized presets are the supported test path.
  - Native CI awaits Cam's decision on GitHub runner use.

- **Wave 5 (v1.1.89, 29 Nov 2026)** covers the inventory's remaining Partial
  rows.
  - N04u Vassal identity: founder introduction and dossier with locked class
    tabs, successor portraits with atlas preview, Life Map node art and
    view-local route pins, a Prestige ledger, and Heirloom and relic
    comparison. It fixed the N04q tooltip overlap and the empty level-0 EXP bar.
  - N04v shell: autosave with retry/export, validated import with a slot
    picker, the pause menu, lifecycle recovery, help pins sharing one glossary,
    the guided opening, persisted Graphics and Motion preferences, Settlements
    and Souls totals, and the 640×360 settlement header fix.
  - N04w settlement depth: the Census tab, board face icons and segmented
    Charge, construction cues, the Coming Dark panel, and committed Prestige,
    time and outcome feedback.
  - N04x atlas fidelity: seeded biome interiors, peat banks, fitted Crown and
    village plans, and roads that bend around landmark foundations.
  - No simulation changes. The supervisor carried N04u's Life Map pin reset
    into N04v's relocated `refreshShell`, and derived exported save metadata
    versions from the written header.
  - Verification of the v1.1.89 tip, on MSVC and clang:
    - 67/67 CTests;
    - 80 app smoke runs, including the new `--shell-smoke`,
      `--shell-preferences` and `--chaos-smoke`;
    - 30 windows / 153 comparisons and 34 journals / 252 checkpoints;
    - `npm run verify` and `check:docs`.
  - Seven quiet MSVC pairs against a `96923091` (v1.1.88) control measured
    median paired frame deltas of +0.139 / +0.225 / +0.269 ms at p50 / p95 /
    p99, against spreads of 0.121 / 0.331 / 0.661. p50 is 0.018 ms over
    spread. The cost is in `render_present` (+0.18 ms). Every scrub presented
    in its requesting frame. Terrain bake fell from 534 to 505 ms, and chart
    bytes are unchanged. The tip remains faster than v1.1.85 at p50. Raw
    reports are in `artifacts/int-wave5/bench-wave5/`.
  - Open polish:
    - Recover the small p50 render cost.
    - At 640×360 the Coming Dark panel's header overlaps the map zoom
      buttons.
    - Behind modals (pause, outcome) the graph traces and wheel art are not
      drawn, so the dimmed graph looks empty.
    - Manual checks remain for the OS file picker, physical Android lifecycle
      and real GPU device loss.

- **Resumed 29 Nov 2026** after Cam's pause. v1.1.87 integrates wave 4,
  which covers the rest of the inventory's proposed order.
  - N04q Vassal decision and succession: one decision component with
    before→after previews, timed resolution and recaps, the level-up and
    Commission gates, the Vassal HUD, Campaign and Crossroads targets on the
    atlas, and handoff to succession or the run end.
  - N04r Research and card consequences: the Research HUD and searchable
    Library, one shared card inspector with glossary, multiplier source
    ledgers and detached Shop construction previews.
  - N04s time inspection controls: Sun/Moon wheels and the Moon reference,
    tenure focus with life-event pins, combinable series with a paged legend,
    and opt-in timeline audio (default off).
  - Sim changes are read-only queries or behaviour-preserving extractions
    (Campaign force, resolution gains, natural offer chances, multiplier
    sources). Parity is unchanged.
  - Verification of the v1.1.87 tip, on MSVC and clang:
    - 63/63 CTests;
    - 68 app smoke runs, including the new `--vassal-smoke`, `--research-smoke`
      (with silver/gold/diamond starts) and `--time-inspection-smoke`;
    - 30 windows / 153 comparisons and 34 journals / 252 checkpoints;
    - `npm run verify` and `check:docs`.
  - Frame budget, recovered in v1.1.88 by N04t (astra). It removed repeated
    toolbar sizing and per-frame document searches, and regional chart
    envelopes now share identical records. Seven quiet MSVC pairs of the
    v1.1.88 tip against a `4e5bb119` (v1.1.85) control:
    - median paired frame deltas of −0.273 / −0.293 / −0.115 ms at p50 / p95
      / p99, against spreads of 0.078 / 0.096 / 0.190;
    - every scrub presented in its requesting frame;
    - `chart_bytes` 8.05 MB (19.3 MB in v1.1.87, 7.0 MB in control).
    - p99 is noisy with about 110 scrub frames per run: one candidate run
      reached 5.03 ms. Raw reports are in `artifacts/int-n04qrs/bench-n04t/`.
    - Before the fix, v1.1.87 measured +0.235 ms at p50 against a 0.071
      spread (`artifacts/int-n04qrs/bench-merged/`).
  - Minor: the "Before edit" tooltip overlaps the decision panel's EXP row,
    and the HUD shows an empty EXP bar outline at level 0. Both are assigned to
    N04u.
  - Wave 5 from v1.1.88 covers the inventory's remaining Partial rows:
    - N04u Vassal identity, succession choice and Life Map planning;
    - N04v shell, saves, help and onboarding (including the 640×360
      Overview crowding from N04p);
    - N04w settlement depth, global threat and feedback;
    - N04x atlas fidelity (interiors, wetlands, city plans and roads).

- **Resumed 25 Nov 2026.** Cam benched the browser performance backport and the
  laptop worker setup (the laptop keeps sleeping). Native app work continues.
  - If the laptop setup resumes, check `%LOCALAPPDATA%\Programs\portable`
    first, because the cancelled portable install may be partial.
  - On `main`, direct to main with history kept:
    - v1.1.82–1.1.84: N04j settlement inspection, N04k living map, N04m
      settlement crests and map readouts, N04l atlas fidelity and atmosphere,
      and the N06 coverage inventory. The supervisor restored the late restore
      poll in N04j so scrubs present in the requesting frame.
    - v1.1.85: the first three coverage items.
      - N04n run time, outcome and restart: rate transport (±1×/±256×, Hold,
        Follow, Back to Live), confirmed Live Advance, the survival strip, Game
        over / Dynasty complete with read-only history, and confirmed New Game.
      - N04o complete Shop transactions: a detached tableau draft with explicit
        placement, undo, discard and recovery, and a single validated checkout.
      - N04p territorial inspection: garrison support with shared eligibility,
        the Monster-held ruin presentation, settlement cycling, and itemised
        Stock and neutral storefront readouts.
  - Verification of the v1.1.85 tip, on MSVC and clang:
    - 56/56 CTests and the connected smoke;
    - at both sizes: the settlement, crest, interaction, run (plus the
      last-tenure and territorial-loss starts), Life Map/Shop and territory
      smokes, and the shell captures;
    - 30 windows / 153 comparisons with zero masks;
    - 34 journals / 252 replay checkpoints;
    - `npm run verify` and `check:docs`.
    - Long benchmark, three runs per compiler on a quiet machine with no
      paired control: frame p99 2.80–2.84 ms on MSVC and 2.21–2.29 ms on clang
      (one noisy clang run reached 4.23 ms). Every scrub presented in its
      requesting frame. Raw reports are in `artifacts/int-n04nop/bench/`.
  - Next wave, from the coverage inventory's proposed order: the Vassal
    decision and succession sequence, Research and card consequences, and time
    inspection controls (Sun/Moon wheel, tenure focus, series, opt-in audio).
  - Still open:
    - Compact layout: the settlement panel's Overview button crowds the
      Live time readout at 640×360.
    - Pixel validation is pending while Cam uses the phone. Build with
      `native/tools/bootstrap-android.ps1`, run
      `native/tools/benchmark-android-timegraph.ps1`, and stop HiSuite first.
    - The sparse event-records proposal still awaits Cam.
    - Rule-level performance options stay on hold.
  - Notes: the `--capture DIR` shell smoke expects a fresh directory. An
    existing save in slot 1 fails it with "Manual save did not return to the
    game". Delete `native/build` in merged worker worktrees when C: runs low.
    The Node 24 preview test in `npm run verify` is flaky, so re-run it once.
- History below this line predates the 25 Nov resume.

- State, 19 Nov 2026: the wave that resumed from e6cef481 is merged into
  `t3/native-rebuild-planning` (local, not pushed). Every tick stage is
  ported, including all of Vassal. Native New Game builds second-zero
  states.

  Supervisor verification of the merged optimized MSVC build:
  - 36/36 CTests passed. That includes `pipeline_steady_state_allocations`,
    which is now enabled with zero allocations after warmup, and the
    2,048 s cross-compiler hash fixture.
  - All 829 stage pairs across 18 stages passed.
  - 30 step windows (153 comparisons) passed with **zero masks**.
  - New Game matched 5 exact second-zero states, plus 10 windows started
    from native states (92 comparisons).
  - The N03g merge was also checked on `optimized-clang`: 34/34 CTests,
    and 23 windows that agreed hash for hash with MSVC.

  Pipeline cost before pass 4, with the N03e-3q-3 method (CPU 15, 5 runs, medians):
  - Opening: **19.3 µs/sim-s**. Food 8.9, Birth 3.5, phase drain 2.8,
    seasonal 1.2.
  - Late: **23.3**. Birth 6.5, Food 5.2, drain 5.1.
  - Budget: 10–12 on desktop, so about 2× remains.

  Open items:
  - L4: Android arm64 hashes. They need a device (see N03g).
  - N03f actions and replay (L2): `rebuildStateAtSecond` and actions.
  - Performance, next pass: exact rules first. The three rule-level
    proposals in N03e-3q-3 (inverse-binomial Birth, Death sampling,
    deferred Practice diagnostics) await Cam's call.
  - v53 browser catch-up, after PR #107 merges.
- Coordination: one supervising session sets design and reviews and integrates
  delegated items on its branch. Each item has one owner at a time.
- Wave started 19 Nov 2026 from 6baa16dd (merged):
  - N03f L2 actions and replay: merged from 48e60bdf (48302da1).
    - Supervisor re-verification on MSVC and clang: 38/38 CTests,
      829/829 pairs, and 30 windows with zero masks.
    - Replay: 7 journals, 18 action kinds and 58 browser checkpoints matched
      in all three replay modes on both compilers. New Game checks passed.
    - Random `rebuildStateAtSecond` latency over 32,000 s: 0.31 ms p50 and
      0.48 ms p95 on desktop.
    - The schema change (`origin` nullable on shop draft edits) matches the
      browser's `moveVassalShopStructure`.
    - Pipeline is now **17.4 opening / 20.9 late** µs/sim-s.
    - Remaining action kinds have owners in the N03f section.
- **Physical device session, 19 Nov 2026 (Cam's Pixel 6 Pro `raven`, Android
  API 37, arm64, USB). Merged v53 build.**
  Command: `native/tools/benchmark-android-timegraph.ps1`. Reports are in
  `artifacts/n04b/android-v53/`.
  - **L4 holds:** the 2,048 s per-second hash stream was byte-identical to
    the Windows reference.
  - Timegraph, 3 runs each. No big-core affinity was available, so the
    scheduler chose the core. The phone was charging over USB.

    | Fixture | sim-s/s | Restore p50 / p95 / p99 ms | Charged MiB |
    | --- | --- | --- | ---: |
    | Seed 1 ordinary (ends 5,700) | 31.8–33.4k | 0.83 / 1.42 / 1.64 | 51 |
    | Seed 2026 late ordinary (ends +1,486) | 43.2–47.8k | 0.75 / 1.30 / 1.49 | 14 |
    | Seed 1 longevity 32,000 s | 88–108k (296–362 ms) | 0.31 / 0.56 / 0.83 | 98 |
    | Seed 2026 late longevity 32,000 s | 99–126k | 0.33 / 0.54 / 0.91 | 100 |

  - The measured phone/desktop ratio is about **1.3–1.4×** (desktop seed 1
    ordinary is 43.2k sim-s/s), not the assumed 2.5–3×. The ordinary
    forecast sits at the 32k sim-s/s target, and restore is well inside
    4 / 8 ms.
  - Harness fix: timegraph reports overwrote the `seed-1.json` input on the
    device, so the longevity run read a report and crashed with a null
    `gameConfig`. Reports are now `report-<case>.json`, and the tool throws
    if `gameConfig` is missing.
  - Windows-side setup: Huawei HiSuite held the ADB interface exclusively
    (adb `Access is denied`). Stopping its service freed the phone.
    `adb` (platform-tools 37.0.1) is now in
    `native/.tools/android-sdk/platform-tools`.
- Active owners (wave started 19 Nov 2026 from f781c456, after Cam's direction
  on app UX):
  - Direction: build proper videogame interaction (states, feedback,
    motion, confirmations), and improve code-rendered visuals freely in the
    game's tone. The browser build is a content and layout reference only.
    Gameplay rules stay exactly as ported.
  - N03i native catch-up to browser 9123ed72 (PR #108): merged from
    3ccd066b. The baseline is now 9123ed72.
    - `ensure_moon_region_result` (shared with Death and Migration) creates
      a missing row by appending it to the current Moon's bank. Conquest
      creates the row before the controller transfer, as in the browser.
    - New journal `action-campaign-nest-mid-moon` (second-2 conquest).
    - Supervisor re-run: 45/45 CTests on MSVC and clang, all 18 stages of
      pairs, 30 windows with zero masks, 34 journals and 252 replay
      checkpoints, and the New Game checks.
    - Pipeline 16.0 / 18.2. Longevity forecast 32,000 s in 250 ms.
  - N04g app integration (N04e shell and N04f interaction): merged from
    d92ba425.
    - The title uses the Frontier Watch art. Continue shows the autosave
      it will open. Save and Load show slot metadata and empty, corrupt or
      incompatible states. Overwrite and abandon need confirmation. Saves
      post a toast. The map shows region names.
    - Supervisor re-run: 48/48 CTests and the connected smoke on MSVC and
      clang, 30 windows with zero masks, and 252 replay checkpoints.
    - Worker Windows numbers: first playable 689 / 655 ms (MSVC / clang),
      1000-year forecast 299 / 226 ms, scrub p95 1.65 / 1.34 ms, every scrub
      within 2 frames.
    - Pixel app validation is **pending by Cam's choice**: the phone is in
      daily use. The APK and `benchmark-android-timegraph.ps1` are ready for
      a later session.
  - N04h Life Map and Shop flows: merged from 7342ce36.
    - Covers Vassal selection and reroll, the Life Map route, node
      decisions with cost, risk and outcome, succession, and the Shop
      (placement preview, slot unlocks, roads, itemized checkout,
      unavailable reasons). Map labels are now collision-aware.
    - Supervisor audit of the 148-line `sim/vassal` change:
      - pure extractions (`immediate_risk`, `mortality_at`, `next_unlock`);
      - `purchase()` fills a quote receipt before the unchanged
        affordability checks (55 rejections still match);
      - the read-only `quote_shop` dry-runs on a state copy only when
        rebuilding a live, actionable shop view, never while scrubbing.
    - Supervisor re-run: 50/50 CTests and the connected smoke on MSVC and
      clang, 30 windows with zero masks, and 252 replay checkpoints.
      `npm run verify` passed after `npm ci` and the `check:docs` link fix.
  - N04i forecast and timegraph experience: sol 6.2 worker on
    `t3/native-forecast-experience`.
  - N04j settlement view depth: sol 6.2 worker on
    `t3/native-settlement-view`.
  - Disk: C: fell to 2.2 GB free. The supervisor deleted `native/build`
    in 39 merged worker worktrees (49.2 GB), keeping worktrees, branches
    and artifacts. C: then had 59.5 GB free.
  - Next after N04f: the Life Map and Shop flows, built on the N04f
    components.
- Previous wave:
  - N03h v53 catch-up: merged from bd2aeedd. Supervisor audit: uint32 RNG
    cursors match the browser's `>>> 0`; the clock derives from the tick
    index; and the late allocation test's threshold override is test-only.
    Supervisor re-run: 45/45 CTests on MSVC and clang, all stage pairs
    after removing 5 stale v52 capture directories, 30 windows with zero
    masks, 242 replay checkpoints, and the New Game checks. Pipeline is
    now 15.8 / 17.8.
  - Browser Housing fix (Campaign conquest restoring a ruin mid-turn):
    PR #108 is open and awaits Cam's merge authorization. It is not part
    of the N03h target.
- Wave started 19 Nov 2026 from 6c803fd3 (merged):
  - N03e-3q pass 6: merged from c4ecf242.
    - Shared trace chunks are retained once per cursor run, standalone
      scheduled Stock recipes are compiled, and scalar receipts are packed.
    - Supervisor audit: chunk lifetime is pinned by the page's first
      owning ref; the recipe fast path applies only when admission proves
      a single generateStock effect with no inputs, population or external
      action; and absent versus present-empty receipt fields are kept.
    - Supervisor re-run: 42/42 CTests on MSVC and clang, 829/829 pairs,
      30 windows with zero masks, 242 replay checkpoints, and the New Game
      checks.
    - Pipeline **16.1 opening / 21.2 late** µs/sim-s. The longevity forecast
      ran 32,000 s in 252 ms.
    - Remaining gap to 10 µs: about 6 opening and 11 late. Measure the
      Pixel before another pass.
  - N04d connected Windows slice: merged from cee8c47c.
    - `waffle_native_game.exe --seed <n>` or `--load <save.json>`. The loop:
      select a settlement, inspect a Practice, confirm a Practice Reform
      reorder (which starts a new forecast), scrub the population strip
      (map and board show the restored state), then return to Live.
    - Supervisor re-run: 45/45 CTests on MSVC and clang. The connected
      smoke passed: generation 5, 5 actions, scrub t=227, live t=148.
      Windows passed and 242 replay checkpoints matched.
    - Worker measurements (MSVC, i9 + RTX 3080, 1120×640): first playable
      729 ms; frame p50/p99 1.1/1.6 ms during a 1000-year forecast; loaded
      scrub input-to-present p95 2.6 ms (2 frames); private memory 217 MiB.
    - Deferred: full Life Map and Shop workflows, save slots, terrain art,
      previous-forecast overlays, reveal animations, and Pixel.
  - Next ready, pending Cam:
    - The Pixel 6 session (`native/tools/benchmark-android-timegraph.ps1`)
      for L4 hashes and phone timings.
    - Rule-level performance options (lighter observable traces,
      inverse-binomial Birth, lunar cadence).
    - The scope and UX priorities for expanding the connected slice.
- Wave started 19 Nov 2026 from 48302da1 (merged):
  - N04a headless forecast core (`waffle_timegraph`): merged from 6cd2f9d6.
    - Supervisor audit:
      - restores copy the anchor and journal under the lock and replay
        outside it;
      - generation checks drop stale publishes and restores;
      - COW page reference counts are atomic (acq_rel/acquire), and the
        arena is mutex-guarded.
    - Supervisor re-run: 42/42 CTests on MSVC and clang, 30 windows with
      zero masks, and 58 replay checkpoints.
    - `waffle_parity timegraph`, seed 1 ordinary: 4,890 s (Monster Overrun)
      in 117–122 ms, about 41k sim-s/s.
    - Seed 1 longevity fixture: 32,000 s in 272–304 ms, 105–118k sim-s/s.
      This fixture uses 64 s phases and no Monster expansion.
    - The desktop dream target is met. Pixel 6 is unmeasured.
  - N04b forecast memory accounting and Android harness: merged from 1fc1c0ba.
    - The ledger is within ±10% of private-byte growth on every fixture and
      on both compilers.
    - A `GrowthLimitReached` exception abandons only the unpublished step.
      Residual risk: a throw inside a `noexcept` path would terminate the
      program, though the pressure tests reach the limit cleanly on both
      compilers.
    - Supervisor re-run: 42/42 CTests on MSVC and clang, 30 windows with
      zero masks, and 242 replay checkpoints. The seed 1 longevity run did
      32,000 s in 282 ms, charging 233.5 MB.
    - Harness: `native/tools/benchmark-android-timegraph.ps1`. It has not
      run, because no device was attached.
    - Finding: one 1000-year generation charges about 225–240 MiB (summaries
      83, anchor tables 57, retained history 81), so a successor stops
      around second 4,400 while the previous generation is kept.
  - N04c forecast memory reduction: merged from dec85a18.
    - The largest 1000-year generation is now 117.5 MiB (it was 222–241).
      With the previous generation retained, the successor reaches the full
      horizon; the largest pair is 228 MiB.
    - Supervisor audit:
      - Summary interning stores an index to a bit-identical earlier
        record, under the forecast mutex.
      - Packed trace records use a presence mask, with present values stored
        as their object representation (null stays distinct), and the
        generated field visitor drives both encode and decode.
      - Payloads grow from the back of the chunk inside the reserved record
        span.
    - Supervisor re-run: 42/42 CTests on MSVC and clang, 829/829 pairs,
      30 windows with zero masks, 242 replay checkpoints, and the New Game
      checks.
    - Seed 1 longevity: 32,000 s in 257 ms, charging 107.6 MB. Seed 1
      ordinary: 4,890 s in 112 ms, charging 44.5 MB. Pipeline 17.6 / 21.4.
  - N03f L2b remaining action kinds: merged from a75f3478 (259987e0).
    - The `parity_run` option conflict was resolved by keeping both
      `--rejections` and `--timegraph-hashes`.
    - Supervisor re-run: 42/42 CTests on MSVC and clang, 829/829 pairs,
      30 windows with zero masks, and the New Game checks.
    - Replay: 33 journals and 242 browser checkpoints in all three modes,
      plus 55 rejection probes with no state change, on both compilers.
    - The schema relaxations (optional intervention `targetRegionId`/`tier`,
      shop `inventoryIndex`) come from browser-captured states that round-trip.
    - The legacy hub override and pre-v52 regional actions stay with the
      native save integration owner.
    - Browser defect found: Campaign conquest that restores a ruin mid-turn
      leaves no Moon-turn report row, so Housing throws at `housing.js:65`.
      It is present on main v1.1.78. A sol 6.2 project thread owns the
      browser fix and PR, which needs Cam's merge authorization.
  - N03e-3q pass 4: merged from 83cac22d.
    - The supervisor audited the staffing-cache invalidation (ledger
      reindex, `rebuild_listeners`, the `sitesDirty` bypass) and Birth's
      deferred application (only the rolls draw RNG).
    - Re-verified: 36/36 CTests, 829/829 pairs, 30 windows with zero masks,
      and the New Game checks.
    - Pipeline is now **18.4 opening / 22.7 late** µs/sim-s.
    - Plan: [n03e-3q-pass-4-budget](docs/n03e-3q-pass-4-budget.md).
      1000 game years per wall second allows 31.25 µs per published second
      on desktop, so the desktop dream target is within reach. Pixel 6 is
      the binding constraint, at a projected 15–21k sim-s/s against 32k.
  - N03e-3q pass 5, shared trace storage: **adopted by the supervisor**
    (ef3d3daf).
    - The worker stopped below the 2 µs threshold, saving 1.144 opening and
      1.173 late, and retired the prototype on its branch. The supervisor
      restored the code from 05c81306, because it is exact, improves
      restore p95 and cuts retained anchor bytes by about 5%.
      [Measurements](#n03e-3q-pass-5--shared-practice-trace-storage-stopped-19-nov-2026).
    - Ownership was audited. A value copy opens a fresh chunk for its next
      write, records are immutable once published, receipts allocate inside
      the chunk, and the last handle frees it.
    - Re-verified on MSVC and clang: 36/36 CTests each, 829/829 pairs,
      30 windows with zero masks, and the New Game checks.
    - Pipeline is now **17.5 opening / 21.7 late** µs/sim-s.
    - Next performance step: measure enqueue, receipt construction and
      publication separately before trying another storage layout.
- Previous wave, merged:
  - N03e-9 535f641d (merge 56baea63)
  - N03g ae3ccaa6 (efba073f)
  - N03f-3 33208558 (9afb8501)
  - N03e-3q-3 2b51bcb8
  - Supervisor fix: the prelude `death-committed-arrivals/2035` mismatch.
    The exhibit had used a hand-built prelude from before N03e-8 was
    merged. It now calls the browser's `stepUnrest`. Also added
    `waffle_parity stage --write-actual <file>`.
- Accepted choices: [README](README.md), [ARCHITECTURE](ARCHITECTURE.md) and
  [THIRD_PARTY.md](THIRD_PARTY.md). C++/SDL3/RmlUi stays the stack. The
  bootstrap renderer is SDL3's default 2D renderer, not RmlUi's SDL_GPU/SDL_GL3 samples.

Use `pending`, `ready`, `active`, `blocked`, `done` for item status. Split an oversized item
into bounded tasks with their own completion criteria. Record scope, resumable
status and evidence here; the item's PR carries the change discussion. Keep one
active owner per item.

## N01 - Reproducible native bootstrap (done)

Issue: #95. Commands: [README](README.md), [AGENTS](AGENTS.md).
Pins and licenses: [THIRD_PARTY](THIRD_PARTY.md).

The independent native demo has no gameplay simulation, GameState, RNG or
replay implementation. Browser schemas stay GameState 51, GameConfig 31 and
runner saves 33 (game 1.1.68). The separate browser checkpoint fix is covered
by the browser verification suite.

Windows evidence, 14 Nov 2026, independently repeated after Android integration:

- MSVC 19.50.35730.0, toolset 14.50.35717, Windows SDK 10.0.26100.0,
  CMake 4.5.0, Ninja 1.13.2. Tool environment changes are process-local.
- Development and optimized configure/build commands exit 0.
- Both profiles pass 2/2 CTests: headless text/input and UTF-8 asset paths.
- Both rendered smoke checks exit 0: Direct3D 11, 16912 varying pixels,
  one texture, eight draws and one click. Readback is not visual inspection.
- Dependency objects live under each binary tree's _deps. Returning to dev
  after optimized requires no rebuild. No shared Debug/Release object cache.
- Listener lifetime extends through RmlUi shutdown; UTF-8 file reads use
  wide paths on Windows. Two negative controls detect the old failures.

Android evidence, same day:

- Temurin JDK 17.0.21+9, SDK platform/build-tools 35, NDK r30
  (30.0.16248370), Gradle 8.12 and AGP 8.7.3.
- The worker built a debug APK; the parent then rebuilt the merged source
  in the primary checkout with its spaces in the path, reusing the worker's
  project-local tool/download cache. Cold downloads were not repeated.
- bootstrap-android.ps1 now downloads pinned missing archives itself and
  validates hashes, confines extraction/removal to local tools/output, and
  supports an explicit native workspace ToolsRoot. No machine install occurs.
- The package contains arm64 libmain.so with SDL_main, libSDL3.so, the RML
  document, font and font license. minSdk 31, target/compileSdk 35.
- Output: native/android/app/build/outputs/apk/debug/app-debug.apk; copied to
  artifacts/grok-nov14-spend/android-bootstrap/app-debug.apk with inspection.
  Signing is a local debug key. No device install, run, lifecycle or phone
  performance evidence exists. llvm-mingw was not used.

The renderer implements the demo's geometry, textures and scissor needs;
layers, filters and clip masks remain outside this bootstrap. It is not the
final graphics-backend decision. N02 owns representative effects and Pixel 6
proof. N03 owns arithmetic/serialization contracts and native simulation.

## N02a - Representative presentation slice on Windows (done)

Render existing map and card artwork and a representative inspector using
RmlUi. Exercise layering, clipping, scrolling, long text, changing numbers,
mouse and emulated touch input, and window resizing. Choose the graphics
backend from evidence: SDL_Renderer or SDL_GPU behind RmlUi's render
interface, with the clip masks and filters the slice needs. Add a frame-time
harness that records p50/p95/p99 frame times and memory from optimized builds.

Done when the slice runs on Windows from the documented commands, with
reproducible startup/frame-time/memory baselines, and the backend decision and
required effects are documented. Synthetic UI timings are not full-game
performance measurements.

Result, 19 Nov 2026 (merged from `t3/native-presentation-slice` 9b3da861).
The slice shows a layered regional map with pan and zoom, five illustrated
Practice cards and an RmlUi inspector. The inspector has long scrolling text,
live numbers and a nested contribution ledger that restores scroll position on
Back. Mouse and SDL finger input give press feedback, and resize works at
844x390. Image decoding uses stb_image 2.30 (PNG only, pinned by SHA-256).
Backend: SDL_Renderer is kept provisionally. The slice uses only transforms
and scissors; the headless test recorded no clip-mask, layer or filter
requests. The bridge passed smoke on D3D11 and on SDL's GPU-backed D3D12 and
Vulkan. Direct SDL_GPU remains the path for stencil and shader effects.
Optimized bench, 1120x510 on an i9-10900K with an RTX 3080, D3D11 x3:
first present about 0.5 s. Frame p50/p95/p99 0.45/2.3/2.6 ms; CPU-side p99
about 0.6 ms. Working set 131 MiB; estimated textures 83 MiB, of which the
card atlas is about 60 MiB. The supervisor's merged optimized build passed
6/6 CTests and `--smoke`. Unverified: the updated Android build, Pixel 6,
lifecycle and sustained behavior (N02b). These are desktop baselines only.

## N02b - Pixel 6 device validation (blocked: needs Cam and the device)

Install and run the N02a slice on a physical Pixel 6. Exercise touch,
pause/resume and surface/resource recreation. Record frame tails, memory,
startup and thermal behavior, and set provisional frame-tail, scrub-latency and
memory budgets for N04. An emulator result does not satisfy this item. A
scripted adb install/run/log-capture helper may be prepared beforehand.
N02c provides it: run `native/tools/phone.ps1 -Lane player` for this item's
measurements, and the default dev lanes while fixing what the device finds.

Screen fit, done 30 Nov 2026 on the Pixel 6 Pro (3120x1440, 3.5 px/dp, about
891x411dp):

- The game was inset on every side because SDL's safe area includes gesture
  edges and system bars. `WaffleSurface` now reports only the cutout (145px on
  the left).
- The title card overflowed the 7%/15% shell box. The `820px` width rules
  never match on a phone, because RmlUi compares physical pixels. A last-in-file
  `@media (max-height: 480dp)` block now:
  - widens the shell panel and tightens the title spacing;
  - grows the timegraph so its two series labels no longer overlap;
  - shortens the Life Map candidate portraits so the stat lines show.
- Checked on the device: title (no scroll), Regional Map, settlement panel and
  Life Map candidates.
- v1.1.100: the `@media (max-height: 480dp)` block was dropped when main's
  layout rebuild (v1.1.98) was merged. The rebuild replaced the title markup it
  targeted and has its own short-screen rules, and native layout now follows
  the browser. `WaffleSurface` stays. Recheck the fit on the phone with the
  rebuilt layout.

Desktop is unchanged except windows under about 375px tall. Dev CTest
connected and headless: 15/15 pass on the final run. However,
`connected_interaction_smoke` took 59.3 s of its 60 s limit. Earlier runs timed
out at 60 s (one with the committed stylesheet), and a manual run with the
same software renderer took 70 s. So it is close to the limit on this machine,
and this change did not cause that. Still open for N02b: touch input across screens, pause/resume, frame tails,
memory and thermals.

## N02c - Phone iteration lanes (device-verified)

Owner: Claude session on `t3/mobile-build-iteration` (Cam asked for it on
29 Nov 2026). Objective: a fast, repeatable path from a C++, UI or art change
to the phone. The paused wave-4 branches in the Handoff are untouched.

What exists (see [README phone iteration](README.md#phone-iteration)):

- Gradle `full` and `dev` flavors install side by side (`org.waffle.nativedemo`
  and `.dev`). versionName/versionCode follow `package.json`.
- `tools/android-stage.ps1` stages `base/` (UI, font, opening config) and `art/`
  under ignored `native/build/android-assets`. `bootstrap-android.ps1` uses it,
  gains `-SetupOnly`, and now builds `full`.
- Dev builds define `WAFFLE_ASSET_OVERLAY`. `waffle::assetPath` makes
  `readAsset`, the RmlUi file interface and RmlUi texture loads read
  `<external files>/overlay/<path>` first, then the APK. Other builds return the
  path unchanged.
- `tools/phone.ps1` hashes the code inputs and the staged trees. It compares
  them with the phone's `overlay/deploy.json` and redeploys only the stale
  lanes:
  - `code`: incremental `assembleDevDebug` on the daemon, then `adb install -r`;
  - `ui` and `art`: per-file pushes.

  It then restarts the dev app and saves its logcat to `artifacts/phone/`. It
  also has `status`, `launch`, `logs` and `full` (archived APK), wireless
  `-Pair`/`-Connect`, and an `-Adb` override.
- The title screen shows `v<version> - <channel>`. Dev installs add the branch
  and per-lane hashes from the deploy record.

Impact: presentation and tooling only. No simulation, RNG, schema, save-format
or replay change. The overlay applies only to dev APKs. Asset reads are
presentation inputs, and captured run definitions are unaffected.

Verification, 29 Nov 2026, desktop only (no phone attached):

- Desktop dev build of `waffle_native_game` and `waffle_native_demo`;
  `ctest --preset dev -R connected_`: 12/12 passed. The title capture shows the
  badge.
- `phone.ps1` against a scripted fake adb that simulates the phone's
  filesystem and package list (scratch only, not committed):
  - fresh device: all three lanes. Dev APK 13.2 MiB (the full APK is
    75.2 MiB); first dev build 4 m 31 s; 43 art and 7 base files pushed.
  - `-Lane status` after one RCSS edit: only `ui` stale.
  - The auto run then pushed one file and relaunched in 4 s.
  - `-Lane code -Force` with no change: Gradle 7 s, run 10 s. After a
    one-file C++ edit: Gradle 15 s, run 18 s.
  - `-Lane full`, first build: 4 m 22 s for a 75.2 MiB APK, archived as
    `artifacts/phone/apks/v1.1.87-66da0a8-def2f22-full.apk`.
  - Zip inspection:
    - dev: `assets/` holds `game` and `ui` only, and `libmain.so` has the
      overlay path and `v1.1.87 · dev`;
    - full: 43 `images` assets, no overlay, `v1.1.87 · full`;
    - `aapt2` badging: `org.waffle.nativedemo.dev`, versionCode 1001087,
      versionName `1.1.87-dev`.
- Fixed during verification: Gradle's daemon inherited the script's output
  pipe, so a caller that captured output waited forever.
  `Start-Process` redirection now isolates it.

Device run, 30 Nov 2026, Cam's Pixel 6 Pro (`raven`, API 37) over USB:

- Physical-phone evidence: real `adb install -r`, adb pushes into
  `/sdcard/Android/data/org.waffle.nativedemo.dev/files/overlay`, and overlay
  reads through `SDL_GetAndroidExternalStoragePath`. The dev app launched and
  stayed running, with no fatal or error lines after the fix below.
- Two fixes found on the device:
  - The app could not enter the overlay folders, and the log showed `Could not
    read images/sprite-sheets/full-map-content-prototype.json`. Cause: adb
    creates folders as `shell:ext_data_rw 2770`, and the app process
    (`Groups: 9997 20306 50306`) is not in `ext_data_rw`. The files themselves
    were `666`. `Save-DeviceRecord` now runs `find overlay -type d -exec chmod
    0771`. After that, a fresh run (overlay deleted) loaded all art cleanly.
  - `Start-Process -Wait` in PowerShell 5.1 also waits for descendants, so a
    run that started a new Gradle daemon hung after `BUILD SUCCESSFUL`.
    `Invoke-Gradle` now waits on the gradlew process handle only. This was
    re-checked with the daemon stopped first.
- Timings (APK build plus install over USB):
  - fresh device with the dev APK up to date: all lanes in 18 s; 7 base and
    43 art files (62.2 MB) pushed in 2.4 s;
  - one RCSS change: `ui` lane, one file, 1.2 s, no relaunch;
  - one-line C++ change: `code` lane in 19.8 s (Gradle 16.6 s, install 2.5 s);
  - revert of that change: 8 s to launch;
  - `-Lane full`, APK already built: archived, installed the 75.3 MB
    `org.waffle.nativedemo` alongside the dev app, launched, 28.7 s.
- `first_present_ms` read about 5 s on every run. The phone was locked, so the
  activity got `onPause`/`onStop` straight after `onCreate`; that figure is not
  a start-up measurement. `Start-App` now sends `KEYCODE_WAKEUP`. That does not
  get past a secure keyguard.

Unlocked check, 30 Nov 2026 (`phone.ps1 -Lane launch`):

- No `onPause` after launch; `N04E first_present_ms=811.6`.
- The title art loads from the overlay.
- A swipe scrolls the title card.
- The badge reads `v1.1.87 · dev` and `t3/mobile-build-iteration · code
  66da0a8 · ui 542f2e9 · art def2f22`.
- Screenshots: `artifacts/phone/device-first/title-dev.png` and
  `title-dev-scrolled.png` (ignored).

The device run also found a layout issue for N02b, which predates N02c. On the
3120x1440 (20:9) screen, the title draws in a centred 16:9-ish box with wide
empty bands, and the card is taller than that box. "World seed", New Game, Load
and the badge are below the fold until you scroll.

Next ready action: N02b on the device with `phone.ps1`. Start with
filling the 20:9 viewport and the title fit, then touch, pause/resume and frame
tails. N02d (in-app updater) waits for Cam.

## N02d - In-app dev updater over Tailscale (device-verified)

Owner: Claude session on `t3/mobile-build-iteration` (Cam asked for it on
30 Nov 2026, with the screen fit). Objective: Waffle Dev pulls builds from the
always-on desktop without a cable.

What exists (see [README desktop updates](README.md#desktop-updates-no-cable)):

- `phone.ps1 -Lane publish [-Slot name]` builds the dev APK and publishes the
  branch's code, UI and art to `%LOCALAPPDATA%\WaffleDev`. It needs no phone.
  Files and APKs are stored once by SHA-256 under `objects/`, and each slot is a
  JSON manifest under `slots/`. Before any dev build, `phone.ps1` writes
  `assets/dev/update.json` into the dev APK: the desktop's Tailscale and LAN
  URLs, the shared key and the code hash.
- `tools/dev-update-server.mjs` (Node built-ins only) serves the slots and
  objects on port 5190. It checks the `X-Waffle-Key` header and gzips downloads
  when that saves at least 10%. `dev-update-server.ps1 -Install` registers
  the per-user logon task "Waffle Dev update server" (headless `conhost`).
  `-Status` and `-Remove` are also available.
- Dev flavor only (`native/android/app/src/dev`): `DevHooks` runs a check
  when the game resumes, at most every 30 s. `DevUpdateActivity`, in its own `:updater` process, offers
  the update, applies it and restarts the game. There is also a launcher
  shortcut, **Builds**, for picking another slot. `DevUpdates` handles the
  manifests, the SHA-256-checked downloads, the overlay and `deploy.json`
  (shared with adb deploys), and the PackageInstaller self-update. The full
  flavor gets an empty `DevHooks`. The dev versionCode is fixed at 1, so
  switching to an older build is never a downgrade.
- `phone.ps1`: dev installs use `adb install -r -d`, and the overlay folders
  adb creates are `0777` so the app can write there too. The deploy record
  carries `slot` and `source`.

Impact: dev tooling and the dev flavor only. No simulation, RNG, schema,
save-format or replay change. The full app gains only the empty hook.

Device run, 30 Nov 2026, Pixel 6 Pro (API 37), phone Tailscale off, so it used
the LAN address:

- Code update in-app:
  - the prompt showed `t3/mobile-build-iteration`, "Changed: code";
  - the 13.3 MB APK downloaded in 0.6 s (gzip);
  - the one-time "Install unknown apps" permission was needed;
  - then Android's "Update this app?", then Google Play Protect: "Harmful app
    blocked", passed with "Install anyway" after Cam agreed.
  - After the install, the updater received the result and restarted the game
    on the new code. The installer of record became the app itself, and
    `deploy.json` took the new code hash.
- UI update in-app (an RCSS change): the game was back in front 0.6 s after
  the tap, first frame in 877 ms. `phone.ps1 -Lane status` then reported all
  lanes ok.
- Second code update: Android's confirmation still appears
  (`USER_ACTION_NOT_REQUIRED` does not apply to this self-update). Play Protect
  then showed "App scan recommended". "Install without scanning" asked for
  Cam's fingerprint. After that it installed and the game restarted by itself.
  So, on this phone, each in-app code update takes Update, the Android
  confirmation, a Play Protect override and the fingerprint. UI and art take
  one tap.
- Slot switching: with a temporary slot `switch-test` (same code, gold badge),
  Builds -> switch-test brought the game back in 0.6 s with the gold badge.
  Switching back restored `t3-mobile-build-iteration`, and `phone.ps1 -Lane
  status` reported all lanes ok. The test slot was then deleted.
- Fixed during the device run:
  - Android re-creates the update screen after a self-update, and it then sat
    on top of the game as a stale picker. In prompt mode with nothing stale it
    now closes, and `onNewIntent` reloads a screen that is already open.
  - Each new process waited out the unreachable tailnet address (2.5 s). The
    app now tries the last address that answered first, and the connect
    timeout is 2 s.
  - Picker rows and the title badge name a custom slot, for example
    `switch-test (t3/mobile-build-iteration)`.

Over Tailscale, 30 Nov 2026, after merging main v1.1.96 into the branch
(v1.1.97). The phone was on mobile data with Tailscale on (tailnet address
100.92.205.71); there was no adb link and no Wi-Fi.
- The build was published as code `190eb8e`, ui `02c8fa8`, art `ca1fdd7`.
- The app fetched the slot list and manifest at 02:11:57Z.
- It then fetched 41 UI and art files (12.7 MB), finishing at 02:12:07.
- The 14.8 MB APK (gzip) took 3.1 s, ending at 02:12:11.
- It checked in again at 02:12:21.
- After Cam confirmed (Android confirmation, Play Protect, fingerprint), the
  title read `v1.1.97 · 755bdedf1041 · dev` and `t3/mobile-build-iteration ·
  code 190eb8e · ui 02c8fa8 · art ca1fdd7` (Cam's screenshot). The commit is
  the pre-merge HEAD, because the build ran before the merge was committed.
- The full app (Laughing Waffle) was not covered by the updater then. It stayed
  at the v1.1.87 build that adb installed. v1.1.100 adds it (below).

v1.1.100, 1 Dec 2026: merged main v1.1.98 and v1.1.99. v1.1.98 brought N08b's own dev flavor
in the same package. They are now one dev app:

- Flavors are main's `player` and `dev`. The dev app is "Laughing Waffle Dev"
  (`DevWaffleActivity`, case links, three starter shortcuts) plus the overlay,
  updater and a fourth shortcut, **Builds**. Both APKs pack every asset, so
  the dev APK installed from N08b's LAN page works without an overlay. The
  player versionCode follows the version (main); the dev versionCode is fixed
  at 2000000000, so switching to an older branch is never a downgrade.
- `phone.ps1` regenerates the starter cases before dev builds, launches
  `DevWaffleActivity`, and renames `-Lane full` to `-Lane player` (`full`
  still works). `bootstrap-android.ps1` keeps main's `-Dev` and this branch's
  staging and `-SetupOnly`.
- Publish builds both APKs and stores each as a recipe (`apk-recipe.mjs`):
  entries of 32 KB or more as separate objects, the rest as one glue object.
  The phone (`DevApks`) rebuilds an APK from entries in either installed app
  and the overlay, downloads the rest, and checks each piece and the whole
  file. A code change downloads about 5 MB (gzipped `libmain.so`) instead of
  a 100 MB APK. The whole dev APK is also stored, for dev apps from before
  v1.1.100. Publish removes objects that no slot lists after an hour.
- The Builds screen lists each slot with "Load in Dev" and "Install/Update
  Laughing Waffle" (or "installed", or "older than installed": Android cannot
  downgrade the player in place). The dev app installs the player through
  PackageInstaller (`REQUEST_INSTALL_PACKAGES`, `<queries>` for the player
  package). The player app has no updater or network permission.
- Split-and-rebuild check on the v1.1.87 full APK (75.3 MB): 34 pieces plus a
  225 KB glue object rebuilt it byte for byte.

Phone (Pixel 6 Pro), 30 Nov 2026, from the desktop server log:

- The v1.1.97 dev app took the one-time v1.1.100 update over Tailscale: 42
  objects, 116 MB raw (the whole dev APK plus art).
- Builds → "Install Laughing Waffle" over the LAN fetched 4 objects for the
  104 MB player APK: the recipe, a 0.49 MB glue object, a 2.15 MB entry and
  `libmain.so` (12.4 MB). That is 6.4 MB gzipped. Cam reported that it
  works and authorized merging PR #110.

Not verified: two real branches in the Builds list.

The LAN install page (`phone-build.ps1`, `phone-install-server.mjs`) stays:
native case reports link to it (root `AGENTS.md`, README Native cases).

Pre-merge review (gpt-6.2-sol, 1 Dec 2026), fixed in the same PR:

- Overlay updates download and check every file first. While files are being
  placed, the deploy record clears those lanes' hashes, so a failure leaves
  them stale instead of vouching for a mixed overlay. A failed removal fails
  the update.
- Object ids must be 64 lowercase hex characters, and overlay paths are checked
  before use (Java and `asset_overlay.cpp`).
- Install results carry a per-session token. The exported Builds activity
  ignores results without it, including any nested confirmation intent.
- One update or APK build runs at a time, and each writes its own cache APK.
- The phone installs an APK only when it is the expected package, signed with
  the dev app's key.
- `dev/update.json` (the store key) goes only into `phone.ps1` builds
  (`-PwaffleUpdateConfig`), never into LAN case APKs.
- Publishes take turns (`publish.lock`). Objects of a replaced manifest keep an
  hour of grace from the replacement, and copied objects get a fresh time.
- Accepted: the LAN fallback is plain HTTP. Tailscale encrypts its route.

These fixes compiled into both APKs (publish at 10:01, 1 Dec) but have not run
on the phone.

The debug signing key was lost on 1 Dec 2026: `native/.tools/android-debug.keystore`
(a junction shared by every worktree) disappeared between about 00:50 and 09:59.
`git worktree remove --force` on old worktrees (finished
09:56) followed their `native/.tools` junctions and deleted the keystore,
`build-tools` and `cmdline-tools` before stopping on a long path. Remove a
worktree's `.tools` junction (`rmdir`) before removing the worktree. The 10:00 publish generated a new key
(certificate SHA-256 `679bea51…`; the phone's apps use `e5a2c0ff…`). Android
refuses updates across keys, so both phone apps must be uninstalled once, and
their phone data goes with them. Then reinstall over USB (`phone.ps1`, then
`-Lane player`) or from the LAN page. Bootstrap now keeps a copy at
`%LOCALAPPDATA%\WaffleDev\signing\android-debug.keystore` and restores it
instead of generating a new key.

Next ready action: reinstall both apps on the phone with the new key, then
check an overlay update, a code update and a Laughing Waffle install with the
review fixes. Every main release runs `phone.ps1 -Lane publish` so it reaches
the dev app's Builds list. Then N02b on the phone.

## N03a - Core foundations (done)

Build `waffle_core` per the [determinism contract](ARCHITECTURE.md#determinism-contract):
JS-compatible numerics, RNG streams, an ordered JSON value with JS key order,
a parser, a canonical writer and SHA-256. Split CMake into libraries with
enforced layering and set the floating-point flags on every toolchain.

Done when unit tests cover JS edge cases, with expected values produced by
Node. Cases include `Number::toString` across exponent boundaries,
`Math.round` halves and -0, ToInt32 wraparound, key order, RNG sequences per
stream, and sorted-key hashes equal to the corpus hashes for corpus states.
Dev and optimized CTest pass.

Result, 18 Nov 2026 (merged from `t3/native-core-foundations` 78f0fa9f):
`waffle_core` provides JS numerics, all RNG streams (seed doubles, `baseSeed`
and the standalone `createRng`), ordered JSON with JS key order, a JSON.stringify
writer, a canonical SHA-256 and a CMake layering CTest. The vectors cover 6,019
number formats and 1.08M RNG draws, generated by Node. All nine browser
snapshots re-emit byte-identically and match the corpus hashes. Floating point:
MSVC 19.50 rejects `/fp:contract-` (D9002). `/fp:precise` emits no FMA, but
`/fp:contract` does and changes results. The build uses `/fp:precise` on MSVC
and `-fno-fast-math -ffp-contract=off` on clang. The supervisor repeated the
optimized configure/build: 5/5 CTests and `--smoke` pass. Android: core
cross-compiles with NDK clang 21. Device execution and llvm-mingw runtime are
unverified.

N03a-2 result, 19 Nov 2026 (merged from `t3/deterministic-transcendentals`
714c0632): `waffle::core::js` provides fdlibm/V8 `pow`, `exp`, `log`, `log10`,
`sin`, `cos`, `atan2`, `hypot` and `sqrt`. The vectors (27k–44k per function)
are bit-exact with Node 24.15 fdlibm results. Node's default Windows
`Math.pow` differs in 913/44,096 cases (2.07%), each by 1 ULP. Browser `pow`
is therefore platform-dependent, while native uses portable fdlibm, so
cross-platform native replay is unaffected. The layering check now rejects
platform transcendentals in core/sim/timegraph. Core tests cross-link for
Android arm64 API 31. The supervisor's merged optimized build passed 12/12
CTests.

## N03b - Reference traces and divergence tooling (done)

JavaScript tooling in `native/reference/`. Pin `BASELINE`. Write a trace
dumper for scenarios (seed or prepared start, action journal, horizon). It
emits per-second sorted-key hashes and canonical full states at chosen seconds
into ignored artifacts, plus small checked-in fixtures. Write a differ that
reports the first divergent second and JSON path between two states or traces.

Done when traces regenerate deterministically, include several seeds, at least
one multi-year horizon and an action-bearing scenario, and pass the browser's
own replay/JSON-continuation checks. The differ must be shown to catch
injected changes. Browser runtime behavior is unchanged.

Result, 18 Nov 2026 (merged from `t3/native-reference-tracing` 67621683):
`trace.mjs`, `diff.mjs`, `BASELINE` (496d9971, GameState 52), five scenarios.
These are `seed-1` (50 years), `seed-42`, `seed-1867`, `seed-42-shops` (vassal
selection, a Practice Reform purchase and a Public Works visit) and
`seed-2026-late` (from second 3200). Checked-in per-second hashes total 535 KB.
JSON continuation reproduced every per-second hash from all 22 kept states.
`rebuildStateAtSecond` matched all checkpoints, and `--check` is byte-stable.
Step parity from serialized states is therefore valid. The `diff.mjs`
self-test catches four injected change kinds. RNG seeds are unbounded doubles
(`3914056142423` observed), not uint32.

## N03c - State inventory and tick specification (done)

Read-only analysis of the pinned baseline. Produce a draft
`native/schema/gamestate.v<N>.json` describing every serialized field, checked
against real states from many seeds and horizons. Document the per-tick and
per-second pipeline from `updateGame` in call order: which modules run, when,
and which state they read and write. List the determinism hazards with file and
line: key-order dependence, sort comparators, transcendental math, `|0`/`>>>`,
`Math.round`, and NaN/undefined/null handling.

Done when the schema accepts every captured state, and the pipeline document is
detailed enough to cut the N03e items.

Result, 19 Nov 2026 (merged from `t3/native-state-tick-spec` 2a1afa96):
[schema](schema/gamestate.v52.json) (384 types and 1,666 fields; 1,398 observed,
268 unobserved; one `json` escape hatch, `skillProgressionDefs`).
[validate.mjs](schema/validate.mjs) passed 5,198 snapshots across 16 seeds,
actions, prepared starts and a 32,000 s run. [Tick pipeline](spec/tick-pipeline.md)
covers the stepping proposal, the profile and the N03e cuts N03e-1 to N03e-9.
[Hazards](spec/determinism-hazards.md) lists confirmed browser defects: the
mid-second season latch is not serialized; the RNG seed exceeds 2^53 at second
25,729 of the sustained run; Primordial pressure overflows with valid tunables.
Profile, JS sustained 6,720 s in 14.62 s (about 460 sim-s/s): summaries 27%,
Food 19%, anchor JSON 16%, drains 11%. Clock/AP work is about 0.2%. Lunar phases
make nearly every second substantive.

Browser follow-up: the three confirmed defects are being fixed separately
on browser branch `fix/sim-rng-season-primordial`: uint32 seed storage,
integer season clock and a finite Primordial pressure policy. The native port
adopts them in a baseline catch-up after merge. Until then it pins 496d9971.

## N03p - Performance architecture (done)

Cam's priority, 18 Nov 2026: performance outranks exact JS matching. See
[Priorities](ARCHITECTURE.md#priorities). Using the N03c pipeline, frequency
and profile data, design the runtime state layout, per-tick work elimination,
compiled content, the summary path and the anchor/restore scheme against the
31 µs-per-sim-second budget (about 1000 years per second). Prototype the
riskiest parts as micro-benchmarks in optimized builds before committing the
layout.

Done when a design note with budgets per step exists, micro-benchmarks support
it, and every proposed divergence from JS behavior is listed for review.

Result, 19 Nov 2026 (merged from `t3/native-performance-architecture`
09c18cc1). See the [design note](spec/performance-architecture.md); the adopted
decisions are in [ARCHITECTURE](ARCHITECTURE.md#performance-stance).
`waffle_bench` runs skeleton kernels, not rule ports, on a world derived from
real browser state. Optimized, i9-10900K, seven 32,000 s runs: 3.90 µs/sim-s
at 20 sites (Birth 2.34, Workforce 0.65, Summary 0.37, Events 0.29), 7.86 at
2x and 15.04 at 4x. Snapshot 2 KB; restore p95 211 µs at a 64 s stride.
Summary 2.7 KB/s. Peak 84 MiB for one horizon. The supervisor's merged
optimized build passed 11/11 CTests. Deferred divergences: modular RNG,
overflow policy and collation. Open questions: required marker columns and
admissible world/content sizes.

## N03d - Browser-schema adapter and L0 round-trip (done)

N03d-1: generated mirror types and JSON I/O with L0 round-trip. N03d-2: the
runtime state model (hot typed tables, interned IDs, cold subtrees kept as mirror
types) and the mirror-to-runtime-to-mirror mapping, with L0 through runtime.

Generate mirror types and JSON I/O from the schema. Map them to and from
runtime state. Every reference state round-trips to byte-identical canonical
JSON. `waffle_parity` can import, export and diff states.

N03d-1 result, 19 Nov 2026 (merged from `t3/generated-browser-schema-mirror`
b05f3fd0): [codegen.mjs](schema/codegen.mjs) with `--check` generates the
`waffle_sim` mirror (12.5k lines; optimized compile about 11 s). Absent and null
stay distinct, and dict order is preserved. `waffle_parity` provides
`roundtrip`, `hash` and `diff`. L0: 22/22 trace states and 2,949/2,949 schema
snapshots round-trip with equal hashes. No schema fixes were needed. The
supervisor's merged optimized build passed 10/10 CTests. The `waffle_parity hash`
of the seed-1 opening equals trace second 0 (`b38990e9…`). The binary is at
`build/<preset>/src/sim/waffle_parity.exe`.

N03d-2 result, 19 Nov 2026 (merged from `t3/native-runtime-state-mapping`
7cdb1d7e): `RuntimeState` holds flat typed hot tables: clocks, AP, binary64 RNG,
regions and sites, the joint ledger, boards, Stock, moon turns, civilization
ledgers and pending events. It uses checked 32-bit ordinals and authored-order
spans. Cold mirror data is copied with the state; captured content is shared
immutably with an order-sensitive SHA-256. A generated field map drives both
directions, and CTest rejects unclassified fields. L0 through runtime: 22/22
trace states and 2,949/2,949 captures. Copy independence holds. Optimized copy,
median of 101: opening 3.7 µs (38 KB hot); year 50 549 µs (74 KB hot);
late trace 512 µs. With Practice traces cleared, year 50 copies in 6.5 µs. Cold
traces dominate copy cost and would add about 8.6 µs/sim-s at a 64 s anchor
stride, so N03d-3 fixes this. The supervisor's merged optimized build passed
15/15 CTests. Open: legacy captures without joint ledgers; physical adjacency
awaits the world-definition port.

N03d-3: move growing cold history (Practice traces, journals, histories) out of
the copied state into append-only immutable storage with cursors in state.
Done when a late-state full copy is ≤20 µs, L0 through runtime still holds and
copy independence is tested.

N03d-3 result, 19 Nov 2026 (merged from `t3/native-append-only-cold-history`
650f3556). Histories (site and civilization Practice traces, receipts, Vassal
and Life Map records) now live in immutable 16-record typed pages with cursors
in state. Appending creates a branch-owned tail page; export materializes
retained order. Optimized full copies: opening 3.6 µs, year 50 5.6 µs (was
560), late trace 5.4 µs (was 614). Ring retention matches the browser writer
for saturated cases. L0 through runtime: 22/22 and 2,949/2,949. The
supervisor's merged optimized build passed 16/16 CTests. Append cost and
forecast memory get measured once recipes write traces (N03e-3).

## N03e - Tick systems with step parity (N03e-0, N03e-1, N03e-2 done; N03e-1b active)

Cuts follow [the tick pipeline](spec/tick-pipeline.md#proposed-n03e-cuts).
N03e-0 is the captured-content compiler (typed decoded definitions and DSL
structures, with unsupported-op reporting). N03e-1 is clock and stage
dispatch plus the step-parity harness and mask file.

Port tick systems in pipeline order, one bounded item per subsystem group.
Each item removes its parity masks, passes L1 on the trace set (or records an
approved divergence), and reports optimized sim-s/s.

N03e-1 result, 19 Nov 2026 (merged from `t3/native-clock-stage-parity`
1d10f648): `advance_one_second` covers the pause/terminal gate, AP, and the
second and season clocks with the browser's 60 binary64 additions (first
season change at second 9, first year at 33). Ordered lunar dispatch runs
through named empty stage seams. No RNG, no steady-state allocation.
`waffle_parity step` compares masked canonical states per second against
trace windows (`trace.mjs` windows, `step-windows.mjs`).
[parity-masks.json](reference/parity-masks.json) has 119 owner-tagged masks.
Masked L1: 9 windows, 107 comparisons, all pass. Optimized cost
0.159 µs/sim-s. The supervisor's merged optimized build passed 19/19 CTests.
The season latch is kept in native copies; import mirrors the browser's
mid-second restore behavior.

N03e-0 result, 19 Nov 2026 (merged from `t3/native-captured-content-compiler`
bf6fd524): versioned `compile_content` produces immutable tables for Practices,
Structures, settings and Life Map rules. It covers all 16 effect ops and 18
trigger kinds, keeps declaration order, and records which effects commit with
the population recipe. Field accounting: 712 compiled, 29 descriptive,
0 unsupported. The numeric audit widened 46 `gameConfig` fields from `integer`
to `number`; the fractional-keyword state is a regression test. Modifier
dedup uses semantic equality ([divergences](spec/divergences.md)). The compiler
flags any config where browser string identity would differ; none of 2,951
configs do. Optimized compile: 7.9 ms median. The supervisor's merged
optimized build passed 21/21 CTests with both codegen checks current. Open:
run admission must keep the compiled pointer; the active-Vassal keyword
overlay is an interpreter decision for N03e-3.

N03b-2 result, 19 Nov 2026 (merged from `t3/native-stage-probes` 08181841).
`native/reference/stage-probe.mjs` reproduces official seconds stage by stage.
The validity gate passed: all 36 sampled seconds matched official replay and
the trace hashes, giving 254 stage pairs. Coverage includes season, year and
moon rollovers, shops, year 50 and 100, and same-root Smelting/Toolmaking
Discharges. The clock runs on ticks 1-60. On tick 60 the stages run in order:
`prelude`, `seasonal_practices`, `spring_death_baseline`, `birth`, `food`,
`after_meals_practices`, `garrison_upkeep`, `housing`, `faith`,
`migration_practices`, `migration`, `death`, `death_practices`,
`control_and_spatial_pressure`, `phase_events_and_drain`, `vassal_check` and
`final_flush`. The sidecar carries `_seasonChanged`, `_boardDirty` and
`chaosBefore`. `waffle_parity stage --stage <name> --before --after [--masks]`
tests one stage. The supervisor's merged optimized build passed 22/22 CTests.
N03e-3 to N03e-8 can now be ported in parallel once N03e-2 lands.

N03e-2 result, 19 Nov 2026 (merged from `t3/native-settlement-prelude`
959818a5): ports moon-turn creation and rollover, Green tiers, empty Stranger
resets, the Spring death baseline, and Unrest income through expiry. Adds
typed site/bin access, stable ledger merge and proportional allocation, cohort
helpers and class/faction totals ([handoff](src/sim/settlement/README.md)).
Masks: 4 broad masks removed, 29 narrower moon-payload masks added; all 144
remaining masks name an owner. Step parity: 133 comparisons in 11 windows, zero
unmasked mismatches. Optimized cost 0.41 µs/sim-s at the 20-site opening
(0.11 before). Ledger vectors: 17/17. The supervisor's merged optimized build
passed 24/24 CTests. Seams left: migration refunds (N03e-7); control
clearing, market restoration and events (N03e-8).

N03e-1b result, 19 Nov 2026 (merged from `t3/native-stage-parity-wiring`
ec7cf31f): the dispatcher and `waffle_parity stage` share `run_stage` and
`StageContext` over 18 stages, one file per stage
([porting guide](src/sim/README.md#porting-a-stage)). Birth owns moon rollover,
and Migration Practices run before the Migration header update. Stage parity:
advance_clock 36/36, prelude 36/36 with five expiry masks (35/36 unmasked;
the R06 expiry at seed-1/1598 awaits N03e-7/8), spring_death_baseline 3/3.
The supervisor's merged optimized build passed 25/25 CTests.

Parallel wave, started 19 Nov 2026: N03e-3 recipe engine, N03e-4 Birth,
N03e-6a Faith/Chaos and N03e-7a Migration, each in its own stage files.
Food, Housing, Death and control follow once the recipe engine lands.

N03e-3 surfaced two foundation gaps, now assigned. Both run concurrently, with
N03e-3 coding against fixed interfaces:
- N03d-4 world topology: an immutable `WorldTopology` (region order, physical
  adjacency, biome, mountain components) shared from RuntimeState. For now it
  is loaded from browser-exported files in `reference/topology/`. N03f must
  later generate identical topology natively (L3).
- N03d-5 allocation-free history appends completed from WIP `2b2db2d4`.
  Private 16-row tails append in place, shared tails detach on write, and full
  pages stay shared. Recyclable slabs back directory chunks, pages and variable
  payload columns. Existing stages and the adapter use the same `History` API.
  From `native/` after dot-sourcing `native/tools/env.ps1` at the repo root,
  `cmake --preset optimized`, `cmake --build --preset optimized --parallel 8`
  and `ctest --preset optimized --output-on-failure` passed 26/26 on Windows.
  `waffle_history_test` proved 0 global `new` and 0 `delete` calls over 8,192
  warmed seconds with ring rollovers, growing history and retained anchors.
  It also passed interleaved copy isolation, cross-thread snapshot release
  and restore/replay from a `RuntimeState` anchor. `node native/reference/trace.mjs`
  and `node native/reference/step-windows.mjs native/build/optimized/src/sim/waffle_parity.exe`
  passed all 9 windows (107 comparisons). After `node native/schema/capture.mjs --queued`,
  `native/build/optimized/src/sim/waffle_browser_tests.exe runtime-corpus artifacts/native-reference/traces artifacts/native-schema/queued`
  passed L0 on 25 trace states and 2 queued snapshots. On the i9-10900K with MSVC
  19.50, `native/build/optimized/src/sim/waffle_parity.exe runtime-stats artifacts/native-reference/traces/seed-2026-late/state-3200.json`
  gave a 5.9 µs median full copy (seven runs of 101 samples).
  `native/build/optimized/src/sim/waffle_history_test.exe --bench` gave a 223 ns
  median append with provider, trait and text payloads (seven runs of 100,000,
  217–249 ns). First use, slab growth and requests above the pooled size or
  alignment limits can allocate. Measure cold-history high-water capacity and
  admission under the recipe engine and retained forecast anchors. Android
  runtime and timing remain open.
  The browser can use the same anchor-isolation tests if its history storage
  changes. The allocation and timing results describe the native store.

N03e-7a result (resumed the credit-stop WIP 3d01d5fb on `t3/native-migration-stage`).
The Migration dispatcher updates the moon header, reselects reservations,
apportions housing by live road, books departures, and publishes movements
and regional/meal reports. The prelude cancels pending bookings before town
expiry. Migration draws no RNG and matches browser baseline 496d9971 without
an intentional divergence. N03e-3 owns scheduled Migration Practices before
the header. N03e-7 Death owns arrival food, hardship and committing arrivals.
At seed-1/1598 the Migration cancellation matches, with four remaining
prelude masks covering control, the storefront, and Practice event writes
(N03e-8). Movement tables and report arrays still have step masks for
unported reservation/Stock writes and Death, while regional and site report
presence, timestamps and source losses are now exposed.

Windows MSVC optimized build and CTests passed 26/26 with
`cmake --preset optimized`, `cmake --build --preset optimized` and
`ctest --preset optimized --output-on-failure` from `native/`.
`node native/reference/stage-probe.mjs --all --check` and
`node native/reference/stage-pairs.mjs native/build/optimized/src/sim/waffle_parity.exe migration`
matched 15/15 pairs unmasked. Real moves include seed-123/2033 and /2129
(32 each) and seed-1/1715 (5 and 3). Seed-123/2039 has no moves or unplaced
people, /2123 has 31 unplaced and /2675 has 318 unplaced across two sources.
`settlement_migration` also passes unmasked housing contention, live refunds
and legacy external emigration. `node native/reference/trace.mjs` and
`node native/reference/step-windows.mjs native/build/optimized/src/sim/waffle_parity.exe`
produced 14 passing windows and 120 comparisons.

Using `waffle_parity step --from <window>/state-<start>.json --seconds <k>
--expect-dir <window> --masks native/reference/parity-masks.json --time`,
the median of five runs of the ported pipeline on the i9-10900K was 0.52 µs/sim-s for
seed-1/0 (`k=39`), 3.18 for seed-1-migration/1714, 1.65 for
seed-123-migration/2032, and 3.55 for seed-123-migration/2674 (`k=3`).
Windows are in `artifacts/native-reference/windows/`. The optimized
allocation probe in `artifacts/native-migration/allocations.cpp` measured
zero allocations across 50,000 warmed invocations per input, including real
bookings and unresolved reservations. Scratch and state arenas allocate
when first populated or at a new high-water mark. Android was untested.

**N03e-7b Death result (19 Nov 2026).** Death feeds migrants from destination
Edible Stock and commits surviving cohorts as Strangers before rolling hardship
and old-age mortality in browser order. It publishes regional and last-meal
reports, updates population and loss history, and drains death events before
Death Practices. Migration still records legacy external departures when it
books them. Prelude refunds pending bookings and leaves committed arrivals in
place. Death reuses admission-time report rows and reserves survivor payloads
alongside Migration bookings. Restored pending bookings use the same typed
payload layout.

Browser baseline `496d9971` covers natural arrivals at seed-123/2034 and
/2130 and seed-1/1716, hardship, old-age deaths and zero-death moons.
Prepared stage exhibits cover partial and total arrival losses, the legacy
mitigation cap, 130 external emigrants and an expiry after commitment.
Reproduce with `node native/reference/trace.mjs`,
`node native/reference/stage-probe.mjs --all`,
`node native/reference/stage-pairs.mjs native/build/optimized/src/sim/waffle_parity.exe death`
and `node native/reference/step-windows.mjs native/build/optimized/src/sim/waffle_parity.exe`.
Windows optimized build and all 30 CTests pass. Death (15/15), Migration
(16/16) and Death Practices (10/10) stage pairs pass unmasked. All 14 windows
and 120 comparisons pass. A prepared two-second continuation also passes
with native-booked arrival payloads and 30 survivors among 32 migrants.
Movement, arrival and loss-accounting masks are removed. Narrow Villager
mortality and site-history masks, plus the general RNG mask, belong to
N03e-4 until Birth draws and aging are integrated. Food still owns the
step mask for creating the parent last-meal record. The Death pairs expose
its updated Migration fields.

Seven optimized MSVC timing runs on the i9-10900K used the `step --time`
command above with seed-1/0 (`k=39`) and seed-2026-late/3200 (`k=11`). A
focused timer around the Death dispatch within the same runs measured
0.116 and 0.567 µs/sim-s, respectively, including non-Death seconds in the
denominator. Those runs put the pipeline at 12.89 and 14.37 µs/sim-s.
The exact per-person stream meets the Death budget, so no sampled alternative
or divergence was proposed. Android runtime parity remains unverified.

N03d-4 result, 19 Nov 2026. Gameplay admission retains immutable topology
and compiled content and shares both across runtime copies. The parity
tools resolve `world.definitionId` through the topology manifest. From
`native/`, `cmake --preset optimized`, `cmake --build --preset optimized`
and `ctest --preset optimized --output-on-failure` passed 27/27 tests,
including `world_topology_test` and the step CLI controls. From the repo
root, `node native/reference/export-topology.mjs --check` matched all four
seeds, including physical neighbor order, symmetry, biomes, components and
candidate road order. `node native/reference/trace.mjs` regenerated six
scenarios. `waffle_browser_tests corpus` and `runtime-corpus` over
`artifacts/native-reference/traces` and `native/reference/fixtures/seed-1`
passed 25/25 trace states each. `waffle_world_topology_test
native/reference/topology native/reference/fixtures/seed-1/state-0.json
<all 25 trace state paths>` also passed admission and L0 for all 25.
`node native/reference/step-windows.mjs native/build/optimized/src/sim/waffle_parity.exe`
passed all nine trace windows and 107 comparisons with the existing masks.
On the i9-10900K optimized build, median seed-1 topology construction took
24.2 µs and full runtime admission took 17.46 ms, excluding file I/O and
JSON parsing. A neighbor span, biome and mountain span lookup took
4.29 ns per region over 20 million triplets per run, with zero allocations.
N03e-3 integration must remove its temporary seed-1 stub. Rerun the exporter
when integrating a scenario with a new world ID, such as seed-123 Migration.
The [topology handoff](src/sim/README.md#world-topology-admission) records
what N03f must reproduce for native generation. Device parity remains L4 work.

19 Nov 2026: the Codex workspace ran out of credits. N03e-7a stopped
mid-task. Its unverified partial work is preserved as WIP commit 3d01d5fb on
`t3/port-native-migration-stage`. It includes a `seed-123-migration` scenario
with natural movement at seconds 2033 and 2129, 32 people each. Other active
workers may stop the same way. Their worktrees hold uncommitted work. Resume
each from its branch and worktree. Also stopped, with WIP preserved:
N03d-4 44d39ed4 on `t3/native-world-topology-admission` (the exporter found 4
definitions, and browser comparisons of neighbor order, symmetry, road order and
components passed before the stop; the builds were unverified), and N03d-5
2b2db2d4 on `t3/allocation-free-history-appends` (late copy baseline 5.8 µs;
the arena was unfinished). N03e-4 0405ee81 on `t3/native-birth-annual-cohorts`:
six of eight full Birth probes run scheduled Practices first, so full Birth
parity depends on N03e-3; it was adding a Practice-seam comparison.

**Default cohort aging, found 7 Dec 2026.** Native default and the frozen
browser split residency/specialty maturation and elder totals by largest
remainder. Small allegiance bins get skipped repeatedly. With nine loyal
adults and one unaffiliated adult, a single new elder always comes from the
loyal bin. The [step 3c regression](proto/regional-stages/history/2026-12-07-step-3c.md)
demonstrates the same bias in child maturation. The per-bin draw fix is
limited to Regional Stages. The default and browser still have the bug.

N03e-6a result, 19 Nov 2026 (`t3/native-faith-chaos-stage-1`, resumed from
`bf6c6951`). Faith runs through `run_stage` with typed class memory, moon
reports, Chaos income and collapse reservations. The port uses the baseline
`496d9971` Primordial formula, deterministic arithmetic and zero RNG draws.
From the repository root, `node native/reference/stage-probe.mjs --all`
and `node native/reference/stage-pairs.mjs native/build/optimized/src/sim/waffle_parity.exe faith`
matched 29/29 unmasked Faith pairs across four seeds. They cover all
six adjacent tier shifts, first, continuing and returning collapse, an
existing Housing reservation, Chaos crossing above Resistance, Primordial
growth and Unrest income. `node native/reference/trace.mjs` and
`node native/reference/step-windows.mjs native/build/optimized/src/sim/waffle_parity.exe`
passed nine windows and 107 comparisons with 158 shared masks. The step masks
expose floor consumption, Faith report timestamps, Primordial, Spawn count and most
loss-pressure values. Remaining affected leaves have upstream Food, Housing,
population, recipes or territory owners, including the R06 report after
Unrest expiry. `cmake --preset optimized`, `cmake --build --preset optimized`
and `ctest --preset optimized --output-on-failure` under `native/` passed
26/26 tests, including both v52 codegen checks and collapse after copy and
JSON restore with fractional premature-death mitigation and phase Resistance.
The optimized i9-10900K/MSVC 19.50 cost was 0.050–0.073 µs/sim-s
(0.300–0.439 µs per Faith boundary), with zero counted allocations across
1.25 million calls. Run `native/build/optimized/src/sim/waffle_faith_stage_test.exe`
with each probe's before boundary from its manifest (seed-1/4, seed-1/406,
seed-1867/76, seed-42-shops/70, seed-2026-late/3334). The median of five
50,000-call batches excludes setup, state resets and export. No new intentional
divergence. Open seams are N03e-3 Faith Practice activation, capacity admission
when later stages grow or share the reservation buffers, N03e-8 phase events
and drain, and the v53 Primordial cap.

**N03e-6b result (19 Nov 2026).** Housing runs scheduled Practices, pays
construction cycles in local-first order, drains the resulting Stock events,
then assesses player and Unrest sites. A completing Structure contributes
capacity on the same boundary and refreshes Practice listeners. Housing writes
the cap read by Faith and reserves Strangers before Villagers in one intent
per source. It draws no RNG. Its reports and reservation payloads rotate with
the moon and use admission-sized, copy-owned storage. GameState v52 is unchanged.
New placements for founding and town activation remain with N03e-9 and N03e-8.

The `seed-1-housing` exhibit exercises a paid local completion, a shared
construction cycle, an unpaid multi-input cycle, per-region recipe modifiers
and all three caps. It includes both Housing and Faith boundaries and a moon
rollover. From the repo root, `node native/reference/trace.mjs`,
`node native/reference/stage-probe.mjs --all` and
`node native/reference/stage-pairs.mjs native/build/optimized/src/sim/waffle_parity.exe housing`
matched 11/11 unmasked Housing pairs. The same stage command with `faith`
matched 31/31 and `migration` matched 16/16.
`node native/reference/step-windows.mjs native/build/optimized/src/sim/waffle_parity.exe`
matched 16/16 windows and 127 comparisons with 147 masks, down from 156.
Housing modifiers, Structure cells, Migration intent summaries and
unplaced cohorts are exposed. The remaining Housing masks cover assessed
population inputs from Birth/Food and R06's report presence after Unrest
expiry. Food's starvation reservations retain their shared masks. Both
exhibit windows also passed with the raw reservations, assessed population,
Faith class reports and class happiness visible.

The optimized Windows build and `ctest --preset optimized --output-on-failure`
passed 30/30. On the i9-10900K with MSVC 19.50, the seven-run medians for
Housing alone were 0.268 µs/sim-s at `seed-1/0` and 0.221 µs/sim-s at
`seed-2026-late/3200`. The focused timer in `artifacts/housing-timer.cpp`
timed just the Housing dispatch during 2,048 replays per sample of the
39- and 11-second windows. Whole-pipeline `waffle_parity step --time` on the
same windows gave seven-run medians of 13.11 and 14.14 µs/sim-s across
9,984 and 2,816 advances per sample. No intentional divergence. Android
validation remains open.

N03e-3 on
`t3/native-scheduled-stock-discharge` (WIP on top of a temporary seed-1
topology stub commit). It had settled the browser recipe order: complete the
local scheduled pass, drain FIFO, then shared retries one at a time, each
draining its children. The engine was unfinished and unverified. All six
workers are stopped; nothing native is running.
Note: N03e-3 and N03e-6a both edit `gamestate.v52.json` and regenerate the
mirror, so expect schema merge conflicts.

19 Nov 2026, resumed: Codex credits were restored. New worktree workers resumed
N03d-4, N03d-5, N03e-3, N03e-6a and N03e-7a, each by merging its WIP commit.
N03e-4 Birth waits for the N03e-3 engine before resuming from 0405ee81.
Merge order: N03d-4 and N03d-5 first, then N03e-3 (its topology stub is
dropped at merge), then the stages.
N03e-7a merged 19 Nov 2026 from `t3/native-migration-stage` 3efe0ab5. The
supervisor's merged optimized build passed 26/26 CTests, and all 14 generated
step windows passed (120 comparisons).
N03d-5 merged 19 Nov 2026 from `t3/allocation-free-history-appends-1` 88c9072c
(late copy 5.9 µs, append 223 ns, zero warmed allocations). The merged
optimized build passed 27/27 CTests and 14/14 step windows.
N03d-4 merged from `t3/native-topology-admission` 45002ad5, with the seed-123
world added to the exports. N03e-6a merged from `t3/native-faith-chaos-stage-1`
344c9dad. Faith's narrowed `*.faith.byClass` masks replace the broad Faith
masks. Migration's `intents`/`inbound`/`outbound` masks replace the broad
Migration masks. The merged optimized build passed 30/30 CTests. Stage pairs:
faith 29/29, migration 15/15, advance_clock 67/67, spring_death_baseline 3/3,
prelude 66/67 (the known R06 expiry at seed-1/1598, owned by N03e-8). All 14
step windows passed (120 comparisons).
N03e-3 merged from `t3/native-scheduled-recipe-engine` 5e6f1b30. The seed-1
topology stub was dropped. Both import paths compile content, and Practice
admission runs after topology is attached. The engine was adapted to
arena-backed tables and nullable `chaosPower`. The merged optimized build
passed 30/30 CTests. Stage pairs: seasonal_practices 12/12,
after_meals_practices 4/4, migration_practices 13/13, death_practices 5/5,
final_flush 67/67, with the others unchanged. All 14 step windows passed.
Merged pipeline cost: 12.6–12.9 µs/sim-s at opening (seed-1/0) and
13.5–15.3 µs/sim-s late (seed-2026-late/3200). That is already at the
whole-game desktop budget, so engine performance became its own item.

Wave started 19 Nov 2026, each item in its own worktree:
- N03e-3p: engine performance, a per-stage timer and a whole-pipeline
  zero-allocation test. Target: ≤ 4 µs/sim-s for the current pipeline.
- N03e-4: Birth, resumed from 0405ee81.
- N03e-5: Food and garrison upkeep.
- N03e-6b: Housing and construction.
- N03e-7b: Death and arrivals.
- N03e-8: control, phase events and Unrest expiry.

Stage cost targets: Birth, Food and Death ≤ 1 µs/sim-s each; Housing
≤ 0.7; control plus phase events ≤ 1. If Birth or Death sampling would pay
for itself as a distribution-preserving divergence, the worker proposes it
and does not adopt it.

N03e-5 merged from `t3/native-food-garrison-upkeep` 3b079e82, with no
conflicts. The merged optimized build passed 30/30 CTests. Stage pairs: food
11/11, garrison_upkeep 11/11, after_meals_practices 11/11, seasonal 13/13,
migration_practices 14/14, migration 16/16, final_flush 75/75, prelude 74/75
(the known R06 expiry). All 14 step windows passed. The worker measured the
whole pipeline at 66 µs/sim-s at opening and 44 µs/sim-s late; Food Practice
activations through the engine dominate. Two Food gates stay open: late
market routing (1.9 µs/sim-s without activations) and a transfer-journal
allocation at each new transfer second. Both fall to the next
engine-performance pass after N03e-3p.

N03e-4 merged from `t3/native-birth-annual-cohorts-1` 441019a4, then N03e-8
from `t3/territory-phase-drain` 159fdb07. The merged optimized build passed
31/31 CTests. Every ported stage matched on all pairs:
- advance_clock, prelude, phase_events_and_drain, final_flush: 94/94 each
  (the R06 expiry now matches);
- seasonal_practices 18/18, spring_death_baseline 4/4, birth 21/21;
- food 11/11, after_meals_practices 11/11, garrison_upkeep 11/11;
- faith 29/29, migration_practices 15/15, migration 17/17;
- death_practices 8/8, control_and_spatial_pressure 8/8.

All 17 step windows passed. Mask reconciliation:
- Two masks were added for the seed-42-shops/84 holding cascade.
- Five masks were removed. Each was tested alone across every window, and
  none hid a difference.
- The remaining Birth, Food and control masks were reassigned to N03e-7.
  Unported Death or Housing is now their only cause.
- 155 masks remain: N03e-7 85, N03e-9 56, N03e-6 14.

Merged pipeline cost: 61 µs/sim-s at opening and 59 µs/sim-s late, against a
10–12 µs budget. Recipe activations and the phase drain dominate, and
N03e-3p owns both.

Decision (supervisor, 19 Nov 2026): the inverse-binomial Birth sampling
proposal is deferred. It saves about 1.8 µs/sim-s late and nothing at
opening, and it would require versioning the RNG rule and regenerating golden
traces. Revisit with Death sampling once N03e-3p lands and the engine's share
is known.

Merges on 19 Nov 2026:
- N03e-3p (engine performance), d975a057. The engine-only pipeline fell from
  12.7 to 3.9 µs/sim-s.
- N03e-6b (Housing), f843183e. Migration reservations now use one
  phase-indexed payload table: Food phase 0, Housing 1, Faith 2.
- N03e-7b (Death), 5d9b2828. A missing site history death count reads as
  zero, because the browser always creates `{deaths: 0}`.

Every tick stage except Vassal is now ported. The merged optimized build
passed 31/31 CTests. Every stage pair passed: advance_clock, prelude,
phase_events_and_drain and final_flush 102/102; housing 12/12; death 17/17;
death_practices 12/12; migration 19/19; birth 22/22; faith 31/31; food 11/11.
All 19 step windows passed (130 comparisons).

Masks: each mask was tested alone across all windows. 65 of the 79 hid no
difference and were removed, including Vassal masks that the windows never
exercise. 14 remain, all N03e-9 Vassal.

Pipeline cost: 27.7 µs/sim-s at opening and 32.3 late. The largest stages are:

| Stage | Opening µs/sim-s | Late µs/sim-s |
| --- | ---: | ---: |
| Food | 11.2 | 6.6 |
| Phase drain | 7.0 | 9.6 |
| Birth | 4.1 | 8.0 |
| Seasonal Practices | 1.5 | 2.4 |

The drain runs every second at about 7 µs per call. The
`pipeline_steady_state_allocations` test is disabled until N03e-3q, because
Birth, Food and Migration still allocate after warmup.

Wave started 19 Nov 2026:
- N03e-3q: performance pass 2. Target ≤ 8 µs/sim-s, and re-enable the
  allocation test.
- N03e-9: timed Vassal resolution.
- N03f-3: native new game and world generation (L3).
- N03g: clang (llvm-mingw) versus MSVC hash agreement over 32,000 s, long-run
  stability, anchor-restore self-consistency, and an unrun Android
  command-line harness.

Pause requested by Cam, 19 Nov 2026. All four workers were asked to stop at
a clean checkpoint. N03f-3 stopped at verified world generation
(`t3/native-new-game-world-generation` 4dd0cf7b), which is merged. Native
`regional-v2` topology, ranked opening roads and region colours match browser
exports for 13 seeds. The new-game state builder had not started. The
supervisor's merged build passed 32/32 enabled CTests and 19/19 step windows.
`std::unordered_set` in biome generation is used only for membership; order
comes from vectors.
N03g stopped with its verified MSVC harness merged
(`t3/native-cross-compiler-determinism` d7758c35): `waffle_parity run`,
per-second hashes, 64 s anchors, and adapter save and restore. The merged
build passed 33/33 enabled CTests, including the 256-second seed-1 hash
fixture, and 19/19 step windows.

256-second smoke runs from seed-1/0 and seed-2026-late/3200:
- State stayed finite throughout.
- Anchor replay reproduced the live hashes, and adapter saves were lossless.
- Throughput was 21,764 and 17,849 sim-s/s, including hashing and anchors.
- Copy plus 63 s replay took 3.5–3.7 ms at p50 and 7.3–8.6 ms at p95. The
  p95 exceeds the scaled desktop target and needs attention with N04.

The clang preset, Android target and resume commands are WIP in 2131c16b,
not merged. Still open: clang versus MSVC agreement, the 32,000-second
runs, 1000-year growth, and execution on a device.

**N03e-3 result (19 Nov 2026).** `t3/native-scheduled-recipe-engine` resumes
`ba7abdc3` with the seed-1 topology stub still isolated at `c40df7fd`.
[Practice activation and reactions](src/sim/practice/practice.hpp) expose
`activate` for a typed timing and optional phase seam, `emit` for typed
event payloads, and `drain` for the synchronous FIFO. Call
`rebuild_listeners` after changing installed cards, Structures, or site
membership. [Hosted Stock](src/sim/practice/stock.hpp) exposes
`plan_stock` and `apply_stock` for a synchronous plan and commit against
the same state. The plan exposes receipts borrowing typed Trait spans.
Structure upkeep, modifiers, and conversion support use compiled definitions.
The interpreter uses `recipeEffects` to commit conversions with the
population and Stock transaction before executing the remaining effects
in declaration order. It finishes the scheduled local pass, drains all
FIFO events with Charge gains before Discharges, then processes one shared
retry at a time with its children ahead of the next retry. Both per-root
caps and first-parent deferred retry order follow browser baseline
`496d9971`.

The ordinary active-Vassal overlay reads the live Vassal and holder at
the multiplier read point. In the full-map ruleset the player must hold
the region. A living, current Scholar contributes Synthesis from other
Scholar-staffed, independently Stock-supplied Practices. The current
Warrior reads the persistent Monster Trophy count. The card's compiled
coefficient applies to its declared additive Output or Capacity pool.
The interpreter keeps compiled definitions immutable across Vassal
changes. Experimental keyword prototype rewrites remain open.

Verification used `node native/reference/stage-probe.mjs --all`, then
`node native/reference/stage-pairs.mjs <waffle_parity.exe> <stage>` without
masks. Seasonal passed 10/10, After Meals 4/4, Migration Practices 7/7,
Death Practices 5/5, and final flush 36/36. Both captured same-root
Smelting and Toolmaking cascades matched. Targeted probes matched two
stopped roots at cap 20 and at a lowered cap of 3, and retained empty
Stock substitution spans on a pending-event restore and drain.
All three non-seed-1 Death pairs require
the real adjacency fixture. An ignored compatibility build, reproduced
with `artifacts/n03e-3-topology-check.ps1`, used the N03d-4 input from
`44d39ed4` and restored the isolated stub afterwards. In `native/`,
`cmake --preset optimized`, `cmake --build --preset optimized`, and
`ctest --preset optimized --output-on-failure` passed 25/25 CTests.
Both schema codegen checks passed. After `node native/reference/trace.mjs`,
`node native/reference/step-windows.mjs <waffle_parity.exe>` passed all
nine windows and 107 comparisons with 136 masks. Eight masks were
removed, covering the drained queue and seven recipe-owned site fields.
The remaining shared journal and spending masks identify the unported
phase epilogue, other event producers and Food routing.

On the i9-10900K Windows host, `waffle_parity step --time` measured
26.79 µs/sim-second from `seed-1/0` and 26.23 µs/sim-second from
`seed-2026-late/3200`. These are seven-run medians over 9,984 and
2,816 timed advances per run. The inputs have 71 Practices and 48
Structures at opening and 63 Practices and 42 Structures at the late
anchor. Timing uses the topology compatibility build and the existing
History implementation. With 64 warmup steps, the optimized
`artifacts/n03e-3-alloc.exe <window-start-state.json> 3200` probe on the
regular build counted 504,217 calls to `operator new` from the opening
and 441,070 from the late anchor over 3,200 advances each. Trace appends
still copy and allocate History pages. Admission reserves recipe effect
rows and the event queue, and reactions index local slots and remote
trigger kinds. Scratch can still grow at new high-water marks. The
allocation and desktop budget gates remain open pending N03d-5 and a
repeat of these measurements.

The remaining integration points are N03d-4 topology admission, N03d-5
allocation-free History appends, and N03e-8 external action targets and
immediate Spawn resolution for pressure and Spawn effects. The lunar
phase event producer remains a stub. No intentional browser divergence
was introduced. Android runtime parity remains unverified.

**N03e-5 port verified, performance open (19 Nov 2026).**
`t3/native-food-garrison-upkeep`, based on `9a49365c`, runs Food in
browser order. It clears regional recipe modifiers, replenishes detailed
markets, runs both routing Practice seams, debits all local meals, and
routes remaining Edible demand through allies and priced storefronts.
It records spending, transfer order, relief and class feed memory.
The site's mutable `lastMeal` and the published moon Food report use
separate storage so Migration and Death can update the site record.
Food and Faith use separate payloads in the shared reservation bank.
Garrisons pay atomically with local priority before shared retries and
carry the existing support commitment through payment. The port draws no
RNG and uses the existing v52 serialized fields. Both stages remain
gated by the lunar dispatcher.

From the root, `node native/reference/trace.mjs` regenerated the original
traces and `node native/reference/trace.mjs seed-1-food-contention`
captured the prepared scenario. `node native/reference/stage-probe.mjs --all`
matched the official tick and trace hashes. For
`$parity = "native/build/optimized/src/sim/waffle_parity.exe"`,
`node native/reference/stage-pairs.mjs $parity <stage>` passed Food 11/11,
garrison upkeep 11/11 and seasonal Practices 13/13 without masks.
The prepared pair checks neighboring Stock contention, Currency purchases,
local and market-paid garrisons, an unpaid garrison, full and partial feed
thresholds, starvation reservations and the seasonal generation boost.
`node native/reference/step-windows.mjs $parity` passed 14 windows and
120 comparisons with 182 masks. Both schema `--check` commands passed.
After dot-sourcing `native/tools/env.ps1`, `cmake --preset optimized`,
`cmake --build --preset optimized` and
`ctest --preset optimized --output-on-failure` in `native/` passed 30/30.

Removed the Food modifier, regional spending and broad Faith class masks.
Opened the Food, relief, garrison and latest-meal records to comparison
except for the fields affected by pending Birth, Death and territorial
writers. The shared transfer journal still depends on Birth Practices.
Housing changes migration reservation array membership, and Birth and
Death change the number of people available for Food to reserve. The
individual remaining masks specify these dependencies. Unmasked stage
pairs compare the complete journal, reservations and market records.

On the i9-10900K, seven medians for opening `seed-1/0` (9,984 advances
each) and late `seed-2026-late/3200` (2,816 advances each) were 66.05 and
44.32 µs/sim-second for the full pipeline. Food plus upkeep measured
49.15 and 22.86 µs/sim-second, of which 48.49 and 20.95 were inside the
two Food Practice seams. Subtracting those seams per run gives 0.66 and
1.91 µs/sim-second. From the root, `& artifacts/food-time.ps1 -RecipeSeams`
links an instrumented optimized CLI and `node artifacts/food-measure.mjs`
runs both binaries with `step --from <window>/state-<start>.json --seconds
<39|11> --expect-dir <window> --masks native/reference/parity-masks.json
--time`. Samples are in `artifacts/food-diagnostics/times.json`.

The 1 µs/sim-second gate is open. The exclusive late workload still
includes priced purchases and Stock transfer history appends. The shared
transfer history creates a fresh arena on the first transfer of a new
second, so the zero-allocation gate also remains open. The next measurement
needs the N03e-3p Practice engine and a reusable transfer journal window.
The browser [supply profile](../docs/research/settlement-supply-performance.md)
supports the shared use of cached authored adjacency with live road and
holder checks. Native uses that existing lookup in both payment paths.
There are no new intentional browser divergences. Android runtime parity
and performance remain unverified.

**N03e-4 result (19 Nov 2026).** `t3/native-birth-annual-cohorts-1` resumes
`0405ee81` on the merged N03e-3 pipeline. Birth rotates the moon and copies
the previous reports, clears Faith Resistance, activates Birth Practices
through `practice::activate`, then rolls births, maturation and new Elders
in browser site, residency and specialty order. It ages existing Elders at
the first Birth boundary of the year, updates joint or legacy cohorts, and
carries proportional allegiance credits from the pre-birth distribution.
The main RNG advances for every browser draw, including certain outcomes. Birth reserves report
and credit rows at admission. Per-thread scratch and population tables grow
geometrically at new high-water marks. No schema or browser source changed.

From `native/`, `cmake --preset optimized`,
`cmake --build --preset optimized --parallel 8` and
`ctest --preset optimized --output-on-failure` passed 30/30 tests on
Windows. From the root, `node native/reference/trace.mjs`,
`node native/reference/stage-probe.mjs --all` and `--all --check` confirmed
official replay hashes. `node native/reference/stage-pairs.mjs
native/build/optimized/src/sim/waffle_parity.exe birth` passed 20/20
unmasked pairs, including mixed allegiances and all age strata, all four
Faith tiers, the concurrent Birth/year wrap at seed-1/97, and zero births
with one maturation at seed-123-migration/2041.
`node native/reference/step-windows.mjs native/build/optimized/src/sim/waffle_parity.exe`
passed 14 windows and 120 comparisons. The runtime corpus round-tripped
27 trace states and the checked-in seed-1 snapshot. Both schema generators
pass `--check`, and `npm run verify` passed. The aging year, Faith Resistance and Birth report headers,
rates and age advances are now visible in step parity. The three full Birth report masks became
count-only masks, and the credit and main RNG masks track dependency on the
still-unported Death stage. There are 160 shared masks and zero N03e-4 masks.

The optimized timings use µs per sim-second, on the Windows i9-10900K with
MSVC 19.50.

| Work measured | Opening seed-1/0 | Late seed-2026-late/3200 |
| --- | ---: | ---: |
| Exact cohorts after Practices | 2.34 | 4.18 |
| Prototype binomial cohorts after Practices | 2.30 | 2.40 |
| Full exact Birth stage | 7.79 | 8.49 |
| Full prototype Birth stage | 7.91 | 6.36 |
| Whole exact pipeline | 31.01 | 25.07 |

`powershell -NoProfile -ExecutionPolicy Bypass -File artifacts/native-birth/measure.ps1`
builds and times the ignored exact and sampled harnesses. Each stage result
is the mean of the boundary medians, from 6,000 warm runs each at opening
seconds 1, 7, 13, 19, 25, 31 and 37 and late seconds 3205 and 3211. One
Birth invocation is amortized across six seconds. To time a full exact
stage directly, use `waffle_parity stage --stage birth --before <before>
--after <after> --time` with the captured boundary files. The pipeline medians use
five runs of `waffle_parity step --from <window>/state-<start>.json
--seconds <k> --expect-dir <window> --masks native/reference/parity-masks.json
--time`, with `k=39` and `k=11` respectively. The five-run ranges were
27.63–35.58 opening and 24.50–30.14 late. Logs and benchmark sources are in
`artifacts/native-birth/`. The exact cohort resolver counted zero heap
allocations across 54,000 warmed invocations. The opening repeated-copy
benchmark counted 24 allocations at the first boundary and six at each
later boundary, all in the rollover and Practice prefix. The late prefix
counted zero.

**Divergence proposal for supervisor review.** Inverse-binomial sampling
uses one uniform draw for an eligible cohort, with exact per-person draws
for fewer than 16 people or a numerically tiny starting probability mass.
This would change Birth and downstream Death outcomes, so adopting it
would require versioning the RNG rule and regenerating golden traces.
It improves late cohort cost and still exceeds the 1 µs/sim-second budget.
The committed path retains exact draws. Recipe cost and population commit
cost remain open performance seams. Android execution remains unverified.
The exact bulk RNG helper is reusable in Death when a roll has no observable
per-person side effects. Browser speedup from the same arithmetic remains
unmeasured.

**N03e-8 result (19 Nov 2026).** `t3/territory-phase-drain` ports
the Death-seam holding and Creep check, town board and storefront transitions,
garrison defense, terminal routing, Vassal evacuation, and lunar journal
production and drain. Unrest expiry refunds bookings before clearing control
and reopening the storefront. The new [territory interface](src/sim/territory/territory.hpp)
is available through `practice.hpp`. The recipe engine calls
`plan_external` after stock and population preflight, `commit_external`
inside the same root before effects, and adds the planned bonus only to
generated Stock. The two pressure effects call `add_pressure` and
`trigger_spawn` synchronously. Ruin invalidates by-region eligibility
immediately. `synchronize_sites` refreshes dense site and listener orders
after the root's activation and drain complete. The additive
`emit(EventKindId)` overload journals events without a compiled trigger.
Persistent schema additions cover partial garrison records, local victories,
nullable Spawn outcomes, and evacuation endpoints. Death's local count
updates must preserve the newly optional `history.deaths` field.

Optimized Windows build and 31/31 CTests passed. Unmasked stage pairs passed
prelude 73/73 (including the original 67/67 and seed-1/1598), control 8/8,
phase epilogue 73/73, seasonal 14/14, and Faith 29/29. The prepared
`seed-1-territory` probes cover first activation, threshold Creep and ruin,
Vassal evacuation, incoming garrison defense, a same-root direct Spawn
reaction, and successful external Hunt. The terminal test compares both
loss reasons unmasked. All 17 step windows passed (123 comparisons) with
134 masks, down from 156. Remaining overlapping masks document input from
the unported Birth, Food and Death stages. In particular, Death input at
`seed-42-shops/84` changes whether a holding enters Unrest, so later
whole-step income is still masked while the isolated prelude and control
checks are unmasked. No JS fidelity divergence was adopted.

Timing on the i9-10900K used seven-run medians of `waffle_parity step --time`
over `seed-1/0` (39 advances) and `seed-2026-late/3200` (11 advances).
Focused dispatch timers measured control at 0.54 and 0.52 µs/sim-s,
and phase production plus drain at 10.97 and 16.11. Combined medians were
11.51 and 16.65. The untouched timing build measured 26.37 and 34.25 for
the full pipeline. The ≤1 µs/sim-s target remains open. Resume by merging
the additive recipe calls with N03e-3p and timing the same windows with its
optimized drain and History path. The focused wrapper and raw measurements
are in local `artifacts/n03e8-stage-timing.ps1`, `n03e8-timing-final.log`,
and `n03e8-pipeline-timing.log`.

**N03e-9 — Timed Vassal resolution (done, 19 Nov 2026).**
`t3/native-timed-vassal-resolution-2` starts at `e6cef481` and merges the
paused exhibits from `58f3feae`. The four implementation commits cover
Campaign (`0ef2d7bd`), Delve (`9c1d1e19`), Founding (`f5ad7248`) and
Commission (`e2d83364`), against browser baseline `496d9971`.

Campaign refreshes the open visit after mortality, using current Force, costs
and potential travel distances. The authored River Basin island probe matched
distance 3 and Food cost 4 with the label-point fallback. Delve refreshes
shop inventory after mortality, with the authored candidate order and captured
shop, research and Discovery rules. Both keep the visit open and award zero
node income. Founding uses the Practice training ledger and places a finished
Lyceum in the first free span when applicable. Commission offers use the
current actor and reachable node context. Permanent stat gains and gross
Prestige income advance their corresponding goals. Scholar Founding generates
offers before the mortality draw. The port consumes the serialized
`vassalSeed` in browser order and publishes changes through the existing
History and GameState schema.

Optimized MSVC verification from `native/` passed 33/33 enabled CTests after
`cmake --preset optimized`, `cmake --build --preset optimized` and
`ctest --preset optimized --output-on-failure`. The preset disables
`pipeline_steady_state_allocations`. From the repo root, with
`$exe = 'native/build/optimized/src/sim/waffle_parity.exe'`:

- `node native/reference/trace.mjs` generated the resumed corpus. Four
  additional captures used the same command with
  `seed-1-vassal-scholar-founding seed-1-vassal-commission-stat seed-1-vassal-commission-prestige seed-1-vassal-commission-progress`.
  Browser JSON continuation and authoritative rebuild matched throughout.
- `node native/reference/stage-probe.mjs --all` matched official and trace
  hashes. `node native/reference/stage-pairs.mjs $exe vassal_check` passed
  121/121 unmasked pairs, up from 114/121 on the resumed build with the same
  captures. Across the other stages, 706/707 pairs passed on both builds.
  Prelude at `death-committed-arrivals/2035` still differs first at
  `$.civilization.practiceEvents.nextId` with 53 differing leaves.
- `node native/reference/step-windows.mjs $exe` passed 30 windows and 153
  comparisons (152 advancing, one gated) with zero masks. All 14 N03e-9
  masks were individually omitted from the original set and tested against
  all 30 windows before removing the entire set. The other 13 masks stayed
  enabled in each individual audit.
- Both schema generators and `node native/reference/export-vassal-tables.mjs --check`
  passed `--check`. Native `run --seconds 256 --anchors` from the
  Scholar Founding, stat Commission and Prestige payout captures verified
  all 256 live advances and sampled value-copy and adapter restores for
  each capture.

Seven paired runs on the Windows i9-10900K measured the idle deadline path
with `$exe step --from <window>/state-<start>.json --seconds <advances>
--expect-dir <window> --masks artifacts/n03e-9/no-masks.json
--report artifacts/n03e-9/time-step.json --time`.
The median `vassal_check` stage costs include instrumentation:

| Window | Advances per timed run | Before (µs/sim-s) | After (µs/sim-s) |
| --- | ---: | ---: | ---: |
| `seed-1/0` | 9,984 | 0.0166 | 0.0182 |
| `seed-2026-late/3200` | 2,816 | 0.0196 | 0.0189 |
| `seed-42-shops/80` (pending until 228) | 2,816 | 0.0163 | 0.0196 |

Local evidence is in `artifacts/n03e-9/`. `node artifacts/n03e-9/audit.mjs masks`
repeats the individual mask audit, `stages` compares the two executables, and
`time` repeats the paired medians. The resumed executable and original masks
are saved in that directory. The River Basin probe uses
`node native/reference/export-topology.mjs --out-dir artifacts/n03e-9/river-basin-topology riverBasin01`,
`node artifacts/n03e-9/campaign-island.mjs` and
`$exe stage --stage vassal_check --before artifacts/n03e-9/campaign-island-before.json --after artifacts/n03e-9/campaign-island-after.json --topology-dir artifacts/n03e-9/river-basin-topology`.

Cross-runtime handoff. Native evaluates the same timed operations at the
browser's Vassal stage. The existing derived deadline covers both Commission
and node work. The no-work stage reads only that deadline. N03f owns node
entry, confirmation, Commission selection and its committed action events.
When actions change the current actor, Commission, tracked stat or pending
transaction, refresh the current actor index as needed and call
`vassal::reindex`. Windows restore passed. Android hash agreement remains
with N03g. Ownership returns to the supervising session.

**N03e-3p — Practice engine and pipeline performance (19 Nov 2026).**
Implementation on `t3/optimize-practice-recipe-engine` from `9a49365c`.
`waffle_parity step --time` reports an uninstrumented pipeline average and a
separate Stage breakdown. See the [timing and allocation commands](src/sim/README.md#step-parity).
Stage timers run in the CLI. They count time over every advancing second in
the window and include the cost of reading the clock at each Stage call.

Before optimization, the allocation test counted 5,599 calls at the opening
and 5,611 late over 3,200 advances each after 512 warmup advances. Recreating
the Stock-transfer history for each active second caused almost all of those
calls. Windows Performance Recorder was installed; the CPU profile was
denied by host policy (`0xc5585011`). Local, nested TSC probes in a separate
optimized diagnostic binary measured Stock planning and source collection as
the largest exclusive recipe costs. Opening ran about 3.08 Stock plans,
1.69 condition evaluations, 3.62 queued events and 5.08 trace records per
sim-second. Late ran 4.00, 2.73, 2.73 and 3.82 respectively. Trace records
include both queued events and direct records, with a second append when
attributed to a site. The probes found 0 listener rebuilds in either window.

Scope timings from the diagnostic build (µs/sim-second, opening and late)
were approximately 6.5 and 10.4 for Stock planning including source
collection, 2.4 and 2.8 for activation traversal and upkeep bookkeeping,
0.04 and 0.06 for conditions, and 4.1 and 3.0 for trace writing including
payload and text. Queue emission excluding provider copies was about 0.66
and 0.81, and reassembling a queued event for tracing cost 0.16 in each
window. Trace text accounted for roughly 0.5 in each window. Symbols are
already interned at admission. The scope measurements are intrusive and
include probe overhead, especially for payload and text operations.
Raw Windows measurements and diagnostic sources are under ignored
`artifacts/n03e-3p-*`.

The engine now indexes scheduled cards, upkeep and present Structure
modifier kinds when rebuilding listeners. Runtime gates still read live
population, Stock, upkeep and control. A caller changing a board or site
membership must rebuild runtime indexes as applicable and then call
`rebuild_listeners`. Reused Stock, population and receipt scratch avoids
initializing capacity-sized buffers at each recipe. The FIFO reads pending
payloads by index and transfers their spans directly into history. Traces
build their shared fields once and fill page-local payloads in place.
Practice journals share a recyclable arena, reserve normal provider slabs
at admission and reuse the Stock-transfer page when private. Allocation
diagnostics identified the last intermittent growth as a 512-byte Stock
provider size class during Seasonal Practices at second 3753.

RNG, serialized fields, event order and the public stage API are preserved.
The browser can use the same measured separation of board membership from
live recipe gates if it revisits its Practice dispatch. Native timings apply
only to the C++ implementation.

**Optimized Windows results.** Intel Core i9-10900K, MSVC 19.50, baseline
`9a49365c` with the same timing CLI. Alternating baseline and candidate
processes ran on logical CPU 15. Medians are from 7 runs of 9,984 advances
at opening (39-second window, 71 Practices, 48 Structures) and 14 runs of
2,816 advances late (11-second window, 63 Practices, 42 Structures).
See the [step timing command](src/sim/README.md#step-parity) for both inputs.
The stage pass is instrumented and each row is an independent median.

| µs/sim-second | Opening before | Opening after | Late before | Late after |
| --- | ---: | ---: | ---: | ---: |
| Pipeline | **12.650** | **3.899** | **13.655** | **3.973** |
| advance_clock | 0.126 | 0.114 | 0.132 | 0.120 |
| prelude | 0.285 | 0.272 | 0.286 | 0.274 |
| seasonal_practices | 4.190 | 1.441 | 5.731 | 1.844 |
| spring_death_baseline | 0.003 | 0.003 | 0.009 | 0.008 |
| birth | 0.079 | 0.074 | 0.082 | 0.076 |
| food | 0.004 | 0.004 | 0.002 | 0.002 |
| after_meals_practices | 0.106 | 0.067 | 0.054 | 0.032 |
| garrison_upkeep | 0.003 | 0.003 | 0.002 | 0.002 |
| housing | 0.004 | 0.004 | 0.005 | 0.004 |
| faith | 0.058 | 0.049 | 0.088 | 0.078 |
| migration_practices | 2.107 | 0.826 | 1.932 | 0.431 |
| migration | 0.119 | 0.103 | 0.150 | 0.138 |
| death | 0.003 | 0.003 | 0.004 | 0.004 |
| death_practices | 5.768 | 0.982 | 5.215 | 0.942 |
| control_and_spatial_pressure | 0.004 | 0.003 | 0.006 | 0.004 |
| phase_events_and_drain | 0.017 | 0.017 | 0.017 | 0.017 |
| vassal_check | 0.016 | 0.016 | 0.016 | 0.015 |
| final_flush | 0.020 | 0.018 | 0.020 | 0.018 |

The four Practice stages plus final flush account for about 3.33 and
3.27 µs/sim-second after optimization, about 85% of the pipeline.
Seasonal Practices are the largest remaining Stage. Writing the site and
civilization traces and testing Stock are the largest measured engine
costs after removing capacity-sized buffer construction. The candidate
ranged from 3.87–4.43 opening and 3.94–5.08 late. The two late batches had
medians of 4.04 and 3.97. The pooled medians meet the target with little
headroom late.

`ctest --preset optimized --output-on-failure` passed 31/31 from
`native/`. The new allocation CTest counted zero global `new` calls in
each 3,200-second measurement after 512 warmup seconds. It gates the
admitted opening and late workloads. Newly introduced payload sizes or
board changes can still grow storage and should be measured as their stages
land. `node native/reference/trace.mjs` and
`node native/reference/stage-probe.mjs --all` regenerated the oracle.
With `native/build/optimized/src/sim/waffle_parity.exe` and
`native/reference/stage-pairs.mjs`, unmasked results were advance_clock
67/67, prelude 66/67 (known R06 expiry at `seed-1/1598`, N03e-8),
seasonal_practices 12/12, spring_death_baseline 3/3,
after_meals_practices 4/4, faith 29/29, migration_practices 13/13,
migration 15/15, death_practices 5/5 and final_flush 67/67.
`node native/reference/step-windows.mjs <waffle_parity.exe>` passed all 14
windows (120 comparisons, with the existing 156 masks).
`waffle_browser_tests runtime-corpus artifacts/native-reference/traces
artifacts/native-reference/windows/seed-1/0` also passed L0 on 27 retained
trace states and all 40 opening-window snapshots. Repository
`npm run verify` passed.

No rule divergence was adopted. If the full pipeline needs more headroom,
one option for supervisor review is to omit duplicate Practice and Stock
diagnostic journals during speculative forecast and reconstruct them on
demand at an inspected anchor. That would change the trace availability
contract and needs a measured prototype and approval. Android runtime
parity and timing remain unverified.

**N03e-3q — pipeline performance, second pass (paused 19 Nov 2026).**
Implementation checkpoint on `t3/pipeline-performance-second-pass` from
`3e88c583`. A lunar boundary publishes `phaseResolved` for each detailed
site, with a civilization trace and a site trace. Those records account for
work even when the FIFO starts empty. Phase events with no possible Charge
activity can now write both traces directly, preserving IDs, faction fields
and order. Other events still use the FIFO, with a cheap lower bound before
checking a listener's live Discharge rules. Practice trace text already
interned in the run can reference its symbol. Both exported trace streams
and the browser save format are unchanged. Food now clears its transfer
history in the shared arena, retaining recyclable pages across seconds.

The optimized build passed all 31 enabled CTests. Ran
`node native/reference/trace.mjs`, `node native/reference/stage-probe.mjs --all`,
`node native/reference/stage-pairs.mjs <exe> <stage>` for all 18 stages,
and `node native/reference/step-windows.mjs <exe>` against both binaries.
Both matched all 19 step windows and 130 comparisons with the same 14
Vassal masks. The 17 ported stages matched 621/622 unmasked pairs on both.
The existing Prelude difference at `death-committed-arrivals/2035` starts
at `$.civilization.practiceEvents.nextId`. Vassal remains unported and its
106 pair outcomes were identical. The phase drain passed 106/106.

Five alternating optimized measurements per binary and anchor used
`waffle_parity step --time` on logical CPU 15 of the i9-10900K. Opening
used 9,984 timed advances at `seed-1/0` and late used 2,816 at
`seed-2026-late/3200`. The timing session overlapped verification jobs and
had substantial spread, particularly late. Treat these medians as checkpoint
observations and repeat with the host idle before claiming a floor or
attributing a stage regression. Raw reports and the timing runner are under
`artifacts/n03e-3q/`. The throughput target is still open.

| µs/sim-second | Opening before | Opening checkpoint | Late before | Late checkpoint |
| --- | ---: | ---: | ---: | ---: |
| Pipeline | **58.451** | **43.077** | **80.217** | **70.517** |
| advance_clock | 0.303 | 0.261 | 0.342 | 0.326 |
| prelude | 0.481 | 0.454 | 0.504 | 0.488 |
| seasonal_practices | 2.809 | 2.374 | 4.799 | 10.938 |
| spring_death_baseline | 0.007 | 0.007 | 0.021 | 0.020 |
| birth | 8.264 | 7.749 | 14.733 | 14.197 |
| food | 23.619 | 21.402 | 24.076 | 10.981 |
| after_meals_practices | 0.123 | 0.121 | 0.238 | 0.225 |
| garrison_upkeep | 0.180 | 0.185 | 0.106 | 0.102 |
| housing | 0.206 | 0.193 | 0.466 | 0.424 |
| faith | 0.166 | 0.152 | 0.278 | 0.262 |
| migration_practices | 1.678 | 1.387 | 0.939 | 0.834 |
| migration | 0.262 | 0.247 | 0.659 | 0.646 |
| death | 0.327 | 0.296 | 0.804 | 0.780 |
| death_practices | 2.037 | 1.785 | 2.203 | 1.934 |
| control_and_spatial_pressure | 0.836 | 0.791 | 0.936 | 0.891 |
| phase_events_and_drain | 13.158 | 5.559 | 18.232 | 12.897 |
| vassal_check | 0.034 | 0.028 | 0.039 | 0.038 |
| final_flush | 0.040 | 0.038 | 0.043 | 0.040 |

The warmed opening allocation run dropped from 1,014 to 263 calls over
3,200 advances after 512 warmup advances. Food dropped from 760 to 9.
Remaining calls at opening were Prelude 1, Seasonal Practices 2, Birth 12,
Food 9, Migration 206 and Death 33. The late allocation test stopped before
its measurement horizon on both builds. The checkpoint diagnostic ran
1,964 measured advances, ending at second 5676 with Monster Overrun and
13 allocations. Keep `pipeline_steady_state_allocations` disabled at this
checkpoint. The ignored stack capture attributed 109 opening calls to
Migration's per-site resident collection, followed by selection buffers,
Elder summaries and report storage. See `artifacts/n03e-3q/alloc-diag.log`
and `alloc-symbols.py`.

At resumption, reserve the measured Migration, Birth, Death and recipe
workspaces at admission, then resolve the late allocation fixture's
terminal horizon and re-enable the original gate. The diagnostic timing
scopes put most opening time in Practice activation and traces, and much
of late Birth in population table updates. Food already skips shared
routing for fully supplied sites. Its remaining routing and recipe work
and the late drain fallback still need an exact-rule pass. Inverse-binomial
Birth, Death sampling and deferred diagnostics remain proposals. No
rule-level variant was benchmarked or adopted before the pause.

Cross-runtime handoff. The browser has the same per-site phase event and
trace contract. The native fast path is a candidate for a browser-specific
measurement if its drain is revisited. Reuse the phase stage probes to
check the queue, threshold and Discharge guards and verify trace ID order.

**N03e-3q — pipeline performance, third pass (complete, 19 Nov 2026).**

Phase 1 re-enabled the allocation gate. Admission reserves worker scratch for
Migration, Death and Practice population writes, table headroom for reports,
growing reservation payloads and returning storefronts, and small history
payload slabs. Full uninterrupted runs after 512 warmup seconds measured
zero global allocations at opening (3,200 seconds) and late (1,920 seconds,
3712 to 5632). The late fixture keeps the hash-checked 3200 anchor and ends
44 seconds before Monster Overrun. Opening previously allocated 263 times. The original late gate stopped early, so it supplied no full-horizon baseline count.
The counter and the assertion that every measured second advances remain
active. The new reserves are capacity hints. Larger worlds can still grow.

Paired optimized MSVC timings on logical CPU 15, five alternating runs per
binary and anchor, measured 41.441 to 44.200 µs/sim-s opening and
53.664 to 49.097 late for Phase 1. These host timings differ from the
supervisor's idle baseline. Raw reports and executable copies are in
`artifacts/n03e-3q-3/`. From the repository root run
`python artifacts/n03e-3q-3/time.py base gate` and, from native,
`ctest --preset optimized -V -R pipeline_steady_state_allocations`.

Phase 2 used an in-process Windows sampling profiler linked against the
optimized simulation library. The simulation thread ran on CPU 15, and a
second thread used GetThreadContext and RtlVirtualUnwind on CPU 12. It
collected 1,600 asynchronous stacks per anchor, sampling only inside
advance_one_second. Admission, state copies and oracle comparisons were
excluded. PC stacks, symbol map, sampler source and counts are in the raw
report directory (`sample.cpp`, `sample-*.txt`, `sample.map`, `profile.py`).
These were separate diagnostic runs. Practice activation appeared in
1,073 opening stacks, with Food in 784. Late population-table writes appeared
in 224 stacks and the phase drain in 430. Inclusive counts overlap.

A late capture has Withheld Spoils at Charge 6 and Stock 2 in the twelfth
of 19 detailed sites. A preceding phase root that cannot gain, clamp or
Discharge can publish both trace rows directly. The first possible
reaction and its suffix keep FIFO order. Earlier pending events, active
roots, safety caps, large event IDs and possible remote clamps retain
the full drain. The sort change computes each live bin's closed-vocabulary
rank once and preserves decimal-age order and the original-index tie.
Meal routing reuses its source buffer only while payment can enqueue
events without re-entering Stock planning.

Each row below is a fresh comparison with the preceding build, in
microseconds per sim-second. Differences across rows include host load.
The timing harness checked every requested comparison and counted 9,984
opening or 2,816 late advances per run.

| Kept change | Opening pipeline | Late pipeline | Target stage |
| --- | ---: | ---: | --- |
| `638d72e1` encode trace symbols once | 23.724 to 22.078 | 29.939 to 29.019 | Food 11.684 to 10.479 opening, phase drain 7.487 to 6.645 late |
| `010030df` trace inert phase prefix and skip redundant clamps | 24.269 to 25.395 | 28.333 to 27.114 | Late drain 6.315 to 6.019 (4/5 pairs faster), opening drain 3.310 to 3.342 |
| `9fa61247` rank population keys before sorting | 21.163 to 21.209 | 27.696 to 25.988 | Late Birth 7.658 to 7.363 (4/5 pairs faster) |
| `9b10798d` reuse Food source scratch and Edible lookup | 23.609 to 21.522 | 25.491 to 26.290 | Food 10.883 to 10.338 opening (4/5) and 6.140 to 5.444 late (5/5) |

Four experiments were discarded. They tested lazy optional history rows (`gate_pages.txt`),
bypassing history payload checkpoints for plain trace rows
(`trace_plain.txt`), narrowing recipe amount modifier scans
(`food_amount.txt`) and indexing scheduled Food recipes by routing stage
(`food_routing.txt`). Each regressed a pipeline median or had mixed results
during host load changes. The intermediate clamp-only measurement is
in `trace_drain.txt`.

**Final matched measurement.** The initial final comparison varied from
21.868 to 42.924 at opening on the baseline alone (`base_final.txt`).
The confirmation used identical CPU-15 affinity and Windows process power
settings for both binaries (execution-speed throttling explicitly disabled).
It observed load before every launch, kept all five alternating runs per
build per anchor and recorded host utilization in `confirmation-load.jsonl`.
Median system CPU usage during those runs was 20.4% baseline and
19.8% final. Opening ranges were 21.09-21.55 before and
19.60-22.49 after. Late ranges were 27.55-28.85 and
23.24-24.69. The selected binary was faster in 4/5 opening and
5/5 late pairs. Overall pipeline timing excludes per-stage observer
overhead. The stage medians come from a separate instrumented pass.

| Microseconds per sim-second | Opening e6cef481 | Opening pass 3 | Late e6cef481 | Late pass 3 |
| --- | ---: | ---: | ---: | ---: |
| pipeline | 21.429 | 19.932 | 27.909 | 24.028 |
| advance_clock | 0.144 | 0.135 | 0.162 | 0.151 |
| prelude | 0.302 | 0.304 | 0.317 | 0.315 |
| seasonal_practices | 1.261 | 1.168 | 2.023 | 1.936 |
| spring_death_baseline | 0.003 | 0.003 | 0.011 | 0.009 |
| birth | 3.876 | 3.644 | 7.243 | 6.767 |
| food | 9.914 | 9.186 | 5.798 | 5.255 |
| after_meals_practices | 0.067 | 0.064 | 0.132 | 0.120 |
| garrison_upkeep | 0.088 | 0.088 | 0.050 | 0.050 |
| housing | 0.102 | 0.101 | 0.212 | 0.217 |
| faith | 0.066 | 0.067 | 0.131 | 0.122 |
| migration_practices | 0.750 | 0.677 | 0.403 | 0.391 |
| migration | 0.132 | 0.133 | 0.299 | 0.303 |
| death | 0.156 | 0.151 | 0.392 | 0.390 |
| death_practices | 0.923 | 0.875 | 0.985 | 0.921 |
| control_and_spatial_pressure | 0.370 | 0.351 | 0.426 | 0.411 |
| phase_events_and_drain | 2.946 | 2.900 | 6.478 | 5.149 |
| vassal_check | 0.016 | 0.019 | 0.019 | 0.021 |
| final_flush | 0.021 | 0.021 | 0.021 | 0.023 |

The 10-12 us desktop budget remains open. No Pixel 6 timing or Android
hash result was obtained in this pass. On separate uninstrumented forecast
runs, end-of-horizon private process memory increased about 1.1 MiB opening
and 1.3 MiB late. The logical hot-state and history byte counts matched.
The gate covers the warmed admitted simulation on its measuring thread.
An independent process also passed the late horizon with no opening warmup.

**Reproduction and verification.** Run these commands from the repository root in PowerShell.

```powershell
. native/tools/env.ps1
Push-Location native
cmake --preset optimized
cmake --build --preset optimized
ctest --preset optimized --output-on-failure
Pop-Location
$d = 'artifacts/n03e-3q-3'
node native/reference/stage-probe.mjs --all
& "$d/pairs.ps1" base
& "$d/pairs.ps1" final
& "$d/continuity.ps1" base
& "$d/continuity.ps1" final
python "$d/confirmation.py" base final
```

All 34 enabled CTests passed. The pair runner invokes
`node native/reference/step-windows.mjs <exe>` and
`node native/reference/stage-pairs.mjs <exe> <stage>` for all 18 stages.
Both binaries passed 23 windows / 138 comparisons (137 advancing, one
gated) with the same 14 Vassal masks. Both matched 751/752 unmasked stage
pairs. Prelude was 110/111, with the same 53 differing leaves starting
at `$.civilization.practiceEvents.nextId` in `death-committed-arrivals/2035`.
The final corpus was regenerated with this checkout's exhibit generator.
The supervisor's newer shared capture includes the later Prelude fix.
Passing pair counts were clock 110, seasonal 19, spring baseline 4, Birth 26,
Food 11, after-meals 11, garrison 11, Housing 12, Faith 31, Migration
Practices 16, Migration 19, Death 17, Death Practices 12, control/spatial
12, phase drain 110, Vassal 110, final flush 110.

The continuity runner invokes `waffle_parity run --from <anchor> --seconds
<N> --hashes <output>`, adding `--expect <baseline-stream>` on the candidate.
All 3,713 opening and 2,433 late per-second digest rows (including each
anchor) matched byte for byte with no masks. Raw CTest, window, pair, hash
and timing outputs are in `artifacts/n03e-3q-3/`.

Cross-runtime handoff. The browser can measure the inert phase prefix against
the same late window. Verify that trace IDs through the prefix precede
descendant IDs and that a remote dynamic clamp still forces the queue.
Population sort prefixes and MSVC buffer copies are native-specific.
Both runtimes must preserve age-string ordering, equal-key FP addition
order and Stock-provider order.

**Proposals for the supervisor**

The gains below are estimates.

| Proposal | Estimated desktop saving at opening / late | Browser difference and version boundary |
| --- | --- | --- |
| Inverse-binomial Birth counts | Up to about 0.3 / 0.6 us/sim-s gross, before paying for a sampler. Birth RNG counting occupied 23 / 34 of 1,600 gate-build samples. | The browser tests a draw for each person in the ordered cohorts. A distribution-equivalent count changes individual outcomes and the continuing seed. Pin a new native simulation/RNG rules version in saves, anchors and replay goldens. |
| Sample Death by cohort | Less than the entire Death stage, roughly 0.2 / 0.4 us/sim-s on the faster runs. The mortality loop was too small to isolate a reliable net gain. | Natural-age and hardship victim counts and later draws can change. Version the mortality and RNG rules together and establish native cross-platform golden streams. |
| Defer rich Practice diagnostics during forecast | Illustrative 2-4 / 2-4 us/sim-s if about a quarter to half of trace work leaves the forward pass. Trace construction/append occurred in 672 / 473 of 1,600 samples. Restore and materialization costs are unmeasured. | The browser exposes per-site and civilization trace rows at their event second, including blocker reasons. Define and version anchor/diagnostic materialization, export and digest behavior. Retain queue effects and gameplay events. |
| Change draw counts without changing the high-level rule | No separate additive estimate. Savings overlap the Birth/Death rows. | Seeds are observable in browser saves and replay. Any changed seed progression needs the versioned native RNG contract above, including behavior beyond the binary64 exact-integer range. |

### N03e-3q pass 4 — exact-rule pipeline performance (complete, 19 Nov 2026)

Base `6baa16dd`, branch `t3/native-pipeline-performance-4`. Both assigned phases are complete and ownership is released. The [structural plan](docs/n03e-3q-pass-4-budget.md) gives the sampled loops, measured dispatch floor, exact-rule and rule-change cost estimates, phone assumptions and cross-runtime handoff.

| Separate commit and measurement | Opening pipeline | Late pipeline | Target stage, opening / late |
| --- | ---: | ---: | --- |
| `28baa0d7` reuse joint staffing until population or board changes | 19.548 → 19.049 | 22.975 → 22.882 | Food 9.088 → 8.878 (4/5 pairs faster) / 5.176 → 4.967 (5/5) |
| `be5c1856` retain normalized joint tables on inert Birth rolls | 19.066 → 18.297 | 23.208 → 22.726 | Birth 3.546 → 2.992 (5/5) / 6.203 → 6.083 (3/5) |

Each comparison used optimized MSVC on the i9-10900K, logical CPU 15, execution-speed throttling disabled. Five pairs per window alternated AB/BA launch order. Each run checked the states, then timed 256 resets from the opening or late anchor (9,984 / 2,816 advances). The overall pipeline uses the unobserved pass. Stage times use a separate instrumented pass. The late Birth delta against the staffing-only commit was small and variable. The final comparison below uses five fresh pairs against the original binary. Opening improved in 5/5 pairs and late in 4/5. Ranges were 19.45–19.85 → 18.46–18.70 opening and 22.46–23.90 → 21.73–23.09 late.

| µs/sim-s | Opening base | Opening pass 4 | Late base | Late pass 4 |
| --- | ---: | ---: | ---: | ---: |
| pipeline | 19.675 | 18.665 | 23.671 | 22.068 |
| advance_clock | 0.133 | 0.134 | 0.147 | 0.150 |
| prelude | 0.300 | 0.298 | 0.317 | 0.311 |
| seasonal_practices | 1.175 | 1.109 | 1.871 | 1.845 |
| spring_death_baseline | 0.003 | 0.003 | 0.011 | 0.010 |
| birth | 3.570 | 3.001 | 6.407 | 5.905 |
| food | 9.124 | 8.728 | 5.111 | 5.015 |
| after_meals_practices | 0.066 | 0.066 | 0.121 | 0.119 |
| garrison_upkeep | 0.087 | 0.083 | 0.047 | 0.046 |
| housing | 0.097 | 0.100 | 0.198 | 0.207 |
| faith | 0.069 | 0.067 | 0.124 | 0.127 |
| migration_practices | 0.681 | 0.647 | 0.379 | 0.395 |
| migration | 0.131 | 0.133 | 0.303 | 0.296 |
| death | 0.154 | 0.153 | 0.370 | 0.382 |
| death_practices | 0.875 | 0.835 | 0.924 | 0.912 |
| control_and_spatial_pressure | 0.367 | 0.358 | 0.400 | 0.407 |
| phase_events_and_drain | 2.889 | 2.843 | 5.194 | 5.056 |
| vassal_check | 0.017 | 0.017 | 0.018 | 0.022 |
| final_flush | 0.021 | 0.020 | 0.022 | 0.020 |

Both changes affect derived native state only. Staffing and the joint normalization flag are copy-owned per site. An imported ledger goes through a full first publication even if all rolls are zero. Legacy staffing is read directly. The warmed simulation still reports zero allocations; the logical hot-state accounting grows by 2,720 bytes at either 20-site endpoint, with identical reachable history byte counts. The generated Export and digest inputs are unchanged.

**Verification from the repository root, PowerShell.** The ignored raw report directory is `artifacts/n03e-3q-4/`. It holds binary copies, scripts, linker maps, raw stack PCs, all 60 paired JSON reports and load readings. In this worktree the pass-three runner and sampler were copied locally with their output paths updated. The timing report filenames include both build labels to prevent overwrites. The stage runner fails on every mismatch, including Prelude.

```powershell
$d = 'artifacts/n03e-3q-4'
. native/tools/env.ps1
Push-Location native
foreach ($preset in 'optimized','optimized-clang') {
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure
    ctest --preset $preset -V -R pipeline_steady_state_allocations
}
Pop-Location
node native/schema/codegen.mjs
node native/schema/runtime-codegen.mjs

# Reuse the matching supervisor trace/window inputs, or generate them in a fresh checkout with
# node native/reference/trace.mjs
node native/reference/stage-probe.mjs --all
node native/reference/export-new-game.mjs --windows
foreach ($label in 'food','birth') {
    & "$d/pairs.ps1" $label
    node native/reference/new-game-windows.mjs "$d/$label.exe"
}
# One additional Birth with an independently validated browser start/end hash.
# The raw capture copy of stage-probe redirects its output outside the default corpus.
node "$d/extra-path.mjs"
node "$d/extra-probe.mjs" seed-1 43
foreach ($label in 'food','birth') {
    $s = "$d/extra-stages/seed-1/43"
    & "$d/$label.exe" stage --stage birth --before "$s/after-advance_clock.json" --after "$s/after-birth.json"
}
foreach ($label in 'base','food','birth') { & "$d/continuity.ps1" $label }
python "$d/confirmation.py" base food
python "$d/confirmation.py" food birth
python "$d/confirmation.py" base birth
```

- MSVC passed 36/36 CTests at baseline and after each change. Final optimized Clang passed 36/36. Both final binaries matched all 2,049 pinned digest rows through second 2,048. Both verbose allocation runs measured precisely zero allocations at opening over 3,200 advances and late over 1,920 advances, each after 512 warmup seconds.
- Both implementation commits passed the 18-stage corpus. A fresh `--all` and the supervisor's on-disk corpus each contain **828 distinct pairs**. The additional seed-1/43 Birth makes **829 verified distinct pairs** for each commit. The checked-in seed-1/1 clock boundary overlaps the default corpus. `pairs.ps1` runs `node native/reference/step-windows.mjs <exe>` and `node native/reference/stage-pairs.mjs <exe> <stage>` for every stage named in the table.
- Both passed 30 step windows, 153 comparisons (152 advancing, one gated) with zero masks. Each also matched five exact new-game starts and 10 native-start windows, 92 comparisons. Uninterrupted hash streams matched baseline at every row from 0–3712 and 3200–5632, including both anchors. Regeneration produced zero schema/digest-source changes.
- Sampling used `& "$d/diag-build.ps1" sample` after sourcing the MSVC environment, then `& "$d/sample.exe" artifacts/native-reference/windows/seed-1/0/state-0.json native/reference/topology 39` and the analogous `seed-2026-late/3200/state-3200.json` with `11`. Raw files use UTF-16 PowerShell redirection. The post-change copy is `sample-final`. The diagnostic floor used `& "$d/diag-build.ps1" floor` then `& "$d/floor.exe" <state> <window-length>` on the same anchors. See `loops.txt`, `groups.txt`, and `floor-{opening,late}.txt`.

**Decision for the supervisor.** The live pipeline still exceeds the 10–12 desktop allocation. Prototype exact shared trace storage with independent retention cursors and a restore oracle first. Cam's decision is needed only to change seeded sampling, lunar cadence or observable diagnostic content. The physical Pixel 6 throughput, thermal behavior and Android hash run remain open. This branch ends at the structural plan.


### N03e-3q pass 5 — shared Practice trace storage (stopped, 19 Nov 2026)

Branch `t3/native-trace-storage`, base `c4db1832`, measured prototype `05c81306`. The checkpoint saved **1.144 µs/sim-s opening and 1.173 late**. Both fall below the supervisor's approximately 2 µs stop threshold. The branch restores the base runtime and retains the measured prototype as a separate commit for inspection. The experiment produced no independently measured subchange to carry forward.

The prototype writes each newly emitted Practice row and its provider, trait, tag and receipt payload once. The civilization and site pages each retain their own ordered reference and their own 100-row eviction cursor. A writer allocates into a 4 KiB arena bucket. Published objects have stable addresses, and copying a writer gives the fork an empty tail. Direct phase rows store the second, ID, region, event kind, phase and captured controller. Inspection, Export and digest expand the remaining fields. The rare page-local phase string takes the full-row path. Reactive pending events retain their fields and receipts. Imported windows load their own captured rows, including oversized captures. The storage experiment did not attempt to identify common rows across two independently supplied JSON arrays at admission.

**Pipeline and stages.** Optimized MSVC, i9-10900K, logical CPU 15, five alternating AB/BA pairs per window, process execution-speed throttling disabled. Each executable checked 39 opening or 11 late advances before timing 256 resets. The pipeline uses the unobserved pass. All 18 stages use the separate instrumented pass and are weighted per simulated second. Opening was faster in 5/5 pairs, late in 3/5. The median of the paired differences was 1.162 opening and 1.173 late. The table gives medians per executable.

| µs/sim-s | Opening base | Opening prototype | Late base | Late prototype |
| --- | ---: | ---: | ---: | ---: |
| pipeline | 18.653 | 17.509 | 23.512 | 22.339 |
| advance_clock | 0.133 | 0.129 | 0.152 | 0.157 |
| prelude | 0.297 | 0.298 | 0.309 | 0.315 |
| seasonal_practices | 1.115 | 1.024 | 1.859 | 1.668 |
| spring_death_baseline | 0.003 | 0.004 | 0.010 | 0.011 |
| birth | 3.014 | 2.967 | 5.920 | 5.813 |
| food | 8.825 | 8.377 | 5.024 | 4.879 |
| after_meals_practices | 0.066 | 0.066 | 0.120 | 0.120 |
| garrison_upkeep | 0.085 | 0.084 | 0.045 | 0.047 |
| housing | 0.100 | 0.096 | 0.208 | 0.201 |
| faith | 0.066 | 0.059 | 0.126 | 0.116 |
| migration_practices | 0.648 | 0.534 | 0.392 | 0.359 |
| migration | 0.135 | 0.134 | 0.297 | 0.304 |
| death | 0.157 | 0.150 | 0.379 | 0.388 |
| death_practices | 0.828 | 0.827 | 0.904 | 0.869 |
| control_and_spatial_pressure | 0.359 | 0.355 | 0.407 | 0.408 |
| phase_events_and_drain | 2.849 | 2.438 | 5.064 | 4.592 |
| vassal_check | 0.017 | 0.017 | 0.018 | 0.019 |
| final_flush | 0.020 | 0.020 | 0.021 | 0.019 |

**Restore and retained anchors.** Each of five alternating runs per binary/window used `waffle_parity run --anchors` across the full digest horizon. The CLI samples 32 restores, each including the value copy and up to 63 advances. The table reports the median of the five per-run percentiles. The last two pairs saw higher background CPU load. Their observations are included.

| Metric | Opening base | Opening prototype | Late base | Late prototype |
| --- | ---: | ---: | ---: | ---: |
| Copy plus restore p50, ms | 1.2184 | 1.1351 | 1.3510 | 1.3306 |
| Copy plus restore p95, ms | 1.6878 | 1.4565 | 1.6844 | 1.6300 |
| Anchor creation alone p50, ms | 0.1510 | 0.1530 | 0.1713 | 0.1665 |
| Anchor creation alone p95, ms | 0.2214 | 0.1981 | 0.2319 | 0.2372 |
| Retained bytes per additional anchor, rounded | 1,421,694 | 1,349,603 | 1,558,690 | 1,466,447 |

The memory probe counts outstanding bytes requested through scalar, array and aligned global C++ allocation, including retained arena slabs. It advances the same state and takes a copy every 64 seconds in both arms. One arm keeps every anchor and one keeps the latest. At second 3712, the extra 58 anchors retained 82,458,278 → 78,276,990 bytes. At second 5632, the extra 38 retained 59,230,222 → 55,724,974 bytes. All five alternating pairs produced identical byte counts and endpoint digests. Allocator bookkeeping and OS residency are outside this measure. The prototype CLI's per-history `live_bytes()` counts cursor storage only. The separate allocation probe accounts for the shared chunks without charging them to both windows.

**Reproduction and verification.** All experiment files are local under `native/artifacts/n03e-3q-5/` (`$d` below). This keeps generated output inside the assigned native tree. `validation/` contains a copy of the reference scripts and read-only access to the supervisor's matching trace and window inputs. The stage and new-game generators wrote fresh captures there. Commands begin at the repository root in PowerShell.

```powershell
$d = (Resolve-Path native/artifacts/n03e-3q-5).Path
. native/tools/env.ps1
node native/schema/codegen.mjs
node native/schema/runtime-codegen.mjs
Push-Location native
foreach ($preset in 'optimized','optimized-clang') {
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure
    ctest --preset $preset -V -R pipeline_steady_state_allocations
}
Pop-Location

# Saved optimized executables are base.exe (c4db1832) and shared.exe (05c81306).
python "$d/confirmation.py" base shared
python "$d/anchors.py" 0 5 base shared
python "$d/retained-pairs.py"
& "$d/endpoints.ps1" $d
python "$d/report.py"

Push-Location "$d/validation"
node native/reference/stage-probe.mjs --all
$stages = (Get-Content "$d/base_shared-opening-base-0.json" -Raw |
    ConvertFrom-Json).stages.PSObject.Properties.Name
foreach ($stage in $stages) { node native/reference/stage-pairs.mjs "$d/shared.exe" $stage }
node native/reference/step-windows.mjs "$d/shared.exe"
node native/reference/export-new-game.mjs --windows
node native/reference/new-game-windows.mjs "$d/shared.exe"
node native/reference/stage-probe.mjs seed-1 43
$s = 'artifacts/native-reference/stages/seed-1/43'
& "$d/shared.exe" stage --stage birth --before "$s/after-advance_clock.json" --after "$s/after-birth.json"
Pop-Location
```

- Candidate CTest results were 36/36 optimized MSVC and 36/36 optimized Clang. Both verbose allocation gates measured zero allocations over 3,200 opening and 1,920 late advances after 512 warmup seconds.
- A fresh `stage-probe --all` supplied 828 distinct pairs across all 18 stages. The independently hash-checked Birth at seed-1/43 supplied pair 829, as in pass four. All passed. The extra capture is stored separately in `extra-seed-1-43/` so it does not change the standard corpus counts.
- All 30 step windows passed with 153 comparisons, 152 advancing and one gated, with zero masks. New Game passed five exact starts and 10 native-start windows, 92 comparisons.
- The five paired anchor runs matched every base digest from 0 through 3712 inclusive (3,713 rows) and 3200 through 5632 inclusive (2,433 rows). Optimized Clang also matched both complete MSVC base streams. Every paired anchor run verified value-copy continuations and five browser-save adapter round trips. Base and candidate endpoint exports matched byte for byte at 841,009 bytes opening and 848,272 late.
- `confirmation.py` calls `waffle_parity step --from <start> --seconds 39|11 --expect-dir <window> --masks native/reference/parity-masks.json --time --report <json>`. `anchors.py` calls `run --anchors --from <start> --seconds 3712|2432 --hashes <tsv> --report <json>` and adds `--expect <base.tsv>` for the candidate. `retained.cpp` was linked with the measured candidate library and the pass-four library whose native sources match the base. `retained-pairs.txt` records both controls. Individual timings, host load, CTest logs and export hashes are beside the scripts.

**Supervisor disposition and cross-runtime handoff.** Publishing once removed roughly 0.45 opening Food and 0.47 late phase-drain µs/sim-s. The measured result covers building receipts, writing both cursor references, retaining chunks and evicting each window. Pass four's 8.6/8.2 trace-plus-enqueue estimate includes work this prototype still performs, including constructing reactive events. A follow-up would need a profile that separately prices enqueue, receipt construction and reference publication before funding a second layout. The browser can reuse the independent-window eviction and emit-time receipt oracles. The native timing and allocator results apply to this desktop workload. Ownership released.


### N03e-3q pass 6 — exact-rule pipeline speedups

**Complete.** Branch `t3/native-pipeline-performance-6`, base `6c803fd3`, final implementation `9a3cd7de`. Ownership released after the two requested phases. The [budget note](docs/n03e-3q-pass-4-budget.md#pass-six-on-the-merged-packed-trace-pipeline) gives the exclusive attribution, separate commit measurements, discarded Birth result, phone projection and proposals.

| µs/sim-s | Opening base | Opening final | Late base | Late final |
| --- | ---: | ---: | ---: | ---: |
| **Pipeline** | 17.616 | 15.961 | 22.555 | 20.777 |
| advance_clock | 0.132 | 0.137 | 0.154 | 0.159 |
| prelude | 0.294 | 0.305 | 0.311 | 0.317 |
| seasonal_practices | 1.041 | 0.932 | 1.728 | 1.604 |
| spring_death_baseline | 0.003 | 0.003 | 0.010 | 0.011 |
| birth | 2.975 | 2.965 | 6.018 | 6.003 |
| food | 8.511 | 7.420 | 5.024 | 4.654 |
| after_meals_practices | 0.066 | 0.068 | 0.125 | 0.108 |
| garrison_upkeep | 0.089 | 0.088 | 0.045 | 0.049 |
| housing | 0.091 | 0.092 | 0.200 | 0.209 |
| faith | 0.066 | 0.066 | 0.114 | 0.126 |
| migration_practices | 0.543 | 0.514 | 0.362 | 0.363 |
| migration | 0.134 | 0.132 | 0.312 | 0.304 |
| death | 0.158 | 0.155 | 0.388 | 0.384 |
| death_practices | 0.835 | 0.756 | 0.903 | 0.836 |
| control_and_spatial_pressure | 0.355 | 0.348 | 0.418 | 0.417 |
| phase_events_and_drain | 2.396 | 2.145 | 4.578 | 4.152 |
| vassal_check | 0.016 | 0.016 | 0.019 | 0.018 |
| final_flush | 0.020 | 0.021 | 0.032 | 0.020 |

The pipeline uses 256 reset-and-advance repetitions per trial (9,984 opening or 2,816 late advances). Each run first checked the window. Stage rows are medians of a separate observed pass, weighted per simulated second. Pipeline medians come from the unobserved pass. Five pairs alternated launch order on the i9-10900K using optimized MSVC, CPU 15, execution-speed throttling disabled. The final gap to 10 µs/sim-s is 5.961 opening and 10.777 late. All measured changes stayed within native simulation internals.

**Verification.** Each selected implementation passed the following checks independently. MSVC matched 828 distinct stage pairs from the fresh 18-stage corpus and one extra hash-checked Birth at seed-1/43, for 829 total. The 30 step windows matched 153 comparisons with zero masks (152 advancing, one gated). All 33 journals matched 242 browser checkpoints in three replay modes and all 55 expected rejections. New Game matched five exact starts and 92 comparisons across ten windows. Continuous MSVC digests matched the base byte for byte at 3,713 opening and 2,433 late seconds, including the anchors.

MSVC and llvm-mingw Clang each passed 42/42 optimized CTests per selected implementation. The cross-compiler fixture compared all 2,049 digest rows through second 2,048. The allocation gate recorded zero allocations over 3,200 opening and 1,920 late advances after a 512-second warmup. Each compiler also matched 32,001 summary hashes and 501 every-64-second anchor hashes on seed-1 longevity. The fresh serial oracle from the base matched the original N04a oracle byte for byte.

**Commands.** Run from the repository root in PowerShell. The local directory `native/artifacts/n03e-3q-6/` contains the scripts, copied executables, raw stacks and symbols, paired timing JSON, host load, hash streams and test logs. The validation copy of this checkout's reference scripts writes its captures there and reads the supervisor's matching trace and window inputs. The JS model is linked from this checkout. The extra Birth directory was moved aside before running the 18 standard stage comparisons.

```powershell
$d = (Resolve-Path native/artifacts/n03e-3q-6).Path
. native/tools/env.ps1
Push-Location native
foreach ($preset in 'optimized','optimized-clang') {
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure
    ctest --preset $preset -V -R pipeline_steady_state_allocations
}
Pop-Location

# On the base revision, save optimized waffle_parity as base.exe in $d.
& "$d/sample.ps1"
python "$d/attribute.py"
& "$d/continuity.ps1" base
& "$d/base.exe" run --from "$d/longevity.json" --seconds 32000 --hashes "$d/long-states.tsv" --timegraph-hashes "$d/serial.tsv"

Push-Location "$d/validation"
node native/reference/stage-probe.mjs --all
node native/reference/export-new-game.mjs --windows
node native/reference/stage-probe.mjs seed-1 43
# On fresh capture, move artifacts/native-reference/stages/seed-1/43 to $d/extra-43.
Pop-Location

foreach ($label in 'owners','producer','scalar') {
    # At the corresponding source revision, save optimized waffle_parity as "$d/$label.exe".
    & "$d/pairs.ps1" $label
    & "$d/tests.ps1" $label
}
python "$d/confirmation.py" base owners
python "$d/confirmation.py" owners producer
python "$d/confirmation.py" producer birth
python "$d/confirmation.py" producer scalar
python "$d/confirmation.py" base scalar
python "$d/check.py" owners producer scalar
```

The pair script runs the following commands from the validation copy for each saved MSVC executable. The continuity and forecast commands run from the repository root. The two input windows are seed-1/0 (`N=3712`) and seed-2026-late/3200 (`N=2432`). The matching timing commands use `step --from <start> --seconds 39|11 --expect-dir <window> --masks native/reference/parity-masks.json --time --report <json>`.

```powershell
$stages = (Get-Content "$d/base_scalar-opening-base-0.json" -Raw | ConvertFrom-Json).stages.PSObject.Properties.Name
foreach ($stage in $stages) { node native/reference/stage-pairs.mjs $exe $stage }
node native/reference/step-windows.mjs $exe
node native/reference/replay-windows.mjs $exe
node native/reference/new-game-windows.mjs $exe
& $exe stage --stage birth --before "$d/extra-43/after-advance_clock.json" --after "$d/extra-43/after-birth.json"
& $exe run --from $start --seconds $N --hashes $output --expect $baseStream
foreach ($preset in 'optimized','optimized-clang') {
    & "native/build/$preset/src/sim/waffle_parity.exe" timegraph --from "$d/longevity.json" --seconds 32000 --repeats 1 --samples 0 --expect "$d/serial.tsv"
}
```


## N03f - Actions, replay and new game

Action application and `rebuildStateAtSecond` (L2), then new game and world
generation (L3). Windows/Android hash agreement (L4) is required before N04
completes.

### N03f L2 action and replay checkpoint (`t3/native-actions-replay`)

The oracle is browser `496d9971`, v52. `trace.mjs` records ordered scenario
entries through `appendActionAtCursor`, groups them by second, and applies
each group through `applyReplayActionsAtSecond`. At an initial state, apply
its entries before advancing. At subsequent seconds, finish the full tick
sequence, including the clock tail, then apply entries in append order.
A post-action anchor already includes that second's entries. A failure stops
the group at the failing entry. Replay ignores the live pause gate, still
rejects completed runs, and charges enabled, floored nonnegative AP costs on
success only. Native rejects without changing state, including RNG; browser
commands that perform provisional work before rejecting require isolation.

| Kind | Validation and committed effects | RNG |
| --- | --- | --- |
| `settlementAssignGarrison` | Full-map player holding; non-null target must be a connected adjacent friendly settlement enabled by a Structure modifier. Set support and emit assignment. | None |
| `settlementSelectVassal` | Finite candidate index, no living actor or Vault overflow, matching optional pool identity and a surviving player site. Create selected actor, graph and lineage links; clear pool and flag loadout. | Life Map stream for graph generation and Vassal stream for initial Scholar Commission offers |
| `settlementRerollVassals` | No living actor or Vault overflow. Increment reroll count and regenerate candidates, consuming candidate development where applicable. | Vassal and Vassal Portrait streams |
| `vassalEnterLifeNode` | Current actor, no mandatory picks or pending/active node, reachable graph node, Warrior for Campaign. Create node state and offers, set active node and record entry. | Vassal stream for randomized choices and inventories |
| `vassalSelectLifeOption` | Active idle node and valid affordable option, specialty or Campaign mode. Set selection or rebuild options/inventory. Random specialty grants Prestige. | Vassal stream for specialty inventory |
| `vassalMoveShopStructure` | Active Shop, editable placement and valid reservation. Update staged placement or board draft. | None |
| `vassalPurchaseShopOffer` | Active Shop, available offer or unlock, valid placement/order and affordable reserved costs. Stage receipt, draft edits and time, remove nonrepeatable offer. | None |
| `vassalUndoShopPurchase` | Active Shop and existing undoable receipt. Restore offer and reconstruct dependent draft order/time/cost. | None |
| `vassalReorderShopPurchase` | Active Shop, valid Practice receipt/order and reservation. Update draft order and receipt. | None |
| `vassalRerollShop` | Active idle Scholar Shop with specialty picked and no staged purchases. Start timed Delve. | None at action time; resolution rolls mortality and inventory |
| `vassalConfirmLifeNode` | Active idle node, selected specialty/option, legal acquisition and affordable valid reservations. Commit draft/option, then schedule node or encounter resolution or resolve immediately. | Vassal stream for random reward/risk encounters and immediate resolution; downstream effects can use their own streams |
| `vassalChooseCommission` | Idle active Scholar with a live offer and no accepted Commission. Accept, record baseline stat where applicable and clear offers. | None |
| `vassalChooseDevelopmentStat` | Current actor, queue head ID and offered stat. Increase permanent stat, record progress and event, pop choice. | Vassal stream if it completes a Commission and generates new offers |
| `vassalConfirmHeirloomLoadout` | Current actor, no overflow, up to three unique available Vault IDs. Equip in supplied order, unmark Sanctified items, compact Vault and clear loadout flag. | None |
| `vassalResolveVaultOverflow` | Pending overflow and the exact Vault capacity of unique available IDs. Replace Vault in supplied order and clear overflow flags. | None |
| `debugSetCap` | Control action. Set or clear AP override and clamp current points. | None |
| `debugSetSettlementSlotOverrides` | Legacy local hub and valid ordered override entries. Set Practice/Structure debug values, rebuild occupancy and derived state. | None directly |
| `regionInstallPractice` | Known regional Practice and player region with capacity. Append ID. | None |
| `regionUninstallPractice` | Player region and valid integer installed index. Remove that entry. | None |

The registry constants for pawn placement, inventory move/split/stack, build
designation, tile/hub tag order/toggles, crop/recipe selection and debug
environment queue have no dispatch branch and return `unsupportedAction`.

#### Native implementation and coverage

`sim/step/replay.hpp` exposes the JSON action journal, boundary cursor,
validation result and `rebuildStateAtSecond`. Rebuild reads the immutable
initial state or nearest post-action runtime anchor, copies it, and replays
through the target second. The caller invalidates anchors at or after a journal
edit. The parity tool captures anchors every 64 seconds and checks continuation
through the existing runtime Export and admission adapter. The step driver and
tick order are unchanged. The v52 mirror now preserves the nullable origin of a
staged Structure move. A null origin represents demolition.

The seven replay journals exercise 18 successful kind dispatches and 58 browser
checkpoints, each checked during forward replay, rebuild from the initial
state and rebuild from the nearest anchor. The browser rejection trace covers
`debugSetSettlementSlotOverrides` on a v52 save and six more rejection
cases. Native validation tests verify unchanged state digests after rejection,
same-second AP ordering and retry at the failing journal entry.

| Step window | Journal applied by native |
| --- | --- |
| `seed-42-shops/12` | Selection at 7. Node entry, specialty selection, Practice purchase and confirmation at 12. |
| `seed-42-shops/68` | Same entries at 7 and 12, then the window crosses the resolution at 71. |
| `seed-42-shops/80` | Same entries at 7 and 12, followed by node entry, specialty selection and empty Shop confirmation at 80. |

All three windows start from the separate pre-action snapshot and also compare
the first window state. The other captures check AP, garrison, candidate reroll,
Scholar development/Commission/Delve, Heirloom loadout and overflow,
Structure drafting and demolition, Founding, and legacy regional Practice
list changes. The regional Practice exhibit supplies the list explicitly. The
ordinary full-map regions omit that legacy board, and v52 has no field for its
legacy capacity.

| Open action branches | Owner |
| --- | --- |
| `debugSetSettlementSlotOverrides` with a legacy hub, and capacity-aware regional Practice actions for pre-v52 maps | Native save integration owner, if those legacy formats enter scope |
| Windows/Android arm64 runtime hash agreement | N03g |

#### Reproduction

From the repository root in PowerShell:

```powershell
. native/tools/env.ps1
Push-Location native
cmake --preset optimized
cmake --build --preset optimized --parallel 8
ctest --preset optimized --output-on-failure
Pop-Location
$parity = "native/build/optimized/src/sim/waffle_parity.exe"
node native/reference/trace.mjs
node native/reference/trace.mjs --check
node native/reference/replay-windows.mjs $parity
node native/reference/step-windows.mjs $parity
node native/reference/stage-probe.mjs --all
$stages = @("advance_clock", "prelude", "seasonal_practices", "spring_death_baseline",
  "birth", "food", "after_meals_practices", "garrison_upkeep", "housing", "faith",
  "migration_practices", "migration", "death", "death_practices",
  "control_and_spatial_pressure", "phase_events_and_drain", "vassal_check", "final_flush")
foreach ($stage in $stages) { node native/reference/stage-pairs.mjs $parity $stage }
node native/reference/export-new-game.mjs --windows
node native/reference/new-game-windows.mjs $parity
```

Optimized MSVC passed all 38 CTests, including the original 36, all 30 step
windows and 153 advances/gate comparisons plus three action-window starts.
New Game matched five starts, ten native-start windows and 92 comparisons.
All 828 generated stage pairs passed across 18 stages. The integration
checkout's manifest contains the same 828 scenario/second/stage keys. Zero
masks were added, removed or applied.
Browser `npm run verify` passed after installing the locked dependencies
with `npm ci --no-audit --no-fund`.

`cmake --preset optimized-clang`, `cmake --build --preset optimized-clang`
and `ctest --preset optimized-clang --output-on-failure` also passed 38/38.
`cmake --preset dev-clang` and
`cmake --build --preset dev-clang --target waffle_parity waffle_action_validation_test`
built the second Clang profile. All seven native per-second streams match
hash for hash across MSVC and both Clang builds. Reproduce with
`artifacts/n03f-l2/compare-compilers.ps1`, which runs the same journal and
checkpoints for each executable and compares each TSV's SHA-256.
`cmake --preset android` and
`cmake --build --preset android --target waffle_sim waffle_parity` built the
NDK r30 arm64 / API 31 simulation and parity tool. N03g still owns the
device hash run.

#### 32,000-second rebuild measurement

Use the N03g seed-1 stability input with `phaseDurationSec = 64` and
`monsterExpansionThreshold = 1000000000`.

```powershell
New-Item -ItemType Directory -Force artifacts/n03f-l2 | Out-Null
@'
import { readFileSync, writeFileSync } from "node:fs";
const state = JSON.parse(readFileSync("native/reference/fixtures/seed-1/state-0.json"));
state.gameConfig.settings.values.phaseDurationSec = 64;
state.gameConfig.settings.values.monsterExpansionThreshold = 1e9;
writeFileSync("artifacts/n03f-l2/seed-1-long.json", JSON.stringify(state));
'@ | node --input-type=module

& $parity run --from artifacts/n03f-l2/seed-1-long.json --seconds 32000 --anchors `
  --actions native/reference/fixtures/action-boundaries/actions.json `
  --hashes artifacts/n03f-l2/long-with-actions.tsv --report artifacts/n03f-l2/long-with-actions.json
```

On optimized Windows MSVC / i9-10900K, 256 deterministically sampled target
seconds across 501 anchors measured **0.312 ms p50 / 0.483 ms p95**.
Measurement covers nearest-anchor lookup, independent state copy and replay
through at most 63 seconds. Hashing, adapter I/O and presentation run outside
that sample. The run was measured alongside other build and verification jobs.
The browser guardrails link a 33 ms p95 restore-plus-render gate. Native's
provisional target is 4 ms random-restore p95 under forecast load
([Architecture](ARCHITECTURE.md)). This measurement covers desktop restore
under the stability configuration. Physical device, rendering and concurrent
forecast measurements remain open. The five adapter save/load samples measured
27.71/123.23 ms p50, respectively.

Cross-runtime handoff. The browser action order and its post-action checkpoint
boundary carry over directly. Runtime value copies and 64-second strides are
native choices. The seven browser replay manifests are suitable for the next
N03f behavior passes and for N03g compiler/device comparisons. The raw command
logs and timing report are under `artifacts/n03f-l2/`.

### N03f L2b remaining native actions (done)

Implemented on `t3/native-actions-remaining` from `e1abfab6`, using the
unchanged browser model and definitions at `496d9971`.

| Family | Coverage |
| --- | --- |
| Node entry, selection and confirmation | Crossroads travel, routes and both Tour rewards. Ordinary and Special Relics, immediate death and Mandate protection. Crisis relief, paid relief, diversion and rescue. Discovery, Challenge and Legacy+. Campaign duels, quests, Creep clearing, nest destruction, conquest with transferred garrison and defeat. |
| Shop staging and confirmation | Ordered slot unlocks and undo, hosted Currency payment, legacy connection additions and removals. |
| Candidate selection and reroll | Unpooled family draws, first-life and successor graphs, mid-map and Legacy+ signatures, stock supply placement and Scholar candidate development. |

Scenario rejections run on isolated browser and native copies at the recorded
boundary. The runner checks the rejection reason and unchanged state digest.
Accepted journals exercise continuous replay, rebuild from the initial state,
and rebuild from a post-action anchor.

The native v52 mirror preserves receipt field presence and connection endpoints.
The browser creates a shorter unlock receipt in [shop.js lines 309–317](../src/model/vassal-life-map/shop.js#L309-L317),
assigns `hourglassApplied` only for positive time in [shop.js lines 405–408](../src/model/vassal-life-map/shop.js#L405-L408),
and adds removal receipts only for repriced cards in [shop.js lines 633–643](../src/model/vassal-life-map/shop.js#L633-L643).
The life event copies the original intervention in [node-confirm.js lines 614–621](../src/model/vassal-life-map/lifecycle/node-confirm.js#L614-L621),
including the endpoint-only connection shape in [world-choices.js lines 44–49](../src/model/vassal-life-map/world-choices.js#L44-L49).
Both schema generators ran. Runtime export and digest coverage use the same
generated history fields.

The nest capture commits at second 6. At second 2, the browser restores the
ruin before the current Moon turn has a report row for it, and the next Housing
phase throws while writing that row. A browser follow-up should initialize the
report when restoring the site, then add a replay case between phases.
See [housing.js line 65](../src/model/detailed-settlements/phases/housing.js#L65).

Verification ran on Windows with `optimized` (MSVC) and `optimized-clang`.
From the repository root in PowerShell:

```powershell
. native/tools/env.ps1
$presets = @('optimized', 'optimized-clang')
foreach ($preset in $presets) {
  Push-Location native
  $jobs = if ($preset -eq 'optimized') { 8 } else { 6 }
  cmake --preset $preset
  cmake --build --preset $preset --parallel $jobs
  ctest --preset $preset --output-on-failure
  Pop-Location
}
node native/reference/trace.mjs
node native/reference/trace.mjs action-campaign-alliance
node native/reference/stage-probe.mjs --all
node native/reference/export-new-game.mjs --windows
$stages = @('advance_clock', 'prelude', 'seasonal_practices', 'spring_death_baseline',
  'birth', 'food', 'after_meals_practices', 'garrison_upkeep', 'housing', 'faith',
  'migration_practices', 'migration', 'death', 'death_practices',
  'control_and_spatial_pressure', 'phase_events_and_drain', 'vassal_check', 'final_flush')
foreach ($preset in $presets) {
  $parity = "native/build/$preset/src/sim/waffle_parity.exe"
  node native/reference/replay-windows.mjs $parity
  node native/reference/step-windows.mjs $parity
  foreach ($stage in $stages) { node native/reference/stage-pairs.mjs $parity $stage }
  node native/reference/new-game-windows.mjs $parity
}
node native/schema/codegen.mjs --check
node native/schema/runtime-codegen.mjs --check
node native/reference/export-vassal-tables.mjs --check
```

The browser trace run regenerated all 54 scenarios with matching JSON
continuations and rebuilds. Both presets passed 38/38 CTests, 30 step windows
(153 comparisons, zero masks), 828/828 stage pairs across all 18 stages, and
five exact New Game states plus 10 native-start windows (92 comparisons).
Replay matched 33 journals across 18 action kinds, 242 browser checkpoints in
each replay mode, and 55 rejection probes. The two compilers produced identical
per-second digest streams for all 33 journals. Logs are in `artifacts/n03f-l2b/`.

N03f-3 topology checkpoint, 19 Nov 2026. Paused at Cam's request after
porting the immutable `regional-v2` world generator from browser baseline
`496d9971`. `generate_regional_world` provides ordered regions, physical
adjacency and candidate road order, underlying biomes, ordered biome
components, names, region colours, and ranked opening roads. Its topology
JSON matches the five checked-in exports (1, 42, 123, 1867, 2026) and fresh
browser exports for 0, 2, 17, 99, 1000, 424242, 2147483648 and 4294967295.
Reproduce with `node native/reference/export-topology.mjs --out-dir artifacts/n03f-topology`
followed by the eight extra `regional-v2:<seed>` IDs, then pass that directory
to `native/build/optimized/src/sim/waffle_regional_generation_test.exe`.
The optimized build passed all 32 enabled CTests. The existing
`pipeline_steady_state_allocations` test remains disabled. The browser trace
and standard step-window commands in [AGENTS.md](AGENTS.md) passed 19 windows
and 130 comparisons starting from browser captures. The supplementary
`artifacts/n03f-opening-probe.cpp` and `artifacts/n03f-opening-oracle.mjs`
compared road rank and colours for all 13 seeds. Seven runs per seed on the
Windows i9-10900K optimized build gave a 22.96 ms median across seed medians
(17.94-25.29 ms), excluding process startup, JSON conversion and export.
No topology divergences were observed. Android parity remains unverified.
Browser `npm run verify` passed the checks and build through
`test:build-preview`, where its temporary preview failed to start.
Resume with the captured-config native second-zero builder. Select the
starter road and draw capacities before generating founder candidates, then
assign Crown, neutral and Monster regions and build cohorts, boards, market
profiles and live roads in browser order. Attach the generated topology in
runtime admission. Add the `new-game` CLI and seed-1 fixture CTest, compare
ordinary second-zero starts for all five scenario seeds, and run step windows
from native-generated starts. This checkpoint contains no state builder or
new-game parity result.

### N03f-3 second-zero builder (done)

The [builder](src/sim/world/new_game.hpp) creates a playable runtime from a
uint32 seed and captured GameConfig. It draws the starter road and structure
capacities, rolls founders on their existing streams, and then assigns Crown,
neutral and Monster regions. It builds the ledger, boards, markets and live
roads in browser order and reuses native Stock capacity and compiled content.
Runtime admission generates regional-v2 topology from the definition ID.
Explicit topology JSON still supports replay of captured reference and authored
definitions.

From the repository root in PowerShell:

```powershell
. native/tools/env.ps1
Push-Location native
cmake --preset optimized
cmake --build --preset optimized --parallel 6
ctest --preset optimized --output-on-failure
Pop-Location
$parity = "native/build/optimized/src/sim/waffle_parity.exe"
node native/reference/export-new-game.mjs --windows
node native/reference/new-game-windows.mjs $parity
node native/reference/trace.mjs
node native/reference/step-windows.mjs $parity
node native/reference/stage-probe.mjs --all
node native/reference/stage-pairs.mjs $parity prelude
foreach ($seed in 1,42,123,1867,2026) {
    & $parity new-game --seed $seed --out "artifacts/n03f-3/seed-$seed.json" --time
}
```

- All 34 enabled optimized CTests passed, including `new_game_parity` against
  the checked-in seed-1 fixture and generated/loaded topology admission.
  `pipeline_steady_state_allocations` remains disabled.
- Browser `npm run verify` and the final `npm run check:docs` passed.
- The five ordinary starts matched every serialized field at second zero.
  Both runtimes advanced from their own second-zero states for all ten
  configured windows across those seeds, including anchors through 3200 s.
  All 92 comparisons passed with zero masks, including the paused gate.
  Seeds 0, 2147483648 and 4294967295 also matched at second zero. A seed-42
  capture with edited settings, Stock capacity, housing and Life Map design
  matched using the same builder.
- For each of the five ordinary seeds, `waffle_parity run --from <state-0.json>
  --seconds 64 --hashes <generated.tsv> --anchors` matched a second run with
  `--topology-dir native/reference/topology --expect <generated.tsv>` and a
  separate output path. All 325 state digests and the restore checks agreed.
- Standard browser-anchor windows passed 23/23 with 138 comparisons. Stage
  pairs passed 751/752. Run `stage-pairs.mjs` with each of the 18 stage names
  in `native/src/sim/step/stages.cpp` and the existing masks file for `vassal_check`.
  The known N03e prelude failure at `death-committed-arrivals/2035` starts at
  `$.civilization.practiceEvents.nextId` and produced identical hashes and
  53 differing leaves with generated and loaded topology. The existing 14
  N03e-9 masks were used for the standard windows and Vassal stage pairs.
  This item added and removed zero masks.
- Optimized Windows MSVC 19.50 on i9-10900K, median of seven full builds per
  seed, excluding process startup, captured-config file reading and output
  serialization. Seed 1 took 27.16 ms, seed 42 took 27.57 ms, seed 123 took
  28.27 ms, seed 1867 took 34.00 ms and seed 2026 took 28.35 ms. The median
  across seeds was 28.27 ms. The earlier world-generation-only median was
  22.96 ms. Timing includes content compilation and runtime admission.
- Android arm64 `waffle_sim` cross-build passed with NDK r30, API 31 and
  `Release`. Configure with `cmake -S native -B native/build/n03f3-android -G Ninja
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=<ndk>/build/cmake/android.toolchain.cmake
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-31` and build with
  `cmake --build native/build/n03f3-android --target waffle_sim --parallel 4`.
  Device hash agreement remains part of N03g.

`new-game --scenario <id>` selects the starting configuration from a captured
fixture. The built-in ordinary trace scenarios reuse the seed-1 capture.
The supplied seed still controls topology and all RNG streams.
Verification artifacts are in `artifacts/n03f-3/`. L2 coverage and remaining
action branches are recorded above.

## N03g - Cross-compiler determinism and long-run restore (Windows verified, Android runtime unrun)

Worker branch `t3/native-cross-compiler-determinism-2` starts at
`e6cef481` and merges the paused checkpoint `2131c16b`. The MSVC
harness from `d7758c35` was already integrated. The Clang presets pin
both compiler drivers and `windres.exe` to the same llvm-mingw
installation. FreeType's resource build previously resolved a bare
`windres` from PATH, which failed under the normal MSVC shell. The
`dev-clang` preset shares that toolchain with `optimized-clang`.

The implementation adds build configuration and CTest coverage.
Generated commands for `advance_second.cpp` and `parity_run.cpp`
use `/fp:precise` under MSVC 19.50.35730 and
`-fno-fast-math -ffp-contract=off` under llvm-mingw 23.1.5 and NDK
r30 Clang. Command evidence is in `artifacts/n03g/fp-<preset>.txt`.

### Build and verify

Run from the repository root in PowerShell. In a linked worktree use the
primary checkout's `native/.tools` junction before bootstrap.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/bootstrap-windows.ps1 -WithClang
. native/tools/env.ps1
Push-Location native
foreach ($preset in 'optimized','dev','optimized-clang','dev-clang') {
    cmake --fresh --preset $preset
    cmake --build --preset $preset --parallel 6
    ctest --preset $preset --output-on-failure
}
Pop-Location
node native/reference/trace.mjs
node native/reference/step-windows.mjs native/build/optimized/src/sim/waffle_parity.exe
node native/reference/step-windows.mjs native/build/optimized-clang/src/sim/waffle_parity.exe
```

`--fresh` clears CMake's cached bare resource compiler from the paused
Clang build. MSVC and Clang optimized step windows each passed 23 windows
and 138 comparisons (137 advancing, 1 gated), with the existing 14 masks.
No simulation stage changed, so there are no new stage-pair measurements.
The previously recorded prelude mismatch is still supervisor-owned.

All 34 enabled CTests passed under `optimized` (41.90 s), `dev` (216.47 s), `optimized-clang` (14.06 s) and `dev-clang` (79.15 s). The existing
`pipeline_steady_state_allocations` test remains disabled. Logs are
`artifacts/n03g/ctest-<preset>.log`.

`native_run_cross_compiler` pins the 2,049 hash rows at seconds 0–2,048
of the unmodified seed-1 run. Its final digest is `7f4548db30e59d17`.
Both toolchains can run this CTest independently against the
[checked-in hash stream](src/tests/vectors/native-run-cross-compiler.tsv). The
existing 256-second adapter and replay smoke is also enabled.

### Unmodified saves and the 32,000-second workload

Both unmodified saves end by Monster overrun in ordinary simulation, at
absolute seconds 4,890 and 5,676. Requesting 32,000 advances from either
save returns exit 2 at the corresponding terminal second in both
optimized Windows builds. The terminal snapshots carry
`runStatus.complete = true` and `reason = "monsterOverrun"`. Full
per-second comparison on those inputs is therefore through the terminal
second, including its digest. Keeping a holding alive from either exact
start for 32,000 advances would need a player action journal.

For the separate 32,000-second stability workload, derive each input
from the same save and set the existing captured
`settings.values.phaseDurationSec` to 64 (was 1) and
`monsterExpansionThreshold` to 1000000000 (was 100). The lower lunar
dispatch frequency and higher threshold keep both test runs alive.
Changing only the threshold reached territorial loss at 6,516 and
9,552, respectively. These variants are performance and replay
fixtures. They use the normal clock and terminal rules and do not
represent the default game balance.

```powershell
$out = 'artifacts/n03g'
New-Item -ItemType Directory -Force $out | Out-Null
$starts = [ordered]@{
    'seed-1' = 'native/reference/fixtures/seed-1/state-0.json'
    'seed-2026-late' = 'artifacts/native-reference/traces/seed-2026-late/state-3200.json'
}
$untilTerminal = @{ 'seed-1' = 4890; 'seed-2026-late' = 2476 }
@"
import json
from pathlib import Path
starts = {
    "seed-1": "$($starts['seed-1'])",
    "seed-2026-late": "$($starts['seed-2026-late'])",
}
for seed, path in starts.items():
    state = json.loads(Path(path).read_text(encoding="utf8"))
    settings = state["gameConfig"]["settings"]["values"]
    settings["phaseDurationSec"] = 64
    settings["monsterExpansionThreshold"] = 1000000000
    path = Path("$out") / f"{seed}-longevity.json"
    path.write_text(json.dumps(state, ensure_ascii=False, separators=(",", ":")), encoding="utf8")
"@ | python -
foreach ($seed in $starts.Keys) {
    foreach ($preset in 'optimized','optimized-clang') {
        $exe = "native/build/$preset/src/sim/waffle_parity.exe"
        & $exe run --from $starts[$seed] --seconds 32000 --anchors --hashes "$out/$seed-requested-$preset.tsv"
        if ($LASTEXITCODE -ne 2) { throw "Expected a terminal run from $seed on $preset" }
    }
    foreach ($preset in 'optimized','dev','optimized-clang','dev-clang') {
        $exe = "native/build/$preset/src/sim/waffle_parity.exe"
        foreach ($suffix in '','-long') {
            $case = "$seed$suffix"
            $fixture = $starts[$seed]
            $seconds = $untilTerminal[$seed]
            if ($suffix) {
                $fixture = "$out/$seed-longevity.json"
                $seconds = 32000
            }
            $dest = "$out/$case-$preset"
            $expect = @()
            if ($preset -ne 'optimized') { $expect = @('--expect', "$out/$case-optimized.tsv") }
            $snapshot = @()
            if (!$suffix -and $preset -eq 'optimized') { $snapshot = @('--snapshot', "$dest-terminal.json") }
            & $exe run --from $fixture --seconds $seconds --anchors --hashes "$dest.tsv" --report "$dest.json" @expect @snapshot
            if ($LASTEXITCODE -ne 0) { throw "Determinism check failed for $case on $preset" }
        }
    }
    foreach ($suffix in '','-long') {
        $case = "$seed$suffix"
        foreach ($pair in @(@('optimized','optimized-clang'), @('optimized','dev'), @('optimized-clang','dev-clang'))) {
            cmake -E compare_files "$out/$case-$($pair[0]).tsv" "$out/$case-$($pair[1]).tsv"
            if ($LASTEXITCODE -ne 0) { throw "Hash stream differs for $case on $($pair -join '/')" }
        }
    }
}
```

The late input regenerated by `trace.mjs` has SHA-256
`f838a38cfc48253018de948dbec84f7b44a3dbe63dbfbfd2e1e24493c1199f88`.
For each row below the hash files and corresponding JSON reports are at
`artifacts/n03g/<stem>-<preset>.tsv` and `.json`. Each hash stream
includes the initial state. The four Windows builds agree byte for byte.

| Stem | Advances | Final second | Final state digest | Stream SHA-256 |
| --- | ---: | ---: | --- | --- |
| `seed-1` | 4,890 | 4,890 | `bc067d238adbdd60` | `ef098951996dea25929c02d82b6fe51034ca08e3c3776ff3024579dd44b1ae6f` |
| `seed-2026-late` | 2,476 | 5,676 | `aa23e7b7a8d799a0` | `0717830e69c75fe65f8e0e2955b133f3c51d3135d1de58409acb578195ec6a46` |
| `seed-1-long` | 32,000 | 32,000 | `175541e792a97f0e` | `38ad36ef33f836cfca15a4e7929c6d2db5d366a073e1581a73a1b556aa7b28b5` |
| `seed-2026-late-long` | 32,000 | 35,200 | `bdf6609165c4327b` | `7ffd04d52f8a729a99815ceba42a66e55fb8f8632fd97db2b95ed9fe7a49954e` |

Each run digested finite reachable state each second and matched the
independently advanced endpoint. The two long runs each held 501
anchors. The harness verified every hash in 32 evenly spaced 64-state
anchor windows and in five adapter reload windows. The adapter exports
also matched byte for byte after reimport. Win x64 measurements on the
i9-10900K, with rate timed on the uninterrupted advance pass and
restore time covering a copy plus 63 advances across the 32 windows.
The optimized measurements come from a serial rerun of the same
commands with output prefixes `artifacts/n03g/<stem>-<preset>-measured`
and `--expect` pointed at the first MSVC optimized stream. The dev
runs overlapped build and test activity.

| Workload | Preset | Sim-s/s | Anchor restore p50 ms | p95 ms |
| --- | --- | ---: | ---: | ---: |
| `seed-1` | MSVC optimized | 51,999 | 1.471 | 2.705 |
| `seed-1` | Clang optimized | 68,157 | 1.220 | 1.987 |
| `seed-1` | MSVC dev | 1,793 | 43.253 | 58.219 |
| `seed-1` | Clang dev | 1,989 | 22.131 | 32.765 |
| `seed-2026-late` | MSVC optimized | 23,840 | 1.801 | 3.207 |
| `seed-2026-late` | Clang optimized | 30,677 | 2.597 | 4.081 |
| `seed-2026-late` | MSVC dev | 791 | 54.066 | 68.109 |
| `seed-2026-late` | Clang dev | 3,425 | 27.173 | 31.979 |
| `seed-1-long` | MSVC optimized | 328,849 | 0.406 | 0.577 |
| `seed-1-long` | Clang optimized | 401,596 | 0.367 | 0.513 |
| `seed-1-long` | MSVC dev | 12,288 | 4.499 | 6.946 |
| `seed-1-long` | Clang dev | 15,484 | 2.735 | 4.204 |
| `seed-2026-late-long` | MSVC optimized | 257,701 | 0.320 | 0.542 |
| `seed-2026-late-long` | Clang optimized | 379,927 | 0.276 | 0.390 |
| `seed-2026-late-long` | MSVC dev | 17,977 | 3.261 | 5.217 |
| `seed-2026-late-long` | Clang dev | 33,716 | 2.842 | 3.716 |

MSVC optimized long-run live history grew to approximately 0.96 MiB on
both cases. Process working set with all retained anchors reached about
352 and 409 MiB, respectively. This CLI retains every anchor to validate
restore over the whole horizon. Its memory use is separate from N04's
budgeted forecast store. The browser timegraph's independent-copy replay
contract is the corresponding invariant. The longevity timings reflect
the less frequent lunar stages in these fixtures.

The browser `npm run verify` passed documentation, architecture,
reachability, assets and build, then stopped when the temporary
`test:build-preview` server failed to start. The independently run
`npm run check:docs` and `npm run test:native-reference` passed.
`npm start` reported all default preview ports occupied. A checkout
preview started with `node scripts/local-preview.mjs --serve 5211`
served the index and build metadata successfully.

### Android arm64

The existing project-local NDK r30 (`30.0.16248370`) built
`native/build/android/src/sim/waffle_parity`. `llvm-readelf -h -l -d`
reported an AArch64 ELF64 PIE with `/system/bin/linker64`. The executable
links Android's `libm.so`, `libdl.so` and `libc.so` and includes libc++
statically. When the pinned NDK is missing, use
`powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/bootstrap-android.ps1`
to install it. The build here used the NDK extracted from the cached
archive with SHA-1 `9bf167a1985fa7d4a036186b78f702eab9179408`.

```powershell
. native/tools/env.ps1
Push-Location native
cmake --preset android
cmake --build --preset android --target waffle_parity --parallel 6
Pop-Location
$ndkBin = 'native/.tools/android-sdk/ndk/30.0.16248370/toolchains/llvm/prebuilt/windows-x86_64/bin'
& "$ndkBin/llvm-readelf.exe" -h -l -d native/build/android/src/sim/waffle_parity
```

Android execution and L4 are **unrun**. `adb devices -l` returned an
empty list. From the repository root, use the `$starts`,
`$untilTerminal` and `$out` above after generating the Windows streams
and longevity inputs. Connect an API 31+ arm64 device or emulator, and
then run the following commands. An existing SDK `adb.exe` can be used
in place of the downloaded platform-tools.

```powershell
curl.exe -fsSL -o "$out/platform-tools-windows.zip" https://dl.google.com/android/repository/platform-tools-latest-windows.zip
tar.exe -xf "$out/platform-tools-windows.zip" -C $out
$adb = "$out/platform-tools/adb.exe"
$remote = '/data/local/tmp/waffle-n03g'
& $adb devices -l
& $adb shell getprop ro.product.cpu.abi
& $adb shell mkdir -p "$remote/topology"
& $adb push native/build/android/src/sim/waffle_parity "$remote/waffle_parity"
& $adb shell chmod 755 "$remote/waffle_parity"
Get-ChildItem native/reference/topology/*.json | ForEach-Object {
    & $adb push $_.FullName "$remote/topology/"
    if ($LASTEXITCODE -ne 0) { throw "Topology push failed for $($_.Name)" }
}
foreach ($seed in $starts.Keys) {
    foreach ($suffix in '','-long') {
        $case = "$seed$suffix"
        $fixture = $starts[$seed]
        $seconds = $untilTerminal[$seed]
        if ($suffix) {
            $fixture = "$out/$seed-longevity.json"
            $seconds = 32000
        }
        & $adb push $fixture "$remote/$case.json"
        & $adb push "$out/$case-optimized.tsv" "$remote/$case-windows.tsv"
        & $adb shell "$remote/waffle_parity run --from $remote/$case.json --topology-dir $remote/topology --seconds $seconds --anchors --hashes $remote/$case.tsv --expect $remote/$case-windows.tsv --report $remote/$case-report.json"
        if ($LASTEXITCODE -ne 0) { throw "Android parity failed for $case" }
        & $adb pull "$remote/$case.tsv" "$out/$case-android.tsv"
        & $adb pull "$remote/$case-report.json" "$out/$case-android.json"
        cmake -E compare_files "$out/$case-optimized.tsv" "$out/$case-android.tsv"
        if ($LASTEXITCODE -ne 0) { throw "Android hash file differs for $case" }
    }
}
```

## N03h - v53 catch-up

Windows verification is complete on `t3/native-v53-catch-up`, started at
`5f24e617`. The browser oracle moves from `496d9971` to `2334c106`
(v1.1.78). GameState advances to v53. GameConfig v31 and runner saves v33
retain their versions. The target predates the restored-ruin Housing fix.

### Browser change inventory

| Path under `src/` | Classification and native disposition |
| --- | --- |
| `defs/gamepieces/detailed-settlement-defs.js` | Content. Anatomical Study and Heresiography gain 4 and 5 Research per Discharge. Doomsday Chronicle uses 1 Paper for 3 Research per Birth plus up to 4 from lost settlements, with no workers. All three drop Stock. Surveying, Charnel Alchemy and Monster Hunting lose incidental Research and keep their Stock recipes. Capture the definitions and run them through the existing DSL. |
| `defs/gamepieces/full-map-defs.js` | Rule. Ordinary offers can opt in through the captured Practice flag. Apply this in both ordinary shops and Life Map Stock Supply eligibility, with map-seeded cards excluded first. |
| `model/commands/simulation-commands.js` | Rule. Use tick-derived clocks, dispatch the season at its exact boundary, and pass the change to the scheduler synchronously. |
| `model/detailed-settlements/phases.js` | Rule and schema. Use dispatcher-local season change and the state constructor's schema. Preserve prelude, season, Spring baseline, then lunar ordering. |
| `model/detailed-settlements/phases/chaos.js` | Rule. Zero base short-circuits, split the power for tiny positive bases when needed, and cap primordial income at one billion before rounding. |
| `model/game-config.js` | Schema and content. Validate and compile optional Boolean `fullMapOffer` within v31. Absence from a captured definition confers no additional eligibility. |
| `model/game-model.js` | Rule plumbing. The caller's frame delta no longer enters the simulation clock. |
| `model/gamepiece-presentation.js` | View only. Readiness shows the new exact seasonal schedule. |
| `model/init.js` | Rule. Full season countdown at second zero. |
| `model/live-second-stage-scheduler.js` | Rule plumbing. Forward the season-boundary flag to settlement stages. |
| `model/mechanic-readings.js` | View only. Readout describes the existing lost-settlement bonus cap. |
| `model/rng.js` | Rule. Wrap each advancing stream and standalone seed modulo 2^32. Preserve mix operations and draw order. |
| `model/state.js` | Schema and rules. Require v53, validate unsigned advancing seeds, preserve finite run identity, initialize the countdown, and remove season scratch from save/restore. |
| `model/tests/charge-content.js` | Test only. Updated fixed tick calls. |
| `model/tests/civilization-content.js` | Test only. Chronicle now checks loss-scaled Research and zero Stock. |
| `model/tests/detailed-settlements/queries.js` | Test only. Corrected the Primordial tuning assertion's description. |
| `model/tests/detailed-settlements/vassals.js` | Test only. Explicitly passes the season-boundary flag to direct phase calls. |
| `model/tests/minimal-bronze-content.js` | Test only. Updated schema expectation. |
| `model/tests/monster-pressure.js` | Test only. Added extreme Primordial cases. |
| `model/tests/neutral-markets.js` | Test only. Removed the old forced schema. |
| `model/tests/simulation-clock-rng.js` | Test only. Added unsigned stream, long-run clock and boundary restore controls. |
| `model/tests/timegraph-performance.js` | Test only. Removed transient latch cleanup. |
| `model/tests/vassal-life-map/lifecycle.js` | Test only. Updated fixture schema. |
| `model/tests/world-state.js` | Test only. Updated fixture schema. |
| `model/timegraph/state-restorer.js` | Rule plumbing. The browser restore cache no longer clears a season latch. Native restore computes the boundary from the tick index. |

#104 only changes the browser Vassal HUD. #100 preview tooling does not
participate in native simulation. The topology generator source is identical.

### Arithmetic, ordering and replay

- At a tick index `i`, use binary64 `i / 60`, `(i % (60 * duration)) / 60`
  and `(60 * duration - i % (60 * duration)) / 60` in that order of operations
  for the three clock readings. A positive integer duration is required,
  otherwise the tick uses 8 seconds. At a full-second dispatch, AP updates
  first. With a nonempty season list and zero tick remainder, the ordinal is
  `i / (60 * duration)`, the index is ordinal modulo season count, and the
  year is one plus the floored quotient. The first summer begins at second 8.
  The season recipe sees the new season before Food resolves on that second.
- Mulberry32 adds `0x6d2b79f5` in uint32 and performs its mix in uint32 before
  dividing by 2^32. Initialize cursors from the low word of the floored input,
  or that word XORed with the stream-specific salt. Preserve every draw and the
  site, cohort, Practice, candidate and offer enumeration order. Probability
  batches still count the same word comparisons and consume the same draws.
- Primordial multiplication and split powers use the existing fdlibm path.
  Apply each multiplication in browser order and cap before five-decimal
  rounding. The accumulated Chaos balance can exceed one billion.
- Keep the adapter JSON-only and drop v52. Mid-second restore derives the next
  boundary from `simStepIndex`. Runtime display and platform layers consume
  the same read interfaces. Test stages, step, replay, New Game, both compilers,
  the serial timegraph oracle and the connected smoke.

### Captures and verification

The active v53 schema uses a `uint32` scalar in the generated browser mirror
and native stepping state. The v52 JSON schema remains an inventory referenced
by earlier WORKPLAN items. The active codec rejects v52 and out-of-range seeds.
Captured GameConfig now compiles the optional offer flag. The built-in offer
table retains the browser's inherent eligible IDs while the run's flag supplies
opt-ins. Both shop and Life Map output filtering use the captured recipes.

All 54 browser traces were captured in two batches. Then Charge and territory
were recaptured at their v53 dispatch seconds. The staged exhibits preserve
same-root Charge and incoming garrison checks at the season seam. A prepared
32-person migration covers partial and total arrival loss, capped legacy
mitigation and expiry after commitment, since the ordinary v53 replay at
that anchor has no large arrival. The late allocation test starts from the
same hash-checked second 3,200 and raises the expansion threshold only for
the allocation measurement, to keep all 1,920 advances after the 512-second
warmup. Native timegraph terminal assertions were re-pinned by the browser
replay runner to Monster Overrun at second 5,700 and territorial loss at 7,368.

From the repository root, with the tool junction in place:

```powershell
node native/schema/codegen.mjs
node native/schema/runtime-codegen.mjs
node native/src/sim/content/generate.mjs
node native/reference/export-vassal-tables.mjs
node native/reference/generate.mjs --write
node native/src/tests/vectors/generate-core-vectors.mjs
node native/reference/trace.mjs seed-1 seed-2026-late
$ids = Get-ChildItem native/reference/scenarios/*.json | ForEach-Object BaseName | Where-Object { $_ -notin 'seed-1','seed-2026-late' }
node native/reference/trace.mjs @ids
node native/reference/trace.mjs seed-42-charge seed-1-territory
node native/reference/stage-probe.mjs
& artifacts/n03h/refresh-fixtures.ps1
node native/reference/stage-probe.mjs --all
node native/reference/export-topology.mjs --check
node native/reference/export-new-game.mjs --windows
. native/tools/env.ps1
$d = 'artifacts/n03h'
foreach ($preset in 'optimized','optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure
    Pop-Location
    $exe = "native/build/$preset/src/sim/waffle_parity.exe"
    node native/reference/step-windows.mjs $exe
    & "$d/stage-pairs.ps1" $preset
    node native/reference/replay-windows.mjs $exe
    node native/reference/new-game-windows.mjs $exe
    foreach ($shape in 'opening','late') {
        & $exe timegraph --from "$d/$shape-longevity.json" --seconds 32000 --repeats 1 --samples 0 --expect "$d/$shape-serial.tsv"
    }
    & "native/build/$preset/waffle_native_game.exe" --smoke --seed 42
}
```

`refresh-fixtures.ps1` copies the files named by `git ls-files
native/reference/fixtures` from their corresponding trace, window or stage
directory under `artifacts/native-reference`. The recorded journals and
rejection inputs remain byte-identical. The state JSON, hash rows and replay
checkpoints come directly from the browser. The native digest fixtures were
written by `waffle_parity run --from native/reference/fixtures/seed-1/state-0.json
--seconds 256|2048 --hashes <output.tsv>`, then checked in both presets.
The 256-second vector also matched all 257 browser checkpoints in three
replay modes. The 2,049 digest rows match between compilers and the first
1,601 browser checkpoints match in three replay modes. Topology checked
byte-identical across all five fixture seeds.

For the longevity inputs, `node artifacts/n03h/prepare-longevity.mjs` takes
the seed-1 opening and seed-2026 second-3,200 anchors and sets
`phaseDurationSec=64` and `monsterExpansionThreshold=1000000000`. For each
shape the optimized MSVC serial oracle was captured with
`waffle_parity run --from <shape>-longevity.json --seconds 32000 --hashes
<shape>-long-states.tsv --timegraph-hashes <shape>-serial.tsv`.
Both presets matched 32,001 summaries and 501 anchors on each shape.

Each preset passed 45/45 CTests, 30 unmasked step windows with 153 comparisons,
all 823 pairs across 18 stages, 242 checkpoints from 33 replay journals in
three replay modes, 55 rejections, 5 exact New Game starts and 92 comparisons
in 10 native-start windows. The seed-42 connected smoke completed five actions
and exercised scrubbing and live return in each preset. Eleven additional
browser stage pairs matched on each compiler for saturated and split-power
Primordial, and Chronicle's zero-Stock Research, Paper cost and loss cap.
`npm run verify` passed.

### Pipeline timing

The pass-three runner measured optimized MSVC on the i9-10900K, logical CPU
15, with execution-speed throttling disabled. `python artifacts/n03h/time.py`
ran five alternating before/after pairs per window. Each invocation of
`waffle_parity step --time --report` checked the matching browser window
with zero masks, then timed 256 resets, making 9,984 opening advances or
2,816 late advances. Pipeline medians use the unobserved pass.

| Window | v52 µs/sim-s | v53 µs/sim-s | Change |
| --- | ---: | ---: | ---: |
| Seed 1 opening, seconds 1–39 | 15.762 | 15.724 | −0.24% |
| Seed 2026 late anchor, seconds 3,201–3,211 | 20.707 | 18.072 | −12.73% |

The separate observed pass put clock cost at 0.131 → 0.096 µs/sim-s
opening and 0.151 → 0.106 late. Late seasonal work fell from 1.580
to 0.380 because the corrected calendar had already dispatched Spring
at the anchor and only Summer was inside this window. Food fell from
4.564 to 3.561. Late Death, phase drain, Migration Practices and Faith
rose by 0.340, 0.520, 0.118 and 0.019 µs/sim-s respectively. The two
browser baselines generate different late populations and event queues,
so those deltas measure the behavior change and its resulting workload
together. They do not isolate the cost of individual rule operations.
Raw observations and medians are in `artifacts/n03h/`.

No new browser defects were reproduced. The existing restored-ruin
Housing issue is outside this baseline. No intentional divergence was
introduced or proposed. The implementation is ready for supervisor review.

## N03i - PR #108 catch-up

Branch `t3/native-catch-up-108` starts at `f781c456` and merges browser
`9123ed72` (v1.1.79). GameState v53, GameConfig v31 and runner saves v33
remain the same. The browser fix is confined to the Moon report and its
writers. Neither runtime changes the RNG, clock or gameplay layer boundaries.

Campaign inserts the empty report row after marking the ruin detailed and
before transferring control. The native report keeps an ordered range of
entries keyed by region ID. It appends a missing row using the active Moon's
bank and keeps the earlier rows in order. Birth, Food, Housing, Faith,
Migration and Death all use that keyed lookup. The next Birth carries the
previous row forward and builds the new report in detailed-site order.

`action-campaign-nest-mid-moon` reuses the seed-1 nest exhibit and confirms
the Campaign at second 2, after Food. It captures every second through 9,
including Housing at 3 and the rollover at 7. The second-6 journal remains
available as a separate boundary case.

Verification from the repository root, using the shared toolchain junction:

```powershell
git diff --exit-code 9123ed72 -- src/
node --test src/model/tests/detailed-settlements/campaign-ruin.js
node native/reference/trace.mjs
node native/reference/stage-probe.mjs --all
node native/reference/stage-probe.mjs action-campaign-nest-mid-moon 3 7
node artifacts/n03i/capture-missing-row.mjs
node native/reference/export-new-game.mjs --windows
node native/reference/generate.mjs --write
node native/reference/verify.mjs
. native/tools/env.ps1
foreach ($preset in 'optimized','optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset --parallel 6
    ctest --preset $preset --output-on-failure
    Pop-Location
    $exe = "native/build/$preset/src/sim/waffle_parity.exe"
    node native/reference/step-windows.mjs $exe
    $stages = 'advance_clock','prelude','seasonal_practices','spring_death_baseline',
        'birth','food','after_meals_practices','garrison_upkeep','housing','faith',
        'migration_practices','migration','death','death_practices','control_and_spatial_pressure',
        'phase_events_and_drain','vassal_check','final_flush'
    foreach ($stage in $stages) { node native/reference/stage-pairs.mjs $exe $stage }
    node native/reference/replay-windows.mjs $exe
    node native/reference/new-game-windows.mjs $exe
}
```

`artifacts/n03i/run-parity.ps1` logs these comparisons. It also runs Housing
against a browser capture with the row removed and compares the raw Moon
report key order at seconds 2 and 7.

The browser produced 55 traces and the older opening corpus verifier passed.
Regenerating that corpus advanced its manifest pin only. Its nine state hashes
and all 17 checked-in step, stage and replay fixtures matched the fresh browser
captures. Windows CRLF checkout conversion affects the byte-for-byte
`trace.mjs --check` comparison for the action-boundaries fixture. The Git
blobs match the regenerated captures after normalizing the copied rejection
input's line endings.

MSVC and clang each passed 45 CTests, 30 step windows with 153 unmasked
comparisons, 835 pairs across all 18 stages, and 34 replay journals with 252
checkpoints in three replay modes and 55 rejection checks. Both passed five
exact New Game starts and 92 comparisons across ten New Game windows. Housing
matched with the row deliberately removed. Both executables exported identical
snapshots and running hashes through seconds 2 and 7, and the report keys
matched browser order. The browser Campaign, detailed-settlement and
detailed-replay tests also passed.

`npm run verify` hit the local HTTP deadline in the browser preview fixture.
The standalone `npm run test:build-preview` passed on retry, as did
`npm run test:graphics-options`. `npm test` reached the end of save recovery
before C: filled. After moving generated output to D:, all remaining browser
test groups passed in individual runs. The detailed-settlement and
detailed-replay groups had already passed separately. `npm start` served the
pinned browser source at the checkout's LAN preview. Logs are under
`artifacts/n03i/`.

## N04 - Connected playable slice (pending N02 and N03)

This includes the native forecast/timegraph: worker threads, anchors, restore,
summaries and cancellation, measured against the browser handoff evidence.

Connect regional map -> settlement -> inspect/change a Practice -> forecast ->
scrub. Include enough representative world/simulation load to avoid a misleading
single-card benchmark. Keep expensive forecasting separate from responsive
input/presentation, with explicit ownership and cancellation of obsolete work.
Measure reconstruction, summaries and rendering independently.

Done when the slice preserves replay and the opening-forecast contract, supports
save/load and offline launch, and meets the recorded responsiveness budgets on
Windows and Pixel 6 during sustained forecasting. Report raw workload, horizon,
build/profile, device/OS, warmup and repeated-run results. Record failures rather
than changing gameplay or silently reducing the workload to pass.

### N04a - Headless forecast core (Windows verified, allocator budget open)

Implementation on `t3/native-timegraph-core` from `e1abfab6`. The
[design note](docs/timegraph-core.md) landed first in `a2968d10`.
`waffle_timegraph` owns one simulation worker, dense typed rows, 64-second
anchors, prioritized asynchronous restore, edit generations and cancellation.
Its read API copies immutable publication data. A retained generation keeps
only the caller's previously revealed prefix. The controller will own reveal,
New Game's wait for the complete opening projection, and live action commits.

**Verification.** Run from the repository root in PowerShell.

```powershell
. native/tools/env.ps1
Push-Location native
foreach ($preset in 'optimized','optimized-clang') {
    cmake --preset $preset
    cmake --build --preset $preset --parallel 6
    ctest --preset $preset --output-on-failure
}
Pop-Location
node native/reference/trace.mjs
foreach ($preset in 'optimized','optimized-clang') {
    $exe = "native/build/$preset/src/sim/waffle_parity.exe"
    node native/reference/step-windows.mjs $exe
    node native/reference/replay-windows.mjs $exe
}
```

Both presets passed **42/42 CTests**, including all 38 existing tests and the
zero steady-state sim allocation gate. Step verification passed 30 windows
and 153 comparisons with zero masks. Replay matched 58 browser checkpoints
in three modes across 7 journals and 18 action kinds. The new tests check
summary and anchor hashes against single-threaded `waffle_parity run`,
random restores during active forecasts, an already-applied action boundary,
independent copies, stale cancellation, retained coverage, storage pressure,
and both Monster Overrun and territorial loss terminals. Both Windows workers
also matched 32,001 summary hashes and 501 anchors against the MSVC serial
seed-1 longevity run. The separate seed-42 Shops journal matched 193 rows
and four anchors on both builds. Logs and streams are in `artifacts/n04a/`.

To reproduce the long hash check, derive `artifacts/n04a/seed-1-longevity.json`
from the seed-1 input below using the two N03g setting changes. Run
`waffle_parity run` with that file on MSVC, then verify the stream on both
presets.

```powershell
$inputState = 'artifacts/n04a/seed-1-longevity.json'
$oracle = 'artifacts/n04a/long-hash.tsv'
$msvc = 'native/build/optimized/src/sim/waffle_parity.exe'
& $msvc run --from $inputState --seconds 32000 --hashes artifacts/n04a/long-hash-states.tsv --timegraph-hashes $oracle
foreach ($preset in 'optimized','optimized-clang') {
    $exe = "native/build/$preset/src/sim/waffle_parity.exe"
    & $exe timegraph --from $inputState --seconds 32000 --repeats 1 --samples 0 --expect $oracle
}
```

**Desktop bench.** Windows x64 on i9-10900K. Each CLI invocation warms up for
512 advances, then runs three repeated forecasts and three separate loaded
restore passes. Throughput includes worker submission, summaries, anchors
and final publication. It excludes fixture parsing and digest validation.
Restores measure request-to-independent-state latency for up to 256 random
published targets per pass, sampled as coverage advances. The table uses
median wall time and median of the per-pass percentiles. Ordinary runs both
stop at Monster Overrun. The N03g longevity variants use `phaseDurationSec=64`
and `monsterExpansionThreshold=1000000000` to suppress expansion.

| Fixture | Preset | Seconds | Wall ms | Sim-s/s | µs/row | Restore p50 / p95 / p99 ms | Charged / process private MiB |
| --- | --- | --- | ---: | ---: | ---: | --- | --- |
| Seed 1 ordinary | MSVC | 0–4,890 | 118.962 | 41,106 | 24.32 | 0.665 / 1.284 / 1.392 | 51.89 / 97.56 |
| Seed 2026 late ordinary | MSVC | 3,200–5,676 | 71.313 | 34,720 | 28.79 | 0.721 / 1.338 / 1.448 | 39.34 / 62.88 |
| Seed 1 longevity | MSVC | 0–32,000 | 294.635 | 108,609 | 9.21 | 0.232 / 0.333 / 0.384 | 164.42 / 231.87 |
| Seed 2026 late longevity | MSVC | 3,200–35,200 | 304.175 | 105,202 | 9.51 | 0.253 / 0.350 / 0.401 | 179.45 / 252.10 |
| Seed 1 ordinary | Clang | 0–4,890 | 94.900 | 51,528 | 19.40 | 0.543 / 1.067 / 1.231 | 51.89 / 96.94 |
| Seed 2026 late ordinary | Clang | 3,200–5,676 | 57.480 | 43,076 | 23.21 | 0.628 / 1.114 / 1.206 | 39.34 / 63.29 |
| Seed 1 longevity | Clang | 0–32,000 | 225.573 | 141,861 | 7.05 | 0.197 / 0.268 / 0.308 | 164.42 / 232.23 |
| Seed 2026 late longevity | Clang | 3,200–35,200 | 235.768 | 135,727 | 7.37 | 0.217 / 0.302 / 0.347 | 179.45 / 252.01 |

These desktop medians meet the about 31 µs/published-second goal. A pass
overlapping other native builds was substantially slower, with approximately
94% total CPU load. **Pixel 6 is unmeasured.** Its restore targets under
forecast load are p95 ≤4 ms and p99 ≤8 ms. Desktop headless timings leave
input-to-visible latency for the connected slice to measure.

```powershell
$opening = 'native/reference/fixtures/seed-1/state-0.json'
$late = 'artifacts/native-reference/traces/seed-2026-late/state-3200.json'
foreach ($preset in 'optimized','optimized-clang') {
    $exe = "native/build/$preset/src/sim/waffle_parity.exe"
    & $exe timegraph --from $opening --seconds 32000 --repeats 3 --samples 256 --report "artifacts/n04a/seed-1-$preset.json"
    & $exe timegraph --from $late --seconds 32000 --repeats 3 --samples 256 --report "artifacts/n04a/seed-2026-late-$preset.json"
    & $exe timegraph --from $opening --seconds 32000 --repeats 3 --samples 256 --longevity --report "artifacts/n04a/seed-1-long-$preset.json"
    & $exe timegraph --from $late --seconds 32000 --repeats 3 --samples 256 --longevity --report "artifacts/n04a/seed-2026-late-long-$preset.json"
}
```

**Allocation and remaining budget work.** The 20-region row is 2,728 B.
Each full longevity run uses 83.28 MiB of summary pages and 501 anchors,
which charge 57.14 MiB on seed 1 and 72.17 MiB on seed 2026 late. Ordinary
row writes allocate nothing. A new page and a value anchor allocate every
64 seconds. Their storage is required to retain the row series and bound
scrub to 63 replay steps. A restore allocates its result channel and an
independent mutable state. The sim pipeline allocation gate is unchanged.

The ledger stops at 256 MiB across both generations and budgets 24 MiB for
working state, immutable content and shared simulation allocations. In a
two-generation seed-1 longevity probe, the prior generation kept all
32,001 rows, the successor stopped at second 20,863, and the store charged
255.94 MiB. Windows private process memory reached 382 MiB in that probe
(`artifacts/n04a/two-generations.log`). The cap is verified for accounted
forecast storage. Shared history/slab capacity and process allocator
overhead are outside exact accounting. The two-generation probe exceeded
256 MiB in private process memory. Expose retained arena byte counts and attribute them across
generations before relying on the budget for a device. Check uninterrupted
editing with repeated retention and restore on a physical Pixel 6.

**Cross-runtime handoff.** The native worker uses the browser's dense summary,
terminal boundary, previous reveal and isolated restore contracts. Four
representative snapshot rows matched the browser selectors directly
(`artifacts/n04a/browser-summary.mjs`).
The packed anchors and memory findings are specific to the native runtime.
Leave browser stride and reveal tuning to its measured workloads.
`npm run check:docs` passed. The supplemental browser `npm run verify`
passed docs and architecture, then stopped at source reachability because
this worktree lacks the `esbuild` dependency.

### N04b - Forecast memory accounting and Android benchmark harness

Windows verified on `optimized` and `optimized-clang`. Android arm64
build verified. Device execution is unrun.

The forecast ledger now charges an arena once across the current and
retained generations. Arena counters include live blocks, recycled blocks,
untouched slab capacity, slab headers and direct upstream allocations.
Anchors charge the runtime tables and history cursors they own. Shared
history pages are charged through the arenas. The worker and one restore
reserve runtime-table high-water capacity measured at submission and
anchor capture. The worker reserve includes its summary row. Journal
accounting includes the journal and generation bookkeeping.

Publication checks the remaining budget before each speculative step and
before publishing its row. A slab reservation that does not fit ends the
forecast at the last complete second. The previously revealed prefix,
dense rows, 64-second stride and stale-result rejection are preserved.
Restores can grow the arena to complete an independent scrub state. The
ledger continues to charge those slabs and reuse their recycled blocks.

**Memory breakdown.** Windows x64, i9-10900K, fresh process per fixture.
Sample private bytes after fixture admission and again at each completed
forecast boundary. The pressure probe retains all 32,001 rows of the
first seed-1 longevity generation before submitting its successor.
Measurements are MiB except the journal column. Arena live and recycled
bytes are subsets of arena retained. The residual estimates allocator
overhead and unmetered work by subtracting summary, anchor, incremental
arena and journal bytes from private growth. It also includes changes in
heap slack after parsing the input state. The restored state's owned
buffers were measured separately after the forecast snapshots.

| MSVC sample | End sec | Summary | Anchor tables | Arena live | Recycled | Arena retained | Journal KiB | Worker / restore reserve | Measured restore | Heap and scratch residual |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- | ---: | ---: |
| N04a ledger, seed-1 longevity | 32,000 | 83.28 | 57.14 | 80.71 | 0.06 | 81.24 | 0.18 | 24.00 combined | 0.37 | 3.61 |
| N04a ledger, both generations | 20,863 | 137.58 | 94.36 | 133.32 | 0.06 | 137.90 | 0.36 | 24.00 combined | 0.41 | 5.88 |
| Seed 1 ordinary | 4,890 | 12.83 | 15.07 | 57.75 | 0.06 | 62.23 | 0.23 | 0.59 / 0.59 | 0.45 | 2.11 |
| Seed 2026 late ordinary | 5,676 | 6.50 | 8.84 | 38.02 | 0.11 | 40.10 | 0.23 | 0.67 / 0.66 | 0.53 | 0.77 |
| Seed 1 longevity | 32,000 | 83.28 | 57.14 | 80.72 | 0.06 | 81.24 | 0.23 | 0.52 / 0.51 | 0.41 | 3.46 |
| Seed 2026 late longevity | 35,200 | 83.28 | 72.17 | 81.21 | 0.07 | 84.68 | 0.23 | 0.64 / 0.64 | 0.49 | 3.89 |
| Pressure, both generations | 4,415 | 94.77 | 65.08 | 91.94 | 0.06 | 95.01 | 0.47 | 0.52 / 0.51 | 0.40 | 4.89 |

The instrumented N04a baseline charged 164.42 MiB against 224.75 MiB of
private growth for one longevity generation. The successor pushed that
to 255.94 MiB charged against 375.20 MiB of private growth, or 380.70 MiB
of total process private memory. The new ledger's signed error is
`100 * (charged / (private after - private before) - 1)`. All five
samples on each compiler are within ±10%. Charged and private growth
figures below are MiB.

| Fixture | MSVC charged / growth | Error | Clang charged / growth | Error |
| --- | ---: | ---: | ---: | ---: |
| Seed 1 ordinary | 91.30 / 91.71 | −0.45% | 91.36 / 90.67 | +0.76% |
| Seed 2026 late ordinary | 56.77 / 53.21 | +6.69% | 57.04 / 53.41 | +6.80% |
| Seed 1 longevity | 222.69 / 224.60 | −0.85% | 222.88 / 224.42 | −0.69% |
| Seed 2026 late longevity | 241.41 / 241.01 | +0.17% | 241.72 / 239.86 | +0.78% |
| Pressure, both generations | 255.89 / 259.24 | −1.29% | 255.81 / 257.89 | −0.81% |

The Clang successor stopped at second 4,351. Different reserved capacities
can change the final admitted boundary. Both compilers restored the same
canonical states for the shared coverage. The standalone seed-1 longevity
scrub to second 31,999 opened 4.50 MiB of additional arena capacity on
both builds. The measured pressure-tail scrubs reused existing capacity.
The 256 MiB cap governs forecast admission. Process heap overhead and
later scrub allocation can take committed memory above the admission cap.

**Verification and reproduction.** From the repository root in PowerShell.
Logs and raw reports are in `artifacts/n04b/`.

```powershell
New-Item -ItemType Directory -Force artifacts/n04b | Out-Null
. native/tools/env.ps1
Push-Location native
foreach ($preset in 'optimized','optimized-clang') {
    cmake --preset $preset
    cmake --build --preset $preset --parallel 5
    ctest --preset $preset --output-on-failure
}
Pop-Location
node native/reference/trace.mjs
$opening = 'native/reference/fixtures/seed-1/state-0.json'
$late = 'artifacts/native-reference/traces/seed-2026-late/state-3200.json'
foreach ($preset in 'optimized','optimized-clang') {
    $exe = "native/build/$preset/src/sim/waffle_parity.exe"
    node native/reference/step-windows.mjs $exe
    node native/reference/replay-windows.mjs $exe
    & $exe timegraph --from $opening --memory-profile --report "artifacts/n04b/memory-$preset-seed-1.json"
    & $exe timegraph --from $late --memory-profile --report "artifacts/n04b/memory-$preset-seed-2026-late.json"
    & $exe timegraph --from $opening --longevity --memory-profile --report "artifacts/n04b/memory-$preset-seed-1-long.json"
    & $exe timegraph --from $late --longevity --memory-profile --report "artifacts/n04b/memory-$preset-seed-2026-late-long.json"
    & $exe timegraph --from $opening --longevity --retain-previous --report "artifacts/n04b/memory-$preset-pressure.json"
}
```

Both presets passed 42/42 CTests, including the allocation gate, small and
256 MiB pressure cases, cancellation, anchor digest comparison and
independent restores. Both passed 30 step windows and 153 comparisons with
zero masks. Both replay checks matched 58 browser checkpoints in three
modes across seven journals and 18 action kinds. Both workers also matched
32,001 summary hashes and 501 anchor hashes from the MSVC serial longevity
run using the N04a long-hash command with output under `artifacts/n04b/`.
The supplemental browser `npm run verify` passed documentation and
architecture checks, then stopped at source reachability because this
worktree lacks `esbuild`.

**Throughput.** The matched Windows comparison used the N04a benchmark
arguments above and five alternating baseline/candidate pairs per fixture
on logical CPU 15. Each invocation ran three timed forecasts and separate
loaded restore passes. MSVC used the unmodified `4ff792a0` executable.
Clang used the N04a `6cd2f9d6` executable, which has the same native source.
Median rates below are sim-seconds per wall second, with 15 forecasts per
cell. The largest median decrease was 0.96%. Per-run reports are under
`artifacts/n04b/timing-final-*.json`. The captured comparison script runs
from the repository root using
`& artifacts/n04b/run-desktop.ps1 -Stem '-final'`.

| Fixture | MSVC baseline → new | Change | Clang baseline → new | Change |
| --- | ---: | ---: | ---: | ---: |
| Seed 1 ordinary | 40,013 → 39,806 | −0.52% | 50,597 → 50,440 | −0.31% |
| Seed 2026 late ordinary | 33,990 → 34,289 | +0.88% | 42,371 → 42,287 | −0.20% |
| Seed 1 longevity | 102,993 → 104,454 | +1.42% | 137,998 → 136,667 | −0.96% |
| Seed 2026 late longevity | 101,434 → 100,765 | −0.66% | 131,543 → 130,401 | −0.87% |

Loaded restore p95 medians were 0.255–1.305 ms across the candidate
fixtures. MSVC late longevity p99 moved from 0.381 to 0.436 ms. Both
pressure tests preserved the 63-step restore bound.

**Android arm64.** The NDK r30 API 31 build includes `waffle_parity
timegraph`. The harness pushes the two input states and topology, runs
the 2,048-second checked-in cross-compiler hash oracle, then benchmarks
the four N04a variants with 3 repeats and 256 restore samples. It selects
the highest-capacity allowed CPU using `taskset`, falls back to maximum
frequency when capacity is unavailable, and records the actual choice.
The output folder includes the pulled hash stream, cross-compiler JSON,
four benchmark JSON reports and `device.json`. An empty adb device list
leaves the session unrun.

```powershell
. native/tools/env.ps1
Push-Location native
cmake --preset android
cmake --build --preset android --target waffle_parity --parallel 5
Pop-Location
$ndkBin = 'native/.tools/android-sdk/ndk/30.0.16248370/toolchains/llvm/prebuilt/windows-x86_64/bin'
& "$ndkBin/llvm-readelf.exe" -h -l -d native/build/android/src/sim/waffle_parity
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/benchmark-android-timegraph.ps1
```

The executable is an AArch64 ELF64 PIE with `/system/bin/linker64`,
dynamically linked to `libm.so`, `libdl.so` and `libc.so`. The script
accepts `-Adb <path-to-adb.exe>` and `-Serial <online-device-id>`. It
generates the late fixture if needed. With the downloaded platform-tools,
the extra check was
`& native/tools/benchmark-android-timegraph.ps1 -Adb artifacts/n04b/platform-tools/adb.exe`.
`adb devices -l` showed no devices. L4 agreement on Android, phone timings
and input-to-visible scrub latency remain unmeasured.

**Cross-runtime handoff.** Native retained-byte accounting treats storage
shared between a forecast, its anchors and a prior generation as one
allocation. The browser's independent restore and dense-row behavior
remain the shared contract. Browser heap accounting needs its own
generation-retention measurement because the slab ownership and Windows
private-byte results are native-specific.

### N04c - Forecast memory reduction (complete, Windows x64)

Two full 32,000-second generations fit under 256 MiB on both fixtures and compilers. The largest single generation charged 117.50 MiB. The largest retained pair charged 228.42 MiB, including the shared arena and the worker and restore reserves. The pressure harness retains every earlier row and anchor and submits a successor from the same fixture. Seed 1 advances from 0 to 32,000 twice. The late seed advances from 3,200 to 35,200 twice. The small-cap test still forces a partial generation and checks scrubbing of both prefixes.

**Measured levers.** Branch `t3/native-timegraph-compact`, baseline `99934fca`.

| MSVC longevity | Seed 1 saved | Seed 2026 late saved | Change |
| --- | ---: | ---: | --- |
| Summary pages, `e6cd584e` | 72.03 MiB | 72.20 MiB | Within a page, each region reuses its preceding record if all 128 bytes match. Every second still has its own header and direct per-region indices. |
| Retained history, `63ae1901` | 48.02 MiB | 51.90 MiB | Each immutable Practice trace record stores its present fields and retains a payload object only when it has variable data. |
| Anchor tables | 0.00 MiB | 0.00 MiB | Existing column sharing and restore code suffice at the original 64-second stride. |
| **Total charged reduction** | **120.05 MiB** | **124.10 MiB** | Differences use unrounded bytes. |

The per-region values occupied 2,560 of the 2,728 bytes in each typed row. A diagnostic comparison with the preceding second within each page found 11,167 changed region records on seed 1 and 9,387 on the late seed in 630,000 comparisons each. Exact bit comparisons distinguish signed zero. Page growth is admitted and charged before publication. `readSummaries` copies independent dense rows, including across page boundaries.

At 501 anchors the baseline arena held 17,602 and 17,911 live 4 KiB Practice trace chunks (68.76 and 69.96 MiB). Trace cursor pages occupied about 9.34 and 9.39 MiB. The 112-byte directory allocation class occupied another 1.22 MiB on each. The remaining live allocation classes totalled about 1.40 and 0.63 MiB. The retained-minus-live difference was 0.52 and 3.47 MiB. Most of the cost was live records pinned by snapshots. Three frequently emitted receipt shapes each occurred at least 28,000 times on seed 1, with only 5–9 optional keys present. The new schema-generated field walk preserves absent, null, false and present values, exact floating-point representations and payload ranges. Packed records grow from the front of a chunk and payload allocations grow from the back. The worker retains exclusive write access to unused space. Snapshot handles keep the existing atomic reference counts and arena mutex.

A separate diagnostic compared 128-byte pieces of equal-length private columns at consecutive anchors. On seed 1, 34.89 of 37.57 MiB matched byte-for-byte (92.9%). On seed 2026 late, 47.22 of 49.86 MiB matched (94.7%). Site and meal rows were the largest contributors. These comparisons include padding, so they are a diagnostic lower bound on unchanged data in the compared columns. They do not participate in admission. A new anchor codec would add work on the scrub path after both memory targets have already been met.

**N04b memory breakdown.** Fresh process per case on the Windows x64 i9-10900K. Before and after use the same five workloads. MiB except the journal column (KiB). Arena live and recycled are subsets of retained. Residual is private growth minus summary, anchors, journal and incremental arena retention. The pressure rows end at different seconds because the new successor completes.

| MSVC workload | End sec | Summary | Anchor tables | Arena live | Recycled | Retained | Journal KiB | Worker / restore reserve | Measured restore | Heap and scratch residual |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Seed 1 ordinary before | 4,890 | 12.83 | 15.07 | 57.75 | 0.06 | 62.23 | 0.23 | 0.59 / 0.59 | 0.45 | 2.00 |
| Seed 1 ordinary after | 4,890 | 3.89 | 15.07 | 21.58 | 0.06 | 22.27 | 0.23 | 0.59 / 0.59 | 0.45 | 1.39 |
| Late ordinary before | 5,676 | 6.50 | 8.84 | 38.02 | 0.11 | 40.10 | 0.23 | 0.67 / 0.66 | 0.53 | 1.66 |
| Late ordinary after | 5,676 | 2.06 | 8.84 | 12.88 | 0.10 | 16.10 | 0.23 | 0.67 / 0.66 | 0.53 | 0.75 |
| Seed 1 longevity before | 32,000 | 83.28 | 57.14 | 80.72 | 0.06 | 81.24 | 0.23 | 0.52 / 0.51 | 0.41 | 3.62 |
| Seed 1 longevity after | 32,000 | 11.25 | 57.14 | 29.16 | 0.07 | 33.23 | 0.23 | 0.52 / 0.51 | 0.41 | 4.49 |
| Late longevity before | 35,200 | 83.28 | 72.17 | 81.21 | 0.07 | 84.68 | 0.23 | 0.64 / 0.64 | 0.49 | 3.85 |
| Late longevity after | 35,200 | 11.08 | 72.17 | 29.11 | 0.06 | 32.78 | 0.23 | 0.64 / 0.64 | 0.49 | 4.35 |
| Seed 1 retained pair before | 4,415 | 94.77 | 65.08 | 91.94 | 0.06 | 95.01 | 0.47 | 0.52 / 0.51 | 0.40 | 4.80 |
| Seed 1 retained pair after | 32,000 | 22.50 | 114.27 | 58.32 | 0.07 | 61.93 | 0.47 | 0.52 / 0.51 | 0.41 | 7.90 |

The ledger error is `100 × (charged / private growth − 1)`. Each cell gives charged MiB / process private growth MiB (signed error). Private growth is sampled after admission and before the profiling scrub.

| Workload | MSVC before | MSVC after | Clang before | Clang after |
| --- | ---: | ---: | ---: | ---: |
| Seed 1 ordinary | 91.30 / 91.60 (-0.32%) | 42.41 / 42.09 (+0.74%) | 91.36 / 90.49 (+0.96%) | 42.47 / 41.62 (+2.02%) |
| Late ordinary | 56.77 / 54.09 (+4.95%) | 28.33 / 26.00 (+8.98%) | 57.04 / 53.10 (+7.42%) | 28.60 / 26.39 (+8.36%) |
| Seed 1 longevity | 222.69 / 224.77 (-0.92%) | 102.64 / 105.59 (-2.79%) | 222.88 / 224.70 (-0.81%) | 102.83 / 105.00 (-2.06%) |
| Late longevity | 241.41 / 240.97 (+0.18%) | 117.32 / 118.62 (-1.10%) | 241.72 / 239.83 (+0.79%) | 117.50 / 116.27 (+1.05%) |
| Seed 1 retained pair | 255.89 / 259.15 (-1.26%) | 199.74 / 206.09 (-3.08%) | 255.81 / 257.61 (-0.70%) | 199.93 / 205.13 (-2.54%) |

The separate late retained-pair probe charged 228.11 MiB on MSVC and 228.42 MiB on Clang. For seed 1 the full pair charged 199.74 and 199.93 MiB respectively. Both standalone seed-1 tail scrubs grew the arena by a further 0.50 MiB. The tail scrubs of the retained seed-1 pair reused existing capacity.

**Throughput and loaded restore.** Baseline and candidate ran in alternating order on logical CPU 15. Each fixture/compiler cell contains five matched pairs of processes, three timed forecasts and up to 256 individual restores per loaded pass. The table uses median throughput and median of the 15 per-pass tails. Signed changes use unrounded observations. The quiet confirmation followed completion of build and parity work. Raw reports from both series are in `artifacts/n04c/timing-{final,quiet}-*.json`.

| Workload | Preset | Sim-s/s before / after (change) | Restore p95 ms before / after (change) | Restore p99 ms before / after (change) |
| --- | --- | ---: | ---: | ---: |
| Seed 1 ordinary | MSVC | 42,045 / 43,888 (+4.38%) | 1.240 / 1.213 (-2.21%) | 1.359 / 1.344 (-1.15%) |
| Seed 1 ordinary | Clang | 51,867 / 54,694 (+5.45%) | 1.013 / 0.995 (-1.80%) | 1.115 / 1.117 (+0.12%) |
| Late ordinary | MSVC | 35,767 / 37,388 (+4.53%) | 1.274 / 1.250 (-1.87%) | 1.394 / 1.360 (-2.45%) |
| Late ordinary | Clang | 44,054 / 46,414 (+5.36%) | 1.034 / 1.047 (+1.33%) | 1.153 / 1.151 (-0.14%) |
| Seed 1 longevity | MSVC | 109,605 / 119,954 (+9.44%) | 0.284 / 0.276 (-2.92%) | 0.337 / 0.323 (-4.10%) |
| Seed 1 longevity | Clang | 139,797 / 158,486 (+13.37%) | 0.247 / 0.242 (-2.26%) | 0.303 / 0.282 (-7.05%) |
| Late longevity | MSVC | 105,420 / 115,251 (+9.33%) | 0.305 / 0.300 (-1.87%) | 0.359 / 0.365 (+1.61%) |
| Late longevity | Clang | 134,400 / 152,034 (+13.12%) | 0.269 / 0.260 (-3.49%) | 0.318 / 0.319 (+0.41%) |

**Verification and reproduction.** Both presets passed 42/42 CTests. The warmed pipeline recorded zero allocations across 3,200 opening and 1,920 late seconds on each compiler. Browser step parity passed 30 windows with 153 comparisons and zero masks. All 33 journals matched 242 browser checkpoints in three replay modes and 55 rejected actions. On each compiler, each longevity fixture matched all 32,001 published summary hashes and all 501 restored anchor hashes from the pre-change MSVC serial oracle. All ten N04b ledger comparisons were within ±10%. No gameplay, RNG, serialized schema or action ordering changed.

From the repo root in PowerShell, with both optimized baseline executables from `99934fca` saved under `artifacts/n04c/base-<preset>.exe`:

```powershell
$d = 'artifacts/n04c'
New-Item -ItemType Directory -Force $d | Out-Null
. native/tools/env.ps1
Push-Location native
foreach ($preset in 'optimized','optimized-clang') {
    cmake --preset $preset
    cmake --build --preset $preset --parallel 5
    ctest --preset $preset --output-on-failure
    ctest --preset $preset -V -R pipeline_steady_state_allocations
}
Pop-Location
node native/reference/trace.mjs
$opening = 'native/reference/fixtures/seed-1/state-0.json'
Copy-Item artifacts/native-reference/traces/seed-2026-late/state-3200.json "$d/late.json" -Force
foreach ($id in 'seed-1','late') {
    $inputState = if ($id -eq 'seed-1') { $opening } else { "$d/late.json" }
    node -e "const fs=require('fs'),s=JSON.parse(fs.readFileSync(process.argv[1])); Object.assign(s.gameConfig.settings.values,{phaseDurationSec:64,monsterExpansionThreshold:1000000000}); fs.writeFileSync(process.argv[2],JSON.stringify(s))" $inputState "$d/$id-longevity.json"
    $stem = if ($id -eq 'seed-1') { 'long' } else { 'late' }
    & "$d/base-optimized.exe" run --from "$d/$id-longevity.json" --seconds 32000 --hashes "$d/$stem-states.tsv" --timegraph-hashes "$d/$stem-hash.tsv"
}
foreach ($preset in 'optimized','optimized-clang') {
    $exe = "native/build/$preset/src/sim/waffle_parity.exe"
    node native/reference/step-windows.mjs $exe
    node native/reference/replay-windows.mjs $exe
    foreach ($id in 'seed-1','late') {
        $stem = if ($id -eq 'seed-1') { 'long' } else { 'late' }
        & $exe timegraph --from "$d/$id-longevity.json" --seconds 32000 --repeats 1 --samples 0 --expect "$d/$stem-hash.tsv"
    }
    & $exe timegraph --from "$d/late.json" --longevity --retain-previous --report "$d/late-pressure-$preset.json"
    foreach ($case in 'seed-1','seed-2026-late','seed-1-long','seed-2026-late-long','pressure') {
        $inputState = if ($case -like 'seed-2026*') { "$d/late.json" } else { $opening }
        $flags = @('--memory-profile')
        if ($case -like '*-long' -or $case -eq 'pressure') { $flags += '--longevity' }
        if ($case -eq 'pressure') { $flags += '--retain-previous' }
        & "$d/base-$preset.exe" timegraph --from $inputState @flags --report "$d/before-$preset-$case.json"
        & $exe timegraph --from $inputState @flags --report "$d/memory-$preset-$case.json"
    }
}
# Equivalent to the archived run-desktop.ps1 -Stem '-quiet'. Run after other builds finish.
(Get-Process -Id $PID).ProcessorAffinity = [IntPtr](1 -shl 15)
foreach ($preset in 'optimized','optimized-clang') {
    foreach ($case in 'seed-1','seed-2026-late','seed-1-long','seed-2026-late-long') {
        $inputState = if ($case -like 'seed-2026*') { "$d/late.json" } else { $opening }
        $flags = @()
        if ($case -like '*-long') { $flags += '--longevity' }
        foreach ($round in 1..5) {
            foreach ($label in $(if ($round % 2) { 'base','new' } else { 'new','base' })) {
                $exe = if ($label -eq 'base') { "$d/base-$preset.exe" } else { "native/build/$preset/src/sim/waffle_parity.exe" }
                & $exe timegraph --from $inputState --seconds 32000 @flags --samples 256 --repeats 3 --report "$d/timing-quiet-$preset-$case-$round-$label.json"
            }
        }
    }
}
```

**Cross-runtime handoff.** The browser and native timegraphs share the dense every-second summary and independent restore contracts. The native measurements show how much consecutive per-region series repeat. The browser can measure that repetition on the same fixtures before considering a page encoding. The Windows memory and loaded-worker timings apply to the native desktop runtime. Device and input-to-visible latency remain with the connected slice. No supervisor decision is required for N04c.

### N04d - Windows connected playable slice

Windows implementation complete on `t3/native-connected-slice`. Start with the
[design and launch guide](docs/connected-slice.md). The game builds an ordinary
New Game from a seed or admits a generated regional browser state or runner save.
The regional map, roads, controllers, settlement board and Practice inspector
read the same immutable live or viewed snapshot. In Practice Reform, stage a
reorder, see its time cost and confirm. Ported actions enter the journal and
advance to resolution. A new forecast replaces the old one and publishes the
population strip incrementally. Press or drag to inspect a revealed second and
use Live to return. The opening waits for forecast completion.

#### Performance

Windows 11 x64 build 26200, i9-10900K, RTX 3080, SDL Direct3D 11, 1120×640,
VSync off. Three fresh processes per preset. The 20-region seed-1 workload uses
the N04c longevity settings (`phaseDurationSec=64`,
`monsterExpansionThreshold=1000000000`), leaving the 8-second seasons intact.
An opening forecast and one untimed scrub warm the path before a real Practice
reorder replaces the generation. All six replacements reached second 32,192
from a live frontier of 192, covering 1,000 years beyond live.

Values are medians of the three per-run statistics. Startup measures from app
entry to first SDL present and to the first playable present. Frame samples
include session polling, graph and UI rendering, and present while the forecast
was running. The summary row includes only frames that consumed new rows.
Isolated reconstruction replays the same sampled offsets on packed anchors
built from published states and excludes queueing, layout and render. The
combined row pairs this timing with the actual restore frame's render/present
time. Input-to-present includes scheduling, polling, reconstruction and
rendering from the scripted plot pointer path. Memory is sampled at completion
before the independent reconstruction probe.

| Measurement | `optimized` MSVC | `optimized-clang` |
| --- | ---: | ---: |
| First present / playable, ms | 602 / 729 | 445 / 573 |
| Replacement forecast wall time, ms | 279 | 237 |
| Active forecast frames / loaded scrubs, median count | 261 / 130 | 210 / 104 |
| Frame time p50 / p95 / p99, ms | 1.095 / 1.388 / 1.602 | 1.008 / 2.255 / 2.599 |
| Summary transfer and chart update p95, ms | 0.027 | 0.060 |
| Rendering and present p95, ms | 1.249 | 2.022 |
| Isolated reconstruction p95, ms | 0.180 | 0.158 |
| Reconstruction plus render p95, ms | 1.445 | 2.237 |
| Loaded scrub input-to-present p95, ms / frames | 2.573 / 2 | 4.122 / 2 |
| Working set / private bytes, MiB | 190.6 / 217.3 | 189.0 / 217.2 |
| Forecast ledger / texture estimate, MiB | 104.1 / 13.9 | 104.3 / 13.9 |

Every sampled loaded scrub presented within two harness frames. The worst
elapsed input-to-present across the six runs was 5.385 ms. Raw per-run timings
are in `artifacts/n04d/bench-optimized-*.json` and
`artifacts/n04d/bench-optimized-clang-*.json`.

#### Verification and reproduction

Both presets passed 45/45 CTests, including seeded New Game, browser state
admission and runner-envelope import at a nonzero live frontier. The smoke
asserts the board order, action count, cost spent and generation change. It
submits superseding scrub requests, compares the displayed state's parity digest
with `rebuildStateAtSecond`, rejects an edit while viewing the forecast and
returns to the same live state. Seed 42 captured live at t=148 and preview at
t=227. On each preset, step parity passed 30 windows and 153 comparisons with
zero masks. Replay parity passed 33 journals, 242 browser checkpoints in three
replay modes and 55 rejected actions.

From the worktree root, with the shared toolchain junction already in place:

```powershell
. native/tools/env.ps1
Push-Location native
foreach ($preset in 'optimized','optimized-clang') {
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure
}
Pop-Location
node native/reference/trace.mjs
foreach ($preset in 'optimized','optimized-clang') {
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}

New-Item -ItemType Directory -Force artifacts/n04d | Out-Null
node -e "const fs=require('node:fs'),s=JSON.parse(fs.readFileSync('native/reference/fixtures/seed-1/state-0.json')); Object.assign(s.gameConfig.settings.values,{phaseDurationSec:64,monsterExpansionThreshold:1e9}); fs.writeFileSync('artifacts/n04d/seed-1-n04c-long.json',JSON.stringify(s))"
$env:SDL_RENDER_DRIVER = 'direct3d11'
foreach ($preset in 'optimized','optimized-clang') {
    foreach ($sample in 1..3) {
        & "native/build/$preset/waffle_native_game.exe" --bench 2400 "artifacts/n04d/bench-$preset-$sample.json" --load artifacts/n04d/seed-1-n04c-long.json
    }
}
& native/build/optimized/waffle_native_game.exe --seed 42 --capture artifacts/n04d
```

Captures in `artifacts/n04d/`: `01-regional-map.png`,
`02-practice-inspection.png`, `03-forecast-preview.png` and
`04-return-to-live.png`.

**Remaining coverage.** Full Life Map and shop workflows, native saves,
browser persistent-knowledge overlays, illustrated regional terrain, previous
forecast overlays, reveal and time-advance animations, and Pixel validation.
Browser source and existing art are unchanged. The cross-runtime result is
that bounded dense summary reads and direct, generation-checked priority
restores fit the Windows input budget under this forecast workload. Browser
worker transport and physical device timing still need their own measurements.

### N04f - Native interaction and presentation

Windows implementation on `t3/native-interaction`, based on `f781c456`.
The [interaction design](docs/interaction-system.md) was committed first in
`97322d8e`. Shared RCSS provides the control and feedback vocabulary. The
connected view binds the status, clock and progress to the app read model and
keeps both the atlas and population strip in view during decisions. The
settlement board shows the staged order and its time cost next to its cards.
Review opens a separate confirmation. Cancel preserves a staged order, and
Undo returns the board to committed order. Errors report the reason.

The map bakes biome ink and topology into an SDL texture. The live view draws
faction borders, roads, settlement marks and selection over it. The camera
eases to zoom and selection targets and follows direct panning. The strip
shows published coverage, separate Live and Preview playheads and the
population at the restored second. Hover reads the published population band.
Keyboard controls, Escape, touch drag, long-press help and a session Motion
toggle share the desktop and 640×360 landscape presentation paths.

The interaction smokes drive SDL input on both window sizes. They cover
selection, inspection, non-activating touch help, a rejected locked drop,
keyboard staging and undo, touch staging, review and cancel, confirmation,
preview and Live, reduced motion and New Game. Simulation, schemas, RNG,
replay and the timegraph worker are unchanged.

#### 1,000-year forecast

Windows 11 build 26200, i9-10900K, RTX 3080, SDL Direct3D 11, 1120×640, VSync
off. Five interleaved baseline and current runs per preset, alternating their
order. The baseline uses the `f781c456` app and RML with the same unchanged
native libraries as the current build. The workload is the N04d seed-1 long
fixture. All 20 replacement forecasts reached second 32,192 from Live 192.
The table reports medians of per-run percentiles and forecast times.

| Build | Frame p50 / p95 / p99, ms | Loaded scrub p95, ms | Forecast wall time, ms |
| --- | ---: | ---: | ---: |
| MSVC baseline | 1.205 / 1.821 / 2.539 | 3.316 | 275.92 |
| MSVC N04f | 1.036 / 1.706 / 2.201 | 2.372 | 296.83 |
| Clang baseline | 1.036 / 1.904 / 2.313 | 3.203 | 204.87 |
| Clang N04f | 0.810 / 1.845 / 2.279 | 2.531 | 227.44 |

All 2,013 N04f loaded scrubs presented within two harness frames. Maximum
elapsed input-to-present was 3.381 ms. The paired p99 improved by 13% on MSVC
and 1% on Clang. The earlier archived N04d p99 was 1.602 ms on MSVC and
2.599 ms on Clang. Use the paired rows for the same-session comparison.
The current harness exercised roughly twice as many scrubs per forecast as
the baseline. Raw paired rows are in `artifacts/n04f/paired/`. A separate
unpaired run during concurrent compiler activity is retained under
`artifacts/n04f/after/bench-*.json`.

```powershell
node -e "const fs=require('node:fs'),s=JSON.parse(fs.readFileSync('native/reference/fixtures/seed-1/state-0.json')); Object.assign(s.gameConfig.settings.values,{phaseDurationSec:64,monsterExpansionThreshold:1e9}); fs.writeFileSync('artifacts/n04f/seed-1-n04c-long.json',JSON.stringify(s))"
$env:SDL_RENDER_DRIVER = 'direct3d11'
& native/build/optimized/waffle_native_game.exe --bench 2400 artifacts/n04f/sample.json --load artifacts/n04f/seed-1-n04c-long.json
```

Repeat with `optimized-clang` and with the baseline presentation build at
`f781c456`. The local baseline rebuild recipe is in
`artifacts/n04f/build-baseline.py`.

**Cross-runtime handoff.** Caching the procedural terrain kept its detail
away from the scrub render path. The app also collects a restore that becomes
ready during layout, without waiting on the worker. The paired workload
covers the full forecast and authoritative replay checks. A browser
equivalent would need its own message-delivery and input-to-present
measurement before adopting the late handoff.

#### Verification and reproduction

Both optimized presets passed 47/47 CTests, including the original connected
smoke and two new interaction tests. The standalone seed-42 smokes committed
at second 148 and restored second 227. Each compiler passed 30 step windows
and 153 comparisons with zero masks. Replay passed 33 journals, 242 browser
checkpoints in three replay modes and 55 rejected actions.

```powershell
. native/tools/env.ps1
Push-Location native
foreach ($preset in 'optimized','optimized-clang') {
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure
}
Pop-Location
node native/reference/trace.mjs
foreach ($preset in 'optimized','optimized-clang') {
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
    & "native/build/$preset/waffle_native_game.exe" --smoke --seed 42
}
$env:SDL_RENDER_DRIVER = 'direct3d11'
$game = 'native/build/optimized/waffle_native_game.exe'
& $game --seed 42 --capture artifacts/n04f/after
& $game --seed 42 --size 640 360 --capture artifacts/n04f/compact
```

Captures and raw benchmark rows are under `artifacts/n04f/` (local, not committed).
The `before/` captures use the N04d view with extra capture checkpoints. The
baseline staged screen contains its one-step confirmation. The `after/` and
`compact/` sets each include the atlas, settlement, Practice inspection,
staged move, confirmation, published forecast progress, held scrub and Live.
`interaction.mp4` records the desktop interaction run.

**Integration.** Save slots, title flow, lifecycle, Android packaging and
physical-phone validation are separate work. Packaging the connected
document requires both `interaction.rcss` and `connected-layout.rcss` alongside
`connected.rml`. The Motion setting lasts for the current application run.

### N04e - Native app shell, save slots and Android package

Implemented on `t3/native-app-shell` from `f781c456`. Launch without arguments
to reach the title. Enter a uint32 seed or leave it blank for a random seed.
Continue opens the newest readable slot, and Load displays the autosave and
three manual slots. In a run, Save opens the manual slots and asks for
confirmation before overwriting. Title saves the live run before leaving it.
The load list shows year, live second, region count, UTC wall-clock save time
and save/GameState versions.

The native v1 save records the browser v53 replay base, the action journal and
the live second. Loading replays that boundary and checks its digest before
starting a fresh forecast. Taking a save while scrubbing records the committed
frontier. The app validates the envelope and payload checksum, and replaces
each slot atomically from a temporary file in the same directory. Windows
uses `%APPDATA%\Laughing Waffle\Native Game\saves`. Android uses the app's
internal files directory. Files and clocks stay in `native/src/app`. Simulation rules,
RNG, schema and replay ordering follow the existing native port.

Windows minimize and Android backgrounding cancel the forecast, clear the
preview, release RmlUi textures and autosave the committed run. Returning
rebuilds the forecast from the same live frontier and reloads textures with
SDL's restored renderer. A process restart can recover via Continue.

#### Android run and measurement

The existing SDL3 activity loads the connected game from `libmain.so`. The
debug-signed APK uses optimized arm64 native code and packages the RML,
font, sprite sheets and opening config for offline use. It allows both
landscape orientations, so the cable or cutout can sit on either side. The
layout follows SDL's safe rectangle and Android display scale. Buttons and
the graph scrub area are at least about 48 dp. Tap selects, drag on the plot
scrubs, and one or two fingers pan or pinch the map.

From the worktree root:

```powershell
$tools = (Get-Item native/.tools).Target[0]
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/bootstrap-android.ps1 -ToolsRoot $tools -OutputDirectory artifacts/n04e/android-build
$adb = 'native/.tools/android-sdk/platform-tools/adb.exe'
$activity = 'org.waffle.nativedemo/.WaffleActivity'
& $adb devices -l
& $adb install -r native/android/app/build/outputs/apk/debug/app-debug.apk
& $adb shell am start -W -n $activity
# Play, save to a slot, press Home, and relaunch the same activity to check resume.
& $adb shell input keyevent KEYCODE_HOME
& $adb shell am start -W -n $activity
cmd /d /c 'native\.tools\android-sdk\platform-tools\adb.exe exec-out screencap -p > artifacts\n04e\pixel-resumed.png'
& $adb shell dumpsys meminfo org.waffle.nativedemo > artifacts/n04e/pixel-meminfo.txt
& $adb shell am force-stop org.waffle.nativedemo
& $adb shell am start -W -n $activity --ei waffle_bench 2400
& $adb logcat -d -s SDL:I > artifacts/n04e/pixel-logcat.txt
& $adb shell am force-stop org.waffle.nativedemo
```

The debug benchmark uses the N04c seed-1 longevity fixture and restarts its
forecast after a real Practice reorder. It logs startup to playable, frame
p50/p95/p99 while forecasting, scrub input to present, reconstruction plus
render, RSS, forecast storage and texture bytes. The ordinary app logs the
pause autosave, released texture bytes and the first playable resume present.

The Windows host built the optimized arm64 package with NDK r30
(`30.0.16248370`) and the project-local debug key. The verified APK is
`artifacts/n04e/android-build/app-debug.apk` (42,199,423 bytes, SHA-256
`c57c4915886362dd5690c434716b671f77ad3b37dac70964292fb1cdce873354`).
APK Signature Scheme v2, the AArch64 `SDL_main` export and the packaged
offline assets passed inspection.
The successful bootstrap used `-ToolsRoot` with the resolved shared toolchain
path. On this host the generated native and Gradle build directories were
junctions to the toolchain drive after the worktree drive ran out of space.

**Pixel 6 Pro (`raven`)** appeared in the initial ADB inventory. Later ADB
queries returned `no devices/emulators found`, consistent with the HiSuite
conflict flagged for this work item. The device list was still empty after
packaging. Physical runtime, touch, save/relaunch, lifecycle timings, benchmarks
and device captures await a working ADB connection. No app was launched on
the phone during this attempt.

#### Verification

```powershell
. native/tools/env.ps1
Push-Location native
foreach ($preset in 'optimized','optimized-clang') {
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure
}
Pop-Location
# Reuse same-baseline captures or generate them with node native/reference/trace.mjs.
foreach ($preset in 'optimized','optimized-clang') {
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
    & "native/build/$preset/waffle_native_game.exe" --smoke --seed 42
}
& native/build/optimized/waffle_native_game.exe --seed 42 --capture artifacts/n04e/windows-after
npm.cmd run verify
```

Both Windows presets passed 46/46 CTests, including the save/load digest at
second 148 after a five-action journal, saving from a read-only preview,
overwriting a manual slot, Continue, suspend/resume and rejection of corrupt
and incompatible files. On each preset, step parity passed 30 windows and 153
comparisons with zero masks. Replay parity passed 33 journals, 242 browser
checkpoints in three modes and 55 rejections. The browser verification suite
also passed. An actual Windows minimize/restore
round trip wrote the per-user autosave, logged zero RmlUi texture bytes during
pause and presented the same live second with a new forecast generation after
about 10 ms. Evidence is in `artifacts/n04e/windows-lifecycle-stderr.log`.

One optimized Windows Direct3D 11 run of the same harness reached second
32,192, the full 1,000 years from the live frontier at 192. Startup to playable
was 841 ms. The replacement forecast took 313 ms. Across 200 forecast frames,
frame p50/p95/p99 were 1.52/2.17/2.87 ms. Loaded scrub input-to-present p95 was
4.55 ms (99 scrubs), reconstruction plus render p95 was 2.43 ms, and the
working set was 203.7 MiB. This is a desktop sample.

```powershell
& native/build/optimized/waffle_native_game.exe --bench 2400 artifacts/n04e/windows-bench.json --long-benchmark
```

Windows captures are in `artifacts/n04e/windows-before` and
`artifacts/n04e/windows-after`. Both contain the regional map, inspector and
forecast preview. The after set adds `05-save.png`, `06-title.png` and
`07-load.png`. The existing connected gameplay scope stays at the Practice
Reform slice. Full Life Map and shops, art and interaction redesign, cloud saves
and old save migration are outside N04e.

### N04g - Integrated native app (Windows verified, raven blocked at USB)

On `t3/native-app-integration`, merged `658c93c8` (N04f) and then `38a8fa00`
(N04e) from the supervisor's `9a2f3218` (N03i, browser baseline `9123ed72`).
The combined app keeps N04f's RML/RCSS, map, camera, graph, keyboard, help and
Reform flow. It uses N04e's shell/session, validated atomic saves, Android
assets, safe area, lifecycle and gesture routing. SDL finger events feed the
shared interaction states, with direct two-finger zoom on the same map camera.
Minimize and background release the baked terrain and UI textures before
resume. Both branches' CTest registrations are present.

The title uses the existing Frontier Watch illustration at source sprite
resolution. Continue names the latest save and its year and second. The slot
list shows the live frontier, region count, UTC timestamp and versions for
readable saves, with explicit empty, corrupt and incompatible states.
Overwrite and leaving an unsaved or staged run use the same dialog as Reform.
Leaving writes the live frontier to Autosave. A failed write keeps the run
and shows its error. Manual save success posts a toast. The shell uses
the shared entry motion and the map reveals once the opening forecast is
ready. Region names use compass abbreviations where needed. Labels yield
when they overlap, and inspection shows the full region name.

This changes app input, presentation and save orchestration. Core, simulation,
timegraph, RNG, serialization formats and the browser tree remain at the
supervisor baseline. N04g reuses N04f's late presentation handoff for any
restore ready during layout. The label layer keeps its region elements across
preview samples, and the Live button text refreshes when the mode changes.

#### Windows verification

From the repository root in PowerShell, with `native/.tools` linked to the
shared toolchain. Fresh captures match N03i. A reused capture diverged at
`action-campaign-nest` second 6 and passed after regeneration.

```powershell
. native/tools/env.ps1
Push-Location native
foreach ($preset in 'optimized','optimized-clang') {
    cmake --preset $preset
    cmake --build --preset $preset --parallel 6
    ctest --preset $preset --output-on-failure
}
Pop-Location
node native/reference/trace.mjs
foreach ($preset in 'optimized','optimized-clang') {
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & "native/build/$preset/waffle_native_game.exe" --smoke --seed 42
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}
```

Both presets passed 48/48 CTests. The explicit seed-42 smoke reached live
second 148 with five actions and restored preview second 227. Interaction
smoke at both sizes covers actual SDL finger tap, pan, pinch, scrub drag and
long-press help, plus keyboard focus, reduced motion, Reform cancellation,
confirmation and rejection. Shell smoke covers seed entry, Save, overwrite
cancel and confirm, Load, Continue and return-to-title autosave. Save-slot
smoke also covers live digests, suspend/resume, invalid files and failed writes.
Each compiler matched 30 step windows with 153 comparisons and zero masks
(152 advancing and one gated). Replay matched 34 journals across 18 action
kinds, 252 browser checkpoints in three modes and 55 rejections. The logs and
fresh corpus are under `artifacts/n04g/`. `npm.cmd run check:docs` passed
after linking the existing N04f evidence directory at `artifacts/n04f/`
for its historical WORKPLAN link.

#### Windows frame measurements

Five alternating pairs per preset on the i9-10900K / RTX 3080 host, 1120×640,
Direct3D 11, vsync off, with the N04f `--bench 2400` seed-1 longevity
workload. Each sample required full publication through second 32,192, 1,000
years beyond the replacement frontier. These are medians of the per-run
percentiles. The N04f control is the original `658c93c8` build. N04g also
includes N03i. Browser trace capture was active during the pairs.

| Build | First playable, ms | Forecast, ms | Frame p50 / p95 / p99, ms | Loaded scrub p95, ms | Reconstruction + render p95, ms | Working set, MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| MSVC N04f | 719.51 | 296.24 | 0.92 / 1.20 / 1.37 | 1.72 | 1.31 | 190.33 |
| MSVC N04g | 688.75 | 298.61 | 1.06 / 1.34 / 1.68 | 1.65 | 1.41 | 206.34 |
| Clang N04f | 549.91 | 220.60 | 0.73 / 0.96 / 1.09 | 1.27 | 1.03 | 188.41 |
| Clang N04g | 655.03 | 225.67 | 0.77 / 1.01 / 1.22 | 1.34 | 1.08 | 204.88 |

The archived MSVC N04f baseline was 1.04 / 1.71 / 2.20 ms. N04g was within
0.03 ms at p50 and faster at p95 and p99 against that record. The fresh
same-session MSVC p95 and p99 were 0.14 and 0.31 ms higher than the N04f
control. Clang p95 and p99 were 0.05 and 0.14 ms higher. All 2,378 integrated
scrubs presented within two harness frames. Worst loaded input-to-present
was 2.60 ms. N04g private memory was 236.12 MiB on MSVC and 242.42 MiB on
Clang. Estimated live textures were 16.57 MiB on both, up from 14.03 MiB with
the source-resolution title sprite. Forecast charged bytes matched within
each pair of builds per compiler. These timings describe the installed
Windows runtime.

```powershell
# Point $n04fWorktree at the checkout with both optimized builds of 658c93c8.
powershell -NoProfile -ExecutionPolicy Bypass -File artifacts/n04g/paired.ps1 -ControlWorktree $n04fWorktree -RunName paired-final
python artifacts/n04g/paired-summary.py paired-final

$env:SDL_RENDER_DRIVER = 'direct3d11'
$game = 'native/build/optimized/waffle_native_game.exe'
# Use fresh directories for the scripted save slots and captures.
& $game --seed 42 --capture artifacts/n04g/windows/desktop
& $game --seed 42 --size 640 360 --capture artifacts/n04g/windows/compact
```

The paired runner invokes each binary with `--bench 2400 <report.json> --load
artifacts/n04g/seed-1-n04c-long.json`. Raw rows are in
`artifacts/n04g/paired-final/` and the aggregate in
`artifacts/n04g/paired-final-summary.json`. The first set, before the marker
and Live button update changes, is in `artifacts/n04g/paired/`.

Windows before images are in `artifacts/n04g/windows-before/` (N04e).
Integrated images are in `artifacts/n04g/windows/desktop/` and
`artifacts/n04g/windows/compact/`. They include the map and forecast,
`05-reform-confirm.png`, `09-return-confirm.png`, `10-save.png`,
`11-save-feedback.png`, `12-overwrite-confirm.png`, `13-title.png` and
`14-load.png`.

#### Pixel 6 Pro (`raven`)

```powershell
$tools = (Get-Item native/.tools).Target[0]
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/bootstrap-android.ps1 -ToolsRoot "$tools" -OutputDirectory artifacts/n04g/android-build
& native/.tools/android-sdk/platform-tools/adb.exe devices -l
```

The optimized arm64 debug APK built and passed package inspection, including
the AArch64 `SDL_main` export, debug signature and the packaged RML, both
RCSS files, font, atlas sources and opening config.
`artifacts/n04g/android-build/app-debug.apk` has SHA-256
`1e340befce2af10ba1094a462ec3390a70be2edd54e360edd126e70a2812d2be`.
The signature tool verified APK Signature Scheme v2. Its report is in
`artifacts/n04g/android-build/apk-signature.txt`.

ADB listed no devices before or after packaging. The work item flags HiSuite
USB contention. Windows reported `HuaweiHiSuiteService64.exe` stopped, so
the current USB owner could not be confirmed. Device inventories and service
status are in `artifacts/n04g/adb-devices*.txt` and
`artifacts/n04g/adb-windows-service.txt`. Cam needs to restore USB ADB access
to `raven` before the N04e device procedure can run on this APK. Startup,
forecast frame times, scrub, reconstruction, memory, touch, pause/resume and
phone screenshots remain unmeasured. This session left the phone untouched
and its existing install state is unknown.

### N04h - Desktop Life Map, Shop and regional labels

Implemented on `t3/native-life-map-shop` from `89d08791`. Open **Life Map**
from the atlas. The candidate cards show age, starting Prestige and stats,
with free candidate rerolls and appointment confirmation. The Chronicle shows
the captured graph, current and reachable choices, completed stops, resolution
in simulation seconds, and the latest life events. It covers the native node
families through their captured options, plus Campaign modes, relic disposition,
Development, Commission, Delve and succession. The timed action's Advance
control commits the frontier to its resolution second. Scrub retains the
read-only result at the selected second and Back to Live restores the frontier.

The Shop quotes staged costs through the existing action validator. A
construction offer highlights its footprint and identifies replaced buildings.
The cart shows placement, Practice slot unlocks, route changes, Prestige,
Currency and Monster pressure. Checkout confirms the total and replaces the
forecast. The atlas prioritizes the selected and hovered names, reserves the
legend and zoom controls, and suppresses labels that cannot fit without a
collision. Pinned names can move farther and use a leader line.

The application sends the existing journal commands. Quotes use shared read
helpers and detached action drafts. The sim still owns rule validation, RNG,
ticks, replay and save state. Browser code and captured content are unchanged.
The placement smoke uses a regular seed-42 opening and a paid shop assembled
from the existing parity exhibits. It checks label collisions, node decisions,
all three Shop purchases, a rejected Currency payment, read-only scrubbing,
replay digest equality, save/load and succession at both desktop sizes.

#### Verification

Run in PowerShell from the worktree root with the shared toolchain junction in
place.

```powershell
. native/tools/env.ps1
Push-Location native
foreach ($preset in 'optimized','optimized-clang') {
    cmake --preset $preset
    cmake --build --preset $preset --parallel 8
    ctest --preset $preset --output-on-failure
}
Pop-Location
node native/reference/trace.mjs
foreach ($preset in 'optimized','optimized-clang') {
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & "native/build/$preset/waffle_native_game.exe" --smoke --seed 42
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}

node native/src/tests/life_ui_fixture.mjs artifacts/n04h/exhibits
$game = 'native/build/optimized/waffle_native_game.exe'
& $game --life-smoke artifacts/n04h/exhibits --seed 42 --capture artifacts/n04h/1120x640
& $game --life-smoke artifacts/n04h/exhibits --seed 42 --size 640 360 --capture artifacts/n04h/640x360
```

Both presets passed 50/50 CTests. The original smoke restored second 227
and returned to live second 148. Step parity passed 30 windows with 153
comparisons and zero masks. Replay passed 34 journals, 18 kinds, 252 browser
checkpoints in three modes, and 55 rejections. In both Life Map smokes the
checkout preview at second 32 matched authoritative replay, and loading the
save restored the digest at second 64. Manual play runs with
`native/build/optimized/waffle_native_game.exe --seed 42`.

Desktop screenshots and logs are in `artifacts/n04h/`, with N04g atlas
comparisons in `before/` and a short SDL render capture in `life-map-shop.webp`.
Physical Pixel validation is pending. The root
`npm run verify` stopped at the pre-existing missing historical
`artifacts/n04f/` link in WORKPLAN.

#### Frame measurements

Seven alternating pairs per preset at 1120 × 640, Direct3D 11 without vsync,
on the i9-10900K / RTX 3080 Windows host. The original source at `89d08791`
was rebuilt with the same toolchain. Both builds used the existing
`--bench 2400 <json> --long-benchmark` workload. All 28 runs published
through second 32,192, 1,000 years beyond the replacement frontier. Numbers
are medians of the per-run percentiles.

| Preset | Build | Frame p50 / p95 / p99 (ms) | Loaded scrub p95 (ms) | Forecast (ms) |
| --- | --- | --- | ---: | ---: |
| optimized | N04g fresh | 1.065 / 1.449 / 2.012 | 1.895 | 289.75 |
| optimized | N04h | 1.088 / 1.463 / 2.355 | 1.945 | 290.81 |
| optimized-clang | N04g fresh | 0.801 / 1.933 / 2.219 | 2.168 | 224.60 |
| optimized-clang | N04h | 0.804 / 1.903 / 2.434 | 2.105 | 224.23 |

All 3,015 N04h loaded scrubs presented within two frames. The frame p50 and
p95 changed by at most 0.030 ms against the fresh controls. The frame p99
increased by 0.343 ms with MSVC and 0.215 ms with Clang. Both candidate p99
values were below 2.5 ms. The archived MSVC N04g measurement was
1.06 / 1.34 / 1.68 ms. The fresh control also had a longer p99 than that
archive. The final raw reports are in `artifacts/n04h/paired-final-lazy/`.

The browser can use the same layout policy without changing simulation
semantics. Reserve controls before placing labels, grant selected and hovered
regions first use of space, and leave ordinary names at their local anchors.
The native test checks both pinned labels and pairwise collision on the
live map at each desktop size. Browser applicability is unmeasured.

### N04i - Forecast and timegraph experience

Implemented on `t3/native-forecast-experience` from `6c2ddd26`. Two stacked
lanes show People, Belief, Stock, Realm or Chaos. Civilization is the default.
The scope button switches to the selected settlement or capital for People,
Belief and Stock. Realm and Chaos use civilization totals. Belief values
weight the existing Faith tiers and Happiness levels by population.

Drag the plot to scrub. Use the zoom buttons or wheel, then drag the overview
to pan. With the plot focused, arrows step one second. Shift steps one moon,
Ctrl one season and Alt one year. Page Up and Page Down go to adjacent events.
Touch and mouse event buttons are also available. Hover or hold an event marker
for its details, and click or tap to restore its exact second. Home and
Back to Live return to the committed snapshot and bring it into view.

The previous revealed forecast begins at the decision second in faded ink.
It remains readable ahead of the replacement's published coverage while the
comparison is visible. The comparison clears after the replacement has stopped
publishing and the short comparison window has elapsed. The presentation
cache clears immediately. The worker retires its anchors at the next forecast
transaction. A short gold trace shows elapsed game time after an action and
amber ink tracks publications as they arrive. Reduced Motion removes those
effects. A red stop, hatched future and reason label identify a terminal run.
Event navigation includes smaller events that are grouped at wide zoom.
New Game prepares the full opening forecast before play.

Each chart caches min/max bands at 16-second blocks and successive powers of
two. An update ingests at most eight 64-row pages. A wide draw reads one
bounded level and keeps first, last and extrema. Close zoom reads exact rows
into a window cache and grows that cache as rows arrive. A late restore poll
before draw can pick up a completed scrub after RmlUi layout. RNG, game
rules, state schemas and authoritative replay follow the existing paths.
A display snapshot comes from a restore for its requested second and
generation.

#### Verification

Run from the worktree root in PowerShell after creating the toolchain junction.
The N04h browser reference corpus was reused from the same `src/` and
`native/reference/` trees.

```powershell
. native/tools/env.ps1
Push-Location native
foreach ($preset in 'optimized','optimized-clang') {
    cmake --preset $preset
    cmake --build --preset $preset --parallel 6
    ctest --preset $preset --output-on-failure
}
Pop-Location
foreach ($preset in 'optimized','optimized-clang') {
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & "native/build/$preset/waffle_native_game.exe" --smoke --seed 42
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}
$game = 'native/build/optimized/waffle_native_game.exe'
& $game --interaction-smoke --seed 42 --capture artifacts/n04i/1120x640 --record
& $game --interaction-smoke --seed 42 --size 640 360 --capture artifacts/n04i/640x360
```

Both presets passed 52/52 CTests and the seed-42 smoke. Per preset, step
parity passed 30 windows and 153 comparisons with zero masks. Replay passed
34 journals, 252 checkpoints in three replay modes and 55 rejections.
The SDL smokes switched series and scope, panned and zoomed, stepped through
the calendar, jumped between events, retained the overlay after Reform and
checked hover and finger hold on Monster Overrun. Clicking it restored second
4,434 and matched `rebuildStateAtSecond` on both desktop layouts. The existing
finger scrub also matched replay at second 227 and returned to Live at 148.

The two N04c workloads reuse the seed-1 opening and seed-2026-late second-3,200
fixture with `phaseDurationSec=64` and `monsterExpansionThreshold=1000000000`.
For each fixture, the `6c2ddd26` MSVC serial oracle and both optimized N04i
workers matched 32,001 summary hashes and 501 anchor hashes.

```powershell
$d = 'artifacts/n04i'
$control = "$d/control-source/native/build/optimized/src/sim/waffle_parity.exe"
foreach ($id in 'seed-1','late') {
    $origin = if ($id -eq 'seed-1') { 'native/reference/fixtures/seed-1/state-0.json' } else {
        'artifacts/native-reference/traces/seed-2026-late/state-3200.json'
    }
    node -e "const fs=require('fs'),s=JSON.parse(fs.readFileSync(process.argv[1])); Object.assign(s.gameConfig.settings.values,{phaseDurationSec:64,monsterExpansionThreshold:1000000000}); fs.writeFileSync(process.argv[2],JSON.stringify(s))" $origin "$d/$id-longevity.json"
    & $control run --from "$d/$id-longevity.json" --seconds 32000 --hashes "$d/$id-states.tsv" --timegraph-hashes "$d/$id-oracle.tsv"
    foreach ($preset in 'optimized','optimized-clang') {
        $parity = "native/build/$preset/src/sim/waffle_parity.exe"
        & $parity timegraph --from "$d/$id-longevity.json" --seconds 32000 --repeats 1 --samples 0 --expect "$d/$id-oracle.tsv"
        & $parity timegraph --from "$d/$id-longevity.json" --seconds 32000 --memory-profile --report "$d/$preset-$id-memory.json"
    }
}
```

Screenshots of the comparison, settlement Belief lanes and terminal preview
are in `artifacts/n04i/1120x640/` and `artifacts/n04i/640x360/`. Baseline
captures are in `artifacts/n04i/before-1120x640/` and
`artifacts/n04i/before-640x360/`. The desktop recording is
`artifacts/n04i/forecast-experience.webp`. Physical Pixel validation remains
pending.

#### Performance and memory

Seven alternating control/candidate pairs per compiler ran in one session
on Windows x64 (i9-10900K, RTX 3080, Direct3D 11, vsync off), at 1120 × 640.
The fresh control was built from `6c2ddd26` with the same pre-timing wait
for the previous forecast to finish. Both used `--bench 2400 <json>
--long-benchmark`. All 28 runs published to second 32,192, with 32,000
seconds of forecast from the committed frontier. The table shows medians of
per-run percentiles in milliseconds.

| Preset | Build | Frame p50 / p95 / p99 | Loaded scrub p95 | Replacement forecast |
| --- | --- | ---: | ---: | ---: |
| optimized | Fresh control | 1.055 / 1.838 / 2.233 | 2.295 | 307.49 |
| optimized | N04i | 1.541 / 1.927 / 2.553 | 2.046 | 301.88 |
| optimized-clang | Fresh control | 0.815 / 2.103 / 2.494 | 2.649 | 233.37 |
| optimized-clang | N04i | 1.333 / 2.014 / 2.573 | 2.280 | 246.10 |

All 2,485 loaded N04i scrubs reached present within two harness frames.
Median frame p99 was 0.321 ms above the fresh MSVC control and 0.080 ms
above the fresh Clang control. Both N04i p99 figures were slightly above the
archived 2.5 ms reference. The loaded scrub p95 improved on both compilers.

| N04i zoomed-out chart | Read and ingest p50 / p95 / p99 (ms) | Per-frame envelope selection p50 / p95 / p99 (ms) |
| --- | ---: | ---: |
| optimized | 0.0680 / 0.1123 / 0.1754 | 0.0123 / 0.0171 / 0.0245 |
| optimized-clang | 0.0570 / 0.1105 / 0.1978 | 0.0084 / 0.0140 / 0.0185 |

Ingestion is measured on frames that read new rows. Envelope selection also
includes the retained line and overview, and visits at most 224 columns
per main lane plus an edge band. The rendering work is counted in the
frame table. The paired benchmark runner and raw JSON are at
`artifacts/n04i/run-paired-final.ps1` and `artifacts/n04i/paired-final/`.

The chronicle header adds 24 bytes per second. At 32,001 published rows that
is 0.73 MiB of header payload, measured against the same control on both
fixtures and compilers. The largest standalone forecast charge was
101.19 MiB across the two fixtures and compilers. The largest chart cache
was 6.69 MiB. Their sum is below the 128 MiB single-generation budget.
The connected benchmark peaked at 216.09 MiB of charged forecast
and chart cache storage across the two generations.

Named Vassal outcomes and per-region migration routes would
benefit from sparse typed event details if the supervisor wants more specific
tooltips. The current edition groups simultaneous events by second and uses
the existing pending-resolution and tenure markers.

**Cross-runtime handoff.** For wide interactive plots the browser can measure
a persistent, incrementally built min/max pyramid. The native view preserves
every published instant for readout and restoration while its wide draw
visits a bounded number of bands. The Windows frame and memory measurements
describe this runtime and the recorded seed-1 workload.

### N04j - Settlement inspection

Desktop verified on `t3/settlement-inspection-merge`. Merge `a67933fc` brings
`ac34b5a3` over N04i (`fd7d581b`). Overview shows the residency and age census,
specialists, happiness and faith, meal sufficiency, housing, Stock, Currency
and territorial control. Moon shows the local result of each of the six
phases, including the food, migration and death breakdowns. Structures map
construction footprints to art tiles and show build progress, base modifiers
and upkeep. The Practices inspector shows staffing, Charge and Discharge,
recipe providers and the latest retained activation or block. Scheduled
attempts that produce no trace have a current input/status reading.

The tabs keep their selection across regions and remain mounted when changing
sections. Arrow keys move between tabs, Page Up and Page Down scroll the
focused section, and Escape backs out of the inspection. Focus is distinct
from selection on the tab strip and structure controls. The panel remains
beside the atlas and above the timegraph at 1120 × 640 and 640 × 360. It reads
the displayed snapshot, including restored states from the previous forecast.
Overview retains its rows and scroll offset and highlights changed readings.
Practice Reform stays on Live. Simulation, RNG, schemas and replay are unchanged.

#### Verification

From the worktree root after linking `native/.tools` as a junction:

```powershell
. native/tools/env.ps1
foreach ($preset in @('optimized', 'optimized-clang')) {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset --parallel 8
    ctest --preset $preset --output-on-failure
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    & $game --smoke --seed 42
    node native/reference/step-windows.mjs "native/build/$preset/src/sim/waffle_parity.exe"
    node native/reference/replay-windows.mjs "native/build/$preset/src/sim/waffle_parity.exe"
    foreach ($width in 1120, 640) {
        $height = if ($width -eq 1120) { 640 } else { 360 }
        $dir = "artifacts/n04j/final/$preset/${width}x${height}"
        New-Item -ItemType Directory -Force $dir | Out-Null
        & $game --settlement-smoke --seed 42 --size $width $height --capture $dir
    }
}
npm run check:docs
```

The settlement smoke uses mouse, keyboard and SDL finger events. It checks
tab persistence and focus, keyboard scrolling, both inspectors and read-only
scrubbing. At second 108 it compares residents, specialists, meals, housing,
Moon, Stock and Charge against independently rebuilt state. Before and after
captures at both sizes are in `artifacts/n04j/merged/` and
`artifacts/n04j/final/`. Final captures include the focused Structures tab,
the top and bottom of the Overview, Moon phases and the Charge meter.
Physical-device checks are pending.

Before and after optimization, both presets passed 54/54 CTests, the seed-42
connected smoke (Live second 148, restored second 227) and both settlement
smoke sizes. Per compiler, step parity matched 153 comparisons across 30
windows with zero masks. Replay matched 34 journals, 252 checkpoints in
three modes and 55 rejections. The browser/reference source trees matched
the previous N04j worktree that supplied the generated parity corpus.

#### Frame measurements

Run `waffle_native_game.exe --bench 2400 <json> --long-benchmark`.
Seven alternating pairs per preset used fresh `fd7d581b` controls and the
candidate with Overview open. Windows, i9-10900K, RTX 3080, Direct3D 11,
1120 × 640, vsync off. All 28 runs reached second 32,192. The table reports
medians of per-run percentiles. Control spread is the median absolute
difference between successive control runs at each percentile.

| Preset | Control frame p50 / p95 / p99 (ms) | N04j frame p50 / p95 / p99 (ms) | Median paired delta (ms) | Control spread (ms) |
| --- | --- | --- | --- | --- |
| optimized | 1.430 / 1.758 / 2.415 | 1.338 / 1.752 / 2.309 | −0.092 / −0.026 / −0.247 | 0.010 / 0.079 / 0.204 |
| optimized-clang | 1.131 / 1.648 / 2.374 | 1.126 / 1.692 / 2.366 | +0.006 / −0.008 / +0.094 | 0.044 / 0.193 / 0.464 |

Frame time met the control target on both compilers. The read model took
0.018 / 0.023 / 0.026 ms per scrub on MSVC and 0.015 / 0.019 / 0.025 ms on
Clang. All 1,307 loaded candidate scrubs presented within two frames, versus
2,584 loaded scrubs on the control. The benchmark issues the next scrub after
the previous result presents. Loaded scrub p95 increased from 1.934 to
3.324 ms on MSVC and from 1.730 to 3.090 ms on Clang. The coalesced frame
typically presents a pending restore before its worker result arrives, so
most loaded results now appear on the second frame. The grip and restoring
readout still update on request.

**Supervisor revision: scrub latency over frame cost.** The coalesced
frame cost one frame of scrub latency with vsync, about 16.7 ms at 60 Hz. The
supervisor restored the late restore poll after layout. If a restore lands
during layout, the frame refreshes and lays out again before drawing, so the
restored values present on the frame that requested them. The reserved
scrollbar and retained rows remain. Five fresh alternating pairs per preset
against `fd7d581b` (`artifacts/n04j/paired-latepoll/`):

| Preset | Control frame p50 / p95 / p99 (ms) | Revised frame p50 / p95 / p99 (ms) | Loaded scrub p50 / p95 / p99, control → revised (ms) | Max frames to restore |
| --- | --- | --- | --- | --- |
| optimized | 1.444 / 1.890 / 2.499 | 1.969 / 2.260 / 2.486 | 1.450 / 2.093 / 2.526 → 1.971 / 2.260 / 2.486 | 2 → 1 |
| optimized-clang | 1.188 / 1.834 / 2.357 | 1.655 / 2.080 / 2.461 | 1.211 / 1.883 / 2.600 → 1.659 / 2.080 / 2.461 | 2 → 2 |

The benchmark scrubs on nearly every frame, so almost every sampled frame
pays the second layout. That accounts for the higher p50. The p99 values are
within the control spread. Frames stay below 2.5 ms at p99, inside a 120 Hz
frame (8.3 ms). Restored values now present in the requesting frame instead
of the next one. The paired table above describes the worker's coalesced
variant and is kept for reference.

Three instrumented MSVC runs of the merge measured 0.963 ms median document
layout per loaded frame, with two document layouts and four Overview scroll
layouts on nearly every frame. A reserved vertical scrollbar removed the
extra overflow pass and reduced the scroll subtree's median from 0.426 to
0.225 ms per frame. Updating the pending seek labels after the latest
nonblocking restore poll brought document layout to 0.384 ms and the scroll
subtree to 0.113 ms, usually one pass each. The earlier extra poll without
coalescing left two document passes. Timing scopes were removed from the
paired builds. The runner, scope data and 28 final JSON reports are under
`artifacts/n04j/` and `artifacts/n04j/paired-visual/`.

**Cross-runtime handoff.** Retaining row nodes limits mutation work, but
scrollbar negotiation can still reflow the whole panel. For the browser
settlement inspector, measure fixed scrollbar space and coalesced seeking
labels with the existing settlement and timegraph probes. Check both frame
cost and the time until restored values appear. These numbers describe the
native Windows workload.

### N04k - Living regional map

The atlas reads the approved browser WebP sheets directly. It uses the same
generated regional definition and art seed, 2-texel world coordinates, ground
atlas rolls, bank profiles and biome artwork. A background worker prepares
the natural and occupied terrain layers, water and hinterland, and caches
settlement compositions and road routes. Village and market sprites share
their biome placements. Crown cities retain their opening province or capital
architecture through capture. Viewed occupancy selects the scorched terrain
and monster landmark immediately on a scrub. Compact overview uses a
half-resolution terrain level, and zoom uploads the fine level. Minimize and
background release the SDL textures, which upload again from the CPU bake.

Live advances blend ownership ink and settlement size and visibility over
265 ms. Roads grow or contract and occupied terrain blends with the natural
biome. Starting a scrub cancels map easing. The first frame after a restore
draws the exact requested map, and returning to Live snaps to the frontier.
The Motion toggle removes the transitions. Region outlines and settlement
diamonds distinguish hover, press and selection. The mouse uses a hand over
targets and a move cursor during pan. On touch, a tap selects and a hold reads
the name, control and population. State, RNG draw order, save schema, forecast
worker and replay stay as in `fd7d581b`.

#### Browser reference and follow-ups

The [browser atlas](../src/views/world-map/README.md) and
[approved Crown art](../docs/crown-modular-art-iteration.md) supply the art and
visual reference. The native raster is visually comparable at the same seed,
with the geography, material decisions and centre anchors shared. It samples
island land directly, uses a coarser routing grid and builds the landscape
from a subset of the browser placement passes. The exact browser relief joins,
city foundation exclusions, terrain transition profiles, distant scenery
scatter, and full LOD chain still need porting. The browser probe supplies a
reference capture for these comparisons.

Static water is present. Animated water, clouds, shadows, fog and wisps, and
their view-local graphics switches with a 30 fps cap, remain follow-ups.
The native atlas shows region and settlement identity, ownership, capitals,
Creep and roads. Hover and touch help add the current residents. The browser
crest still adds worker counts, active and potential Prestige, allegiance,
the normal and Force-adjusted holding thresholds, Force, Unrest years, and
Monster Strength. Stock coverage icons and transfer packets are also absent.

#### Verification

```powershell
. native/tools/env.ps1
foreach ($preset in 'optimized', 'optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & $game --smoke --seed 42
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}
node scripts/regional-presentation-browser-probe.mjs 42 --windowed
```

The existing connected interaction smoke exercises mouse and finger input at
1120 ? 640 and 640 ? 360. It checks hover, press, selection and touch help,
Crown city and road plans, compact LOD selection and texture release.
It compares the first restored map pixels with Motion on and off and verifies
identical atlas pixels after uploading the terrain again.

Both Windows presets passed all 52 CTests and the explicit seed-42 smoke.
Step parity matched 153 comparisons across 30 windows with zero masks.
Replay matched 252 browser checkpoints across 34 journals in three replay
modes, with 55 rejected actions leaving state unchanged. The browser probe
passed the seed-42 illustrated terrain and camera checks.

Use `--seed 42 --size <width> <height> --capture <folder>` with the control and
candidate games to capture each native size. The opening atlas is
`01-regional-map.png`. The candidate also captures `n04k-map-pressed.png`,
`n04k-map-selected.png` and the five-frame Practice Reform transition
`n04k-live-00.png` through `n04k-live-04.png`. The before/after folders and the
seed-42 browser image are under `artifacts/n04k/`.

#### Performance

Windows x64, i9-10900K, RTX 3080, Direct3D 11, MSVC `optimized`, vsync off.
Seven alternating `--bench 2400 <json> --long-benchmark` pairs compared the
1120 × 640 candidate with an unmodified build of `fd7d581b`. Each published to
second 32,192. The median frame p99 dropped from 2.494 to 2.313 ms and the
candidate was faster in six of seven pairs. All loaded scrubs reached present
within two harness frames. Three further candidate runs used 640 × 360.

| Window | Worker bake | Texture upload | Steady map draw p50 / p95 / p99 | Map texture payload |
| --- | ---: | ---: | ---: | ---: |
| 1120 × 640 | 234.39 ms | 2.35 ms | 0.049 / 0.068 / 0.095 ms | 8.89 MiB |
| 640 × 360 | 234.54 ms | 0.99 ms | 0.051 / 0.092 / 0.130 ms | 2.66 MiB |

The table reports medians across runs. Bake time covers CPU raster and layout
work after atlas decode. Upload and draw are main-thread SDL submission time.
Texture payload counts the uploaded terrain level and building atlas at
four bytes per pixel. It excludes the prepared CPU levels, driver storage and
the rest of the app's textures. These are Windows results. The Android package
stages the same WebP images, and Pixel memory and frame timing remain untested.
The runner and raw JSON are `artifacts/n04k/run-paired.ps1` and
`artifacts/n04k/paired-illustrated/`.

### N04m - Settlement crests and map readouts

On `t3/native-settlement-crests` from `93e5e0ca`. The native atlas shows
worker counts, ownership, and active territorial Prestige at overview scale.
Full crests add muted potential Prestige and the allegiance bar. Held regions
show the Force shield at the current threshold and the sword at the zero-Force
threshold. The Crown capital's finial follows its shield. Unrest shows the
remaining years, and Monster badges show Strength, the next target and its
Defense, and retained repel feedback. Mouse hover and touch hold explain the
readouts. Keyboard focus and presses have distinct outlines and fills.

The crest scale is fixed within each window size. Each unselected settlement
discloses its full crest when its footprint fits inside its region. This lets
the compact atlas disclose wider regions while narrow ones keep their compact
crests. The selected crest stays full at overview scale. The N04h label layout reserves
crest and Stock badge footprints alongside the map controls and legend.
Live changes ease on the same 265 ms interval as the map. A scrub cancels the
easing and draws the exact restored crest and map together. Motion Off snaps
Live readings too.

[The crest read model](src/ui/crest_model.cpp) reads the immutable displayed state. Stock coverage
uses installed recipes, eligible local and road-connected holders, and market
and allegiance rules. Selected settlements disclose exceptions. Transfer
packets use the retained Stock journal plus the Meal and current Moon migration
records, and follow the baked route where one is available. A Stock batch
overwritten on the following second cannot be recovered from that snapshot.
The browser recovers that tail by fetching and replaying an earlier boundary.
Native uses the retained records to preserve the scrub budget. Forecast storage,
RNG, save schema and simulation behavior are unchanged.

#### Reproduction

```powershell
. native/tools/env.ps1
foreach ($preset in 'optimized', 'optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & $game --smoke --seed 42
    & $game --settlement-smoke --seed 42 --size 1120 640
    & $game --settlement-smoke --seed 42 --size 640 360
    & $game --crest-smoke --seed 42 --size 1120 640
    & $game --crest-smoke --seed 42 --size 640 360
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}
```

The crest smoke compares the displayed readings with independently rebuilt
seed-42 state. At second 0 it checks player holding R12, Crown capital R10,
unheld R04 and Monster region R16. It checks a retained transfer at second 1,
Unrest in R20 at second 966, and the R16 repel at second 1584. Both sizes drive
SDL mouse, keyboard and finger input. The browser captures use ordinary New
Game with the seed set to 42. Captures and selector evidence are in
`artifacts/n04m/browser-seed-42/` and `artifacts/n04m/browser-oracle.json`.
The control captures are in
`artifacts/n04m/before/`, and the candidate captures are in `artifacts/n04m/after/`.

Both Windows presets passed 56/56 CTests. Each matched 153 step comparisons
across 30 windows with zero masks, plus 252 browser checkpoints across 34
journals in three replay modes and 55 unchanged rejections. The explicit
connected and settlement smokes and the repository's `npm run verify` passed.

#### Performance

Nine alternating `--size 1120 640 --bench 2400 <json> --long-benchmark` pairs
compared the final MSVC build with an unmodified build of `93e5e0ca`.
Windows x64, i9-10900K, RTX 3080, Direct3D 11, vsync off. All 18 runs
published through second 32,192. The table gives the median of each per-run
percentile. Control spread is the median absolute difference between
successive control runs.

| Metric | Control p50 / p95 / p99 (ms) | N04m p50 / p95 / p99 (ms) |
| --- | --- | --- |
| Frame | 2.085 / 2.471 / 2.841 | 2.095 / 2.509 / 2.971 |
| Loaded scrub to present | 2.089 / 2.471 / 2.957 | 2.098 / 2.533 / 3.011 |
| Crest model per scrub | | 0.025 / 0.028 / 0.042 |

Frame p99 stayed inside the 0.167 ms control spread. The paired p99 delta
was −0.040 ms. The 1,262 loaded candidate scrubs had a one-frame p99, matching
control, and all presented within two frames. Loaded scrub wall-clock p99 was
0.054 ms higher by the per-run medians. The paired delta was +0.153 ms against
0.145 ms control spread. The raw runs and runner are
`artifacts/n04m/paired-release/` and `artifacts/n04m/run-paired.ps1`.

**Cross-runtime handoff.** Both runtimes can read atlas values from a just-restored
snapshot and draw them with the map. Native avoids a second restore for recent
transfer packets, using the same journal the browser reads while scrub traffic
is suppressed. Consecutive Stock batches reproduce the retained-data gap.
Physical-device input and frame measurements remain open.

### N04l - Atlas fidelity and atmosphere

The native terrain worker joins painted relief by silhouette overlap, with
directional ridges and retries along the path when a piece fails to join.
Building bounds, town courts and approaches reserve dry terrain before
scenery placement. Atlas contact templates soften biome transitions. Bank
profiles follow the coast and river margins, and charcoal scenery scatters
among the distant ridges. Bone relief appears on exposed Creep edges and
fades with Live control changes. The browser captures still show differences
in the interiors, wetlands, city plans and road routes.

Terrain blends between five prefiltered levels from full size through 1/16.
Town sprites filter within each artwork frame, and the authored landmark
levels cover low, middle and high zoom. The stationary camera draws one
cached terrain blend. During zoom the renderer uses the active terrain pair.
Minimize and background release the terrain, sprite, water and sky textures
for re-upload on return.

Open **Graphics** beside **Motion** to switch Fog, Clouds, Cloud shadows,
Wisps and Water animation. All five start enabled. A switch applies on the
next draw, including at a held second. The cloud banks use the approved
browser paintings and share the absolute weather phase with the fog,
wisps and shadows. Water uses the ocean palette ramps and underlying drift
field. Disabling water selects the static zero-second atlas. Reduced Motion
sets the ambient phase to zero and snaps regional changes.

Ordinary weather samples run on a worker, with at most one sample in flight
and at least 34 ms between presentations. The weather can settle behind a
rapid scrub, while every requested restore draws the authoritative terrain,
settlement and road state as soon as that snapshot is available. The native
weather compositor uses a coarser lattice than the browser. The controls and
samples live in the view throughout the app session. GameState v53, RNG,
save formats, replay and forecasts are unchanged.

#### Verification

Run from the worktree root after linking the toolchain junction.

```powershell
. native/tools/env.ps1
node native/reference/trace.mjs
foreach ($preset in 'optimized', 'optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & $game --smoke --seed 42
    & $game --settlement-smoke --seed 42 --size 1120 640
    & $game --settlement-smoke --seed 42 --size 640 360
    & $game --interaction-smoke --seed 42 --size 1120 640
    & $game --interaction-smoke --seed 42 --size 640 360
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}
node scripts/regional-presentation-browser-probe.mjs 42 --windowed
```

The interaction smoke switches each setting during a paused scrub, verifies
the 30 Hz ceiling, compares reduced-motion and all-off water, and checks
pixel-exact restoration after toggling, rewinding and re-uploading the
textures. It compares the restored simulation digest with replay.
Both Windows presets passed 54 CTests, the explicit seed-42 smoke and
both settlement and interaction layouts. Each parity run matched 153 step
comparisons across 30 windows and 252 checkpoints from 34 replay journals.
The browser probe passed, including exact camera restoration.

The seed-42 matched comparisons are `artifacts/n04l/comparison-1120x640.png`
and `artifacts/n04l/comparison-640x360.png`. Full native screenshots are in
`before-*` and `final-composite/optimized/<size>/interaction/` under the same
folder. The browser reference uses the same opening and framing. The larger probe uses
its own camera and a natural-world fixture at viewed second 300.

#### Performance

The N04k control is the MSVC build of `93e5e0ca`. Use
`--bench 2400 <json> --long-benchmark` with and without `--no-map-effects`
on the candidate. The latter switch applies only to the benchmark.
The harness waits for the atlas before timing the loaded scrubs and reports
the cold bake separately. Earlier runs could begin a scrub while the larger
candidate atlas was still baking and include its first texture upload in the
timed frames.

Windows x64, i9-10900K, RTX 3080, Direct3D 11, MSVC `optimized`, vsync off.
Seven alternating control/off/on runs per mode at 1120 × 640 and three
alternating off/on runs per mode at 640 × 360 reached forecast second 32,192.
The table gives medians of per-run percentiles. Time is in milliseconds.
Texture payload counts resident SDL map textures at the held camera.

| Window and build | Frame p50 / p95 / p99 | Held map draw p50 / p95 / p99 | Worker bake | Upload | Texture MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1120 × 640 control | 2.004 / 2.382 / 2.823 | 0.047 / 0.065 / 0.089 | 236.40 | 2.27 | 8.89 |
| 1120 × 640 off | 2.172 / 2.589 / 2.825 | 0.054 / 0.080 / 0.107 | 535.11 | 1.34 | 3.05 |
| 1120 × 640 on | 2.089 / 2.414 / 2.605 | 0.052 / 0.071 / 0.115 | 551.10 | 1.43 | 3.18 |
| 640 × 360 off | 2.055 / 2.458 / 2.856 | 0.051 / 0.070 / 0.093 | 548.30 | 0.97 | 1.49 |
| 640 × 360 on | 2.128 / 2.704 / 3.073 | 0.054 / 0.095 / 0.142 | 542.48 | 1.06 | 1.62 |

With effects off, the median paired frame p99 delta was −0.285 ms against
a 0.364 ms control spread, measured as the median absolute difference between
successive controls. Every all-on run stayed below 4 ms at p99, with maxima of
3.468 ms at 1120 × 640 and 3.477 ms at 640 × 360. During loaded scrubs, map
submission p99 was 0.303 ms off and 0.405 ms on at 1120 × 640.

Loaded scrub-to-present p50 / p95 / p99 at 1120 × 640 was
2.011 / 2.468 / 2.823 ms on the control, 2.172 / 2.589 / 2.825 ms off
and 2.092 / 2.414 / 2.605 ms on. The median paired p50 increased by
0.146 ms off and 0.069 ms on. The median paired p95 and p99 stayed within
control spread or improved. Loaded scrubs took at most two harness frames
on the control and with effects off, and one frame with effects on.

The runner and 27 JSON reports are `artifacts/n04l/run-paired.ps1` and
`artifacts/n04l/paired-warm/`. Diagnostic samples that started during the
cold bake are in `artifacts/n04l/profile/`. `npm run verify` passed.

**Cross-runtime handoff.** Sampling decorations on a worker keeps the cost
off the native late-restore path. Carry the switch values, map identity and
viewed time together for each job so pause, rewind and device restoration
use coherent samples. Reuse the [native and browser map probes](../src/views/world-map/README.md)
to assess the effect of scheduling changes. A Pixel 6 Pro run should scope
the weather raster to a padded viewport first, then measure coarse
surfaces, cloud sampling at lower resolution, and fewer resident artwork
levels if memory or frame cost calls for it.

### N04n - Run time, outcome and restart

The shared survival strip reads the displayed snapshot's year, season and
tenures. It keeps the committed boundary visible alongside the viewed second
and shows the current generation's projected cause and year. The best year
seen during the session survives forecast replacement in presentation state.
The strip updates in the late restore pass, along with the graph and
settlement readout.

The viewed-time transport offers Hold and symmetric ±1× and ±256× notches.
Playback stops at the published bounds and restores through the same path as a
drag. Follow tracks the current forecast edge. A manual seek or speed change
detaches it, and Back to Live restores the decision boundary. The controls
share the mouse, keyboard and SDL finger input paths.

During succession, Advance Live confirms an explicit replay target. It
advances to the foreseen end when available, or towards the next year within
published coverage. Pending Vassal decisions use the existing resolution path.
Only a terminal Live state presents Game over or Dynasty complete
automatically. The player can dismiss to the history, reopen the result, or
confirm a fresh game. The outcome entrance follows Motion. The shell tracks
the saved second as well as the action count, so advancing without an action
counts as unsaved progress. Simulation rules, RNG streams, schemas and action
payloads are unchanged.

#### Reproduction

Use PowerShell from the worktree root after linking `native/.tools`.

```powershell
. native/tools/env.ps1
foreach ($preset in 'optimized', 'optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset --parallel 8
    ctest --preset $preset --output-on-failure --parallel 4
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & $game --smoke --seed 42
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
    foreach ($width in 1120, 640) {
        $height = if ($width -eq 1120) { 640 } else { 360 }
        $shots = "artifacts/n04n/$preset-$width"
        & $game --settlement-smoke --seed 42 --size $width $height
        & $game --crest-smoke --seed 42 --size $width $height
        & $game --interaction-smoke --seed 42 --size $width $height
        & $game --seed 42 --size $width $height --capture "$shots-standard"
        & $game --run-smoke --seed 42 --size $width $height --capture "$shots-run"
        & $game --run-smoke --load artifacts/n04n/last-tenure.json --size $width $height
        & $game --run-smoke --load artifacts/n04n/territorial-loss.json --size $width $height
    }
}
npm run verify
```

Run `node native/reference/trace.mjs` if the pinned parity corpus is absent.
The desktop verification used the captured corpus from a checkout at
`095521cb` with identical browser and reference sources. Generate the two
prepared starts from that corpus and the checked-in seed-1 opening.

```powershell
New-Item -ItemType Directory -Force artifacts/n04n | Out-Null
@'
const fs = require('node:fs');
const death = JSON.parse(fs.readFileSync('artifacts/native-reference/traces/seed-1-vassal-death/state-0.json'));
death.civilization.vassalLineage.tenuresRemaining = 1;
fs.writeFileSync('artifacts/n04n/last-tenure.json', JSON.stringify(death));
const territory = JSON.parse(fs.readFileSync('native/reference/fixtures/seed-1/state-0.json'));
for (const region of territory.world.regions) {
  if (region.controller === 'player') region.controller = 'frontier';
}
fs.writeFileSync('artifacts/n04n/territorial-loss.json', JSON.stringify(territory));
'@ | node
```

Seed 42 ends by Monster overrun at Year 177, second 5634. The Practice Reform
changes its foreseen end. The prepared final-tenure start ends at second 1
through the Life Map Advance, and the territory start ends at second 6
through Advance Live. The smoke compares committed states with authoritative
replay, checks stored-file and journal digests around browsing and restart
cancellation, and verifies that the new run starts at ten tenures.

The before captures are under `artifacts/n04n/before-1120x640/` and
`artifacts/n04n/before-640x360/`. The comparable opening and forecast views
are `01-regional-map.png` and `n04i-03-run-end.png`. The N04n captures include
the HUD, revised forecast, confirmed outcome, historical browsing and
restart confirmation under `artifacts/n04n/final-run-optimized-1120x640/` and
`artifacts/n04n/final-run-optimized-640x360/`.

Both optimized presets passed 56 CTests, the connected smoke, the settlement,
crest, interaction and run smokes at both sizes, and fresh standard captures
at both sizes. Step parity passed 30 windows and 153 comparisons with zero
masks per compiler. Replay parity passed 34 journals, 18 action kinds, 252
checkpoints and 55 rejections per compiler. The Windows input runs drove
mouse clicks, keyboard input and SDL finger events. `npm run verify` passed.

#### Frame measurements

Run `waffle_native_game.exe --size 1120 640 --bench 2400 <json> --long-benchmark`.
Seven alternating runs per build compared the MSVC candidate with a fresh
optimized `095521cb` control. Windows x64, Core i9-10900K, RTX 3080,
Direct3D 11, vsync off. All runs reached second 32,192. The table gives the
medians of per-run percentiles in milliseconds. Control spread is the median
absolute difference between successive control runs.

| Metric | Control p50 / p95 / p99 | Candidate p50 / p95 / p99 | Median paired delta | Control spread |
| --- | ---: | ---: | ---: | ---: |
| Frame time | 2.755 / 4.350 / 4.744 | 3.171 / 4.296 / 4.770 | +0.356 / +0.106 / +0.228 | 0.829 / 1.208 / 1.677 |
| Loaded scrub to present | 2.762 / 4.350 / 4.744 | 3.172 / 4.506 / 4.909 | +0.360 / +0.106 / +0.228 | 0.828 / 1.208 / 1.677 |

The median paired delta for each percentile stayed within control spread.
Both builds observed a maximum of two harness frames from input to present.
The late poll presents the HUD in the same frame as any restore ready at
that poll. The runner and raw data are `artifacts/n04n/run-paired.ps1` and
`artifacts/n04n/paired-text/`.

**Cross-runtime handoff.** The native transport uses the browser's split
between read-only viewing and explicit commitment. The survival strip shares
the late restore pass with the graph and retains its text nodes, so it has no
independent restore or extra layout pass. Keep the view-model snapshot and
terminal generation together when adding readings to either runtime.
[Timegraph guardrails](../docs/timegraph-optimisation-guardrails.md)

### N04o - Complete Shop transactions

Implementation on `t3/complete-shop-transactions` from `095521cb`. Open
**Life Map**, enter Practice Reform or Public Works, and choose a specialty.
Drag an offer or a board card onto a highlighted destination, or activate the
source and then the slot with a tap, Enter or Space. Practice offers support
insertion and specific replacement. The draft shows pending construction,
removed cards and the updated checkout quote. Select a removed card and an
available destination to recover it. A staged receipt can be returned, and
**Undo last edit** restores the setup before the most recent edit.

Review shows the full cost before submitting. Back returns to the draft and
**Clear draft** returns to the board and specialty at the original Live
boundary. The app validates edits on a detached simulation copy. A single
worker transaction validates and applies the staged browser journal payloads
at the held second. Rejection preserves the draft, Live state, journal and
forecast generation. The sim supplies read-only Practice and Structure board
queries. RNG, rule dispatch, schema and replay are unchanged.

The Life Map smoke uses the ordinary seed-42 Shop and browser fixtures for
Practice purchase, a paid Structure with relocation and demolition, slot
unlock and Currency rejection. The fixtures retain the original browser
payloads and run their checkout batches at a single second. The smoke compares
the UI journal, authoritative native replay and browser checkout state.

#### Windows verification

Run from the worktree root with the toolchain junction in place.

```powershell
. native/tools/env.ps1
node native/reference/trace.mjs
node native/src/tests/life_ui_fixture.mjs artifacts/n04o/exhibits
foreach ($preset in 'optimized', 'optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset --parallel 5
    ctest --preset $preset --output-on-failure
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & $game --smoke --seed 42
    foreach ($width in 1120,640) {
        $height = if ($width -eq 1120) { 640 } else { 360 }
        & $game --settlement-smoke --seed 42 --size $width $height
        & $game --crest-smoke --seed 42 --size $width $height
        & $game --interaction-smoke --seed 42 --size $width $height
        & $game --seed 42 --size $width $height --capture "artifacts/n04o/$preset-capture-$width"
        & $game --life-smoke artifacts/n04o/exhibits --seed 42 --size $width $height
    }
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}
```

Both presets passed 56/56 CTests, the seed-42 smoke, the settlement, crest and
interaction smokes at both sizes, and both shell captures. The Life Map smoke
passed at 1120 × 640 and 640 × 360 with mouse drag, keyboard activation and
SDL finger input. It checks cancel, invalid drop, rejected payment and failed
atomic checkout, then compares all four reference checkouts. Step parity
passed 30 windows and 153 comparisons with zero masks. Replay matched 34
journals, 18 action kinds and 252 checkpoints in three modes, plus 55
rejections. Physical Android input and performance remain open.

Use fresh directories for captures. Shop screenshots are in
`artifacts/n04o/before-1120`, `artifacts/n04o/before-640`,
`artifacts/n04o/verified-1120` and `artifacts/n04o/verified-640`.
The paired captures use `07-shop.png` for the opening layout and
`10-staged-purchase.png` for the staged board. The updated captures also show
Practice replacement in `04a-practice-replacement.png`, an active drag in
`16-structure-drag.png` and the full price in `09-purchase-confirmation.png`.

#### Frame measurements

Windows x64, i9-10900K, RTX 3080, SDL Direct3D 11, vsync off. Build
the control from `095521cb` in each preset. Alternate control-first and
candidate-first pairs of the following command, using a separate JSON path
for each run.

```powershell
& $game --size 1120 640 --bench 2400 $json --long-benchmark
```

All runs reached second 32,192. Entries are the medians of the per-run
percentiles. Spread is the median absolute difference between consecutive
control runs.

| Preset and metric | Control p50 / p95 / p99 (ms) | Candidate p50 / p95 / p99 (ms) | Control spread p50 / p95 / p99 (ms) |
| --- | --- | --- | --- |
| MSVC repeat, frame | 2.948 / 4.123 / 4.214 | 2.813 / 3.914 / 4.260 | 0.525 / 0.444 / 0.295 |
| MSVC repeat, loaded scrub to present | 2.958 / 4.129 / 4.307 | 2.828 / 3.914 / 4.260 | 0.537 / 0.430 / 0.295 |
| Clang, frame | 1.947 / 2.385 / 2.845 | 1.908 / 2.292 / 2.640 | 0.082 / 0.474 / 0.664 |
| Clang, loaded scrub to present | 1.947 / 2.385 / 2.845 | 1.913 / 2.292 / 2.742 | 0.092 / 0.474 / 0.664 |

The first seven MSVC pairs had lower candidate p99 medians (3.775 ms
against 3.944 ms for both metrics) and a +1.010 ms median paired p99
delta. In the 11-pair repeat, the paired p99 delta was +0.138 ms for both
metrics, within the 0.295 ms control spread. The seven Clang pairs had a
+0.213 ms paired p99 delta within the 0.664 ms spread. Loaded scrubs took at
most two frames. The raw reports are in `artifacts/n04o/paired` and
`artifacts/n04o/paired-repeat`.

### N04p - Actionable territorial inspection

Implemented on `t3/territorial-inspection` from `095521cb`. Open a home
settlement with eligible support and select **Garrison support** in Overview.
The chooser shows the current assignment, local Defense and holding Force,
neighbor Defense, and why unavailable neighbors are disabled. Eligible
neighbors are outlined on the atlas and can be selected there or in the
panel. The confirmation dispatches `settlementAssignGarrison` at the held
second with `regionId` and `targetRegionId`. Recalling support sends JSON
`null` for the target. Validation is shared with the existing action.

The two chevrons or `[` and `]` cycle through the viewed home settlements
in world order and preserve the selected tab and plot scope. Stock by Trait
discloses the named local and linked providers. Priced offers list Stock,
capacity, price and replenishment in the Overview and neutral storefronts.
Explicit ruin mode hides the active census, economy and boards. The ruin
landing shows the Monster's Strength, next target, Defense and retained repel
when occupied, and identifies the cleared site until it is restored.
Simulation rules, RNG, save schema, graph metrics and cohorts are unchanged.

**Cross-runtime handoff.** The seed-42 s 1584 reproduction in the
[coverage inventory](docs/coverage-inventory.md#southern-forest-population-finding)
is now covered by the connected smoke. The browser replay fixture also checks
eligibility and a Campaign-restored site. The native smoke saves the live
garrison journal and verifies both the browser-shaped payload and restored
digest. The read model uses the displayed snapshot directly during restore.

#### Verification

From the repository root with the shared toolchain junction in place. Use a
fresh `$out` directory for the shell captures. Generate the full reference
corpus with `node native/reference/trace.mjs` or reuse captures from the
matching browser baseline.

```powershell
. native/tools/env.ps1
$out = (New-Item -ItemType Directory "artifacts/n04p/check-$([DateTime]::UtcNow.Ticks)").FullName
node native/reference/territory-ui-fixture.mjs "$out/territory-save.json"
foreach ($preset in 'optimized', 'optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & $game --smoke --seed 42
    foreach ($size in @(@(1120, 640), @(640, 360))) {
        $w = $size[0]; $h = $size[1]
        & $game --settlement-smoke --seed 42 --size $w $h
        & $game --crest-smoke --seed 42 --size $w $h
        & $game --interaction-smoke --seed 42 --size $w $h
        & $game --territory-smoke "$out/territory-save.json" --seed 42 --size $w $h --capture "$out/${preset}-territory-$w"
        & $game --seed 42 --size $w $h --capture "$out/${preset}-shell-$w"
    }
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}
npm run verify
```

On each optimized preset, 56/56 CTests passed along with the connected smoke,
all four interaction smokes and both shell captures. Step parity passed 30
windows with 153 comparisons and zero masks. Replay matched 34 journals,
252 browser checkpoints in three replay modes and 55 rejection probes.
`npm run verify` passed.

Screenshots for the comparison use `artifacts/n04p/before-crest-{desktop,compact}/08-monster-repel.png`
and `artifacts/n04p/final-territory-optimized-{desktop,compact}/03-monster-ruin.png`.
The same territory directories include the named providers, priced offers,
storefront, restored settlement, support chooser, confirmation and result.
Touch coverage uses SDL finger events on Windows at both sizes. Physical
Pixel validation remains open.

#### Frame measurements

Windows x64, i9-10900K, RTX 3080, Direct3D 11, MSVC `optimized`, 1120×640.
The control was built from `095521cb`. Run both executables with
`--size 1120 640 --bench 2400 <json> --long-benchmark`. Seven pairs alternated
which build ran first. Each loaded forecast reached second 32,192. Values
are the medians of per-run percentiles in milliseconds.

| Reading | Control p50 / p95 / p99 | N04p p50 / p95 / p99 |
| --- | ---: | ---: |
| Frame | 2.558 / 3.515 / 4.075 | 2.669 / 3.687 / 4.338 |
| Loaded scrub to present | 2.561 / 3.515 / 4.075 | 2.670 / 3.687 / 4.338 |

Median paired deltas were +0.165 / +0.046 / +0.436 ms for frames and
+0.168 / +0.046 / +0.436 ms for loaded scrubs. Control spreads, measured as
median absolute differences between successive control runs, were
0.411 / 0.592 / 0.618 ms and 0.409 / 0.564 / 0.618 ms respectively.
Every final loaded scrub presented in one harness frame. The first paired
series had a p99 delta outside the control spread. Moving Stock details
to an on-demand read reduced median settlement model p95 from 0.055 to
0.036 ms. The runner and reports are in `artifacts/n04p/run-paired.ps1` and
`artifacts/n04p/paired-final/`.

### N04q - Vassal decision and succession sequence

**Paused for supervisor review.** The local implementation, Windows
verification and paired benchmarks finished before Cam's pause arrived.
Supervisor review and integration remain pending. On resume, review this
branch against the N04q scope and use the reproduction commands below
for any integration recheck. The control executable was removed and
the worktree has no running native game or demo.

Implemented on `t3/vassal-succession-sequence` from v1.1.85 (`4e5bb119`).
Open **Life Map** and enter a node. Select a choice, read its settlement,
cost, separate risk rolls and before-to-after estimates, then confirm.
Campaign and Crossroads present legal targets on the atlas. Crossroads
shows the proposed road before construction. The Vassal's portrait, EXP,
stats, held Heirlooms and Commission or Retinue stay visible in the Shop
and decisions. A queued level-up explains the entry gate and shows the
stat change before confirmation.

The session validates a staged batch on an isolated copy and publishes
the browser payloads at the held second. A timed decision then advances
to its pending boundary through replay and presents a calendar, Age,
Prestige and EXP recap. Delve identifies its elapsed time and returns to
the Shop. Retirement and death show the inheritance report before
successor selection or the existing run outcome. Native pending saves
resume automatically. The recap uses the saved journal to recover the
pre-confirmation state when available. A standalone imported snapshot
shows value changes from the saved point. The save schema, RNG draws and
simulation rules are unchanged.

#### Reproduction

Run from the repository root after linking the shared toolchain:

```powershell
. native/tools/env.ps1
node native/src/tests/life_ui_fixture.mjs artifacts/n04q/life
node native/src/tests/vassal_ui_fixture.mjs artifacts/n04q/vassal
node native/reference/territory-ui-fixture.mjs artifacts/n04q/territory.json
node native/reference/trace.mjs
foreach ($preset in 'optimized', 'optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & $game --smoke --seed 42
    foreach ($width in 1120, 640) {
        $height = if ($width -eq 1120) { 640 } else { 360 }
        $capture = "artifacts/n04q/$preset-$width"
        foreach ($smoke in '--settlement-smoke', '--crest-smoke', '--interaction-smoke', '--run-smoke') {
            & $game $smoke --seed 42 --size $width $height
        }
        & $game --life-smoke artifacts/n04q/life --seed 42 --size $width $height
        & $game --vassal-smoke artifacts/n04q/vassal --seed 42 --size $width $height --capture "$capture-vassal"
        & $game --territory-smoke artifacts/n04q/territory.json --size $width $height
        & $game --run-smoke --load artifacts/n04q/last-tenure.json --size $width $height
        & $game --run-smoke --load artifacts/n04q/territorial-loss.json --size $width $height
        & $game --seed 42 --size $width $height --capture "$capture-standard"
    }
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}
```

Build the prepared last-tenure and territorial-loss saves with the N04n
recipe above, writing to `artifacts/n04q/`. Use fresh capture directories.
Research and the Library, the shared inspector, and timegraph transport
work remain in their own items.

Both Windows presets passed 58 CTests and the play, settlement, crest,
interaction, run, prepared last-tenure, prepared territorial-loss, Life
Map, Vassal and territory smokes at the applicable sizes. Both standard
capture sizes completed on each compiler. Step parity passed 30 windows and
153 comparisons with zero masks. Replay matched 34 journals, 252 checkpoints
and 55 rejections in all three native replay modes on each compiler.
`npm run verify` passed.

The Vassal smoke drives 13 browser exhibits with SDL input. It checks each
authored payload and compares the native live digest and authoritative rebuild
with the browser result. It includes successor appointment, vault overflow,
loadout, a save after accepted Founding and a native reload during a Delve.
The captures use Direct3D 11 at 1120×640 and 640×360. Comparable before and
after sequences are `artifacts/n04q/before-1120/`, `artifacts/n04q/before-640/`,
`artifacts/n04q/verified-life-1120/` and `artifacts/n04q/verified-life-640/`.
Decision and succession captures are in `artifacts/n04q/verified-vassal-1120/`
and `artifacts/n04q/verified-vassal-640/`. Android device validation was
outside this pass.

#### Frame measurements

Run each build with `--size 1120 640 --bench 2400 <json> --long-benchmark`.
Nine final pairs alternated the MSVC candidate and an optimized
`4e5bb119` control with the same executable basename. Windows x64,
Core i9-10900K, RTX 3080, Direct3D 11, vsync off. Each run reached second
32,192. The table gives the median of each run's percentiles in milliseconds.
Control spread is the median absolute difference between successive controls.

| Metric | Control p50 / p95 / p99 | Candidate p50 / p95 / p99 | Median paired delta | Control spread |
| --- | ---: | ---: | ---: | ---: |
| Frame time | 3.884 / 4.774 / 5.133 | 2.961 / 4.234 / 5.154 | −0.203 / −0.326 / −0.548 | 0.285 / 0.680 / 0.918 |
| Loaded scrub to present | 3.947 / 4.774 / 5.133 | 2.961 / 4.234 / 5.154 | −0.266 / −0.326 / −0.202 | 0.248 / 0.680 / 0.918 |

All final percentiles were within the control spread. The candidate's
loaded scrubs presented in one harness frame. Shared-machine p99 frame
times ranged from 3.24 to 27.44 ms on control and 3.34 to 7.83 ms on
candidate, so the measurements do not establish a speedup. Earlier paired
runs exceeded the p99 spread while the quick atlas Reform built an unused
recap and the scheduler ran inside scrubs. The final path skips that recap
and only schedules resolutions from Live. Raw reports are
`artifacts/n04q/bench-{13..21}-{control,candidate}.json`. The earlier
samples are preserved in the same directory.

**Cross-runtime handoff.** Both runtimes preserve the confirm boundary
before advancing the clock and can rebuild the resolved state from the
same browser actions. The native app keeps the recap outside the save
schema and reconstructs its pre-confirmation readings from the saved
journal on resume. The Vassal smoke exercises that boundary using
browser-generated fixtures, including a Delve saved mid-resolution.

### N04r - Research and card consequences

**Supervisor integration (v1.1.87).** Merged with N04q and N04s. The merged tip passed the full two-compiler matrix, including this item's smokes. The paired frame benchmark of the merged tip is in the Handoff.

Originally paused WIP. On `t3/research-card-consequences` from `4e5bb119` (v1.1.85). Use the
Research HUD button on the atlas or Life Map to open the Library. It reads the
viewed second and shows unlock thresholds, natural Practice offer chances and
the next milestone. Search combines with class pool, card type, Trait and
availability filters. Locked cards can still be inspected.

Select a Structure or Practice on a settlement board or in a Shop, then choose
**Inspect card**. A Library card opens the same inspector directly. Its compact
layout fills the safe area. The inspector uses captured definitions and existing
art, including the resource icons already loaded for settlement crests. It
shows Charge, construction cycles, resource inputs and the keyword glossary.
Installed Practices show paired Output and Capacity fittings and their sources.

In a construction Shop, hover an offer or a valid destination, or stage a
change. The Shop lists affected installed Practices and distinguishes immediate
changes at checkout from support after completion. This evaluates a detached
tableau at the held settlement's conditions. Other unfinished Structures retain
their current construction status. Shop and Reform quotes use years, moons and
phases. Shop cards and totals use the hourglass and resource icons and show
blocked quote reasons.

The Shop and Research reading share the existing tier and natural offer rules.
The same Stock multiplier evaluator produces simulation values and the inspection
ledger. Library, inspection and draft previews leave Live, RNG, journal, state
schema and replay intact. The native presentation work leaves the browser
entry points and captured definitions independently runnable.

**Cross-runtime handoff.** The [Research fixture](reference/research-ui-fixture.mjs)
uses the browser's second runner and Observation to cross each tier threshold
from one Research below it. The native smoke restores the same activation
second and checks the HUD, Library and authoritative digest. The Shop smoke
uses the existing browser public works exhibit to show the Leaking Granary's
capacity contribution disappearing before checkout and verifies the exact
checkout journal and replay.

#### Reproduction

From the worktree root in PowerShell. Use fresh capture directories for each run.

```powershell
. native/tools/env.ps1
node native/reference/trace.mjs
node native/reference/research-ui-fixture.mjs artifacts/n04r/fixtures
node native/src/tests/life_ui_fixture.mjs artifacts/n04r/fixtures/life
node native/reference/territory-ui-fixture.mjs artifacts/n04r/fixtures/territory.json
foreach ($preset in 'optimized', 'optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure --parallel 4
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & $game --smoke --seed 42
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
    foreach ($width in 1120, 640) {
        $height = if ($width -eq 1120) { 640 } else { 360 }
        $shots = "artifacts/n04r/$preset-$width"
        & $game --settlement-smoke --seed 42 --size $width $height --capture "$shots-settlement"
        & $game --crest-smoke --seed 42 --size $width $height
        & $game --interaction-smoke --seed 42 --size $width $height
        & $game --run-smoke --seed 42 --size $width $height
        & $game --life-smoke artifacts/n04r/fixtures/life --seed 42 --size $width $height --capture "$shots-life"
        & $game --territory-smoke artifacts/n04r/fixtures/territory.json --seed 42 --size $width $height
        & $game --seed 42 --size $width $height --capture "$shots-standard"
        & $game --research-smoke --seed 42 --size $width $height --capture "$shots-research"
        foreach ($tier in 'silver', 'gold', 'diamond') {
            & $game --research-smoke --load "artifacts/n04r/fixtures/research-$tier.json" --size $width $height
        }
        & $game --run-smoke --load artifacts/n04r/fixtures/last-tenure.json --size $width $height
        & $game --run-smoke --load artifacts/n04r/fixtures/territorial-loss.json --size $width $height
    }
}
npm run verify
```

Generate `last-tenure.json` and `territorial-loss.json` using the prepared
starts recipe in [N04n](#reproduction-1), directing its output to
`artifacts/n04r/fixtures/`.

Both Windows presets passed 58 CTests each and the explicit smokes and captures
above at 1120 × 640 and 640 × 360. Both matched 30 step windows (153 comparisons,
zero masks), 34 journals (252 browser checkpoints in three replay modes), and
55 rejections without state changes. The prepared Observation activation took
99 to 100, 499 to 500, and 1999 to 2000 Research at second 1. The native HUD
followed each threshold on restore and returned to the earlier reading on Live.
Inspection, hover, staged construction and preview restores passed the digest
and journal checks. Command transcripts are in `artifacts/n04r/optimized-final.txt`,
`artifacts/n04r/optimized-clang-final.txt`, and `artifacts/n04r/parity-verification.txt`.

The 1120 and 640 captures are under `artifacts/n04r/`. Compare
`before-1120/04-practice-inspection.png` and `before-640/04-practice-inspection.png`
with `capture-1120/05-settlement-inspector.png` and
`capture-640/05-settlement-inspector.png`. Each `capture-<width>/` folder also
contains `02-research-library.png`, `03-research-filtered.png`, and
`04-library-inspector.png`. The Shop comparisons use
`before-shop-<width>/17-demolition.png` and `shop-capture-<width>/17-demolition.png`.
The latter folders include `15c-hover-consequences.png` for the hovered
replacement. The Silver change is in `optimized-<width>-final-silver/06-threshold-transition.png`.

#### Resume from the pause

The optimized build and Windows smoke evidence are available at this checkpoint.
The pause stopped the fresh `4e5bb119` control build and the repository-wide
browser verifier. The control build was removed. Preliminary timing reports
are exploratory, and the exact-base frame and loaded-scrub budget is still
open. On resume, build one fresh optimized control from `4e5bb119`, alternate
control and candidate at 1120 × 640 with `--seed 42 --bench 2400 <json>
--long-benchmark`, and compare against the control spread. Finish
`npm run verify` before integration. The coverage inventory records the
remaining Life Map decision icon treatment and settlement-board art details.
Physical Android validation is also open.

### N04s - Time inspection controls

**Supervisor integration (v1.1.87).** Merged with N04q and N04r. The merged tip passed the full two-compiler matrix, including this item's smokes. The paired frame benchmark of the merged tip is in the Handoff.


Paused at Cam's request. The Sun/Moon wheels and reference, tenure focus
and history markers, series chooser and legend, and opt-in SDL timeline audio
are implemented. The last edit moves the rotating wheel artwork to the
existing SDL card atlas and retains the RmlUi controls and text. This is a
presentation change intended to reduce the work done on each restored frame.
The paused tree builds with `cmake --build --preset optimized --parallel 5`.

The next step is to run the inspection smoke and inspect captures at
1120 × 640 and 640 × 360, including the atlas after a render-device reset.
Then rebuild `optimized-clang`, run the verification matrix and alternate
final `optimized` runs against a fresh `4e5bb119` control. The final frame
budget is open. The benchmark and verification figures below are from the
earlier RmlUi wheel renderer.

Implementation on `t3/native-time-inspection-controls` from `4e5bb119`
(v1.1.85). Drag either face clockwise to move forward or counterclockwise
to rewind. A turn of the Sun is one year and a turn of the Moon is one Moon
cycle. Tap a side or focus a face and use the arrow keys for one season or
phase. Tap the Moon centre or **Moon** to read all six phases. The current
phase is marked. Each reading shows Civilization totals from the viewed
snapshot's current Moon when resolved, otherwise the previous Moon.

**Tenure** focuses the Vassal at the viewed second. The adjacent chevrons
select the previous or next recorded tenure, and the tenure button restores
the full plot. Gold life-event pins show persisted labels and seek to their
exact seconds. An open tenure uses the current forecast up to its first
published end marker. Focus follows the committed Vassal ID across a
decision. All time controls use the N04n request and the final poll before
drawing, with generation checks at the restore boundary.

**Series** combines groups and individual series. Civilization and local
inspection keep independent choices during the app session. The legend
pages through selected traces. The plot keeps both time lanes, and each
trace has its own scale. Hover reads values for the visible legend page,
and selecting a legend entry opens its help. Housing, residency, staffing,
local holding and Chaos use existing summary fields and the same chart
pyramid. The chart reuses the current block's bands for byte-identical
successive site summaries. Each published second remains available for
exact reads and restores.

**Sound Off** is the default. The SDL stream samples the browser's
24-second score against the viewed transport, including reverse and fast
play. Hold, a pending restore, hidden windows and menus pause and clear
the queue. A device-added event can reopen an enabled stream. The game uses
the shared browser sprite sheet for wheel and phase art. The new controls
are presentation-only and use the existing simulation, RNG, journal,
save formats and replay.

#### Verification

Run from the worktree root in PowerShell after creating the toolchain junction.
Use fresh capture directories. The two-tenure fixture rebuilds the browser's
existing successor scenario at the second Vassal's appointment. The smoke
checks Moon totals, forward and reverse pointer scrubs, Hold, keyboard
steps, two independent sets of series, legend help, tenure pins, replay
equality, forecast generation replacement while focused and dummy audio
device recovery.

```powershell
. native/tools/env.ps1
$d = 'artifacts/n04s'
node native/reference/trace.mjs
node native/reference/time-inspection-fixture.mjs "$d/time-inspection.json"
node native/src/tests/life_ui_fixture.mjs "$d/life"
node native/reference/territory-ui-fixture.mjs "$d/territory.json"
# Prepare last-tenure.json and territorial-loss.json with the N04n recipe.
foreach ($preset in 'optimized', 'optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset --parallel 5
    ctest --preset $preset --output-on-failure --parallel 4
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & $game --smoke --seed 42
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
    foreach ($width in 1120, 640) {
        $height = if ($width -eq 1120) { 640 } else { 360 }
        $shots = "$d/tuned-$preset-${width}x${height}"
        & $game --settlement-smoke --seed 42 --size $width $height
        & $game --crest-smoke --seed 42 --size $width $height
        & $game --interaction-smoke --seed 42 --size $width $height
        & $game --run-smoke --seed 42 --size $width $height
        & $game --life-smoke "$d/life" --size $width $height
        & $game --territory-smoke "$d/territory.json" --size $width $height
        & $game --run-smoke --load "$d/last-tenure.json" --size $width $height
        & $game --run-smoke --load "$d/territorial-loss.json" --size $width $height
        & $game --seed 42 --size $width $height --capture "$shots-standard"
        & $game --time-inspection-smoke --load "$d/time-inspection.json" --size $width $height --capture "$shots-inspection"
    }
}
npm run verify
```

Before the final atlas edit, both presets passed 59 CTests, including the
two new inspection smokes. Each preset passed 30 step windows and 153
comparisons with zero masks, plus 34 journals, 252 checkpoints and 55
rejections. The earlier two-size Windows smoke matrix and captures passed.
The comparable seed-42 screenshot is `01-regional-map.png` in
`artifacts/n04s/before-1120x640` and `artifacts/n04s/before-640x360`,
and in `artifacts/n04s/tuned-optimized-1120x640-standard` and
`artifacts/n04s/tuned-optimized-640x360-standard`. The matching
`-inspection` directories contain Moon reference, local series, legend
help, tenure focus and full timeline captures.

#### Frame measurements

Build the base revision `4e5bb119` and the candidate with `optimized`.
Alternate their `waffle_native_game.exe` at 1120 × 640 using
`--size 1120 640 --bench 2400 <json> --long-benchmark`. Seven pairs ran
with other workers active. The table shows medians of per-run percentiles
in milliseconds. Control spread is the median absolute difference between
successive control runs.

| Measurement | Control p50 / p95 / p99 | N04s p50 / p95 / p99 | Median paired delta | Control spread |
| --- | ---: | ---: | ---: | ---: |
| Frame | 4.395 / 5.620 / 5.987 | 4.823 / 6.186 / 6.905 | +0.431 / +0.393 / +0.920 | 0.463 / 2.264 / 6.564 |
| Loaded scrub to present | 4.395 / 5.672 / 6.252 | 4.823 / 6.186 / 6.905 | +0.429 / +0.393 / +0.920 | 0.489 / 2.238 / 6.432 |

All 625 candidate and 670 control loaded scrubs presented in one frame.
Median 1,000-year replacement time was 447 ms control and 444 ms candidate.
The candidate range was 338–468 ms. Every run reached second 32,192.
Forecast storage was byte-identical at 212,391,143 charged bytes across
both generations. The candidate's current chart cache was 18.4 MiB
(6.7 MiB control). The narrower settlement-summary path lowered candidate
summary transfer p95 from 0.772 ms in the initial pairs to 0.497 ms in the
tuned pairs. Raw reports and the launcher are in `artifacts/n04s/paired-tuned`
and `artifacts/n04s/bench-paired.ps1`.

A quieter seven-pair repeat before the atlas edit measured frame medians
of 2.696 / 3.035 / 3.279 ms control and 2.997 / 3.556 / 3.896 ms candidate.
Loaded scrub medians were 2.696 / 3.035 / 3.279 ms control and
3.029 / 3.556 / 3.896 ms candidate. The median paired frame deltas
(+0.278 / +0.260 / +0.611 ms) exceeded the control spread
(0.152 / 0.239 / 0.294 ms). All 659 loaded candidate scrubs presented in
their requesting frame. The 1,000-year replacement median was 282 ms.
The quieter reports are in `artifacts/n04s/paired-review`.

**Cross-runtime handoff.** The existing [timegraph guardrails](../docs/timegraph-optimisation-guardrails.md)
and [browser restore measurements](../docs/research/timegraph-performance-implementation.md)
informed the use of immutable viewed snapshots, every-second summaries and
published bounds. The native graph now has a second UI input for the same
priority restore. The successor scenario exercises a cancelled request
before a forecast-generation change. The new series can reuse existing
summary aggregates without increasing forecast payload size.

### N04t - Recover the wave 4 frame budget

The Windows target was the seven-pair loaded scrub workload from N04s, with
`95454110` (v1.1.87) as the starting point and `4e5bb119` as the control.
Every measured frame starts before the input request and ends after
`SDL_RenderPresent`. Only frames during replacement forecasting enter the
frame distribution. Loaded scrub latency spans the actual request and first
present of the restored snapshot. The 2,400 argument is a frame limit.

#### Attribution

The original seven MSVC pairs in `artifacts/int-n04qrs/bench-merged` in the
supervisor checkout gave the following median paired p50 deltas.

| Boundary | Wave 4 minus control (ms) |
| --- | ---: |
| Whole loaded frame | +0.2354 |
| Prepare view, render and present | +0.1926 |
| Summary transfer and chart accumulation | +0.0405 |
| Difference after the above two median deltas | +0.0023 |

The last row includes percentile arithmetic. The following timings are
diagnostics on v1.1.87, independent of the uninstrumented acceptance runs.
Timers around view calls, SDL submission, presentation and RmlUi's
`FormattingContext::FormatIndependent` sampled only loaded frames. Three
rounds compared the complete view with five CSS visibility variants, in
forward/reverse/forward order. Hiding a group also changes its parent's
layout and can hide controls shared with the older release. Group formatting
timers include repeated shrink-to-fit measurement. Their values overlap.

| Element or call | Loaded p50 (ms) | Observation |
| --- | ---: | --- |
| Final RmlUi update including layout | 1.423 | Hiding all sampled wave 4 controls lowered this to 1.154. |
| Sun/Moon group layout | 0.095 | Two label writes/frame at the median. Label update code took 0.0007 ms and three SDL sprite draws took 0.0014 ms. |
| Navigation and series row layout | 0.155 / 0.079 | Hiding tenure navigation, Moon and Sound brought the rows to 0.101 / 0.040 ms. |
| Research HUD layout | 0.070 | Header-controls formatting fell from 0.301 to 0.186 ms with the button hidden. Research refresh itself took 0.0009 ms. |
| Legend layout | 0.006 | Menu rebuilds were already gated on changed selections. |
| Survival strip layout | 0.221 | This strip existed in the control. Its refresh still wrote Advance Live's display on each scrub. |
| Document ID lookup inside view calls | 0.205 | 45 breadth-first searches/frame at the median. The tree included closed panels. |
| Closed Vassal screen, cards layer, series menu, Moon report | 0.000 | No independent formatting calls on these hidden roots in the measured view. |
| RmlUi render / SDL present | 0.405 / 0.385 | Absolute phase costs. Neither individually explains the original render/present delta. |

The profiler patch, ablation launcher and instrumented JSON are in
`artifacts/n04t/profile-change.txt`, `artifacts/n04t/instrument.py`,
`artifacts/n04t/layout_probe.py`, `artifacts/n04t/jobs.py` and
`artifacts/n04t/profile`. Timing and hide controls were removed for the
shipping binaries.

#### Changes and results

The right-aligned header and navigation toolbars use the available width.
RmlUi can lay out their buttons directly, and unused row space passes input
through to the underlying control. The two fixed-width calendar faces have
a definite group width. View lookups reuse RmlUi observer pointers until the
corresponding elements are destroyed. Advance Live updates its display
only when its visibility changes.

Each 16-second regional block now shares the preceding block's record when
all 14 first/last/min/max bands match exactly. The same rule applies at
coarser levels. Each region and block retains a direct index, and a partial
leaf stays readable as it fills. The first implementation grew contiguous
record vectors and copied them during transfer. Its seven-pair summary p99
delta was +0.374 ms. Pages of 128 records removed those large copies.
Exact per-second lookups still read the forecast summaries.

Seven fresh pairs ran sequentially on Windows x64, MSVC optimized, D3D11,
1120 × 640. Each cell lists p50 / p95 / p99 in milliseconds. Control and
candidate columns are medians of per-run percentiles. Paired delta is the
median of candidate minus its matched control. Control spread is the median
absolute difference between successive controls.

| Metric | Control | N04t | Paired delta | Control spread |
| --- | ---: | ---: | ---: | ---: |
| Frame | 2.685 / 3.012 / 3.471 | 2.414 / 2.972 / 3.524 | −0.304 / −0.116 / −0.247 | 0.115 / 0.194 / 0.790 |
| Loaded scrub to present | 2.688 / 3.012 / 3.471 | 2.414 / 2.972 / 3.524 | −0.304 / −0.116 / −0.247 | 0.118 / 0.194 / 0.790 |
| Render and present | 2.542 / 2.832 / 3.291 | 2.280 / 2.808 / 3.341 | −0.275 / −0.136 / −0.241 | 0.086 / 0.142 / 0.769 |
| Summary transfer | 0.116 / 0.164 / 0.210 | 0.121 / 0.169 / 0.199 | +0.009 / +0.017 / −0.004 | 0.006 / 0.016 / 0.044 |

Every one of the 819 candidate and 726 control scrubs presented in the
requesting frame. Every replacement reached second 32,192. Replacement
forecast medians were 285.3 and 284.7 ms respectively. Current chart storage
fell from 19,289,320 to 8,054,128 bytes (control 7,010,808). Forecast-charged
storage remained 212,391,143 bytes. The final paired frame deltas meet the
control-spread target at all three percentiles. Tails varied more than the
median. Summary transfer still has a small positive p50/p95 delta.

The intermediate UI-only pairs are in `artifacts/n04t/ui-pairs`, the
contiguous-record experiment in `artifacts/n04t/final-pairs`, and the
selected, uninstrumented build in `artifacts/n04t/paged-pairs`.

#### Reproduction

Run from the task worktree root in PowerShell. The existing control is
launched from its own build directory. Odd pairs run control then candidate.
Even pairs reverse that order. Run benchmarks with builds and tests idle.

```powershell
. native/tools/env.ps1
$d = (Resolve-Path artifacts/n04t).Path
$control = (Resolve-Path ../ctl-4e5bb119/native/build/optimized).Path
$candidate = (Resolve-Path native/build/optimized).Path
$out = New-Item -ItemType Directory "$d/repeat-pairs"
foreach ($i in 1..7) {
    $order = if ($i % 2) { 'ctl','cand' } else { 'cand','ctl' }
    foreach ($name in $order) {
        $build = if ($name -eq 'ctl') { $control } else { $candidate }
        Push-Location $build
        .\waffle_native_game.exe --size 1120 640 --bench 2400 "$out/$name-$i.json" --long-benchmark *> "$out/$name-$i.log"
        Pop-Location
    }
}
```

The two prepared run starts follow the N04n recipe with the output directory
changed to `artifacts/n04t`. The step and replay checks used the matching
supervisor corpus (read-only traces and windows, replay output local to this
checkout). A fresh corpus can be generated with
`node native/reference/trace.mjs`. Use fresh capture directories.

```powershell
$d = 'artifacts/n04t'
node native/src/tests/life_ui_fixture.mjs "$d/life"
node native/reference/territory-ui-fixture.mjs "$d/territory.json"
node native/src/tests/vassal_ui_fixture.mjs "$d/vassal"
node native/reference/research-ui-fixture.mjs "$d/research"
node native/reference/time-inspection-fixture.mjs "$d/time-inspection.json"
foreach ($preset in 'optimized','optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & $game --smoke --seed 42
    foreach ($w in 1120,640) {
        $h = if ($w -eq 1120) { 640 } else { 360 }
        foreach ($mode in 'settlement','crest','interaction','run','research') {
            & $game "--$mode-smoke" --seed 42 --size $w $h
        }
        & $game --life-smoke "$d/life" --size $w $h
        & $game --territory-smoke "$d/territory.json" --size $w $h
        & $game --vassal-smoke "$d/vassal" --size $w $h
        foreach ($tier in 'silver','gold','diamond') {
            & $game --research-smoke --load "$d/research/research-$tier.json" --size $w $h
        }
        & $game --time-inspection-smoke --load "$d/time-inspection.json" --size $w $h
        foreach ($start in 'last-tenure','territorial-loss') {
            & $game --run-smoke --load "$d/$start.json" --size $w $h
        }
        & $game --seed 42 --size $w $h --capture "$d/after-$preset-$w"
    }
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}
```

Both optimized presets passed 63/63 CTests and all 33 explicit verification
commands per compiler. Step parity covered 30 windows and 153 comparisons
with zero masks. Replay covered 34 journals, 18 action kinds, 252 checkpoints
and 55 expected rejections. Repository-wide `npm run verify` passed in a
disposable checkout with the native edits applied. The log is in
`artifacts/n04t/root-verify.log`. The exact native invocations and results are
in `artifacts/n04t/verify-optimized` and `artifacts/n04t/verify-optimized-clang`.

At each size and on both compilers the opening atlas, settlement, local
belief graph, run end and title matched their compiler's before captures
pixel-for-pixel. Of 26 standard captures, 15 were identical at 1120 and 18
at 640 on each compiler. The remaining differences include live animation,
forecast progress, toast expiry and save timestamps. The MSVC before set is
in `artifacts/n04t/before-1120` and `artifacts/n04t/before-640`. The Clang
before set is the supervisor's v1.1.87 integration capture.

For an additional comparison of the affected controls, rerun these MSVC
smokes at each size with a fresh capture destination.

```powershell
& "$candidate/waffle_native_game.exe" --time-inspection-smoke --load "$d/time-inspection.json" --size $w $h --capture "$d/panels-time-$w"
& "$candidate/waffle_native_game.exe" --research-smoke --seed 42 --size $w $h --capture "$d/panels-research-$w"
```

All 20 panel captures matched the v1.1.87 integration images pixel-for-pixel,
including both wheel and legend controls, tenure focus, the Research Library
and the two card inspector entry points.

**Cross-runtime handoff.** The browser guardrails and restore measurements
require a single presented second across the plot, map and settlement. The
native optimization preserves both pre-draw restore polls. Exact sharing of
identical regional envelopes is reusable where a chart retains many series.
The toolbar measurement and breadth-first ID lookup costs are specific to
RmlUi. Browser implementation, simulation, RNG, schemas, replay ordering
and Android hardware measurements are outside this pass.

### N04v - Shell, saves, help and onboarding

Implemented on `t3/shell-saves-help-onboarding` from `96923091` (v1.1.88).
Save & menu pauses the current screen and selection. Continue restores the
same inspection, including a held preview. Focus loss and graphics recovery
give visible feedback. Background suspension cancels forecast work and
restores the held second within the replacement forecast's available range.

The first safe dirty frontier after the 20-second interval starts an
asynchronous autosave of the immutable committed state, replay base and
journal. The last successful write appears in the utility rail and pause
menu. If a slot write fails, retry and portable export remain available.
A failed save when closing the window keeps the run open for recovery.
The SDL picker exports native v1 backups and accepts those backups, browser
runner v33 JSON, and raw GameState v53 JSON for generated regional worlds.
Import replays the save before enabling the three manual destinations, with
confirmation for occupied slots. Graphics switches and Motion are stored
separately in device preferences. Timeline sound starts off.

The new-game opening waits for the full forecast and prepared atlas. The
player can cancel loading or retry a failed launch. The five-second reveal
traverses the read-only timeline, stops at the published outcome and points
to the founder introduction and the Moon reference. Skip and Reduced Motion
open the outcome directly. Viewed settlement and population totals use the
same snapshot as atlas ownership. The settlement header reserves separate
rows for its time and Overview navigation. Card and readout help pins share
one scrollable glossary and restore focus when dismissed.

The changes are in the app save, shell, input and presentation layers. Core
rules, seeds, GameState v53, native save v1, action payloads and authoritative
replay are unchanged. The browser opening's complete-forecast gate and
five-second tour carry over to native presentation. Both same-frame restore
polls remain in place.

#### Reproduce the Windows shell checks

Run from the repository root with the two optimized native presets built.
Use a fresh capture directory per preset and size. The second process reads
the preferences written by the first. The scripted save test passes the file
picker's result to the shell directly. The operating system dialog, physical
Android lifecycle and a real GPU device loss still need manual verification.

```powershell
foreach ($preset in 'optimized','optimized-clang') {
    $game = "native/build/$preset/waffle_native_game.exe"
    foreach ($width in 1120,640) {
        $height = if ($width -eq 1120) { 640 } else { 360 }
        $shots = "artifacts/n04v/$preset-shell-$width"
        & $game --shell-smoke --seed 42 --size $width $height --capture $shots
        & $game --shell-preferences --seed 42 --size $width $height --capture $shots
    }
}
```

#### Verification and captures

From the root, run the native prerequisites and fixture generators, then
exercise each optimized preset. The last-tenure and territorial-loss fixtures
use the N04n recipe. The step and replay corpus came from the N04t checkout
with identical browser model and native reference sources.

```powershell
$d = 'artifacts/n04v/fixtures'
node native/src/tests/life_ui_fixture.mjs "$d/life"
node native/src/tests/vassal_ui_fixture.mjs "$d/vassal"
node native/reference/territory-ui-fixture.mjs "$d/territory.json"
node native/reference/research-ui-fixture.mjs "$d/research"
node native/reference/time-inspection-fixture.mjs "$d/time-inspection.json"
. native/tools/env.ps1
$env:SDL_RENDER_DRIVER = 'direct3d11'
foreach ($preset in 'optimized','optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure --parallel 4
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & $game --smoke --seed 42
    foreach ($w in 1120,640) {
        $h = if ($w -eq 1120) { 640 } else { 360 }
        $shots = "artifacts/n04v/$preset-complete"
        foreach ($mode in 'settlement','crest','interaction','run','research') {
            & $game "--$mode-smoke" --seed 42 --size $w $h
        }
        & $game --seed 42 --size $w $h --capture "$shots/capture-$w"
        & $game --life-smoke "$d/life" --seed 42 --size $w $h
        & $game --vassal-smoke "$d/vassal" --seed 42 --size $w $h
        & $game --territory-smoke "$d/territory.json" --seed 42 --size $w $h --capture "$shots/territory-$w"
        & $game --time-inspection-smoke --load "$d/time-inspection.json" --size $w $h
        foreach ($tier in 'silver','gold','diamond') {
            & $game --research-smoke --load "$d/research/research-$tier.json" --size $w $h
        }
        foreach ($start in 'last-tenure','territorial-loss') {
            & $game --run-smoke --load "$d/$start.json" --size $w $h
        }
    }
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}
```

Both optimized presets passed 65 CTests and 35 explicit Windows runs,
including the separate preference-restart process at each size.
Step parity covered 30 windows and 153 comparisons with zero masks per
compiler. Replay matched 34 journals, 18 action kinds, 252 checkpoints in
three modes and 55 rejections. The shell scenario induces an atomic write
failure, retries it, exports and imports a native backup, validates a
browser runner journal, and tests replacement confirmation. It compares
the restored journal and digest with replay after a committed founder choice
while the player views a different second.

MSVC before captures are in `artifacts/n04v/before-1120x640` and
`artifacts/n04v/before-640x360`. Candidate captures and logs are under
`artifacts/n04v/optimized-complete` and
`artifacts/n04v/optimized-clang-complete`. Compare the 640 × 360 garrison picker
in `before-territory-640x360/06-garrison-choices.png` and
`optimized-complete/territory-640/06-garrison-choices.png` relative to that
artifact root. The shell captures include pause, lifecycle recovery, nested
glossary, failed save, import destination, graphics settings, opening retry,
guided reveal, foreseen outcome, founder introduction and recovered settings
in the second process.

#### Paired frame measurements

Seven alternating MSVC optimized pairs, 1120 × 640 with D3D11, compared
N04v with an independent clean build of `96923091`. Each binary runs
`waffle_native_game.exe --size 1120 640 --bench 2400 <report.json> --long-benchmark`.
Values are per-run percentile medians in milliseconds. The control spread
is the median absolute difference between successive control results.

| Metric | Control p50 / p95 / p99 | N04v p50 / p95 / p99 | Paired delta | Control spread |
| --- | ---: | ---: | ---: | ---: |
| Frame | 4.914 / 6.612 / 7.525 | 4.933 / 6.261 / 6.731 | −0.209 / −0.184 / +0.249 | 0.287 / 1.100 / 1.644 |
| Loaded scrub to present | 4.917 / 6.612 / 7.525 | 4.938 / 6.261 / 6.731 | −0.228 / −0.184 / +0.249 | 0.293 / 1.100 / 1.644 |

All runs published through second 32,192. The candidate presented every
loaded scrub in its requesting frame. The noisiest control scrub took five
frames. Both latency distributions met the control-spread target. Raw
reports are in `artifacts/n04v/complete-paired`.

### N04w - Settlement depth, the Coming Dark and feedback

Native presentation on `t3/settlement-threat-feedback` from `96923091`
(v1.1.88). **Overview** puts the two board summaries, Food, Housing,
Currency, Force and roads together. **Census** shows age bars and an
allegiance-by-specialty table, growth rates, Elder Order, token eligibility
and the last complete local Moon. The read model groups immutable joint
cohorts and uses the retained phase results and the native staffing query.

Practice faces reuse the shared card figures, the live staffing and Charge
readings, and the current second's bounded activation trace. The construction
face combines the approved art with scaffold and blueprint ink and shows
the cycle recipe beside the progress. Open the tile for the current site
and completed Structure comparison. The atlas's **Creep** control opens
**The Coming Dark**, with the viewed containment and pressure breakdown
and the latest global Spawn. Touch drag, pointer wheel and keyboard scroll
reach the rest of the panel.

Committed feedback uses the actual treasury balance and gross income,
decision source, elapsed time and outcome. The face and treasury cues use
finite RCSS animations and static emphasis in Motion Reduced. Manual
scrubs do not animate past activations. The native state layout, simulation,
RNG, action journal, save format and replay inputs are unchanged. The
cross-runtime performance handoff is the same revision-gated readout and
finite animation policy. There is no browser timing claim from the native
measurement.

#### Reproduction

```powershell
. native/tools/env.ps1
$d = 'artifacts/n04w'
$f = "$d/fixtures"
New-Item -ItemType Directory -Force $f | Out-Null
node native/reference/settlement-depth-fixture.mjs "$f/settlement-depth.json"
node native/src/tests/life_ui_fixture.mjs "$f/life"
node native/src/tests/vassal_ui_fixture.mjs "$f/vassal"
node native/reference/territory-ui-fixture.mjs "$f/territory.json"
node native/reference/research-ui-fixture.mjs "$f/research"
node native/reference/time-inspection-fixture.mjs "$f/time.json"
foreach ($preset in 'optimized', 'optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset --parallel 5
    ctest --preset $preset --output-on-failure --parallel 4
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & $game --smoke --seed 42
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
    foreach ($width in 1120, 640) {
        $height = if ($width -eq 1120) { 640 } else { 360 }
        $shots = "$d/$preset-matrix"
        & $game --settlement-smoke --seed 42 --size $width $height --capture "$shots/settlement-$width"
        & $game --settlement-smoke --load "$f/settlement-depth.json" --size $width $height --capture "$shots/depth-$width"
        & $game --chaos-smoke --seed 42 --size $width $height --capture "$shots/chaos-$width"
        & $game --crest-smoke --seed 42 --size $width $height
        & $game --interaction-smoke --seed 42 --size $width $height
        & $game --run-smoke --seed 42 --size $width $height
        & $game --life-smoke "$f/life" --seed 42 --size $width $height --capture "$shots/life-$width"
        & $game --vassal-smoke "$f/vassal" --seed 42 --size $width $height
        & $game --territory-smoke "$f/territory.json" --seed 42 --size $width $height
        & $game --time-inspection-smoke --load "$f/time.json" --size $width $height
        & $game --research-smoke --seed 42 --size $width $height
        foreach ($tier in 'silver','gold','diamond') {
            & $game --research-smoke --load "$f/research/research-$tier.json" --size $width $height
        }
        foreach ($start in 'last-tenure','territorial-loss') {
            & $game --run-smoke --load "$f/$start.json" --size $width $height
        }
        & $game --seed 42 --size $width $height --capture "$shots/capture-$width"
    }
}
```

Use the N04n prepared ending recipe for `last-tenure.json` and
`territorial-loss.json`. Use the pinned browser corpus from N04t or generate
it with `node native/reference/trace.mjs`. Base settlement captures are in
`artifacts/n04w/before-1120` and `artifacts/n04w/before-640`.

#### Verification and captures

The MSVC and llvm-mingw Clang optimized builds passed 35 direct smoke
invocations each, covering 1120 × 640 and 640 × 360. Each passed 65 CTest
cases. CTest used `--test-dir native/build/<preset> --output-on-failure
--parallel 4`. Clang added the two Chaos cases after reconfiguration with
`ctest --preset optimized-clang -R connected_chaos --output-on-failure`.
Each parity executable matched 153 comparisons in 30 step windows with
zero masks, and 252 checkpoints in 34 replay journals with 55 matching
rejections. Settlement and Chaos inspection preserve live and journal
digests. The settlement smoke also verifies that manual scrubs skip pulses
and forward playback accents the right Practice face. The Chaos smoke
checks the restored Spawn, the reduced-motion outcome and a real Prestige
gain. The Life Map smoke checks the paid Prestige price against the quote.

The base captures with an underway Structure are in
`artifacts/n04w/before-depth-1120` and `artifacts/n04w/before-depth-640`.
In the matching `depth-1120` and `depth-640` directories under
`artifacts/n04w/optimized-matrix`, use `02-structure-inspection.png` for the
scaffold face and `n04w-03-site-comparison.png` for progress and completion.
The `settlement-1120` and `settlement-640` directories contain the new
Overview, census, board and activation captures. The `final-chaos-1120`
and `final-chaos-640` directories contain Coming Dark, pressure, consequence
and named Prestige gain captures. The `life-verified-1120` and
`life-verified-640` directories under each matrix contain
`n04w-13-prestige-price.png`.

#### Frame budget

Build one MSVC optimized control from `96923091`. Alternate control and
candidate in reverse order on each successive pair. Run each executable
with `--seed 42 --size 1120 640 --bench 2400 <json> --long-benchmark`.
The final four pairs used Direct3D 11 on the RTX 3080. The table gives
the median and full range of the four runs, in milliseconds.

| Reading | Candidate median (range) | Control median (range) | Median paired delta |
| --- | ---: | ---: | ---: |
| Frame p50 | 5.786 (5.554–6.413) | 6.165 (5.176–7.055) | +0.026 |
| Frame p95 | 7.434 (6.628–12.814) | 10.483 (6.591–19.678) | −0.601 |
| Frame p99 | 8.483 (6.984–17.915) | 16.139 (10.458–30.552) | −5.861 |
| Loaded scrub to present p50 | 5.798 (5.583–6.663) | 6.277 (5.180–7.242) | +0.045 |
| Loaded scrub to present p95 | 7.534 (6.759–12.814) | 10.483 (6.591–26.578) | −0.500 |
| Loaded scrub to present p99 | 8.737 (7.275–23.616) | 16.139 (10.458–46.026) | −5.607 |

The candidate timings stay within the control's upper spread in this
shared-machine sample. Two earlier runs had long stalls inside rendering
and present. They remain in `artifacts/n04w/bench`. The final run data and
counts are in `artifacts/n04w/bench-repeat`. The final layout keeps the
closed threat panel out of layout, scales the Creep fill without changing
its geometry and suppresses committed feedback while scrubbing.

### N04u - Vassal identity, succession choice and Life Map planning

**Windows verified.** Branch `t3/vassal-identity-life-map` from v1.1.88
(`96923091`), ready for supervisor review.
The first-leader introduction compares the Philosopher and Warlord and opens
a dossier with their attributes, abilities and two locked future class
slots. Appointment starts the first tenure. The later Founding milestone
establishes the specialist class. Successor portraits use the browser's
descriptor hash and paintings. Selecting a successor previews their
Signature, class and location on the atlas before appointment.

The Life Map uses node silhouettes from the browser, exposes entry details
and lets players pin a chain of reachable nodes. An incompatible pin starts
a route on the selected branch. The Vassal HUD links to the Atlas, a
Prestige source ledger and the equipped, carried and vaulted Heirlooms.
Relic replacement displays both items' rarity and effect before confirmation.
The forecast comparison label sits inside the timegraph and an empty EXP
meter is hidden.

Candidate and Heirloom inspection, atlas focus and route pins belong to
the native view. Browser action kinds, payloads and second boundaries go
through the existing session path. The Vassal smoke exercises these controls
and verifies the committed journal, state digest and authoritative replay
against browser fixtures.

#### Reproduction

From the repository root after linking the shared toolchain:

```powershell
. native/tools/env.ps1
$out = 'artifacts/n04u'
node native/src/tests/life_ui_fixture.mjs "$out/life"
node native/src/tests/vassal_ui_fixture.mjs "$out/vassal"
node native/reference/territory-ui-fixture.mjs "$out/territory.json"
node native/reference/research-ui-fixture.mjs "$out/research"
node native/reference/time-inspection-fixture.mjs "$out/time.json"
node native/reference/export-vassal-tables.mjs --check
node native/reference/trace.mjs
```

Prepare `last-tenure.json` and `territorial-loss.json` in the same directory
using the [N04n recipe](#n04n---run-time-outcome-and-restart). The equivalent
last-tenure start is also generated as `vassal/final-tenure-start.json`.
Use a fresh directory for each capture.

```powershell
foreach ($preset in 'optimized', 'optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & $game --smoke --seed 42
    foreach ($w in 1120, 640) {
        $h = if ($w -eq 1120) { 640 } else { 360 }
        foreach ($smoke in '--settlement-smoke', '--crest-smoke', '--interaction-smoke', '--run-smoke', '--research-smoke') {
            & $game $smoke --seed 42 --size $w $h
        }
        & $game --life-smoke "$out/life" --seed 42 --size $w $h --capture "$out/$preset-life-$w"
        & $game --vassal-smoke "$out/vassal" --seed 42 --size $w $h --capture "$out/$preset-vassal-$w"
        & $game --territory-smoke "$out/territory.json" --size $w $h
        & $game --time-inspection-smoke --load "$out/time.json" --size $w $h
        foreach ($tier in 'silver', 'gold', 'diamond') {
            & $game --research-smoke --load "$out/research/research-$tier.json" --size $w $h
        }
        foreach ($save in 'last-tenure', 'territorial-loss') {
            & $game --run-smoke --load "$out/$save.json" --size $w $h
        }
        & $game --seed 42 --size $w $h --capture "$out/$preset-standard-$w"
    }
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}
npm --node-options=--dns-result-order=ipv4first run verify
```

#### Verification and captures

Both presets passed 63 CTests and all 31 app invocations in the matrix.
Step parity passed 30 windows and 153 comparisons with zero masks. Replay
matched 34 journals, 18 action kinds, 252 checkpoints in three modes and
55 rejections per compiler. The pinned corpus came from the supervisor
worktree at the same browser revision. Logs are in
`artifacts/n04u/ctest-final-{optimized,optimized-clang}.log` and
`artifacts/n04u/matrix-final-{optimized,clang}.log`.

The Vassal smoke covers 15 browser exhibits,
including the first appointment and a Relic that replaces an occupied
socket. It checks the locked founder slots, the two dossiers, the atlas
preview, compatible route pins, the Prestige ledger, socket and bag
inspection, and the level-0 EXP layout. It checks journal length during
browsing and compares the completed journal and authoritative replay with
the browser.

Direct3D 11 captures at 1120×640 and 640×360 are in
`artifacts/n04u/verified-vassal-1120/` and
`artifacts/n04u/verified-vassal-640/`. See `founder-introduction.png`,
`founder-dossier.png`, `retirement-successor-preview.png`,
`life-route-pin.png`, `prestige-ledger.png`, `heirloom-sockets.png`,
`relic-comparison.png` and `vassal-atlas-location.png`.
The corresponding v1.1.88 baselines are in
`artifacts/n04u/before-life-1120/`, `artifacts/n04u/before-life-640/`,
`artifacts/n04u/before-1120/`, `artifacts/n04u/before-640/`,
`artifacts/n04u/before-relic-1120/` and `artifacts/n04u/before-relic-640/`.
The first two directories include `02-vassal-candidates.png`,
`03-life-route.png` and `15-succession.png`. The Relic baselines include
`relic-comparison-preview.png`. Android asset staging includes the
portrait variants. Device testing belongs to the later Android pass.

#### Frame measurements

Nine pairs alternated which optimized MSVC executable ran first. The control
was built at `96923091` and read that revision's UI assets from a separate
local directory. Run each executable with
`--size 1120 640 --bench 2400 <json> --long-benchmark`.
Windows x64, Core i9-10900K, RTX 3080, Direct3D 11. Every run reached second
32,192. Each cell is in milliseconds. Control spread is the median absolute
difference between successive controls.

| Metric | Control p50 / p95 / p99 | Candidate p50 / p95 / p99 | Median paired delta | Control spread |
| --- | ---: | ---: | ---: | ---: |
| Frame time | 5.123 / 6.291 / 6.979 | 5.206 / 6.733 / 7.277 | +0.180 / +0.414 / −0.149 | 0.956 / 2.211 / 6.022 |
| Loaded scrub to present | 5.123 / 6.291 / 6.979 | 5.206 / 6.733 / 7.277 | +0.117 / +0.414 / −0.149 | 1.104 / 2.010 / 6.022 |

The paired deltas fit the control spread. Shared-machine frame p99 ranged
from 5.142 to 21.357 ms on control and 6.378 to 13.581 ms on candidate.
All measured loaded scrubs presented in one frame in eight of the nine
candidate runs. One run reached two frames. Four control runs reached
two to four frames. The initial measurement narrowly exceeded the median
frame spread. The final atlas marker reserves space during layout and
draws from cached geometry with one renderer submission. Raw reports are
`artifacts/n04u/final-bench-{1..9}-{control,candidate}.json`. The control
binary and its private asset directory were deleted after the run.

**Cross-runtime handoff.** The native planner applies the browser's
reachable-branch pinning semantics to the captured topology. The same
Vassal smoke demonstrates browse-only founder, succession, route and
Heirloom steps followed by matching browser actions and replay digests.
The atlas marker uses the viewed snapshot and shares the existing marker
layout pass. Timing evidence here measures the native Windows renderer.

### N04x - Atlas interiors, wetlands, city plans and roads

Native atlas presentation follows the browser's density fields, biome-specific
scenery recipes, mirrored and scaled art choices, and painted-silhouette
overlap. Forest canopy cores can overlap and shade neighbouring same-biome
regions. Lower scenery follows the settlement fringe and retains a gap at
each approach. Peat pools reserve the browser's dry centre footprints and
sample warped beds, mats and reeds under illustrated bank profiles.

The villages have biome layouts, an offset court, dry lanes, and broken
enclosures. Crown capitals fit the full, terraced or compact citadel at their
regional centre. Provinces use the governor hall and gate court. The plans
add linked wards, more distant ruins and dry local lanes. Upper citadel
tiers sit above the road collision plane. The route planner uses a two-texel
lattice, avoids ground contacts, relaxes dry corners, and adds long shallow
bends between fixed approaches and crossings.

The native renderer uses continuous code-drawn road, bridge, and enclosure
strokes. The thin strokes keep the route legible at compact map scale and
avoid the stepped edges of a low-resolution browser raster. The browser's
road clearance stencil and exact individual scenery placement remain
different. All city and landscape art comes from the existing browser
atlases. GameState, map identity, RNG, saves, actions and replay are unchanged.

#### Reproduction

From the worktree root, build and test `optimized` and `optimized-clang` by
following N04t's command matrix, with `artifacts/n04x` as the fixture directory.
The map interaction probe also checks the Crown street plan and verifies
that every opening gameplay connection resolves to a presentation route.

```powershell
foreach ($seed in 42,1867,7) {
    node scripts/regional-presentation-browser-probe.mjs $seed --windowed
    foreach ($w in 1120,640) {
        $h = if ($w -eq 1120) { 640 } else { 360 }
        native/build/optimized/waffle_native_game.exe --seed $seed --size $w $h --capture "artifacts/n04x/verified-map-$seed-$w"
    }
}
```

The side-by-side comparator uses the browser probe's opening session with
its real occupancy, the native overview projection, and viewed second zero.
The browser image shows the underlying illustration without the app's crest
and selection overlays. Run the saved `artifacts/n04x/matched-browser.mjs`
with the seed, window width and `--windowed`, then run
`python artifacts/n04x/compare.py` once the matching control and candidate
captures exist. Matched sheets are `artifacts/n04x/comparison-1120x640.png`
and `artifacts/n04x/comparison-640x360.png`. Complete native captures are
under `before-<seed>-<width>/` and `verified-map-<seed>-<width>/` in the
same directory.

Both optimized presets passed all 63 CTests and all 33 explicit commands
in the N04t matrix. The two native runs each matched 153 step comparisons
across 30 windows with zero masks and 252 checkpoints across 34 replay
journals. All 55 expected rejections left state unchanged. The browser
regional presentation probe passed for each of the three seeds, including
exact pixel restoration after changing the camera. Commands and logs are
under `artifacts/n04x/verify-optimized-verified/` and
`artifacts/n04x/verify-optimized-clang-verified/`.

#### Performance

Windows x64, i9-10900K, RTX 3080 Direct3D 11, MSVC `optimized`, vsync off.
Seven alternating desktop pairs and three compact pairs compared the candidate
with a copy of the v1.1.88 executable built unmodified from `96923091`.
Each executable ran `--seed 42 --size W H --bench 2400 <json> --long-benchmark`
and published to second 32,192. Time values are medians of per-run statistics
in milliseconds. Texture bytes count resident SDL map textures.

| Window and build | Worker bake | Map texture bytes | Steady map draw p50 / p95 / p99 | Frame p50 / p95 / p99 | Loaded scrub to present p50 / p95 / p99 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1120 × 640 control | 834.37 | 3,333,816 | 0.128 / 0.281 / 0.367 | 4.499 / 5.596 / 6.099 | 4.499 / 5.596 / 6.099 |
| 1120 × 640 candidate | 804.74 | 3,333,816 | 0.145 / 0.252 / 0.340 | 4.941 / 6.557 / 7.238 | 4.941 / 6.557 / 7.238 |
| 640 × 360 control | 763.66 | 1,701,912 | 0.076 / 0.190 / 0.300 | 3.307 / 4.987 / 5.747 | 3.307 / 4.987 / 5.747 |
| 640 × 360 candidate | 734.21 | 1,701,912 | 0.120 / 0.242 / 0.293 | 3.849 / 5.068 / 5.622 | 3.849 / 5.068 / 5.622 |

Desktop median paired frame deltas were +0.475 / +0.824 / +0.795 ms,
within control spreads of 0.858 / 1.693 / 2.661 ms. The control spread is the
median absolute difference between consecutive controls. The loaded scrub
deltas were +0.498 / +0.767 / +0.795 ms against spreads of 0.856 / 1.664 /
2.661 ms. Scrubs presented in one frame in most runs and took up to three
frames on both builds amid machine contention. All compact scrubs presented
in one frame. Compact p50 rose 0.675 ms in the pairs, exceeding its 0.629 ms
control spread by 0.046 ms in this smaller sample. Other workers ran on this
machine during the measurements. The desktop control frame p99 range of
5.038–36.890 ms shows why the concurrent figures need a quiet-machine check.

Identical texture payloads preserve the atlas texture budget. The desktop
median paired bake fell by 29.63 ms after caching silhouette masks within
the worker and shortening the route search. The candidate bake ranged from
564 to 1,042 ms, so the quiet N04l absolute bake figures still need a repeat.
The runner and raw reports are in `artifacts/n04x/bench.ps1`,
`artifacts/n04x/repeat/` and `artifacts/n04x/repeat-compact/`.

**Cross-runtime handoff.** The browser's whole-painting overlap rules can
reuse immutable alpha masks keyed by artwork, raster size and mirror state.
The native worker discards these masks after each bake. A browser trial
should compare three seeds with the regional presentation probe and check
that mask reuse improves the slowest cooperative slice.

### N04y - Coverage finish and polish

Task branch `t3/native-coverage-polish` starts from v1.1.89 (`0d7f4c0e`).
The Atlas, Life Map and Settlement dock covers the normal and preview views.
Locate uses the viewed Vassal’s region. The overview atlas uses the available
width, with the holdings readout above the map and the settlement panel laid
out when a region is selected. The Coming Dark clears the zoom controls at
compact size. Pause, save and outcome dimmers composite over the timeline
ink and calendar art. Live Creep sprite sway mutates only the existing
batched vertices, holds their ground contacts and stops with reduced motion.
The compact graph footer fits the outcome label alongside the previous
forecast, and contextual help clears visible notifications.

Life Map choices use the existing icons for quoted calendar time, Prestige,
Currency, Food and Monster pressure. Blocked costs share the shop treatment.
The replacement forecast keeps all published ink readable and brings the
bright trace forward on an authored, Motion-aware delay and sweep. The
previous forecast keeps its original scope and selected series. Comparison
uses matching traces on a shared scale, and prior-only browsing restores its
original graph context. Forecast publication, restore and action payloads
retain their existing authority. Simulation, RNG, saves and replay are
outside these presentation changes.

The capture matrix has before and after sets at 1120×640 and 640×360 in
`artifacts/n04y`. The shell preferences checks reuse each corresponding
shell capture directory. Prepared starts follow the N04n recipe. The
long-benchmark control is the optimized v1.1.89 executable paired with its
original RML and RCSS. Its embedded RML resource path points to the frozen
asset copy in this worktree.

#### Frame attribution

Following N04t, temporary RmlUi timers recorded inclusive per-element
formatting, document searches and writes on loaded benchmark frames. The
before column uses the first candidate layout with auto-sized controls. The
after column uses fixed button and group widths for the transport and series
controls. Parent and child time overlap. Both passes include timer overhead
and ran during other Windows work.

| Loaded p50 | Before | After |
| --- | ---: | ---: |
| Context update, including layout (ms) | 2.562 | 2.216 |
| Run strip layout (ms) | 0.415 | 0.186 |
| Transport layout (ms, calls) | 0.207, 6 | 0.043, 2 |
| Graph series layout (ms, calls) | 0.126, 4 | 0.025, 2 |
| Open Settlement panel layout (ms) | 0.781 | 0.761 |
| Map tools layout (ms) | 0.031 | 0.030 |
| Dock plus atlas totals layout (ms) | 0.065 | 0.065 |
| Document ID searches per frame | 0 | 0 |
| Text writes per frame (calls, ms) | 15, 0.0018 | 15, 0.0018 |
| Property writes per frame (calls, ms) | 2, 0.0018 | 2, 0.0022 |
| Closed Coming Dark, Life Map, and outcome layouts (calls) | 0 | 0 |

The main reduction came from eliminating repeated shrink-to-fit passes on
the transport and series rows. Settlement time uses the existing text node,
the Settlement panel uses scoped lookups for its dynamic content, and the
empty Settlement panel is out of layout. The modal ink path runs only
behind a visible game dimmer. The interaction smoke independently timed
240 updates of two live Creep sprites at 0.0001 ms p50 and p95. The draw
still submits the existing town batch. Diagnostic scripts, TSVs and JSON
are in `artifacts/n04y`, and the timers were removed after measurement.

#### Paired benchmark

Seven alternating control and candidate pairs used Windows x64 MSVC
optimized, D3D11 and 1120×640. Each run used
`--size 1120 640 --bench 2400 <report.json> --long-benchmark`.
The frame includes input, session update, view preparation, drawing and
present. Loaded scrub latency starts at the request and ends at the
first present of its restored snapshot. The columns give per-run median
percentiles, median paired differences and the median absolute difference
between successive controls. Each cell lists p50 / p95 / p99 in ms.

| Metric | v1.1.89 control | N04y | Paired difference | Control spread |
| --- | ---: | ---: | ---: | ---: |
| Frame | 2.728 / 3.335 / 3.924 | 2.332 / 2.780 / 3.118 | −0.435 / −0.545 / −0.807 | 0.238 / 0.468 / 0.592 |
| Loaded scrub to present | 2.728 / 3.335 / 3.924 | 2.332 / 2.790 / 3.118 | −0.435 / −0.545 / −0.807 | 0.234 / 0.468 / 0.697 |
| Render and present | 2.578 / 3.174 / 3.750 | 2.207 / 2.617 / 2.927 | −0.398 / −0.563 / −0.736 | 0.206 / 0.487 / 0.593 |
| Steady map draw | 0.055 / 0.075 / 0.120 | 0.053 / 0.069 / 0.107 | −0.0004 / −0.0069 / −0.0065 | 0.0035 / 0.0153 / 0.0157 |

All 847 candidate and 724 control loaded scrubs presented in their
requesting frame in the final pairs. Every replacement reached second 32,192.
Earlier pairs during the capture and build matrix had a candidate maximum
of six frames and a control maximum of two. Reports and
paired calculations are in `artifacts/n04y/pairs-review` and
`artifacts/n04y/pair-summary.txt`.

#### Reproduction

After linking the toolchain, run from the worktree root. The N04n recipe
creates the two prepared N04y starts in the same fixture directory. Each
app capture uses a fresh directory except for the shell preferences check.

```powershell
. native/tools/env.ps1
$d = 'artifacts/n04y'
node native/reference/trace.mjs
node native/src/tests/life_ui_fixture.mjs "$d/life"
node native/reference/territory-ui-fixture.mjs "$d/territory.json"
node native/src/tests/vassal_ui_fixture.mjs "$d/vassal"
node native/reference/research-ui-fixture.mjs "$d/research"
node native/reference/time-inspection-fixture.mjs "$d/time-inspection.json"
foreach ($preset in 'optimized','optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & $game --smoke --seed 42
    foreach ($w in 1120,640) {
        $h = if ($w -eq 1120) { 640 } else { 360 }
        $shots = "$d/$preset-$w"
        foreach ($mode in 'settlement','crest','interaction','run','shell','chaos','research') {
            & $game "--$mode-smoke" --seed 42 --size $w $h --capture "$shots-$mode"
        }
        & $game --shell-preferences --seed 42 --size $w $h --capture "$shots-shell"
        & $game --life-smoke "$d/life" --seed 42 --size $w $h --capture "$shots-life"
        & $game --territory-smoke "$d/territory.json" --seed 42 --size $w $h --capture "$shots-territory"
        & $game --vassal-smoke "$d/vassal" --seed 42 --size $w $h --capture "$shots-vassal"
        foreach ($tier in 'silver','gold','diamond') {
            & $game --research-smoke --load "$d/research/research-$tier.json" --seed 42 --size $w $h --capture "$shots-$tier"
        }
        & $game --time-inspection-smoke --load "$d/time-inspection.json" --seed 42 --size $w $h --capture "$shots-time"
        foreach ($start in 'last-tenure','territorial-loss') {
            & $game --run-smoke --load "$d/$start.json" --seed 42 --size $w $h --capture "$shots-$start"
        }
        & $game --seed 42 --size $w $h --capture "$shots-standard"
    }
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}
npm run verify
```

Both optimized presets passed 67 CTests and all 37 matrix invocations each.
Step parity matched 30 windows and 153 comparisons with zero masks on both
compilers. Replay parity matched 34 journals, 18 action kinds, 252
checkpoints and 55 expected rejections on both compilers. No new action
kind or payload was introduced.

Raw captures are in `artifacts/n04y/baseline`,
`artifacts/n04y/after-msvc-final` and `artifacts/n04y/after-clang`.
The final tooltip and toolbar captures are in
`artifacts/n04y/polished-time-640`,
`artifacts/n04y/polished-time-1120` and the corresponding
`polished-interaction` directories. The two `comparisons-640` and
`comparisons-1120` folders show the matching before and after for the
atlas, settlement, Coming Dark, modals, Life Map, forecast and transport.
Manual OS file picker, physical Android lifecycle and real GPU device
loss checks remain open. Browser-specific atlas relief and road stencils
and the Stock boundary tradeoff retain their coverage inventory status.

**Cross-runtime handoff.** The [timegraph guardrails](../docs/timegraph-optimisation-guardrails.md)
require published coverage and responsiveness to govern browsing. Native
adopts the browser’s original-subject comparison and Motion bypass. The
native sweep affects ink intensity only, leaving published coverage
immediately interactive. RmlUi layout and SDL submission timings describe
the native workload.

## N05a - Windows Full game package

The Windows `waffle_full_game` target installs the connected game, UI, font,
opening configuration, third-party notices and full artwork into
`native/build/optimized/package/Laughing-Waffle/`. It also creates the adjacent
`Laughing-Waffle-win64.zip`. The Windows bootstrap and dependency pins are
shared with the existing optimized builds. SDL3, RmlUi, FreeType and WebP
are static in these builds. The MSVC package carries the Visual C++ runtime
DLLs beside the executable.

The game locates its assets through SDL's executable base path, validates
the inventory at entry, and keeps the regular per-user save and preference
paths. Android keeps the relative APK asset paths. The title and
`--version` identify the source version and build commit. The title mural
and calendar have their own texture uploads. RmlUi loads card and loose
art as their views use them. The first world bake decodes atlas artwork
on the map worker. The simulation, RNG, replay and schemas are unchanged.

### Reproduction

From the repository root, bootstrap and package, then extract the ZIP to a
new directory outside the checkout. PowerShell commands below run all
package probes from that directory. Use fresh output paths for captures.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/package-windows.ps1
$local = (Resolve-Path native/build/optimized/package).Path
$proof = New-Item -ItemType Directory (Join-Path $env:TEMP ("Waffle proof " + [guid]::NewGuid()))
Copy-Item "$local/Laughing-Waffle-win64.zip" "$proof/portable.zip"
tar.exe -xf "$proof/portable.zip" -C $proof
Push-Location $proof
try {
    $game = "$proof/Laughing-Waffle/waffle_native_game.exe"
    & $game --version
    foreach ($w in 1120,640) {
        $h = if ($w -eq 1120) { 640 } else { 360 }
        & $game --profile-startup "$proof/profile-$w.json" --seed 42 --size $w $h
        & $game --smoke --seed 42 --size $w $h
        & $game --shell-smoke --seed 42 --size $w $h --capture "$proof/shell-$w"
        & $game --settlement-smoke --seed 42 --size $w $h --capture "$proof/settlement-$w"
        & $game --seed 42 --size $w $h --capture "$proof/capture-$w"
    }
} finally {
    Pop-Location
}
```

Use the N04t verifier matrix and the N04n prepared starts on both optimized
presets. Add `--chaos-smoke`, `--shell-smoke --capture DIR` and then
`--shell-preferences --capture DIR` at each size. Use the same capture
directory for the shell and preferences pair. The benchmark command is
`waffle_native_game.exe --seed 42 --size 1120 640 --bench 2400 REPORT.json --long-benchmark`.
Alternate control-first and candidate-first pairs against a fresh optimized
build at `0d7f4c0e`. The raw commands and results are in `artifacts/n05a/`.

### Windows evidence

The MSVC ZIP was 82,486,273 bytes (78.66 MiB). The extracted game ran
from Windows Temp with a Windows-only PATH. Startup and the connected
smokes passed at both sizes while the checkout's RML, art directories
and opening fixture were temporarily renamed. The files were restored.
The shell and settlement smokes and standard captures also passed at
both sizes from Temp. Removing the packaged hourglass PNG produced
exit code 1 with a startup message naming that file. PE imports showed
system DLLs and the Visual C++ runtime. Windows loaded all four imported
Visual C++ DLLs from the extracted folder. All 78 packaged art files
matched their browser originals by SHA-256.

`ctest --preset optimized --output-on-failure` and
`ctest --preset optimized-clang --output-on-failure` each passed 67 tests.
Both 39-command matrices passed. Each compiler matched 153 comparisons
across 30 step windows with zero masks, and 252 checkpoints across 34
replay journals with 55 expected rejections. The Clang package target,
`--version` and seed-42 smoke also passed. Title comparisons and package
captures are in `artifacts/n05a/before-1120/`, `artifacts/n05a/before-640/`
and `artifacts/n05a/final-proof/`.

Browser docs, architecture, reachability, assets and build checks passed.
The aggregate `npm run verify` stopped at the Node 24 Windows preview
fixture with HTTP timeouts and a native process abort on retry. The
checkout's regular `npm start` preview, build badge, artwork cache and
graphics options checks passed separately. Android bootstrap script
parsing passed. Android APK and device runs were outside this verification.

Startup samples are from fresh extracted processes on Windows 11,
i9-10900K, RTX 3080 and D3D11. Windows file caches were left in place.
The first present and accepted New Game input measured 1,873.2 / 1,873.5 ms
at 1120 × 640 and 1,277.2 / 1,277.5 ms at 640 × 360. Atlas samples wait
for the opening forecast and illustrated terrain. The settlement sample
follows a pointer selection of the capital. Texture bytes count resident
RGBA8 payloads, including RmlUi, terrain, weather and crests.

| Window | Screen | Texture bytes | Working set (bytes) | Private bytes |
| --- | --- | ---: | ---: | ---: |
| 1120 × 640 | Title | 1,024,688 | 77,139,968 | 87,523,328 |
| | Atlas | 27,890,464 | 206,217,216 | 254,541,824 |
| | Settlement | 28,706,720 | 206,503,936 | 260,575,232 |
| 640 × 360 | Title | 795,312 | 77,369,344 | 86,573,056 |
| | Atlas | 25,736,608 | 206,778,368 | 246,718,464 |
| | Settlement | 25,891,520 | 207,044,608 | 247,701,504 |

Seven alternating 1120 × 640 MSVC benchmark pairs reached second 32,192
with terrain ready before timing. All values are milliseconds, except the
scrub frame count. Control spread is the median absolute difference
between consecutive control runs.

| Metric | Control p50 / p95 / p99 | Package p50 / p95 / p99 | Median paired delta | Control spread |
| --- | --- | --- | --- | --- |
| Frame | 5.345 / 6.242 / 6.836 | 5.394 / 6.314 / 6.474 | −0.097 / +0.030 / +0.003 | 0.240 / 0.228 / 0.381 |
| Loaded scrub to present | 5.369 / 6.242 / 6.836 | 5.412 / 6.314 / 6.474 | +0.021 / +0.030 / +0.003 | 0.240 / 0.197 / 0.484 |

All paired deltas were within control spread. The slowest loaded scrub
took two frames in one control run and two package runs. Other worktrees
were active during the measurements. Control frame p99 ranged from
6.193 to 187.228 ms.

**Cross-runtime handoff.** The Windows package reuses the approved browser
assets read-only and shows the title with an independent mural texture.
The staging, texture and startup figures apply to the native renderer.
Browser artwork delivery and cache behavior are unchanged.

## N05b - Development iteration loop

`t3/native-dev-iteration-loop` owns Windows Development reload and diagnostics.
The starting revision is `0d7f4c0e` (v1.1.89). The live document retains its
mounted panels and event listeners. Layout, text and art edits run through
the native presentation layer. The preview, authoritative state, captured
configuration, RNG, save schemas and replay code are unchanged.

#### Verification and measurements

The dev smoke edits temporary UI assets during an open help panel and a
scrubbed preview. It checks applied RCSS, inserted RML, rendered glossary text,
the active screen, selected region and Practice, help scroll position, viewed
second, authoritative and preview digests, and journal digest. It also drives
F5 through the packed-art reload and presents one frame with the F8 overlay.

```powershell
. native/tools/env.ps1
Set-Location native
cmake --preset dev
cmake --build --preset dev
ctest --preset dev -R connected_dev_reload --output-on-failure
$env:SDL_VIDEODRIVER = 'dummy'
$env:SDL_RENDER_DRIVER = 'software'
.\build\dev\waffle_native_game.exe --reload-smoke --seed 42 --size 640 360
Remove-Item Env:SDL_VIDEODRIVER,Env:SDL_RENDER_DRIVER
```

The warm rebuild medians below are Windows x64 MSVC on the i9-10900K host,
three touches per file. After each touch, run `cmake --build --preset dev`
or `cmake --build --preset optimized` from `native/`. The UI edit rebuilt one
translation unit and relinked the game in each profile. The UI median was
below 20 seconds in both profiles.

| File touched | `dev` median | `optimized` median |
| --- | ---: | ---: |
| `native/src/app/connected_view.cpp` | 12.21 s | 13.80 s |
| `native/src/sim/step/advance_second.cpp` | 10.59 s | 9.90 s |
| `native/assets/ui/connected-layout.rcss` | 0.28 s, no build work | 0.21 s, no build work |
| `native/assets/ui/presentation.json` | 0.26 s, no build work | 0.39 s, no build work |

Three development smoke runs measured median write-to-application times of
867 ms for RCSS, 695 ms for RML and 59 ms for presentation JSON. F5 repacked
and applied artwork in 3.54 s at the median. Edit timings include the polling
wait observed by the test. The optimized game reads these assets on restart.
Both optimized binaries omit the reload command and overlay code. Raw rebuild
and reload timings are in `artifacts/n05b/iteration/`.

Run the fixture generators and Windows matrix from the repository root. The
CTest runs used `SDL_VIDEODRIVER=dummy` and `SDL_RENDER_DRIVER=software`.
The explicit game commands used the default Windows renderer. Use a
matching reference corpus or regenerate it with `node native/reference/trace.mjs`.
Generate the two prepared run starts with the N04n recipe.

```powershell
$d = 'artifacts/n05b/fixtures'
node native/src/tests/life_ui_fixture.mjs "$d/life"
node native/reference/territory-ui-fixture.mjs "$d/territory.json"
node native/src/tests/vassal_ui_fixture.mjs "$d/vassal"
node native/reference/research-ui-fixture.mjs "$d/research"
node native/reference/time-inspection-fixture.mjs "$d/time-inspection.json"
foreach ($preset in 'optimized', 'optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure --parallel 4
    Pop-Location
    $game = "native/build/$preset/waffle_native_game.exe"
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    & $game --smoke --seed 42
    foreach ($w in 1120, 640) {
        $h = if ($w -eq 1120) { 640 } else { 360 }
        $size = @('--seed', '42', '--size', $w, $h)
        foreach ($mode in 'settlement', 'crest', 'interaction', 'run', 'chaos', 'research') {
            & $game "--$mode-smoke" @size
        }
        $shots = "artifacts/n05b/shell-$preset-$w"
        & $game --shell-smoke @size --capture $shots
        & $game --shell-preferences @size --capture $shots
        & $game --life-smoke "$d/life" @size
        & $game --vassal-smoke "$d/vassal" @size
        & $game --territory-smoke "$d/territory.json" @size
        & $game --time-inspection-smoke --load "$d/time-inspection.json" @size
        foreach ($tier in 'silver', 'gold', 'diamond') {
            & $game --research-smoke --load "$d/research/research-$tier.json" @size
        }
        foreach ($start in 'last-tenure', 'territorial-loss') {
            & $game --run-smoke --load "$d/$start.json" @size
        }
        & $game @size --capture "artifacts/n05b/capture-$preset-$w"
    }
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity
}
```

Both optimized presets passed 67 CTests and all 37 explicit Windows game
runs, including the saved and prepared starts, preference restart and fresh
captures at both sizes. Each matched 30 step windows / 153 comparisons with
zero masks, and 34 action journals / 252 replay checkpoints plus 55 expected
rejections. Both optimized executables rejected `--reload-smoke` with usage
exit code 2. The dev reload smoke passed at 1120 × 640 and 640 × 360. The
additional full Debug CTest run passed 61/68. Interaction and shell at both
sizes, desktop Life Map, and Vassal at both sizes hit their timeouts under
the shared-machine load. A standalone Debug `--interaction-smoke --seed 42
--size 640 360` passed in 69.3 s against a 60 s CTest timeout. `npm run verify`
passed on the final run after earlier browser preview HTTP timeouts. The LAN
preview served HTTP 200 and `npm start` confirmed reuse. Raw checks and
captures are in `artifacts/n05b/`.

#### Paired frame benchmark

The control executable came from the initial optimized MSVC build at
`0d7f4c0e`. On Windows 11 with an i9-10900K and RTX 3080, seven D3D11 pairs
alternated control-first and candidate-first. Invoke each executable from its
build directory, with an absolute output path per run.

```powershell
.\waffle_native_game.exe --size 1120 640 --bench 2400 <json-path> --long-benchmark
```

Values are p50 / p95 / p99 in milliseconds. Control and candidate are
medians of their per-run percentiles. The paired delta is the median of
candidate minus control within each pair. Spread is the median absolute
change between successive controls.

| Metric | Control | Candidate | Paired delta | Control spread |
| --- | ---: | ---: | ---: | ---: |
| Loaded frame | 3.211 / 4.603 / 5.661 | 3.741 / 5.368 / 6.125 | −0.116 / −0.281 / +0.302 | 0.864 / 1.183 / 1.978 |
| Loaded scrub to present | 3.218 / 4.603 / 5.661 | 3.757 / 5.368 / 6.125 | −0.113 / −0.281 / +0.302 | 0.874 / 1.183 / 1.978 |

The paired deltas were inside control spread. All 715 candidate and 735
control loaded scrubs presented in their requesting frame. All runs reached
second 32,192. The optimized restart took a median 1.075 s from entry to
first present (0.859–1.174 s), including asset reads and initial layout. The
control median was 1.135 s. The host was shared with other work, and the tails
varied across pairs. Raw JSON and console logs are in `artifacts/n05b/pairs/`.

The in-place RML changes are native-specific. The isolation check used here
can be reused for browser presentation tooling by asserting the viewed second,
authoritative and preview digests, and journal before and after an edit.

#### Verification after the N05a merge

Merge `7bbfa2b5` integrates N04y and N05a from `ce393a26`. The SDL asset
loader resolves Development assets to their checkout sources and resolves
optimized assets to the `assets/` directory beside the executable. Both
profiles validate the resolved files at startup. The Windows package includes
the presentation JSON. Development reload updates the separate card, title,
and calendar textures while the map keeps its lazy artwork loading.

Re-run the Windows matrix above and add `--version` plus
`--profile-startup REPORT.json --seed 42 --size W H` at both window sizes.
For the ZIPs, run from the repository root.

```powershell
foreach ($preset in 'optimized', 'optimized-clang') {
    powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/package-windows.ps1 -Preset $preset
    $zip = (Resolve-Path "native/build/$preset/package/Laughing-Waffle-win64.zip").Path
    $proof = New-Item -ItemType Directory (Join-Path $env:TEMP ("N05b proof " + [guid]::NewGuid()))
    tar.exe -xf $zip -C $proof.FullName
    $savedPath = $env:Path
    Push-Location $proof.FullName
    try {
        $env:Path = "$env:SystemRoot\System32;$env:SystemRoot"
        $game = '.\Laughing-Waffle\waffle_native_game.exe'
        & $game --version
        foreach ($w in 1120, 640) {
            $h = if ($w -eq 1120) { 640 } else { 360 }
            & $game --profile-startup "profile-$w.json" --seed 42 --size $w $h
            & $game --settlement-smoke --seed 42 --size $w $h
            & $game --smoke --seed 42 --size $w $h
        }
    } finally {
        Pop-Location
        $env:Path = $savedPath
    }
}
```

Both ZIPs passed these checks and identified `7bbfa2b5` in their version and
startup output. Temporarily hiding the extracted presentation JSON returned
exit 1 and named the missing packaged asset. Development passed the reload
smokes at both sizes with the staged RCSS, presentation JSON, and resource
sprite sheet hidden. Hiding the source presentation JSON returned exit 1 and
named the checkout file. Development `--version` and `--profile-startup`
also passed.

Both optimized presets passed 67 CTests and the 40-command matrix, which
includes 37 smoke and capture runs, two startup profiles, and `--version`.
Each matched 30 step windows with 153 comparisons and zero masks, and 34
replay journals with 252 checkpoints and 55 expected rejections.
`npm run check:docs` and `npm run check:architecture` passed. The paired
benchmark above predates this merge. Logs, profile JSON files, and smoke
captures are in `artifacts/n05b-merge/`.

## N05c - Android Full game package and emulator validation

Implemented on `t3/android-full-art-validation` from `44043640` (v1.1.91).
The debug-signed package builds `waffle_native_game` for one ABI per APK.
Both builds check the native entry point, signature, ABI, manifest and exact
asset inventory. All 88 assets match the Windows package byte-for-byte.
The PNG sprite sheets and WebP terrain atlases retain their source encoding.
Gradle deflates the JSON and writes a fresh APK so replacing a native library
cannot leave gaps from the previous ZIP. The title uses the existing version
and source-commit metadata. Build and install with the
[Android package commands](ANDROID.md#android-full-game-debug-package).

The packages built at `126d16d4` are in
`artifacts/n05c/final-apk-x86_64/app-debug.apk` (93,716,594 bytes) and
`artifacts/n05c/final-apk-arm64-v8a/app-debug.apk` (92,387,088 bytes). Their
signature and asset inspection reports are in the same directories.

#### Emulator evidence

SDK Manager added `emulator` 37.3.10 and
`system-images;android-34;google_apis;x86_64` revision 14. The existing SDK
package versions matched before and after. `emulator.exe -accel-check`
returned 0 and reported WHPX 10.0.26200 usable. `Waffle_N05c_API_34` used the
Pixel 6 Pro hardware profile, host graphics and a 3120 × 1440 landscape surface.

`adb install -r` and `adb shell am start -W` passed in airplane mode with Wi-Fi
and mobile data disabled. Android reported no active default network. The
rendered connected smoke passed with `--ez waffle_smoke true` at 420 dpi.
The stock 560 dpi title also launched and a swipe revealed the version and
commit. The scripted Practice card click failed at stock density both before
and after clearing an Android System UI dialog. The successful smoke and
lifecycle run used `adb shell wm density 420`. Stock density was restored
before shutting down the emulator.

Touch input opened the Atlas, Settlement and Life Map, appointed the founder,
saved to Slot 1 and held a future settlement preview. `am send-trim-memory
org.waffle.nativedemo RUNNING_LOW` delivered SDL's trim callback. An Android
portrait rotation request kept the game in landscape. Home and foreground
returned to the same process and displayed the recovery prompt. A forced
process restart restored the saved founder through Continue. The manual slot
and autosave SHA-256 checks matched across the lifecycle exercises.

The first lifecycle test surfaced a restore bug. The worker could finish while
the UI chart still held its first 1,536 points, clamping a held request at
second 3207 to 1535. The fix waits for the requested second to enter the chart,
or for the chart to consume the worker's final range. The extended shell smoke
reproduced the failure before the fix. Afterward, the emulator retained the
same settlement preview at second 3232 through Home and Continue. The app
reported zero tracked RmlUi texture bytes after background release, successful
autosave at live second 0 and a first resume present after 238.628 ms. The app
uses the existing authoritative replay, RNG streams and save envelope.

| Screen | Emulator PSS (KiB) | Emulator Graphics (KiB) |
| --- | ---: | ---: |
| Title | 75,596 | 0 |
| Atlas | 172,620 | 0 |
| Settlement overview | 166,115 | 0 |

These are `adb shell dumpsys meminfo org.waffle.nativedemo` readings.
With this renderer the guest reported zero for Graphics. Host GPU allocation
requires separate measurement. The app uploads view textures as needed.

The emulator timegraph harness matched all 2,048 reference hashes. The table
shows medians of three runs with 256 requested loaded-restore samples per run.
The emulator exposed no big-core affinity information.

| Emulator fixture | Advances | Forecast wall time | Loaded restore p95 | Loaded restore p99 |
| --- | ---: | ---: | ---: | ---: |
| Seed 1 | 5,700 | 264.960 ms | 2.552 ms | 5.643 ms |
| Seed 2026 late | 1,486 | 55.651 ms | 3.088 ms | 4.046 ms |
| Seed 1 longevity | 32,000 | 541.918 ms | 1.749 ms | 3.347 ms |
| Seed 2026 late longevity | 32,000 | 509.644 ms | 1.781 ms | 3.802 ms |

ADB commands and results are in `artifacts/n05c/adb-steps.log` and
`artifacts/n05c/emulator-timegraph-verified.log`. Screens include
`14-final-title.png`, `15-final-atlas.png`, `16-final-settlement.png`,
`17-final-life-map.png`, and the before, paused and restored captures
`11-fixed-preview-before.png` through `13-fixed-preview-restored.png`, all in
`artifacts/n05c/`. The stock-density scroll is in `19-stock-title-scroll.png`.
The physical Pixel 6 Pro remains the performance floor and still needs touch,
lifecycle, memory and performance validation.

#### Windows verification

The N05b matrix passed for `optimized` and `optimized-clang`, including
`cmake --preset`, `cmake --build --preset`, and `ctest --preset --output-on-failure`.
Each preset passed 67 CTests, 37 game smoke and capture invocations, 30 step
windows with 153 comparisons and zero masks, and 34 journals with 252 browser
checkpoints and 55 expected rejections. Both `package-windows.ps1` invocations
passed. The exact commands and results are in `artifacts/n05c/optimized-final/`,
`artifacts/n05c/optimized-clang-final/` and the two Windows package logs.
The extracted MSVC ZIP passed `--version`, `--smoke --seed 42` and
`--settlement-smoke --seed 42 --size 640 360` with only system folders on `PATH`.

Four alternating control and candidate pairs used
`waffle_native_game.exe --seed 42 --size 1120 640 --bench 2400 REPORT.json --long-benchmark`.
The control was the `44043640` optimized Windows package. The candidate was
`126d16d4`, built with MSVC on the same i9-10900K and RTX 3080 using D3D11.
The table reports the median of each run's percentiles in milliseconds.

| Desktop measure | Control p50 / p95 / p99 | Candidate p50 / p95 / p99 |
| --- | ---: | ---: |
| Frame | 3.014 / 4.130 / 4.734 | 2.859 / 3.920 / 4.121 |
| Loaded scrub to present | 3.014 / 4.130 / 4.734 | 2.871 / 3.925 / 4.121 |

Every loaded scrub presented in one frame in both builds. Paired median
frame deltas were −0.199 / −0.046 / −0.378 ms. Raw reports and command order
are in `artifacts/n05c/desktop-benchmark/`.

## N05d - Clean checkout and profile parity

`t3/native-clean-checkout-parity` started from `44043640` (v1.1.91).
Windows scope covers cold dependency and artwork acquisition, the portable
package, full Development CTest and fixture comparisons across profiles.
Simulation state, RNG, schema, replay and layer dependencies are unchanged.

### Cold Windows build

On Windows 11 25H2 with an i9-10900K, clone local `main` at `44043640` with
`git clone --local --no-hardlinks --single-branch --branch main -- SOURCE TEMP_CLONE`.
Start with no `native/.tools`, `native/build` or `node_modules` in the clone.
Follow the [clean-checkout recipe](WINDOWS.md#clean-checkout-proof). The
updated bootstrap, environment setup and notices were applied before
running `package-windows.ps1` in the clone.
The host provided MSVC 19.50.35730.0, toolset 14.50.35717, and Windows SDK
10.0.26100.0. The clone took about 130.3 s, measured using Git checkout
timestamps. Cold CMake and Ninja downloads plus tool extraction took about
375 s. The optional LLVM download was stopped after about 1 s because of
the GitHub release download rate. The MSVC package uses the host compiler.
The default bootstrap then validated the two downloaded archives in 1.72 s.
The package script took 577.16 s, with about 246 s for configure and 321 s
for compile, staging and ZIP creation. The companion parity target took
25.52 s. ZIP extraction took 0.89 s.

| Download | Verified SHA-256 | Estimated transfer seconds |
| --- | --- | ---: |
| [CMake 4.5.0](https://github.com/Kitware/CMake/releases/download/v4.5.0/cmake-4.5.0-windows-x86_64.zip) | `301b1728317ccd84e984b02e366a8293735bc5ac618757d3d8f58b578f062411` | 356.33 |
| [Ninja 1.13.2](https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip) | `07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65` | 2.07 |
| [FreeType 2.15.0](https://download.savannah.gnu.org/releases/freetype/freetype-2.15.0.tar.gz) | `9186627467a616d9a9e3e574748ac0c45fa77398e6364edef3041a8ba8d92f64` | 5.56 |
| [SDL 3.4.20](https://github.com/libsdl-org/SDL/releases/download/release-3.4.20/SDL3-3.4.20.tar.gz) | `f3bb06f55bed9557227a700af2ea62e49497ebdf58037732a731a5fb3ef8581f` | 111.26 |
| [RmlUi 6.3](https://github.com/mikke89/RmlUi/archive/refs/tags/6.3.tar.gz) | `d977298bb6147610e5984d5db85ddf284020d655a8713913f6982074f1dbdede` | 0.77 |
| [stb_image 2.30 / 013ac3be](https://codeload.github.com/nothings/stb/tar.gz/013ac3beddff3dbffafd5177e7972067cd2b5083) | `b01aa93e1a968aed55f43e072c98ee401d2f20e897aabdb1a166c7166886ed11` | 0.40 |
| [libwebp 1.6.0](https://storage.googleapis.com/downloads.webmproject.org/releases/webp/libwebp-1.6.0.tar.gz) | `e4ab7009bf0629fd11982d4c2aa83964cf244cffba7347ecd39019a9e38c4564` | 0.23 |

Transfer times use the files' creation and last-write timestamps. The
[optional llvm-mingw 20261104 transfer](https://github.com/mstorsjo/llvm-mingw/releases/download/20261104/llvm-mingw-20261104-ucrt-x86_64.zip)
was incomplete. Its pin is
`552191b5754c49a5a20723276a6fc56541ea1922c4c50b7b669022333fc1b40f`.
The five dependency sources came from CMake's configured URLs. Lato came
from the RmlUi archive. The clone supplied all 78 browser art files. All 88
installed assets and the extracted executable matched their inputs by SHA-256.
The ZIP was 82,498,360 bytes. No shared toolchain junction was used in the
cold clone. It was deleted in 19.32 s. The extracted game passed
`--version`, `--smoke --seed 42` and
`--profile-startup REPORT.json --seed 42 --size 640 360` after removal,
with a system-only `PATH`.

For the cached llvm-mingw route, make a second local clone, link its
`native/.tools` to the existing toolchain, and dot-source `native/tools/env.ps1`.
From `native/`, run `cmake --preset optimized-clang` and
`cmake --build --preset optimized-clang --target waffle_full_game --parallel 5`.
Clone, configure, package and extract took 99.60, 124.33, 214.29 and 0.24 s
respectively. The configure downloaded only libwebp 1.6.0 from the URL
above, with the same verified SHA-256 and about 0.19 s of transfer.
The extracted Clang executable passed `--version` and `--smoke --seed 42`
with a system-only `PATH`. The junction was removed before deleting that clone.

On a machine without Visual Studio, the old bootstrap could fail at
`Join-Path` before selecting llvm-mingw. Bootstrap and environment setup
now query for the installed C++ component and handle an empty result.
With Visual Studio discovery hidden in a child PowerShell, a separate
tool directory unpacked and verified CMake, Ninja and LLVM from copies of
the three pinned archives in 29.22 s. The default `optimized` preset then
configured with llvm-mingw 23.1.5. The normal MSVC path clears a stale
fallback selection in the current shell. The four in-repo profile builds
used the existing shared toolchain read-only.

### Windows verification

After dot-sourcing `native/tools/env.ps1` from the root, run the configure,
build and CTest commands from `native/`.

```powershell
foreach ($preset in 'optimized', 'optimized-clang', 'dev') {
    $jobs = if ($preset -eq 'optimized') { 4 } else { 5 }
    cmake --preset $preset
    cmake --build --preset $preset --parallel $jobs
}
cmake --preset dev-clang
cmake --build --preset dev-clang --parallel 5 --target waffle_parity waffle_native_game
ctest --preset optimized --output-on-failure --parallel 4
ctest --preset optimized-clang --output-on-failure --parallel 4
$env:CTEST_PARALLEL_LEVEL = '2'
ctest --preset dev --output-on-failure
Remove-Item Env:CTEST_PARALLEL_LEVEL
```

First configure / build wall times were 29.00 / 444.55 s for MSVC optimized,
469.49 / 419.42 s for Clang optimized, 129.54 / 412.78 s for MSVC Debug,
and 527.02 / 226.77 s for Clang Debug. Other builds and tests ran on the
host during these measurements.

Generate traces with `node native/reference/trace.mjs` or reuse captures
from matching reference and browser model sources. These runs reused
captures from `db34da8e` after checking those source paths. Run
`node native/reference/step-windows.mjs PARITY_EXE`,
`node native/reference/replay-windows.mjs PARITY_EXE` and
`waffle_native_game.exe --smoke --seed 42` for each profile. For parallel
replay runs, pass `--out-dir DIR` after the parity executable to isolate the
hash streams. The package row uses the parity executable from its clean
build tree and the game from the extracted ZIP.

| Build | Step seconds | Replay seconds | Connected smoke seconds |
| --- | ---: | ---: | ---: |
| `dev` | 544.70 | 1115.49 | 9.51 |
| `dev-clang` | 113.45 | 392.49 | 18.56 |
| `optimized` | 45.72 | 78.57 | 0.83 |
| `optimized-clang` | 17.02 | 55.77 | 0.62 |
| Extracted MSVC package and its parity target | 36.84 | 117.94 | 0.89 |

All rows matched 30 step windows and 153 comparisons with zero masks, 34
replay journals and 252 checkpoints, and 55 expected rejections. The
connected smoke reported the same opening, journal, scrub and Live state
across all five rows.

Use the [N05b matrix](#n05b---development-iteration-loop), with the
[N04n prepared starts](#n04n---run-time-outcome-and-restart) and
`--version` plus `--profile-startup REPORT.json --seed 42 --size W H`
at both sizes as in the N05b merge verification. The explicit matrix
passed 40/40 commands per optimized build. MSVC took 168.76 s and Clang
took 144.16 s summed across the invocations. Both optimized CTest suites
passed 67/67, in 47.28 s and 51.35 s respectively.

Debug connected smokes now have a 300 s CTest budget. The optimized budgets
are unchanged. The first Debug run passed 67/68, with the compact interaction
probe failing on the terminal marker. With the probe fix, the isolated test
passed in 83.35 s and the full `dev` CTest rerun passed 68/68 in 411.97 s.

### Forecast compiler parity

From the repo root, run

```powershell
node native/tools/check-forecast-compiler-parity.mjs `
    native/build/optimized/src/sim/waffle_parity.exe `
    native/build/optimized-clang/src/sim/waffle_parity.exe `
    artifacts/n05d/forecast-parity
```

Both optimized workers matched 32,001 summary digests and all 501 restored
anchor-state digests for each of seeds 42, 1867 and 7. Every run reached
second 32,000 with the existing longevity settings. The serial oracle and
worker comparisons took 105.09 s end to end.

### Connected probe benchmark

The compact graph smoke could sample a terminal marker just as the previous
forecast expired and the graph rescaled. The smoke still verifies the
comparison first, then retires it before testing the marker's hover, long
press, click and replay. This code only runs in the interaction probe.

Use the v1.1.91 control and candidate from the same MSVC optimized build
directory with the staged assets. Run four consecutive pairs, alternating
which build goes first. For each binary, run
`--seed 42 --size 1120 640 --bench 2400 REPORT.json --long-benchmark`.
All eight D3D11 runs reached second 32,192 with terrain ready before timing.
The frame and loaded scrub values below are in milliseconds. They were
measured while other processes were building or testing.

| Metric | Control p50 / p95 / p99 | Candidate p50 / p95 / p99 | Median paired delta |
| --- | --- | --- | --- |
| Frame | 4.488 / 5.458 / 5.616 | 4.295 / 5.331 / 5.745 | −0.197 / −0.045 / +0.128 |
| Loaded scrub to present | 4.493 / 5.458 / 5.616 | 4.301 / 5.331 / 5.745 | −0.205 / −0.081 / +0.128 |

Loaded scrub p50, p95 and p99 were one frame in both builds. Logs and raw
reports are in `artifacts/n05d/bench/`.

The browser build, docs, architecture, source reachability, asset and
graphics-options checks passed, and `npm test` passed independently.
`npm run verify` timed out twice in the Windows browser-preview fixture.
The regular `npm start` LAN preview served HTTP 200. Native CI, Android
and the cutover assessment remain separate work. Raw Windows verification
logs and timings are in `artifacts/n05d/`.

## N06a - Cutover readiness assessment

The [cutover assessment](docs/cutover-assessment.md) records player coverage,
fresh desktop benchmarks, parity and package evidence, and the trade-offs of
keeping the browser primary, running both builds, or making native primary.
Its appendix gives the commands. Raw measurements are in `artifacts/n06a/`.
N05c emulator validation, N05d clean-checkout verification and the physical
Pixel 6 Pro app run remain separate work. Cam owns any rollout decision.

## N04aa - Atlas composition fidelity

Branch `t3/atlas-composition-fidelity` starts at v1.1.92 (`8455dabd`).
The terrain worker places authored ridge lines first and joins directional
paintings along the other shared mountain edges. Mountain spines use the
browser's stricter silhouette join, and raised relief blends into sampled
biome foundations before foot-ordered composition. The ground contact fades
into the terrain. Crown and village footprints still reserve the dry site and
its approaches.

The worker samples the terrain-kit road strip along the baked route, clips it
to dry land, and places a single illustrated bridge stamp over each river
span. Close zoom uses these road texels when each source axis projects to at
least one screen pixel. Overview and sub-texel views use continuous ink.
Roads still follow the existing baked routes and reveal from their start.
The stencil submits through the existing regional geometry batch and adds
zero resident SDL texture bytes. The bridge and road sheets already appear
in the Windows and Android asset manifest.

The illustrated browser atlas animates ferries. Its animated hamlet and fire
drawings belong to the browser's separate unillustrated map. Each native
crossing retains dry docks and a timber boat with a wake. The boat takes 24
viewed seconds each way. Motion Reduced berths the boat at its opening dock.
Idle reduced-motion draws reuse the existing mesh. The pose samples the
authoritative viewed second and lives entirely in presentation, alongside the
existing Creep sway. The worker uses stateless decoration seeds. Simulation,
map identity, gameplay RNG, schemas and replay are untouched.

### Reproduction

From the worktree root, build `optimized` and `optimized-clang` with the
standard N04t matrix. Use the N04n prepared starts and run the shell recovery
and preferences checks into the same capture folder. Explicit command logs
and the fixture runner are under `artifacts/n04aa/verify-final-<preset>/` and
`artifacts/n04aa/verify.ps1`.

```powershell
. native/tools/env.ps1
foreach ($preset in 'optimized','optimized-clang') {
    Push-Location native
    cmake --preset $preset
    cmake --build --preset $preset
    ctest --preset $preset --output-on-failure -j 2
    Pop-Location
    powershell -NoProfile -ExecutionPolicy Bypass -File artifacts/n04aa/verify.ps1 -Preset $preset
    powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/package-windows.ps1 -Preset $preset
}
```

Both presets passed 67 CTests and 39 explicit commands. Each parity run
matched 30 windows and 153 step comparisons with zero masks, then matched
252 checkpoints from 34 replay journals and 55 unchanged rejections. The
two Windows ZIPs were extracted into separate Temp folders and passed
`--version`, `--smoke --seed 42`, `--settlement-smoke --seed 42 --size 640 360`
and `--crest-smoke --seed 42 --size 1120 640` with only system directories
on PATH. The packaged executables report v1.1.92 at renderer commit
`b74404bd`. The document, architecture, source-reachability and asset checks pass.

```powershell
foreach ($seed in 42,1867,7) {
    foreach ($width in 1120,640) {
        $height = if ($width -eq 1120) { 640 } else { 360 }
        native/build/optimized/waffle_native_game.exe --seed $seed --size $width $height --atlas-study --capture "artifacts/n04aa/study-after-$seed-$width"
    }
}
node artifacts/n04aa/matched-browser.mjs
python artifacts/n04aa/compare.py
```

The comparison uses the browser's opening occupancy, second zero and the
native atlas viewport at 1× and 3×. Both use still water and turn off the
optional atmosphere for comparison. The browser view captures the underlying
terrain and sites, and the native crop includes its normal crests and control
ink. On seed 42 the close view shows the earthy road shoulders and timber
crossings against the mountain and swamp. On 1867 the southern range grows
into its contacts with the adjacent lowland. On the seed 7 overview the
continuous ink keeps narrow forest and island approaches legible at 640 × 360.
The control keeps the v1.1.92 renderer and uses the same capture and
benchmark switches. Matched sheets are `artifacts/n04aa/comparison-1120.png`
and `artifacts/n04aa/comparison-640.png`. Source images are under
`browser-<seed>-<width>/`, `study-before-<seed>-<width>/` and
`study-after-<seed>-<width>/` in the same folder.

### Measurements

Run alternating control and candidate pairs with `--seed 42 --size 1120 640
--bench 2400 <json> --long-benchmark`. Add `--bench-reduced-motion` to each
build's Motion Reduced run. The paired runner and JSON reports are under
`artifacts/n04aa/`. The interaction smoke checks painted route availability
and ferry turnaround and rewind, and times the in-place update independently.

Five alternating MSVC pairs in each mode published second 32,192 on the
i9-10900K, RTX 3080 and Direct3D 11, with vsync off. Times below are medians
of the per-run percentiles in milliseconds.

| Motion and build | Frame p50 / p95 / p99 | Loaded scrub-to-present p50 / p95 / p99 | Worker bake | Map texture bytes |
| --- | ---: | ---: | ---: | ---: |
| On, control | 5.196 / 27.779 / 52.717 | 5.225 / 38.154 / 72.850 | 832.41 | 3,333,816 |
| On, N04aa | 5.109 / 15.611 / 35.915 | 5.199 / 17.015 / 35.915 | 853.88 | 3,333,816 |
| Reduced, control | 5.228 / 6.310 / 6.681 | 5.264 / 6.310 / 6.681 | 858.40 | 3,265,820 |
| Reduced, N04aa | 5.160 / 10.341 / 17.787 | 5.197 / 10.341 / 17.787 | 868.51 | 3,265,820 |

Median paired frame deltas with Motion on were −0.051 / −12.168 / +20.722 ms.
With reduced Motion they were −0.068 / +0.106 / +0.257 ms. They fell inside
the median absolute difference between successive controls, 0.515 / 53.292 /
66.254 ms on and 0.224 / 39.475 / 28.591 ms reduced. Other workers were active
on the machine and control frame p99 ranged from 6.129 to 128.489 ms. Loaded
scrubs took up to five harness frames in both builds with Motion on. The
reduced runs took up to five in the control and two in the candidate. The
paired bake deltas were +21.46 ms on and +17.24 ms reduced.

A second five-pair repeat started after both verification suites and package
smokes had finished. Every loaded scrub presented in one harness frame on
both builds. Median paired frame deltas were −0.439 / −0.500 / −0.525 ms with
Motion on and −0.125 / −0.501 / −0.716 ms reduced. The corresponding control
spreads were 1.114 / 1.063 / 0.798 ms and 0.726 / 0.747 / 0.835 ms.

| Motion and build | Frame p50 / p95 / p99 | Loaded scrub-to-present p50 / p95 / p99 | Worker bake |
| --- | ---: | ---: | ---: |
| On, control | 4.046 / 4.689 / 5.490 | 4.046 / 4.689 / 5.490 | 635.59 |
| On, N04aa | 3.664 / 4.961 / 5.193 | 3.664 / 4.961 / 5.193 | 764.26 |
| Reduced, control | 3.943 / 5.046 / 5.179 | 3.946 / 5.046 / 5.179 | 758.18 |
| Reduced, N04aa | 3.000 / 4.017 / 4.477 | 3.014 / 4.017 / 4.477 | 677.67 |

The repeat's texture payloads matched the first run exactly. Paired worker
bake deltas were −30.47 ms on and −19.07 ms reduced. Native bake samples
ranged from 523 to 832 ms, with the fastest in the N04l range. The spread
leaves the absolute typical bake on a quiet machine open. A one-ferry pose
update took 0.0002 ms at p95 on both compilers. Run the repeat with
`artifacts/n04aa/bench.ps1 -Pairs 5 -Directory paired-repeat`. Both sets of
raw reports are under `artifacts/n04aa/`.

**Cross-runtime handoff.** Keep road appearance tied to texel coverage and
keep the route geometry independent of the artwork. The native overview ink
provides a browser comparison for compact road readability, and the same
three-seed capture harness can check changes to the browser's road LOD.

## N04z - Transfer packets at an overwritten Stock boundary

Implemented on `t3/recover-stock-transfer-packets` from `8455dabd`
(v1.1.92). The atlas presents the requested snapshot with its retained
transfers. After a held graph or calendar scrub has presented and 150 ms have
elapsed since the last scrub input, the session checks whether the Stock
journal was replaced at that second. The forecast worker can then restore the
preceding published second and read that batch's exact records. Only the
atlas packet layer changes when recovery arrives. Motion Off keeps the held
packet display static.

The worker gives an interactive restore priority and checks cancellation
between replay seconds. A new scrub clears pending and displayed recovery.
Changing generations invalidates queued work and results. The job reuses the
existing one-restore reserve and keeps one recovered batch at the view layer.
There are no extra summary records, RNG draws, simulation changes, save fields
or action-journal writes.

The seed-42 crest smoke holds second 2 across a graph drag. It checks that the
one R10 to R09 packet from second 1 appears only after settling, matches the
preceding replay state and reaches the atlas pixels. It also verifies a new
scrub cancels pending recovery, a new generation discards it, Motion Off
retains the held packet and the displayed/live state and journal stay exact.

#### Windows verification

From the repo root with the toolchain linked, dot-source
`native/tools/env.ps1`. Run `cmake --preset $preset`,
`cmake --build --preset $preset` and
`ctest --preset $preset --output-on-failure --parallel 4` from `native/`
for `optimized` and `optimized-clang`. Use the
[N05b fixture and smoke commands](#n05b---development-iteration-loop) and
[N04n prepared starts](#n04n---run-time-outcome-and-restart). The crest
command takes `--capture DIR` and writes `11-stock-before-recovery.png` and
`12-stock-after-recovery.png` at the same held second.

Run parity from the repo root:

```powershell
foreach ($preset in 'optimized', 'optimized-clang') {
    $parity = "native/build/$preset/src/sim/waffle_parity.exe"
    $label = if ($preset -eq 'optimized') { 'optimized' } else { 'clang' }
    node native/reference/step-windows.mjs $parity
    node native/reference/replay-windows.mjs $parity --out-dir "artifacts/n04z/$label-replay"
}
node native/tools/check-forecast-compiler-parity.mjs `
    native/build/optimized/src/sim/waffle_parity.exe `
    native/build/optimized-clang/src/sim/waffle_parity.exe `
    artifacts/n04z/forecast-parity
```

Both presets passed 67 CTests and 37 explicit Windows game commands, including
desktop and compact captures. Each matched 30 step windows with 153
comparisons and zero masks, and 34 journals with 252 browser checkpoints and
55 expected rejections. The compiler comparison matched 32,001 summaries and 501
anchor-state digests per seed through second 32,000 for seeds 42, 1867 and 7.
The browser and reference capture inputs matched `db34da8e`, the source of
the reused browser corpus. The only reference-script change since that
capture added the replay runner's output-directory flag.

`npm run verify` completed the docs, architecture, reachability, asset and
browser build checks before a Windows build-preview request timed out. The
standalone `npm run test:build-preview` retry and
`npm run test:graphics-options` passed. The checkout's LAN preview served the
browser build after its cold startup.

#### Recovery cost

The desktop crest smoke times the frame that queues recovery, the frame that
draws the packet and the worker turnaround for 24 limited second-1 restores.
The MSVC sample at 1120 × 640 measured 1.339 ms median idle frame, 1.006 ms
queue frame and 1.603 ms recovery frame through present. The worker
turnaround was 0.259 ms p50 and 1.892 ms p95 in that sample. The Clang sample
measured 1.117 / 1.184 / 1.319 ms for the three frame timings and
0.139 / 0.333 ms for worker turnaround. These samples time a one-step
restore on this fixture. The reconstructed state occupied 479,238 bytes
on MSVC and 586,214 bytes on Clang. Forecast-charged storage grew by zero
bytes. Cancellation is checked before each replay second. The worker can
finish an anchor copy or replay second already in progress before it takes a
new seek.

#### Paired benchmark

Use two Windows MSVC optimized executables with identical art, an unmodified
`8455dabd` control and the N04z executable. Alternate order across pairs:

```powershell
& $game --seed 42 --size 1120 640 --bench 2400 $report --long-benchmark
```

The benchmark uses Direct3D 11 with vsync off on the i9-10900K and RTX 3080.
All runs reached second 32,192 and charged 212,391,143 forecast bytes. In the
first seven pairs, all 696 candidate and 785 control scrubs during forecasting
presented in one frame. One candidate scrub after forecasting took two frames
in a run with a 97.34 ms frame spike, of which 96.48 ms was render and present.
A repeat during other Windows test runs reached six frames on the candidate
and four on the control. A lower-contention set stayed within spread and had
one two-frame candidate scrub among 765. All 783 control scrubs in that set
presented in one frame.

The final seven pairs had no concurrent native game tests at launch. Every
one of the 814 candidate and 807 control scrubs presented in its requesting
frame. The table gives median per-run p50 / p95 / p99 in milliseconds. Spread
is the median absolute difference between successive controls.

| Metric | v1.1.92 | N04z | Median paired delta | Control spread |
| --- | --- | --- | --- | --- |
| Frame | 2.539 / 3.256 / 3.761 | 2.536 / 3.447 / 4.115 | −0.032 / +0.387 / +0.035 | 0.239 / 0.411 / 0.536 |
| Loaded scrub to present | 2.539 / 3.256 / 3.761 | 2.536 / 3.447 / 4.115 | −0.035 / +0.387 / +0.035 | 0.237 / 0.390 / 0.536 |

The paired deltas are within spread. Median replacement forecast time was
295.25 ms on the control and 305.91 ms on N04z. Median process private memory
was 425.1 MiB and 426.1 MiB respectively. Raw runs are in
`artifacts/n04z/paired/`, `artifacts/n04z/paired-repeat/`,
`artifacts/n04z/paired-quiet/` and `artifacts/n04z/paired-final/`.

**Cross-runtime handoff.** The browser's
[pointer settle gate](../src/views/ui-root/edge-transfer-scrub-gate.js) informs
the native 150 ms guard. The native fixture at seed 42, second 2 can exercise
the same consecutive Stock batches in browser latency and packet checks.
Measure the requested frame separately from the optional packet frame.

## N05e - Local crash and diagnostics bundle

`t3/native-crash-diagnostics` started from `8455dabd` (v1.1.92). Diagnostics
live in the app layer. Simulation state, seed streams, schemas, replay and
core/sim dependencies are unchanged. [Local diagnostics](WINDOWS.md#local-diagnostics)
documents locations, retention and ZIP contents.

### Verification procedure

From the repository root, source `native/tools/env.ps1`. From `native/`, run
`cmake --preset PRESET`, `cmake --build --preset PRESET` and
`ctest --preset PRESET --output-on-failure` for `optimized` and
`optimized-clang`. CTest's `local_diagnostics` runs
`waffle_diagnostics_test.exe --force-crash ROOT` before loading assets or
video. It checks a normal minidump, the note and pending notice, log rotation,
and ZIP extraction against forbidden-file sentinels. To exercise either
choice in the native notice, follow a fresh forced crash with
`waffle_diagnostics_test.exe --offer-crash ROOT`. The Release game rejects the
Development-only `--force-startup-crash` flag.

Run the [N05b fixture and Windows smoke matrix](#n05b---development-iteration-loop)
at 1120 × 640 and 640 × 360 on both presets, including both parity scripts.
Run `--interaction-smoke --seed 42 --size W H --capture DIR` on each size to
click **Copy diagnostics** and check the completion message during the
save/load flow. Use fresh capture directories.
Run `native/tools/package-windows.ps1`, extract the portable ZIP in Temp and
verify `--version` and `--smoke --seed 42` there.

Compare alternating base and candidate runs of
`waffle_native_game.exe --size 1120 640 --bench 2400 REPORT.json --long-benchmark`.
To exercise active bundle creation, place a test note and minidump in `ROOT/diagnostics`
and add `--bench-copy-diagnostics ROOT` to the candidate command. It requests
the same asynchronous copy as the title action on the first loaded forecast
frame. The report records the request time and `ROOT/diagnostics` gets the ZIP.

### Results

- Both Windows presets passed all 68 CTests and all 37 explicit runs from the
  matrix at the two sizes. Step parity matched 30 windows and 153 comparisons
  with zero masks. Replay matched 34 journals, 252 checkpoints and 55
  expected rejections. The Release crash flag returned usage code 2.
- A startup fault from `waffle_diagnostics_test.exe --force-crash ROOT` exited
  with exception `0xe057a11e`. It produced a normal dump and a crash note
  with the startup phase. A relaunch via `--offer-crash ROOT` exercised both **Dismiss**
  and **Show crash folder** on separate reports. Archives extracted cleanly,
  included four bounded logs, a note, a dump and preferences, and excluded the
  save sentinels. The in-game action was also checked in both capture sizes.
- `powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/package-windows.ps1`
  produced the N05a portable ZIP. In a fresh Temp extraction with a Windows-only
  `PATH`, `--version`, `--smoke --seed 42`, `--profile-startup REPORT.json --seed 42
  --size 640 360` and the rejection of `--force-startup-crash` all passed.
- With the pinned tools and dependencies present, `gradlew.bat :app:assembleDebug
  -Pwaffle.abi=x86_64 --offline --no-daemon --max-workers=3 --console=plain
  -I android-offline.gradle` built the full-art APK. The local Gradle init
  script pointed CMake at already-extracted pinned WebP source. `apksigner
  verify --verbose` passed. On the read-only `Waffle_N05c_API_34` emulator,
  `adb install -r APK` and `adb shell am start -W -n
  org.waffle.nativedemo/.WaffleActivity` passed in airplane mode. Home and
  relaunch wrote background and foreground events to the SDL preferences log.
  A malformed preferences file produced the same path-free warning in the file
  and `adb logcat -d -s WaffleDiagnostics:*`. The emulator was shut down.

Four repeat pairs ran sequentially on the i9-10900K and RTX 3080 at 1120 × 640
using MSVC optimized and D3D11. The control executable was built at `8455dabd`.
Each candidate archived a real test minidump, its note, the current log and
preferences. Values are p50 / p95 / p99 in milliseconds. The first two columns
are medians of per-run percentiles. Paired delta is the median of candidate
minus control within each pair. Control spread is the median absolute change
between successive controls.

| Metric | Control | Candidate | Paired delta | Control spread |
| --- | --- | --- | --- | --- |
| Frame | 2.426 / 2.957 / 3.169 | 2.357 / 2.980 / 3.598 | −0.045 / −0.178 / +0.104 | 0.097 / 0.303 / 0.413 |
| Loaded scrub to present | 2.428 / 2.970 / 3.169 | 2.356 / 2.995 / 3.598 | −0.046 / −0.182 / +0.104 | 0.095 / 0.295 / 0.413 |

The archive request took 0.013–0.024 ms on the main thread. All four archives
completed. Every loaded scrub presented within one frame and all forecasts
reached second 32,192. Paired changes were smaller than the control spread.
The first four pairs included control stalls over 200 ms and are retained
separately from the repeat. Raw results, captures and the local verifier are
under `artifacts/n05e/`.

**Cross-runtime handoff.** Keep diagnostic file writes at lifecycle, failure
and user-action boundaries. The native result measures a background ZIP
request on a loaded scrub frame. Browser storage and its own frame budget
need separate verification if a similar action is introduced there.

The Android package uses platform tombstones for native faults. A Windows
symbol archive for distributed builds and physical Android validation remain
open.

## N05f - Save portability, upgrade and rollback

Started on `t3/native-save-portability` from `2c62cb24` (v1.1.93).
Native Save 1, GameState 53 and browser runner 33 remain unchanged. The
importer accepts the browser's snapshot-only export and gives explicit
messages for empty and unrecognized files. Slot inspection reports read
failures through local diagnostics using fixed labels. Android's import
picker accepts all document types so it can select `.save` backups, which
Android's MIME filter omitted when the same picker admitted JSON.

### Reproduction

From the repository root, source `native/tools/env.ps1`. Use detached
worktrees at `4e5bb119` (v1.1.85), `96923091` (v1.1.88) and `8455dabd`
(v1.1.92). Link each worktree's `native/.tools` to the pinned tools. Use
`native/tools/package-windows.ps1` where present. For v1.1.85 and v1.1.88,
configure `optimized` and build `waffle_native_game`, since those commits
predate the ZIP packager.

The opt-in probe links each revision's own native save codec, slot writer,
and replay. Run the following configure and build commands from each
worktree's `native/` directory. Set `$candidate` to the absolute root of
the N05f checkout.

```powershell
$include = "$candidate/native/src/tests/save_portability_probe.cmake"
$source = "$candidate/native/src/tests/save_portability_probe.cpp"
cmake --preset optimized "-DCMAKE_PROJECT_waffle_native_INCLUDE=$include" "-DWAFFLE_SAVE_PORTABILITY_SOURCE=$source"
cmake --build --preset optimized --target waffle_save_portability_probe
```

From the N05f root, run `node native/tools/check-save-portability.mjs
artifacts/n05f 1.1.85=PROBE85 1.1.88=PROBE88 1.1.92=PROBE92
1.1.93=PROBE93`. Replace each probe placeholder with its
`native/build/optimized/waffle_save_portability_probe.exe` path. The script
generates browser exports using the current browser's serializer. Each
writer replays those inputs and writes native slots at a normal journal
frontier and during a timed Vassal resolution. Readers compare state,
journal and continuation digests and assert byte-for-byte preservation of
the source slot. The script also checks a genuinely unsupported envelope
version, raw reference states, and a browser export with no timeline.

In both Windows presets, `ctest --preset PRESET -R connected_save_slots
--output-on-failure` checks backup export, deletion of the original slot,
restore to a different slot, and load. It also checks truncated, bad-checksum,
empty and foreign saves, plus a read-only overwrite destination. The test
requires the existing slot to stay byte-identical and the diagnostics log
to omit paths. The full Windows verification uses the N05b fixture and smoke
matrix, the two parity scripts, the portable ZIP and the N05e paired benchmark
command at 1120 × 640.

### Results

| Windows writer | Read in v1.1.93 | Reads v1.1.93 |
| --- | --- | --- |
| v1.1.85 · `4e5bb119` | Matched | Matched |
| v1.1.88 · `96923091` | Matched | Matched |
| v1.1.92 · `8455dabd` | Matched | Matched |

All 32 ordered writer/reader and fixture combinations matched, including
same-build controls. The ordinary fixture saved at second 7 with one
decision. The timed Vassal fixture saved at second 81 with eight decisions.
Its digest `8876528819945596909` continued to `8760195319550040283` at
second 229, matching the browser export after resolution. This schema
supports rollback among these releases. A fixture marked Save 2 returned
**Incompatible save version** in all four builds and remained byte-identical.

The independently launched games also wrote a seed-42 slot at second 148
with five decisions. The v1.1.93 reader reproduced all three older writers'
digest `8410602962500785980`. The three older readers reproduced that
digest from the unmodified v1.1.93 game's slot. The browser's raw opening
and tick fixtures and its runner exports, including the snapshot-only
variant, retained their digests after saving and reopening natively.

On the read-only `Waffle_N05c_API_34` emulator at 420 dpi, the v1.1.92
picker disabled a `.save` it had just exported. It imported the current
browser's JSON to Slot 3 at second 81.
The v1.1.93 picker enabled that same backup and restored it to Slot 2.
Windows replay of both Android slots matched the original state, journal,
and continuation digests. The v1.1.92 same-version reinstall and the
v1.1.93 upgrade kept the original Slot 1 and browser-import Slot 3 bytes.
Reinstalling the corrected v1.1.93 APK with `adb install -r` kept all
three slots byte-identical. Continue reopened Slot 2, and exporting that
slot through the Android picker again produced the same state and journal.
Density was reset and the emulator was shut down after testing.

Both Windows presets passed all 68 CTests and all 37 explicit app runs at
1120 × 640 and 640 × 360. Both matched 30 step windows and 153 comparisons
with zero masks, plus 34 replay journals, 252 checkpoints and 55 expected
rejections. The step and replay scripts used the N05e captures with
identical browser and reference sources. `native/tools/package-windows.ps1
-Preset PRESET` built both portable ZIPs. With a Windows-only PATH, their
Temp extractions passed `--version`, `--smoke --seed 42` and
`--save-smoke DIR --seed 42`. APK bootstrap with
`-Abi x86_64 -OutputDirectory artifacts/n05f/candidate-android` built and
inspected the full-art debug APK. Commands, results and picker captures are
under `artifacts/n05f/`.

Four alternating pairs used the optimized MSVC builds on Direct3D 11 and
an RTX 3080, with `2c62cb24` as control. Each ran
`--seed 42 --size 1120 640 --bench 2400 REPORT.json --long-benchmark`.
Median frame p50 / p95 / p99 were 4.946 / 6.110 / 7.219 ms for control
and 5.021 / 5.983 / 6.322 ms for N05f. The paired changes were
+0.058 / −0.178 / −0.522 ms, within the control spreads of
0.168 / 0.393 / 1.512 ms. All eight runs forecast through second
32,192. Each candidate loaded scrub presented within one frame. One
control run had a 19.801 ms frame p95. The repeat and the first set taken
during builds are under `artifacts/n05f/bench-quiet/` and
`artifacts/n05f/bench/`.

**Cross-runtime handoff.** The fixture generator uses the browser runner's
serializer. It compares the exported browser snapshot with native replay
at the saved frontier and after the pending decision resolves. Future
changes to captured state or action serialization can rerun this check
alongside the browser's own save tests.

### Installed picker checks

On Android, use **Save & menu → Export backup**, choose Downloads, type a
filename ending in `.save`, and tap **Save**. Return to the title, use
**Load → Import save**, choose that file in Downloads, and select a different
slot. Force-stop, run `adb install -r APK`, reopen the game and load the
imported slot. A debug APK permits `adb shell run-as org.waffle.nativedemo
sha256sum files/saves/slot-2.save` before and after reinstall.

On Windows, the automated tests pass the selected filename to the same shell
methods as the picker. To check the OS dialog itself, repeat export and import
in the extracted build and select a fresh slot.

## N05g - One-command Windows verification

`t3/native-verification-runner` started at `2c62cb24` (v1.1.93). The
[pre-integration verifier](README.md#pre-integration-verification) drives the
existing native game, browser fixtures and parity tools through their normal
entry points. It records checks and stage timings in a fresh run directory.

Run from the repository root with the shared `native/.tools` junction. The
timed runs used a read-only supervisor corpus. Its checkout matched
`2c62cb24` for `src` and `native/reference`. A separate
`node native/reference/trace.mjs seed-1 seed-1-vassal-death` regenerated
matching sample traces and a step snapshot into a fresh directory.

```powershell
$env:WAFFLE_NATIVE_REFERENCE_DIR = '<directory containing traces and windows>'
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -Quick
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -Quick -Dev -Package
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -Quick -Preset optimized-clang -Package
powershell -NoProfile -ExecutionPolicy Bypass -File artifacts/verify-native-break-one-smoke.ps1
```

Each listed run has a `summary.json` at `artifacts/verify-native/<run>/`.

| Run | Seconds | Result | Run directory |
| --- | ---: | --- | --- |
| Full | 1684.69 | Exit 0, 104 passed | `20261129T074810860Z-40585cd3` |
| Quick | 171.79 | Exit 0, 15 passed | `20261129T080048745Z-24c437a8` |
| Quick, Development and package | 152.08 | Exit 0, 24 passed | `20261129T081332489Z-e33ccd32` |
| Quick, Clang and package | 96.47 | Exit 0, 20 passed | `20261129T081710331Z-75911389` |
| Quick with a missing settlement save | 158.71 | Exit 1, 14 passed and 1 failed | `20261129T080341078Z-4ade7e65` |

The full run includes a cold Clang build. Both optimized presets passed 68
CTest cases and all 40 app checks. Each passed 30 step windows with 153
comparisons, and matched 34 journals, 252 replay checkpoints and 55 expected
action rejections. Compiler forecast parity matched three seeds through
second 32,000. Both optimized builds returned exit 2 and usage for the
Development flags. Quick ran 59 CTests and six desktop app checks.

The scratch script supplied a missing save to the settlement smoke. Its
exit 1 was reported in the console and JSON, and interaction and replay
parity still passed. The Development and extracted ZIP smokes also passed
separate 640 × 360 invocations. The package probe extracts into a short
per-compiler directory to stay within the game's Windows path limit.

`npm run verify` passed after two preview request timeouts. The isolated
preview test also passed. Process inspection found zero game/demo processes
from this worktree after verification.

Native CI remains pending Cam's decision.

## N06b - Shared input-to-visible latency fixture

The seed-42 fixture uses a single captured opening through terminal second
5634 in both full-art atlases, including the overwritten Stock boundary at
second 2. Native runs the probe in a dedicated SDL loop. Browser timing
uses the existing test-link entry and observes the actual Pixi stage
draw, the following animation callback, and Chromium presentation feedback
where the frame ID matches.

[Desktop and Pixel commands](docs/input-latency-fixture.md) and
[assessment results](docs/cutover-assessment.md#shared-scrub-fixture-n06b).
The Pixel recipe is for Cam's physical-device verification.

Five alternating pairs on the shared Windows desktop produced 240 exact
restores per runtime. Native SDL present p50 / p95 / p99 were
13.71 / 14.03 / 14.54 ms, and Chrome compositor presentation was
223.88 / 283.44 / 418.71 ms. The assessment records spread, frame
counts, pacing and process memory. The full-art arm64 debug APK built
and passed package inspection. Raw evidence is in `artifacts/n06b/`.

The ordinary rendering loop has no per-frame probe. The existing
vsync-off benchmark passed eight MSVC control/candidate pairs, alternating
which binary ran first. Median paired frame deltas were +0.112 / −0.090 /
+0.006 ms at p50 / p95 / p99. Successive control differences were
0.082 / 0.352 / 0.237 ms, so p50 retains a small unresolved shift on this
host. An earlier fixed-order series recorded +1.027 ms at p99. That
increase did not repeat in the counterbalanced runs. Both series are
retained under `artifacts/n06b/paired*/`.

Both Windows optimized presets passed all 68 CTests and the 40-run app
smoke matrix with the dummy video and software test renderer. Each matched
30 step windows with 153 comparisons and zero
masks, plus 252 browser replay checkpoints and 55 expected rejections.
Use the [N05b commands](#n05b---development-iteration-loop) for the app matrix,
with save-slot smoke at both widths and a direct browser-state import.
The pinned browser reference corpus was reused from the v1.1.93
supervisor run.

## N07a

Layout audit against browser v1.1.94 at `ba97ca82`.
[Layout parity specification](docs/layout-parity.md) records the browser's
geometry, control ordering, screen and overlay flow, required art and
packaging, plus five bounded rebuild items. The Atlas/HUD/dock item owns the
shared anchors. Settlement, Vassal and Life Map, Shop and Library, and shell
and outcome can build against those anchors.

The optimized Windows build produced the native baseline. Browser evidence
uses the ordinary menu and Playwright test-link fixtures. Paired sheets and
their per-screen source paths and gaps are under `artifacts/n07a/`. The main
sizes are 1120×640 and 640×360, with 915×412 landscape samples and a 412×915
browser shell sample. The native CLI requires a width of at least 640 and
the Android game locks to landscape. See the specification for the capture
commands and evidence limitations.

No runtime code or rules changed. Next is a rebuild of the shared Atlas
shell and transport with the same comparison scenes.

## N07b - Atlas, HUD, dock and transport

The Windows connected game fits the 2424 × 1080 playfield inside the SDL safe
area. The shared frame carries the full-width atlas, slim HUD, left Coming Dark
reader, right regional reader, round navigation pads and Present clock. The
bottom centre uses the browser's parchment assembly and the right anchor holds
the signed transport lever, concentric Sun/Moon compass and atlas camera tools.
Selection picks regional graph scope, and the regional return restores
Civilization. The current bases for Chaos, Resources and Population use native
forecast series. N07g owns the final baskets, icon key, line selection and map
overlays.

The [layout contract](docs/layout-parity.md#layout-contract) records the fitted
frame, body, rail, dock, overlay and independently registered fragments for the
five following items. The existing Settlement, Life Map, Shop, Library, title,
save and outcome flows use the shared frame. The work changes the application
and UI readings. GameState, actions, RNG and authoritative replay are unchanged.

From the repository root, dot-source `native/tools/env.ps1`, then build with
`cmake --build --preset optimized` from `native/`. Open
`native/build/optimized/waffle_native_game.exe --seed 42` from the repository
root. Tap a crest and return with the region reader's close button. Tab through
the graph controls, drag the rings and the graph, then use Present to return to
committed time. The hourglass opens forecast follow, Motion and map graphics.

The interaction smoke reaches Motion and forecast follow through the hourglass,
uses the plot's keyboard zoom and checks the fixed graph presets. The time
inspection smoke covers both concentric ring targets, all three compact tab
targets, the key, focus, and Present after an in-flight restore. Crest verifies
the map bounds and close-to-Civilization route. Stock recovery samples the open
atlas, and territory cycling starts in the selected region's graph scope.

### Pause handoff

- The MSVC optimized build passed all 68 tests in the latest run. The targeted
  Crest, interaction and territory retries passed at 1120 × 640 and 640 × 360.
  The 915 × 412 dummy-renderer captures passed the standard, crest, Coming Dark
  and time inspection flows. The Clang optimized build completed before the last
  crest smoke adjustment, which waits for the camera to settle before sampling
  hover coordinates.
- An earlier MSVC full verification attempt passed 30 step windows / 153
  comparisons and 34 journals / 252 checkpoints. That attempt caught a compact
  Shop receipt overlapping the compass and smoke expectations tied to the old
  layout. The interim Shop reader now scrolls above the compass, the territory
  smoke starts in regional scope, and the Motion smoke compares exposed
  atlas pixels. The verification attempt before the pause cleared CTest and
  was stopped in the app matrix. Its log is
  `artifacts/n07b/verify-acceptance.log`.
- Android staging uses the same manifests. Staging copied all 21 UI files and
  matched the browser scroll's SHA-256
  `26BB13DA7DCCA16AB60B3382E90E0B2D7D04619DB1A197C5D3D0AB812EAA7DED`.
  APK installation and physical Android validation remain separate checks.
- Three-size comparison sheets and pane sources are in
  `artifacts/n07b/sheets/` and `artifacts/n07b/sheet-index.json`. The primary
  browser atlas uses seed 42 in full graphics. The pressed pad uses a prepared
  seed-123 browser capture and the tenure uses its own prepared fixture. The
  earlier native layout has no round-pad press frame.

### Frame benchmark

Seven alternating MSVC optimized D3D11 pairs at 1120 × 640 on the RTX 3080
used `--seed 42 --size 1120 640 --bench 2400 REPORT.json --long-benchmark`.
The control was compiled from `97cc39a5`. Values are per-run percentile
medians in milliseconds. The deltas are medians across matched pairs, and
spread is the median absolute difference between successive control runs.

| Metric | Control p50 / p95 / p99 | Candidate p50 / p95 / p99 | Paired delta | Control spread |
| --- | --- | --- | --- | --- |
| Loaded frame | 2.901 / 3.689 / 4.237 | 2.789 / 3.600 / 4.285 | +0.217 / +0.022 / +0.423 | 0.799 / 1.450 / 1.420 |
| Loaded scrub to present | 2.901 / 3.689 / 4.237 | 2.810 / 3.600 / 4.369 | +0.239 / +0.022 / +0.611 | 0.802 / 1.450 / 1.420 |

Both metrics stayed within the measured control spread. Loaded scrub p50, p95
and p99 each presented in one frame in both builds. Raw runs and the aggregate
are in `artifacts/n07b/bench/`. The compact plot's event hit bands now scale with
its height so the central scrub lane stays available to touch. Keep that
distinction in compact browser graph work that changes marker targets.

### Completed verification

The full verifier ran from the repository root at `232277ac` and exited 0
with 118 checks passed, zero failures and zero skips. The reference corpus was
baked on this branch while the browser simulation sources matched `97cc39a5`.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -Package -ReferenceDirectory artifacts/verify-native/20261129T235838762Z-39dc2786/reference
```

- MSVC and Clang optimized builds each passed 68 CTests and the full app
  smoke matrix at 1120 × 640 and 640 × 360.
- Each compiler matched 30 step windows and 153 comparisons, plus 34 replay
  journals covering 18 action kinds and 252 checkpoints. Cross-compiler
  forecast parity matched three seeds through second 32,000.
- Both portable Windows ZIPs built and extracted successfully. Version,
  connected and Settlement smokes passed from the extracted installs, with
  both smoke sizes covered.

The report is `artifacts/verify-native/20261130T061948975Z-bac10e64/summary.json`.
The resumed run required no source fixes. Benchmark follow-up stays with the
supervisor.

## N08a - Native developer tools scope (done)

[Developer tools scope](docs/developer-tools-scope.md) inventories the v1.1.95
browser tools and the native equivalents. Native can open compatible captured
settings, card data, Lifegraph rules and supported seeded worlds. Browser-side
Gym and authoring editors can feed native through a launched state's capture.
Authored topology needs separate admission and Atlas work.

Start with a disposable capture CLI and a small Development launcher for Cam
and verification. Work on file admission can begin before the N07 rebuild.
Mount the launcher after N07b/N07f and restore panels as N07c–g land. Follow
with Vassal candidate staging and ready-to-play node cases if Cam wants them.
The scope records tool sizes, verification and the open decisions.

Evidence uses `npm start` and the named browser/model probes.
`npm run check:docs` and `npm run verify` passed, the latter on retry.
Probe results and limits are recorded in the scope, with details under
`artifacts/n08a/`. This was a docs-only item.

## N05h - One-step phone install

Started on `t3/native-phone-install` from `eb4274b2` (v1.1.95).
`native/tools/phone-build.ps1` builds the full-art arm64 debug APK and
serves it on port 5200. `-Install` updates and launches an already connected
ADB device.

From the checkout, run
`powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone-build.ps1`.
Keep PowerShell open and open the printed URL on the Pixel on the same local
network. Tap **Download APK** and open it from **Downloads**. Tap **Update**
over the existing install to keep saves, or **Install** the first time.
If Android blocks the source, tap **Settings**, enable **Allow from this
source**, and return to the installer. If the update still fails, leave the old
game installed and check the exact error. See [Test on your phone](README.md#test-on-your-phone).

APK version name and version code come from the game version in
`package.json`. At v1.1.95, the new code is 1001097, up from legacy code 1.
The existing title and diagnostics already expose the build identity.
This work does not change simulation, RNG, save formats, replay or UI layout.

The signed arm64 APK downloaded over the Windows host's Ethernet address
matched the original by SHA-256. The server returned 404 for checkout and
build-log paths, rejected POST, and stopped with Ctrl+C.

An API 34 x86_64 Pixel 6 Pro AVD, made from the installed SDK image,
reported ARM64 translation support. Its legacy x86_64 APK from `eb4274b2`
created a manual Slot 1 and an autosave. The downloaded arm64 APK installed
with `adb install -r` and launched as arm64. Both save hashes stayed equal
and Slot 1 reopened to the Atlas. The title displayed the short commit and
the diagnostics ZIP contained the full commit. A separate `-Install -Serial`
invocation reinstalled and launched the game on the AVD. Evidence is in
`artifacts/n05h/`. The AVD was deleted after testing.

Windows `powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -Quick -Package`
passed 20 checks with zero failures or skips. That includes 59 CTests,
the optimized app smokes, 153 step comparisons, 252 replay checkpoints
and the extracted ZIP's version and launch checks. See
`artifacts/n05h/verify-native-final/summary.json`.

ADB listed no attached device. The remaining check is Cam's physical Pixel
download, installation and first launch after integration.

## N07g - Graph tabs and regional overlays

The atlas defaults to Population. Its three traces count all residents, Crown
regions and player regions on one scale. The same readings apply to a selected
region. The Chaos tab uses the browser design's global Monsters, Chaos Resistance
and Chaos Income at both scopes, with regional retention risk and active Unrest
on the atlas. Population keeps its normal crests and adopts the Unrest countdown.
Resources shows player-held Food and Currency at Civilization scope and installed
Stock types at regional scope. It groups identical sets of traits, keeps empty
holders at zero, and shows local amounts and supply warnings on the atlas.

The single key reads drawn ink. Hover leaves viewed time in place, a plot tap
still scrubs, and repeated taps cycle coincident traces. Left and Right work
on a focused tab or key. The graph retains the original tab and basket when
browsing a held previous forecast.

The read model adds region control, census totals and compact Stock amounts to
the existing summaries. Regional badges use the same displayed snapshot as
the atlas and the same camera transform as its crests. Simulation, save data,
RNG, action dispatch and authoritative replay use the same paths as N07b.

The Windows time-inspection fixture passed at 1120×640, 640×360 and 915×412.
The capture directories are `artifacts/n07g/before/` and
`artifacts/n07g/final/`. The smoke checks mouse hover, touch selection and
overlap cycling, keyboard selection, exact regional Stock reads and the map
overlay revision in the frame that presents the restored second. Crest and
Chaos smokes passed at 1120×640 and 640×360. The chart envelope and chronicle
tests passed. Start the atlas with
`native/build/optimized/waffle_native_game.exe --seed 42 --size 640 360`.
The frozen browser build supplied all six tab/scope captures at each of the
three sizes. `artifacts/n07g/pairs/index.json` records the source frames and
labels gaps where the control had no corresponding interaction or capture.

The MSVC CTest sweep passed 67 of 68 tests. The desktop interaction smoke
lost a timed comparison during that run and passed when re-run by
`ctest --preset optimized --rerun-failed --output-on-failure`. The native
step windows matched 153 comparisons with zero masks. Replay windows matched
34 journals, 252 checkpoints and 55 rejections.

The first comparable RTX 3080 Direct3D 11 runs of `--bench 2400 <json>
--long-benchmark` at 1120×640 covered the same second 32192. The control and
candidate had 115 and 129 loaded scrub samples. Frame p50/p95/p99 were
4.605/6.294/7.393 ms and 4.225/5.436/7.247 ms. Loaded scrub p50/p95/p99 were
4.617/6.294/7.393 ms and 4.243/5.436/7.247 ms. The maximum was one frame in
both runs. Chart bytes grew from 8,054,128 to 9,861,024. Summary transfer
p50/p95 were 0.229/0.361 ms and 0.378/0.725 ms. Twenty-region transfer
payloads grow from 2,752 to 3,728 bytes per second. The following control
run collected only four loaded samples, and the next control timed out at a
session checkpoint. Use `artifacts/n07g/control-*.json` and
`artifacts/n07g/candidate-*.json` for the individual runs.
Two further complete pairs reached second 32192. Across pairs 1, 4 and 5,
frame p50/p95/p99 ranged 4.605–5.381/5.851–30.395/6.237–31.877 ms for the
control and 4.225–4.827/5.436–5.775/6.054–7.247 ms for the candidate.
Loaded scrubs in every retained candidate run presented in one frame.
The control's fourth and fifth runs recorded 111 and 55 loaded samples.
The candidate's recorded 117 and 115.

The first full verifier attempt recorded a Vassal fixture timeout, an MSVC
link blocked by a running capture and a clang configure timeout. The result
is `artifacts/verify-native/20261130T075137819Z-5e9cfde2/summary.json`.
The clean rerun passed all 104 checks in 931.41 seconds with zero failures
or skips. That includes 68 CTests per preset, the complete desktop and compact
smoke matrix, step and replay windows on both compilers, and identical MSVC
and clang forecasts for three seeds through second 32000. It used
`powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -ReferenceDirectory <N05h corpus>`.
The result is `artifacts/verify-native/20261130T082434206Z-a2d21d77/summary.json`.

The regional Stock summary has five type slots, covering the five Practice
sockets and the authored storefronts with at most four goods. A custom save
with more than five distinct market types can exceed that presentation limit.

The native chart retains zoomed envelopes for the fixed baskets and the
existing forecast overview. It reads close zoom and hovered values from
published exact summaries. The browser's reveal limit and sampled-line
selection contract apply to the native reader. A browser cache can use the
same fixed-basket approach with its own wire and storage budget.

## N07c - Settlement destination and contextual inspection

The [Settlement layout](docs/layout-parity.md#settlement-card-inspection-and-reform)
uses the shared safe-area frame. The site and cycle controls, survival,
Overview and Demographics, and utilities occupy the top rail. Regional Stock,
five Practice slots and the construction strip, and population sit in the
body above the existing dock. A neutral settlement opens its storefront.
Atlas selection retains the regional reading. Garrison assignment temporarily
uses the Atlas and highlights its eligible targets. The portrait locates the
viewed Vassal on the Atlas.

- Practices move from their own tab to the Overview board. A card's quick
  rule opens on mouse hover or touch hold. Pinning opens the shared inspector
  with staffing, inputs and providers, Stock, Charge, activity, multiplier
  sources and glossary links.
- Structures move to the construction strip. A pinned tile keeps the progress
  versus built comparison, per-cycle costs, base modifiers, housing and upkeep.
- Census becomes Demographics. Age, residency, allegiance, class, housing
  and meals are directly inspectable. Growth rates live with residents,
  retained population events live under Last Moon, and staffing and Elder
  Order are available from the construction strip and Elder cohort.
- Local Moon opens the current or latest six-phase report beside Population.
  The compass's shared phase reference remains available below the body.
- Regional Stock stays on the board behind its pinned reading, with named
  sources, capacity, local meal priority and itemized priced offers.
- Practice Reform goes through the Life Map node's detached Shop tableau.
  The ordinary Settlement board is an inspection surface. The forecast
  smoke still uses its prepared reorder action to exercise the same replay
  and forecast replacement fixture.

Mouse, keyboard and SDL finger tests use the same native controls. All reads
derive from the displayed snapshot. No simulation, RNG, save or journal
changes are needed.

Shared changes are in `connected_view.cpp/.hpp` and `connected_controls.cpp`
for overlay drawing, input priority, focus and navigation. `connected_life_view.cpp`
handles the two destinations, `connected_shell_view.cpp` resets them on a new run,
and `connected_card_view.cpp` resets the Settlement anchor when the shared
inspector closes. The shared inspector keeps the same entry point. The
capture cue in `connected_main.cpp` follows the forecast-edit scene.

`connected_smoke.cpp` exercises Overview and Demographics through their actual
controls, checks that closing readings retains the origin, and checks garrison
highlights when the Atlas is visible. The Life Map smoke returns to the Atlas
before checking map labels and still checks detached Reform checkout against
authoritative replay. The Research smoke uses the installed Practice control
to reach the same inspector.

### Captures and benchmark

The Windows smokes cover mouse hover and pinning, SDL finger holds and taps,
keyboard tab selection and focus return, both site chevrons, the neutral
storefront, garrison assignment and recall, and the Life Map Reform checkout.
The 915×412 Settlement, Territory and Life Map smokes exited 0.
The browser layout captures use v1.1.97, fingerprint `b084a5a039ba`, from the
local preview at port 18197. The 915×412 captures use a landscape viewport
on desktop. The 24 comparison sheets under `artifacts/n07c/sheets/` include
browser and updated native frames for every case. The baseline smokes missed
the quick card read and both site-cycle frames. The comparison index at
`artifacts/n07c/sheet-index.json` marks those baseline panes.

An initial comparison found extra Atlas scrub work from the illustrated board.
The Atlas regional reading now updates compact ledgers and board summaries.
It opens the same pinned Practice rules on demand. The full illustrated board
is built for the Settlement destination.

The MSVC optimized builds at 1120×640 used the same workload:
`--seed 42 --size 1120 640 --bench 2400 REPORT.json --long-benchmark`.
The control was compiled from `8badcbb4`. Four alternating pairs completed.
A fifth control run missed the overlap between scrubbing and forecast
replacement during parallel work.
Times are per-run percentile medians in milliseconds, paired deltas are
the median candidate minus control across pairs, and spread is the median
absolute difference between consecutive completed controls.

| Metric | Control p50 / p95 / p99 | Candidate p50 / p95 / p99 | Paired delta | Control spread |
| --- | --- | --- | --- | --- |
| Loaded frame | 4.213 / 4.856 / 5.330 | 4.101 / 4.826 / 5.650 | −0.114 / +0.064 / +0.098 | 0.079 / 0.545 / 1.788 |
| Loaded scrub to present | 4.215 / 4.856 / 5.330 | 4.106 / 4.920 / 5.958 | −0.111 / +0.064 / +0.406 | 0.077 / 0.545 / 1.788 |

The positive paired deltas were within control spread. Loaded scrub p99 was
one frame in every completed run. One candidate run recorded a two-frame
maximum. Raw results are in `artifacts/n07c/bench-final/`.

### Verification

From the repository root, the full verifier exited 0 with 104 checks passed,
zero failures and zero skips. It used the N07b browser corpus from
`20261129T235838762Z-39dc2786`. The browser and reference sources match the
corpus revision. Both optimized profiles passed all 68 CTests and the desktop
application matrix. Forecast compiler parity matched three seeds through
second 32,000. The run report is
`artifacts/verify-native/20261130T083432155Z-bb56ed78/summary.json`.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -ReferenceDirectory $reference
```

Here `$reference` is the N07b run's `reference` directory with `traces` and
`windows`. The 915×412 capture run used these commands from the repository
root with `SDL_VIDEODRIVER=dummy` and a fresh output directory per command.

```powershell
$game = 'native/build/optimized/waffle_native_game.exe'
& $game --settlement-smoke --seed 42 --size 915 412 --capture $settlementCapture
& $game --territory-smoke artifacts/n07c/fixtures/territory.json --seed 42 --size 915 412 --capture $territoryCapture
& $game --life-smoke artifacts/n07c/fixtures/life --seed 42 --size 915 412 --capture $lifeCapture
```

From `native/`, `ctest --preset optimized --output-on-failure --parallel 1`
exited 0 with 68 tests passed. The MSVC step replay covered 30 windows and
153 comparisons. The action replay matched 34 journals and 252 checkpoints.
Separate Vassal smokes at 1120×640 and 640×360 passed all 15 browser exhibits
after restoring the portrait shortcut to the Atlas.

`npm run check:docs` and `git diff --check` passed. The capture server was
stopped and the detached control build was removed. Physical phone testing
remains in the integration pass.

## N07f - Chronicle Gate, save slots and outcomes

N07f rebuilt the title, slot book, pause shell, opening feedback and run
outcome on `t3/native-layout-shell-outcome`, based on `8badcbb4`. The illustrated
shell uses the browser's Chronicle Gate and the native safe area. Continue is
available once a readable save exists. New Game chooses one of three slots and
confirms replacement before opening. Load and Import retain their own back paths.
The compact book keeps Back outside the scroll area and shows when slots continue
below it. The pause shell holds the player's view or the opening reveal.

Loading stays in the shell. During the reveal the ordinary atlas, HUD and dock
remain in place. The foreseen ending leads back through Present to Choose Vassal.
Minimising an ending keeps history and the survival HUD details entry available.
Restart confirms before opening the slot book and can return to the ended run.
These changes use existing session commands and save serialization. Simulation,
RNG, action journals and authoritative replay are unchanged.

From the worktree root, dot-source `native/tools/env.ps1` and build with
`cmake --build --preset optimized` from `native/`. Launch
`native/build/optimized/waffle_native_game.exe` without arguments to open the
title. Enter seed 42, choose New game and pick a slot. Open Save & menu during
the reveal, choose Continue, and let the foreseen ending open. Use Present to
reach Choose Vassal, or choose Minimise · Browse history to keep the forecast
visible. The survival HUD reopens its details. Try Load game and Save to slot
at `--size 640 360` and `--size 915 412`. Wheel, touch drag, arrows, Page Up,
Page Down, Home and End scroll the book while Back stays in place.

Slot-bound runs write to their active manual slot. Direct launches continue
to use Autosave until a manual slot is selected. The initial slot write waits
for the opening forecast. Save recovery, portable export and import retain
their replay checks. The Development-only launcher entry is reserved for N08a.

The optimized shell and interaction CTests and the save-slot CTest passed
together. The 915 × 412 software-renderer shell smoke exercised wheel,
keyboard and SDL touch scrolling, including opening pause and resume. At the
same size, the run smokes reached Monster Overrun, Dynasty Complete and
territorial loss. The shell preferences smoke reopened the settings saved by
the preceding shell run. The restart check verifies both save digests after
slot selection and the old digest after cancelling. The seeded interaction and
startup probes now render the slot book before activating a destination.

```powershell
# From native/ with native/tools/env.ps1 already dot-sourced
ctest --preset optimized --output-on-failure -R 'connected_(interaction|save_slots|shell)'
# From the repository root with a fresh capture directory
native/build/optimized/waffle_native_game.exe --shell-smoke --seed 42 --size 915 412 --capture artifacts/n07f/phone-shell
```

Seven alternating optimized D3D11 pairs used
`--seed 42 --size 1120 640 --bench 2400 REPORT.json --long-benchmark`
with a control built from `8badcbb4`. Values below are medians of the
per-run percentiles in milliseconds, followed by paired median deltas and
median differences between successive controls.

| Metric | Control p50 / p95 / p99 | Candidate p50 / p95 / p99 | Paired delta | Control spread |
| --- | --- | --- | --- | --- |
| Frame | 5.085 / 7.005 / 7.687 | 5.486 / 6.712 / 7.066 | +0.104 / −0.014 / −0.224 | 0.898 / 10.041 / 16.828 |
| Loaded scrub to present | 5.093 / 7.005 / 7.687 | 5.515 / 6.810 / 7.654 | +0.031 / −0.195 / −0.033 | 1.368 / 11.594 / 16.828 |

Both sets of paired deltas stayed within control spread. Median per-run
loaded scrub latency was one frame at all three percentiles. The final
paired measurements are in `artifacts/n07f/bench-acceptance/`. Earlier
contended trials in `artifacts/n07f/bench/` and `artifacts/n07f/bench-final/`
recorded wider present-time differences and one timed-out run.

Shared edits for integration:

- `connected_controls.cpp` routes shell Back, focus, wheel and touch scrolling,
  opening pause, Present and the two restart confirmations.
- `connected_view.cpp` and `connected_view.hpp` mount the shell, keep terrain
  uploads available during loading and draw the outcome clock. The Gate uses
  a cover blit in `sdl_rml_renderer.cpp` and `sdl_rml_renderer.hpp` because the
  RmlUi decorator omitted the background on some captured surfaces.
- `connected_smoke.cpp` checks the fixed Back control, slot input and save
  digests, opening hold and end details. The save probe polls the shell after
  reopening so it verifies the recorded saved frontier.
- `browser-art.txt` packages the browser's Gate. The layout parity spec and
  coverage inventory record the completed shell and outcome surfaces.

The image index is `artifacts/n07f/pairs/index.json`. It includes the 33
browser/native comparisons for the title states, slot books, pause, loading,
reveal, endings and history across 1120 × 640, 640 × 360 and 915 × 412. The
before/after series labels screens without a corresponding baseline capture.
The browser reference uses captures from v1.1.97 and labelled v1.1.94 N07a
audit frames where needed. The native runs used Windows software readback
and SDL input events. Physical phone validation remains open.

Full verification exited 0 with 104 checks passed. MSVC and Clang each passed
68 CTests and the desktop and compact app matrices, including the last-tenure
and territorial-loss starts. Per compiler, step parity matched 153 comparisons
in 30 windows and replay parity matched 252 checkpoints in 34 journals.
The compilers matched three forecast seeds through second 32,000.
The startup profile and `npm run verify` also exited 0.

```powershell
$env:SDL_VIDEODRIVER = 'dummy'
$env:SDL_RENDER_DRIVER = 'software'
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -ReferenceDirectory $reference
```

The pinned reference directory and individual commands are recorded in
`artifacts/verify-native/20261130T082056229Z-c797a65b/summary.json`.
The browser preview and base benchmark copy have been closed and removed
respectively. N07f is ready for supervisor integration.

### Supervisor revision

New, Load, Save and Import keep the three numbered cards in a single row
with a full-width Back underneath. Load places Import save file at the top
right and lists a readable Autosave below the numbered cards. The overflow
cue appears when content exceeds the available height, and Back stays in
place through wheel, touch and keyboard scrolling. The title and pause
actions centre their labels, with setup and help grouped below the main
actions. Save to slot retains the overwrite confirmation.

The shell smoke checks the three visible cards, status placement and Back
width for empty New and Load pages. A compatible save header with a long
timestamp exercises genuine overflow and the stationary Back at 640 × 360
and 915 × 412. The interaction smoke captures Save and its overwrite
confirmation. The revised sheets for all three sizes are indexed at
`artifacts/n07f/review/pairs/index.json`.

Quick verification passed all 15 checks, including 59 CTests, 153 step
comparisons and 252 replay checkpoints. Its summary is
`artifacts/verify-native/20261130T085611250Z-6ef6963e/summary.json`.
Shell, save-format, interaction, preferences and run smokes passed at
1120 × 640 and 640 × 360, including the two prepared run endings.
Shell and interaction also passed at 915 × 412.

The revision updates `connected_smoke.cpp`, the layout parity spec and the
coverage inventory in addition to the shell view, stylesheet and this entry.

## N07e - Shop, Research Library and card inspector

The Shop and Public Works use the shared decision overlay over the Life Map.
The composer puts tall illustrated offers on the left and the Practice row,
construction strip and recovery well on the right. Each page shows up to
three offers, with a quote under each card and Undo under a staged offer.
The title, region and Prestige quote sit at the upper left. Undo last edit
sits below the offers, and Clear draft is in the heading. Placement,
replacement, Delve, recovery and per-order revision use the existing
detached draft. Minimize keeps the draft in the active node. The shared
Confirm pad replaces the lever and compass and opens the existing
confirmation. Checkout dispatches one validated batch.

The Research HUD opens the Library sheet with fixed filters and a scrollable
illustrated catalogue grouped by unlock tier. Clear restores the lineage
default. Hover, keyboard focus and touch hold give a quick card reading.
Opening the inspector anchors the expanded reading beside the origin. A linked
effect has its own scrolling reader. Closing each layer restores its opener
and the reading beneath it. The pause menu retains the Effect glossary.

The work is presentation and input within `native/`. The Shop draft,
authoritative actions, simulation state, RNG, schema and replay are
unchanged. `View::openCard(CardReading, std::string)` and
`View::openSettlementCard()` still serve the Settlement item. `refreshLife`
controls `#shop-layer` through `life_.shop` and `lifeRoute_`, with the Life Map
route still mounted behind it.

Use the existing `--life-smoke` and `--research-smoke` entry points with
`--seed 42 --size W H --capture DIR`. The Life smoke covers both pointer
and keyboard staging, touch placement, draft minimize and return, undo,
checkout rejection, browser-journal parity and replay. The Research smoke
covers touch scrolling, filter reset, nested definitions and preservation of
focus and scroll on return.

### Captures and Windows checks

The MSVC `optimized` Life and Research smokes passed at 1120 × 640, 640 × 360
and 915 × 412 on the final layout. Their input probes use mouse, keyboard and
SDL finger events. The Life smoke confirms the staged Shop opens and closes
over the route, and compares checkout to four browser journals. Research
checks the Library's filter, scroll and focus on return and the independent
definition reader. Run the app with `--seed 42`, open a Shop from Life Map,
or use Research in the top HUD to exercise the layout directly.

The 18 browser/native comparisons and native before/after sheets are in
`artifacts/n07e/sheets/`. The index is `artifacts/n07e/sheet-index.json`.
The browser panes use the pinned v1.1.94 audit build at `ba97ca82`. The base
native `8badcbb4` smoke captured the Shop, checkout, filtered Library and
inspector. The sheets mark the missing base panes for the scrolled Library
and nested definition. These are Windows and Chromium landscape captures.

The full verifier ran against `83cb933c` with the existing N07b browser
reference corpus and exited 0. Report
`artifacts/verify-native/20261130T082403952Z-1b4fb600/summary.json` records
104 passed, 0 failed and 0 skipped. Each compiler passed all 68 CTests, the
entire app matrix at 1120 × 640 and 640 × 360, 30 step windows with 153
comparisons and zero masks, and 34 journals with 252 replay checkpoints.
The two compilers matched three forecast seeds through second 32,000.

```powershell
$referenceCorpus = Join-Path (Split-Path (Get-Location) -Parent) `
    't3-31dfe884-5f6b6ff0453a1016/artifacts/verify-native/20261129T235838762Z-39dc2786/reference'
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -ReferenceDirectory $referenceCorpus
```

The Shop review refreshed `shop-staged-undo.png` and
`public-works-checkout.png` in the browser/native and native before/after
sheets at 1120 × 640, 640 × 360 and 915 × 412. The review index at
`artifacts/n07e-review/sheet-index.json` also points to the comparison with
the prior Shop layout. MSVC Life smokes on `437184ba` passed at all three
sizes, including the dock action's keyboard path and the left slot's
disabled and enabled activation. Quick passed with 15 checks. Its summary
is `artifacts/verify-native/20261130T091016328Z-3a80deba/summary.json`.
Full verification of the shared dock action passed 104 checks, including
both 68-test CTest runs, the two-size app matrix, 252 replay checkpoints per
compiler and three forecast seeds. The MSVC full matrix used `5a960388`.
The Clang matrix, final MSVC Quick run and three standalone MSVC Life
smokes used `437184ba`, which includes the compact placement-label tweak.
The full summary is
`artifacts/verify-native/20261130T090233952Z-607791fb/summary.json`.

### Frame benchmark

Seven alternating MSVC `optimized` D3D11 pairs compared `83cb933c` with
`8badcbb4` using `--seed 42 --size 1120 640 --bench 2400 REPORT.json
--long-benchmark`. Values are milliseconds at p50 / p95 / p99. Spread is the
median absolute difference between successive control runs.

| Metric | Control | Candidate | Paired median delta | Control spread |
| --- | --- | --- | --- | --- |
| Frame | 5.088 / 5.998 / 6.790 | 4.881 / 6.096 / 6.692 | −0.421 / +0.386 / +0.482 | 0.520 / 0.631 / 0.612 |
| Loaded scrub to present | 5.092 / 5.998 / 6.848 | 4.904 / 6.130 / 6.877 | −0.434 / +0.421 / +0.092 | 0.518 / 0.674 / 0.594 |

The final paired deltas stayed within the control spread. Loaded scrub
presented in one frame at all three percentiles in every pair. The raw runs
and aggregate are in `artifacts/n07e/bench-final/`.
## N08b - Native developer cases

The implementation branch is `t3/native-dev-cases`, based on `8badcbb4`.
Windows Development can capture the displayed state with F6, export from a
seed or existing browser save, and reopen cases paused through the ordinary
snapshot loader. Case v1 carries an exact build identity, GameState schema,
seed, second, RNG, two digests and a stable Atlas, Settlement or Life Map
intent. The case starts a fresh replay base and disables save-slot writes.
Simulation rules, the order of RNG draws and the GameState and save schemas
are unchanged.

The Android developer APK has a separate application ID. Its launcher
shortcuts open the same three generated cases offline. The LAN install
server lists both APKs and supplies direct phone links over the page's
private IPv4 address. After integrating N07f at `482f1436`, the title and
pause shell expose a Development-only launcher for the starter cases, file
open, a disposable seeded run and case/build details. Android keeps up to
five distinct linked cases in the launcher for the current session.
See [Native cases](README.md#native-cases) for the run commands and reporting
recipe.
Physical Pixel validation is Cam's after integration.

Windows round trips at 1120 × 640 and 640 × 360 verified paused opening,
Capital Census and staged Practice Reform at second 0. The separate CLI
forecast export reopened in Settlement at second 6 and replayed through
second 7. Each reopen matched the snapshot digest, content digest and RNG.
The starter cases advanced to seconds 1, 1 and 148 with the same authoritative
replay digest. All four occupied save files kept their original hashes.
Wrong build, schema, content digest, RNG, panel, region and oversized input
were rejected. Evidence is in `artifacts/n08b/windows-staged/`. The F6
input also captured Live and forecast views. The latter reopened at second
5634 in `artifacts/n08b/f6/forecast-reopen/`.

The API 34 x86_64 emulator installed both application IDs, opened all
three bundled cases via launcher shortcuts with networking disabled, and
opened Capital Census from the LAN page in Chrome. Both applications kept
their save hashes. The player APK did not resolve the case intent, and the
developer app rejected a public case URL. The LAN endpoint at
`http://192.168.1.103:5268/` served both APKs and the case list during the
test. Captures and package inspection logs are in `artifacts/n08b/`.

The Development reload smoke now edits the N07b frame stylesheet and
finds the HUD's stable ID in the new markup. The previous stylesheet probe
was overridden by the frame.

Eight alternating optimized D3D11 runs per build used seed 42 at 1120 × 640
with `--bench 2400 REPORT.json --long-benchmark`. Values are p50/p95/p99 in
milliseconds. Spread is the median absolute gap between adjacent control runs.

| Metric | Control | Candidate | Paired delta | Control spread |
| --- | --- | --- | --- | --- |
| Frame | 3.589 / 4.508 / 4.847 | 3.523 / 4.380 / 4.546 | +0.015 / +0.019 / −0.344 | 0.183 / 0.085 / 0.651 |
| Loaded scrub to present | 3.599 / 4.508 / 4.847 | 3.537 / 4.380 / 4.546 | +0.025 / +0.019 / −0.344 | 0.183 / 0.267 / 0.651 |

Both paired deltas stayed within the control spread. Loaded scrubs presented
in one frame at all three percentiles for both builds. Raw reports and the
aggregate are in `artifacts/n08b/bench/`.

Before the layout merge, `verify-native.ps1 -Quick -Dev` passed 21 checks
and `verify-native.ps1` passed 106, both with exit 0. Summaries are
`artifacts/verify-native/20261130T093247626Z-a758aa47/summary.json` and
`artifacts/verify-native/20261130T093752492Z-687b2534/summary.json`.
Both used the reference corpus generated by the first verification
attempt. After the merge, `native/tools/check-dev-cases.mjs` passed the
case and launcher matrix at both sizes. The captures include title and
pause before and after opening Developer tools, and a seeded run reopened
from its entry. See `artifacts/n08b/integrated-windows/`.

On the integrated build at `322ad3e1`, both verification commands exited 0
using the same reference corpus. The Quick Development run passed 21 checks
and the full MSVC and Clang run passed 106. Both compilers passed 153 step
comparisons and 252 replay checkpoints. Forecasts matched through second
32000 for three seeds.

```powershell
$env:WAFFLE_NATIVE_REFERENCE_DIR = (Resolve-Path artifacts/verify-native/20261130T091510529Z-4444f993/reference).Path
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -Quick -Dev
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1
```

Summaries are `artifacts/verify-native/20261130T100917940Z-6fb95166/summary.json`
and `artifacts/verify-native/20261130T101327858Z-63104503/summary.json`.
The integrated Development probe makes four distinct occupied slots from a
portable backup so its fixture works with N07f's active-slot autosave routing.

The integrated APKs and matching cases are in
`artifacts/n08b/integrated-phone/` and `artifacts/n08b/integrated-lan-cases/`.
`phone-build.ps1 -Dev -Abi x86_64` served both APKs and the case list.
The emulator reopened all three bundled cases offline and matched the
Windows state digests. Chrome opened Capital Census directly. The pause
launcher reopened it from **Opened from a link**. The Android file picker
then opened a separate Settlement case at second 6. The player and developer
save hashes still matched. APK inspection and a compiled string check
confirmed the player build excludes the case entry and network permission.
The emulator and LAN server were shut down after testing.

Windows launcher captures are in `artifacts/n08b/integrated-windows/launcher-640/`
and `artifacts/n08b/integrated-windows/launcher-1120/`. The Android LAN page
before and after is in `artifacts/n08b/android-lan-before.png` and
`artifacts/n08b/android-integrated-install-page.png`. The linked case list
and file reopen are in `artifacts/n08b/android-integrated-linked-scrolled.png`
and `artifacts/n08b/android-integrated-open-file.png`.

Shared native changes cover `CMakeLists.txt` for Development sources,
`connected_main.cpp` for CLI and lifecycle, `connected_session.cpp/.hpp`
for admission and export, `connected_save.cpp/.hpp` for atomic file output,
`connected_shell.cpp/.hpp` for file selection and save isolation,
`connected_shell_view.cpp` and `connected_controls.cpp` for the N07f
entry and focus, `connected_view.cpp/.hpp` for case presentation,
`connected_model.hpp` for the stable site ID, and `connected_dev.cpp`
and `verify-native.ps1` for verification.

## N07d - Vassal and Life Map layout

Branch `t3/native-layout-vassal-life` starts at v1.1.97 (`8badcbb4`).
Choose Vassal shows the successor rail on the Atlas and opens the four-slot
founder introduction and dossier in the common overlay. Closing the chooser
restores the Atlas camera and graph context. The full-width route sits under
the Chronicle band. Select a node, read its anchored inspection, and use the
lower-right Enter control. The route also supports zoom and drag panning.

General decisions share a framed tableau with a separate confirmation.
Campaign and Crossroads use the Atlas inside the tableau. Minimize exposes the
route and preserves the staged choice for reopening. Accepted Crossroads
minimizes during time passage. Recaps, level-up, Commissions and Heirlooms use
their own anchors in the same overlay.

The Vassal smoke checks the drawer and overlay controls, route zoom and touch
panning, keyboard entry and cancel, staged world-decision reopening, and the
browser journal, live digest and authoritative replay. The Life smoke
exercises the Shop hand-off from the dock through checkout.

The successor drawer follows the frozen browser captures across the
lower Atlas above the dock. See the
[Vassal layout specification](docs/layout-parity.md#vassal-life-map-and-consequential-choices).

### Reproduction

Build and start the game from the repository root.

```powershell
. native/tools/env.ps1
Push-Location native
cmake --preset optimized
cmake --build --preset optimized
Pop-Location
native/build/optimized/waffle_native_game.exe --seed 42
```

From the Atlas, open Choose Vassal and compare a founder's dossier before
appointment. Open Life Map, select a reachable node and use Enter in the dock.
In a Campaign or Crossroads decision, stage a legal target, minimize the
tableau and reopen it from the active node. Inspect the Chronicle band's
Heirlooms control and Prestige reading. On the route, use the zoom controls
and drag the enlarged graph.

Shared edits are limited to `connected_view.cpp/.hpp` for overlay state and
map bounds, `connected_controls.cpp` for focus and gesture routing,
`connected_map.hpp` for the Atlas camera hand-off, `connected_smoke.cpp` for
the new anchors and test paths, `browser-art.txt` for approved artwork and the
matching coverage inventory rows. The shell smoke dismisses the founder
modal before returning to its Motion settings check.

### Captures and frame timing

The paired captures cover 12 scenes at 1120 × 640, 640 × 360 and 915 × 412.
The two views for each scene compare the frozen browser to N07d and the
native base to N07d. The source and graphics mode are recorded in
`artifacts/n07d/sheet-index.json`. The ordinary browser source and artwork
match the N07a archive. Fresh browser captures cover the successor rail
after dismissing inheritance and the Life Map with an armed node. The
native base capture executable adds named smoke frames. The benchmark
uses the separate executable from the unmodified base.

Seven alternating optimized MSVC D3D11 pairs on the RTX 3080 used
`--seed 42 --size 1120 640 --bench 2400 REPORT.json --long-benchmark`.
The table reports medians of the per-run percentiles in milliseconds.
Control spread is the median absolute difference between successive
control runs.

| Metric | Control p50 / p95 / p99 | N07d p50 / p95 / p99 | Paired delta | Control spread |
| --- | --- | --- | --- | --- |
| Loaded frame | 3.583 / 4.512 / 5.252 | 3.457 / 4.472 / 5.021 | +0.053 / +0.223 / +0.294 | 0.634 / 0.969 / 1.233 |
| Loaded scrub to present | 3.583 / 4.512 / 5.252 | 3.457 / 4.472 / 5.021 | +0.054 / +0.223 / +0.294 | 0.629 / 0.969 / 1.233 |

Loaded scrubs presented in one frame at all three percentiles. An earlier
five-pair batch during compilation had a +0.299 ms paired p50 frame delta
against 0.078 ms control spread. All paired deltas in the quieter retest
were within control spread. Raw runs and aggregates are in
`artifacts/n07d/bench-final/` and `artifacts/n07d/bench-quiet/`.

The benchmark exercises the shared native Atlas and timegraph path. The
Life and Vassal smokes separately exercise the rebuilt overlays and the
existing Shop hand-off. The frozen browser remains the placement reference.

### Verification

The 915 × 412 optimized Windows Life and Vassal smokes passed with mouse,
keyboard and SDL touch input. The Vassal smoke matched 16 browser exhibits,
action journals and authoritative replay. Physical Android checks remain
part of the integration milestone.

```powershell
$reference = '../t3-31dfe884-5f6b6ff0453a1016/artifacts/verify-native/20261129T235838762Z-39dc2786/reference'
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -ReferenceDirectory $reference
node native/src/tests/life_ui_fixture.mjs artifacts/n07d/fixtures/life
node native/src/tests/vassal_ui_fixture.mjs artifacts/n07d/fixtures/vassal-next
$env:SDL_VIDEODRIVER = 'dummy'
native/build/optimized/waffle_native_game.exe --seed 42 --size 915 412 --life-smoke artifacts/n07d/fixtures/life
native/build/optimized/waffle_native_game.exe --seed 42 --size 915 412 --vassal-smoke artifacts/n07d/fixtures/vassal-next
npm run check:docs
```

The full verifier reuses the N07b browser reference corpus. The browser
model, definitions and reference tool sources match from its baseline to
this branch's base.

The full verifier exited 0 at `f22f1166` with 104 checks passed, zero
failures and zero skips. Both optimized presets passed 68 CTests and the
full 1120 × 640 and 640 × 360 app matrix. Each matched 30 step windows and
153 comparisons, and 34 replay journals with 252 browser checkpoints.
The cross-compiler forecast comparison matched three seeds through
second 32,000. The report is
`artifacts/verify-native/20261130T082930332Z-c6c87b1d/summary.json`.

### N07d review revisions

The frozen browser captures govern the revised positions. The successor
drawer sits at the bottom of the Atlas body. Three wide cards show the
portrait at left, candidate particulars, stats, Signature and preview
footer. The selected footer confirms the visible candidate.

General choices use tall illustrated cards with Inspect and a separate
cost tile beneath each card. A reading opens alongside the options and
closes independently, including from Escape. Entering a node clears the
entry toast. The resolution recap sits within the body band. Its solar
and moon wheels precede Year, Moon and Phase tiles, then Age, Prestige
and EXP changes and the lower-right continuation.

Commission cards use an upper-left heading and aligned Accept controls.
Level-up centres the heading and selected-stat action around three large
stat tablets. Heirlooms keeps its tabs across the top of the illustrated
board. Campaign and Crossroads put their choice cards left of the bounded
map and the selected target's quote below it. Crossroads has Move, Build
and Tour controls over the existing legal choices. The Campaign force
reading is available in the target quote. The shared timeline occupies
the dock in these decisions.

The review handed off node Enter, decision Confirm, successor Confirm and
recap Choose Vassal to the N07e dock integration below.

The review touches `connected_controls.cpp` for reading focus and touch
scroll, `connected_view.cpp/.hpp` for scoped feedback, world clipping
and view state, and `connected_smoke.cpp` for the revised successor,
inspection and world inputs. `browser-art.txt` stages the existing
calendar wheel and tile art. The layout specification and coverage
inventory record the drawer position.

Verification used `native/tools/verify-native.ps1 -Quick -ReferenceDirectory
$reference` with the frozen reference above. It passed 15 stages, including
all 59 CTest cases. See `artifacts/verify-native/20261130T090359546Z-873f2d07/summary.json`.
The seed 42 Life and Vassal smokes passed at 1120×640, 640×360 and 915×412
using `artifacts/n07d/native-captures.ps1 -Build candidate -CaptureRoot review-verified`.
The 72 refreshed comparison sheets and inputs are indexed in
`artifacts/n07d/sheet-index.json`.

### N07d dock integration

Merged `t3/native-rebuild-planning` at `482f1436` with N07c, N07e, N07f and
N07g. The shared right dock button enters armed nodes, reopens a minimized
decision and confirms general, Campaign and Crossroads choices. Shop and
Public Works own the right slot while their composer is visible. The left
dock button confirms successors and offers Choose Vassal on a tenure recap.
The selected successor footer remains a secondary action. Double-tapping
the same candidate also confirms. Relic choices with distinct acquire or
replace payloads keep their individual actions.

The successor drawer is centred on the Atlas body. The recap keeps the
larger calendar wheel and change tiles in the body with Continue inset
above the lower frame edge.
The Life tableau keeps the compass hidden while it covers its upper edge.
This preserves pointer access to the founder dossier's appointment button
at 1120×640. Recaps leave room for the compass in the dock.

Merge conflicts were in `WORKPLAN.md`, `connected_controls.cpp`,
`connected_life_view.cpp`, `connected_view.cpp` and `connected_view.hpp`.
This workplan retains every N07 section. Shared controls combine Life
navigation, route and reader input with Settlement scrolling, modal
tab order and dock hit testing. Life keeps its route and decision overlay
while mounting the incoming Shop composer. Shared view drawing and state
retain bounded Life Atlas overlays, regional readings, shell and outcome
composition and the common dock. `connected.rml`, `connected-frame.rcss`
and the incoming asset lists merged automatically. The shared smoke and
layout and coverage records also merged automatically before the dock
updates in this pass.

Run the integrated suite with the frozen reference above.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -ReferenceDirectory $reference
```

Use the optimized Windows build with `--seed 42 --size 1120 640 --bench 2400
REPORT.json --long-benchmark` and alternate control and candidate across
seven pairs. The control is `482f1436`.

## N07h - Native chart transfer and loaded scrub frame time

The chart now consumes the forecast page's region changes in order. The first
second in each page supplies all regions. Later seconds carry the exact header
and the regional records whose page indices changed. Close zoom and exact
readouts still use the original per-second store. Store admission and the restore
schedule are independent of the selected tab.

Regional Food, Currency, population, required force, Unrest and Stock lines
record a 16-second envelope only when the value changes. A gap inherits the
preceding last value.
Pairs of completed entries fold into indexed extrema for wide views. The most
recent entry remains readable while it grows. Civilization totals use the
existing time-indexed pyramid. The Population overlay keeps the count's text
node across scrubs and skips badge updates when the count and owner match.

The browser performance handoff is the published-coverage and per-second
restore contract in the timegraph guardrails. The native implementation uses
its page record indices to avoid copying repeated regional rows across the
worker boundary. The chart's sparse envelopes are presentation data. The
worker retains a summary and a restorable state at every published second.

### Attribution

The supervisor's original seven pairs isolated a +0.3061 ms median paired
change in summary-transfer p95 from v1.1.97 to v1.1.98. Render/present p95
rose 0.1143 ms. Sampling graph columns fell 0.0036 ms, loaded map drawing
rose 0.0104 ms and the crest read model rose 0.0006 ms. These percentiles
come from different samples and do not add up to total frame time.

Diagnostic binaries timed calls during the replacement forecast. Each entry
is the median of three run means, in milliseconds per loaded frame. Context
updates include layout and can run again when a restore arrives. Timers on
nested calls overlap. The acceptance binaries omit these probes.

| Boundary | v1.1.98 | N07h |
| --- | ---: | ---: |
| Forecast row copy under the page lock | 0.03234 | 0.01148 |
| Chart accumulation and chronicle processing | 0.19133 | 0.03307 |
| Regional overlay content refresh | 0.04771 | 0.00488 |
| Regional overlay positioning | 0.00004 | 0.00004 |
| Series and key refresh | 0.00017 | 0.00026 |
| Settlement panel refresh including its read model | 0.05125 | 0.04818 |
| Dock refresh | 0.00238 | 0.00218 |
| RmlUi context update including layout | 0.85019 | 1.02416 |
| RmlUi context render | 0.38018 | 0.35945 |

The context ran 2.49 updates per loaded frame in the control and 2.98 in the
candidate. That increase is consistent with the early poll finding more
restores pending after the shorter transfer. The existing late poll still
presents those results in the same frame. Key refresh and overlay positioning
were small in both profiles.

Three alternating v1.1.98 pairs isolated the changed-region transfer with
the old envelope storage. Summary-transfer p95 fell from 0.4614 to 0.2985 ms.
Three more pairs with change-indexed envelopes reduced it from 0.3967 to
0.0811 ms. The chart fell from 9,861,024 to 1,576,000 bytes. Measurements
cover the chart's allocated containers. Preserving the clipped Stock tail in
the final build adds 2,240 bytes. The forecast worker's separate
charged budget was 216,299,387 bytes in both v1.1.98 and N07h.

### Controlled benchmark

Windows x64, MSVC Release, Direct3D 11 on the RTX 3080. Controls were
v1.1.97 (`8badcbb4`) and this checkout's v1.1.98 (`fc31b86b`). Each had
seven 1120 × 640 pairs with alternating first runner, seed 42 and the same
32,192-second endpoint. The table gives the median run percentile, in ms.
Loaded latency spans input through the first present of the restored second.

| Metric | v1.1.97 | N07h paired with .97 | v1.1.98 | N07h paired with .98 |
| --- | ---: | ---: | ---: | ---: |
| Frame p50 / p95 / p99 | 2.215 / 2.546 / 2.952 | 2.103 / 2.440 / 2.630 | 2.239 / 2.637 / 2.943 | 2.154 / 2.398 / 2.753 |
| Loaded scrub to present p50 / p95 / p99 | 2.215 / 2.546 / 2.952 | 2.107 / 2.440 / 2.630 | 2.253 / 2.637 / 2.943 | 2.155 / 2.398 / 2.753 |
| Summary transfer and chart ingestion p50 / p95 / p99 | 0.097 / 0.143 / 0.181 | 0.040 / 0.086 / 0.133 | 0.186 / 0.375 / 0.595 | 0.040 / 0.081 / 0.122 |
| Render and present p50 / p95 / p99 | 2.104 / 2.426 / 2.846 | 2.057 / 2.392 / 2.583 | 2.029 / 2.455 / 2.736 | 2.099 / 2.329 / 2.605 |
| Largest loaded scrub (frames) | 1 | 1 | 1 | 1 |
| Chart bytes | 8,054,128 | 1,578,240 | 9,861,024 | 1,578,240 |

All 1,874 loaded candidate scrubs presented in one frame.
The v1.1.97 control's p50 / p95 / p99 ranges (max minus min) were 0.108 / 0.298 / 1.074 ms. The median paired candidate deltas were -0.108 / -0.095 / -0.327 ms.
The v1.1.98 control's p50 / p95 / p99 ranges (max minus min) were 0.199 / 0.360 / 0.470 ms. The median paired candidate deltas were -0.099 / -0.256 / -0.074 ms.

The raw files are `artifacts/n07h/bench/confirmed-*.json`. The
`candidate-probe-*` and `probe-*` series record independent diagnostic runs.
`artifacts/n07h/confirmed-results.json` includes sample counts and spreads.
The earlier `final-*` series predates the clipped Stock edge regression
test. Every loaded scrub in that series also presented in the requesting frame.

Run the workload from the executable's own directory.

```powershell
.\waffle_native_game.exe --seed 42 --size 1120 640 --bench 2400 <absolute-report.json> --long-benchmark
```

### Behavior and verification

The sparse-reader test resumes at second 17 and compares reconstructed
regions with the dense API across multiple pages and the retained cutoff at
217. The chart tests compare first, last, minimum and maximum against dense
samples, including a growing block, a holder disappearing and reappearing,
zero Stock, and a viewport that ends just before removal. A separate
differential harness compared 219,240 column queries against the unmodified
v1.1.98 chart on the same synthetic stream. All column times and the four
envelope values per column matched. The harness is
`artifacts/n07h/differential.py` with results in
`artifacts/n07h/differential.log`.

The seed-42 time-inspection smoke exercises the three tabs, both scopes,
mouse hover, tap overlap cycling, keyboard selection and the overlay on the
restored frame. Desktop before and after captures are in
`artifacts/n07h/before/` and `artifacts/n07h/verified-1120/`.
`artifacts/n07h/tab-scope-comparison.png` pairs all six views. The compact
captures are in `artifacts/n07h/verified-640/` and
`artifacts/n07h/verified-915/`. All three region-scope image pairs match
pixel for pixel. The commands below reproduce the desktop case from the root.

```powershell
node native/reference/time-inspection-fixture.mjs <fixture.json>
native/build/optimized/waffle_native_game.exe --time-inspection-smoke --load <fixture.json> --seed 42 --size 1120 640 --capture <empty-directory>
```

Both verification commands ran from the checkout root and exited 0.

```powershell
$ref = 'C:/Users/User/.t3/worktrees/laughing-waffle-proto/t3-c1945048-5dd17d9d1dd01251/artifacts/native-reference'
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -Quick -ReferenceDirectory $ref
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -ReferenceDirectory $ref
```

The quick run passed 16 checks. Its report is
`artifacts/verify-native/20261130T115056714Z-07471f03/summary.json`.
The full run passed all 106 checks in 1,059 seconds, with zero failures or
skips. Its report is
`artifacts/verify-native/20261130T115243450Z-bbef49f8/summary.json`.
Both compilers passed 68 CTests, 153 step comparisons with zero masks and
252 replay checkpoints across 34 journals. Forecasts for seeds 42, 1867
and 7 matched through second 32,000. An earlier full run was stopped when
the clipped Stock comparison exposed a difference. The recorded full run
covers the correction.

The v1.1.98 control build was removed after measurement. Physical-phone
frame time remains for the phone testing milestone.

## N07i - Phone landscape fit

Branch `t3/native-phone-fit` starts at PR #110 head `bc5284ae`. The
work is confined to the connected app, native styling and verification.
The same fitted safe-area rectangle now drives RmlUi, map caption sizing
and fixed chrome on Windows and Android. The Pixel Windows preset
reproduces the 145-pixel left cutout from the landscape API 34 emulator.
Simulation, RNG, save schemas, journals and replay keep their existing paths.

The accepted floating browser map opens Economy on the first tap. Native
shows the regional Practice and Structure boards in that pane and retains
the selected crest and the uncovered map. Close restores the prior camera
and graph scope. A second quick tap at the original crest position enters
Settlement. The HUD, dock captions, Phases control and settlement header
use the fitted geometry. The population lane has compact control readings
and a pinned Roads reading. Empty save slots fit together and Back stays
outside the scrollable slot list.

The [fit and overflow audit](docs/layout-parity.md#n07i-overflow-audit)
records the viewport presets and scroll surfaces. Run the individual app
smokes with `--fit-smoke --device pixel6pro`, `--fit-smoke --device
phone20x9`, or `--fit-smoke --size 640 360`. The verifier runs these
checks using ordinary scripted inputs and the existing saved fixtures.
Research and territory smokes enter Settlement before inspecting its
ledgers. Graph target and Shop drag probes use fitted units. The Coming
Dark checks End when its reading actually overflows. The save recovery
fixture supplies enough slot text to exercise the fixed Back control.
The comparison sheets and source paths are in `artifacts/n07i/sheets/`
and `artifacts/n07i/sheet-index.json`. There are 87 sheets. The three
Developer Tools before panes are unavailable because the control build is
Optimized. The Windows before frames use the original Windows density at
the target output sizes. Cam's phone capture provided the actual Android
before view.

The API 34 Pixel 6 Pro AVD reported 3120 × 1440, display scale 3.5,
safe bounds (145, 0)–(3120, 1440) and fitted scale 2.455 px/dp. Windows
`--device pixel6pro` reported the same geometry. Emulator captures include
the Atlas, the Central Plains regional board, Settlement Overview and the
three-slot New Game page in `artifacts/n07i/emulator/`. An initial launch
after the emulator restarted exited during a surface resize. Relaunch
produced the four captures. The task AVD was deleted after capture.

The browser performance-graphics captures use mobile touch at 892 × 412
CSS px with DPR 3.5 and 914 × 412 CSS px with DPR 2.625. Full-art
test-link entry stalled in map preparation. The touch probe opened the
regional board at both sizes. Browser double activation opened Settlement
at both sizes after the map had settled. The Windows native crest smoke
checks both taps at both presets and a compact window. Browser mouse
double activation also passed at 1120 × 640. The browser preview used
1.1.100, fingerprint `ed24f81bccf8`, and preview label `5185`.

Seven alternating Windows D3D11 control and candidate pairs at
1120 × 640 used `--bench 2400 <json> --long-benchmark --seed 42` with
finished terrain preparation. Median run frame p50/p95/p99 was
2.365/2.738/3.281 ms for the control and 2.330/2.744/3.381 ms for the
candidate. Loaded scrub to present was 2.365/2.738/3.281 ms and
2.330/2.748/3.381 ms. The frame control ranges were 0.978/2.235/3.156 ms.
The median paired changes were within those ranges. The slowest loaded
candidate scrub spanned two frames at the desktop preset. In the single
3120 × 1440 pair, frame time was 2.356/2.675/2.958 ms and
2.427/3.073/3.539 ms. Loaded scrub to present was 2.360/2.675/2.958 ms
and 2.428/3.073/3.539 ms, both within one frame. The control uses full
output and the candidate simulates the cutout at that resolution. Raw
timing evidence is in `artifacts/n07i/bench/`.

`powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -Quick -Dev`
exited 0 with 39 checks. Its summary is
`artifacts/verify-native/20261201T003318957Z-6e6af4fe/summary.json`.
`powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1 -Dev -Package`
exited 0 with 189 checks. Its summary is
`artifacts/verify-native/20261201T003958154Z-f634dd58/summary.json`.
Both compilers passed 68 CTests, the application and fit matrices, 153
step comparisons, 252 browser replay checkpoints, and fresh portable ZIP
launches. Compiler forecast parity matched three seeds through second
32000. The verifier reused the browser reference corpus from the same
browser source. `npm run verify` passed for the frozen browser reference.

The Development case `artifacts/n07i/case/central-plains.waffle-case.json`
reopens at second 0 with Central Plains selected on the Atlas. Fresh
reopen evidence is in `artifacts/n07i/case/reopen/case.png`.

### N07i integration review follow-up

Merged `t3/native-rebuild-planning` at `c5e17271` in `9520cd70`, taking
the merged phone tooling and its Handoff while retaining the N07i fit.
The review changes stay in presentation, diagnostics and the Session's
preview handoff. The authoritative replay and serialized state use their
existing paths.

The merged benchmark reproduced two frames before the fix on a loaded
scrub to second 12,797. It requested the preview on frame 92 and displayed
it on frame 93. The restore future was ready by the end of frame 92, after
the last pre-draw poll. The final pre-draw check now waits for the latest
explicit scrub when needed. Transport and passive preview keep their
nonblocking polling. The benchmark records missed deadlines with the
actual displayed second and frame indices. See
`artifacts/n07i-review/scrub-red-4.json`.

The original Android fatal remains unattributed. Its log preserved no
exception text. Eight `bc5284ae` starts and the diagnostic merged build's
startup and resize probes had zero native fatals. Android now skips
rendering without a native window and can renew textures and retry a
failed render once within 250 ms of a surface change. The archived fatal
was logged about 130 ms after the last viewport notification. Exception
logs preserve known technical messages and omit arbitrary exception
data. The local diagnostics test checks path and player-value redaction.
Development case rejection keeps its fixed validation messages. All seven
malformed-case probes passed after adding those messages to the allowlist.

On the Pixel 6 Pro API 34 x86_64 AVD, the candidate passed 15 cold starts
and three additional resize and pause/resume runs with zero native
fatals. The first valid app launch followed a cold emulator boot. That
boot required reinstalling the APK because Android could not resolve the
previous installation's activity. Each of the three resize runs observed
3120 × 1440 and 2975 × 1272. Logs are in
`artifacts/n07i-review/candidate-cold/` and
`artifacts/n07i-review/candidate-resize/`. The emulator and AVD were removed.

The [Pixel typography audit](docs/layout-parity.md#pixel-browser-text-comparison)
compares the same view at browser DPR 3.5. The native regional amounts and
Practice titles now use 13dp, and the split dock captions use 14dp. The
Pixel Atlas fit check passed at all 16 checkpoints.

Seven alternating desktop and five alternating Pixel-size pairs used
`--bench 2400 <json> --long-benchmark --seed 42` on Windows D3D11 with
prepared terrain. The candidate used `--device pixel6pro` for Pixel-size
runs. The `c5e17271` control uses `--size 3120 1440` for the same output
dimensions. Its original desktop layout and full output remain part of
that baseline. Times are median run p50/p95/p99 in milliseconds.

| Output and measurement | Control | Candidate | Control spread |
| --- | --- | --- | --- |
| 1120 × 640 frame | 2.190/2.518/3.037 | 2.184/2.557/2.778 | 0.115/0.269/0.583 |
| 1120 × 640 loaded scrub | 2.192/2.518/3.037 | 2.191/2.557/2.778 | 0.123/0.240/0.583 |
| 3120 × 1440 frame | 2.212/2.557/2.930 | 2.167/2.540/2.741 | 0.084/0.233/1.098 |
| 3120 × 1440 loaded scrub | 2.212/2.557/2.930 | 2.171/2.540/2.741 | 0.084/0.233/1.098 |

The candidate had 934 loaded desktop scrubs and 672 loaded Pixel-size
scrubs. All presented in one frame. Pixel-size p95 and p99 stayed within
the control spread. The earlier single-pair tail increase did not recur.
Raw measurements and paired deltas are in `artifacts/n07i-review/bench/`.
The full `verify-native.ps1 -Dev -Package` log is
`artifacts/n07i-review/verify-native-final.log`.

Cross-runtime handoff. A preview can finish before present and still miss
its frame if it becomes ready after the last point that can update the
drawn snapshot. The native harness records the requested and presented
frames on a miss. The browser has separate restore scheduling and was
unchanged in this review.

## N07j - Browser UX parity audit and first fixes

Owner: Claude session on `t3/audit-native-ux-parity` (5 Dec 2026). Status:
N07j-1 to N07j-4 done. Commission and recap tablets and offer footers are ready.

### Audit

Cam reported that much of the browser's UX did not carry over. N07a and
N07i compared native against the browser's performance-graphics mode, which
draws no art. Those checks matched placement but never saw the browser's
components. New full-art browser references were captured with GPU Chromium
(`--use-gl=angle --use-angle=d3d11 --enable-gpu --ignore-gpu-blocklist`,
`N07A_FULL=1`, 892×412 at DPR 2). There are 24 screens in
`artifacts/ux-audit/browser-full/892x412/`. Paired browser-over-native sheets
are `artifacts/ux-audit/compare-*.png`, and `compare-card-face.png` shows one
Practice card.

Findings, most important first. The ones not fixed here are the ready
backlog:

1. Card faces (board, Shop, Library, offers). Browser cards show the
   Stock/capacity plaque with input icons, art at its own aspect, a timing
   seal, the output amount, a ×multiplier box, a worker silo and a seal
   strip. Native stretches the art with a `fill` decorator and shows a slot
   number, a small badge, house-icon worker counts and a text label. Port
   one shared card-face component.
2. Choice surfaces. Crossroads options lose descriptions and share one
   picture. Level-up loses icons and stat colours. Recap, Commission,
   founder and dossier tablets became text boxes, and native adds "Clear
   choice".
3. Typography. Native loads only Lato. The browser's serif small-caps
   hierarchy (Georgia, about 20 uses) needs an OFL substitute such as Gelasio.
4. Chronicle HUD frame. The medallion, lintel, plaques, EXP groove, sockets
   and location banner are a text row in native. `lintel-cap-*`,
   `medallion*`, `pendant`, `exp-groove-*`, `tab`, `socket` and
   `piece-frames` are not in `browser-art.txt`.
5. Life Map. The browser has curved routes, large node art, class badges
   and a backdrop. Native has small boxes on orthogonal lines, and its node
   popup covers the next nodes.
6. Atlas. Native adds name and population chips on every region and a
   legend. Faction borders are fainter. The Coming Dark panel lost its
   illustration.
7. Card readings (confirmed 6 Dec 2026; Cam flagged them). The browser
   has an anchored quick read on hover, or on a touch tap
   (`practice-reading-pixi.js` `addPracticeReading`). It shows tag chips, a
   title plaque, a phase › effect band with linked terms, the requirement
   text and a flavour line. Its deliberate inspection
   (`chronicle-inspection.js`) adds the large live face and a Symbols panel
   whose icon and term rows open the glossary (`inspection-symbols-pixi.js`,
   `inspection-keywords-pixi.js`, `inspection-terms.js`, `tooltip-pixi.js`).
   Native shows a `data-help` line on hover and a text modal: a small face,
   a rarity line, effect sentences, "Pin card help" and effect-topic buttons.
   There are no chips, linked terms, symbol glossary or anchored quick read.
   References: `artifacts/ux-audit/browser-full/892x412/research-inspector.png`
   and native `artifacts/ux-fixes/choice/life/15b-shop-card-inspector.png`.
8. Fixed in this item: extra confirmations, no node double-tap, the
   five-button transport, hairline graph traces and Advance Live.

Carried over correctly: dock positions, the parchment frame, Shop drag and
drop, the node entry dialog, Chronicle Gate art and founder portraits.

### First batch (done)

- Commit flow. The dock Confirm (life choices, relic replacement), Shop
  checkout, Delve, candidate reroll and Heirloom loadout or vault now commit
  directly, as in the browser (`vassal-node-decision-modal-pixi.js`,
  `settlement-vassal-flow.js`). Node entry and founder appointment keep
  their dialogs, which the browser also has. `Confirmation::shop` was
  removed.
- Life Map double-tap. A second pointer tap on the same available node
  within 360 ms opens the entry dialog (browser `DOUBLE_CLICK_WINDOW_MS`).
- Hold lever. The ±256×, ±1× and Hold buttons became the browser's lever
  (`time-lever-pixi.js`, `settlement-playback.js`). The control runs −4..4
  on a 1.5 curve with detents at −1, 0 and +1. Up to ±1 it is the rate in
  seconds per second. Beyond that it rises linearly, so full throw crosses
  the visible graph span in 8 s. Releasing under 0.5 holds. The label shows
  HOLD, AUTO or the signed rate. The handle tone is bone for hold, red for
  rewind and teal above 1.05×. Arrow keys step −4, −2, −1, 0, 1, 2, 4. Space
  holds and Home returns to Present. `Session::setPlayback` takes the
  control as a double and derives the rate from the span the View supplies.
  Timeline audio accepts fractional rates and re-seeks only on a 5% change.
- Graph ink. Series strokes use the browser's widths: 2.8 design units
  (1.4 dp), 3 for a series being read, and 1.5 at 22% strength for the
  others. A series is being read while its key is hovered or its help is
  open. Square joins cover step corners.
- Advance Live was removed from the HUD (Cam, 5 Dec 2026). It had no browser
  counterpart. `Session::advanceTarget` and `advanceLive` remain for
  developer cases and smoke scaffolding only.

Impact: View, Session transport and assets only. Simulation, RNG, schemas,
journals and replay are untouched. The commands that used to sit behind
the removed dialogs are unchanged.

Verification. The optimized MSVC build passed. Before the Advance Live
removal,
`powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1`
exited 0 with 166 passed and 0 failed
(`artifacts/verify-native/20261205T032422417Z-daaf072b/summary.json`).
That run covers the interaction, run, life, vassal and fit smokes at
1120×640, 640×360, `pixel6pro` and `phone20x9`. After the removal, the same command again
exited 0 with 166 passed and 0 failed
(`artifacts/verify-native/20261205T042246347Z-1b4df43f/summary.json`).

Smokes now assert the following. Checkout, node choice, Heirloom loadout,
relic replacement and reroll commit without a dialog. The lever's +1 detent
gives exactly 1×. A release at 0.3 holds. Full throw plays to the bound.
Keyboard Down steps to −1, then −4. The HUD has no `#run-advance`.

Native cases (Development build, fresh reopen at the Pixel preset):
- `artifacts/ux-fixes/cases/n07j-hold-lever.waffle-case.json` is seed 42 at
  second 6 on the Atlas. It shows the lever on HOLD, the 1.4 dp traces and
  the HUD without Advance Live. Evidence:
  `artifacts/ux-fixes/reopen/n07j-hold-lever/case.png`.
- `artifacts/ux-fixes/cases/life-decision.waffle-case.json` is the founder's
  Practice Reform at second 0 (`life-decision`, R12). Its dock Confirm now
  checks out with no second dialog. Evidence:
  `artifacts/ux-fixes/reopen/life-decision/case.png`.
- No LAN page link yet. Serve these cases with
  `native/tools/phone-build.ps1 -Dev`.

### N07j-2 card faces (done, 5 Dec 2026)

Cam asked for the card fix and a phone build. One native card face now
serves the regional board, the construction strip, Shop offers, the Shop
tableau and recovery rail, the Research Library and the card inspector.
`connected_piece_face.cpp` ports `settlement-piece-pixi.js` and
`piece-face-chrome.js`:
- Art is cover-cropped inside the painted `piece-frames-v1/structure-1.png`
  rim (nine-patch), so it no longer stretches. A tier jewel names quality.
- Each Practice face has its own docks. The Stock plaque has trait sockets and
  current/capacity, and rises above the rim as in the browser. There is a
  Research tray, an allegiance tray for Influence, an output plate and an
  input tray (−consume, ◇require, +chaos or pressure). A timing seal turns
  with cycle progress on the moon or solar wheel and shows the next season.
  The worker silo has a ×multiplier plate. Charge cards have a chambered gauge
  with trigger symbols.
- Structures show the bonus tray (+Housing, capacity or output by trait,
  support %). Sites under construction show braces, the per-cycle recipe, the
  cycle seal and a completed/required tally.
- Board Practices that produce Stock carry the carved Output/Capacity twin
  sockets underneath (`multiplier-fitting.js`).
- Slot numbers, name bars, house-icon worker counts and corner badges are
  gone from placed cards. Names stay in `aria-label` and the quick read.

Geometry stays in browser piece units (170×238 Practice, 120×160 per
Structure cell). `View::fitPieceFaces` sizes each `.piece-fit` to its slot
after layout, like the browser's `fitPiece`. It sets one font-size, where
1em is 10 units, and re-runs only when a slot's size changes.
`readPieceFace` (`card_model.cpp`) builds the printed face from the authored
definition. `practiceFaces` and `readSettlementStructures` overwrite live
Stock, capacity, workers, multiplier, Charge, allegiance and construction.
A pinned board card shows the live face. Offers and the Library show the
printed face.

Assets:
- `tools/make-face-icons.py` rasterizes the browser's code-drawn symbols
  (research, population, support, monster, chaos and the others) into
  `assets/ui/face-icons.png`. The renderer loads `/ui/...` textures from
  the game assets.
- The resource atlas gains birth, food, faith, migration and money, and
  grows to six rows.
- `browser-art.txt` adds the rim.

Smokes now check the face rim, the inspector face, an underway Structure's
recipe and tally, and the activation pulse on a face dock.

Known gaps:
- Numerals use Lato until the serif typography item lands.
- The seal has no progress arc; the wheel turns instead.
- Missing-input and full-Stock outlines are not ported.
- Shop tableau pieces show the printed face, not live Stock.

Impact: View, UI readings and assets only. Simulation, RNG, schemas and
replay are untouched.

Native case: `artifacts/ux-fixes/cases/n07j-card-faces.waffle-case.json`,
seed 42 at second 6, settlement Overview of Central Plains (R12). Expect
Fallow Fields 3/6, Hand Quern 6/6 and Hearth Barter 1/1 with their docks and
×1/×1.5 sockets, plus three construction faces. Fresh reopen:
`artifacts/ux-fixes/reopen/n07j-card-faces/case.png`. Shop and Library
captures: `artifacts/ux-fixes/cards/{life,research,smoke}/`.

Verification. Dev and optimized MSVC builds passed.
`powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1`
exited 0 with 166 passed and 0 failed
(`artifacts/verify-native/20261205T083306595Z-ce59f32a/summary.json`).
An earlier run caught two problems, both fixed: a C++20-only call in the
demo renderer, and Shop cells clipping the raised Stock plaque. Faces now
reserve 12 units of headroom inside the fit.

### N07j-3 Vassal crest (done, 6 Dec 2026)

Cam asked for the Vassal bar and skipped the Life Map item, because that
system is likely to change. The text row above the Life Map (name, Age,
Prestige button, stat words, EXP line, dot sockets, Heirlooms button,
Commission text) became the browser's Chronicle crest. `vassalHud`
(`connected_vassal_view.cpp`) ports `vassal-life-hud-pixi.js`:
- The lintel (caps and tiled middle) and the class medallion: the scholar
  or warrior ring, or the neutral ring, around a round portrait. The
  portrait still opens the Vassal's region.
- The Age/Level plaque over the EXP groove, with the three quarter studs.
  It glows while level choices are pending.
- The Prestige bank pendant opens the ledger. The income pendant is joined
  by two brass rods. Both widths follow the browser's measuring.
- Four stat plaques with the browser's icons (Cunning Prestige, Wisdom
  Faith, Effectiveness phase, Intelligence instrument, Ingenuity knowledge,
  Prowess arms). The label and effect live in the help.
- Three Heirloom sockets and the bag on painted sockets. They open the
  equipped and carried readers as before.
- Hanging tabs for the Commission (with progress) or Retinue, and the
  location. They are measured right to left from x 1690 and share the
  remaining room.

Geometry is the browser's `CREST` table in stage units. 1em is 10 units on
`#life-hud`, which sits at the bar's pivot. Carved pieces use the browser's
five-slice cuts, as clipped windows onto one texture. `View::syncWindow`
applies `getCrestLayout`: the crest grows up to 1.3x so its numerals stay at
least 11 CSS px. That is 1.3 on the Pixel 6 Pro and 1.0 at 1120×640. The
route starts at 10% of the body (it was 11%), so the crest overhangs only
its empty top band. The art comes from `chronicle-hud-frames-v1` and the
class-picker socket and stud, now listed in `browser-art.txt`.

Decision layering. The browser draws its crest above decisions (z 188
against 170), and its decision windows leave room for it. Native decision
tableaux start at 12.4% with content at the top, so a crest on top hid
titles and first rows. Until choice surfaces take the browser's geometry,
the crest stays under the decision overlay. To check Heirlooms during a
decision, Minimize, tap the bag or a socket, close the reader, and reopen
from the dock.

Smokes check the life plaque, the Prestige pendant, four stat plaques, four
socket controls and a location tab. A new Vassal shows no EXP fill. The
relic comparison now uses Minimize, the bag, the reader's Equipped tab and
the dock reopen.

Known gaps:
- Lato instead of the browser's serif.
- No count-up tween or choice deltas on the crest.
- The crest sits under decisions (see above). Revisit with choice surfaces.

The portrait is 90 units, not the browser's 106, because RmlUi does not clip
it round. At 90 its square corners stay under the opaque ring. The tabs draw
beneath the stat plaques and sockets, so a long Commission tab no longer
covers stat values.

Impact: View, one UI reading (`VassalStatus.identity`, `pendingLevels`) and
assets only. Simulation, RNG, schemas and replay are untouched.

Native case: `artifacts/ux-fixes/cases/n07j-vassal-crest.waffle-case.json`
is the Commission fixture after resolution at second 1, on the Life Map.
Expect a scholar medallion, AGE 22 LV 0 with an EXP sliver, 25 Prestige and
+5, the stats 0/1/0/1, and the tabs "Gain 30 Prestige 5/30" and "Northern
Forest". Fresh reopen at the Pixel preset:
`artifacts/ux-fixes/reopen/n07j-vassal-crest/case.png`. Decision captures:
`artifacts/ux-fixes/crest/vassal/`.

Verification. The dev build passed.
`powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1`
exited 0 with 166 passed and 0 failed
(`artifacts/verify-native/20261205T144505557Z-1428867c/summary.json`).
An earlier run with the crest drawn above decisions failed the relic
comparison: the tableau covered the bag. That led to the layering above.

Choice surfaces and typography followed in N07j-4.

### N07j-4 Typography and choice surfaces (done, 6 Dec 2026)

Cam asked to continue with choice surfaces and serif typography: "The exact
font we were using on the web build was pretty good".

Typography follows the browser's text policy (`text-policy.js`). Body text
is Georgia, and titles are Libron small caps. Muted and body copy that the
browser sets in Arial stays in Lato.
- `tools/make-fonts.py` converts the browser's Libron woff2 files to TTF and
  subsets them to Latin. Libron's OFL Reserved Font Name requires a rename, so
  the faces are "Waffle Titling" (plain) and "Waffle Titling SC" (every glyph
  with an `smcp` substitute remapped, figures included). The four TTFs and
  `titling-OFL.txt` are in `assets/ui/` and `game-ui.txt`.
- `View::loadFonts` (`connected_view.cpp`) loads the system Georgia on Windows
  (`georgia*.ttf`). On Android it loads the `/system/etc/fonts.xml` serif
  family (Noto Serif). Elsewhere it falls back to the Waffle Titling plain
  faces. The Android path is untested on a device.
- RCSS: `body` and buttons use Georgia. `h1`-`h3` and `.titling` use Titling
  bold. Titling also covers the HUD figures and dock pads, census and resident
  numbers, recap tiles and the crest values. Dock pad captions are 13dp so
  SETTLEMENT fits.

Choice surfaces (`connected_choice_view.cpp`, new) port
`vassal-node-decision/cards.js`, `resource-cost-pixi.js` and
`vassal-level-up-modal-pixi.js`:
- `actionCard`: art (cover-cropped), title plate, optional summary shade and
  the Inspect/Selected/Choose face label. The face inspects and the cost
  footer chooses. `outcomeCard` lists each outcome in gain or loss colours.
- `costFooter` ports `addCostPanel`: time coins (year, moon, phase), rules,
  Prestige cost (red when short), the Prestige gain, monster pressure and the
  check or "!" mark. `cost-frame.png` and the time coins are now listed in
  `browser-art.txt`. `LifePreview` gains `time`, `prestigeCost`,
  `prestigeGain`, `summary`, `power` and `outcomes` (`life_map.cpp`
  `timeParts`, `statPower` and an `optionEffect` port).
- Crossroads: Move, Build a route and Tour this region (or Local activity) as
  illustrated cards with the browser summaries, quoting the selected option
  or the cheapest open one. The target cards are gone, because targets are
  picked on the map and named in the reading. Choosing Tour picks its single
  option. Clear choice is gone. The cards are 270 units wide with a 6dp gap,
  because the native world column is narrower than the browser's.
- Level up: a centred window with a small-caps title banner. Three carved
  tablets (`paintedPanel`: carved corners and tiled edges), each with a
  socketed stat icon, the name in its stat colour, before → after numerals
  and the effect after the point, such as "+4 EXP per completed node". The
  arrow is drawn in CSS because the fonts carry no arrow glyph. The chosen
  tablet lifts with a gold rim and the others dim. The "Level up
  Ingenuity" plaque confirms.
- General illustrated options use action cards, at `min(400, fit)` units.
  Patronage and development outcomes use outcome cards.

Known gaps:
- Commission, recap, founder and dossier tablets are still text cards.
- Training uses the legacy illustration. The browser does the same: it keys
  the art on the node family, and Training has none.
- The Practice Reform and Shop offers keep the old text cost and a separate
  Inspect button. The browser uses the same coin footer there.
- No banner pips on level-up. Native-only Minimize remains on level-up.
- The crest still sits under decision overlays (N07j-3).

Smokes: the level-up check requires the chosen tablet's effect and the ready
plaque. Crossroads requires three illustrated mode cards, the chosen card's
selected footer and no `life-clear-choice`.

Impact: View, UI readings (`LifePreview`), fonts and assets only. Simulation,
RNG, schemas, journals and replay are untouched.

Native case: `artifacts/ux-fixes/cases/n07j4-crossroads.waffle-case.json` is
the `action-crossroads-travel` scenario at second 0 with node `life-d02-r02`
entered (`life-decision`). The case exporter needs an open decision, so the
state was made by applying only the scenario's `vassalEnterLifeNode`. Expect
MOVE (From, 2-phase coin), BUILD A ROUTE (5 phases, 14 Prestige) and TOUR
THIS REGION (3 phases, "25% ordinary relic · 75% +1 a random ability").
Fresh reopen at the Pixel preset:
`artifacts/ux-fixes/reopen/n07j4-crossroads/case.png`. Level-up and other
decision captures: `artifacts/ux-fixes/choice/vassal/`. Typography reopen
captures: `artifacts/ux-fixes/type/`.

Verification. The dev build passed.
`powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1`
exited 0 with 166 passed and 0 failed
(`artifacts/verify-native/20261206T004350997Z-a2dce2a6/summary.json`).
The first run failed 60 fit checks, because the serif faces are wider and
taller than Lato. The fixes:
- The dock pad captions dropped to 11dp, so SETTLEMENT fits.
- The run-strip cause is 11dp.
- The Save & menu line height with a save time rose to 13dp.
- Crest stat values may overhang their plaque cut.
The second run failed only the 640×360 Coming Dark panel, by 2 px, and
tighter heading and paragraph margins fixed it. The fit failure message now
reports the ink and box sizes.

Next ready action: Commission and recap tablets, then the offer cost
footers.

### N07j-5 Card reading, choices, founders and atlas (done, 6 Dec 2026)

Cam asked for every remaining audit item except the Life Map ("we are likely
changing that system"). A `gpt-6.2-sol` worker ported the dossier, the atlas
items and the crest check. The orchestrator audited its captures and the
verify summary.
- Card reading (`connected_card_view.cpp`, `card_rules.cpp`): the browser's
  three-column inspection (face, reading, SYMBOLS). Terms are whole-word,
  case-insensitive links that open a nested reference with Back and close.
  The SYMBOLS rows port `getPracticeSymbols`. Hovering a card with
  `data-card` shows the quick read (`refreshHelp`). `card_rules_parity`
  covers 279 gamepieces.
- Shop and Practice Reform tickets use the coin `costFooter`. The face
  inspects, the footer chooses, and dragging the face still places the offer.
- Commission cards follow `vassal-commission-picker-pixi.js`. A separator
  byte-offset bug that printed "+0 Prestige" is fixed. Recap plates follow
  `consequential-time-pixi.js`: before → after counters, then AGE, PRESTIGE
  and EXP lines.
- Founder introduction and dossier (`connected_vassal_view.cpp`) port
  `protovassal-introduction-pixi.js` and `protovassal-dossier-pixi.js`:
  warrior first, class banner, attribute chips with the replaced stat,
  class-attribute panel, ability cards, Back to leaders, the tab rail, the
  browser tooltip text as `data-help`, and the dock Confirm.
- Level-up banner pips: one amber stud per queued level, at most five.
- Atlas: the native-only resting region chips and legend are gone, borders
  are stronger, and the Coming Dark summary has its illustration. The crest
  draws above decision windows.
- Generated assets, all in `assets/ui/`. Rerun their scripts when the
  browser art changes:
  - `tools/make-founder-portraits.py`: founder portraits.
  - `tools/make-level-pip.py`: `level-pip.png`.
  - `tools/make-dossier-illustrations.py`: dossier illustrations.
  - `tools/make-face-icons.py`: `face-icons.png`.
- Open for Cam: decision windows keep the native-only Minimize button. On a
  phone it is the only way to read the Life Map behind a decision, so it
  stays until the Life Map redesign settles.

Verification: `native/tools/verify-native.ps1` exited 0 with 166 pass, 0
fail and 0 skip (`artifacts/verify-native/20261206T044407394Z-17ac133f/summary.json`).
Captures are in `artifacts/ux-fixes/handoff-vassal-{1120,640}/`,
`final-atlas-*` and `final-training-*`. Cases are in
`artifacts/ux-fixes/parity-cases/`. Desktop evidence only: Android is not yet
tested on a device.

### N07j-6 Shop touch drag and full Relic bag (6 Dec 2026)

Implementation scope is Shop input and presentation and the Relic destination
picker. Market and Recovery rails lock the gesture at 5 dp. A held card uses an
inert face and a detached board preview while the original drop surfaces stay
in place. The return targets use the dragged receipt ID. A right-hand Practice
drop discards the Practice and a Shop-side drop returns its purchase. The native
Market and Recovery retain vertical scrolling, the named drop rejection message
and the existing Insert, tap and keyboard paths. The full Relic bag picker asks
for the equipped item to move and for a carried item to discard. Both flows use
existing commands. Simulation, save schema, RNG and replay code stayed out of
the patch.

Reproduce from `native/` with `cmake.exe --build --preset dev --parallel 6`
after sourcing `tools/env.ps1`, then run
`ctest.exe --test-dir build/dev -R "connected_life_map|connected_vassal|connected_interaction|connected_research|connected_settlement" --output-on-failure`.
The Life Map fixture is generated by `native/src/tests/life_ui_fixture.mjs`.
Run the Development game with `--seed 42 --life-smoke FIXTURE_DIR` and
`--device pixel6pro` for the phone viewport.

The Development build and all 10 targeted CTests passed. The Life Map smoke
passed at 1120×640 and at the Pixel 6 Pro preset. The compact and Pixel 6 Pro fit
checks each passed 32 checkpoints after the Staged label moved to its full
Structure footprint. The named-removal fixture matches the installed Practice's
tier. The Vassal smoke compares the full-bag swap against the
browser journal and resulting state.

Full Windows verification exited 0 with 166 passed, 0 failed and 0 skipped
(`artifacts/verify-native/20261206T063953770Z-853ae6a0/summary.json`). The
rerun reused the reference corpus generated by the initial verification.

Evidence is under `artifacts/ux-fixes/drag/`. The full-art captures are in
`desktop-final/` and `pixel6pro-final/`. Fresh local cases in `cases/` reopen
Practice Reform at second 12 on the specialty choice and Public Works at second
0 on the construction board. Physical phone follow-up covers diagonal pickup
versus vertical rail scroll, recovery from a scrolled pile, the footprint under
the finger, Motion Reduced and drag cancellation across app background and
resume. The cases were reopened locally under the no-publish constraint.

### N07j-7 Consequential motion (6 Dec 2026)

The animation investigation (`artifacts/investigate-anim/findings.md`) guided
the native port. The 2.2-second Sun/Moon clock runs when a Life recap appears
and on each Foreseen extinction open. The retained digits update inside fixed
text boxes, with the before values and result rows visible from the first frame. The projected
plot and Present pulse together. Monster overrun adds a warm stroke and a
count at the covered endpoint of the visible Monsters trace. Accepted node
choices close toward their Life Map node, and a ready recap can immediately
replace the exit. Motion Reduced snaps the clock and uses steady guidance.
All presentation state lives in the view. The existing replay and journal
checks exercise the same authoritative decision results.

Build from `native/` with `cmake.exe --build --preset dev --parallel 6` after
sourcing `tools/env.ps1`. The targeted Vassal, Life Map, shell, interaction,
research, settlement and crest CTest selection passed 14/14. The seed-42
`--life-smoke build/dev/life-exhibits-1120 --device pixel6pro` passed, and the
Vassal smoke passed all 17 exhibits and 45 fit checkpoints at the Pixel 6 Pro
preset. The projected shell smoke passed 23 fit checkpoints. Full Windows
verification exited 0 with 166 passed, 0 failed and 0 skipped. It reused the
frozen browser reference corpus and checked the MSVC and Clang presets.
Verification summary (`artifacts/verify-native/20261206T072653804Z-9101098d/summary.json`)

Capture commands use `--seed 42`, `--vassal-smoke build/dev/vassal-exhibits-1120`
or `--shell-smoke`, and `--size 1120 640` or `--device pixel6pro`. The
`anim-*` frames in `artifacts/ux-fixes/anim/` use controlled presentation time.
The Founding case (`artifacts/ux-fixes/anim/cases/founding-close.waffle-case.json`)
reopens locally at second 0 on the Founding decision with its choice staged.
The fresh Pixel-size capture (`artifacts/ux-fixes/anim/cases/fresh-reopen/case.png`)
shows the Confirm button. The case was verified through replay at second 6.
The case has no LAN install link for this build.

With the projected Chaos graph visible, optimized Windows samples of 48
prepared, drawn and submitted frames gave motion/reduced p50 and p95 values of
0.61/1.00 and 0.56/0.84 ms at 1120×640, and 0.59/1.98 and 0.66/1.75 ms at the
Pixel 6 Pro viewport. The terminal label scales with display density. Timings
include application submission and exclude physical display and touch latency.
Physical-phone follow-up covers the moving clock's legibility at arm's length,
an immediate Continue tap during the sweep, the Present highlight and Monster
count, and frame pacing and Motion Reduced on the device.

Orchestrator audit: the recap wheel had shrunk to 68dp. It is now 86dp and
tucks 12dp behind the counter plates, as the browser's mechanism does (its
counters sit at 308 of 342 units). The browser recap panel runs over the graph
strip to y 1060. Native docks draw above the Life overlay, so a window
extended that far was clipped by the dock and hid the final-tenure Choose
Vassal handoff (the vassal smoke timed out waiting for the outcome). The
recap therefore still stops at the dock. Matching the browser's depth would
need a dock z-order change, which is a layout proposal for Cam. 86dp is the
largest wheel that keeps the commission-progress recap (the longest) unscrolled.

### N07j-8 Carved stone and window rims (7 Dec 2026)

The shared native stone decorator uses the 64×64 hatching baked from
`chronicle-skin.js` by `python native/tools/make-stone-tile.py`. It paints
the chamfer, bevel and studs inside the existing boxes. Commission, ordinary
decisions, and the inspector use fine brass trim. Recaps and outcomes use a
simpler edge. The Library header and tier plates share the stone, and the
dock uses the browser's brass, blue and green pad colours, larger icons and
inset contour. Dock positions, hit boxes and focus feedback are preserved.
Founder, dossier and level-up use 32dp carved corners with 64dp strip repeats.
The dossier banner uses that scale, and tablets and subcards keep the 12.8dp
corners and 25.6dp repeats. These are presentation changes. Simulation, RNG,
serialization and replay are outside the change.

Build from `native/` with `. .\tools\env.ps1` and
`cmake.exe --build --preset dev --parallel 6`. From the repo root, the
before/after D3D11 images, exact smoke invocations and logs are in
`artifacts/ux-fixes/material/`. The captures use seed 42 and the 1120×640
and Pixel 6 Pro presets. The local Atlas and Practice Reform cases reopen
at second 0 with D3D11 screenshots under `material/case/`.

At 892×412, 640×360, Pixel 6 Pro and 20:9, each D3D11 fit run set passed
6 of 7 smokes and 120 screen checkpoints. The per-size counts were Atlas
16, normal Settlement 13, Research 8, Life 32, Vassal 45 and last-tenure
outcome 6. The depth fixture failed its first check at `01-overview-live`
in each size. Its population column content and viewport heights exactly
matched the baseline at all four sizes. The same fixture completed its
14-checkpoint capture with fit checking omitted. Validation was on Windows
with phone presets. Android and the remaining audit items are pending.

### N07j-9 Native text roles, tracking and effects (7 Dec 2026)

The fitted stage now uses Libron SC via Titling for display, Georgia for
narrative, and Lato for functional labels and tabular figures. Quiet functional
copy keeps the sans face with muted ink. Settlement ledgers, Library filters
and chances, inspector chips, and Shop controls use the functional roles.
The inspector title and commission descriptions use the narrative face.
Lato Latin Bold comes from the pinned RmlUi sample fonts and ships with
Regular under SIL OFL 1.1. Windows and Android stage the existing
`ui/FONT-LICENSE.txt` alongside them. Android binds the configured system
serif to Georgia using its regular and bold weights, with named Noto Serif
fallbacks. The application debug log lists the selected narrative faces once.

The native View resolves outline widths and shadow offsets to physical
pixels at each fitted density, then reuses stylesheets keyed by their
rounded values and colours. Canvas strokes map to half-width outward
outlines. Crest and card figures use these outlines, and level-up uses
the browser shadow angle on the numerals and title. The pinned RmlUi 6.3
tracking patch keeps the advance fractional through glyph placement and
word wrapping. A headless test checks cumulative tracking across multiple
words at both phone densities. Libron SC Regular and Bold store 2,497 and
2,574 Basic Latin and curly-quote pairs from the source GPOS kern in a legacy
table. This covers mixed case and makes those pairs available to FreeType.
Compact population detail uses −0.2dp tracking to fit the existing columns.

The 892×412 raster A/B kept the smallest 10dp text at 7 ppem in both variants.
Round-to-nearest clipped the 640×360 HUD text “Monster overrun” at the first
settlement checkpoint. Its ink measured 63×7px in a 56×14px box. Keep the
original floor. The headless effect probe measured 384→352 KiB of text atlas
at 892×412 and 4,096 KiB in both Pixel variants. It recorded 25→26 text mesh
submissions per frame with the banner shadow. CPU-only p95 was 1.64→1.51ms
and 1.66→1.75ms respectively in the fixture; these runs were concurrent with
other local captures. The probe excludes GPU time and game simulation.

Build from `native/` using `. .\tools\env.ps1`, `cmake.exe --preset dev`, and
`cmake.exe --build --preset dev --parallel 6`. The seed 42 D3D11 fit logs,
two sets of ten before/after typography crops, contact sheets and ppem
captures are in `artifacts/ux-fixes/type/`. The checked-in smoke entry
points can be run together from the repository root with
`python artifacts/ux-fixes/type/run-smokes.py final`. The Settlement overview
case in the same folder reopened at second 0 in a fresh Pixel 6 Pro preset
process. Windows phone-sized captures and Android asset staging are verified.
The physical Android face selection and on-device rendering remain to be tested.

Across 892×412, 640×360, Pixel 6 Pro and 20:9, each fit set passed six
smokes and 140 screen checkpoints. Each size passed Atlas 26, Settlement 13,
Research 8, Life 32, Vassal 45 and Crest 16. The focused `headless_rmlui`,
`headless_utf8_assets` and `connected_dev_reload` tests passed. The FreeType
probe read `AV` at −186 and `Av` at −150 font units in Libron SC Bold.

The existing deep-settlement fixture still stops at `01-overview-live`.
The population column's content height changed as follows in the same viewport.

| Viewport | Before | After | Viewport height |
| --- | ---: | ---: | ---: |
| 892×412 | 309px | 308px | 264px |
| 640×360 | 224px | 224px | 188px |
| Pixel 6 Pro | 1,046px | 1,017px | 887px |
| 20:9 phone | 848px | 824px | 714px |

The stage and panel arrangement are preserved. Simulation state, RNG, schema,
serialization and replay are outside this work. Typography hierarchy and size
restoration are the next audit step.

## N05 - Iteration and installed profiles (pending N04)

Finish development, performance and full-art installed profiles sharing the same
core. Support quick content/layout/art iteration without mutating captured run
definitions. Package art locally, load textures by need, and make dependencies
and assets reproducible from a clean checkout.

Done when all profiles reproduce the same supported simulation fixtures; full
builds launch offline on both targets; development edit/build/run steps are
documented and timed; full-art memory/lifecycle checks pass. Add native CI for
the supported commands. Packaging/signing tasks must distinguish local install
from store publication.

## N06 - Expand coverage and assess cutover (pending N05)

Expand rules/screens against an explicit coverage list, carrying fixtures and
device checks forward. Existing saves need no migration. The browser game
remains playable while this work proceeds.

Done when intended gameplay/interaction coverage and performance evidence are
reviewable and remaining gaps are listed. Replacing the live game is a separate
user decision; this milestone does not authorize cutover.

## Session records

- Setup: created native entry, accepted scope, ownership/handoff procedure and
  milestones. No native sources, dependency downloads or toolchains added.
  Validation: `npm run verify` passed (documentation, architecture, source,
  assets, build/preview and all regression suites). `npm start` served the
  browser preview with matching version and fingerprint metadata. These are
  browser-project/setup checks, not native compilation or device measurements.

## Browser reference maintenance - card content pass

Bounded maintenance owner: card-content task (complete at handoff). The browser
v1.1.74 content pass replaces blanket terrain effects with captured card rules
and uses GameState 52. Regenerate only `native/reference/corpus/` after checking
live/JSON/replay parity, then run its frozen verifier. No native gameplay or
N02/N03 implementation is included; the existing ready items retain their owners.

### N07j-10 Settlement hierarchy and timegraph cabinet (7 Dec 2026)

Step 3a of the visual parity audit. The fixed Settlement Overview bands show
residency, control, provisions and Faith. Their existing detail reader and
hover help expose age cohorts, Elder ages, specialist counts, meal and housing
conditions, control and garrison context, and the causes of Faith and mood.
Stock sources, Roads, the Local Moon, and garrison assignment retain their
entry points. The population and Census lanes are fit-checked even with
scrolling disabled. The deep settlement fixture now runs through the fit
matrix at 892×412, 640×360, Pixel 6 Pro and 20:9.

Tabular resident figures, the Census age and capacity readings, the Library
tier chance headlines, and dock captions return to their browser hierarchy.
The Library scroll edge stays fixed below its 67dp tier band and 34dp filters.
The graph's group plates and key glyph sit in the cabinet recesses, with
separate larger hit bounds. The plot sits on the parchment with room for
the native time status. Tests exercise the visible plates and larger graph
buttons and assert exclusive category selection. Simulation, RNG, schemas,
serialization and replay are unchanged.

Built the Windows Development executable with
`. .\tools\env.ps1 *> $null; cmake.exe --build --preset dev --parallel 6`
from `native/`. The targeted runs use `--crest-smoke --fit-smoke` for Atlas
fit and `--smoke --capture` for Atlas screenshots. Settlement runs with and
without `--load settlement-depth.json`. Research, Life, Vassal, and time
inspection use the existing smoke entry points and fixtures. The exact
commands and raw captures are recorded in `artifacts/ux-fixes/hierarchy/`.

The disposable case `artifacts/native-cases/deep-settlement-overview.waffle-case.json`
opens region R12 on Settlement Overview at Live second 0. From the root,
fresh reopen with `native/build/dev/waffle_native_game.exe --device pixel6pro
--case artifacts/native-cases/deep-settlement-overview.waffle-case.json
--case-check --capture artifacts/ux-fixes/hierarchy/case-reopen`. The
reopened frame is `case.png` in that directory.
The [LAN install page](http://192.168.1.103:5200/) serves the verified case
and the v1.1.101 arm64 Player and Development builds. The fresh reopen
and screenshot used Windows D3D11 with the Pixel 6 Pro preset.

Before and after contact sheet (`artifacts/ux-fixes/hierarchy/contact-sheet.jpg`)
covers Overview, Census, Library, dock and cabinet at 892×412 and Pixel 6 Pro.
The deep fixture passed all 14 checkpoints at each of the four viewports.

| Viewport | Fit checkpoints passed | Fit checkpoints failed | D3D11 scenarios passed |
| --- | ---: | ---: | ---: |
| 892×412 | 143 | 0 | 7 |
| 640×360 | 143 | 0 | 7 |
| Pixel 6 Pro | 143 | 0 | 7 |
| 20:9 phone | 143 | 0 | 7 |

Each viewport ran Atlas (16), Settlement (13), deep Settlement (14),
Research (8), Life (32), Vassal (45), and time inspection (15) fit checkpoints.
The verification record (`artifacts/ux-fixes/hierarchy/verification.json`)
lists the executable fingerprint, exact commands and per-scenario logs.

The supplemental Pixel 6 Pro Territory smoke passed garrison assignment,
recall and replay. Its fit variant reports the existing scroll at
06-garrison-choices, where the chooser has 896px of content in 708px,
on the pre-change optimized build and the updated Development build.
This chooser is outside the Overview and the requested fit matrix.

### N07j-11 Outcome, recap and decision proportions (7 Dec 2026)

Step 3b of the visual parity audit. Dynasty Complete uses the 1320 × 502
design-unit card, 56-unit content inset, 18-unit radius and 76-unit actions.
The terminal composition is centred on the stage. Foreseen extinction keeps
its compact panel above the graph cabinet. The run smoke checks that gap on
both ending fixtures.

The recap starts 35 design units higher and keeps the same clearance above the
dock. Its disk is 208 units across, with ticks out to 232 units. The three
counter plates cover the lower arc and have four studs each. The right-aligned
Continue action is 386 × 68 units. The heading clears the optional Commission
or Retinue ribbon. The last-tenure handoff and successor dock use the existing
stacking and actions. Reaching the browser's 810-unit recap depth would
require Cam to choose how the overlay and dock should share the lower stage.

The Founder mystery art already has a transparent silhouette in the D3D11
baseline. Its display box is now 200 × 206 units, matching the source aspect.
The dossier already uses the 64-unit banner rim from N07j-8. Shop Practice
slots grow from 252 to 292 units tall with 14-unit gutters. The recovery recess
stays in the side rail, and offers and recovered pieces keep collection
scrolling. The specialty screen displays the existing choices, installed
Practices and construction before opening the Shop. The Atlas Practice face
grows from approximately 195 × 277 to 235 × 332 units, with population,
Food, loyalty and holding Force in the header. The regional panel and
construction strip retain their anchors.

The decision heading picks up its family colour. The Crossroads well gets
an eight-unit inset edge and selected level-up sockets carry a graduated
inner glow. The existing Chronicle Gate painting sits behind the Life Map
routes at 15% opacity. The Territory chooser trims repeated vertical
spacing above and between its destination controls.

The window and content changes live in the native view. The Development case
checker verifies the captured origin before a saved pending Life decision
resumes and compares the resolved recap's second against authoritative
replay. The case format, simulation state, RNG, schemas, serialization and
replay code are unaffected.

The Vassal fit runs exercise ordinary resolution, queued choices, death,
retirement, resumed Commission progress and the last tenure. Retirement
is the tallest ended recap. Commission progress and the Commission reward
recap share the tightest content lane. All figures are output pixels.

| Windows viewport | Commission progress content / lane | Retirement content / lane | Recap clearance above dock |
| --- | ---: | ---: | ---: |
| 892 × 412 | 166.1 / 167.7 | 167.7 / 192.0 | 3.6 |
| 640 × 360 | 119.8 / 120.7 | 120.9 / 138.2 | 2.7 |
| Pixel 6 Pro preset | 551.4 / 560.0 | 556.8 / 641.0 | 10.7 |
| 20:9 phone preset | 445.6 / 451.9 | 449.9 / 517.3 | 8.9 |

The [LAN install page](http://192.168.1.103:5200/) lists and serves these
three disposable cases. Its APKs are from the earlier local build. Each
case was reopened in a fresh Windows Development process with D3D11 and
`--device pixel6pro --case FILE --case-check --capture DIR`.

| Case | Expected display | Fresh reopen |
| --- | --- | --- |
| Dynasty Complete (`artifacts/native-cases/dynasty-complete.waffle-case.json`) | Second 1, Dynasty Complete over Atlas | PNG (`artifacts/ux-fixes/proportions/case-reopen/dynasty-complete/case.png`) |
| Delve recap (`artifacts/native-cases/turning-point-recap.waffle-case.json`) | Saved Life decision at second 1, Delve resolved recap at second 2 | PNG (`artifacts/ux-fixes/proportions/case-reopen/turning-point-recap/case.png`) |
| Public Works (`artifacts/native-cases/public-works-shop.waffle-case.json`) | Second 0, Public Works construction shop at Life node life-d02-r01 | PNG (`artifacts/ux-fixes/proportions/case-reopen/public-works-shop/case.png`) |

Build from `native/` with `. .\tools\env.ps1 *> $null` and
`cmake.exe --build --preset dev --parallel 6`. From the repo root, run
`python artifacts/ux-fixes/proportions/run-smokes.py final` for the scenario
matrix and use the recorded compact capture and Territory commands for
the supplemental captures. The verification record (`artifacts/ux-fixes/proportions/verification.json`)
lists the actual commands and build fingerprints. The four focused CTests
`headless_rmlui`, `headless_utf8_assets`, `headless_presentation_math` and
`connected_dev_reload` passed.

Each viewport passed 131 fit checkpoints with zero failures on the final
layout. Atlas contributed 16, Settlement 13, Life and Shop 32, Vassal
45, last-tenure 7, territorial-loss 7 and Territory 11. Shop exercising
touch drag, rejected drop, undo and checkout passed with the existing journal
and replay comparisons. The Territory fixture reached the assigned and local
recall states without chooser scrolling. D3D11 validation used Windows
phone-sized viewports.

All eight D3D11 scenarios passed per size. The first parallel 892 × 412
standard Atlas run hit the known forecast-predecessor assertion. The
standalone rerun passed and captured all 26 standard frames.

The before and after contact sheet (`artifacts/ux-fixes/proportions/contact-sheet.jpg`)
covers 892 × 412 and Pixel 6 Pro. The baseline projected extinction capture
comes from the shell fixture and the updated capture comes from the
last-tenure fixture. Both show the separation between panel and graph.

Audit note (N07j-8 to N07j-11, lead): full `verify-native.ps1` passed after each step (166, 166, 174, 174 pass; latest summary `artifacts/verify-native/20261206T183335178Z-c91e0490/summary.json`); published to the desktop store. Open for Cam: (1) at 640x360 and Pixel 6 Pro the hanging Life HUD chips (commission goal, region) overlap the recap title; it predates N07j-11 and needs a HUD or overlay stacking decision. (2) Full browser recap depth (810u) still needs the dock z-order change. Physical-phone check pending.
