---
name: add-gamepiece
description: Propose, implement or tune Practice and Structure cards. Route card artwork to illustrate-gamepiece.
---

# Create or tune a card

Read [game design](../../../docs/game-design.md) and the
[card design guide](../../../docs/card-design-guide.md). Identify standard
or Regional Stages rules. For a number change, check the affected recipe
and tests. For artwork alone follow [illustrate-gamepiece](../illustrate-gamepiece/SKILL.md).

## Proposal

Give the class, minimum tier, role, trigger, inputs, scope, scaling,
payoff and space cost. Show how to obtain its enablers and start the
engine, what can stop it and which design pillar it serves. Distinguish
unlock tier from quality. Mark open tuning choices. Stop here for a proposal.

## Playable content

1. Trace a comparable piece from the run's `gameConfig` through
   [content admission](../../../native/src/sim/README.md#captured-content).
   [New Game](../../../native/src/app/connected_session.cpp) reads the config
   in [the opening fixture](../../../native/reference/fixtures/seed-1/state-0.json).
   Preserve the frozen browser and reference evidence. Keep native-only
   changes in native content or ruleset data. A browser draft affects
   only runs that capture it.
2. Use the [mechanics catalogue](../../../docs/card-design-guide.md#mechanics-catalogue),
   [effects](../../../Designer%20Docs/Effect-Op-Dictionary.md),
   [triggers](../../../Designer%20Docs/Trigger-Dictionary.md) and
   [targets](../../../Designer%20Docs/Targeting-Dictionary.md). Reuse DSL
   operations. For a missing capability add a shared resolver, real emitter
   and tests. Check the [native interpreter](../../../native/src/sim/practice/)
   and [card readings](../../../native/src/ui/card_rules.cpp).
3. Verify the acquisition path. Check class, minimum tier, Research, locks,
   shop eligibility and any map-only restrictions. Account for space,
   replacement, actual payment and the ruleset's activation timing.
4. For new art follow [illustrate-gamepiece](../illustrate-gamepiece/SKILL.md)
   before selecting references or prompting.

## Evidence

Exercise a real trigger and blocked case. Check inputs, workers,
retained Stock, Output and Capacity separately. For Charge include refill
and chain limits. Test save continuation and replay. Preserve workbook
provenance. Show the installed card and linked explanations at phone size
using the [native verification and case workflow](../../../native/AGENTS.md).
