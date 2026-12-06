# Regional stages prototype: design spec

**Status: draft 3, decisions settled (6 Dec 2026).** The scope and decisions are
in [PLAN.md](PLAN.md). This spec is what implementation is delegated against.
Values marked *tune* are first-pass numbers that the audit (§10) may change.

The prototype is a native ruleset, `full-map-stages-v1`. It starts from the
ordinary full-map New Game and changes only what this spec names. Everything
not mentioned keeps today's full-map rules.

## 1. Regional stages

### 1.1 Stage table

Each region has a stage: Hamlet, Village, Town or City.

| Stage | Population cap | Practice slots | Best shop tier with the Vassal here |
| --- | ---: | ---: | --- |
| Hamlet | 60 | 2 | Bronze |
| Village | 150 | 3 | Silver |
| Town | 500 | 4 | Gold |
| City | 1,200 | 5 | Diamond |

**Scale (Cam, 6 Dec: accepted).** Cam suggested about 2,000 people for a
City. Meals take ceil(population / 30) Edible a moon, so 2,000 people would
need 67 Edible a moon. With today's cards, five Common Practices top out near
15–20 Edible a moon (450–600 people). Only class engines (Measured Rations,
Trail Provisioning) in every slot, fed by other regions, pass 67. The City
threshold is therefore 400, fitted to today's economy. All values are settings.

### 1.2 Requirements

| Step | Population | Needs |
| --- | ---: | --- |
| Hamlet → Village | 40 | Edible |
| Village → Town | 100 | Edible, Construction |
| Town → City | 400 | Edible, Construction, Tool, Metal |

Needs are the same in every biome. Keep the need list as data (one list per
step) so biome-specific needs can be added later without new code.

**Deferred (Cam, 6 Dec):** biome-specific needs wait until the stage UX has
been playtested. The draft candidate list, for that later pass:

| Biome | Town good | City good | Common producers |
| --- | --- | --- | --- |
| Plains | Grain | Animal | Dry Farming; Pastoralism |
| Forest | Timber | Fuel | Logging; Charcoal Burning (Silver) |
| Mountains | Stone | Ore | Quarrying; Surface Mining |
| Swamp | Fuel | Animal | Charcoal Burning (Silver); Pastoralism |
| Islands | Animal | Grain | Pastoralism; Dry Farming |

Medicine has no admitted producer today, so it is not a need. A content test
requires a Common offer producer for every listed need, whatever classes are
enabled.

### 1.3 Supply

Needs are supplied in Feast (§2), after meals.

- **Edible** counts as supplied when the region's civilian meal was fully
  supplied this Feast. It draws no extra Stock.
- **Every other need** draws `needAmount` units of that Stock trait per moon.
  The draw uses the meal provider order: local hosts left to right, then
  eligible connected player regions in authored region order. Provider
  planning stays atomic per trait. A partial draw still consumes what it took.
  *Tune:* `needAmount` is 1 at Village, 2 at Town and 3 at City.
- **Upkeep:** a region draws the needs of the step that brought it to its
  current stage. A Hamlet has no upkeep. A Village needs Edible.
- **Proving:** once its population reaches the next threshold, the region also
  draws the next step's needs.
- **Advancement:** in Growth, a region advances after `advanceMoons` (4)
  consecutive moons in which population was at least the threshold and every
  current and next need was fully supplied. The streak resets on any miss.
  Only player-held regions advance. Advancement emits a region event for the
  timegraph and the region reader.
- **Unmet upkeep:** that moon, the region has no births, and its happiness
  evidence is capped at Neutral. This uses the cap slot that Housing
  overcrowding used.
- **No demotion.** A region's stage never falls.

### 1.4 Opening stages

- **Player openings:** Village, matching their three installed Practices. Both
  start with 20 residents, so the cap and the next requirement are the first
  objectives.
- **Crown capital:** Town. **Crown provinces:** Village.
- **Other regions:** the lowest stage whose population cap is at least the
  opening population.
- **Monster and empty regions:** Hamlet. The stage is shown but has no effect.

