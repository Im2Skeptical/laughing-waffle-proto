# Timegraph guardrails

Use these when reviewing or changing forecast, worker scheduling, restore,
summaries, reveal, scrub or preview. The [design brief](timegraph-ux-and-capacity-brief.md)
records the original experience goals. [Native architecture](../native/ARCHITECTURE.md)
and the [forecast contract](../native/docs/timegraph-core.md) describe today's boundaries.

## Preserve the player's view

- Prepare the opening forecast before play, through the requested horizon
  or an earlier terminal or budget boundary. Keep preparation distinct
  from the visible reveal.
- Publish a summary and detect loss at every simulation second. Bind the
  displayed world, graph and overlays to the same restored moment. Browse
  only revealed coverage. A forecast loss leaves committed play intact.
- Make scrubbing responsive before increasing reveal speed or horizon.
  Roughly 1,000 years in a second is a goal. Use physical Pixel 6 performance
  to judge the phone experience.
- A preview may replay from an anchor but cannot mutate committed state,
  the cached anchor, history or the live RNG. Share only immutable inputs.
  Preserve intermediate phase and meal fields consumed by later rules.

## Follow the right runtime

Native [dispatch](../native/src/sim/step/advance_second.cpp) can combine
ticks while preserving observable seconds, event order and replay.
[Forecast](../native/src/timegraph/forecast.cpp) prioritizes restores and
identifies work by generation. Check cancellation, replacement of the
previous generation and stale results at publication and display.

The frozen browser advances 60 ticks per second. Its [worker and cache](../src/model/timegraph/README.md)
and [chart](../src/views/timegraphs/README.md) are comparison points.
A persistent worker, scoped summary aggregation, isolated restore and shared
frozen configuration were already measured there. Browser cache sizes,
reveal constants and worker timings describe that runtime only.

## Measure a change

Use the same seed, captured settings, journal, horizon, build and hardware.
Check state hashes, RNG, loss second, summary values, previous projection
and restoration on both sides of a boundary. Test large and short jumps
while the worker runs. Measure forward throughput, frame tails, restore
latency and memory separately.

Start with [native verification](../native/README.md#pre-integration-verification),
[latency fixture](../native/docs/input-latency-fixture.md) and
[cross-runtime handoff](../native/README.md#performance-handoff-between-runtimes).
For comparison see the browser [implementation](research/timegraph-performance-implementation.md),
[supply cache](research/settlement-supply-performance.md), [initial audit](research/timegraph-performance-audit.md)
and [codec audit](research/timegraph-codec-audit.md).

## Measured baseline (8 Oct 2026, Node worker-path replica, not a device)
- `gameConfig` was ~230 KB of a ~350 KB serialized snapshot, copied into every anchor, slice tail and wire message. It is now shared and frozen per generation.
- 198-year dev fixture (`devPlaytesting01` 99117, base pressure 0), median of 3: before 10.7 s (592 sim-s/s), 143 anchors with a 40 s median gap, wire 121 MB, main-thread 3.1 s. After: 5.9 s (1081 sim-s/s), 412 anchors at the 16 s stride, wire 67 MB, main-thread 2.4 s, restore-to-next-anchor p95 62 ms → 25 ms.
- 189-year new game (seed 424242): 13.3 s (454 sim-s/s) → 6.5 s (924 sim-s/s), 138 → 375 anchors.
- Worker CPU after: simulation ~42%, serialization ~22%, summaries ~15%, wire clone ~7%. Simulation is now the largest cost; `drainPracticeEvents` and `assignDetailedSettlementWorkers` lead it.
- The replica harness (real service, worker and cache in Node `worker_threads`) was ad hoc and is not checked in; it is described in the PR. In-repo checks: `node scripts/timegraph-performance-probe.mjs` and `npm run test:differential`.

## Browser comparison commands

`node scripts/timegraph-performance-probe.mjs <label>` supports
`PROBE_LONG_LIVED=1`, `PROBE_ASSERT_SMOOTH=1`, `PROBE_MOBILE=1` and
`PROBE_CPU_RATE=4`. CPU throttling approximates load. It cannot validate
a physical device. For correctness use `npm run test:detailed-replay` and
`npm run probe:timegraph-alignment`. The [differential test](repository-maintenance.md#pinned-differential-comparisons)
replays historical scenarios.
