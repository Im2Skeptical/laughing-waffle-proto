# Regional stages prototype: plan and decisions

Branch `proto/stops-simple-moon`, from `main` at v1.1.101 (`c71c8a2d`). The
spec is [DESIGN.md](DESIGN.md). This file records scope, decisions and the
order of work.

## Background

The Realm prototype (`archive/proto-realm-rev9`) is closed. Two of its ideas
were proposed for the main game: no Lifegraph and a simple moon. Plan
revision 1 (6 Dec) carried both over as Realm built them, including stops and
a death schedule. Cam replaced that with the scope below.

## Scope (Cam, 6 Dec 2026)

1. **Vassal choices without the graph.** Keep Life Map generation and rules.
   Show the next choices on one page. Judge further once native matches the
   browser better.
2. **The simple moon:** Work, Feast, Growth, Rite, Influence, Reckoning,
   reviewed phase by phase.
3. **Population:** remove residency and migration. Keep age, allegiance,
   specialties, happiness and faith.
4. **Regional stages** (Hamlet, Village, Town, City), the main new idea.
   - Advancing needs population and access to Stock. Biome-specific
     requirements are deferred until the stage UX has been playtested.
   - The stage sets the population cap (replacing Housing) and the Practice
     slots (replacing the Prestige slot purchases).
   - The Vassal's region caps shop tiers. Research becomes odds within that cap.
   - Inspirations: Slipways, Anno.
5. **Realm board of Mandates.** Each is a goal that pays Prestige. The first is
   today's population income, counting happy residents under control. Similar
   to Realm's Law board.

UX polish is handled in a separate thread. This prototype adds only the
display its systems need.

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
| Mandate Heirloom | Labelled "Reprieve" in this ruleset | Cam, 6 Dec |
| City reach | No bot reaches City (the Ore/Fuel → Smelting → Toolmaking chain spans several shops). Keep City needs and judge reachability in Cam's playtest | Cam, 7 Dec |

## Order of work

Claude specs and audits. Implementation is delegated to Codex `gpt-6.2-sol`
(`reasoningEffort: high`) in this worktree. Claude re-runs builds and tests
after each step. Commits stay local until Cam asks for a push.

1. **Spec:** DESIGN.md, for Cam's review.
2. **Headless rules:** DESIGN §1–7 and §9, with a CLI and the bot (§10).
   - Tests: the unchanged-hash gate, round-trip, replay, Windows/Android
     agreement, the piece-phase table, need producibility, stage advancement
     and Mandate income.
3. **Audit and tuning:** DESIGN §10, accepted on fresh seeds.
4. **Playable slice:** DESIGN §11, native cases and phone-fit checks, then
   Cam's playtest.
