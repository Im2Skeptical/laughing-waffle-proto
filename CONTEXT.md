# Game glossary

[Rules and examples](ai/sim.md) · [Screens](ai/ui.md) · [Engine contracts](ai/ai-context.md)

## Land and people

| Term | Meaning |
| --- | --- |
| Region | A polygon on the Atlas. Sharing an edge and having a road connection are separate relationships. |
| Settlement | A region's local people, board and economy. A neutral storefront can trade before its board activates. |
| Controller or holder | Faction governing a region. The Crown is the remnant faction. A Warlord is a founder choice. |
| Allegiance | Who a person supports. Conversion changes it. A resident can support a different faction from the holder. |
| Specialty | A role such as Scholar or Warrior. Training changes it. Specialists count within the population. |
| Residency | Villager or Stranger in standard rules. Regional Stages removes this distinction. |
| Cohort | People sharing demographic attributes. Age, allegiance and specialty are separate. |
| Force | Military strength available to hold or contest a region. |
| Unrest | Temporary loss of control with local simulation continuing and peaceful claims blocked. |
| Chaos, Creep, Monster Spawn | Chaos contributes to the shared Creep meter. Filling it triggers a Spawn event. |

## Building an economy

| Term | Meaning |
| --- | --- |
| Practice | Card in a local Practice space. It can act on a schedule or accumulate Charge. |
| Structure | Construction occupying one or more adjacent cells on a separate strip. |
| Stock and provider | A Practice hosts material. A provider supplies it to a recipe. |
| Stock Trait | A property of material, such as Edible or Currency. A Card Tag classifies the piece itself. |
| Charge and Discharge | Private meter and automatic payoff when full and legal. Charge cannot pay another card's recipe. |
| Output and Capacity | How much a Practice produces and how much it can store. Each multiplier starts at ×1 and adds its own contributions. |
| Stage | In Regional Stages, Hamlet, Village, Town or City. Determines local limits and caps shop tier. |
| Mandate | A Realm board income rule in Regional Stages. The standard Heirloom Mandate of Heaven appears as Reprieve there. |

## Decisions and time

| Term | Meaning |
| --- | --- |
| Vassal and tenure | One active character and their period of service. The lineage continues across tenures. |
| Life Map | The Vassal's generated paths and decision nodes. Lifegraph also names the browser editor for this graph. |
| Prestige | Faction treasury carried through succession. |
| Heirloom | An item that can pass to a successor through inheritance. |
| Draft and confirmation | Staged choices and the action that commits them. |
| Moon phase and season | Steps on separate lunar and solar calendars. Four seasons make a year. |
| Present | The committed point in the run. The Present control returns there. |
| Forecast | A projection from committed state. Reveal determines how far the player can browse. |
| Timegraph | History and forecast display. Scrubbing changes viewed time while committed history stays intact. |
| Case | A disposable native snapshot with panel information for reproducing a situation. |

For implementation terms such as `tSec`, `state.rng` and `gameConfig` use
the [engine contracts](ai/ai-context.md). For browser editors and drafts
use the [Development Lab](docs/development-lab.md).
