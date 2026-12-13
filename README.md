# Laughing Waffle

A settlement strategy game about building a civilisation across successive
Vassals. Arrange Practices and Structures, inspect the forecast, then decide
which future to commit to.

**The game runs natively on Windows and Android** using C++20, SDL3 and
RmlUi. Phone landscape is the primary layout. The frozen browser build
remains available for comparison, captures and content authoring.

## Play locally

From the repository root on Windows, use PowerShell. The first build needs
network access for tools and dependencies.

| Goal | Command | What to open |
| --- | --- | --- |
| [Windows package](native/README.md#full-game-package) | `powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/package-windows.ps1` | `native/build/optimized/package/Laughing-Waffle/waffle_native_game.exe` |
| [Android install](native/README.md#test-on-your-phone) | `powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone-build.ps1` | On the same network, open the printed address on the phone. Keep PowerShell open. |
| [Browser reference](docs/development-workflow.md#local-preview-default) | `npm ci` then `npm start` | Open the printed desktop or LAN URL. |

**New game** on main uses standard rules. To try [Regional Stages](native/proto/regional-stages/DESIGN.md),
use **Developer tools → New game · Regional Stages** in a Development build.
For Android, add `-Dev` to the install command and install **Laughing Waffle Dev**.

## Find your way around

- [How the game works](ai/sim.md) · [Screens and controls](ai/ui.md) · [Glossary](CONTEXT.md)
- [Game design](docs/game-design.md) · [Visual and interaction design](docs/aesthetic-ux-design.md)
- [Work plan](native/WORKPLAN.md) · [Build and test](native/README.md) · [Architecture](native/ARCHITECTURE.md)
- [Source and test map](ai/repository-map.md) · [Documentation index](docs/README.md) · [Agent instructions](AGENTS.md)

`npm run verify` checks the repository and browser build. Use the
[Windows verifier](native/README.md#pre-integration-verification) for native code.

The [published browser game](https://im2skeptical.github.io/laughing-waffle-proto/)
updates only by [confirmed deployment](docs/development-workflow.md#github-pages-confirmed-publication-only).
The [earlier archive](https://im2skeptical.github.io/laughing-pancake-proto/) has separate saves.
