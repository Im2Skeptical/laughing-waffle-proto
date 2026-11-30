import { createReadStream, lstatSync, readdirSync, statSync } from 'node:fs';
import { createServer } from 'node:http';
import { isIPv4 } from 'node:net';
import { networkInterfaces } from 'node:os';
import { basename, join } from 'node:path';

const [apk, version, commit, timestamp, abi, portArgument, preferredAddress, devApk, casesDirectory] = process.argv.slice(2);
const port = Number(portArgument);
const shortCommit = commit?.slice(0, 12);
const builtAt = new Date(timestamp);
const filename = apk && basename(apk);
const buildName = `Laughing-Waffle-${version}-${shortCommit}`;
const localBuild = filename === `${buildName}-local-${abi}.apk`;
const devFilename = devApk && basename(devApk);
if (!/^\d+\.\d+\.\d+$/.test(version) || !/^(?:[0-9a-f]{40}|[0-9a-f]{64})$/.test(commit)
    || !['arm64-v8a', 'x86_64'].includes(abi) || Number.isNaN(builtAt.getTime())
    || !Number.isInteger(port) || port < 1024 || port > 65535
    || (!localBuild && filename !== `${buildName}-${abi}.apk`)
    || Boolean(devApk) !== Boolean(casesDirectory)
    || (devApk && devFilename !== filename.replace(/\.apk$/, '-dev.apk'))) {
  throw new Error('Start the phone install server through phone-build.ps1.');
}

function packageInfo(path) {
  const info = statSync(path);
  if (!info.isFile() || !info.size) throw new Error('The APK is missing or empty.');
  return { path, bytes: info.size, filename: basename(path) };
}

const packages = [packageInfo(apk)];
if (devApk) packages.push(packageInfo(devApk));
const utc = builtAt.toISOString().replace('T', ' ').slice(0, 19) + ' UTC';
const caseName = /^[a-zA-Z0-9_-][a-zA-Z0-9_.-]{0,100}\.waffle-case\.json$/;
const maxCaseBytes = 8 * 1024 * 1024;
const caseMime = 'application/vnd.waffle.case+json';

function lanOrigin(request) {
  const host = request.headers.host;
  const address = host?.split(':')[0];
  if (!isIPv4(address ?? '') || host !== `${address}:${port}`) return null;
  const [first, second] = address.split('.').map(Number);
  if (!(first === 10 || (first === 172 && second >= 16 && second <= 31) || (first === 192 && second === 168))) return null;
  // The emulator aliases its host loopback to 10.0.2.2.
  if (request.socket.localAddress !== address &&
      !(address === '10.0.2.2' && request.socket.localAddress === '127.0.0.1')) return null;
  return `http://${host}`;
}

function availableCase(name) {
  if (!casesDirectory || !caseName.test(name)) return null;
  const path = join(casesDirectory, name);
  const info = lstatSync(path, { throwIfNoEntry: false });
  return info?.isFile() && info.size && info.size <= maxCaseBytes ? { path, bytes: info.size } : null;
}

function renderCases(request) {
  if (!devApk) return '';
  const names = readdirSync(casesDirectory).filter(availableCase).sort();
  const origin = lanOrigin(request);
  const rows = names.map(name => {
    const label = name.replace(/\.waffle-case\.json$/, '');
    if (!origin) return `<li>${label}</li>`;
    const source = encodeURIComponent(`${origin}/cases/${name}`);
    const link = `intent://case?src=${source}#Intent;scheme=waffle-dev;package=org.waffle.nativedemo.dev;end`;
    return `<li>${label} <a class="case-link" href="${link}" aria-label="Open ${label} on phone">Open on phone</a></li>`;
  }).join('');
  const help = origin ? 'Install the Development APK before opening a case.'
    : 'Use this page’s private LAN address on your phone to open a case.';
  return `<section><h2>Developer cases</h2><p>${help}</p><ul>${rows}</ul></section>`;
}

