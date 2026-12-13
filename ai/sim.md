# How a run works

The title's **New game** uses standard rules on main. Development builds
also offer [Regional Stages](#regional-stages). A build profile can swap
which one the title starts. Browser lab scenarios can have different maps,
economies and settings. Always identify the ruleset and seed when comparing runs.

## New game

[The native session](../native/src/app/connected_session.cpp) reads
`gameConfig` from `game/opening.json`. The packaged source is the
[seed-1 fixture](../native/reference/fixtures/seed-1/state-0.json).
[World generation](../native/src/sim/world/new_game.cpp) uses the requested
seed to build a fresh map. The fixture's seed does **not** fix the player's map.

The standard opening (`full-map-redesign-v1`) has 20 regions.

| Count | Starting position |
| ---: | --- |
| 2 | The player holds both ends of a randomly selected eligible road. The first in region order is the capital. |
| 14 | The Crown holds a distant capital, three adjacent provinces and ten towns. The core has loyal civilian majorities. Minority garrisons hold the outer towns. |
| 3 | Neutral towns offer priced goods. Their populations stay fixed and their boards activate on first control. |
| 1 | A Monster occupies a separate region with a ruined settlement. |

For starting cohorts and defenses see [Crown opening](../docs/crown-minority-opening.md).
For inherited boards see [starter economy](../docs/starter-economy.md)
and [supply chains](../docs/remnant-supply-cards.md).

## One second

[Dispatch order](../native/src/sim/step/advance_second.cpp) matters when
several events coincide. Run the settlement prelude, then any seasonal
Practices before that second's moon phase. Spring also records a death
baseline. After phase work, drain phase events, check the Vassal if the run
continues and flush pending results. Time costs pass through these same rules.

The solar year has four seasons. The moon has six phases. Their boundaries
are independent. In the standard opening each season lasts eight seconds
and a phase lasts one second.

| Standard phase | What to trace |
| --- | --- |
| Birth | Births, age changes and population cohorts |
| Food | Meals, after-meal Practices and garrison upkeep |
| Housing | Shelter and displacement |
| Faith | Food and Housing evidence, happiness and Faith |
| Migration | Migration Practices, departures and arrivals |
| Death | Deaths, Death Practices, territorial control and Monster pressure |

## Settlement engines

- A **Practice** occupies one space. Standard player towns start with three
  installed. Unlock spaces four and five once per town for 10 and 30 Prestige
  through the shop. Emptying a space preserves the unlock. **Structures**
  use a separate strip of contiguous cells.
- **Stock** stays with its provider. Recipes match Stock Traits and resolve
  actual supply. A displayed total alone cannot establish that a particular
  recipe can pay. Check provider order, connections, allegiance and prices.
- **Scheduled** Practices run on their specified boundary or event.
  **Charge** is private to a Practice. A legal full meter Discharges
  automatically, at most once per root event chain. Blocked or refilled
  Charge can remain. Workers affect incoming Charge independently of the
  Discharge payoff.
- [Output and Capacity](../docs/output-capacity-multipliers.md) have separate
  additive multipliers. A full store can hide a production increase.
  [Synthesis and Monster Trophies](../docs/practice-keywords.md) are class
  mechanics. Check the captured definition for eligibility and scope.

See [practice execution](../native/src/sim/practice/), [population and site
access](../native/src/sim/settlement/README.md) and [card authoring](../docs/card-design-guide.md).

## People and control

The [population ledger](../native/src/sim/settlement/population.cpp) keeps
age, specialty, residency and allegiance distinct. Training changes specialty.
Conversion changes allegiance. Control belongs to the region. A new holder
can inherit residents and Influence Practices loyal to another faction.

For a populated holding, the baseline loyal share is 70%. Force lowers the
requirement with diminishing returns. At least one loyal resident is required.
[Control checks](../native/src/sim/territory/control.cpp) evaluate the same
pre-transfer board before applying changes. Peaceful claims require 75%
support on two consecutive eligible checks. Conquest is separate.

Failed retention starts [Unrest](../docs/unrest.md). Local simulation
continues without a controller. Peaceful claims are blocked. With the default
settings each affected region adds one Chaos per year for ten years, then
becomes ordinarily unheld. Losing the last player holding ends a standard run.

Chaos contributes to **Creep**. A full meter triggers a **Monster Spawn**.
Repelling a Monster increases its Strength. See [threat terminology](../docs/creep-and-monster-spawn.md)
and [escalation](../docs/monster-escalation.md).

## Vassals, decisions and succession

One Vassal acts at a time. The first choice is a Philosopher or Warlord.
Founding establishes a specialist class. The Life Map determines reachable
choices. Shop offers also depend on the captured pool, locks, class and tier.
Inspect [Vassal rules](../native/src/sim/vassal/) for generation, staging,
checkout, resolution and inheritance.

Prestige belongs to the faction and survives succession. In standard play,
each completed node earns a population contribution of one Prestige per full
20 people **in each player holding**. Two towns with 19 people each contribute
zero. This is only one part of [node income](../native/src/sim/vassal/resolution.cpp).

A death or retirement consumes one of ten tenures. Exhausting tenures ends
the run. Forecast loss is a prediction. The player can inspect it and return
to Present to make a different decision while the committed run is still live.

## Regional Stages

The native prototype (`full-map-stages-v1`) starts from the same map.
Player settlements start as Villages. A region's stage sets its population
cap and available Practice spaces. The Vassal's location caps shop tier.
Research changes the odds within that cap.

- The moon runs **Work → Feast → Growth → Rite → Influence → Reckoning**.
  Feast pays meals, garrison upkeep and supply needs. Growth checks advancement.
- Progress requires the population threshold and supplied needs for four
  consecutive moons. Losing eligibility resets the streak. Housing and
  Prestige slot purchases give way to stage limits.
- The prototype removes the Villager/Stranger split. Defection is the
  default collapse response. The Realm board's Mandates replace the
  population part of node income. The Life Map shows the next choices.

Use the [stage table](../native/src/sim/settlement/regional_stages.hpp),
[implementation](../native/src/sim/settlement/regional_stages.cpp) and
[prototype tests](../native/src/tests/regional_stages_test.cpp) for actual
values. [Design](../native/proto/regional-stages/DESIGN.md) records the intent.
