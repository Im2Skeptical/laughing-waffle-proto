// Compares native card rules readings (waffle_native_game --card-rules-json)
// with the browser's getPracticeReading / getStructureReading for seed 42.
// Usage: node native/tools/check-card-rules.mjs <native-json>
import { readFileSync } from 'node:fs';

import { gamepieceMechanics } from '../../src/defs/mechanics.js';
import { keywordReading } from '../../src/model/practice-keywords.js';
import { getPracticeReading } from '../../src/model/practice-reading.js';
import { getStructureReading } from '../../src/model/structure-reading.js';
import { createStart } from '../reference/trace.mjs';

const native = JSON.parse(readFileSync(process.argv[2], 'utf8'));
const state = createStart({ start: { kind: 'newGame', seed: 42 } }, 0);
const { practices, structures } = state.gameConfig.gamepieces;
const PRACTICE_FLAVOUR = {
  anatomicalStudy: 'The dead keep no secrets from a patient scholar.',
  logging: 'Every winter hearth begins beneath a summer canopy.',
  smelting: 'The mountain yields its blood only to fire.',
  charcoalBurning: 'What the forest gives, the furnace remembers.',
  scholarship: 'Ink outlives the hand that spills it.',
};
// practice-reading-pixi.js flavour(face) for a printed face.
const practiceFlavour = (def, reading) => reading.flavour ?? PRACTICE_FLAVOUR[def.id] ??
  (def.tags?.includes('Ancestral') ? 'What we inherit, we must learn to carry.'
    : def.tags?.includes('Knowledge') ? 'A candle spent in study may spare a city from the dark.'
      : reading.classLabel === 'Warrior' ? 'Peace is kept by hands that remember war.'
        : def.tags?.includes('Food') ? 'Even beneath a darkened sky, the table must be laid.'
          : 'The realm endures through the work of ordinary hands.');

let checked = 0;
const failures = [];
const expect = (id, field, actual, wanted) => {
  if (JSON.stringify(actual) !== JSON.stringify(wanted)) failures.push({ id, field, native: actual, browser: wanted });
};
for (const [id, def] of [...Object.entries(practices), ...Object.entries(structures)]) {
  const practice = Object.hasOwn(practices, id);
  const reading = practice ? getPracticeReading(def, { workerGates: !state.rulesetId }) : getStructureReading(def);
  if (practice) {
    const keyword = keywordReading(state, state.civilization.capitalRegionId, def);
    if (keyword) reading.effects = [...reading.effects, { timing: '', passive: true, text: keyword.text }];
  }
  const got = native[id];
  if (!got) { failures.push({ id, field: 'missing' }); continue; }
  checked++;
  expect(id, 'type', got.type, reading.type);
  expect(id, 'classLabel', got.classLabel, reading.classLabel);
  expect(id, 'trigger', got.trigger, reading.trigger ?? '');
  expect(id, 'flavour', got.flavour, practice ? practiceFlavour(def, reading) : reading.flavour);
  expect(id, 'effects', got.effects, reading.effects.map(effect => [effect.timing, effect.text]));
  expect(id, 'requirements', got.requirements, reading.requirements);
  expect(id, 'mechanics', got.mechanics, gamepieceMechanics(def).map(mechanic => mechanic.name));
}
if (failures.length) {
  for (const failure of failures.slice(0, 12)) console.error(JSON.stringify(failure));
  console.error(`${failures.length} card rules mismatches in ${checked} gamepieces`);
  process.exit(1);
}
console.log(`Card rules match the browser for ${checked} gamepieces`);
