---
name: change-vassal-life-map
description: Vassal candidates, Life Map generation, node decisions, shops, Prestige and succession.
---

# Change Vassals and the Life Map

Start with [Vassal rules](../../../native/src/sim/vassal/) for candidates,
graph, choices, shop drafts and resolution. Trace a submitted choice from
[dispatch](../../../native/src/sim/step/actions.cpp) through its scheduled
result. For presentation use [UI routes](../../../ai/repository-map.md#ui-routes).
The [browser generator and lifecycle](../../../src/model/vassal-life-map/README.md)
provide the standard reference. Regional Stages adds Court and a different
choice presentation.

Check selection, eligibility, revision or undo, rejected input, payment,
time cost and replay through resolution. Keep named RNG streams independent.
For progression changes include retirement or death and the next tenure.
