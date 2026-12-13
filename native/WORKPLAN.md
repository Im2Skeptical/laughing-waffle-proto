# Native work plan

## Handoff

Native is the active game. The next milestone is **physical phone testing**.
Earlier hardware evidence includes the Pixel 6 Pro headless benchmark and
[updater tests](WORKLOG.md#n02d---in-app-dev-updater-over-tailscale-device-verified).
The integrated game still needs touch, frame timing, memory and recovery
checks on a physical phone.

Standard rules are the default on main. The Regional Stages prototype and
the UX work from the parity audit landed together in [the December
merge](WORKLOG.md#handoff). In a Development build, use **Developer tools →
New game · Regional Stages** for the prototype. A branch can switch the
default through its [build profile](README.md#phone-iteration).

## Open work

| Area | Next check | Evidence to keep |
| --- | --- | --- |
| Phone playtest | Use [Dev Builds](README.md#desktop-updates-no-cable) or the [LAN installer](README.md#test-on-your-phone). Check both rulesets, the Builds picker, touch targets, saves and background/resume. Watch for failures during a surface change. | Build, device, OS, steps and logs. Separate installed-device results from fitted Windows captures. |
| Layout | Check the Life HUD against the recap title on compact and Pixel 6 Pro layouts. Resolve dock stacking before expanding the recap. | [Layout spec](docs/layout-parity.md), [N07j-11](WORKLOG.md#n07j-11-outcome-recap-and-decision-proportions-7-dec-2026) and a reopened case. |
| Regional Stages | Play through the supply chain to City. The bot didn't reach City in the tuning pass. Check whether the stage requirements and Mandate income are legible before tuning. | [Design](proto/regional-stages/DESIGN.md), [playable cases](proto/regional-stages/history/2026-12-07-step-4.md), seed and choices. |
| Performance | Measure forecast, random restore, loaded scrubs, input latency, memory and thermals on hardware. | [Latency fixture](docs/input-latency-fixture.md), optimized build and frame time distribution. |
| Update store | Reproduce publishing over a retired slot and retiring during a download in an isolated store. A duplicate manifest can block retire/restore. Old objects can be collected during transfer. | [Merge notes](WORKLOG.md#handoff), manifest state and reproduction commands. |

## Active work

Record each active owner and objective here. Remove the entry at handoff. Check with the owning session before taking over
a claim. This file is local to each checkout.

## Recording a result

Keep this page short. Replace resolved items with the next decision or
action. Include the command, result, evidence location and remaining gaps.
Record browser defects here with their reproduction and native impact.
Keep long measurements with their subsystem or in the PR.

## Earlier evidence

The [engineering log](WORKLOG.md) retains the original N01–N08 records,
including [Windows packaging](WORKLOG.md#n05a---windows-full-game-package),
[Android](WORKLOG.md#n05c---android-full-game-package-and-emulator-validation),
[phone fit](WORKLOG.md#n07i---phone-landscape-fit) and
[UX audit](WORKLOG.md#n07j---browser-ux-parity-audit-and-first-fixes).
The [coverage inventory](docs/coverage-inventory.md) and
[cutover assessment](docs/cutover-assessment.md) are dated baselines.
