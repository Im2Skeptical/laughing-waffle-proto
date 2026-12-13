import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";

import { serializeGameState } from "../../../src/model/state.js";
import { nodeIdForFamily } from "../../../src/model/tests/vassal-life-map/helpers.js";
import { advance, applyActions, createStart, loadScenario } from "../../reference/trace.mjs";

const directory = process.argv[2];
mkdirSync(directory, { recursive: true });
const save = (name, contents) => writeFileSync(join(directory, name + ".json"), JSON.stringify(contents));
const stateFor = id => {
  const { scenario, startSec } = loadScenario(id);
  return { state: createStart(scenario, startSec), journal: scenario.actions };
};
const current = state => {
  const lineage = state.civilization.vassalLineage;
  return lineage.vassalsById[lineage.currentVassalId];
};

const cases = [];
function exhibit(name, state, actions = [], options = {}) {
  const journal = actions.map(action => ({ ...action, tSec: state.tSec }));
  const start = state.tSec;
  save(name + "-start", serializeGameState(state));
  applyActions(state, journal, start, name);
  const deadline = current(state)?.lifeMap.pendingResolution?.resolveSec;
  if (deadline != null) {
    for (let second = start + 1; second <= deadline && !state.runStatus?.complete; ++second) {
      advance(state, second, name);
      if (options.midpoint === second) save(name + "-midpoint", serializeGameState(state));
    }
  }
  save(name + "-expected", serializeGameState(state));
  if (options.successor) {
    const appoint = { tSec: state.tSec, kind: "settlementSelectVassal", payload: { candidateIndex: 0 } };
    applyActions(state, [appoint], state.tSec, name);
    save(name + "-successor", serializeGameState(state));
    options.successor = appoint;
  }
  cases.push({ name, journal, ...options });
}

for (const name of ["founding", "campaign", "campaign-attack", "crossroads-travel", "crossroads-route"]) {
  const { state, journal } = stateFor("action-" + name);
  exhibit(name, state, journal, { savePending: name === "founding" });
}

const founder = createStart({ start: { kind: "newGame", seed: 42 } }, 0);
exhibit("founder-appointment", founder, [
  { kind: "settlementSelectVassal", payload: { candidateIndex: 0 } },
]);

const training = createStart({ start: { kind: "newGame", seed: 42 } }, 0);
applyActions(training, [{ tSec: 0, kind: "settlementSelectVassal", payload: { candidateIndex: 0 } }], 0, "training appointment");
const trainingNode = nodeIdForFamily(training, "training");
current(training).lifeMap.availableNodeIds = [trainingNode];
exhibit("training", training, [
  { kind: "vassalEnterLifeNode", payload: { nodeId: trainingNode } },
]);

const relic = stateFor("action-relic");
current(relic.state).heirlooms.equipped = ["abacus", "foxMask", "minorSeal"].map((definitionId, index) => ({
  definitionId, instanceId: "heirloom-" + (index + 1), inheritanceState: "sanctified", protectionSpent: false,
}));
relic.state.civilization.vassalLineage.nextHeirloomInstanceId = 4;
const [enterRelic, selectRelic, confirmRelic] = relic.journal;
exhibit("relic-comparison", relic.state, [enterRelic, selectRelic, {
  ...confirmRelic, payload: { ...confirmRelic.payload, acquire: { destination: "equip", replaceEquippedIndex: 1 } },
}]);
const fullBag = stateFor("action-relic").state;
const heirlooms = current(fullBag).heirlooms;
heirlooms.equipped = ["abacus", "foxMask", "minorSeal"].map((definitionId, index) => ({
  definitionId, instanceId: "heirloom-" + (index + 1), inheritanceState: "sanctified", protectionSpent: false,
}));
heirlooms.carry = ["signetRing", "travellersBoots", "tutorsNotebook"].map((definitionId, index) => ({
  definitionId, instanceId: "heirloom-" + (index + 4), inheritanceState: "sanctified", protectionSpent: false,
}));
fullBag.civilization.vassalLineage.nextHeirloomInstanceId = 7;
exhibit("relic-full-bag", fullBag, [enterRelic, selectRelic, {
  ...confirmRelic, payload: { ...confirmRelic.payload, acquire: {
    destination: "equip", replaceEquippedIndex: 1, discard: { location: "carry", index: 2 },
  } },
}]);

const scholar = stateFor("action-scholar-shop");
exhibit("scholar", scholar.state, [scholar.journal[0], scholar.journal[2], scholar.journal[1], scholar.journal.at(-1)]);

for (const name of ["death", "retirement", "commission-progress", "commission-prestige", "delve"]) {
  const { state } = stateFor("seed-1-vassal-" + name);
  const options = name === "delve" ? { midpoint: 1 } :
    ["death", "retirement"].includes(name) ? { successor: true } : {};
  exhibit(name, state, [], options);
}

const final = stateFor("seed-1-vassal-death");
final.state.civilization.vassalLineage.tenuresRemaining = 1;
exhibit("final-tenure", final.state);

const overflow = stateFor("action-vault-overflow");
const keep = [...new Set(overflow.journal[0].payload.keepInstanceIds)];
exhibit("vault-overflow", overflow.state, [{ ...overflow.journal[0], payload: { keepInstanceIds: keep } }]);

save("cases", cases);
