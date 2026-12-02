// Paired A/B statistics for native performance runs. Analysis only: the
// bootstrap stream is seeded and never touches simulation RNG.
// Methodology carried over from the browser Phase A harness
// (docs/performance/phase-a-20261116 on perf/phase-a-20261116): nearest-rank
// quantiles, seeded percentile bootstrap, and an A/A envelope that a change
// must clear before it counts.
import assert from 'node:assert/strict';

export function quantile(values, p) {
  assert.ok(p > 0 && p < 1, 'quantile probability must be between zero and one');
  assert.ok(values.length && values.every(Number.isFinite), 'nonempty finite observations required');
  const sorted = [...values].sort((a, b) => a - b);
  return sorted[Math.max(0, Math.ceil(p * sorted.length) - 1)];
}

export function median(values) {
  assert.ok(values.length && values.every(Number.isFinite), 'nonempty finite observations required');
  const sorted = [...values].sort((a, b) => a - b);
  const mid = sorted.length >> 1;
  return sorted.length % 2 ? sorted[mid] : (sorted[mid - 1] + sorted[mid]) / 2;
}

function xorshift(seed) {
  let word = seed >>> 0;
  assert.ok(word, 'nonzero bootstrap seed required');
  return (count) => {
    word ^= word << 13; word ^= word >>> 17; word ^= word << 5;
    return Math.floor((word >>> 0) / 4294967296 * count);
  };
}

// Resamples whole pairs, so each launch pair stays the unit of inference.
export function bootstrapMedianDelta(deltas, { replicates = 5000, seed = 0x4e415431, confidence = 0.95 } = {}) {
  assert.ok(deltas.length >= 2, 'at least two pairs required');
  const draw = xorshift(seed), estimates = new Float64Array(replicates), sample = new Array(deltas.length);
  for (let b = 0; b < replicates; b++) {
    for (let i = 0; i < deltas.length; i++) sample[i] = deltas[draw(deltas.length)];
    estimates[b] = median(sample);
  }
  const alpha = (1 - confidence) / 2, list = [...estimates];
  return { estimate: median(deltas), low: quantile(list, alpha), high: quantile(list, 1 - alpha),
    confidence, replicates, seed };
}

// Exact two-sided sign test over nonzero paired deltas.
export function signTest(deltas) {
  const nonzero = deltas.filter((d) => d !== 0), n = nonzero.length;
  const below = nonzero.filter((d) => d < 0).length;
  if (!n) return { n, below, p: 1 };
  const k = Math.min(below, n - below);
  let tail = 0, term = 0.5 ** n;
  for (let i = 0; i <= k; i++) { tail += term; term = term * (n - i) / (i + 1); }
  return { n, below, p: Math.min(1, 2 * tail) };
}

// Ratio of the last third's median to the first third's, minus one.
export function drift(values) {
  if (values.length < 6) return null;
  const third = Math.floor(values.length / 3);
  const first = median(values.slice(0, third)), last = median(values.slice(-third));
  return first ? last / first - 1 : null;
}

// Predeclared rule. Lower-is-better metrics improve when the whole interval
// sits below zero and the median shift clears the A/A envelope.
export function compareMetric({ control, candidate, better = 'lower', envelope = null, seed }) {
  assert.equal(control.length, candidate.length, 'paired arms must be the same length');
  const deltas = candidate.map((value, i) => value - control[i]);
  const ci = bootstrapMedianDelta(deltas, seed === undefined ? {} : { seed });
  const sign = better === 'lower' ? 1 : -1;
  const worse = sign * ci.low > 0, gain = sign * ci.high < 0;
  const clears = envelope === null || Math.abs(ci.estimate) > envelope;
  let verdict = 'inconclusive';
  if ((gain || worse) && clears) verdict = gain ? 'improved' : 'regressed';
  if ((gain || worse) && clears && envelope === null) verdict += '-provisional';
  const controlMedian = median(control);
  return {
    better, pairs: deltas.length, control, candidate, deltas,
    controlMedian, candidateMedian: median(candidate),
    medianDelta: ci.estimate, relativeDelta: controlMedian ? ci.estimate / controlMedian : null,
    ci: { low: ci.low, high: ci.high, confidence: ci.confidence, replicates: ci.replicates, seed: ci.seed },
    signTest: signTest(deltas),
    controlRange: Math.max(...control) - Math.min(...control),
    candidateRange: Math.max(...candidate) - Math.min(...candidate),
    drift: { control: drift(control), candidate: drift(candidate) },
    envelope, verdict,
  };
}

// The A/A envelope is the largest absolute bound of an A/A interval.
export function envelopeFrom(aaMetric) {
  return Math.max(Math.abs(aaMetric.ci.low), Math.abs(aaMetric.ci.high));
}
