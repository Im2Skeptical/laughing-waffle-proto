import { execFileSync } from "node:child_process";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";

const horizon = 32000;
const seeds = [42, 1867, 7];

function run(executable, args) {
  execFileSync(executable, args, { stdio: "inherit" });
}

function main(args) {
  if (args.length !== 3) {
    throw new Error("Usage: node native/tools/check-forecast-compiler-parity.mjs <MSVC waffle_parity> <Clang waffle_parity> <output dir>");
  }
  const [msvc, clang, output] = args.map(path => resolve(path));
  mkdirSync(output, { recursive: true });

  for (const seed of seeds) {
    const opening = join(output, `seed-${seed}.json`);
    run(msvc, ["new-game", "--seed", String(seed), "--out", opening]);
    const state = JSON.parse(readFileSync(opening, "utf8"));
    // Use the timegraph CLI's longevity settings to exercise the entire horizon.
    Object.assign(state.gameConfig.settings.values, {
      phaseDurationSec: 64,
      monsterExpansionThreshold: 1000000000,
    });
    writeFileSync(opening, JSON.stringify(state));

    const digests = join(output, `seed-${seed}-forecast.tsv`);
    const window = ["--from", opening, "--seconds", String(horizon)];
    console.log(`Seed ${seed} through second ${horizon}`);
    run(msvc, ["run", ...window, "--hashes", join(output, `seed-${seed}-states.tsv`), "--timegraph-hashes", digests]);
    for (const [compiler, executable] of [["msvc", msvc], ["clang", clang]]) {
      const report = join(output, `seed-${seed}-${compiler}.json`);
      console.log(compiler);
      run(executable, ["timegraph", ...window, "--samples", "0", "--repeats", "1", "--expect", digests, "--report", report]);
      const { startSec, endSec, completion } = JSON.parse(readFileSync(report, "utf8")).runs[0];
      if (startSec !== 0 || endSec !== horizon || completion !== "horizon") {
        throw new Error(`${compiler} seed ${seed}: expected 0–${horizon}, got ${startSec}–${endSec} (${completion})`);
      }
    }
  }
}

try {
  main(process.argv.slice(2));
} catch (error) {
  console.error(error.message);
  process.exitCode = 1;
}
