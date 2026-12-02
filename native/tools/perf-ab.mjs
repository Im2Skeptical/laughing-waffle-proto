// Paired A/B (or A/A) timing of a native binary. See native/docs/perf-harness.md.
//   node native/tools/perf-ab.mjs SCENARIO --control BIN [--candidate BIN | --aa]
//     [--pairs 7] [--warmup 1] [--envelope AA_RESULT.json] [--out DIR] [--list]
// Writes result.json, summary.md, chart.svg and raw launches to the output
// directory and prints only that path. Exit 1 when any launch fails closed.
import { readFileSync } from 'node:fs';
import { join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadScenarios, runAB } from './perf/ab.mjs';

const repo = resolve(fileURLToPath(new URL('../..', import.meta.url)));
const args = process.argv.slice(2);
const flag = (name) => args.includes(name);
const option = (name, fallback) => {
  const i = args.indexOf(name);
  return i >= 0 && i + 1 < args.length ? args[i + 1] : fallback;
};
const scenarios = loadScenarios(option('--scenarios') ? resolve(option('--scenarios')) : undefined);
const name = args[0];
if (flag('--list') || !name || name.startsWith('--')) {
  for (const [key, s] of Object.entries(scenarios)) console.log(`${key} [${s.binary}]: ${s.description}`);
  process.exit(flag('--list') ? 0 : 2);
}
const scenario = scenarios[name];
const control = option('--control');
if (!scenario || !control || (!flag('--aa') && !option('--candidate'))) {
  console.error('Usage: node native/tools/perf-ab.mjs SCENARIO --control BIN (--candidate BIN | --aa) ' +
    '[--pairs 7] [--warmup 1] [--envelope AA_RESULT.json] [--out DIR]');
  process.exit(2);
}
const stamp = new Date().toISOString().replace(/[-:]/g, '').replace(/\..*/, '').replace('T', '-');
const out = resolve(option('--out', join(repo, 'artifacts', 'native-perf', `${name}-${flag('--aa') ? 'aa' : 'ab'}-${stamp}`)));
const envelopePath = option('--envelope');
const result = runAB({
  name, scenario, control, candidate: flag('--aa') ? undefined : option('--candidate'), repo, out,
  pairs: Number(option('--pairs', 7)), warmup: Number(option('--warmup', 1)),
  envelopeResult: envelopePath ? JSON.parse(readFileSync(envelopePath, 'utf8')) : null,
});
console.log(`${result.valid ? 'valid' : 'INVALID'} ${join(out, 'summary.md')}`);
process.exit(result.valid ? 0 : 1);
