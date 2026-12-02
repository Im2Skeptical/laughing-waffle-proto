# Native performance A/B runner

`native/tools/perf-ab.mjs` times a control and a candidate native binary in
alternating launch pairs, rejects any run whose results differ, and reports
each metric's median paired change with a 95% interval. An A/A run of one
binary against itself sets the noise envelope that a change must clear. It
replaces the per-task runner scripts that earlier native measurements copied
into `artifacts/`. The method is the same: seven alternating pairs on a quiet
machine against a control build.

## Run it

From the repository root, after building both binaries. Copy them out of
`native/build/` first so a rebuild can't replace one mid-run. The runner
rejects a run if either binary's hash changes.

```powershell
# Noise envelope: the control against itself, on the machine you will compare on.
node native/tools/perf-ab.mjs forecast-seed1 --control C:\perf\base\waffle_parity.exe --aa
# Candidate against control, judged against that envelope.
node native/tools/perf-ab.mjs forecast-seed1 --control C:\perf\base\waffle_parity.exe `
  --candidate C:\perf\cand\waffle_parity.exe --envelope artifacts\native-perf\<aa-dir>\result.json
node native/tools/perf-ab.mjs --list
```

Defaults: 7 pairs (`--pairs`), with one discarded warmup per arm
(`--warmup`). Each run writes `result.json`, `summary.md`, `chart.svg` and every
launch's raw report, stdout and stderr under `artifacts/native-perf/` (or
`--out`). Only the summary path is printed. The exit code is 1 when the run
fails closed.

## Scenarios

[`tools/perf/scenarios.json`](../tools/perf/scenarios.json) is the only part
that knows the binaries. Each scenario gives argv templates, a JSON report
path or stdout pattern for each metric, and pins. Pins are report fields or
output-file hashes that must be identical in every launch of both arms.

| Scenario | Binary | Measures | Pins |
| --- | --- | --- | --- |
| `forecast-seed1` | `waffle_parity timegraph` | µs per published second (unveil speed), loaded restore p50/p95 (scrub cost) | end second, advances, anchors, completion, terminal reason |
| `forecast-seed424242` | `waffle_parity new-game` then `timegraph` | the same, from a native New Game on the browser Phase A seed | the above plus the start-state hash |
| `new-game-seed424242` | `waffle_parity new-game --time` | New Game build ms (median of 7 per launch) | written state hash |
| `game-bench-seed42` | `waffle_native_game --bench 2400 --long-benchmark` | frame p50/p95/p99, loaded scrub-to-present p95, summary transfer p95, startup | published-through, target second, completion |

To add a workload, add an entry. When a binary renames a flag or report key,
the next run fails with the scenario and key named, and the fix is a one-line
edit here. The runner itself does not depend on C++ types.

## Rules

- **Launch is the unit.** Repeats inside one process are reduced to their
  median, so they never count as independent samples.
- **Alternation.** Even pairs run control first and odd pairs candidate first.
- **Fail closed.** A timeout, non-zero exit, missing report, renamed or
  non-finite metric, pin mismatch, or binary change marks the run INVALID.
  Such a run reports no metrics. The first failed launch stops it, and every
  raw output is kept.
- **Predeclared verdict.** For a lower-is-better metric, the verdict is
  `regressed` when the whole bootstrap interval of the median paired delta is
  above zero and the median clears the A/A envelope. It is `improved` in the
  mirrored case, and `inconclusive` otherwise. Without an envelope the verdict
  gets a `-provisional` suffix. The bootstrap is seeded, and its intervals are
  coarse at 7 pairs: a 5-pair A/A on the box had an interval that excluded
  zero. The envelope guards against that, but it is not a false-positive-rate
  guarantee.
- **Diagnostics.** The summary also reports the exact sign test, the ranges
  of both arms, and drift between the first and last thirds. Drift above 10%
  is flagged for investigation.

`npm test` runs [`perf-ab-test.mjs`](../tools/perf/perf-ab-test.mjs) against
the `fake-native.mjs` test double. It checks the A/A result, detection of
added work, ignoring of shifts inside the noise, and failure on a wrong
result, timeout, crash, renamed key and swapped binary. Those properties stay
tested even where no native toolchain is installed.

## What came from the browser Phase A harness

The browser hillclimb harness (`perf/phase-a-20261116`, tip `01a6fcb9`, not
merged) supplied the method. Its browser drivers were not carried over.

- **Kept:** nearest-rank quantiles, the seeded xorshift percentile
  bootstrap, the A/A envelope rule, fail-closed timeouts and preconditions
  (auditor findings B03/B04), and launch-level independence (B05).
- **Kept as rules:** wrong-result and added-work controls. The wrong-result
  control is the pins. The added-work control lives in the test double. A
  real slower build (the same source at `-O1`) is the positive control below.
- **Dropped:**
  - Playwright, the DOM and worker drivers, CPU throttling and the SwiftShader
    mobile proxy: these are browser-only, and the README says browser
    timings do not establish native or Pixel 6 performance.
  - The in-session drag circuit (`CARRYOVER_CIRCUIT_4B`): native measures
    whole processes.
  - The deferred-completion control: the native tools time to their own
    completion (`finished()` or the presented frame), not to an asynchronous
    early return.
- **Fixture:** seed 424242 does not transfer as a pin. On native it ends at
  second 4260 (`monsterOverrun`), not at the browser's loss second 6138. Native
  scenarios pin their own results.

## Evidence (2 Dec 2026, box)

These runs used a shared Linux VM with GCC 14 `-O3` builds of `waffle_parity`
from `c71c8a2d`, built headless from `core`, `sim` and `timegraph` without
SDL or RmlUi. That build needed `-include cstdint`, because
`sim/browser/detail/codec.hpp` uses `std::uint32_t` without including
`<cstdint>`. Summaries, results and charts are in
[perf-harness-evidence-20261202](perf-harness-evidence-20261202/). Raw launch
output stayed in the ignored `artifacts/native-perf/box-20261202/`.

- **A/A, 9 pairs.** The `forecast-seed1` envelopes were ±2.17 µs/sim-s
  (about 12%), ±0.057 ms for restore p95 and ±0.035 ms for restore p50. The
  VM is noisy. A quiet Windows host should give a much tighter envelope.
- **Positive control, the same source at `-O1`, 9 pairs.**
  - Restore p95 rose by 0.139 ms (+13%, 95% CI 0.112 to 0.245), and restore
    p50 by 0.058 ms (+9.7%). Both were `regressed`.
  - Forecast was +1.87 µs/sim-s (+9.9%), slower in 9 of 9 pairs (sign test
    p = 0.004). The verdict was `inconclusive`, because the median did not
    clear the VM's envelope.
  - New Game was +1.9 ms (+8.9%), `regressed`.
  - Every pin matched across the `-O1` and `-O3` builds.

## Limits and rot risk

- The runner does not build anything. Build the binaries with the normal
  presets ([AGENTS.md](../AGENTS.md)) and copy them out first.
- Phone timings need the device. `tools/benchmark-android-timegraph.ps1` and
  the Dev app's on-device bench remain the path there. This runner can drive
  the same Android bench only through a wrapper that returns its JSON.
- Rot risk is low. The runner depends on argv and report keys only, and any
  drift fails loudly. The test double keeps the statistics and fail-closed
  paths covered in `npm run verify`.
