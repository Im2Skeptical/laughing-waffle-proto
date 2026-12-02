// Paired, fail-closed A/B launches of a native binary. A scenario is data:
// argv templates, JSON report paths or stdout patterns for metrics, and pins
// that must match in every launch. Renamed keys or flags fail loudly.
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { compareMetric, envelopeFrom } from './stats.mjs';
import { renderChart } from './chart.mjs';

export const SCENARIOS_FILE = new URL('./scenarios.json', import.meta.url);

export function loadScenarios(file = SCENARIOS_FILE) {
  const scenarios = JSON.parse(readFileSync(file, 'utf8'));
  for (const [name, s] of Object.entries(scenarios)) {
    assert.ok(Array.isArray(s.args) && s.args.length, `${name}: args required`);
    assert.ok(s.metrics && Object.keys(s.metrics).length, `${name}: at least one metric required`);
    for (const [metric, spec] of Object.entries(s.metrics)) {
      assert.ok(Boolean(spec.report) !== Boolean(spec.stdout), `${name}.${metric}: exactly one of report or stdout`);
      assert.ok(['lower', 'higher'].includes(spec.better), `${name}.${metric}: better must be lower or higher`);
    }
  }
  return scenarios;
}

// 'a.b' reads one value; 'runs[].x' reads x from every element of runs.
export function readPath(value, path) {
  let current = [value];
  for (const part of path.split('.')) {
    const many = part.endsWith('[]'), key = many ? part.slice(0, -2) : part;
    current = current.flatMap((item) => {
      if (item === null || typeof item !== 'object' || !(key in item)) throw new Error(`missing "${path}" at "${key}"`);
      const next = item[key];
      if (!many) return [next];
      if (!Array.isArray(next) || !next.length) throw new Error(`"${path}": "${key}" is not a nonempty array`);
      return next;
    });
  }
  return current;
}

const sha256File = (file) => createHash('sha256').update(readFileSync(file)).digest('hex');
const medianOf = (values) => {
  const sorted = [...values].sort((a, b) => a - b), mid = sorted.length >> 1;
  return sorted.length % 2 ? sorted[mid] : (sorted[mid - 1] + sorted[mid]) / 2;
};

function fill(template, vars) {
  return template.replace(/\{(\w+)\}/g, (match, key) => {
    if (!(key in vars)) throw new Error(`unknown placeholder ${match}`);
    return vars[key];
  });
}

function launch({ scenario, binary, dir, repo, command }) {
  mkdirSync(dir, { recursive: true });
  const vars = { repo, work: dir, report: join(dir, 'report.json'), binaryDir: dirname(binary) };
  const record = { status: 'ok', metrics: {}, pins: {} };
  const run = (args, timeout) => spawnSync(command ? command[0] : binary,
    [...(command ? command.slice(1) : []), ...args.map((a) => fill(a, vars))],
    { cwd: scenario.cwd ? fill(scenario.cwd, vars) : repo, encoding: 'utf8', timeout,
      maxBuffer: 64 << 20, env: process.env });
  const fail = (status, detail) => Object.assign(record, { status, detail });
  if (scenario.setup) {
    const setup = run(scenario.setup, scenario.timeoutMs ?? 120000);
    if (setup.error || setup.status !== 0) return fail('setup-failed', setup.error?.code ?? `exit ${setup.status}`);
  }
  const start = process.hrtime.bigint();
  const child = run(scenario.args, scenario.timeoutMs ?? 120000);
  record.outerWallMs = Number(process.hrtime.bigint() - start) / 1e6;
  writeFileSync(join(dir, 'stdout.txt'), child.stdout ?? '');
  writeFileSync(join(dir, 'stderr.txt'), child.stderr ?? '');
  if (child.error?.code === 'ETIMEDOUT') return fail('timeout', `${scenario.timeoutMs ?? 120000} ms`);
  if (child.error) return fail('spawn-failed', child.error.code ?? String(child.error));
  if (child.status !== 0) return fail('exit', `exit ${child.status} signal ${child.signal}`);
  let report = null;
  const needsReport = Object.values(scenario.metrics).some((m) => m.report) || scenario.pins?.report;
  if (needsReport) {
    if (!existsSync(vars.report)) return fail('missing-report', vars.report);
    try { report = JSON.parse(readFileSync(vars.report, 'utf8')); } catch (e) { return fail('bad-report', e.message); }
  }
  try {
    for (const [name, spec] of Object.entries(scenario.metrics)) {
      let values;
      if (spec.report) values = readPath(report, spec.report);
      else {
        const match = new RegExp(spec.stdout).exec(child.stdout ?? '');
        if (!match) throw new Error(`stdout pattern for ${name} did not match`);
        values = [Number(match[1])];
      }
      if (!values.every(Number.isFinite)) throw new Error(`${name}: non-finite value`);
      // Repeats inside one process are not independent launches: reduce them.
      record.metrics[name] = medianOf(values);
    }
    for (const path of scenario.pins?.report ?? []) record.pins[path] = readPath(report, path);
    for (const file of scenario.pins?.files ?? []) {
      const target = fill(file, vars);
      if (!existsSync(target)) throw new Error(`pinned file missing: ${file}`);
      record.pins[file] = sha256File(target);
    }
  } catch (e) { return fail('missing-metric', e.message); }
  return record;
}

