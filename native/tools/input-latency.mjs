import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { mkdir, open, readFile, readdir, writeFile } from 'node:fs/promises';
import path from 'node:path';
import { setTimeout as delay } from 'node:timers/promises';
import { chromium } from 'playwright';
import { createNewGameState } from '../../src/model/new-game.js';
import { deserializeGameState, serializeGameState } from '../../src/model/state.js';
import { createTestCapture } from '../../src/controllers/agent-test-links.js';
import { createTimelineFromInitialState, rebuildStateAtSecond } from '../../src/model/timeline/index.js';
import { presentationSamples } from './input-latency-trace.mjs';

const fixtureText = await readFile(new URL('./input-latency-fixture.json', import.meta.url), 'utf8');
const fixture = JSON.parse(fixtureText);
const output = process.env.N06B_OUTPUT ?? 'artifacts/n06b';
const [command, ...args] = process.argv.slice(2);
const file = name => path.join(output, name);
const readJson = async name => JSON.parse(await readFile(file(name), 'utf8'));
const writeJson = (name, value) => writeFile(file(name), JSON.stringify(value, null, 2) + '\n');
const sha256 = value => createHash('sha256').update(value).digest('hex');
await mkdir(output, { recursive: true });

async function prepare() {
  const initial = createNewGameState(fixture.seed);
  const state = serializeGameState(initial);
  assert.deepEqual(serializeGameState(deserializeGameState(state)), state);
  const timeline = createTimelineFromInitialState(initial);
  for (const second of [fixture.stockBoundary - 1, fixture.stockBoundary]) {
    const { state: restored } = rebuildStateAtSecond(timeline, second);
    const stock = restored.civilization.practiceEvents.stockTransfers;
    assert.equal(stock.tSec, second, 'Fixture no longer crosses consecutive Stock batches');
  }
  const body = JSON.stringify(state) + '\n';
  await Promise.all([writeFile(file('state.json'), body), writeFile(file('fixture.json'), fixtureText)]);
  console.log(`Shared state SHA-256 ${sha256(body)}`);
}

function windowsMemory(processInfo) {
  const ids = processInfo.map(({ id }) => id).filter(Number.isSafeInteger);
  const command = `Get-Process -Id ${ids.join(',')} -ErrorAction SilentlyContinue | ` +
    'Select-Object Id,WorkingSet64,PrivateMemorySize64 | ConvertTo-Json -Compress';
  const rows = [JSON.parse(execFileSync('powershell.exe', ['-NoProfile', '-Command', command],
    { encoding: 'utf8', windowsHide: true }))].flat();
  const processes = processInfo.map(({ id, type }) => {
    const row = rows.find(item => item.Id === id);
    assert.ok(row, 'A timed Chrome process exited before sampling');
    return { id, type, workingSetBytes: row.WorkingSet64, privateBytes: row.PrivateMemorySize64 };
  });
  return {
    processes,
    workingSetBytes: processes.reduce((total, row) => total + row.workingSetBytes, 0),
    privateBytes: processes.reduce((total, row) => total + row.privateBytes, 0),
  };
}

const percentile = (values, p) => values.toSorted((a, b) => a - b)[Math.ceil(values.length * p) - 1];
function distribution(values) {
  assert.ok(values.length && values.every(Number.isFinite));
  return Object.fromEntries([0.50, 0.95, 0.99].map(p => [`p${p * 100}`, percentile(values, p)]));
}

function acrossRuns(values) {
  const sorted = values.toSorted((a, b) => a - b);
  const middle = Math.floor(sorted.length / 2);
  return {
    median: sorted.length % 2 ? sorted[middle] : (sorted[middle - 1] + sorted[middle]) / 2,
    min: sorted[0], max: sorted.at(-1),
  };
}

