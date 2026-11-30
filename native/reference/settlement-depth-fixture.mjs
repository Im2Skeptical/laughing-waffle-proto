import assert from 'node:assert/strict';
import { writeFileSync } from 'node:fs';

import { populationBins, writePopulationBins } from '../../src/model/detailed-settlements/population-ledger.js';
import { serializeGameState } from '../../src/model/state.js';
import { createStart } from './trace.mjs';

const output = process.argv[2];
if (!output) throw new Error('Usage: node native/reference/settlement-depth-fixture.mjs <save.json>');

const state = createStart({ start: { kind: 'newGame', seed: 42 } }, 0);
const capital = state.world.sites.find(site => site.regionId === state.civilization.capitalRegionId);
assert.ok(capital);
const settlement = capital.detailedState;
const board = settlement.structureSlots;
const origin = board.findIndex(cell => !cell);
const construction = Object.values(state.gameConfig.gamepieces.structures).find(def =>
    def.footprint === 1 && def.construction.cycles > 1 && def.construction.consume.length > 0);
assert.ok(construction && origin >= 0);
board[origin] = { structureId: construction.id, placementId: 'settlement-depth-site',
    origin, width: 1, construction: { completedCycles: 1 } };

const bins = populationBins(settlement);
writePopulationBins(settlement, [...bins,
    { classId: 'villager', allegiance: 'player', specialty: 'scholar', kind: 'elder', age: 57, count: 1 },
    { classId: 'villager', allegiance: 'external-a', specialty: 'warrior', kind: 'adults', age: null, count: 1 },
    { classId: 'stranger', allegiance: 'neutral', specialty: 'ordinary', kind: 'elder', age: 66, count: 1 }
]);

writeFileSync(output, JSON.stringify(serializeGameState(state)));
