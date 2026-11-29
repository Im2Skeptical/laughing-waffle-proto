// Preload for the existing settlement-entry probe on Windows. Sample only
// after its openingComplete mark so memory collection follows the timing.
import { execFileSync } from 'node:child_process';
import { writeFileSync } from 'node:fs';
import { chromium } from 'playwright';

const launch = chromium.launch.bind(chromium);
chromium.launch = async (...options) => {
  const browser = await launch(...options);
  const newPage = browser.newPage.bind(browser);
  browser.newPage = async (...options) => {
    const page = await newPage(...options);
    // Let the existing probe finish its normal opening during shared builds.
    const setDefaultTimeout = page.setDefaultTimeout.bind(page);
    page.setDefaultTimeout = timeout => setDefaultTimeout(Math.max(timeout, 180_000));
    const output = `artifacts/n06a/${process.argv[2]}-atlas-memory.json`;
    const errors = [];
    const marks = {};
    page.on('pageerror', error => errors.push(error.message));
    page.on('console', message => {
      if (message.type() === 'error') errors.push(message.text());
    });
    const close = browser.close.bind(browser);
    let sampled = false;
    browser.close = async (...options) => {
      try {
        if (!sampled) {
          const status = await page.evaluate(() => ({
            shell: document.querySelector('[data-testid=game-menu]')?.innerText.slice(0, 1000),
            opening: globalThis.__SETTLEMENT_DEBUG__?.getSnapshot()?.opening?.phase,
          }));
          writeFileSync(output, JSON.stringify({ status, errors: errors.slice(0, 12) }, null, 2));
        }
      } finally {
        await close(...options);
      }
    };
    const evaluate = page.evaluate.bind(page);
    page.evaluate = async (fn, arg) => {
      const result = await evaluate(fn, arg);
      if (['new', 'entered', 'openingComplete'].includes(arg)) marks[arg] = result;
      if (arg !== 'openingComplete') return result;

      const session = await browser.newBrowserCDPSession();
      const { processInfo } = await session.send('SystemInfo.getProcessInfo');
      await session.detach();
      const ids = processInfo.map(({ id }) => id).filter(Number.isSafeInteger);
      const command = `@(Get-Process -Id ${ids.join(',')} -ErrorAction SilentlyContinue |` +
        ' Select-Object Id,WorkingSet64,PrivateMemorySize64) | ConvertTo-Json -Compress';
      const counters = JSON.parse(execFileSync('powershell.exe',
        ['-NoProfile', '-Command', command], { encoding: 'utf8', windowsHide: true }));
      const processes = processInfo.map(({ id, type }) => ({
        id, type, counters: [counters].flat().find(row => row.Id === id) ?? null,
      }));
      writeFileSync(output,
        JSON.stringify({ browser: browser.version(), marks, processes }, null, 2));
      sampled = true;
      return result;
    };
    return page;
  };
  return browser;
};
