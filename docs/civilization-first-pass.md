# Civilization first-pass record

This captures browser decisions, provisional values and test evidence from
several builds. Some sections describe legacy fixtures. Read [milestone
scope](civilization-milestone.md) and [standard rules](../ai/sim.md) before
interpreting claims about defaults or open work.

Player-facing terms: **Creep** and **Monster Spawn**; see
[the engine mapping and authoring contract](creep-and-monster-spawn.md).

## Current full-map build (2026-10-31)

This checkout implements the audited full-map ruleset as its ordinary New Game.
The content surface is 72 reconciled candidates, 23 explicit supply/housing
dependencies and 11 restored mainline Practices, including Field Study and class
disciplines. The ten-tenure limit and performance PR are retained. See
[main integration](full-map-main-integration.md). The 66 alternate-class candidates
remain review-only.
Eight new degraded map-only supply Practices extend inherited town recipes;
see [their rules and supply chains](remnant-supply-cards.md). Class supply cards
retain their authored class restrictions.
All ordinary map installations and dormant town recipes now use the starter
pool. Nine adopted Common roles have diminished replacements, including two
new basic cards; see [starter economy](starter-economy.md). Initial populations
are retained, with damaged housing using more cells.
Legacy content remains available to authored labs, but is excluded from this
fork's offers unless listed as a dependency. Shared Prestige, cohort allegiance,
territorial control and local military supply supersede the fixed neutral-market
and abstract worldwide support assumptions below. This ruleset is integrated on main (#70); balance remains provisional. See [implementation and evidence](full-map-redesign-implementation.md)
and [the content disposition](full-map-content-disposition.md).

This project remains an in-progress, wide content and systems buildout. The
milestone brief and CivContent 2.5 have a playable first-pass implementation;
mechanical acceptance coverage does not mean the UX, tooling, content pool, or
balance is finished. The brief's hard invariants take precedence over provisional
workbook tuning, with subsequent explicit design decisions recorded below.

## CivContent 2.6 update

Integrated on main (#59), [Practice keywords](practice-keywords.md) and
[eight new Bronze Practices](prototypes/keywords-classes/bronze-cards/README.md)
now work in ordinary games with provisional balance. The current registry is
174 Practices (144 Scheduled / 30 Charge) and 103 Structures: 277 pieces.
Full-map shops admit 55 pieces; inherited map-only cards have a separate acquisition boundary. The original content-pass counts
below describe the earlier pool.

The historical CivContent 2.6 110-Practice / 78-Structure pool (including the later Observation addition) and 24 Charge engines now supersede
the representative subset. See [the implementation report](civcontent-2.6-implementation.md)
for exact runtime coverage, tests and remaining provisional clauses. The
first-pass system notes below retain their original tuning context.

## Current iteration and handoff

- The reviewed [minimal bronze test set](minimal-bronze-test-set.md) is the
  authored default for new games. It narrows early Common/Scholar choices with
  four Practice locks, maturity changes and revised recipes/capacities. The full
  registry remains implemented; the workbook tuning below is superseded where
  that test set differs. Three unchanged later-tier recipes currently lack
  Mineral/Vessel Practice providers; their gaps remain explicit diagnostics.

- Practice capacity is fixed at **five** per player detailed settlement.
  Ordinary starting regions install three Practices with three unlocked spaces.
  Shops stage permanent fourth/fifth-space unlocks for 10/30 Prestige through
  separate buttons on the empty slots. Card prices exclude space costs; emptied
  unlocked spaces can be reused for free. Confirm pays the unlock, and undo is
  available while that staged space is empty (fifth before fourth). Unlocks need
  Prestige; the card-purchase Creep substitution remains specific to cards.
  All inhabited full-map regions have installed Practices and Structures;
  the finite neutral inventories described below belong to legacy lab fixtures. This intentional readability and composition limit was reaffirmed
  after the content pass; the temporary twelve-slot expansion was reverted.
  Future UX and gamepiece design must work within five slots. The regional,
  overview, and purchase boards show one row; shop inventory may still page.
- Prioritize iterative UX and tooling work against the actual shared mechanics:
  supply/provider legibility, purchase and displacement feedback, class/population
  explanations, automated conflict visibility, and editable content workflows.
  These are follow-up areas, not completed usability claims or a new scope commitment.
- Food and all Practice Stock inputs now use local hosts first, then
  player-controlled settlements that are both polygon-adjacent and directly
  connected. Require retains provider Stock; Consume debits the source host.
  Every settlement consumes its local Food meal before neighbour meal sourcing
  begins; neighbouring settlements can draw only the remaining Stock.
  Scheduled Practices now get an all-settlement local-only pass per trigger/stage,
  followed by local reaction chains, before neighbour sourcing. Pending events
  run FIFO across roots; newly emitted children get local priority before the
  next shared attempt. Incomplete recipes reserve nothing, shared retries use
  fresh inputs/conditions/staffing, and once-per-root Charge limits span both
  passes. Distinct triggers/stages remain separate batches, even in one second.
  The map shows Food and Stock supply packets, including hollow Require markers.
  State/save schemas make a clean cut so old local-only timelines are rejected.
- Use the coverage and deferred lists below when extending content. Provisional
  coefficients remain first-pass choices. Human playtesting still
  needs to establish coherent long-run class and hybrid strategies within five slots.
- Current work deploys from this repository's `main` to laughing-waffle-proto.
  laughing-pancake-proto preserves the pre-content-pass game with isolated storage.
- Restoring five slots is a clean schema cut: start a new game. Twelve-slot saves
  and old Map Lab drafts are unsupported; no installed content is silently truncated
  during save loading. Current schema numbers live in `ai/ai-context.md`.
- The first selected Vassal is a Philosopher or Warlord, initially unclassed.
  Their personal attribute is already Ingenuity or Prowess, including its effects;
  the unclassed state gates specialist populations and class-only content until Founding.
  The default Life Map starts with Practice Reform and puts single-choice Founding
  at depth 5. Ordered milestone rules choose Founding for protovassals and
  Crossroads for successors at that depth. Common content precedes Founding;
  class-only content becomes eligible afterwards. Devtools can change rule
  order, class/life-stage conditions, content and depths. Discovery is Rare with
  no guaranteed minimum in the default recipe.
  Completing its six phases establishes Scholars or Warriors through adult
  training (and a Lyceum for Scholars where space permits); Warlord founding
  requires no conquest. That life retains its founder identity. Successors are
  unclassed or of the established class, and founders never recur. Introducing
  other classes through another mechanic remains deferred.
- Practice Reform, Public Works, and tagged card shops offer two cards from the
  Vassal's class and one Common (neutral) card when eligible pools permit. Thin
  pools fill remaining slots with eligible cards; unclassed Vassals see Common
  cards. Merchant's Lens adds a class offer where available. Less frequent
  Neutral Market and Class Market nodes mix Practices and Structures exclusively
  from their advertised pool; unclassed Life Maps replace Class Markets with
  Neutral Markets. Scholar Delve refresh preserves these rules; other classes cannot refresh.
- Practice Reform's first choice is randomly selected from eligible Food-tagged,
  Construction-Stock-producing, or Currency-Stock-producing Practices. Its second
  choice remains a random eligible Stock output (excluding the first choice),
  with Random (+10 Prestige once) third. Edited content with no eligible basics
  retains a disabled Food choice. Public Works chooses Housing, Stock capacity, or Special.
  Insufficient Prestige substitutes 10 Creep per card
  purchase at checkout; staging and undo do not apply it.
- Crossroads combines Move, Build route and Tour in one full-map node.
  Movement is limited to polygon-adjacent regions. Existing roads and expedition costs still determine travel time.
  Settlement-founding signatures, Legacy choices and legacy expansion interventions are removed; settlements come from the full map.
  Travel and Routes node types are removed from runtime definitions and tools.
  The Remove Routes signature is removed as well.
  Ordinary Relics have no direct death roll; explicitly Special searches retain danger.
  Ordinary Legacy has highest-stat / 3 and held-Prestige / 10
  choices, with accumulating future bonuses. Custom opening pathways remain
  in progress in the standalone workshop.
- Food Shop and Housing Shop are also ordinary Life Map nodes, with equal
  weights across early, middle, and late life. Authored graphs average roughly
  three of these nodes combined; each offers only cards with its advertised tag
  using the existing class/Common mix. Tagged signature shops remain available.
- Stock Supply nodes focus on one named Stock output. Every offer is a Practice
  producing that output, with normal class and Research eligibility; thin pools
  show fewer cards rather than unrelated filler. Each Life Map randomly inserts
  two distinct outputs and guarantees an unmet output when available (adding a
  third node if the random pair misses all unmet needs). Unmet needs are installed
  Practice Consume/Require inputs with no producing Practice in any surviving
  player settlement, plus Edible for populated settlements with no food producer.
  Input trait alternatives count as one requirement. Neutral settlements do not
  satisfy this generation check. The output is fixed for that graph and Scholar Delve refreshes.

## Systems implemented in the first pass

- Universal hosted Stock: five fixed singleton Practice slots; count/capacity and Traits;
  deterministic board-wide, left-to-right atomic Consume/Require; derived Edible
  and Currency totals. Food runs after Practice production, one Stock per 30 people.
  Currency purchases and Crisis procurement debit hosts, including upgraded hosts.
- Declarative production, conditions, specialist training, phase Housing/Food bonuses,
  resistance, and query-based Structure modifiers. Structures remain duplicate 1-3-cell
  placements. Common Housing is 30/60/90/210/360/630. Scholar quality uplift adds 25%
  to numeric Structure bonuses; Practice quality increases capacity.
- Scholar/Warrior subsets inside status and age cohorts, preserved by migration,
  aging and mortality. Scholar sockets take priority over ordinary worker bands and
  add the Knowledge Card Tag without changing Stock Traits.
- Scholar founding, institutional and retirement candidate bonuses, Ingenuity quality
  uplift, Commissions, Discovery, and repeatable timed Delve.
  Warrior founding, Support, prestige-derived Retinue, Campaign and Challenge.
- Four authored neutral templates with fixed populations, Stock production/consumption,
  connected Trade/Raid targeting and conquest. Consumption draws from local
  Stock first, adjacent road-connected allies second, and adjacent road-connected
  neutral markets last. Market purchases spend the consuming town's hosted
  Currency at the billboard price; failed recipes spend nothing. Require inputs
  use local/allied Stock only. Neutral markets retain the Currency paid to them. Spatial Monsters expand deterministically;
  supplied autonomous defense spends Stock, failure creates ruins and loss history.
  A displaced active Vassal evacuates to the first surviving player settlement.
- Shared Crisis incidents for actual Food shortages and adjacent Monsters. Prowess
  affects martial terms only. Death, Chaos, ruins and loss history feed later content.
- Authoritative forecast/replay, JSON saves, schema rejection of obsolete saves,
  revised Map Lab, card inspection, paged purchasing and Retinue status.

## Acceptance evidence

`src/model/tests/civilization-content.js` exercises deterministic claims from A-G:

| Story | Exercised result |
| --- | --- |
| A: Common | Hosted Food feeds the settlement; Barter creates Currency; Timber House adds 60 capacity. |
| B: Scholar | Real founding action establishes two Scholars and a Lyceum; staffing changes tags; Commission pays once; Discovery opens higher maturity; institutions/retirement improve later candidates. |
| C: Warrior | Ten-Warrior founding route, Support and Retinue formulas; spending crosses a Retinue threshold; a legal Campaign conquers its target. |
| D: Neutrals | Four deterministic templates, adjacent small neutral, fixed demographics with evolving Stock; connected Raid depletes a target without an active Vassal; conquest creates Strangers. |
| E: Collapse | Supplied Garrison holds and spends its last Edible; another expansion causes territorial loss; Doomsday Chronicle subsequently benefits from loss history. |
| F: Hybrid | Scholar-staffed Common smelting gains institutional output, then supplies Weaponsmithing and Garrison through shared Stock. |
| G: Determinism | Save/reload at intermediate times and complete spatial-collapse projection match authoritative stepping, including primary-site changes. |

The broader suite covers Food bands and rationing, status priority, specialist aging,
migration/death, exact-once hosted Currency checkout, housing, neutral placement over
multiple seeds, Map Lab/config validation, timeline actions, projection and terminal
boundaries. Desktop and touch draft probes exercise inspection, staging, reorder/move,
undo, quality upgrades, confirmation and replay. The Starter browser probe covers
real New Game, neutral inspection, both candidate classes and founding resolution.

These are mechanical scenarios and interface exercises. They do not establish that a
full Scholar or Warrior campaign is balanced or consistently enjoyable; that remains
human playtest work.

## Provisional choices and deviations

- CivContent 2.6 plus Observation now offers Common 14/14, Scholar 48/32 and Warrior 48/32
  (Practice/Structure). Every Practice is Scheduled or Charge; full pool and
  per-card deviations are in `docs/civcontent-2.6-implementation.md`.
- Default New Game shared Practice/Structure prices at Bronze–Diamond are
  10/20/30/40 Prestige and 2/3/4/5 years. With shared pricing disabled,
  card-definition bases are 10 Prestige / 12 phases for Practices and
  2–5 Prestige / 1–2 phases for Structures. Structure plans remain available
  for repeat commissions during the shop visit and
  need 3–8 paid Housing-phase construction cycles with broad Stock Trait recipes.
  Common Housing scales from raw Construction through Tool and Metal chains; higher
  homes give more Housing per footprint cell. Existing
  Research thresholds gate maturity; Discovery grants the next shop one higher maturity.
  Worker bonus is +100% per effective worker (base ×1, one full worker ×2,
  three ×4), rounded down at the integer Stock output boundary. Worker effectiveness
  and existing Stock capacity limits still apply. This supersedes the provisional 25% bonus.
- Scholar founding trains two adults and establishes a Lyceum; Warrior founding
  trains ten, both costing six phases. Ingenuity grants +5% shop-quality chance
  per point, with surplus tier rolls above 100% and a Diamond ceiling, without
  price increases. Discovery gives 25 or 60 Research plus Ingenuity.
- Commissions are continuous simple tasks, selected from three and completed
  through Vassal nodes. Easy (20 Prestige): install any Practice, start any
  Structure, increase a named permanent stat, acquire any Relic, visit a named
  node type. Medium (40): build any route, move to a named location, earn 30
  Prestige after acceptance. Hard (60): install a tagged Practice, start a tagged
  Structure, acquire a Gold-or-better Relic. Construction setup earns the reward
  immediately on checkout; completion is unnecessary. Prestige tracks gross
  income, so spending does not reduce progress. Targets use unlocked card tags,
  reachable node types and connected player destinations.
  Delve is repeatable, costs 0 Prestige and 10 base years discounted by
  Effectiveness; offers refresh after real time and mortality resolve.
- Retinue is floor(held Prestige/10), without a population cap. Former cap bonuses
  add Force directly. Global Martial Force sums owned Warrior/support strength,
  active Warrior Prowess and Retinue. Supplied automatic defense retains this
  formula. Campaign now has its own explicit mode-specific force panel.
- Prowess increases all RISK success relatively by 15% per point, capped at 100%,
  and successful RISK earns 15 extra Prestige. Challenge-only time/danger bonuses
  are removed; protected failed rolls do not earn success rewards.
- Campaign is Warrior-only and stays open between encounters. Duel uses Prowess,
  Quest adds Retinue, and Attack adds min(adult Warriors, hosted Arms).
  Defence / (Force + Defence) sets defeat risk; each attempt costs two phases.
  Attack costs 5 Prestige; expeditions cost 1 + map-distance Edible. Defeat ends
  the visit, with natural mortality after elapsed time. Duel victory adds one
  permanent Prowess and 10 Prestige; Quest awards a Relic and 10 Prestige, with
  the 15-Prestige Warrior risk prize added to successful encounters.
  Monster clearing resets Creep and opens the stronger nest;
  destroying the nest removes it. Neutral attacks use conquest. At advantage three all neutral population
  survives; below that, 80% population and Stock survive. Survivors become adult
  Strangers. Ruins retain dormant population/Stock for reconquest; no siege
  attrition or specialty-preserving ruin recovery has been added.
- Each fresh launch seeds one Defense-2 frontier Monster, preferably one frontier
  step away from player settlements, and connects the adjacent small neutral.
  Chaos accumulates permanently from Faith income, without subtracting Resistance.
  At Death, uncovered Chaos divided by current Resistance adds Creep, with a default coefficient of 0.8 and a minimum divisor of 1.
  Greater population slows expansion even above containment. Resistance freezes saved
  progress while it contains Chaos. One shared tracker fills at 100 by default;
  a full tracker immediately expands one front in rotating authored order and retains
  overflow. Empty frontier has priority. Only blocked/absent fronts allow another
  spawn; a fully occupied map instead strengthens a blocked Monster. Supplied
  interception retains its existing requirements; a repelled Monster now gains
  +1 Strength for its next attack. Local Warrior baseline Force remains active
  without equipment. Settlement loss remains the run-ending condition.
  Ordinary full-map openings target mean extinction under 200 years; the
  32-seed sample with a civilian Crown core, minority outer garrisons, 70%
  holding base, 90%-allied player opening and ten-year Unrest averages
  141.891 years (31.5–226.7), reproduced at source revision `930801a5`.
  One run ends before the year-50 Crown checkpoint, failing that probe guardrail. See
  [Monster escalation](monster-escalation.md) for the rule and repeatable probe.
- Untouched Starter_02 openings target extinction between years 200 and 300.
  Chaos and Resistance use one tenth of their former unit: Starter primordial
  income is 0.1, population Resistance retains fractional 1-per-10/5/2/1 Faith
  ratios, and Forecasting grants 0.3. Population Resistance effectiveness is a
  serialized multiplier (default 1), applied before temporary Practice bonuses.
  Starter Chaos income grows 10% per 12 years. Game Settings authored defaults differ from Starter_02: Primordial base 10, growth 1.03 per 12 years, premature-death weight 0.5, external-emigrant weight 0.1 (`src/model/game-config.js`:96-107). The paired nine-road regression
  requires sustained 3x effective population to buy at least 100 additional years
  per start. It isolates the Resistance contribution; played population growth
  still needs Food, Housing and Faith support.
  Primordial income caps at 1 billion Chaos per moon. A zero base yields zero
  income at every year, and total Chaos can continue to accumulate.
  Passive Creep is tuned against the real simulation over each starting
  road; dangerous-action costs and the 100-progress threshold stay independent.
- Authored Raid, conquest, forbidden Discovery, selected advanced/esoteric
  Practices, deep knowledge study and higher-quality Relic searches generate fixed
  Creep costs, shown with the Monster symbol and amount before commitment.
  These bypass Resistance and can fill the tracker immediately without adding Chaos.
  Threshold, passive rate, Crisis diversion and Life Map risk costs are editable in Game Settings;
  individual Practice amounts are editable in the card reviewer.
  Campaign Monster victories award 12 + 4×Defense Prestige and 3×Defense Research;
  automatic hunts award capacity-limited Loot/Record/Currency trophies. Research
  comes from dedicated Practices and personal Campaign victories.
  Successful defense and diversion grant Defense Research, and diversion also
  grants 6 Prestige. Monster-facing Research and candidate engines are strengthened.
- Trade is a connected-stocked-neutral bonus to Barter, not a rival buying strategy.
  Raid transfers up to two target Stock units into authored Loot output. Target and
  provider ties use existing connection/tableau order. Neutrals never grow classes or
  build/research autonomously.
- Shortage relief grants up to three Edible within host capacity, costing 15% Danger
  or one Currency. Threat diversion removes 25 shared Creep by default at 20% Danger. Prowess increases success for both risky responses.
- Storehouse targets Construction rather than asking the player to choose a Trait;
  Cistern and Millhouse use simple capacity rules. Most selected institutions use
  gated capacity/candidate bonuses; Foundry proves shared Knowledge/Consume output
  queries. Full per-institution Study/retirement hooks remain deferred.
- Scholar Brickmaking's apparent Record-trait typo is treated as Construction.
  The old internal stat keys `cunning` and `intelligence` remain serialization keys;
  class meanings and visible labels are Ingenuity/Prowess. Equipped stat bonuses apply.
- Each runtime Practice and Structure has a dedicated illustration; the expanded
  pool adds 59 paintings while preserving existing card art. Stock glyphs and
  provider text are present; provider-to-card animated highlighting is deferred.

## Content coverage and remaining clauses

All Common/Scholar/Warrior rows are now offered. Secondary institutional,
Development, Legacy and action-range clauses use provisional generalized
implementations where their full interfaces do not exist. The complete
card-by-card accounting is in [the CivContent 2.6 report](civcontent-2.6-implementation.md).
Priest, Merchant, expanded Elder Order mechanics, rival AI, tactical combat and
equipment crafting remain outside this pass. Aggregate Elder Order state already
exists; it does not govern Vassal candidates or purchases.

## Questions for play

- Does two-Scholar founding produce useful scarcity while ten-Warrior founding gives
  enough Support without making recruitment trivial?
- Do Commissions provide sufficient purchasing income alongside the cost of holding
  Prestige for Retinue? Does a ten-year Delve make early supply chains reliable?
- Is automatic defense's Edible consumption legible before collapse, and is the
  resistance-gated expansion rate the right response window? Should players explicitly prioritize threats?
- Does adjacent conquest need a stronger supply or travel constraint? Should reconquest
  preserve the age and specialist identities of survivors rather than resetting them?
- Which deferred institutions and terminal engines improve decisions enough to justify
  expanding the shared grammar? Are random broad pools too diffuse for early synergies?

## Reproduce

- `npm run verify`
- `node src/model/tests/civilization-content.js`
- `npm run probe:settlement-draft`
- `npm run probe:settlement`
- `npm run probe:civilization`

The software-GL browser recap check retains timing samples and uses a 750 ms
upper bound (the expanded snapshot measured 375 ms against the old 300 ms bound).
Further snapshot/render optimization is a follow-up, not a balance dependency.

Probe artifacts are generated under `artifacts/` and are not committed. Current
schemas live in [the invariants sheet](../ai/ai-context.md). Older saves are
intentionally rejected.
