# Engine contracts

Game build version: `1.1.104`.

Use [native](../native/AGENTS.md) for the game. The browser is the frozen
reference. [Simulation](sim.md) distinguishes standard rules from Regional
Stages. Build versions, save schemas and prototype revisions are independent.

## What must survive a change

- **Time and replay.** `tSec` is the authoritative simulation second.
  Only simulation advances it. Given the same starting state, captured rules
  and ordered actions, live play, restore and replay must agree at every
  second. Browser replay uses `rebuildStateAtSecond(tSec)`. Native owns
  [its replay path](../native/src/sim/step/replay.cpp).
- **Randomness.** Use serialized `state.rng` streams. Preserve draw order,
  including on rejected actions. `baseSeed` identifies the run. The general,
  Vassal, Development, Life Map and portrait streams advance independently.
  Never use `Math.random()` for simulation.
- **State.** Keep the serialized GameState JSON-compatible. Native may use
  typed runtime storage. Keep platform objects, UI state and live editor
  drafts outside it. A run uses its own captured `gameConfig`. Previews own
  independent mutable state and may share immutable data.
- **Ownership.** Simulation owns rules. The session or controller coordinates
  actions, saves and forecasts. Views read and send input. Express gamepieces
  as data using the existing DSL. Extend it with reusable operations when
  needed.
- **Priority.** Native determinism across Windows and Android comes first,
  then performance, then exact browser parity. Record intentional deviations
  and explain mismatches. See [architecture](../native/ARCHITECTURE.md#priorities).

## Current schemas

`npm run check:docs` compares these browser and interchange versions with
source. [Native schema tooling](../native/schema/README.md) covers the adapter.
Check [native saves](../native/src/app/connected_save.cpp) separately.

- Game state v53 and runner saves v33.
- Run configuration includes schema-v31 Game Settings, Gamepieces and Life Map settings.
- Life Map generator settings v16 and serialized Life Map graph v9.
- Map Lab drafts v8 and scenario libraries v4.
- Vassal Lab draft/preset schema v5.
- Life Map Lab drafts v2.
- Debug profile library/export v3.
- Named debug draft libraries v1.
