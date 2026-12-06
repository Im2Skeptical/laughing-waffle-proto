import assert from 'node:assert/strict';
import { execFile } from 'node:child_process';
import { createHash } from 'node:crypto';
import { mkdtemp, readFile, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { promisify } from 'node:util';

const [executable] = process.argv.slice(2);
const temp = await mkdtemp(join(tmpdir(), 'waffle-regional-bot-'));
const run = promisify(execFile);
try {
  for (const [policy, ruleset] of [
    ['script', 'full-map-redesign-v1'],
    ['script', 'full-map-stages-v1'],
    ['free', 'full-map-stages-v1'],
    ['greedy', 'full-map-stages-v1'],
  ]) {
    const samples = [];
    for (let pass = 0; pass < 2; ++pass) {
      const out = join(temp, `${policy}-${pass}.json`);
      await run(executable, ['bot', '--seed', '5', '--ruleset', ruleset, '--policy', policy,
        '--years', '8', '--check-replay', '--out', out], { timeout: 70_000, windowsHide: true });
      const { timing, ...result } = JSON.parse(await readFile(out, 'utf8'));
      assert.ok(timing.wallMilliseconds > 0);
      samples.push(result);
    }
    assert.deepEqual(samples[0], samples[1], `${policy} changed its deterministic output`);
    const result = samples[0];
    assert.ok(result.replayChecked);
    assert.ok(result.actions.some(action => action.kind === 'settlementSelectVassal'));
    assert.ok(result.actions.some(action => action.kind === 'vassalConfirmLifeNode'));
    assert.ok(result.nodesCompleted > 0);
    assert.ok(result.highestEdible.amount > 0);
    if (policy === 'greedy') assert.ok(result.actions.some(action => action.kind === 'vassalPurchaseShopOffer'));
    if (policy === 'free') assert.ok(result.annual.every(year => year.prestigeSpent === 0));
    if (policy === 'script') {
      const journalHash = createHash('sha256').update(JSON.stringify(result.actions)).digest('hex');
      assert.equal(journalHash, '0d6ff1c03ca16253432cc64f421ed3357a0cfd95131041aa3f3b1a23cc86bd2d');
    }
  }
} finally {
  await rm(temp, { recursive: true, force: true });
}
