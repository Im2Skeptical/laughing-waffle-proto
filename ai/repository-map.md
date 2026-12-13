# Source and test map

Start at the row that matches the question. Paths in the first two tables
are relative to [native/src](../native/src/).

## Simulation routes

| Question | Entry point | Follow through |
| --- | --- | --- |
| What gets loaded? | [app/connected_session.cpp](../native/src/app/connected_session.cpp) | [New Game](../native/src/sim/world/new_game.cpp), [captured content](../native/src/sim/README.md#captured-content), [save reader](../native/src/app/connected_save.cpp) |
| What happens this second? | [sim/step/advance_second.cpp](../native/src/sim/step/advance_second.cpp) | [phase implementations](../native/src/sim/stages/) and [local state](../native/src/sim/settlement/README.md) |
| Can this Practice run and pay? | [recipes](../native/src/sim/practice/recipes.cpp) | [Stock](../native/src/sim/practice/stock.cpp), [events](../native/src/sim/practice/events.cpp), [drain](../native/src/sim/practice/drain.cpp) |
| Who holds a region? | [control](../native/src/sim/territory/control.cpp) | [population](../native/src/sim/settlement/population.cpp), [Monster Spawn](../native/src/sim/territory/spawn.cpp) |
| Which rules change in Regional Stages? | [settings](../native/src/sim/settlement/regional_stages.hpp) | [rules](../native/src/sim/settlement/regional_stages.cpp), [tests](../native/src/tests/regional_stages_test.cpp) |
| How does a decision take effect? | [dispatch](../native/src/sim/step/actions.cpp) | [Vassal actions](../native/src/sim/vassal/actions.cpp), [node draft](../native/src/sim/vassal/node_actions.cpp), [resolution](../native/src/sim/vassal/resolution.cpp) |
| Why did two runs differ? | [replay](../native/src/sim/step/replay.cpp) | [core math and RNG](../native/src/core/README.md), [reference tools](../native/reference/README.md), [schema](../native/schema/README.md), [divergences](../native/spec/divergences.md) |

## UI routes

[UI files](../native/assets/ui/) define layout and styles. The
[layout registry](../native/src/app/connected_layout.hpp) names the fragments.
Follow a control's ID or `data-op` through [app](../native/src/app/) and
the [read models](../native/src/ui/).

| Screen | Start here |
| --- | --- |
| Launch, saves, outcomes | [shell](../native/src/app/connected_shell.cpp), [shell view](../native/src/app/connected_shell_view.cpp), [run view](../native/src/app/connected_run_view.cpp) |
| Atlas, dock and time controls | [map](../native/src/app/connected_map.cpp), [controls](../native/src/app/connected_controls.cpp), [calendar](../native/src/app/connected_calendar.cpp) |
| Settlement and cards | [settlement view](../native/src/app/connected_settlement_view.cpp), [piece face](../native/src/app/connected_piece_face.cpp), [rules text](../native/src/ui/card_rules.cpp) |
| Vassal and Life Map | [Vassal](../native/src/app/connected_vassal_view.cpp), [Life Map](../native/src/app/connected_life_view.cpp), [choices](../native/src/app/connected_choice_view.cpp), [shop](../native/src/app/connected_shop_view.cpp) |

### Timegraph

Read the [guardrails](../docs/timegraph-optimisation-guardrails.md).
[Forecast](../native/src/timegraph/forecast.cpp) owns generation work,
[time inspection](../native/src/ui/time_inspection.cpp) handles browsing,
[graph](../native/src/app/connected_graph.cpp) connects the view, and
[chart](../native/src/ui/forecast_chart.cpp) prepares the plot.
Keep the requested, published, revealed and displayed seconds distinct.

### Debug tools

Native [cases](../native/README.md#native-cases) and
[reload and timing](../native/README.md#development-iteration-on-windows)
support reproduction and inspection. [Developer tools scope](../native/docs/developer-tools-scope.md)
records the original port decisions.

The browser [Development Lab](../docs/development-lab.md) owns content review,
Lifegraph, Museum and Gym. Follow the [view map](../src/views/development-lab/README.md)
and [model map](../src/model/dev-lab/README.md). Use a captured run to test
admission. Editing a lab draft does not change native defaults.

## Frozen browser reference

| Area | Reference |
| --- | --- |
| Startup and UI | [UI root](../src/views/ui-root/README.md), [world map](../src/views/world-map/README.md), [node decisions](../src/views/vassal-node-decision/README.md) |
| World and simulation | [New Game](../src/model/new-game.js), [map](../src/model/regional-map/README.md), [settlements](../src/model/detailed-settlements/README.md), [Life Map](../src/model/vassal-life-map/README.md) |
| Time and history | [runner](../src/controllers/sim-runner/README.md), [timeline](../src/model/timeline/README.md), [forecast](../src/model/timegraph/README.md), [charts](../src/views/timegraphs/README.md) |
| Cards | [definitions](../src/defs/gamepieces/detailed-settlement-defs.js), [pool](../src/defs/gamepieces/full-map-defs.js), [mechanics](../src/defs/mechanics.js) |

## Proportional verification

- Documentation changes use `npm run check:docs`. Run `npm run verify` before
  committing. This includes the architecture, reachability, asset, build,
  preview and browser model checks. See [workflow](../docs/development-workflow.md).
- Native work uses [Windows verification](../native/README.md#pre-integration-verification).
  Filter CTest with `-R` for local iteration. For runtime changes check
  [step parity](../native/src/sim/README.md#step-parity), replay and affected
  native tests. For UI changes check [phone fit](../native/docs/layout-parity.md)
  and [reopen a case](../native/README.md#native-cases).
- For browser comparisons build first with `npm run build`. Choose
  `npm run probe:navigation`, `npm run probe:settlement`, `npm run probe:game-menu`
  or `npm run probe:map-lab`. See [package scripts](../package.json) for
  narrower probes. [Browser reporting](../docs/agent-test-links-prototype.md#reporting-requirement)
  covers captures and exceptions.
