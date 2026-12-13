# Documentation index

For the active game, start with [how a run works](../ai/sim.md) or
[screens and controls](../ai/ui.md). For the next task see the
[native work plan](../native/WORKPLAN.md). Use [source and tests](../ai/repository-map.md)
to check behavior against the relevant ruleset.

## Design and implementation

| Question | Where to look |
| --- | --- |
| What is the game trying to achieve? | [Gameplay pillars](game-design.md), [art and UX](aesthetic-ux-design.md), [glossary](../CONTEXT.md) |
| How do I run and change it? | [Native build guide](../native/README.md), [architecture](../native/ARCHITECTURE.md), [development workflow](development-workflow.md) |
| What changes in the prototype? | [Regional Stages](../native/proto/regional-stages/DESIGN.md) and its [playtest evidence](../native/proto/regional-stages/history/) |
| How do I evaluate a change? | [Engine contracts](../ai/ai-context.md), [timegraph guardrails](timegraph-optimisation-guardrails.md), [layout](../native/docs/layout-parity.md), [native cases](../native/README.md#native-cases) |
| How does the standard economy start? | [Starter pieces](starter-economy.md), [supply chains](remnant-supply-cards.md), [Crown opening](crown-minority-opening.md), [Unrest](unrest.md) |
| How do card mechanics fit together? | [Design guide](card-design-guide.md), [keywords](practice-keywords.md), [multipliers](output-capacity-multipliers.md), [threats](creep-and-monster-spawn.md), [Monster escalation](monster-escalation.md) |
| Where is the artwork? | [Presentation](../ai/visual-overhaul.md), [art library](../images/dark-fantasy/README.md), [illustration skill](../.agents/skills/illustrate-gamepiece/SKILL.md) |
| How do I use the browser tools? | [Development Lab](development-lab.md), [browser capture](agent-test-links-prototype.md), [effects](../Designer%20Docs/Effect-Op-Dictionary.md), [triggers](../Designer%20Docs/Trigger-Dictionary.md), [targets](../Designer%20Docs/Targeting-Dictionary.md) |

## Reading older material

A design records intent. A report describes a particular build. If they
disagree, check the ruleset and revision, then trace the running code or
fixture. Flag a conflict with an agreed decision before changing the rule.

- [Civilization milestone](civilization-milestone.md) maps the initial scope
  to the later full-map changes. [CivContent](civcontent-2.6-implementation.md)
  and [pool reviews](full-map-content-disposition.md) explain where cards came
  from. Use captured content for the actual pool.
- [Decisions](decisions-log.md), [research](research/), [prototype reviews](prototypes/)
  and [earlier agent records](../ai/history/) preserve the context of previous
  choices. Conclusions and timing measurements belong to their original builds.
- The [native engineering log](../native/WORKLOG.md) preserves verification,
  handoffs and open questions at the time. The [work plan](../native/WORKPLAN.md)
  lists what still needs attention. [Maintenance](repository-maintenance.md)
  describes checks and recovery.
