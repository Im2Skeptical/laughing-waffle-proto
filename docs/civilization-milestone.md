# Civilization milestone

The first pass made it possible to build a local economy, develop a Vassal
and contest territory. Standard full-map play carries those systems forward.
[Game design](game-design.md) sets direction. [How a run works](../ai/sim.md)
describes the current rules.

## What carried forward

| System | Standard play | Background |
| --- | --- | --- |
| Economy | Practices host Stock. Structures support them. Supply depends on ownership, roads, adjacency and priced storefronts. | [Starter economy](starter-economy.md), [remnant supply](remnant-supply-cards.md) |
| People | Residency, age, specialty and allegiance are independent. Training and conversion can affect the same person. | [Population UX](regional-population-ux-integration.md) |
| Territory | The Crown holds a developed core and minority garrisons. Local Force affects retention. | [Crown opening](crown-minority-opening.md), [Unrest](unrest.md) |
| Threat | Chaos feeds Creep. Monster Spawns test local defenses. | [Threats](creep-and-monster-spawn.md), [escalation](monster-escalation.md) |
| Progression | Vassals take successive decisions, develop a class and pass on Heirlooms. Prestige persists across tenures. | [Full-map integration](full-map-main-integration.md), [keywords](practice-keywords.md) |

The [Regional Stages prototype](../native/proto/regional-stages/DESIGN.md)
tests a different moon, stage limits, supply, shop tiers and Mandates.
Keep results for that ruleset separate.

## What remains provisional

- The first pass concentrated on Common, Scholar and Warrior content.
  Priest, Merchant, expanded Elder Order mechanics, rival AI, tactical
  combat and equipment crafting were outside that scope.
- The [workbook report](civcontent-2.6-implementation.md) records simplified
  secondary effects and deviations. The [pool review](full-map-content-disposition.md)
  and [card pass](card-content-pass.md) document later selections. Registered
  cards can be locked or reserved for inherited towns.
- The original four neutral templates and their fixed inventories still
  matter for lab scenarios. Use the full-map opening for ordinary play.
  Old extinction targets and seed timings belong to their individual fixtures.

## Playtest questions

Can players assemble a working engine before the next crisis? Do class,
slot and supply constraints produce different viable openings? Can players
tell why they lost a region or why a projected collapse moved? In Regional
Stages, can they identify and sustain the supply chain needed for City?

The [first-pass record](civilization-first-pass.md) keeps the scope,
tradeoffs, acceptance cases and reproduction commands. See
[native work](../native/WORKPLAN.md) for active tasks.
