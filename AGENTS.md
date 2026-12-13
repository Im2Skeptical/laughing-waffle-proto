# Working on Laughing Waffle

**Native is the game.** Work in `native/`. Keep the browser game frozen
and runnable for reference, captures and authoring. Record browser bugs in
[native/WORKPLAN.md](native/WORKPLAN.md). Track work there and in PRs.
Do not file GitHub issues.

Read [engine contracts](ai/ai-context.md) first. For native work follow
[native/AGENTS.md](native/AGENTS.md). Use the [source map](ai/repository-map.md)
when you need a route, and the local README before a split module's orchestrator.

## Choose the relevant guide

| Task | Read before starting |
| --- | --- |
| Rules, balance, progression or projection | [Game design](docs/game-design.md). For Civilization scope use the [milestone](docs/civilization-milestone.md). |
| Layout, interaction, copy or art direction | [UX guidance](docs/aesthetic-ux-design.md) and [layout parity](native/docs/layout-parity.md) |
| Practice or Structure proposals, implementation or tuning | [add-gamepiece](.agents/skills/add-gamepiece/SKILL.md) |
| New or replacement card art | [illustrate-gamepiece](.agents/skills/illustrate-gamepiece/SKILL.md) before choosing references or writing prompts |
| Forecast, restore, worker, reveal, scrub or preview review and optimisation | [Timegraph guardrails](docs/timegraph-optimisation-guardrails.md) |
| Performance, including hillclimbs | [Cross-runtime handoff](native/README.md#performance-handoff-between-runtimes) |

For subsystem work use the matching route under [.grok/skills](.grok/skills) —
`change-view`, `change-timegraph`, `change-vassal-life-map`,
`change-settlement-sim` or `change-debug-tools`. The card adapters point to
the shared skills above. Look up [rules](ai/sim.md), [UI](ai/ui.md) or
[terms](CONTEXT.md) as needed. Reserve `ai/history/` for past design decisions.

## Working agreements

- Before coding, identify the effect on determinism, serialization, replay
  and layering. For view-only changes a sentence confirming that simulation
  state, RNG, schemas and replay stay untouched is enough.
- Prefer a clean cut over compatibility shims for obsolete prototype saves.
  Keep supported import and replay paths covered.
- Keep diagnostics small. Save detailed output under `artifacts/` and give
  the failing check, expected and actual values, reproduction and file path.
  Treat captures, traces and test outputs as generated. Preserve `exports/`,
  which can contain authoring inputs.
- When delegating, Cam's default worker is `gpt-6.2-sol`. For complex work or
  an inadequate result use `gpt-6.2-astra` with high reasoning if available.
  Bound the assignment, inspect key paths and rerun build, tests and parity.

## Handoff

Follow [development workflow](docs/development-workflow.md#versions) for
the version bump, verification, `npm start`, preview identity and PR to
`main`. Commit only verified task changes. Explain what changed and how
to test it. Include a [native case](native/README.md#native-cases) for
demonstrable native behavior or UI changes. For browser behavior reports
follow the [test-link requirements](docs/agent-test-links-prototype.md#reporting-requirement).

Merge only with Cam's approval. GitHub Pages needs separate confirmation
for that publication. Preserve other people's work and worktrees.
