import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { TRACE_ARTIFACT_DIR } from "./corpus-lib.mjs";

const output = process.argv[2];
if (!output) throw new Error("Usage: node native/reference/run-outcome-fixtures.mjs <output-dir>");
mkdirSync(output, { recursive: true });

const death = JSON.parse(readFileSync(join(TRACE_ARTIFACT_DIR, "traces", "seed-1-vassal-death", "state-0.json"), "utf8"));
death.civilization.vassalLineage.tenuresRemaining = 1;
writeFileSync(join(output, "last-tenure.json"), JSON.stringify(death));

const territory = JSON.parse(readFileSync(new URL("./fixtures/seed-1/state-0.json", import.meta.url), "utf8"));
for (const region of territory.world.regions) {
  if (region.controller === "player") region.controller = "frontier";
}
writeFileSync(join(output, "territorial-loss.json"), JSON.stringify(territory));
