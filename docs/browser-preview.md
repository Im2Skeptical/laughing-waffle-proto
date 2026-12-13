# Browser reference and diagnostics

Start with [the local preview](development-workflow.md#local-preview-default).
This guide covers only the frozen browser build. Use the [native runbook](../native/README.md)
for the Windows game, Android APK and phone cases.

## Graphics and performance starts

Minimal graphics: append `?dev=1` to the preview URL (before any `#` route).
This loads shared resource/Stock/clock icons but skips illustration atlases and
terrain baking, retaining the full New Game,
map, Practices, saves and simulation with polygon terrain and fallback symbols.
Omit the query for the illustrated game. Developer tools > New game in performance
mode starts directly in the separate `performance-dev` save (replaced by each
new performance start). Continue performance game resumes it; slots 1-3 stay
separate. The adjacent Random seed checkbox defaults off. When checked, every
new performance game uses fresh entropy and computes its opening forecast on the
device before entry. It retains the regular-game setup, ignoring custom profiles,
edited cards and the ordinary New game seed override. The choice is remembered;
`&seed=random` selects it in a direct performance URL. Unticked (or
`&seed=prepared`), each new start chooses uniformly among five prepared seeds:
123, 1867, 99117, 424242 and 2026. A numeric `&seed=123` (or another seed from
that pool) pins a direct launch for repeatable debugging. Continue always keeps
the saved world's seed. The adjacent
Load artwork progressively checkbox defaults on: card
art and other atlases upload in batches after entry, then terrain prepares
cooperatively. Stubs stay visible until everything is ready: the top-right Dev
seal shows a tick. Tap it to reveal the prepared graphics together; holding still
opens the workshop. Turn it off to retain
stubs (`?dev=1&perf=1&art=0`). A direct performance URL resumes its Dev save
when available; add `&launch=new` for a fresh start. Each prepared regular-game
seed loads its own forecast, summaries and scrub anchors; entry downloads only
the chosen seed's file. `npm start` and `npm run build` regenerate the five files
when simulation sources, the seed pool or its recipe change; UI-only edits reuse
them. Custom profiles and edited cards use ordinary New
Game outside performance-start mode. The bake uses every official simulation tick;
saves, later actions and replay use the normal engine.

## Interrupted New Game loading

Switching apps, locking the phone, or browser freeze suspends opening simulation
without cancelling entry. Returning resumes from accepted forecast coverage;
foreground-only deadlines still detect a genuinely stalled worker. Continue's
save-replay deadline also excludes background suspension. No wake lock is used.

New Game stores one replaceable opening checkpoint in IndexedDB's `settings`
store, outside save slots. It captures the initial world, every computed summary,
retained anchors and the continuation tail, at most every five foreground
seconds while progressing, plus initialization, suspension and completion.
Writes are atomic and periodic writes do not overlap. A reload reuses compatible
work when preparing New Game; choose the destination slot again. Graphics may
need rebuilding. Compatibility requires the exact embedded build fingerprint and
launch settings. Back/settings changes discard preparation; Retry retains it.
The checkpoint remains through scene installation and first-save failures, then
clears after a successful initial save (including a save retry). Denied storage,
quota errors or damaged checkpoints fall back to ordinary loading. Browser
storage eviction can still remove checkpoints.
Save cleanup targets the checkpoint identity captured for that opening, so a
completed save cannot delete a later preparation's checkpoint.

Run `npm run test:loading-recovery` for the deterministic/IndexedDB checks and
the real-menu phone visibility and browser-reload regression probes. On a phone,
start New Game, switch apps/lock for a minute, return and check entry completes
without Retry. For process-loss recovery, reload during forecast preparation,
then choose New Game and a slot: forecast preparation resumes from the last
committed checkpoint with the same world. Artwork preparation may run again.

## Live graphics experiments

Hold the top-right Dev seal, then choose **Graphics**, or open the menu's
**Developer tools > Graphics experiments**. Fog, Clouds, Cloud shadows,
Atmospheric wisps and Water animation can be toggled independently. Changes
apply at the held second; close tools and scrub the same interval to compare.
**All effects off** and **Restore defaults** make repeat comparisons easy.
All five default on; choices persist in this browser/origin under
`full-map.dev.graphics`, outside game saves and launch profiles.

Clouds and shadows share a pass; disable both to skip that pass. Disabling all
four atmosphere effects hides the sky overlay and skips its renderer. Water off
uses a fixed absolute phase (second zero), reusing the image while scrubbing and
refreshing it when the camera window changes. Terrain, towns, roads and gameplay
remain visible. Minimal graphics mode has no illustrated effects to toggle;
progressive artwork uses these choices once revealed. These are experiment
controls, not measured mobile defaults or a phone frame-rate guarantee.

Run `node scripts/graphics-options-test.mjs` for preference contracts and
`node scripts/graphics-options-browser-probe.mjs` for phone-sized controls,
paused updates, skipped animation passes, still-water panning and pixel-exact
restoration after toggling and rewinding.

## Selective artwork caching

Both previews and Pages embed a pinned artwork manifest in HTML and expose
`artwork-manifest.json` for fresh polling every 30 seconds and on tab visibility.
Cards, Regions, and Frames/icons/shared chrome have separate notice revisions.
These revisions never enter resource URLs: each runtime image has its own SHA-256
path under `artwork/`. Changing code, docs, or an unpacked source painting cannot
invalidate unchanged runtime art. Repack source paintings before expecting a card
art update. Atlas JSON paths include their dependency closure, with rewritten
image and linked multipack paths; changing one packed image reuses the other
images while refreshing the affected JSON references. Runtime regional JSON and
images are individually addressed too. Keep new runtime atlas groups registered
in `scripts/artwork-manifest.mjs`, with their appropriate category.

The existing build badge shows `Artwork updated: Cards` (or the affected
categories). `Save & reload` pauses through the game menu, waits for the session
save, and only reloads on success. Continue or another game entry cancels a
pending reload, even if the player returns to the menu before saving finishes.
Failed saves and unfinished entry keep the page open. A normal browser reload applies the embedded new manifest. Neither action
clears IndexedDB, preferences, browser caches, or unrelated origin data. Minimal
graphics still requests only shared icons; progressive art keeps the page's
original URLs until reload and retains its explicit reveal step.

The LAN server gives content URLs `max-age=31536000, immutable` and supports ETag
revalidation; code, workers, HTML and polling metadata stay `no-store`. Its
`artifacts/artwork-cache` retains old snapshots so already open pages can finish
deferred loads. Pages publishes the current snapshot as ordinary static files;
its hosting cache policy applies (observed `max-age=600` with ETag/Last-Modified),
so expired resources can revalidate instead of transferring image payloads.
Pages app/CSS/worker filenames remain hashed by the existing build. Pixi remains
on its version-pinned CDN URL. No service worker, offline shell, or engine change
is introduced. Caches are per origin: changing preview hostname or port is cold.
Network reuse does not eliminate image decoding, GPU upload, or terrain baking.
Browser eviction still applies: incognito memory caches may refuse the existing
card atlas pages larger than 10 MB; a normal persistent Chromium profile retained
all runtime images in the cache probe.

Run `npm run test:artwork-cache` for changed-file, category, multipack, pinned-load
and reload-gating contracts. `node scripts/artwork-cache-browser-probe.mjs <URL>`
checks real cold/warm transfers and graphics modes; results go to
`artifacts/artwork-cache/`. Add `--pages` to exercise `dist/` under a nested
Pages-style base URL. Use `npm run verify` for the required full checks.
