import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { copyFileSync, mkdirSync, mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const [output, ...inputs] = process.argv.slice(2);
assert(output && inputs.length, "Usage: node check-save-portability.mjs OUTPUT VERSION=PROBE [...]");
const builds = inputs.map((input) => {
  const separator = input.indexOf("=");
  const version = input.slice(0, separator);
  const probe = separator < 0 ? "" : input.slice(separator + 1);
  assert(/^\d+\.\d+\.\d+$/.test(version) && probe, "Expected VERSION=PROBE");
  return { version, probe: resolve(probe) };
});
assert.equal(new Set(builds.map(({ version }) => version)).size, builds.length, "Duplicate version");
mkdirSync(output, { recursive: true });
const root = mkdtempSync(join(resolve(output), "matrix-"));
const generate = fileURLToPath(new URL("../src/tests/save_portability_fixture.mjs", import.meta.url));
const fixture = spawnSync(process.execPath, [generate, root], { stdio: "inherit" });
assert.equal(fixture.status, 0, "Could not generate browser fixtures");

const invoke = (build, command, directory, fixtureName, through) => {
  const result = spawnSync(build.probe, [command, directory, join(root, fixtureName + ".json"), String(through)], {
    encoding: "utf8",
    timeout: 30_000,
  });
  if (result.error) throw result.error;
  return { status: result.status, stdout: result.stdout.trim(), stderr: result.stderr.trim() };
};
const through = JSON.parse(readFileSync(join(root, "continued.json"), "utf8")).timeline.historyEndSec;
const latest = builds.at(-1);
const digest = (report) => report.match(/state=(\d+)/)?.[1];
for (const [name, fixturePath] of [
  ["reference-opening", "seed-1/state-0.json"],
  ["reference-tick", "windows/seed-1/0/state-1.json"],
]) {
  copyFileSync(new URL("../reference/fixtures/" + fixturePath, import.meta.url), join(root, name + ".json"));
}
const imported = new Map();
for (const [name, target] of [["reference-opening", 15], ["reference-tick", 15],
  ["continued", through], ["snapshot-only", through]]) {
  const directory = join(root, "imports", name);
  const saved = invoke(latest, "write", directory, name, target);
  assert.equal(saved.status, 0, name + ": " + saved.stderr);
  const loaded = invoke(latest, "read", directory, name, target);
  assert.equal(loaded.status, 0, name + ": " + loaded.stderr);
  assert.equal(loaded.stdout, saved.stdout, name + " changed during native save/reload");
  imported.set(name, digest(loaded.stdout));
  console.log("Browser →", latest.version, name, loaded.stdout);
}
assert.equal(imported.get("snapshot-only"), imported.get("continued"));

for (const writer of builds) {
  for (const name of ["mid-run", "pending"]) {
    const directory = join(root, writer.version, name);
    const saved = invoke(writer, "write", directory, name, through);
    assert.equal(saved.status, 0, `${writer.version} write ${name}: ${saved.stderr}`);
    assert.match(saved.stdout, name === "pending" ? /pending=1/ : /pending=0/);
    if (name === "pending") assert(saved.stdout.endsWith("=" + imported.get("continued")),
      "Native continuation differs from the browser after resolution");
    const slot = join(directory, "slot-1.save");
    const original = readFileSync(slot);
    for (const reader of builds) {
      const label = `${writer.version} → ${reader.version} ${name}`;
      const loaded = invoke(reader, "read", directory, name, through);
      assert(readFileSync(slot).equals(original), label + " changed the source slot");
      assert.equal(loaded.status, 0, label + ": " + loaded.stderr);
      assert.equal(loaded.stdout, saved.stdout, label + " changed the replay or continuation digest");
      console.log(label, loaded.stdout);
    }
  }
}

// Releases that share the same compatible schema may read one another's saves.
// Also exercise a truly unsupported version with a valid, unchanged payload.
const future = join(root, "future");
mkdirSync(future);
const slot = join(future, "slot-1.save");
const current = readFileSync(join(root, latest.version, "pending", "slot-1.save"), "utf8");
const marker = /"saveVersion":1,/;
assert(marker.test(current), "The fixture has no Save 1 marker");
const futureSave = Buffer.from(current.replace(marker, '"saveVersion":2,'));
writeFileSync(slot, futureSave);
for (const reader of builds) {
  const rejected = invoke(reader, "read", future, "pending", through);
  assert.equal(rejected.status, 1, reader.version + " accepted the unsupported version");
  assert.match(rejected.stderr, /Incompatible save version/);
  assert(readFileSync(slot).equals(futureSave), reader.version + " modified the rejected save");
  console.log("Future save →", reader.version, rejected.stderr);
}
