---
name: illustrate-gamepiece
description: Generate or replace a Practice or Structure illustration, including artwork for a new card.
---

# Illustrate a gamepiece

Read the [current illustration guidelines](../../../images/dark-fantasy/settlement-pieces-v4/README.md#current-illustration-guidelines)
before choosing references or drafting a prompt. Check the card's name,
class, effect and footprint in the requested run or
[opening content](../../../native/reference/fixtures/seed-1/state-0.json).
Choose one recognizable action or building. Leave gameplay unchanged.

Inspect the requested card's existing painting, the guidelines' style references,
and a relevant current painting when using them as inputs. Treat a replacement
request as a fresh composition unless the user asks to preserve the scene.
Separate composition references from pixel-treatment references in the prompt;
an existing image's visible faces must not carry over into the result.

## Prompt and generation

Use the available imagegen skill and built-in image generation tool for the
raster asset. Repository art direction supplements that tool workflow. Before
the tool call, check that the assembled prompt explicitly includes every applicable
rule in **Current illustration guidelines**: Wyeth/Cornwell composition,
indiscernible faces, overlay-safe framing, the pool palette, and pixel treatment.
Use the guide's prompt template with a subject-specific scene; do not depend on
the image tool reading repository files or on the user repeating the rules.

## Review and integration

Inspect the generated image at full size for discernible facial features and at
card size for silhouette, focal action, palette, and room for overlays. A polished
image with a readable face or misplaced focal action needs correction before it
is accepted. Use a targeted retry describing the failed criterion.

For a proposed image, deliver the reviewed source and its prompt. For an
integrated replacement, preserve the original until review passes. Record
prompt, references, tool and output beside the artwork. Retain older records
as provenance.

Use the [art library](../../../images/dark-fantasy/README.md) for source
and atlas conventions. Keep the browser runtime frozen. Check how the
[native asset list](../../../native/assets/browser-art.txt) and
[loader](../../../native/src/app/connected_art.cpp) resolve the art before
integration. Check the built card and overlays in a
[reopened phone-sized case](../../../native/README.md#native-cases).
Follow [root verification](../../../AGENTS.md) including asset checks.
