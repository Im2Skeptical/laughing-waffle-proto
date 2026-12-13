# Targeting dictionary

Hosted Stock, Structure queries and Charge events use different targets.
Start with the [native Stock planner](../native/src/sim/practice/stock.cpp)
and [recipe checks](../native/src/sim/practice/recipes.cpp). The
[browser model](../src/model/detailed-settlements/README.md) is the
authoring reference for standard rules.

## Stock providers

Stock lives on installed Practices. Food and Currency are totals by Stock
Trait. A Structure can modify a host without holding its own Stock.

For a standard full-map recipe, identify the beneficiary before looking
for providers. Local-only requests and regions in Unrest stop at step 1.

1. Search local hosts in slot order.
2. For eligible shared supply, check adjacent regions with direct roads.
   Use hosts controlled by the beneficiary. Respect the authored order.
3. Check eligible substitutions. For unmet Consume costs, priced storefronts
   can supply remaining units within the local Currency budget. A Require
   check cannot buy from a storefront.

A Consume clause debits Stock only when the whole plan succeeds. A Require
clause checks availability. Missing inputs reserve nothing. Check
[phase dispatch](../native/src/sim/step/advance_second.cpp) for the calling
rule. Meals and Regional Stages needs have their own ordering.

## Structure queries and placement

Modifiers can match Stock Traits, Card Tags, specialist staffing, recipe
inputs, effect operations and Charge trigger kinds/Traits. Other conditions
check local specialists, stocked hosts, threats and history. Scholar staffing
adds the Knowledge Card Tag, never a Stock Trait. Exact query fields and
coefficients remain in the definitions and resolver.

Structures occupy one to three contiguous construction cells, have stable
placement IDs and may have duplicate instances. The region's
`structureCapacity` bounds legal origins. Shop drafts validate placement and
displacement before the authoritative confirmation; they do not mutate a
preview or consume worker-built progress.

## Charge event scope

`charge.trigger.any` holds OR clauses matched once per event. The default scope
is the hosting settlement. `adjacent` uses polygon neighbours; `connected`
uses direct road connections; `civilization` admits global matching events.
Clauses may filter Traits, Tags, staffing, class/pool, premature or martial
events, action kinds and source counts. `anotherPractice` excludes the same
Practice instance as an event source. Trigger scope is independent of Stock
provider scope.

## Region scopes

`resolveDetailedRegionScope` retains JSON-only map evaluators:

- `adjacent` selects direct graph connections in this API.
- `connectedComponent` follows connections through traversal filters.
- `commercialAdjacent` adds participating player Caravan relay settlements.
- `conditionalHostStructure` chooses a scope from local Structure presence
  and an optional enabled definition capability.

Endpoint filters constrain controller, host-relative colour, detailed sites or
Practice presence. Results use authored order. These map-score scopes do not
replace the stricter adjacent-and-connected Stock provider rule.

## Vassal and global targets

An active Vassal's Life Map actions use the current settlement and explicit
validated action/region targets. Elder Order resistance does not govern
candidate selection or purchases. `state.civilization` owns Chaos, the shared
Practice event journal, Research, class history and the single Vassal lineage;
`state.runStatus` owns completion status. Views inspect or stage these targets;
only confirmed model actions and ticks change them.

Verify with `npm run test:detailed-settlements`,
`npm run test:vassal-life-map`, and `npm run test:detailed-replay`.