async function summarize() {
  const names = await readdir(output);
  const report = {};
  for (const runtime of ['native', 'browser']) {
    const selected = names.filter(name => new RegExp(`^${runtime}-[0-9]+\\.json$`).test(name));
    assert.ok(selected.length >= 5, `Need at least five ${runtime} runs`);
    const runs = await Promise.all(selected.sort().map(async name => {
      const run = await readJson(name);
      assert.equal(run.timelineEnd, fixture.timelineEnd);
      assert.deepEqual(run.samples.map(sample => sample.second), fixture.targets);
      const values = key => distribution(run.samples.map(sample => sample[key]));
      assert.ok(run.samples.every(sample => sample.ms >= 0 && sample.frames >= 1));
      const presented = run.samples.filter(sample => Number.isFinite(sample.presentationMs));
      return {
        name, ms: values('ms'), frames: values('frames'), pacingMs: distribution(run.pacingMs),
        drawMs: values(runtime === 'native' ? 'submitMs' : 'postRenderMs'),
        stockMs: distribution(run.samples.filter(s => s.second === fixture.stockBoundary).map(s => s.ms)),
        width: run.width, height: run.height, vsync: run.vsync, refreshHz: run.refreshHz,
        outputWidth: run.outputWidth, outputHeight: run.outputHeight, canvas: run.canvas,
        memory: { workingSetBytes: run.workingSetBytes ?? run.memory?.workingSetBytes,
          privateBytes: run.privateBytes ?? run.memory?.privateBytes },
        presentationCount: presented.length,
        presentationMs: presented.length ? distribution(presented.map(sample => sample.presentationMs)) : null,
      };
    }));
    const metrics = ['ms', 'frames', 'pacingMs', 'drawMs', 'stockMs'];
    const ranges = Object.fromEntries(metrics.map(key => [key, Object.fromEntries(
      ['p50', 'p95', 'p99'].map(p => [p, acrossRuns(runs.map(run => run[key][p]))]))]));
    if (runs.every(run => run.presentationCount === fixture.targets.length)) {
      ranges.presentationMs = Object.fromEntries(
        ['p50', 'p95', 'p99'].map(p => [p, acrossRuns(runs.map(run => run.presentationMs[p]))]));
    }
    const memory = {};
    for (const key of ['workingSetBytes', 'privateBytes']) {
      const values = runs.map(run => run.memory[key]).filter(value => value > 0);
      if (values.length === runs.length) memory[key] = acrossRuns(values);
    }
    report[runtime] = { count: runs.length, samplesPerRun: fixture.targets.length, ranges, memory, runs };
  }
  const sizes = [...report.native.runs, ...report.browser.runs].map(run => `${run.width}x${run.height}`);
  assert.equal(new Set(sizes).size, 1, `Mismatched runtime viewports: ${sizes.join(', ')}`);
  await writeJson('summary.json', report);
  console.log(`Summary for ${sizes[0]} under ${output}`);
}

async function pixelNative(adb, serial, label) {
  const packageId = 'org.waffle.nativedemo';
  const activity = `${packageId}/.WaffleActivity`;
  const directory = 'files/n06b';
  const phone = (args, options) => execFileSync(adb, ['-s', serial, ...args],
    { stdio: ['pipe', 'pipe', 'pipe'], timeout: 15000, ...options });
  phone(['shell', 'am', 'force-stop', packageId]);
  try {
    phone(['shell', 'run-as', packageId, 'mkdir', '-p', directory]);
    phone(['shell', 'run-as', packageId, 'rm', '-f', `${directory}/native.json`]);
    for (const name of ['state.json', 'fixture.json']) {
      phone(['shell', '-T', `run-as ${packageId} sh -c 'cat > ${directory}/${name}'`],
        { input: await readFile(file(name)) });
    }
    const start = phone(['shell', 'am', 'start', '-W', '-n', activity,
      '--ez', 'waffle_input_latency', 'true'], { encoding: 'utf8' });
    assert.match(start, /Status: ok/);
    const deadline = Date.now() + 120000;
    while (Date.now() < deadline) {
      await delay(1000);
      let report;
      try {
        report = JSON.parse(phone(['exec-out', 'run-as', packageId, 'cat', `${directory}/native.json`]));
      } catch {
        continue;
      }
      assert.deepEqual(report.samples.map(sample => sample.second), fixture.targets);
      await writeJson(`${label}.json`, report);
      console.log(`${label}: ${report.width}x${report.height}, ${report.samples.length} exact restores under ${output}`);
      return;
    }
    throw Error('Native APK did not write a report. Check the installed debug APK and adb logcat.');
  } finally {
    phone(['shell', 'am', 'force-stop', packageId]);
  }
}

const launchDesktop = () => chromium.launch({ channel: 'chrome', headless: false,
  args: ['--window-size=1250,790', '--window-position=40,40'] });