A region the player takes keeps its stage. If its board has more Practices
than its stage slots, those stay installed, but no Practice can be added there
until the stage allows it.

## 2. The moon

Six phases at `phaseDurationSec` = 1, so a moon is still six seconds. Seasonal
Practices still run at season boundaries, before that second's phase.
Unchanged steps keep their current code paths. "Today" names the full-map
stage that currently does the work.

| # | Phase | Steps, in order |
| --- | --- | --- |
| 1 | **Work** | Work Practices (§3) and their reaction chains; then Structure construction cycles (today: Housing) |
| 2 | **Feast** | Feast Practices; civilian meals (same size and reach); garrison upkeep; stage needs (§1.3) |
| 3 | **Growth** | Growth Practices; births up to the stage cap; child maturation; adult to elder; elder mortality (today: Death); stage advancement |
| 4 | **Rite** | Rite Practices; happiness and faith (§4); unhappy defection (§4); Chaos income; Resistance; Mandate income (§5) |
| 5 | **Influence** | Influence Practices; control: 70% holding with Force, 75% peaceful claims, ten-year Unrest (today: after Death) |
| 6 | **Reckoning** | Reckoning Practices; Creep progress, Monster expansion, attacks and supplied defence (today: after Death); settlement loss; terminal check |

Removed:
- the Migration stage, migration reservations and the movement ledger;
- arrival meals and unplaced-migrant hardship;
- the Housing assessment, overcrowding caps and overflow;
- external and internal migrant Chaos weights, which have no inputs left.

**Growth is food-led (rev. 3, after step 2).** Housing used to hold each
region near 30 people, about what its food fed, and sent the overflow away.
Without it, step-2 no-action runs grew past their food, starved, collapsed
in faith, defected and lost every holding by year 16. The default ruleset
survived all 60 years on the same seeds. So births are admitted up to the
smaller of two rooms:
- **Stage room:** the stage cap minus population.
- **Food room:** the people the region's spare Edible could feed next moon.
  In Growth, regions are visited in authored region order. Each one reserves,
  without consuming, ceil((population + births) / 30) Edible from the Edible
  held within its meal reach after Feast (same provider order as meals),
  less what earlier regions reserved this moon. Births stop at the largest
  count whose meal fits. Reservations clear at the end of Growth.

Births keep their RNG draws. When the stage cap, food room or unmet upkeep
blocks growth, the births are rolled and then dropped, so a blocked moon draws
the same RNG as an open one. Newborns take the region's current allegiance
proportions, as today.

## 3. Piece phases

Each lunar-triggered Practice runs in the phase that matches its job.
Seasonal and Charge Practices are unchanged. The ruleset compiles the
remapped activation, so the content definitions are untouched.

