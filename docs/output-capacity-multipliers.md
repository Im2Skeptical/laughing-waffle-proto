# Output and Capacity Multipliers

**Output** changes how much Stock a Practice produces. **Capacity** changes
how much it can keep. Both start at ×1. Contributions add to the named pool.
A +1 Output bonus and a +0.5 Output bonus give ×2.5 Output and leave Capacity
unchanged. If a store has room for two units, it can retain only two even
when the Practice produces five.

## Calculation

- Check the [captured card](../native/src/sim/README.md#captured-content)
  and the [Stock calculation](../native/src/sim/practice/stock.cpp).
  Terrain bonuses belong to printed `stockMultipliers`. A biome or Stock
  Trait alone grants no bonus. For a per-region terrain effect, count the
  connected component sharing edges with the host's biome, including the
  host and ignoring ownership. Earlier blanket bonuses were superseded in
  the [card pass](card-content-pass.md).
- Flat base-yield bonuses stay in the base. Scheduled Stock uses base yield
  × Output × worker factor, rounded down, followed by post-yield bonuses.
  Zero workers gives a factor of one. Charge workers multiply incoming
  Charge. The Discharge payoff receives no second worker multiplier.
- A matching [keyword](practice-keywords.md) can target either pool. Keep
  costs, reserves, victims, Research and Force separate from Stock multipliers.
  Apply storage limits after production.

## Reading a change

Show both multipliers on Stock Practices and their offers. Inspect the
base amount before named contributions. Keep seasonal yields distinct.
Let the player pin a source and scroll long ledgers within their bounds.

Preview a prospective Structure on an isolated board. Treat only the
proposed and staged construction as complete. Mark pending changes and
show the delta on affected Practices. Real bonuses start on completion.
Undoing a new reservation releases its costs and restores displaced pieces.

## Verification

Check actual retained output, capped stores, scheduled and Charge workers,
terrain boundaries, blocked inputs, pending construction, refunds, save
continuation and replay. Reopen a [native case](../native/README.md#native-cases)
at phone size for visible changes.

For the frozen browser use `npm run probe:multipliers` with
`MULTIPLIER_PROBE_URL` set to the running preview. The disposable Gym
fixture exercises mouse and touch. These captures record the earlier
visual pass and can show superseded terrain values.

- [Compact ledger and pending sources](prototypes/output-capacity-multipliers/phone-ledger.png)
- [Buy-slot construction preview](prototypes/output-capacity-multipliers/phone-building-preview.png)
- [Regional settlement panel](prototypes/output-capacity-multipliers/phone-region.png)
- [Seasonal output base ledger](prototypes/output-capacity-multipliers/phone-output-ledger.png)
- [Detailed settlement](prototypes/output-capacity-multipliers/phone-settlement.png)
- [Practice shop](prototypes/output-capacity-multipliers/phone-practice-shop.png)
- [Desktop ledger](prototypes/output-capacity-multipliers/desktop-ledger.png)
