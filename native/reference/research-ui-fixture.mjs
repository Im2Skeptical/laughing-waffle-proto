import assert from 'node:assert/strict';
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

import { getResearchProgression } from '../../src/model/research-progression.js';
import { serializeGameState } from '../../src/model/state.js';
import { advance, createStart } from './trace.mjs';

const directory = process.argv[2];
if (!directory) throw new Error('Usage: node native/reference/research-ui-fixture.mjs <dir>');
mkdirSync(directory, { recursive: true });

const start = () => createStart({ start: { kind: 'newGame', seed: 42 } }, 0);
for (const { id, index, threshold } of getResearchProgression(start()).tiers.slice(1)) {
    const state = start();
    const capital = state.world.sites.find(site => site.regionId === state.civilization.capitalRegionId);
    assert.ok(capital);
    capital.detailedState.practiceSlots[2].practiceId = 'observation';
    delete capital.detailedState.practiceSlots[2].stock;
    state.civilization.research.total = threshold - 1;
    const prepared = serializeGameState(state);
    assert.equal(getResearchProgression(state).unlockedIndex, index - 1);
    advance(state, 1, `research-${id}`);
    assert.equal(getResearchProgression(state).unlockedIndex, index);
    writeFileSync(join(directory, `research-${id}.json`), JSON.stringify(prepared));
    console.log(`${id} ${threshold - 1} -> ${state.civilization.research.total} at s1`);
}
