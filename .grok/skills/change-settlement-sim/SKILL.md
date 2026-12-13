---
name: change-settlement-sim
description: Settlement ticks, cohorts, Stock, Practices, moon phases and territorial control.
---

# Change settlement rules

Identify the [ruleset](../../../ai/sim.md) and follow the
[simulation routes](../../../ai/repository-map.md#simulation-routes).
Start at [second dispatch](../../../native/src/sim/step/advance_second.cpp).
The [settlement guide](../../../native/src/sim/settlement/README.md) explains
authored order and when derived totals need refreshing. For a new or
revised piece use [add-gamepiece](../../../.agents/skills/add-gamepiece/SKILL.md).

Check a boundary on both sides, including a coincident season and moon
where relevant. Cover provider or cohort order, blocked costs, RNG,
save/restore and replay. Test standard and Regional Stages separately
when changing shared code.
