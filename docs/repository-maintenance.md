# Repository maintenance

[Development workflow](development-workflow.md) covers branches, versioning,
preview and publication. Preserve worktrees and branches unless Cam requests
cleanup. Historical comparisons use isolated clones.

## Documentation ownership

Use the [index](README.md) to find the document that owns a decision.
Update that page and link to it. Keep the version and checked schema
markers in [AI context](../ai/ai-context.md). Leave tunables, registries
and lists of scripts in their source files. Label measurements by revision,
runtime, workload and device.

`npm run check:docs` checks local Markdown links and headings, selected
inline paths, npm script names, schema markers and the effect whitelist.
It excludes `ai/history/` and relaxes path checks for research and the
removed view stack. It cannot check external URLs, prove prose matches
behavior or validate every native path. Prefer relative Markdown links
for native files. Compare claims with the relevant implementation and tests.

## Git cleanup and recovery

For an explicitly requested cleanup, inventory refs, worktrees, stashes,
uncommitted changes, untracked files and valuable ignored inputs such as
`exports/`. Verify the absolute paths and check for shared tool junctions
before removing a checkout. Preserve anything changed during the audit.

Before retiring unmerged work, create and verify a bundle containing the
original refs, detached heads and stash commits. Save binary patches with
staging boundaries, unfinished files, names, paths and checksums separately.
Remove only the approved inventory and verify the remaining checkouts.

Recovery archives live outside the repository, under the repository's parent
directory at `.repo-housekeeping/laughing-waffle-proto/<timestamp>/`. They are
local backups, not published source or active branches. `README.txt` explains
bundle recovery; `refs-before.txt`, `recovery.json`, and `cleanup-result.json`
record the original refs, worktree ZIPs and removals. Clone the bundle to recover
history, then restore a matching ZIP's tracked patch and `files/` contents to
recover unfinished work. Keep these archives until their owner chooses to discard them.

## Pinned differential comparisons

`npm run test:differential` creates isolated temporary clones of its pinned
historical commits and removes them on success or failure. It registers no Git
worktrees. `--baseline`, `--refactor`, `NAV_BENCH_BASELINE`, and
`NAV_BENCH_REFACTOR` still accept caller-owned checkouts, which are never removed.
Eight supported historical scenarios compare complete states; the removed
regional-install action remains an explicit skip. This is a historical refactor
comparison; current gameplay/replay checks remain in `npm run verify`.
