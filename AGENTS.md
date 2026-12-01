# Agent Instructions

Local instructions for agents working in this repo.

## Project context
- Always read `ai/ai-context.md` (invariants and schema numbers).
- Native successor work (C++/SDL3/RmlUi): read [native/AGENTS.md](native/AGENTS.md)
  and its start/resume sequence. Keep the browser game independently runnable.
- Performance work, including hillclimbs: follow the shared
  [browser/native handoff](native/README.md#performance-handoff-between-runtimes)
  so findings inform both runtimes.
- New card proposals or playable Practices/Structures use
  [add-gamepiece](.agents/skills/add-gamepiece/SKILL.md), which routes design,
  implementation and artwork through the shared workflow.
- Before proposing or changing gameplay rules, gamepiece behavior, balance,
  progression or projection behavior, read [game design](docs/game-design.md).
  It governs gameplay direction; subsystem docs describe current behavior and
  milestone docs define implementation coverage and scope.
- Before proposing or changing layouts, interactions, UI copy or art direction,
  read [aesthetic and UX guidance](docs/aesthetic-ux-design.md).
- Illustration requests for a Practice, Structure, or gamepiece card (including
  "please generate a new illustration for the observation practice") must read
  [illustrate-gamepiece](.agents/skills/illustrate-gamepiece/SKILL.md) before
  writing a generation prompt or choosing reference art. This also applies when
  creating a card needs new artwork. The user need not name a skill or restate
  the art direction.
- When a routing skill applies, read that skill first and follow it:
  `add-gamepiece`, `change-view`, `change-timegraph`,
  `change-vassal-life-map`, `change-settlement-sim`, `change-debug-tools`
  (under `.grok/skills/`). Do not load unrelated routing skills.
- Do not open `CONTEXT.md`, `ai/sim.md`, and `ai/ui.md` on every task.
  Read `ai/sim.md` **or** `ai/ui.md` (not both) only when the matching
  skill is not enough. Read both only when the task crosses model and
  UI/replay.
- Read root `CONTEXT.md` only when domain vocabulary is unclear.
- After a split-folder map lands, read that folder's README before the
  orchestrator file.
- Do not read `ai/history/` unless the task is explicitly about a past
  design decision.
- Before optimising or reviewing the timegraph (forecast, restore, worker, reveal, scrub, preview), read
  `docs/timegraph-optimisation-guardrails.md` first.

## Current goal context
- The project is an in-progress, wide Civilization content and systems buildout.
  The playable first pass is implemented; current work iterates on UX, tooling,
  content coverage, and balance. Implemented mechanics are not final designs.
- For milestone coverage, provisional choices, deferred mechanics, and playtest
  questions, read `docs/civilization-milestone.md` before extending that work.
- `ai/ai-context.md` is the invariants sheet. Simulation and UI behavior live
  in `ai/sim.md` and `ai/ui.md`. Historical decision records live in
  `ai/history/` and are not descriptions of unfinished work.

## Working with Cam
- Delegation: default workers are `gpt-6.2-sol`. For a complex task, or when
  a sol worker underdelivers, you may use `gpt-6.2-astra` (Codex,
  `reasoningEffort: high`). Give it bounded, well-specified work (profiling,
  a hard design or port). It drifts on long tasks, so audit its output:
  re-run build, tests and parity yourself and read the key code paths.
- The browser game is frozen as of 30 Nov 2026. Native is the game, and phone
  testing of the native build is the next milestone. Don't change the browser
  game or start browser work. Keep it runnable as the layout and rules
  reference, for captures and for its authoring tools. Record browser bugs a
  port or analysis finds in `native/WORKPLAN.md` rather than fixing them.
- No GitHub issues. Don't file issues or ask whether to. Track native work in
  `native/WORKPLAN.md`.
- Native: performance outranks exact JS parity. See
  [native priorities](native/ARCHITECTURE.md#priorities).
- Native layout follows the browser: match its screen arrangement, button
  placement, decision flow and use of screen space closely. Examples are the
  full-width atlas with a slim top HUD, floating cards, the bottom dock with
  round Choose Vassal/Settlement buttons, the parchment timegraph, the Hold
  lever and the Sun/Moon compass, and decisions as overlays. Don't redesign
  where things go. Propose layout changes to Cam separately. The spec is
  [native/docs/layout-parity.md](native/docs/layout-parity.md).
- Phone landscape is the first-class native design space (Cam, 1 Dec 2026).
  Like the browser's fitted design space, every screen must read as one screen
  on a phone in landscape. Primary content never hides behind scrolling or
  clipping. Only long collections (Library, Shop rail, save slots beyond a
  page) scroll. Check layout changes at phone size, not just desktop sizes.
- Native UX latitude covers how things feel, not where they go. Design real
  game interactions: hover/pressed/disabled/focus states, feedback,
  transitions. Improve visuals drawn in code (map shapes, charts, effects) in
  the game's tone ([aesthetic guidance](docs/aesthetic-ux-design.md)). Don't
  invent rules. Don't replace illustrated art: port the terrain-kit atlas,
  the `images/dark-fantasy/map-generation-prototype/` pipeline, Crown city
  art, crests and the browser's HUD frames.

## Core constraints (non-negotiable)
- Determinism: no `Math.random()`; all randomness must go through `state.rng`.
- Serialization: `GameState` must stay JSON-serializable (no classes/functions/Maps/Sets).
- Replay: `rebuildStateAtSecond(tSec)` must be authoritative and deterministic.
- Time: `tSec` is the authoritative axis; time only advances via simulation ticks.
- Layering: Model has no UI imports; Views are render/input only; Controllers orchestrate.
- DSL-first gamepiece behaviors: when creating or updating gamepieces, first express behavior with existing DSL ops; if not possible, add a generalized DSL capability and then implement the behavior as data using that capability (avoid bespoke one-off model logic when a reusable DSL affordance can cover it).

## AI workflow
- Before coding, do an impact analysis (determinism, serialization, replay, layering).
- Mention how to test any behavior you touch.
- Keep the analysis proportional. For a view-only edit, explicitly confirm that
  simulation state, RNG, schemas, and replay are untouched rather than
  re-auditing unrelated model systems.
- Refactors are clean cuts with no migration shims. This prototype does not
  preserve obsolete saves.
- `npm run verify` includes architecture and source-reachability checks. New
  source modules must be imported by the app, forecast worker, or a supported
  test.

## Development deployment
- Local previews are the default. Before handing back changes, run `npm start`:
  it reuses this checkout's LAN preview or starts one. Verify it serves the
  updated build and report its version, preview label (when present), fingerprint,
  branch, integration status, and live mobile URL.
- GitHub Pages publication requires explicit user confirmation for that update.
  Prepare and verify locally first; only dispatch deployment after confirmation.
  Committing or pushing source is not permission to publish Pages.
- Commit only verified task changes; leave unrelated user changes out.
- Reports of browser-game behavior or UI changes must include a verified test
  link when a captured game situation can demonstrate the change. Read the
  [test-link reporting requirement](docs/agent-test-links-prototype.md#reporting-requirement)
  for the capture recipe, exceptions and file fallback. Include relevant
  screenshots as well, with before/after images for visual changes.
- Reports of native behavior or UI changes that a game situation can
  demonstrate must include a verified native case: the case file path, its
  LAN install page link, the expected second and panel, and a screenshot from
  a fresh reopen. See [Native cases](native/README.md#native-cases).

1. Every PR includes the next version bump in `package.json`, both package-lock
   version fields, and `ai/ai-context.md`, per [development workflow](docs/development-workflow.md).
2. Apply the verified changes to the local build first; report to Cam what changed
   and how to test.
3. Push the branch and open a PR to `main` (draft if untested).
4. Once Cam authorizes a merge, the task-owning agent completes the squash merge
   following [development workflow](docs/development-workflow.md).
5. After a PR opens or merges, return the primary checkout to up-to-date `main`
   with no uncommitted work; never leave it on a feature branch.
6. Tell Notes & PM when a PR merges so Trello stays accurate.

## Context hygiene
- Use targeted `rg`/file reads first; do not broadly inspect generated or artifact folders unless the task is specifically about them.
- Treat `artifacts/`, `coverage/`, `test-results/`, `playwright-report/`, screenshots/videos/traces/logs, and `*.bak` files as generated output by default.
- Do not assume `exports/` is disposable; `exports/runtime.json` may be used as skill-editor patch input.
- Do not dump full DOM snapshots, full game state, every frame log, every entity, browser traces, or large JSON blobs to chat or stdout.
- For probes/debugging, write detailed output to an artifact file and print only the failed check, expected result, actual result, shortest reproduction command, relevant file/subsystem, and artifact path.
- Preserve runtime/game behavior when changing workflow, scripts, ignores, or test-output formatting.

## Agent skills

Grok auto-loads `<repo>/.grok/skills/*/SKILL.md`. Prefer those routing skills
over loading a whole subsystem.
The card creation and illustration skills live in `.agents/skills/add-gamepiece/`
and `.agents/skills/illustrate-gamepiece/` for Codex discovery. Their matching
`.grok/skills/` adapters share those workflows. Follow these explicit routes
even when the current session's skill catalogue has not refreshed.

## Issue tracker

Not used; see Working with Cam. PRs and `native/WORKPLAN.md` are the record.
