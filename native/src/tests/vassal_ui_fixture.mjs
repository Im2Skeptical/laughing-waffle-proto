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
for (const name of ["relic", "special-relic", "relic-mandate"]) {
  const { state, journal } = stateFor("action-" + name);
  exhibit(name, state, journal);
}
// The simulator stores age risk as a fraction, unlike campaign failure.
for (const age of [40, 46]) {
  const { state, journal } = stateFor("action-relic");
  current(state).initialAge = age;
  exhibit("relic-age-" + age, state, journal);
}
const decline = stateFor("action-relic");
const [enter, select, finish] = decline.journal;
exhibit("relic-decline", decline.state, [enter, select, {
  ...finish, payload: { ...finish.payload, acquire: { destination: "decline" } },
}]);

// A reward acquired after a world choice has no offer-selection step of
// its own. Start at the claim so its confirmation is tested independently.
const reward = stateFor("action-crossroads-reward");
applyActions(reward.state, reward.journal.slice(0, -1).map(action => ({ ...action, tSec: 0 })), 0, "reward");
exhibit("relic-reward", reward.state, [reward.journal.at(-1)]);

current(relic.state).heirlooms.equipped = ["abacus", "foxMask", "minorSeal"].map((definitionId, index) => ({
  definitionId, instanceId: "heirloom-" + (index + 1), inheritanceState: "sanctified", protectionSpent: false,
}));
relic.state.civilization.vassalLineage.nextHeirloomInstanceId = 4;
const [enterRelic, selectRelic, confirmRelic] = relic.journal;
exhibit("relic-comparison", relic.state, [enterRelic, selectRelic, {
  ...confirmRelic, payload: { ...confirmRelic.payload, acquire: { destination: "equip", replaceEquippedIndex: 1 } },
}]);
function filledPack() {
  const { state } = stateFor("action-relic");
  const heirlooms = current(state).heirlooms;
  const item = (definitionId, index) => ({
    definitionId, instanceId: "heirloom-" + (index + 1), inheritanceState: "sanctified", protectionSpent: false,
  });
  heirlooms.equipped = ["abacus", "foxMask", "minorSeal"].map(item);
  heirlooms.carry = ["signetRing", "travellersBoots", "tutorsNotebook"].map((id, i) => item(id, i + 3));
  state.civilization.vassalLineage.nextHeirloomInstanceId = 7;
  return state;
}
exhibit("relic-replace", filledPack(), [enterRelic, selectRelic, {
  ...confirmRelic, payload: { ...confirmRelic.payload, acquire: { destination: "carry", replaceCarryIndex: 1 } },
}]);
exhibit("relic-discard-worn", filledPack(), [enterRelic, selectRelic, {
  ...confirmRelic, payload: { ...confirmRelic.payload, acquire: {
    destination: "equip", replaceEquippedIndex: 1, discard: { location: "equipped", index: 1 },
  } },
}]);
exhibit("relic-full-bag", filledPack(), [enterRelic, selectRelic, {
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

// Six in the vault, three equipped and three carried. Include identical
// definitions with distinct instances to exercise selection by identity.
const twelve = stateFor("action-vault-overflow");
const lineage = twelve.state.civilization.vassalLineage;
const all = lineage.pendingVaultOverflow;
for (const item of all.slice(0, 5)) {
  all.push({ ...item, instanceId: "heirloom-" + (all.length + 1), inheritanceState: "fragile" });
}
lineage.nextHeirloomInstanceId = all.length + 1;
exhibit("vault-twelve", twelve.state, [{ ...twelve.journal[0], payload: {
  keepInstanceIds: all.slice(6).map(item => item.instanceId),
} }]);
const successor = stateFor("action-scholar-shop");
successor.state.civilization.heirloomVault = all.slice(0, 6);
successor.state.civilization.vassalLineage.nextHeirloomInstanceId = 7;
exhibit("successor-gear", successor.state, [{ ...successor.journal[0], payload: {
  equippedInstanceIds: ["heirloom-6", "heirloom-3", "heirloom-1"],
} }]);

save("cases", cases);
