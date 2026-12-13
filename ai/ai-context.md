# Current Project Context

Game build version: `1.1.102`.
The accepted [regional population UX](../docs/regional-population-ux-integration.md)
uses floating 70% map readouts, visual demographics, Warrior baseline Force and
carried proportional newborn allegiance. It preserves the degraded starter
economy with fitted Crown populations, housing and budgeted food access;
ten outer Crown holdings begin as [minority garrisons](../docs/crown-minority-opening.md)
over unaffiliated majorities. The capital and three provinces have small guards
and loyal civilian majorities. The capital targets 120 people and provinces 60,
using developed starter food chains and Warrior housing. Holding thresholds
use a 70% zero-Force holding threshold with diminishing returns from Force,
and 75% for peaceful claims. Player openings are 90% allied; core guards are
16/8 actual loyal Warriors. Opening cohorts are captured in initial snapshots;
these population changes need a fresh start, not a schema change. See the
[current tuning](../docs/crown-minority-opening.md).
Below-threshold holdings enter [ten-year Unrest](../docs/unrest.md): no controller,
local simulation, blocked peaceful claims and 1 Chaos per year, then ordinary
unheld status. Conquest is separate; losing all player holdings remains terminal.
Repelled Monsters gain
+1 Strength and retain their latest Spawn result for replayable feedback.
Each player-held region earns one Prestige per full 20 residents per completed
node, rounded down separately before combining node income. GameState v53
supersedes v52. Start fresh for the corrected calendar and uint32 RNG streams.
This checked marker matches `package.json`; app versions are independent of save
schemas and isolated art prototype versions. Every PR includes a version bump;
unintegrated builds show a compact Preview label. Source fingerprints and branch
details stay in the badge tooltip and
build metadata. For preview, version bumps and deployment,
follow [development workflow](../docs/development-workflow.md).

Concise invariants for agents. Always read this file. Which other docs to
open is in root `AGENTS.md` — do not also load `CONTEXT.md`, `ai/sim.md`,
and `ai/ui.md` on every task. Exact tunables live in
`src/model/game-config.js` and detailed gamepiece definitions in
`src/defs/gamepieces/detailed-settlement-defs.js`; do not copy those
registries here.

The project is an in-progress, wide Civilization content and systems buildout.
A playable first pass of hosted Stock, specialist classes, neutral settlements,
and spatial conflict is implemented. UX, tooling, wider content coverage, and
balance are being developed iteratively. For coverage, provisional choices,
deferred mechanics, and playtest questions, see `docs/civilization-milestone.md`.
Earlier redesign plans in `ai/history/` are historical decisions, not pending
work; read them only when investigating a past design decision.

Routing skills live in `.grok/skills/`.

## Non-negotiable engine rules

- All simulation randomness uses `state.rng`; never use `Math.random()`.
- Vassal candidates, node content, Crisis, and mortality use the serialized
  `state.rng.vassalSeed` substream so Elder cohort rolls cannot perturb Vassal
  outcomes. Level-up offer pools use the separate serialized
  `state.rng.vassalDevelopmentSeed` substream. Generated Life Map topology and
  room families use `state.rng.vassalLifeMapSeed`. Procedural portrait traits
  use `state.rng.vassalPortraitSeed`. Do not let one stream perturb another.
  The five advancing seeds store unsigned 32-bit integers. `baseSeed` stores
  the run identity.
- `GameState` is JSON-only. Runtime RNG helpers are removed for serialization
  and restored on deserialize.
- `rebuildStateAtSecond(tSec)` is the authoritative deterministic replay path.
- `tSec` is authoritative time and advances only through simulation ticks.
  Calendar boundaries use integer ticks. Seasonal Practices dispatch on the
  boundary second, before that second's moon phase.
- Definitions are data, model modules own rules, controllers orchestrate, and
  views render or emit input.
- Every player settlement has exactly five Practice slots. Ordinary starting
  regions install three Practices and unlock three spaces; the fourth and fifth
  spaces are separate one-time Prestige purchases (10/30), staged in shops and
  retained when emptied. Controlled full-map regions have installed Practices
  and Structures. Unheld towns use priced storefronts with static populations;
  first control activates their authored boards. This fixed design
  limit preserves readability and composition choices; UX and gamepieces must
  work within it. Structure capacity is separate.
- Gamepiece behavior is DSL-first. Extend a generalized operation before adding
  bespoke content logic.
- Practices explicitly use Scheduled or Charge mode. Private Charge is not Stock;
  full legal recipes Discharge automatically through the authoritative event queue.
  Each Practice can Discharge once per root chain; refilled Charge is retained.
  Output and Capacity Multipliers are independent additive pools, base ×1.
  Terrain affinities are printed, self-only `stockMultipliers` on individual
  Practices; there are no blanket biome bonuses. Quarrying counts every region
  in its containing shared-edge mountain component, regardless of ownership.
  Keyword scaling is uncapped on ordinary cards and targets the card's printed
  Output or Capacity pool. See `docs/card-content-pass.md`.
  CivContent 2.6 coverage/deviations: `docs/civcontent-2.6-implementation.md`.

