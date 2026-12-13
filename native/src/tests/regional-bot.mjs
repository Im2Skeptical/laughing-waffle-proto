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
  for (const [policy, ruleset, collapse] of [
    ['script', 'full-map-redesign-v1'],
    ['script', 'full-map-stages-v1'],
    ['free', 'full-map-stages-v1'],
    ['greedy', 'full-map-stages-v1', 'defect'],
    ['greedy', 'full-map-stages-v1', 'emigrate'],
    ['greedy', 'full-map-stages-v1', 'return'],
  ]) {
    const samples = [];
    for (let pass = 0; pass < 2; ++pass) {
      const out = join(temp, `${policy}-${pass}.json`);
      await run(executable, ['bot', '--seed', '5', '--ruleset', ruleset, '--policy', policy,
        '--years', '8', '--check-replay', '--out', out, ...(collapse ? ['--collapse', collapse] : [])],
      { timeout: 70_000, windowsHide: true });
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
    if (policy === 'greedy') {
      assert.equal(result.collapse, collapse);
      assert.ok(result.forecast.horizonYears > 12);
      assert.ok(result.forecast.alternatives > 0);
    }
    for (const loss of result.holdingLosses) {
      if (!loss.decomposition) continue;
      const attributed = Object.values(loss.decomposition).reduce((sum, change) => sum + change.sharePointsLost, 0);
      assert.ok(Math.abs(attributed - loss.shareDeclinePoints) < 1e-9);
    }
    if (policy === 'free') assert.ok(result.annual.every(year => year.prestigeSpent === 0));
    if (policy === 'script') {
      const journalHash = createHash('sha256').update(JSON.stringify(result.actions)).digest('hex');
      assert.equal(journalHash, '0d6ff1c03ca16253432cc64f421ed3357a0cfd95131041aa3f3b1a23cc86bd2d');
    }
  }
  const out = join(temp, 'multiple-purchases.json');
  // With per-bin aging, seed 60 commissions two Storehouses at second 54.
  await run(executable, ['bot', '--seed', '60', '--ruleset', 'full-map-stages-v1', '--policy', 'greedy',
    '--collapse', 'return', '--years', '2', '--check-replay', '--out', out], { timeout: 70_000, windowsHide: true });
  const checkout = JSON.parse(await readFile(out, 'utf8'));
  assert.ok(checkout.replayChecked);
  const repeat = [...Map.groupBy(
    checkout.actions.filter(action => action.kind === 'vassalPurchaseShopOffer'),
    action => `${action.tSec}:${action.payload.offerId}`,
  ).values()].find(group => group.length > 1);
  assert.ok(repeat, 'expected repeat Structure commissions in one checkout');
  const receipts = checkout.purchases.filter(purchase => purchase.second === repeat[0].tSec);
  assert.ok(receipts.length >= repeat.length, 'expected a receipt for each commission');
  assert.equal(new Set(receipts.map(purchase => purchase.receiptId)).size, receipts.length);
  assert.ok(receipts.every(purchase => purchase.prestige > 0 && purchase.monsterPressure === 0));
} finally {
  await rm(temp, { recursive: true, force: true });
}