export function runAB({ name, scenario, control, candidate, pairs = 7, warmup = 1, out, repo,
  envelopeResult = null, seed = 0x4e415431, commands = {}, aa = !candidate }) {
  assert.ok(Number.isInteger(pairs) && pairs >= 3, 'at least three pairs required');
  const arms = { control: resolve(control), candidate: resolve(candidate ?? control) };
  for (const path of Object.values(arms)) assert.ok(existsSync(path), `binary not found: ${path}`);
  mkdirSync(out, { recursive: true });
  const identity = Object.fromEntries(Object.entries(arms).map(([arm, path]) => [arm, { path, sha256: sha256File(path) }]));
  const launches = [];
  let stopped = null;
  const go = (arm, pair, order, isWarmup) => {
    // The first failed launch ends the run; its raw output is retained.
    if (stopped) return;
    const label = isWarmup ? `warmup-${arm}` : `pair-${String(pair).padStart(2, '0')}-${order}-${arm}`;
    const record = launch({ scenario, binary: arms[arm], dir: join(out, 'runs', label), repo, command: commands[arm] });
    launches.push({ arm, pair, order, warmup: isWarmup, label, ...record });
    if (record.status !== 'ok') stopped = label;
  };
  for (let i = 0; i < warmup; i++) { go('control', null, 0, true); go('candidate', null, 1, true); }
  // Alternate which arm runs first so order effects cancel across pairs.
  for (let pair = 0; pair < pairs; pair++) {
    const order = pair % 2 ? ['candidate', 'control'] : ['control', 'candidate'];
    order.forEach((arm, slot) => go(arm, pair, slot, false));
  }
  const problems = launches.filter((l) => l.status !== 'ok').map((l) => `${l.label}: ${l.status} (${l.detail})`);
  if (stopped) problems.push(`stopped after ${stopped}; ${2 * (warmup + pairs) - launches.length} launches not run`);
  const reference = launches.find((l) => l.status === 'ok');
  if (reference) {
    const key = JSON.stringify(reference.pins);
    for (const l of launches) if (l.status === 'ok' && JSON.stringify(l.pins) !== key) {
      l.status = 'pin-mismatch';
      problems.push(`${l.label}: pin-mismatch against ${reference.label}`);
    }
  }
  for (const [arm, info] of Object.entries(identity)) {
    if (sha256File(info.path) !== info.sha256) problems.push(`${arm}: binary changed during the run`);
  }
  const result = {
    harness: 'native/tools/perf-ab.mjs', scenario: name, description: scenario.description,
    aa, pairs, warmup, identity, identicalBinaries: identity.control.sha256 === identity.candidate.sha256,
    host: { platform: process.platform, arch: process.arch, node: process.version },
    valid: problems.length === 0, problems, launches, metrics: {}, envelopeSource: null,
  };
  if (envelopeResult) {
    result.envelopeSource = { scenario: envelopeResult.scenario, controlSha256: envelopeResult.identity?.control?.sha256,
      matchesControl: envelopeResult.identity?.control?.sha256 === identity.control.sha256 };
    assert.equal(envelopeResult.scenario, name, 'A/A envelope comes from a different scenario');
    assert.ok(envelopeResult.aa && envelopeResult.valid, 'envelope source must be a valid A/A run');
  }
  if (result.valid) {
    const timed = launches.filter((l) => !l.warmup);
    for (const [metric, spec] of Object.entries(scenario.metrics)) {
      const series = (arm) => timed.filter((l) => l.arm === arm).sort((a, b) => a.pair - b.pair).map((l) => l.metrics[metric]);
      const aaMetric = envelopeResult?.metrics?.[metric];
      result.metrics[metric] = compareMetric({ control: series('control'), candidate: series('candidate'),
        better: spec.better, envelope: aaMetric ? envelopeFrom(aaMetric) : null, seed });
      if (aa) result.metrics[metric].verdict = 'aa-envelope';
    }
  }
  writeFileSync(join(out, 'result.json'), JSON.stringify(result, null, 2) + '\n');
  writeFileSync(join(out, 'summary.md'), summarize(result));
  if (result.valid) writeFileSync(join(out, 'chart.svg'), renderChart(result));
  return result;
}

