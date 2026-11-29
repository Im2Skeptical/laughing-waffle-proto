import assert from "node:assert/strict";
import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { exportSave } from "../../../src/controllers/sim-runner/save-slots.js";
import { serializeGameState } from "../../../src/model/state.js";
import { advance, applyActions, createStart, loadScenario } from "../../reference/trace.mjs";

const output = process.argv[2];
assert(output, "Pass an output directory");
mkdirSync(output, { recursive: true });

const { scenario } = loadScenario("seed-42-shops");
const state = createStart(scenario, 0);
const baseStateData = serializeGameState(state);
const actions = [];
const advanceTo = (target) => {
  while (state.tSec < target) advance(state, state.tSec + 1, "save portability");
};
const currentVassal = () => {
  const lineage = state.civilization.vassalLineage;
  return lineage.vassalsById[lineage.currentVassalId];
};
const save = (name) => {
  const result = exportSave({
    state,
    timeline: { baseStateData, actions, cursorSec: state.tSec, historyEndSec: state.tSec },
  });
  assert(result.ok, "Browser export failed");
  assert(JSON.parse(result.text).timeline.actions.length > 0);
  writeFileSync(join(output, name + ".json"), result.text);
};

for (const boundary of [7, 12, 80]) {
  advanceTo(boundary);
  const batch = scenario.actions.filter(({ tSec }) => tSec === boundary);
  applyActions(state, batch, boundary, "save portability");
  actions.push(...batch);
  if (boundary === 7) save("mid-run");
}
const pending = currentVassal()?.lifeMap.pendingResolution;
assert(pending?.resolveSec > state.tSec + 1, "Fixture must be within timed resolution");
advanceTo(state.tSec + 1);
save("pending");
advanceTo(pending.resolveSec + 1);
assert(!currentVassal()?.lifeMap.pendingResolution, "Fixture must continue past resolution");
save("continued");
const snapshot = exportSave({ state });
assert(snapshot.ok, "Browser snapshot-only export failed");
writeFileSync(join(output, "snapshot-only.json"), snapshot.text);
