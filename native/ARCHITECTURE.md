# Native architecture

## Priorities

1. **Determinism and replay.** Windows and Android must agree. Within each
   build, live simulation, restore and replay must give the same state.
2. **Performance.** Keep scrubbing responsive under forecast load. The goal
   of simulating 1,000 years in about a second is aspirational. At the
   standard 32 seconds per year that allows about 31 µs per published second.
3. **Browser fidelity.** Use the frozen JavaScript build to check the port.
   Exact numerical agreement can yield to measured performance gains. Record
   the difference and its replacement test. Preserve intended gameplay.

## Layers and targets

| Target | Responsibility |
| --- | --- |
| [waffle_core](src/core/README.md) | Deterministic math, RNG, JSON, canonical output and hashes |
| [waffle_sim](src/sim/README.md) | Typed state, captured content, rules, actions, replay and browser interchange |
| [waffle_timegraph](docs/timegraph-core.md) | Forecast worker, generations, summaries, anchors and restores |
| [waffle_native_game](CMakeLists.txt) | Session, saves, lifecycle, input and presentation. Includes [app](src/app/) and [UI](src/ui/) sources. |
| `waffle_parity` | Simulation and timegraph checks against reference data |
| [waffle_bench](src/bench/CMakeLists.txt) | Core benchmark. Use the connected app for player-facing performance. |

Core and simulation stay free of SDL, RmlUi, wall clocks and filesystem
access. UI reads snapshots and sends actions through the session. Keep
gameplay shared across build profiles.

## Determinism contract

- Fix iteration order, sort ties, arithmetic and RNG draw order. Preserve all
  streams on save and restore. Never derive results from unordered iteration.
- Disable fast math and floating-point contraction. Use core's deterministic
  transcendental functions. Correctly rounded square root may use the standard library.
- Native may batch work between simulation deadlines. Preserve each observable
  second, its summary and loss checks. Attribute events to the correct
  second and preserve ordering at coincident boundaries.
- Keep mutable state private to each run and preview. Share only immutable
  content, records and history pages. A branch owns its new writes.

## State representation

[RuntimeState](src/sim/state/runtime_state.hpp) holds typed tables. IDs map
to dense ordinals while authored order remains explicit. The population
ledger owns cohort counts. Derived totals and provider indexes must be
refreshed when their inputs change.

A run captures settings, card definitions and generator rules.
[Compilation](src/sim/README.md#captured-content) turns them into immutable
tables and DSL instructions keyed by content and compiler version.
[Schema tooling](schema/README.md) generates the browser interchange types.
Keep the internal layout independent of that format. Regional Stages adds
a [native extension](src/sim/settlement/regional_stages.cpp) to the standard run.

## Parity levels

| Level | Claim | Evidence |
| --- | --- | --- |
| L0 | Adapter round-trip | Every reference state imports and exports to identical sorted-key canonical JSON (equal hashes). Id-keyed collection order is preserved as data. Record field order need not match the browser |
| L1 | Step parity | Native advance from browser state `t` matches the browser at `t+k`, per covered second |
| L2 | Replay parity | Native replay from an initial state plus an action journal matches at checkpoints, including `rebuildStateAtSecond` |
| L3 | New-game parity | Native initial state from seed and config matches the browser |
| L4 | Cross-platform | Windows and Android native builds produce identical per-second hashes. Always required |

L0–L3 are porting tools. L4 and native self-consistency (live play, restore and
replay agree) are permanent requirements.

Run step parity with `waffle_parity step` (see [sim README](src/sim/README.md)). Reference traces come from browser tooling in `native/reference/`. A scenario
records the baseline revision, the start (seed, prepared start or saved
state), an action journal and a horizon. The dumper writes per-second hashes
and full states at chosen seconds. Large traces stay in ignored `artifacts/`.

While a subsystem is unported, `native/reference/parity-masks.json` may exclude
named paths. Each mask names the work item that removes it. Intentional
divergences go in `native/spec/divergences.md`, with the rule affected, the
reason, the measured speed gain and how fidelity is now checked. That check
might be a looser comparison or a semantic invariant. Masks and divergences
never hide an unexplained mismatch.

## Baseline and catch-up

[BASELINE](reference/BASELINE) pins the browser revision and schemas.
Use [reference tools](reference/README.md) to reproduce traces. Compare
changes before deliberately updating a baseline, schema or golden fixture.
Record browser defects in [WORKPLAN](WORKPLAN.md). For native-only rules
keep native fixtures and verify standard results separately.

## Performance stance

Measure optimized builds on identified hardware. Prioritize input and
restore over the next forecast step. Bound memory across current and previous
generations and stop extending coverage under pressure. The [timegraph
contract](docs/timegraph-core.md) covers publication, retention and cancellation.

Report forecast throughput, restore p95 and p99, input-to-visible latency and
memory under the same workload. Planning targets on Pixel 6 include restore
p95 ≤4 ms, p99 ≤8 ms and input-to-visible within two frames. Retain the
[measurement context](README.md#performance-handoff-between-runtimes).
The [original performance proposal](spec/performance-architecture.md) and
[engineering log](WORKLOG.md) preserve budgets and older measurements.