| New phase | Pieces (today's phase) |
| --- | --- |
| **Work** | Bowmaking, Common Measures, Papermaking, Scarred Shields, Weaponsmithing, Rag Pulping, Doomsday Chronicle, Observation (Birth); Foraging, Measured Rations, Pastoralism, Trail Provisioning, Hand Quern, Hearth Barter, Scrub Foraging (Food); Pattern Carving, Guild Fees (Housing); Road Requisition (Migration); Scrap Gathering, Salvage Detail, Trophy Rubbings (Death) |
| **Feast** | Spoiled Stores (Death): it destroys Edible |
| **Influence** | Open Lessons, Public Drills, Seigneurial Muster, Barrack Levy, Debt Service, Closed School (Birth); Frontier Relief, Ration Roll, Capital Dole (Food, after meals); Civic Registers, Shared Workshops, Billeting Orders (Housing); Oath Supper, Court Gossip, Forced Pageantry, Officers' Feast, Victory Procession, Public Disputation (Faith); Ransomed Kin, Shield Escorts, Travelling Tutors, Border Oaths, Roadside Alms (Migration); Sworn Patrols, Curfew Rounds (Death) |
| **Reckoning** | Monster Hunting (Death): it attacks Monsters |

No admitted piece produces Resistance on a lunar trigger, so Rite and Growth
start empty. They exist for new content.

Conditions and filters:
- **Residency filters are dropped.** `stranger adults` becomes `adults`, which
  makes Ransomed Kin and Roadside Alms broader. Age, specialty and allegiance
  filters stay.
- **Relief** (Frontier Relief, Ration Roll, Capital Dole) still reads this
  moon's meal. Influence follows Feast, so the meaning holds.
- **Housed** (Civic Registers) becomes "this region's stage needs were fully
  supplied this moon". Below the cap is always true, so the old meaning would
  be empty.
- **Food-phase producers** were before-meals producers, and Work precedes
  Feast. Housing and Death producers now produce before the meal, a small buff.
- **Construction** recipes, which activated on Housing, pay in Work after
  production.

A test pins this table against the compiled content.

## 4. Population

- **Residency is collapsed.** The ledger keeps its bin layout, but this ruleset
  uses one residency value. Every population routine (allocation, filters,
  conversion, births, aging) then runs unchanged on one class. Conquest
  survivors keep their age and specialty and change only allegiance.
- **One happiness and faith record per region.** The current per-class rules
  apply to it. Evidence comes from the meal (as today) and the upkeep cap
  (§1.3).
- **Defection replaces faith displacement.** Today a region at Bronze faith
  with Negative happiness sends the displaced share into migration. In this
  ruleset, the same share leaves its allegiance in Rite and becomes
  unaffiliated, staying in the region. The selection uses the same
  deterministic allocation over adults, loyal bins first. This lowers the
  holder's share before Influence checks control. Cam kept defection on
  7 Dec after the step-3c comparison. The prototype setting `collapse`
  (`defect`, default; `emigrate`, proportional across adults; `return`)
  keeps the alternatives available for tuning.
- **Starvation:** when the starvation streak triggers, the unfed share dies
  instead of migrating. Deaths count in history, so they feed loss-scaled
  content and Chaos loss pressure as today.

## 5. The realm board and Mandates

### 5.1 Board

- A civilization-wide row of Mandate slots, shown with Prestige.
- **Slots:** 2, plus 1 per player-held region at Town or above, at most 5.
  Losing a slot leaves the rightmost Mandate inactive, not removed, until a
  slot returns.
- **Opening:** the board starts with Contented Realm in the first slot.
- Mandates pay Prestige in Rite, left to right, with the carry in §5.3.
  Income credits the shared treasury as node Prestige does today.

### 5.2 What Mandates replace

The territory term of node Prestige is removed: floor(population / 20) per
player region per completed node. The rest of node income (3 + Cunning, plus
family bonuses) is unchanged, as are Legacy and starting Prestige.

Income becomes a rate per moon instead of a lump per node. Long nodes now earn
more while they run. Short nodes lose their advantage.

### 5.3 Mandates as data

Mandates are a new gamepiece kind with one generalized DSL operation,
`prestigeIncome`:
- a `measure` from a closed vocabulary;
- integer `weights` by the measure's grade;
- a `divisor`;
- an optional `consume` (Stock drawn per counted unit, from that region's reach;
  units that can't be supplied don't count).

Income per moon is floor((carry + Σ weight × count) / divisor). The integer
remainder is carried per slot to the next moon, so small realms are not
rounded to zero every moon. A Mandate that leaves its slot drops its carry.

| Measure | Counts | Grades |
| --- | --- | --- |
| `loyalResidents` | player-allied residents of player-held regions | the region's happiness: Negative, Neutral, Positive |
| `heldRegions` | player-held regions | stage |
| `suppliedRegions` | player-held regions with all needs supplied this moon | stage |
| `faithfulResidents` | residents of player-held regions | the region's faith tier |
| `containment` | player-held regions, counted only while Resistance ≥ accumulated Chaos | none |
| `research` | Research gained this moon | none |
| `repelledAttacks` | Monster attacks repelled this moon, weighted by Strength | none |

### 5.4 First-pass Mandates (*tune* all weights and divisors)

| Mandate | Pool | Rule |
| --- | --- | --- |
| **Contented Realm** (opening) | Common | Loyal residents: Negative 0, Neutral 1, Positive 2. Divisor *D* |
| Charter of Towns | Common | Held regions by stage: Hamlet 0, Village 1, Town 3, City 6. Divisor 4 |
| Provisioned Realm | Common | Supplied regions: 1 each. Divisor 2 |
| Tribute | Common | Held regions at Town or above: consume 1 Currency each, +2 each |
| Wardens' Mandate | Common | Containment: 1 per held region. Divisor 2 |
| Mandate of Faith | Common | Faithful residents: Bronze 0, Silver 1, Gold 2, Diamond 3. Divisor *D* |
| Mandate of Learning | Scholar | Research: 1 per 2 Research |
| Mandate of Arms | Warrior | Repelled attacks: 1 per Strength repelled |

*D* is calibrated, not guessed. On the full-map opening seeds, the median
Prestige per year over years 0–30, with the full game's typical node lengths,
must be within ±20% of today's. Neutral is the opening norm, so Contented Realm
alone reproduces today's income. Unhappy realms earn less.

The provisional *D* = 530 came from floor(population / 20) per node at about
one node per 5 years, or population / 533 a moon at Neutral. The step-3
bot calibrated *D* = 900. See the [tuning audit](history/2026-12-06-step-3.md).

### 5.5 Getting Mandates

- A new Life Map family, **Court**, offers 3 Mandates drawn on `vassalSeed`.
  The player can buy one per visit, into an empty slot or replacing a Mandate.
  The replaced Mandate is discarded.
- **Prices** *tune*: 30 Prestige, plus 10 to replace. The node costs a Balance
  medium band of 5 years.
- **Weights:** Court uses Public Works' family weights at the Mid and Late
  timings. It never appears at Early timing.
- Class Mandates follow the class pool rules, as Practices do.

**Name clash:** an Heirloom is already called "Mandate" (the once-per-life
death prevention). In this ruleset, the prototype's content compile labels it
"Reprieve" (Cam, 6 Dec: accepted).

## 6. Practice slots and shop tiers

- **Slots:** a region's unlocked Practice slots equal its stage's slots. The
  4th and 5th slot Prestige purchases are not offered.
- **Tier cap:** the stage of the Vassal's current region (`locationRegionId`)
  caps the offer tier. A card's minimum quality still has to fit under the cap.
- **Odds:** Research shifts them toward the cap.
  - Today's Silver formula generalizes to each step. The chance of the cap
    tier is 10% plus up to 40%, linear between `researchTierThreshold` and
    `researchTierFullThreshold`. The remaining chance splits evenly over the
    lower tiers. *Tune:* thresholds 0/120 at Silver, 120/360 at Gold, 360/700
    at Diamond.
  - Discovery adds +25 percentage points toward the cap for the next shop,
    instead of granting one higher tier.
  - Scholar Ingenuity rolls work as today, but stop at the cap.
- **Purchases install** where they do today. The spec audit confirms whether a
  shop can place a Practice outside the Vassal's region. If it can, the slot
  rules of the target region apply.

## 7. Structures and Housing

- Housing values are ignored in this ruleset. The population cap is the
  stage's.
- **Removed** from offers and map seeds: Mud House, Timber House, Stone House,
  Longhouse, Crumbling Cottages, Crowded Tenement. Their cells are freed in
  opening layouts.
- **Kept without Housing:** Veterans' Hearth and Garrison Barracks, for their
  other effects.
- Public Works drops its Housing category, so its offers come from Stock
  capacity and Special.
- Structure capacity (5–8 cells) is unchanged.

## 8. Vassal choices

Life Map generation, families, costs, mortality, signatures, Heirlooms,
Commissions and Legacy are unchanged. Court is added. The Life Map screen
shows only the nodes the Vassal can enter next, as cards on one page. The
forecast is unchanged.

## 9. State, replay and integration

- **Ruleset:** a new `rulesetId` value. Content compilation applies:
  - the §3 activation and filter remap;
  - §7 Housing and Structure removals;
  - the Mandate definitions and the Court family;
  - the Reprieve label.
- **The stage table** selects the §2 phase steps for this ruleset. With the id
  absent, today's table and code paths run.
- **New serialized state:**
  - per region: `stage`, `needStreak`, `lastNeeds` (per need: required,
    supplied);
  - civilization: `realmBoard` (Mandate ids or null), `lastMandateIncome`
    and `mandateCarry` (per slot).

  These are written in a prototype extension that is absent from
  non-prototype saves, so their bytes don't change. Native prototype saves
  carry prototype schema `1`.
- **Actions:** Court purchases use the existing staged shop actions. Stage
  advancement is automatic and needs no action.
- **Determinism and replay:**
  - Court offers draw on `vassalSeed`, like other node content. Shop tiers
    draw as today.
  - Births draw the same RNG when blocked.
  - Arithmetic is integer except where an existing rule already uses doubles.
  - Live play, restore and `rebuildStateAtSecond` must agree.
  - Windows and Android per-second hashes must match.
- **Layering:** all rules live in `waffle_sim`. UI reads view models.
- **Unchanged hashes:**
  - full `verify-native.ps1` passes;
  - step windows, the L0 corpus, existing native cases and the full-game
    replay checkpoints are byte-identical;
  - `src/` has no diff.

## 10. Bot and audit

**Bot.** A headless CLI plays the prototype:
- greedy by forecast end year over the next nodes' options, including Court;
- a free-only variant that never spends Prestige;
- a fixed-script variant for regression.

**Seeds.** Tune on 24 fixed seeds. Accept on 200 fresh seeds whose range is
declared in this file before the run.

Acceptance targets:

| Metric | Target |
| --- | --- |
| Greedy runs reaching a Town by year 60 | ≥ 70% |
| Greedy runs reaching a City at any point | 20–60% |
| Output channels (Edible, Construction, Tool, Metal, Currency, conversion, Prestige) tripled one at a time | each moves median extinction year or stage count materially; none moves it more than about 3× the weakest |
| Region-moons at the population cap with the next need not producible within reach | < 25% |
| Region-moons at the population cap overall | < 50% |
| Prestige per year at years 0–30 | within ±20% of the full game |
| Held Prestige at Vassal death (greedy median) | < 2× the most expensive offer available |
| Greedy against free-only | median extinction year clearly later (≥ 25%) |
| Contented Realm share of Mandate income in greedy runs | < 70% (other Mandates are worth taking) |
| Forecast speed | no worse than the full-map ruleset on the same seed |

Also report the highest Edible per region-moon reached and the cards that
produced it. On paper, five Common Practices top out near 15–20 a moon, and
class engines with imported inputs reach 55–80. Trail Provisioning's Monster
Trophy bonus has no cap, so only Stock capacity limits it; flag runs where
capacity Structures let it run away.

Reports go to `native/proto/regional-stages/history/`. Large sweeps go to
ignored `artifacts/regional-stages/`.

## 11. UI minimum

- **Atlas:** stage glyph on region labels.
- **Regional board and Settlement:** a "To advance" panel showing:
  - population against the threshold;
  - each need as supplied, short or unavailable, with its source region;
  - the proving streak (n of 4);
  - what the next stage gives (cap, slot, tier).
- **Slots and shop tier** are labelled with the reason ("Town: 4 slots, Gold").
- **Realm board:** a sheet opened from the HUD Prestige readout. Mandate cards
  show the last moon's income. The Prestige tooltip lists income per Mandate.
- **Moon compass:** Work, Feast, Growth, Rite, Influence, Reckoning.
- **Demographics:** no residency.
- **Life Map:** one page of next choices.

Everything follows the layout-parity rules, with the realm board and the
"To advance" panel as additions. Coordinate with the UX thread and check with
`--fit-smoke` at phone presets.

## 12. Decisions

Settled by Cam on 6 Dec 2026:

1. **Scale:** the City threshold is 400, fitted to today's food economy.
2. **Rename:** the "Mandate" Heirloom is labelled "Reprieve" in this ruleset.
3. **Biome needs:** deferred until the stage UX has been playtested (§1.2).
