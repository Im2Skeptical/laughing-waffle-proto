import { execFile } from 'node:child_process';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import { availableParallelism } from 'node:os';
import { join, resolve } from 'node:path';
import { parseArgs, promisify } from 'node:util';

const { values } = parseArgs({ options: {
  from: { type: 'string', default: '1' },
  to: { type: 'string', default: '24' },
  label: { type: 'string', default: 'tuning' },
  years: { type: 'string', default: '120' },
  jobs: { type: 'string', default: String(Math.min(4, availableParallelism())) },
  exe: { type: 'string', default: process.platform === 'win32'
    ? 'native/build/optimized/src/sim/waffle_parity.exe' : 'native/build/optimized/src/sim/waffle_parity' },
  divisor: { type: 'string' },
  calibration: { type: 'boolean' },
  collapse: { type: 'string' },
  'compare-collapse': { type: 'boolean' },
  'check-replay': { type: 'boolean' },
} });

function integer(name, maximum, minimum = 1) {
  const number = Number(values[name]);
  if (!/^\d+$/.test(values[name]) || !Number.isSafeInteger(number) || number < minimum || number > maximum)
    throw new Error(`--${name} must be an integer from ${minimum} through ${maximum}`);
  return number;
}

const from = integer('from', 0xffffffff, 0);
const to = integer('to', 0xffffffff, 0);
const years = integer('years', 1000);
const concurrency = integer('jobs', 128);
const divisor = values.divisor === undefined ? undefined : integer('divisor', 1000000);
if (from > to || years < (values.calibration ? 30 : 60) || !/^[\w-]+$/.test(values.label))
  throw new Error('Expected an ascending seed range, a simple label, and at least 30 calibration or 60 audit years');

const executable = resolve(values.exe);
const destination = resolve('artifacts/regional-stages/audit', values.label);
const channels = ['Edible', 'Construction', 'Tool', 'Metal', 'Currency', 'conversion', 'Prestige'];
const fullMap = 'full-map-redesign-v1';
const regional = 'full-map-stages-v1';
const collapseVariants = ['defect', 'emigrate', 'return'];
if (values.collapse !== undefined && !collapseVariants.includes(values.collapse))
  throw new Error('--collapse must be defect, emigrate or return');
if ((values.collapse && values['compare-collapse']) || (values.calibration && values['compare-collapse']))
  throw new Error('--compare-collapse runs the full comparison independently of --collapse and --calibration');
const comparison = Boolean(values.collapse || values['compare-collapse']) && !values.calibration;
const policies = ['greedy', 'free'];
const baselineKey = policy => policy === 'greedy' ? 'default' : 'default-free';
const selectedCollapses = values['compare-collapse'] ? collapseVariants : [values.collapse ?? 'defect'];
const variants = comparison ? [
  ...policies.map(policy => ({ key: baselineKey(policy), ruleset: fullMap, policy })),
  ...selectedCollapses.flatMap(collapse => policies.map(policy => ({
    key: `${collapse}-${policy}`, ruleset: regional, policy, collapse,
  }))),
] : [
  { key: 'default', ruleset: fullMap, policy: 'greedy' },
  { key: 'greedy', ruleset: regional, policy: 'greedy' },
  ...values.calibration ? [] : [
    { key: 'free', ruleset: regional, policy: 'free' },
    ...channels.map(channel => ({ key: channel, ruleset: regional, policy: 'greedy', channel })),
  ],
];
const seeds = Array.from({ length: to - from + 1 }, (_, i) => from + i);
// Keep a seed's default and prototype measurements adjacent in each worker.
const queue = seeds.map(seed => variants.map(variant => ({ ...variant, seed })));
const run = promisify(execFile);
await mkdir(join(destination, 'runs'), { recursive: true });
let position = 0;
let finished = 0;
await Promise.all(Array.from({ length: Math.min(concurrency, queue.length) }, async () => {
  while (position < queue.length) {
    const batch = queue[position++];
    for (const task of batch) {
      const out = join(destination, 'runs', `${task.seed}-${task.key}.json`);
      const args = ['bot', '--seed', String(task.seed), '--years', String(years), '--ruleset', task.ruleset,
        '--policy', task.policy, '--out', out];
      if (task.channel) args.push('--triple', task.channel);
      const collapse = task.collapse ?? (task.ruleset === regional ? values.collapse : undefined);
      if (collapse) args.push('--collapse', collapse);
      if (divisor !== undefined && task.ruleset === regional) args.push('--divisor', String(divisor));
      if (values['check-replay']) args.push('--check-replay');
      try {
        await run(executable, args, { timeout: 10 * 60 * 1000, windowsHide: true });
      } catch (error) {
        throw new Error(`Seed ${task.seed} ${task.key} failed: ${error.stderr?.trim() || error.message}`, { cause: error });
      }
      task.result = JSON.parse(await readFile(out, 'utf8'));
    }
    if (++finished % 4 === 0 || finished === seeds.length) console.log(`Completed ${finished}/${seeds.length} seeds`);
  }
}));

