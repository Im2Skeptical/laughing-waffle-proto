// Proves the native A/B runner fails closed and detects injected shifts,
// using fake-native.mjs instead of a compiled binary. Run by `npm test`.
import assert from 'node:assert/strict';
import { copyFileSync, mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadScenarios, readPath, runAB } from './ab.mjs';
import { bootstrapMedianDelta, quantile, signTest } from './stats.mjs';

const here = fileURLToPath(new URL('.', import.meta.url));
const repo = resolve(here, '../../..');
const fake = join(here, 'fake-native.mjs');
const root = mkdtempSync(join(tmpdir(), 'perf-ab-test-'));
const scenario = {
  description: 'fake timegraph', args: ['timegraph', '--report', '{report}'], timeoutMs: 1500,
  metrics: {
    forecast_us_per_sim_s: { report: 'runs[].microsecondsPerPublishedSecond', better: 'lower' },
    restore_p95_ms: { report: 'runs[].restore.p95Ms', better: 'lower' },
  },
  pins: { report: ['runs[].endSec', 'runs[].completion', 'runs[].terminalReason'] },
};
let n = 0;
const run = (candidateFlags, options = {}) => runAB({
  name: 'fake', scenario: options.scenario ?? scenario, control: fake, candidate: options.candidate ?? fake,
  repo, out: join(root, String(n++)), pairs: 5, warmup: 0, aa: options.aa ?? false,
  envelopeResult: options.envelope ?? null,
  commands: { control: [process.execPath, fake], candidate: [process.execPath, options.candidate ?? fake, ...candidateFlags] },
});

try {
  // Statistics.
  assert.equal(quantile([3, 1, 2, 4], 0.5), 2);
  assert.deepEqual(signTest([-1, -2, -3, -4, -5]), { n: 5, below: 5, p: 0.0625 });
  assert.deepEqual(bootstrapMedianDelta([1, 2, 3, 4]), bootstrapMedianDelta([1, 2, 3, 4]), 'seeded bootstrap');
  assert.throws(() => readPath({ runs: [] }, 'runs[].x'), /nonempty array/);
  assert.throws(() => readPath({ a: {} }, 'a.b'), /missing "a.b"/);

  // Every shipped scenario parses and names only known placeholders.
  for (const [name, s] of Object.entries(loadScenarios())) {
    const text = JSON.stringify([s.args, s.setup ?? [], s.cwd ?? '', s.pins ?? {}]);
    for (const [, key] of text.matchAll(/\{(\w+)\}/g)) assert.ok(['repo', 'work', 'report', 'binaryDir'].includes(key), `${name}: {${key}}`);
  }

  // A/A: valid, labelled as an envelope, both arms identical.
  const aa = run([], { aa: true });
  assert.ok(aa.valid, aa.problems.join('; '));
  assert.equal(aa.metrics.forecast_us_per_sim_s.verdict, 'aa-envelope');
  assert.ok(aa.metrics.forecast_us_per_sim_s.ci.low <= 0 && aa.metrics.forecast_us_per_sim_s.ci.high >= 0);

  // Added work is detected beyond the envelope; the untouched metric is not.
  const slower = run(['--shift=2'], { envelope: aa });
  assert.ok(slower.valid);
  assert.equal(slower.metrics.forecast_us_per_sim_s.verdict, 'regressed');
  assert.equal(slower.metrics.restore_p95_ms.verdict, 'inconclusive');
  assert.equal(run(['--shift=-2'], { envelope: aa }).metrics.forecast_us_per_sim_s.verdict, 'improved');
  assert.equal(run(['--shift=2']).metrics.forecast_us_per_sim_s.verdict, 'regressed-provisional');
  // A shift inside the A/A noise is not claimed.
  assert.equal(run(['--shift=0.01'], { envelope: aa }).metrics.forecast_us_per_sim_s.verdict, 'inconclusive');

  // Fail-closed controls: no metrics are reported for any of these.
  const invalid = (result, pattern) => {
    assert.equal(result.valid, false);
    assert.deepEqual(result.metrics, {});
    assert.ok(result.problems.some((p) => pattern.test(p)), result.problems.join('; '));
  };
  invalid(run(['--wrong']), /pin-mismatch/);
  invalid(run(['--hang']), /timeout/);
  invalid(run(['--crash']), /exit 3/);
  invalid(run([], { scenario: { ...scenario, metrics: { renamed: { report: 'runs[].wallMs', better: 'lower' } } } }), /missing-metric/);
  const copy = join(root, 'fake-copy.mjs');
  copyFileSync(fake, copy);
  invalid(run([`--append-self=${copy}`], { candidate: copy }), /binary changed/);
  console.log('perf-ab-test: ok (A/A, added work, wrong result, timeout, crash, renamed key, binary swap)');
} finally {
  rmSync(root, { recursive: true, force: true });
}
