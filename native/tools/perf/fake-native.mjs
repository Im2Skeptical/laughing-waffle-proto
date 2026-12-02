// Test double for perf-ab-test.mjs. Mimics `waffle_parity timegraph --report`
// output with deterministic per-launch noise and injectable faults:
// --shift=US adds work to the forecast metric, --wrong changes the result,
// --hang never exits, --crash exits 3, --append-self=PATH edits a "binary".
import { appendFileSync, writeFileSync } from 'node:fs';
import { createHash } from 'node:crypto';

const argv = process.argv.slice(2);
const own = (name) => argv.find((a) => a.startsWith(`--${name}`));
const report = argv[argv.indexOf('--report') + 1];
if (own('hang')) setInterval(() => {}, 1000);
else if (own('crash')) process.exit(3);
else {
  if (own('append-self')) appendFileSync(own('append-self').split('=')[1], '\n// touched\n');
  const shift = Number(own('shift')?.split('=')[1] ?? 0);
  const word = createHash('sha256').update(report).digest().readUInt32LE(0);
  const noise = (word / 4294967296 - 0.5) * 0.02;
  const runs = [0, 1, 2].map((i) => ({
    endSec: own('wrong') ? 4100 : 4260, completion: 'terminal', terminalReason: 'monsterOverrun',
    microsecondsPerPublishedSecond: 20 * (1 + noise) + shift + i * 0.001,
    restore: { p50Ms: 0.6 * (1 + noise), p95Ms: 1.0 * (1 - noise) },
  }));
  writeFileSync(report, JSON.stringify({ runs }) + '\n');
  console.log('fake timegraph ok');
}
