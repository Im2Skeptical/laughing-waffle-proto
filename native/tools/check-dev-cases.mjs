import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { mkdirSync, readFileSync, readdirSync, writeFileSync } from 'node:fs';
import { join, resolve } from 'node:path';

const [game, output, player] = process.argv.slice(2).map(path => resolve(path));
const cases = join(output, 'cases');
mkdirSync(output, { recursive: true });

function run(label, args, status = 0, expected, executable = game) {
  const result = spawnSync(executable, args, {
    encoding: 'utf8', timeout: 90_000, windowsHide: true,
    env: { ...process.env, SDL_VIDEODRIVER: 'dummy', SDL_RENDER_DRIVER: 'software', SDL_AUDIO_DRIVER: 'dummy' },
  });
  const log = result.stdout + result.stderr;
  const logPath = join(output, `${label}.log`);
  writeFileSync(logPath, log);
  assert.ifError(result.error);
  assert.equal(result.status, status, `${label}: expected exit ${status}, got ${result.status}. See ${logPath}`);
  if (expected) assert.match(log, expected, `${label}: see ${logPath}`);
  return log;
}

const fixtureSlots = join(output, 'occupied-slots');
run('occupied-slots', ['--save-smoke', fixtureSlots], 0, undefined, player);
const backup = readFileSync(join(fixtureSlots, 'private-n05f-backup.save'), 'utf8');
const separator = backup.indexOf('\n');
const backupHeader = JSON.parse(backup.slice(0, separator));
const slots = ['autosave.save', 'slot-1.save', 'slot-2.save', 'slot-3.save'];
const slotBytes = directory => readdirSync(directory).sort().map(name => [
  name, createHash('sha256').update(readFileSync(join(directory, name))).digest('hex'),
]);
run('generate', ['--make-starter-cases', cases]);

function roundTrip(id, second, panel, width, height) {
  const file = join(cases, `${id}.waffle-case.json`);
  const capture = join(output, `${id}-${width}`);
  const saves = join(capture, 'saves');
  mkdirSync(saves, { recursive: true });
  for (const [index, slot] of slots.entries()) {
    const header = { ...backupHeader, savedAtMs: backupHeader.savedAtMs + index };
    writeFileSync(join(saves, slot), JSON.stringify(header) + backup.slice(separator));
  }
  const before = slotBytes(saves);
  const log = run(`${id}-${width}`, ['--case', file, '--case-check', '--size', String(width), String(height),
    '--capture', capture], 0, new RegExp(`Case check passed second=${second} panel=${panel} replaySecond=\\d+`));
  assert.ok(Number(log.match(/replaySecond=(\d+)/)[1]) > second, `${id} did not advance before replay`);
  assert.deepEqual(slotBytes(saves), before, `${id} changed an occupied save slot`);
  assert.equal(readFileSync(join(capture, 'case.png')).subarray(1, 4).toString(), 'PNG');
}

for (const [width, height] of [[1120, 640], [640, 360]]) {
  roundTrip('seeded-opening', 0, 'atlas', width, height);
  roundTrip('settlement', 0, 'settlement', width, height);
  roundTrip('life-decision', 0, 'life-decision', width, height);
  const launcher = join(output, `launcher-${width}`);
  run(`launcher-${width}`, ['--case-tools-smoke', '--size', String(width), String(height), '--capture', launcher],
    0, /Developer tools smoke passed/);
  assert.equal(readFileSync(join(launcher, '02-title-developer-tools.png')).subarray(1, 4).toString(), 'PNG');
  assert.equal(readFileSync(join(launcher, '04-pause-developer-tools.png')).subarray(1, 4).toString(), 'PNG');
}

const opening = JSON.parse(readFileSync(join(cases, 'seeded-opening.waffle-case.json'), 'utf8'));
const loadedState = join(output, 'raw-state.json');
writeFileSync(loadedState, JSON.stringify(opening.state));
run('forecast-export', ['--load', loadedState, '--export-case', join(cases, 'forecast.waffle-case.json'),
  '--case-second', '6', '--case-panel', 'settlement', '--case-tab', 'overview'], 0, /Case exported at second 6/);
roundTrip('forecast', 6, 'settlement', 640, 360);

for (const [name, change, expected] of [
  ['build', value => { value.sourceBuild.commit = '0'.repeat(40); }, /Incompatible case build/],
  ['schema', value => { value.gameStateSchema = 52; }, /Incompatible case GameState schema/],
  ['content', value => { value.contentDigest = '0'.repeat(64); }, /Incompatible case content/],
  ['panel', value => { value.panelIntent.panel = 'unknown'; }, /Unknown case panel/],
  ['site', value => { value.panelIntent.region = 'unknown'; }, /Unknown case region/],
  ['rng', value => { value.rng.seed = (value.rng.seed + 1) >>> 0; }, /Case RNG does not match/],
]) {
  const invalid = structuredClone(opening);
  change(invalid);
  const path = join(output, `invalid-${name}.json`);
  writeFileSync(path, JSON.stringify(invalid));
  run(`reject-${name}`, ['--case', path, '--case-check'], 1, expected);
}
const oversized = join(output, 'invalid-oversized.json');
writeFileSync(oversized, Buffer.alloc(8 * 1024 * 1024 + 1));
run('reject-size', ['--case', oversized, '--case-check'], 1, /Case exceeds the 8 MiB size limit/);
console.log('Verified case round trips, Developer tools, replay, save isolation, and malformed case rejection.');
