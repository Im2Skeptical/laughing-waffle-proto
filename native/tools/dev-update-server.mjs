#!/usr/bin/env node
// Serves builds published by `phone.ps1 -Lane publish` to the Laughing Waffle Dev app.
// Node built-ins only, so a copy can run from the store without a checkout.
//
//   node dev-update-server.mjs [--store <dir>] [--port 5190] [--log <file>]
//
// dev-update-server.ps1 runs it in the foreground or installs it as a logon task.
//
// Store layout (default %LOCALAPPDATA%\WaffleDev):
//   key.txt           shared key; dev APKs send it as X-Waffle-Key
//   slots/<slot>.json one published build per branch
//   retired-slots/   unpublished manifests, ignored when serving builds
//   objects/<sha256>  content-addressed files, APK pieces and recipes, shared by every slot
//   objects/<sha256>.gz  gzip copies made on first request
//
// Routes (all except /health need the key):
//   GET /health
//   GET /v1/slots            summaries, newest first
//   GET /v1/slots/<slot>     full manifest
//   GET /v1/objects/<sha256> bytes (gzip when the client accepts it and it helps)

import { createReadStream, createWriteStream } from "node:fs";
import { readFile, readdir, rename, stat, unlink, writeFile } from "node:fs/promises";
import { createServer } from "node:http";
import os from "node:os";
import path from "node:path";
import { pipeline } from "node:stream/promises";
import { timingSafeEqual } from "node:crypto";
import { createGzip } from "node:zlib";

const args = process.argv.slice(2);
const option = (name, fallback) => {
  const index = args.indexOf(`--${name}`);
  return index >= 0 && args[index + 1] ? args[index + 1] : fallback;
};
const store = path.resolve(option("store",
  path.join(process.env.LOCALAPPDATA ?? path.join(os.homedir(), ".local", "share"), "WaffleDev")));
const port = Number(option("port", "5190"));
const key = (await readFile(path.join(store, "key.txt"), "utf8")).trim();
if (key.length < 16) throw new Error(`No key in ${path.join(store, "key.txt")}; run phone.ps1 -Lane publish first.`);

const logFile = option("log", "");
const logStream = logFile ? createWriteStream(logFile, { flags: "a" }) : null;
const log = (message) => {
  const line = `${new Date().toISOString()} ${message}`;
  if (logStream) logStream.write(`${line}\n`);
  else console.log(line);
};
const sha = /^[0-9a-f]{64}$/;
const slotName = /^[A-Za-z0-9._-]{1,120}$/;
const compressing = new Map();

function authorized(request) {
  const given = Buffer.from(String(request.headers["x-waffle-key"] ?? ""));
  const expected = Buffer.from(key);
  return given.length === expected.length && timingSafeEqual(given, expected);
}

function sendJson(response, status, value) {
  const body = Buffer.from(JSON.stringify(value));
  response.writeHead(status, { "Content-Type": "application/json", "Content-Length": body.length, "Cache-Control": "no-store" });
  response.end(body);
}

async function readSlot(name) {
  return JSON.parse(await readFile(path.join(store, "slots", `${name}.json`), "utf8"));
}

async function listSlots() {
  let names = [];
  try { names = await readdir(path.join(store, "slots")); } catch { return []; }
  const slots = [];
  for (const file of names.filter((name) => name.endsWith(".json"))) {
    try {
      const slot = await readSlot(file.slice(0, -5));
      slots.push({
        slot: slot.slot, branch: slot.branch, revision: slot.revision, appVersion: slot.appVersion,
        title: slot.title, note: slot.note, dirty: slot.dirty ?? String(slot.revision).endsWith("+dirty"),
        publishedAt: slot.publishedAt,
        lanes: Object.fromEntries(Object.entries(slot.lanes).map(([lane, value]) => [lane, { hash: value.hash }])),
        ...(slot.player ? { player: { sha: slot.player.sha, versionCode: slot.player.versionCode } } : {}),
      });
    } catch (error) { log(`skipping slot ${file}: ${error.message}`); }
  }
  return slots.sort((a, b) => String(b.publishedAt).localeCompare(String(a.publishedAt)));
}

// Compressed copies are written once beside the object and reused. Only kept
// when they save at least a tenth; PNG/WebP art usually does not.
const exists = (file) => stat(file).then(() => true, () => false);

async function gzipPath(file) {
  const target = `${file}.gz`;
  const skipped = `${file}.nogz`;
  if (await exists(target)) return target;
  if (await exists(skipped)) return null;
  if (!compressing.has(file)) {
    compressing.set(file, (async () => {
      const temporary = `${target}.${process.pid}.tmp`;
      await pipeline(createReadStream(file), createGzip({ level: 6 }), createWriteStream(temporary));
      const [plain, packed] = await Promise.all([stat(file), stat(temporary)]);
      if (packed.size > plain.size * 0.9) {
        await writeFile(skipped, "");
        await unlink(temporary);
        return null;
      }
      await rename(temporary, target);
      return target;
    })().finally(() => compressing.delete(file)));
  }
  return compressing.get(file);
}

async function sendObject(request, response, hash) {
  const file = path.join(store, "objects", hash);
  let info;
  try { info = await stat(file); } catch { return sendJson(response, 404, { error: "no such object" }); }
  const acceptsGzip = /\bgzip\b/.test(String(request.headers["accept-encoding"] ?? ""));
  const packed = acceptsGzip ? await gzipPath(file) : null;
  const source = packed ?? file;
  const size = packed ? (await stat(packed)).size : info.size;
  response.writeHead(200, {
    "Content-Type": "application/octet-stream",
    "Content-Length": size,
    "Cache-Control": "no-store",
    ...(packed ? { "Content-Encoding": "gzip" } : {}),
    "X-Waffle-Size": info.size,
  });
  if (request.method === "HEAD") return response.end();
  await pipeline(createReadStream(source), response);
}

const server = createServer(async (request, response) => {
  const url = new URL(request.url ?? "/", "http://local");
  const started = Date.now();
  try {
    if (url.pathname === "/health") return sendJson(response, 200, { ok: true });
    if (!authorized(request)) return sendJson(response, 403, { error: "missing or wrong X-Waffle-Key" });
    if (request.method !== "GET" && request.method !== "HEAD") return sendJson(response, 405, { error: "GET only" });
    const parts = url.pathname.split("/").filter(Boolean);
    if (parts.length === 2 && parts[0] === "v1" && parts[1] === "slots") return sendJson(response, 200, { slots: await listSlots() });
    if (parts.length === 3 && parts[0] === "v1" && parts[1] === "slots" && slotName.test(parts[2])) {
      try { return sendJson(response, 200, await readSlot(parts[2])); } catch { return sendJson(response, 404, { error: "no such slot" }); }
    }
    if (parts.length === 3 && parts[0] === "v1" && parts[1] === "objects" && sha.test(parts[2])) {
      return await sendObject(request, response, parts[2]);
    }
    return sendJson(response, 404, { error: "not found" });
  } catch (error) {
    log(`error ${url.pathname}: ${error.stack ?? error}`);
    if (!response.headersSent) sendJson(response, 500, { error: "server error" });
    else response.destroy();
  } finally {
    if (url.pathname !== "/health") log(`${request.socket.remoteAddress} ${request.method} ${url.pathname} ${response.statusCode} ${Date.now() - started}ms`);
  }
});

server.listen(port, "0.0.0.0", () => log(`Laughing Waffle Dev updates on port ${port}, store ${store}`));
