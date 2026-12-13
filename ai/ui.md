# Screens and controls

Use the [layout specification](../native/docs/layout-parity.md) for placement
and proportions. Start comparisons with the illustrated browser reference
at phone landscape size. Development graphics modes omit important layers.

## From the title to a decision

1. **New game** opens slot selection. The game prepares the opening forecast.
   The guided reveal shows what happens if the player does nothing.
   Foreseen extinction leaves a live run at Present.
2. **Atlas** fills the screen behind a slim HUD and a bottom dock. Select a
   region to see its floating board. Select it again to open Settlement.
   The dock also offers Settlement and Vassal navigation.
3. **Settlement** shows the local board, population and supply. Inspect a
   piece for its inputs, timing, output, storage and contributions. Check
   allegiance and Force separately from population.
4. **Choose Vassal** starts the current tenure. Open a reachable node on
   the **Life Map** to compare choices. In Regional Stages the page focuses
   on the next choices.
5. **Shop and decisions** open over the playfield. Inspect an offer, stage
   its placement or replacement and check the total before checkout. A slot
   unlock and a card purchase are separate costs in standard play. Check
   undo and blocked choices as well as the successful path.

## Reading time

The parchment timegraph, Hold lever and Sun/Moon compass stay together.
Select Chaos, Resources or Population and check the scope before comparing
values. Use the key to identify series. Scrub to inspect a revealed second.
Hold keeps the inspected moment, and **Present** returns to committed time.
Time navigation never spends a Vassal's time or edits history.

A choice that advances the run changes the forecast. The old trace can
remain visible during replacement. Keep the displayed world, card readings
and graph cursor on the same second. See [presentation timing](visual-overhaul.md#time-first-rendering-contract)
and [forecast boundaries](../native/docs/timegraph-core.md).

## Reproducing a screen

- [Native cases](../native/README.md#native-cases) preserve a moment and
  panel in a disposable Development session. On Windows use F6 to capture,
  F5 to reload presentation assets and F8 for diagnostics.
- Use the [phone fit checks](../native/docs/layout-parity.md#n07i-overflow-audit)
  for primary content. Verify touch, press, disabled and focus states.
  Long collections and detailed readings can scroll within their bounds.
- The [browser lab](../docs/development-lab.md) owns authoring, Museum
  and Gym. [Browser test links](../docs/agent-test-links-prototype.md)
  and native cases use different loaders. For source files and probes see
  the [repository map](repository-map.md).