const sum = numbers => numbers.reduce((total, number) => total + number, 0);
const median = numbers => {
  if (!numbers.length) return null;
  const sorted = numbers.toSorted((a, b) => a - b);
  const middle = sorted.length >> 1;
  return sorted.length % 2 ? sorted[middle] : (sorted[middle - 1] + sorted[middle]) / 2;
};
const key = name => queue.map(seed => seed.find(task => task.key === name).result);
const greedy = key(comparison ? `${selectedCollapses[0]}-greedy` : 'greedy');
const baseline = key('default');
const endYear = run => run.endSecond / run.yearSeconds;
const extinct = run => ['monsterOverrun', 'territorialLoss'].includes(run.endReason);
const stageCount = run => (run.regionsReachingStage.Town ?? 0) + (run.regionsReachingStage.City ?? 0);

function medianExtinction(runs) {
  const endpoints = Map.groupBy(runs, endYear);
  let atRisk = runs.length;
  // Compare the exact survival fraction against one half. Multiplying
  // floats can put an exact 50% step just above the median boundary.
  let survivalNumerator = 1n;
  let survivalDenominator = 1n;
  for (const [year, group] of [...endpoints].sort(([a], [b]) => a - b)) {
    const deaths = group.filter(extinct).length;
    if (deaths) {
      survivalNumerator *= BigInt(atRisk - deaths);
      survivalDenominator *= BigInt(atRisk);
      if (2n * survivalNumerator <= survivalDenominator) return year;
    }
    atRisk -= group.length;
  }
  return null;
}

function earlyPrestige(run) {
  // Per-seed gross rate for the observed part of elapsed years 0 through 30.
  const present = run.annual.filter(year => year.startSecond < 30 * run.yearSeconds);
  const duration = sum(present.map(year => (year.second - year.startSecond) / run.yearSeconds));
  return duration ? sum(present.map(year => year.prestigeEarned.total)) / duration : 0;
}

function summary(runs) {
  const endReasons = Object.fromEntries([...Map.groupBy(runs, run => run.endReason)]
    .map(([reason, members]) => [reason, members.length]));
  const holdingLosses = runs.flatMap(run => run.holdingLosses);
  const lossCauses = Object.fromEntries(['controlBelowThreshold', 'empty', 'monsterOverrun', 'other']
    .map(cause => [cause, holdingLosses.filter(loss => loss.cause === cause).length]));
  const mechanisms = {};
  for (const loss of holdingLosses) {
    const entries = Object.entries(loss.decomposition ?? {});
    const leading = entries.reduce((best, [name, change]) => change.sharePointsLost > (best?.[1] ?? 0)
      ? [name, change.sharePointsLost] : best, null)?.[0];
    for (const [name, change] of entries) {
      const total = mechanisms[name] ??= { events: 0, lossesAffected: 0, leadingLosses: 0,
        loyalDelta: 0, populationDelta: 0, sharePointsLost: 0 };
      total.events += change.events;
      total.lossesAffected += Number(change.events > 0);
      total.leadingLosses += Number(leading === name);
      total.loyalDelta += change.loyalDelta;
      total.populationDelta += change.populationDelta;
      total.sharePointsLost += change.sharePointsLost;
    }
  }
  return {
    endReasons, lossCauses, mechanisms,
    medianExtinctionYear: medianExtinction(runs),
    medianEndYear: median(runs.map(endYear)),
    medianTownCityCount: median(runs.map(stageCount)),
    earlyPrestigeMedian: median(runs.map(earlyPrestige)),
    medianWallMs: median(runs.map(run => run.timing.wallMilliseconds)),
    medianForecastAlternatives: median(runs.map(run => run.forecast.alternatives)),
    medianForecastSeconds: median(runs.map(run => run.forecast.seconds)),
    medianOpeningForecastMsPerSecond: median(runs.map(run =>
      run.timing.openingForecastMilliseconds / run.forecast.openingSeconds)),
    medianDecisionForecastMsPerSecond: median(runs.filter(run => run.forecast.seconds > 0).map(run =>
      run.timing.forecastMilliseconds / run.forecast.seconds)),
    seedsWithUnresolvedDecisions: runs.filter(run => run.unresolvedDecisionSeconds > 0).map(run => run.seed),
  };
}

