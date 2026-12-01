#!/usr/bin/env node
// Splits a signed APK into content-addressed pieces so a phone can rebuild it
// from the APKs and overlay files it already has, downloading only the rest.
//
//   node apk-recipe.mjs <apk> <objects-dir>
//
// Writes every piece, the glue blob and the recipe into <objects-dir> as
// objects/<sha256> (skipping ones already there) and prints
//   { "recipe": "<sha>", "objects": { "<sha>": <bytes>, ... } }
//
// Recipe (format waffle-apk-recipe, version 1):
//   { sha, size, glue: { sha, size }, parts: [ [glueBytes] | [sha, size, crc32] ] }
// Parts are in file order. [n] takes the next n bytes of the glue blob (local
// headers, alignment padding, small entries, the signing block and the central
// directory). [sha, size, crc32] is one entry's stored or deflated bytes,
// exactly as they appear in the APK, so the rebuilt file is byte-identical and
// keeps its signature. The phone checks every piece and the whole APK.
// Node built-ins only.

import { createHash } from "node:crypto";
import { existsSync, readFileSync, renameSync, writeFileSync } from "node:fs";
import path from "node:path";

const [apkPath, objects] = process.argv.slice(2);
if (!apkPath || !objects) throw new Error("usage: node apk-recipe.mjs <apk> <objects-dir>");

// Entries smaller than this ride in the glue blob: fewer requests, and the
// glue is small and compresses well.
const SMALL = 32 * 1024;
const apk = readFileSync(apkPath);
const sha256 = (bytes) => createHash("sha256").update(bytes).digest("hex");

function endOfCentralDirectory() {
  for (let at = apk.length - 22; at >= Math.max(0, apk.length - 22 - 65535); at--) {
    if (apk.readUInt32LE(at) === 0x06054b50) return at;
  }
  throw new Error(`${apkPath}: no zip end record`);
}

const end = endOfCentralDirectory();
const count = apk.readUInt16LE(end + 10);
let at = apk.readUInt32LE(end + 16);
const entries = [];
for (let i = 0; i < count; i++) {
  if (apk.readUInt32LE(at) !== 0x02014b50) throw new Error(`${apkPath}: bad central directory entry ${i}`);
  const crc = apk.readUInt32LE(at + 16);
  const size = apk.readUInt32LE(at + 20);
  const nameLength = apk.readUInt16LE(at + 28);
  const extraLength = apk.readUInt16LE(at + 30);
  const commentLength = apk.readUInt16LE(at + 32);
  const local = apk.readUInt32LE(at + 42);
  if (size === 0xffffffff || local === 0xffffffff) throw new Error(`${apkPath}: zip64 is not supported`);
  if (apk.readUInt32LE(local) !== 0x04034b50) throw new Error(`${apkPath}: bad local header ${i}`);
  const start = local + 30 + apk.readUInt16LE(local + 26) + apk.readUInt16LE(local + 28);
  entries.push({ start, size, crc });
  at += 46 + nameLength + extraLength + commentLength;
}
entries.sort((a, b) => a.start - b.start);

const written = {};
function put(bytes) {
  const hash = sha256(bytes);
  const target = path.join(objects, hash);
  if (!existsSync(target)) {
    writeFileSync(`${target}.${process.pid}.tmp`, bytes);
    renameSync(`${target}.${process.pid}.tmp`, target);
  }
  written[hash] = bytes.length;
  return hash;
}

const glue = [];
const parts = [];
let cursor = 0;
let pending = 0;
const flushGlue = () => {
  if (pending) parts.push([pending]);
  pending = 0;
};
for (const entry of entries) {
  if (entry.size < SMALL) continue;
  if (entry.start < cursor) throw new Error(`${apkPath}: overlapping entries`);
  glue.push(apk.subarray(cursor, entry.start));
  pending += entry.start - cursor;
  flushGlue();
  const bytes = apk.subarray(entry.start, entry.start + entry.size);
  parts.push([put(bytes), entry.size, entry.crc]);
  cursor = entry.start + entry.size;
}
glue.push(apk.subarray(cursor));
pending += apk.length - cursor;
flushGlue();

const glueBytes = Buffer.concat(glue);
const recipe = {
  format: "waffle-apk-recipe",
  version: 1,
  sha: sha256(apk),
  size: apk.length,
  glue: { sha: put(glueBytes), size: glueBytes.length },
  parts,
};
const recipeSha = put(Buffer.from(JSON.stringify(recipe)));
process.stdout.write(JSON.stringify({ recipe: recipeSha, objects: written }));
