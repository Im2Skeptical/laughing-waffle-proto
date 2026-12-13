# Native development

Apply the [root instructions](../AGENTS.md). Windows and Android share
gameplay. Phone landscape is the primary design space. Pixel 6 is the
performance floor.

## Start or resume

1. Check the branch, working changes and [handoff](WORKPLAN.md#handoff).
   Follow the assigned task. For open-ended continuation pick a ready item.
   Record ownership and scope in the plan for coordinated native work.
2. Read the relevant [architecture contract](ARCHITECTURE.md) and
   [build or test recipe](README.md). Use the [source map](../ai/repository-map.md)
   to locate the subsystem. The [log](WORKLOG.md) is historical evidence.
3. State the impact on simulation, serialization, replay and layering.
   For simulation or time inspection, use the [guardrails](../docs/timegraph-optimisation-guardrails.md)
   and [performance handoff](README.md#performance-handoff-between-runtimes).

## Boundaries

- Keep native sources, tooling and tests here. Use existing shared art as
  read-only input. Keep generated packages, builds and local saves out of Git
  and the browser build.
- Keep SDL, RmlUi, files and wall clocks out of core and simulation.
  Specify arithmetic, iteration and RNG order. Preserve captured content,
  actions and preview isolation. Investigate every unexplained mismatch.
- Match the [browser layout and flow](docs/layout-parity.md) using full art.
  Fit primary content on one landscape screen. Only long collections or
  detailed readings scroll. Reuse terrain, Crown art, crests and HUD frames.
  Improve feedback, focus, transitions and drawn effects within this layout.
  Propose rearrangements separately.

## Verify and hand off

From the repository root, [bootstrap Windows](README.md#windows-build), then
run the [pre-integration verifier](README.md#pre-integration-verification)
for native changes. Use `-Quick` during iteration.

`powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1`

Require exit 0 and record the run's `summary.json`. Measure optimized builds.
For layout changes check the phone presets as well as desktop. Report
Windows, emulator and physical-device results separately. An APK build
alone establishes packaging only.

For a [reproducible game situation](README.md#native-cases), reopen a case
in a fresh process and include the file, LAN page, second, panel and capture.
For native changes Cam should playtest, [publish to the desktop store](README.md#desktop-updates-no-cable).
Use [phone iteration](README.md#phone-iteration) for direct adb deployment.

Update [WORKPLAN](WORKPLAN.md) with the result, reproduction, unresolved
failures and next action. Release the claim. Follow the
[repository workflow](../docs/development-workflow.md#versions) for integration.
