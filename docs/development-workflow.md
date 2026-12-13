# Development workflow

Use the [native runbook](../native/README.md) to play or test the game.
The LAN browser preview, the native desktop update store and GitHub Pages
are separate destinations.

## Local preview (default)

From the repository root install dependencies with `npm ci`, then run
`npm start` before handoff. The launcher starts or reuses this checkout's
browser preview. Use the exact URL it prints. A phone on the same network
needs the computer's LAN address. Keep the computer awake.

- Check `/__preview__/status` and `/build-info.json` against the identity
  embedded in the loaded page. Reload after edits. Build metadata can take
  five seconds to refresh.
- Report version, preview label when present, full fingerprint, branch,
  integration status and live mobile URL. The local label identifies the
  port. The [browser fingerprint](../scripts/build-info.mjs) covers selected
  inputs, including uncommitted changes. It excludes `native/`. Identify
  native builds separately by version and commit.
- The launcher records the port in `artifacts/local-preview.json`. Check
  `artifacts/local-preview.log` for startup failures. It leaves other
  checkouts' previews alone.
- For a browser capture use the [test-link recipe](agent-test-links-prototype.md#reporting-requirement).
  For performance starts, loading recovery and artwork caching see
  [browser diagnostics](browser-preview.md).

## Versions

1. Fetch `origin/main`. Each PR takes the next patch above it unless a
   higher version was requested. Change `package.json`, both root version
   fields in `package-lock.json` and the marker in [AI context](../ai/ai-context.md)
   together. Edit directly on a topic branch. The `npm run version:game`
   helper runs on main. Save schemas have a separate lifecycle.
2. Run the relevant [checks](../ai/repository-map.md#proportional-verification)
   and `npm run verify` before committing. Resolve failures locally.
   For native code run the [Windows verifier](../native/README.md#pre-integration-verification).
   Report the verified local build, changes and how to test. Include a
   [native case](../native/README.md#native-cases) for demonstrable changes.
3. Commit only verified task changes. Push the branch and open a PR to
   `main`. Use a draft if testing remains. Keep the primary checkout clean
   and on up-to-date `main` after opening or merging. Preserve unrelated
   work, branches and worktrees.
4. The task owner squash-merges only after Cam authorizes the merge,
   required checks pass and substantive changes receive fresh independent
   review. Resolve blocking findings and merge the reviewed head.
5. After merging, update the primary checkout and tell Notes & PM so
   Trello stays accurate.

## GitHub Pages (confirmed publication only)

Obtain explicit approval for the version to publish. A commit, push or
merge does not grant publication permission. Verify locally, then dispatch
[Deploy GitHub Pages](../.github/workflows/deploy-pages.yml) on updated
`main` with the approved `version` and `confirm_publish=true`. Check the
deployment result and the published version and fingerprint.

[Push and PR verification](../.github/workflows/verify.yml) runs repository
checks. Only the manual deployment publishes the browser `dist/` build.
