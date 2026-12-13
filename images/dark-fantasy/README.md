# Dark fantasy artwork

For card generation, read [illustrate-gamepiece](../../.agents/skills/illustrate-gamepiece/SKILL.md)
and the [current illustration guidelines](settlement-pieces-v4/README.md#current-illustration-guidelines)
before choosing references or writing a prompt. Keep earlier prompts with
their source images as provenance.

## Find the source

| Artwork | Start here |
| --- | --- |
| Practices and Structures | [Paintings](settlement-pieces-v4/README.md), [frames](piece-frames-v1/README.md) |
| Vassals and Heirlooms | [Class art](vassal-class-v1/README.md), [picker frames](class-picker-frames-v1/README.md), [Heirlooms](heirlooms-v1/README.md) |
| Symbols and HUD | [Resources](resource-language-v1/README.md), [HUD frames](chronicle-hud-frames-v1/README.md) |
| Atlas | [Map pipeline](map-generation-prototype/README.md), [Crown parts](crown-modular-v1/README.md), [landmarks](region-landmarks-v1/README.md) |

## Check what ships

The [native art list](../../native/assets/browser-art.txt) and
[UI list](../../native/assets/game-ui.txt) include atlases and individual
files. Follow the [native loader](../../native/src/app/connected_art.cpp)
to check usage. Some production map assets live in a folder named
`map-generation-prototype`. Folder names alone do not identify active art.

For browser reference assets see [packed sheets](../sprite-sheets/README.md)
and the [asset manifest](../asset-manifest.json). Keep native build output
separate from shared source art.