const fmt = (v) => (v === null || v === undefined ? 'n/a' : Math.abs(v) >= 100 ? v.toFixed(1) : v.toPrecision(4));

export function summarize(result) {
  const lines = [`# ${result.scenario} ${result.aa ? 'A/A' : 'A/B'}`, '', result.description ?? '', '',
    `Pairs ${result.pairs} (alternating first arm), warmup ${result.warmup}, valid: ${result.valid}.`,
    `Control ${result.identity.control.sha256.slice(0, 12)} ${result.identity.control.path}`,
    `Candidate ${result.identity.candidate.sha256.slice(0, 12)} ${result.identity.candidate.path}`, ''];
  if (!result.valid) return [...lines, '## INVALID (fail-closed)', '', ...result.problems.map((p) => `- ${p}`), ''].join('\n');
  lines.push('| Metric | Control median | Candidate median | Median paired delta | 95% CI | A/A envelope | Sign test p | Verdict |',
    '| --- | ---: | ---: | ---: | --- | ---: | ---: | --- |');
  for (const [name, m] of Object.entries(result.metrics)) {
    lines.push(`| ${name} (${m.better} better) | ${fmt(m.controlMedian)} | ${fmt(m.candidateMedian)} | ${fmt(m.medianDelta)}` +
      ` (${m.relativeDelta === null ? 'n/a' : (100 * m.relativeDelta).toFixed(2) + '%'}) | ${fmt(m.ci.low)} to ${fmt(m.ci.high)}` +
      ` | ${fmt(m.envelope)} | ${m.signTest.p.toPrecision(3)} | ${m.verdict} |`);
  }
  const drifting = Object.entries(result.metrics).flatMap(([name, m]) => Object.entries(m.drift)
    .filter(([, d]) => d !== null && Math.abs(d) > 0.1).map(([arm, d]) => `${name} ${arm} ${(100 * d).toFixed(1)}%`));
  if (drifting.length) lines.push('', `Drift over the run above 10%: ${drifting.join(', ')}. Investigate before trusting the comparison.`);
  return lines.join('\n') + '\n';
}
