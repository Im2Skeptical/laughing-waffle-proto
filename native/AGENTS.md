# Native runtime agent entry

Root [AGENTS.md](../AGENTS.md) applies. This is an independent successor area,
with the accepted stack and scope in [README.md](README.md).

## Start or resume

1. Read the root invariants sheet, this file, README, [ARCHITECTURE.md](ARCHITECTURE.md)
   and [WORKPLAN.md](WORKPLAN.md).
   Check the current branch, working changes and any linked task before editing.
2. Select the next ready work item. Record ownership and the bounded objective
   in WORKPLAN; resolve a stale claim against the owning session before taking it.
   Worktree copies of this file are handoffs, not a distributed locking system.
3. Read only the subsystem references needed for that item. Before simulation
   or timegraph work, follow the root timegraph routing/guardrails. For UI work,
   read the aesthetic/UX guidance and inspect the relevant existing interaction.
   For simulation, time inspection or performance work, use the shared
   [performance handoff](README.md#performance-handoff-between-runtimes) to find
   relevant browser evidence and record the native disposition.
4. State the impact on determinism, serialization, replay and layering. Implement
   the item's smallest useful result and verify its stated completion criteria.
5. Update WORKPLAN with what exists, exact reproducible commands/results,
   unresolved failures or blockers and the next ready action. Release ownership
   on handoff. Distinguish desktop/emulator evidence from physical-phone evidence.

Stop at the assigned item or session budget; leave work reviewable. A missing
device can block device validation while independent desktop work proceeds.
Never report an unperformed Android test as passing.

## Implementation scope

- Place native sources, build configuration, tooling and native tests under this
  directory. Create subfolders when their first real files are added.
- Use existing art as shared read-only input. Keep generated native packages,
  compiler output and local native saves ignored and out of browser build output.
- Keep simulation independent of SDL/RmlUi, wall clocks and filesystem access.
  C++ state must have an explicit JSON-compatible serialized representation;
  pointers, GPU objects and UI state are not authoritative game state.
- Preserve root RNG/time/replay contracts, DSL-first content and preview
  isolation. Specify arithmetic and iteration order before porting rules.
  Validate semantic state/actions across languages; raw JS object layout is not
  a native implementation requirement. Unexplained mismatches fail parity.
- Keep compiled gameplay behavior shared across profiles. Capture run content
  and seed in reproducible fixtures. Use release optimization for measurements.
- Keep the live game's entry/build paths independently working. Changes outside
  this area should be limited to an explained integration need, required version
  metadata, or documentation routing. Live artwork caching is a separate task.

## Verification and integration

The root verification map and development workflow still apply. Documentation
setup uses the documented documentation checks; run root verification before
committing as required by the development workflow.

Bootstrap must add runnable native build/test commands and document them here
when they exist. The current npm architecture/reachability checks cover browser
JavaScript; they do not validate C++ layering, compilation or native performance.
Native work needs native checks as soon as executable code is introduced.

For Windows pre-integration, run from the repository root with `native/.tools`
available.

`powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/verify-native.ps1`

Require exit `0` and record the run's `summary.json` path. Use `-Quick` to
iterate locally. GPU test windows are hidden by default in the verifier and
CTest. The [verification recipe](README.md#pre-integration-verification)
covers `-ShowWindows`, the reference cache, preset selection, reload and ZIP
checks, and the stages for future CI.

### Commands that have run

From the repository root in PowerShell. `native/tools/env.ps1` changes only the
current process. It does not write user or machine environment variables.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/bootstrap-windows.ps1
. native/tools/env.ps1
Set-Location native
cmake --preset dev
cmake --build --preset dev
ctest --preset dev --output-on-failure
.\build\dev\waffle_native_demo.exe --smoke
```

The optimized preset uses the same three commands with preset `optimized` and
`.\build\optimized\waffle_native_demo.exe --smoke`. `headless_rmlui`, `headless_utf8_assets` and
`headless_presentation_math` link RmlUi and FreeType and run without a window.
`core_layering`, `core_vectors` and `core_state_round_trip` verify the core
without Node or graphics dependencies. See [core verification](src/core/README.md)
for fixture regeneration and the full corpus check. `--smoke` must exit by itself.
Use `.\build\optimized\waffle_native_demo.exe --bench 1200 [json-path]` for the
scripted presentation benchmark. `--smoke --capture <existing-directory>` writes
the overview and nested inspector screenshots. Do not leave `waffle_native_demo`
running. See [README.md](README.md) for the measurement boundaries. Recorded
results are in [WORKPLAN.md](WORKPLAN.md).

Run step-reference checks from the repository root after building:

```powershell
node native/reference/trace.mjs
node native/reference/trace.mjs --check
node native/reference/verify.mjs
node native/reference/step-windows.mjs native/build/optimized/src/sim/waffle_parity.exe
```

CTest runs the checked-in seed-1 step window, numeric clock and lunar controls,
and CLI controls when Node is available. The last command above opts into all
generated windows. See [step parity](src/sim/README.md#step-parity) for the
single-window CLI, mask validation, and optimized timing.

For an Android debug APK, run
`powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/bootstrap-android.ps1`
from the repository root. It uses project-local tools, assets and debug signing;
see README for cache reuse and output paths. Building a package is not evidence
of device runtime, lifecycle recovery or performance.

To deploy to a phone over adb, run
`powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1`.
It builds and installs the dev app ("Laughing Waffle Dev") and pushes only the
stale code/ui/art lanes. `-Lane player` installs the player app ("Laughing
Waffle"), and `-Lane status` changes nothing. See
[phone iteration](README.md#phone-iteration). It exits 1 when the app is not
running or logged a fatal error after launch. A fake-adb run is not device
evidence. `-Lane publish` builds both apps for the desktop store. The optional
`build-profile.json` labels the build and selects the title screen's **New
game** ruleset in both apps. Dev's **Builds** screen opens from its title screen
or the launcher shortcut and can switch slots or install the player build.
Use `-Retire` to hide a slot and `-Restore` to bring it back while its objects
still exist. See [desktop updates](README.md#desktop-updates-no-cable). After
native changes Cam should test, publish so the phone can pick them up.

Before a PR, review the diff for unrelated edits, verify the task, apply the
required repository version bump and provide a local handoff. This directory
does not grant permission to merge, publish Pages, replace the live game, or
launch unattended agents. The existing user authorization and root workflow
govern those actions.