const defaultSummary = summary(baseline);
const greedySummary = summary(greedy);
const prestigeRatio = defaultSummary.earlyPrestigeMedian > 0
  ? greedySummary.earlyPrestigeMedian / defaultSummary.earlyPrestigeMedian : null;
const report = {
  from, to, years, concurrency, divisorOverride: divisor,
  default: defaultSummary,
  greedy: greedySummary,
  earlyPrestigeRatio: prestigeRatio,
};
const format = (value, digits = 2) => value === null || value === undefined ? 'unreached' : value.toFixed(digits);
const percent = value => value === null ? 'unavailable' : `${format(value * 100, 1)}%`;
const status = result => result === null ? 'Unestablished' : result ? 'Pass' : 'Fail';
const markdown = [
  `# Regional stages ${values.calibration ? 'calibration' : 'audit'}`, '',
  `Seeds ${from}–${to}, ${years} simulated years per run, ${concurrency} concurrent workers. ` +
    (divisor === undefined ? 'The compiled Mandate divisor was used.' : `Mandate divisor override ${divisor}.`), '',
];
const calibrated = prestigeRatio !== null && prestigeRatio >= 0.8 && prestigeRatio <= 1.2;
const prestigeMeasured = `${format(greedySummary.earlyPrestigeMedian)} vs ${format(defaultSummary.earlyPrestigeMedian)} (${percent(prestigeRatio)})`;