async function captureBrowserView(url) {
  const browser = await launchDesktop();
  try {
    const page = await browser.newPage({ viewport: { width: fixture.width, height: fixture.height } });
    await page.goto(url, { timeout: 180000, waitUntil: 'domcontentloaded' });
    await page.waitForFunction(() => globalThis.__AGENT_TEST_LINKS__ && globalThis.__SETTLEMENT_DEBUG__,
      null, { timeout: 90000 });
    const { packet: { view, source } } = await page.evaluate(async () => {
      globalThis.__SETTLEMENT_DEBUG__.enterBootTestRun();
      return globalThis.__AGENT_TEST_LINKS__.capture();
    });
    const initial = await readJson('state.json');
    view.navigation = { mode: 'map', regionId: initial.civilization.capitalRegionId,
      regionSelectionActive: false, graphScope: 'civilization' };
    view.panels.vassalFlow = { selection: null, selectedIndex: null, recap: null };
    view.panels.tooltip = null;
    view.panels.menu = null;
    await writeJson('browser-view.json', { source, view });
  } finally {
    await browser.close();
  }
  console.log(`Captured browser view under ${output}`);
}

// Runs in the preview. Load the existing exported Pixi application so postrender
// proves the visible stage was drawn. A cursor change alone can precede drawing.
async function measureBrowser({ fixture, recordTrace }) {
  const { app } = await import('/src/views/ui-root-settlement-pixi.js');
  const debug = globalThis.__SETTLEMENT_DEBUG__;
  const ready = debug.getSnapshot();
  const bounds = ready.graph;
  const { phaseDurationSec, seasonDurationSec } = ready.gameConfig.settings.values;
  const moonPeriod = phaseDurationSec * 6;
  const year = seasonDurationSec * 4;
  const angle = (second, period) => (second % period) / period * 2 * Math.PI;
  const angles = second => ({ moon: angle(Math.max(0, second - 1), moonPeriod), season: angle(second, year) });
  const view = app.view;
  const pacingMs = [];
  const samples = [];
  let lastRender = null;
  let frame = 0;
  let pending = null;
  const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));
  const sameAngles = (first, second) =>
    Math.abs(first.moon - second.moon) < 1e-6 && Math.abs(first.season - second.season) < 1e-6;
  let previous = angles(fixture.warmup);
  for (const second of fixture.targets) {
    const current = angles(second);
    if (sameAngles(previous, current)) throw Error(`Calendar aliases consecutive targets at ${second}`);
    previous = current;
  }
  const observe = () => {
    const now = performance.now();
    if (lastRender != null) pacingMs.push(now - lastRender);
    lastRender = now;
    ++frame;
    if (!pending || pending.input == null) return;
    const wheel = debug.getTimeWheelSnapshot();
    if (!wheel.moon || !wheel.season ||
        !sameAngles({ moon: wheel.moon.rotation, season: wheel.season.rotation }, angles(pending.second))) return;
    const { second, resolve, input, frameBefore, index } = pending;
    pending = null;
    if (recordTrace) performance.mark(`n06b-drawn-${index}`);
    const result = { second, postRenderMs: now - input, frames: frame - frameBefore, visibleFrame: frame };
    requestAnimationFrame(() => resolve({ ...result, ms: performance.now() - input }));
  };
  const capture = event => {
    if (!pending || pending.input != null) return;
    pending.input = event.timeStamp;
    pending.frameBefore = frame;
    if (recordTrace) performance.mark(`n06b-input-${pending.index}`, { startTime: event.timeStamp });
  };
  const pointer = (type, second) => {
    const point = debug.getGraphClickPoint((second - bounds.minSec) / (bounds.maxSec - bounds.minSec));
    // PointerEvent preserves fractional coordinates at wide zoom, where two
    // adjacent seconds can be closer than one pixel. Pixi handles the actual event.
    view.dispatchEvent(new PointerEvent(type, {
      clientX: point.x, clientY: point.y,
      pointerId: 1, pointerType: 'mouse', isPrimary: true, button: type === 'pointermove' ? -1 : 0,
      buttons: type === 'pointerup' ? 0 : 1, bubbles: true,
    }));
  };
  const render = app.renderer.render;
  app.renderer.render = function (displayObject, ...options) {
    const result = render.call(this, displayObject, ...options);
    if (displayObject === app.stage) observe();
    return result;
  };
  view.addEventListener('pointermove', capture, { capture: true });
  try {
    if (!ready.worldMap.visible || ready.frontierSec !== 0 || ready.runner.baseSeed !== fixture.seed ||
        bounds.minSec !== 0 || bounds.maxSec !== fixture.timelineEnd) {
      throw Error('Browser atlas, timeline, or plot did not match fixture');
    }
    pointer('pointerdown', fixture.warmup);
    await sleep(1000);
    const warm = debug.getSnapshot();
    if (!warm.graph.isScrubbing || warm.runner.stateSec !== fixture.warmup) {
      throw Error(`Browser graph drag did not start: viewed ${warm.runner.stateSec}, graph ${warm.graph.scrubSec}`);
    }
    let lastMapRead = warm.worldMap.presentationReads;
    for (const [index, second] of fixture.targets.entries()) {
      const started = performance.now();
      const result = await new Promise((resolve, reject) => {
        const timeout = setTimeout(() => reject(Error(`Browser scrub timed out at ${second}`)), 5000);
        pending = {
          second, index, input: null,
          resolve: sample => { clearTimeout(timeout); resolve(sample); },
        };
        pointer('pointermove', second);
      });
      samples.push(result);
      // Leave the candidate frame's JS task and commit undisturbed. The exact
      // semantic oracle is deliberately outside the timed render callback.
      await sleep(30);
      const restored = debug.getSnapshot();
      if (restored.graph.scrubSec !== second || restored.runner.stateSec !== second ||
          restored.viewedSec !== second || restored.frontierSec !== 0 ||
          restored.worldMap.presentationReads <= lastMapRead) {
        throw Error(`Browser rendered an unexpected preview at ${second}`);
      }
      lastMapRead = restored.worldMap.presentationReads;
      await sleep(Math.max(0, fixture.intervalMs - (performance.now() - started)));
    }
    const final = debug.getSnapshot();
    if (final.frontierSec !== 0 || final.runner.timeline.actionCount !== ready.runner.timeline.actionCount) {
      throw Error('Browser scrub changed the opening timeline');
    }
    const rect = view.getBoundingClientRect();
    const gl = app.renderer.gl;
    const gpu = gl?.getExtension('WEBGL_debug_renderer_info');
    return { samples, pacingMs, timelineEnd: bounds.computedCoverageEndSec,
      width: window.innerWidth, height: window.innerHeight, dpr: window.devicePixelRatio,
      canvas: { width: rect.width, height: rect.height, outputWidth: view.width, outputHeight: view.height },
      gpu: gpu ? gl.getParameter(gpu.UNMASKED_RENDERER_WEBGL) : null };
  } finally {
    pending = null;
    view.removeEventListener('pointermove', capture, { capture: true });
    app.renderer.render = render;
    pointer('pointerup', fixture.targets.at(-1));
  }
}