- Synthesis (Scholar) and Monster Trophies (Warrior)
  are ordinary captured Practice multiplier contributions. No keyword
  experiment setting is required. See `docs/practice-keywords.md`. Player-owned
  regions receive the active Vassal's discipline; only actual player-faction
  monster destructions update its persistent Trophy history.

`npm run check:architecture` guards the first and layering rules.

Named card mechanics use `src/defs/mechanics.js`; before adding or referencing one,
follow [the authoring contract](../docs/card-design-guide.md#mechanics-catalogue).

Player-facing threat terms are **Creep** and **Monster Spawn**. Internal
identifiers remain stable; see [the mapping and authoring contract](../docs/creep-and-monster-spawn.md).

## Current schemas

Authoritative numbers:

- Game state v53; runner saves v33. Older GameState snapshots are rejected.
- Isolated agent test links use transport/view envelopes v1 and a separate v1
  Dev action journal; none change GameState or runner-save schemas. See the
  [local prototype](../docs/agent-test-links-prototype.md).
- Browser save slots use IndexedDB database v1; the runner-save envelope is unchanged.
- New Game retains one disposable opening-forecast checkpoint in the same
  database's settings store, independent of player slots. Exact loaded-build
  identity and launch settings gate reuse; successful initial save or explicit
  abandonment clears it. Background time does not exhaust loading deadlines.
- Each run serializes schema-v31 Game Settings, Gamepieces, and Life Map
  generator settings in `gameConfig`.
- Map Lab drafts v8; scenario libraries v4.
- Vassal Lab draft/preset schema v5.
- Life Map Lab drafts v2.
- Card reviewer drafts/export v1; stable browser storage independent of game saves and builds.
- Life Map generator settings v16; serialized Life Map graph v9.
- Lifegraph workbench drafts/reviews/exports v1 are independent browser documents.
  Pooled experiments capture families, class eligibility, guarantees and named
  option-level absolute cost presets and shared card-type/quality shop prices in
  the run's generator config. Normal New Game uses Cam's five-lane, thirteen-depth
  layout: Practice Reform at 1, Founding / Crossroads at 5, Relic at 10.
  Discovery is Rare with no guaranteed minimum; consecutive repeats are prevented.
  Previous tuning remains a built-in Lifegraph profile. Shop Delve and empty-exit
  times are shared across all shops; only Scholars can refresh shops through Delve.
  Choice death/defeat chances and Monster Pressure points have independent presets.
  Rolled-stat Development and quality-based Relic pressure can retain their dynamic
  rules or use an explicit per-choice pressure value. Zero death risk is omitted.
  Relic and Special Relic are independently enabled, weighted and guaranteed node
  types. Ordinary quality weights and Special Relic per-item weights are captured
  in the generator config; disabled entries never backfill an exhausted pool.
  Gym profiles explicitly copy a Lifegraph draft before launch.
  Milestone columns join every route at an authored depth before branching again.
  Node types can be limited to milestones; columns select a node or pooled family
  with class and life-stage conditions. Ordered rules select the first matching
  rule at each depth; Founding participates in that editable order. Defaults place
  Founding before the Crossroads fallback. Graphs capture their generation class
  and founder class so validation checks the winning rules. Class-only nodes
  become eligible after Founding; the early Training minimum is successor-only.
  Guarantees also support a life-stage filter. Founding and Legacy can be disabled
  or relocated in pooled experiments. Interior Legacy grants its reward then
  continues; any terminal
  node retires normally. Disabled Founding does not establish a specialist class.
- Debug profile library/export v3 (fresh-run recipes; no live Vassal overrides).
- Named debug draft libraries v1.
- Debug drafts are inert until launched from Gym → New run setup; saved combined
  profiles can also initialize New Game through the menu's Use dev settings toggle.
  Card-review proposals require the menu's Use edited cards in new games toggle;
  new runs capture them in gameConfig. Existing runs and deterministic replay
  use their own serialized definitions, never browser review storage.
  Neutral starting and enemy/remnant cards remain executable on the map but
  are excluded from Vassal shops and Stock Supply generation, including refreshes.
  Eight degraded supply Practices extend inherited town recipes; the original
  class supply cards retain their class/tier restrictions. Irrigating is a
  Scholar-only Bronze offer. Stock Supply uses Common outputs before Founding
  and class-only outputs afterwards. See `docs/remnant-supply-cards.md`.
  Every ordinary map-seeded card and first-control recipe now uses the 62-card
  starter list. Scrub Foraging and Sagging Storehouse fill the remaining basic
  roles; adopted Common cards are replaced by diminished counterparts. Player
  Housing remains 30 in two damaged cottages, with no population or RNG changes.
  See `docs/starter-economy.md` for role comparisons and placement costs.
  Crossroads moves only to polygon-adjacent regions. Settlement-founding choices,
  signatures and old expansion interventions are removed; the full map supplies settlements.
  Optional boolean card-definition `locked` flags default to unlocked and are
  captured through the same review/profile path. They exclude shop offers and
  Stock Supply generation candidates while preserving installed-card behavior.
  Newly admitted legacy Practices can capture optional fullMapOffer flags so
  expanding the authored shop pool does not change existing runs.
- Fresh runs do not migrate obsolete saves or presets.

## Current prototype setup

Regular player New Game uses a seeded 20-region illustrated map, nine generated
starting roads, and Starter_02 economic tuning. The serialized world definition
ID captures the generator revision and seed (`regional-v<revision>:<seed>`); gameplay and art share its geometry.
A generator change that moves any polygon needs a new revision with the old one kept for existing saves;
`scripts/regional-map-golden-test.mjs` pins revision 1.
New game seeds are random unless Developer tools specifies a seed override.
The menu's Use dev settings toggle explicitly substitutes a saved combined profile. Each
run chooses one existing road through `state.rng`; its two adjacent regions
become the initial player-controlled detailed settlements, with the first in
authored region order serving as capital. The opening has two player regions, fourteen Crown holdings (one distant
capital, three adjacent provinces and ten specialised towns), three neutral
storefronts and one separate Monster region with a dormant settlement.
Unheld towns have specialised priced storefronts, static populations and empty
boards until first control; other outskirts retain mixed population allegiances. The Monster never overlaps a player, Crown or neutral starting region. The authored legacy debug fixture still has five detailed settlements in Regions01, 03,
06, 07, and 11. Debug profiles and Map Lab can explicitly replace that setup.
Region state owns colour, controller, connections, `structureCapacity`, and
the independent detailed-settlement toggle. New runs roll every region's
structure capacity from 5–8 in authored order through `state.rng`; Map Lab
regions can pin an explicit capacity. Each player detailed site owns
Villager/Stranger cohorts with orthogonal Scholar/Warrior subsets, anonymous elder ages, five hosted-Stock practice slots, a regional construction strip, aggregate Elder Order state,
and local moon/meal summaries. Spatial Monsters, settlement loss history, Chaos, persistent survival
knowledge, and the single vassal lineage are civilization-global.

## Pointers

- Gameplay design authority: [`docs/game-design.md`](../docs/game-design.md).
- Aesthetic and UX guidance: [`docs/aesthetic-ux-design.md`](../docs/aesthetic-ux-design.md).
- Simulation (six named moon phases, food/housing/faith/migration/death,
  practices, construction, Vassal Life Map): [`ai/sim.md`](sim.md)
- UI (screens, map, settlement, timegraph, dock, Life Map chrome, menu/saves):
  [`ai/ui.md`](ui.md)
- File and test routing: [`ai/repository-map.md`](repository-map.md)
- Glossary: [`CONTEXT.md`](../CONTEXT.md)
- Art/presentation contract: [`ai/visual-overhaul.md`](visual-overhaul.md)
- Generate or replace card illustrations: read
  [illustrate-gamepiece](../.agents/skills/illustrate-gamepiece/SKILL.md)
  before prompting, including requests that name only a Practice or Structure.
- Routing skills: [`.grok/skills/`](../.grok/skills/)

Gym → New run setup owns Map Lab, Game Settings and the captured Lifegraph recipe
under one combined launch profile. The dedicated Development Lab Lifegraph section
owns graph generation, node review, playable previews and diagnostics. Its drafts
are explicitly copied into launch profiles. Gamepiece editing belongs to the card reviewer; reviewed
cards can be captured in the launch profile. Regular game is a read-only current-build baseline;
copies launch through the same initializer as player New Game, including road
randomization and full-map population seeding. Museum owns saved states at specific seconds.
The live hold-button workshop keeps Vassal candidate replacement and save diagnostics. Verification commands live in
`ai/repository-map.md`.

## Full-map ruleset

Ordinary New Game captures `full-map-redesign-v1`. It
uses 20 inhabited regions, two player holdings and one passive Warlord capital.
Joint cohort bins own residency/allegiance/specialty/age; summary demographic
fields are derived. Influence instances retain allegiance through capture and
carry conversion fittings; Resource Practices own hosted Stock and no allegiance.
Structures support qualifying Practices; they never independently convert.
Full-map saves use a separate IndexedDB and preference namespace from the
archived game, with no baseline key imports. See
`docs/full-map-redesign-implementation.md` and the audit for
full-map behavior and `docs/full-map-main-integration.md` for restored mainline
features, the ten-tenure limit and performance integration.