function renderPage(request) {
  const downloads = packages.map(({ filename, bytes }, index) =>
    `<a href="/${filename}" download>${index ? 'Download Development APK' : 'Download APK'}</a>
    <small>${abi} · ${Math.ceil(bytes / (1024 * 1024))} MiB</small>`).join('');
  return `<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Install Laughing Waffle</title>
<style>
  :root { color-scheme: dark; font: 17px/1.55 system-ui, sans-serif; }
  body { margin: 0; background: #171510; color: #f3ebda; }
  main { max-width: 36rem; margin: auto; padding: 2rem 1.25rem; }
  h1 { margin: 0 0 1rem; line-height: 1.2; }
  dl { display: grid; grid-template-columns: auto 1fr; gap: .25rem .85rem; }
  dt, small { color: #d1c2a9; }
  dd { margin: 0; }
  a { display: block; margin-top: 1.5rem; padding: .9rem 1rem; border-radius: .4rem;
      background: #e3bd7c; color: #23190d; font-weight: bold; text-align: center; }
  a:active { background: #f0d5a6; }
  a:focus-visible { outline: 3px solid #fff; outline-offset: 4px; }
  small { display: block; text-align: center; margin-top: .4rem; }
  ol { padding-left: 1.4rem; }
  li { margin: .65rem 0; }
  .case-link { display: inline-block; margin: 0 0 0 .5rem; padding: .35rem .55rem; }
</style>
<main>
  <h1>Install Laughing Waffle</h1>
  <dl>
    <dt>Version</dt><dd>${version}</dd>
    <dt>Commit</dt><dd><code title="${commit}">${shortCommit}</code>${localBuild ? ' + local changes' : ''}</dd>
    <dt>Built</dt><dd><time datetime="${builtAt.toISOString()}">${utc}</time></dd>
  </dl>
  ${downloads}
  <ol>
    <li>Open the downloaded APK from your browser’s Downloads.</li>
    <li>On your first install, Android may ask for permission. Tap <strong>Settings</strong>,
      enable <strong>Allow from this source</strong>, then go back and tap <strong>Install</strong>.</li>
    <li>To update, leave the existing game installed and tap <strong>Update</strong>.
      The update keeps your saves. Open the game and check the version on the title screen.</li>
  </ol>
  ${renderCases(request)}
</main>
</html>
`;
}

function sendFile(request, response, path, headers) {
  response.writeHead(200, headers);
  if (request.method === 'HEAD') {
    response.end();
    return;
  }
  const stream = createReadStream(path);
  stream.on('error', () => response.destroy());
  response.on('close', () => stream.destroy());
  stream.pipe(response);
}

const server = createServer((request, response) => {
  response.setHeader('Cache-Control', 'no-store');
  response.setHeader('X-Content-Type-Options', 'nosniff');
  if (!['GET', 'HEAD'].includes(request.method)) {
    response.writeHead(405, { Allow: 'GET, HEAD' }).end();
  } else if (request.url === '/' || request.url === '/index.html') {
    const page = renderPage(request);
    response.writeHead(200, {
      'Content-Type': 'text/html; charset=utf-8',
      'Content-Length': Buffer.byteLength(page),
      'Content-Security-Policy': "default-src 'none'; style-src 'unsafe-inline'; base-uri 'none'; frame-ancestors 'none'",
    }).end(request.method === 'HEAD' ? undefined : page);
  } else {
    const download = packages.find(({ filename }) => request.url === `/${filename}`);
    const fixture = request.url.startsWith('/cases/') && lanOrigin(request) && availableCase(request.url.slice(7));
    if (download) {
      sendFile(request, response, download.path, {
        'Content-Type': 'application/vnd.android.package-archive',
        'Content-Disposition': `attachment; filename="${download.filename}"`,
        'Content-Length': download.bytes,
      });
    } else if (fixture) {
      sendFile(request, response, fixture.path, { 'Content-Type': caseMime, 'Content-Length': fixture.bytes });
    } else response.writeHead(404).end();
  }
});

server.on('error', error => {
  console.error(error.code === 'EADDRINUSE'
    ? `Port ${port} is in use. Stop the other server or run phone-build.ps1 with -Port.`
    : error.message);
  process.exitCode = 1;
});
server.listen(port, '0.0.0.0', () => {
  const addresses = Object.entries(networkInterfaces()).flatMap(([name, entries]) => entries
    .filter(({ family, internal, address }) => family === 'IPv4' && !internal && !address.startsWith('169.254.'))
    .map(({ address }) => ({ address, name })));
  addresses.sort((a, b) => Number(b.address === preferredAddress) - Number(a.address === preferredAddress));
  if (addresses.length) {
    console.log('Open on your phone on the same network:');
    for (const { address, name } of addresses) console.log(`  http://${address}:${port}/ (${name})`);
  } else {
    console.log(`No LAN IPv4 address found. Local address: http://127.0.0.1:${port}/`);
  }
  console.log('Press Ctrl+C to stop.');
});