async function browserRun(url, label, endpoint) {
  const body = await readFile(file('state.json'), 'utf8');
  const { source, view } = await readJson('browser-view.json');
  const capture = await createTestCapture({
    state: deserializeGameState(JSON.parse(body)), view, source, baseUrl: url,
  });
  assert.ok(capture.url, 'Fixture exceeded the browser test-link limit');
  const browser = endpoint ? await chromium.connectOverCDP(endpoint) : await launchDesktop();
  const context = endpoint ? browser.contexts()[0] : await browser.newContext({
    viewport: { width: fixture.width, height: fixture.height }, deviceScaleFactor: 1,
  });
  const page = await context.newPage();
  await page.bringToFront();
  const failures = [];
  page.on('pageerror', error => failures.push(error.message));
  const client = await context.newCDPSession(page);
  const recordTrace = process.env.N06B_TRACE !== '0';
  let result;
  try {
    if (endpoint) {
      const existing = await client.send('Page.getLayoutMetrics');
      const width = Number(process.env.N06B_WIDTH ?? existing.cssLayoutViewport.clientWidth);
      const height = Number(process.env.N06B_HEIGHT ?? existing.cssLayoutViewport.clientHeight);
      assert.ok(width >= 640 && height >= 360 && width > height, 'Rotate Chrome to landscape and set the matched viewport');
      await client.send('Emulation.setDeviceMetricsOverride', { width, height, deviceScaleFactor: 1, mobile: false,
        screenOrientation: { type: 'landscapePrimary', angle: 90 } });
    }
    await page.goto(capture.url, { timeout: 180000, waitUntil: 'domcontentloaded' });
    const build = await page.evaluate(() => JSON.parse(document.getElementById('game-build-info').textContent));
    assert.equal(build.build, source.build, 'Re-capture the browser view for this LAN preview');
    if (endpoint) {
      await page.waitForFunction(() => globalThis.__AGENT_TEST_LINKS__ ||
        document.querySelector('[data-testid="test-link-display-full"]'), null, { timeout: 90000 });
      const full = page.getByTestId('test-link-display-full');
      if (await full.isVisible()) {
        await full.click();
        await page.waitForFunction(() => globalThis.__AGENT_TEST_LINKS__ ||
          document.querySelector('[data-testid="test-link-display-continue"]')?.hidden === false,
        null, { timeout: 90000 });
        const landscape = page.getByTestId('test-link-display-continue');
        if (await landscape.isVisible()) await landscape.click();
      }
    }
    await page.waitForFunction(({ timelineEnd }) => {
      const d = globalThis.__SETTLEMENT_DEBUG__;
      if (!d) return false;
      const s = d.getSnapshot();
      return globalThis.__AGENT_TEST_LINKS__?.getStatus().phase === 'ready' &&
        s.worldMap?.visible && s.worldMap.illustratedTerrain.ready && s.graph?.revealedCoverageEndSec === timelineEnd &&
        s.graph.computedCoverageEndSec === timelineEnd &&
        !s.graph.forecastRevealPlayheadFollowEnabled;
    }, fixture, { timeout: endpoint ? 300000 : 180000, polling: 350 });
    await delay(400);
    if (recordTrace) await client.send('Tracing.start', {
      categories: 'blink.user_timing,devtools.timeline,benchmark', transferMode: 'ReturnAsStream',
    });
    result = await page.evaluate(measureBrowser, { fixture, recordTrace });
    if (recordTrace) {
      await delay(500);
      const completed = new Promise(resolve => client.once('Tracing.tracingComplete', resolve));
      await client.send('Tracing.end');
      const { stream } = await completed;
      const trace = await open(file(`${label}-trace.json`), 'w');
      try {
        while (true) {
          const chunk = await client.send('IO.read', { handle: stream });
          await trace.write(Buffer.from(chunk.data, chunk.base64Encoded ? 'base64' : 'utf8'));
          if (chunk.eof) break;
        }
      } finally {
        await trace.close();
        await client.send('IO.close', { handle: stream });
      }
      const timings = presentationSamples(await readFile(file(`${label}-trace.json`), 'utf8'), fixture.targets.length);
      result.samples = result.samples.map((sample, index) => ({ ...sample, ...timings[index] }));
    }
    assert.deepEqual(result.samples.map(sample => sample.second), fixture.targets);
    assert.equal(result.timelineEnd, fixture.timelineEnd);
    if (!endpoint) assert.deepEqual([result.width, result.height], [fixture.width, fixture.height]);
    assert.deepEqual(failures, []);
    const browserSession = await browser.newBrowserCDPSession();
    const { processInfo } = await browserSession.send('SystemInfo.getProcessInfo');
    await browserSession.detach();
    result.memory = !endpoint && process.platform === 'win32' ? windowsMemory(processInfo) : { processes: processInfo };
    if (endpoint && process.env.N06B_ADB && process.env.N06B_SERIAL) {
      const meminfo = execFileSync(process.env.N06B_ADB, ['-s', process.env.N06B_SERIAL,
        'shell', 'dumpsys', 'meminfo', 'com.android.chrome'], { windowsHide: true });
      await writeFile(file(`${label}-meminfo.txt`), meminfo);
    }
    await page.screenshot({ path: file(`${label}.png`) });
    await writeJson(`${label}.json`, { ...result, build, stateSha256: sha256(body), browser: browser.version() });
  } catch (error) {
    const status = await page.evaluate(() => {
      const s = globalThis.__SETTLEMENT_DEBUG__?.getSnapshot();
      return { ready: !!s, viewport: [innerWidth, innerHeight], frontier: s?.frontierSec, viewed: s?.viewedSec,
        artwork: s?.worldMap?.illustratedTerrain?.ready, atlasSecond: s?.worldMap?.illustratedTerrain?.viewedSec,
        testLink: globalThis.__AGENT_TEST_LINKS__?.getStatus(),
        graph: s?.graph && { min: s.graph.minSec, max: s.graph.maxSec, computed: s.graph.computedCoverageEndSec,
          revealed: s.graph.revealedCoverageEndSec, following: s.graph.forecastRevealPlayheadFollowEnabled },
        forecast: s?.forecastStatus, menu: document.getElementById('game-menu')?.innerText.slice(0, 300) };
    }).catch(() => null);
    await writeJson(`${label}-failure.json`, { failures, status, error: error.message });
    throw error;
  } finally {
    await page.close();
    await browser.close();
  }
  console.log(`${label}: ${result.samples.length} exact restores under ${output}`);
}

if (command === 'prepare') await prepare();
else if (command === 'browser-view' && args.length === 1) await captureBrowserView(...args);
else if (command === 'browser' && args.length >= 2) await browserRun(...args);
else if (command === 'pixel-native' && args.length === 3) await pixelNative(...args);
else if (command === 'summary') await summarize();
else throw Error('Use prepare, browser-view PREVIEW_URL, browser PREVIEW_URL LABEL [ANDROID_CDP_ENDPOINT], pixel-native ADB SERIAL LABEL, or summary');