if (comparison) {
  const compare = (runs, free) => ({
    later: runs.filter((run, i) => endYear(run) > endYear(free[i])).length,
    tied: runs.filter((run, i) => endYear(run) === endYear(free[i])).length,
    earlier: runs.filter((run, i) => endYear(run) < endYear(free[i])).length,
  });
  const rows = variants.map(variant => {
    const runs = key(variant.key);
    const metrics = summary(runs);
    const comparisonBaseline = summary(key(baselineKey(variant.policy)));
    const ratio = comparisonBaseline.earlyPrestigeMedian > 0
      ? metrics.earlyPrestigeMedian / comparisonBaseline.earlyPrestigeMedian : null;
    const deaths = runs.flatMap(run => run.vassalDeaths);
    const mandateIncome = runs.flatMap(run => Object.entries(run.mandateIncome));
    const totalIncome = sum(mandateIncome.map(([, n]) => n));
    const freeKey = variant.collapse ? `${variant.collapse}-free` : 'default-free';
    return { ...variant, ...metrics, prestigeRatio: ratio,
      town60: variant.collapse ? runs.filter(run => run.firstStageYear.Town !== null && run.firstStageYear.Town <= 60).length : null,
      city: variant.collapse ? runs.filter(run => run.firstStageYear.City !== null).length : null,
      regionMoons: sum(runs.map(run => run.regionMoons)),
      capMoons: sum(runs.map(run => run.regionMoonsAtCap)),
      blockedCapMoons: sum(runs.map(run => run.regionMoonsAtCapWithUnproducibleNeed)),
      medianHeld: median(deaths.map(death => death.prestigeHeld)),
      deathCount: deaths.length,
      medianDeathRatio: median(deaths.filter(death => death.mostExpensiveOffer > 0)
        .map(death => death.prestigeHeld / death.mostExpensiveOffer)),
      contentedShare: totalIncome ? sum(mandateIncome.filter(([id]) => id === 'contentedRealm').map(([, n]) => n)) / totalIncome : null,
      greedyVsFree: variant.policy === 'greedy' ? compare(runs, key(freeKey)) : null,
      multiPurchaseCheckouts: sum(runs.map(run => [...Map.groupBy(run.purchases, p => `${p.second}:${p.nodeId}`).values()]
        .filter(cart => cart.length > 1).length)),
    };
  });
  report.comparison = rows;
  markdown.push(
    '| Ruleset | Policy | Territorial runs | KM extinction year | Town by 60 | City | At cap | Prestige/year vs default | Held at death (offer multiple) | Contented Realm | Greedy later/tied/earlier | Holdings lost (threshold/empty/Monster/other) |',
    '| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |',
    ...rows.map(row => `| ${row.collapse ?? 'default'} | ${row.policy} | ${row.endReasons.territorialLoss ?? 0}/${seeds.length} | ${format(row.medianExtinctionYear)} | ${row.town60 ?? '—'} | ${row.city ?? '—'} | ${row.capMoons}/${row.regionMoons} (${percent(row.capMoons / row.regionMoons)}) | ${format(row.earlyPrestigeMedian)} (${percent(row.prestigeRatio)}) | ${row.medianHeld ?? '—'} (${row.medianDeathRatio === null ? '—' : format(row.medianDeathRatio) + '×'}) | ${percent(row.contentedShare)} | ${row.greedyVsFree ? Object.values(row.greedyVsFree).join('/') : '—'} | ${Object.values(row.lossCauses).join('/')} |`),
    '', 'KM treats Monster overrun and territorial loss as extinction events. Cap uses housing for default and stage caps for the prototype. Prestige rates use elapsed years 0–30 and the default for the same policy. Paired counts compare observed endpoints, including censoring.',
    '', 'The JSON summary includes mechanism counts, signed share-point contributions, and runtime costs.',
  );
} else if (values.calibration) {
  markdown.push(`Median Prestige/year, elapsed years 0–30 is ${prestigeMeasured}. ${status(calibrated)}.`);
} else {
  const free = summary(key('free'));
  report.free = free;
  const town60 = greedy.filter(run => run.firstStageYear.Town !== null && run.firstStageYear.Town <= 60).length;
  const city = greedy.filter(run => run.firstStageYear.City !== null).length;
  const allMoons = sum(greedy.map(run => run.regionMoons));
  const capMoons = sum(greedy.map(run => run.regionMoonsAtCap));
  const blockedMoons = sum(greedy.map(run => run.regionMoonsAtCapWithUnproducibleNeed));
  const mandateIncome = {};
  for (const run of greedy) {
    for (const [mandate, income] of Object.entries(run.mandateIncome))
      mandateIncome[mandate] = (mandateIncome[mandate] ?? 0) + income;
  }
  const allIncome = sum(Object.values(mandateIncome));
  const contentedShare = allIncome ? (mandateIncome.contentedRealm ?? 0) / allIncome : null;
  const deaths = greedy.flatMap(run => run.vassalDeaths);
  const medianHeld = median(deaths.map(death => death.prestigeHeld));
  const medianOffer = median(deaths.filter(death => death.mostExpensiveOffer > 0).map(death => death.mostExpensiveOffer));
  const medianDeathRatio = median(deaths.filter(death => death.mostExpensiveOffer > 0)
    .map(death => death.prestigeHeld / death.mostExpensiveOffer));
  const extinctionRatio = free.medianExtinctionYear === null || greedySummary.medianExtinctionYear === null
    ? null : greedySummary.medianExtinctionYear / free.medianExtinctionYear;
  const openingSpeed = median(greedy.map((run, i) =>
    (run.timing.openingForecastMilliseconds / run.forecast.openingSeconds) /
    (baseline[i].timing.openingForecastMilliseconds / baseline[i].forecast.openingSeconds)));
  const sensitivities = channels.map(channel => {
    const result = summary(key(channel));
    const extinctionDelta = result.medianExtinctionYear === null || greedySummary.medianExtinctionYear === null
      ? null : result.medianExtinctionYear - greedySummary.medianExtinctionYear;
    const stagesDelta = result.medianTownCityCount - greedySummary.medianTownCityCount;
    const materialUnits = Math.max(Math.abs(extinctionDelta ?? 0), 2 * Math.abs(stagesDelta));
    return { channel, ...result, extinctionDelta, stagesDelta, materialUnits };
  });
  const weakest = Math.min(...sensitivities.map(item => item.materialUnits));
  const strongest = Math.max(...sensitivities.map(item => item.materialUnits));
  const rows = [
    ['Greedy reaching Town by year 60', '≥70%', `${town60}/${seeds.length} (${percent(town60 / seeds.length)})`, town60 / seeds.length >= 0.7],
    ['Greedy reaching City', '20–60%', `${city}/${seeds.length} (${percent(city / seeds.length)})`, city / seeds.length >= 0.2 && city / seeds.length <= 0.6],
    ['Output tripling', 'All move ≥1 unit and strongest ≤3× weakest', `${format(weakest, 1)} to ${format(strongest, 1)} units`, weakest >= 1 && strongest <= 3 * weakest],
    ['Region-moons at cap with unproducible next need', '<25%', `${blockedMoons}/${allMoons} (${percent(allMoons ? blockedMoons / allMoons : null)})`, allMoons ? blockedMoons / allMoons < 0.25 : null],
    ['Region-moons at cap', '<50%', `${capMoons}/${allMoons} (${percent(allMoons ? capMoons / allMoons : null)})`, allMoons ? capMoons / allMoons < 0.5 : null],
    ['Prestige/year, elapsed years 0–30', '80–120% of default', prestigeMeasured, calibrated],
    ['Held Prestige at Vassal death', 'Median <2× highest offer', `${format(medianHeld)} held; ${format(medianOffer)} offer; ${format(medianDeathRatio)}× paired median`, medianDeathRatio === null ? null : medianDeathRatio < 2],
    ['Greedy median extinction vs free', '≥25% later', `${format(greedySummary.medianExtinctionYear)} vs ${format(free.medianExtinctionYear)}`, extinctionRatio === null ? null : extinctionRatio >= 1.25],
    ['Contented Realm share of Mandate income', '<70%', percent(contentedShare), contentedShare === null ? null : contentedShare < 0.7],
    ['Opening forecast speed', 'No slower per simulated second', `${format(openingSpeed, 3)}× default paired median`, openingSpeed <= 1],
  ];
  const allRuns = queue.flat();
  const findPeak = (field, runs) => runs.reduce((peak, task) => {
    const observation = task.result[field];
    const quantity = field === 'highestEdible' ? 'amount' : 'trailAmount';
    return observation && (!peak || observation[quantity] > peak[quantity])
      ? { ...observation, seed: task.seed, variant: task.key } : peak;
  }, null);
  const peak = findPeak('highestEdible', allRuns.filter(task => task.key === 'greedy'));
  const sweepPeak = findPeak('highestEdible', allRuns);
  const trail = findPeak('highestTrailProvisioning', allRuns);
  const trailFlags = allRuns.filter(({ result: run }) => run.highestTrailProvisioning?.trailAmount > 20 &&
    run.highestTrailProvisioning.trailCapacityStructures.length > 0)
    .map(task => ({ seed: task.seed, variant: task.key, ...task.result.highestTrailProvisioning }));
  Object.assign(report, { town60, city, allMoons, capMoons, blockedMoons, mandateIncome, deaths: deaths.length,
    sensitivities, medianHeld, medianOffer, medianDeathRatio, openingSpeed, peak, sweepPeak, trail, trailFlags,
    targets: rows.map(([metric, target, measured, passed]) => ({ metric, target, measured, passed })) });
  markdown.push('| Metric | Target | Measured | Result |', '| --- | --- | --- | --- |',
    ...rows.map(([metric, target, measured, passed]) => `| ${metric} | ${target} | ${measured} | ${status(passed)} |`), '',
    '## Output tripling', '',
    '| Channel | Median extinction year | Δ extinction | Median Town + City reaches | Δ reaches | End reasons |',
    '| --- | ---: | ---: | ---: | ---: | --- |',
    ...sensitivities.map(item => `| ${item.channel} | ${format(item.medianExtinctionYear)} | ${format(item.extinctionDelta)} | ${item.medianTownCityCount} | ${item.stagesDelta} | ${JSON.stringify(item.endReasons)} |`), '',
    `Greedy baseline reached a median of ${greedySummary.medianTownCityCount} Town + City milestones. ` +
      'One material unit is one year of median extinction movement or half a Town/City reach. ' +
      'Extinction uses Kaplan–Meier with territorial loss and Monster overrun as events. Year limits and tenure exhaustion are censored.', '',
    '## Edible production', '',
    peak ? `Peak was ${peak.amount} on seed ${peak.seed}, region ${peak.region}, moon ${peak.moon} (through second ${peak.second}). ` +
      Object.entries(peak.cards).map(([card, amount]) => `${card} ${amount}`).join(', ') + '.' : 'No Edible production was recorded.',
    sweepPeak ? `Peak across the sweep was ${sweepPeak.amount} in ${sweepPeak.variant}, seed ${sweepPeak.seed}, region ${sweepPeak.region}, moon ${sweepPeak.moon}. ` +
      Object.entries(sweepPeak.cards).map(([card, amount]) => `${card} ${amount}`).join(', ') + '.' : '',
    trail ? `Trail Provisioning peaked at ${trail.trailAmount}. ${trailFlags.length} runs exceeded 20 Edible from Trail Provisioning in a region-moon with a capacity Structure contributing.`
      : 'Trail Provisioning produced no Edible in the sweep.', '',
    `Run ends (default / greedy / free) were ${JSON.stringify(defaultSummary.endReasons)} / ${JSON.stringify(greedySummary.endReasons)} / ${JSON.stringify(free.endReasons)}.`);
}

await writeFile(join(destination, 'summary.json'), JSON.stringify(report, null, 2) + '\n');
await writeFile(join(destination, 'summary.md'), markdown.join('\n') + '\n');
console.log(join(destination, 'summary.md'));
