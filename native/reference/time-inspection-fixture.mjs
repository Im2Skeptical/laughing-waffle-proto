import { writeFileSync } from "node:fs";
import assert from "node:assert/strict";
import { serializeGameState } from "../../src/model/state.js";
import { rebuildStateAtSecond } from "../../src/model/timeline/index.js";
import { createStart, groupReplayActions, loadScenario } from "./trace.mjs";

const path = process.argv[2];
if (!path) throw new Error("Usage: node native/reference/time-inspection-fixture.mjs <save.json>");
const { scenario, startSec } = loadScenario("action-legacy-successor");
const base = createStart(scenario, startSec);
const { timeline } = groupReplayActions(base, scenario);
const second = scenario.actions.at(-1).tSec;
const restored = rebuildStateAtSecond(timeline, second);
assert.ok(restored.ok);
assert.equal(restored.state.civilization.vassalLineage.selectedVassalIds.length, 2);
writeFileSync(path, JSON.stringify({
  meta: { schemaVersion: 33 },
  timeline: { baseStateData: serializeGameState(base), actions: timeline.actions, historyEndSec: second, cursorSec: second },
}));
