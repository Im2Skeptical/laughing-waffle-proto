# Regional Stages decisions

The prototype is playable on main. [Launch it](../../README.md#shared-core-and-build-profiles)
in Development. The [design](DESIGN.md) captures the December 2026 decisions.
The earlier Realm experiment is closed. This version keeps Life Map generation
and changes the choices shown to the player.

## Decisions

| Decision | Choice | Source |
| --- | --- | --- |
| Runtime | Native `waffle_sim` ruleset variant, `full-map-stages-v1`; non-prototype hashes unchanged; browser untouched | Plan rev. 1, accepted |
| Stage order | Hamlet → Village → Town → City | Cam, 6 Dec |
| Access | Supply: needs are drawn as Stock each moon, from local and connected reach | Cam, 6 Dec |
| Unhappy cohorts | Lose allegiance (become unaffiliated) instead of migrating. Kept after the step-3c comparison with emigrate and return, which stay available as a prototype setting | Cam, 6 Dec; reconfirmed 7 Dec |
| Piece phases | By job, not position | Cam, 6 Dec |
| Stage values | Accepted as a starting point, with the City threshold at 400 to fit today's food economy | Cam, 6 Dec |
| Biome requirements | Deferred until the stage UX is playtested; needs stay data so they can be added later | Cam, 6 Dec |
| Realm board | In this pass; Mandates replace the population term of node Prestige | Cam, 6 Dec |
| Mandate of Heaven Heirloom | Labelled "Reprieve" in this ruleset | Cam, 6 Dec |
| City reach | No bot reaches City (the Ore/Fuel → Smelting → Toolmaking chain spans several shops). Keep City needs and judge reachability in Cam's playtest | Cam, 7 Dec |

## Evidence

- [Initial tuning and calibration](history/2026-12-06-step-3.md)
- [Follow-up balance audit](history/2026-12-06-step-3b.md)
- [Collapse alternatives](history/2026-12-07-step-3c.md)
- [Playable cases and fit results](history/2026-12-07-step-4.md)

Physical phone playtesting and City reachability remain open. Record results
in the [work plan](../../WORKPLAN.md).
