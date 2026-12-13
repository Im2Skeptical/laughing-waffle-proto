# Illustrated presentation

Use [UX and art direction](../docs/aesthetic-ux-design.md) for design decisions
and the [layout reference](../native/docs/layout-parity.md) for screen geometry.

## Assets and composition

- Reuse the [terrain and map pipeline](../images/dark-fantasy/map-generation-prototype/README.md),
  [Crown parts](../images/dark-fantasy/crown-modular-v1/README.md), crests,
  HUD frames and painted cards. Check the native [art list](../native/assets/browser-art.txt)
  and [UI list](../native/assets/game-ui.txt) for what ships. A painting in
  a prototype folder alone establishes no runtime use.
- Keep one readable card face across the board, offers, Library, drag and
  inspection. A Structure spans its contiguous construction cells. Test the
  tightest slot, long labels, blocked Charge, full Stock and an active modifier.
  Inspect art at actual phone size. For new art use the
  [illustration workflow](../.agents/skills/illustrate-gamepiece/SKILL.md).
- For native rendering follow [map composition](../native/src/app/connected_map_art.cpp),
  [piece faces](../native/src/app/connected_piece_face.cpp) and
  [art loading](../native/src/app/connected_art.cpp). Browser asset provenance
  starts in the [art library](../images/dark-fantasy/README.md).

## Time-first rendering contract

A player can jump directly to any revealed second. A world effect must
render there without playing the intervening frames.

1. Sample the displayed snapshot and its matching fractional view time.
   Derive motion from event time and duration. Keep animation independent
   of frame count, wall-clock particle age and simulation RNG.
2. Reconstruct transfers from recorded events. Pause must hold the picture.
   Reversing must retrace the path. Compare the same moment after seeking
   in both directions on the same renderer with art loaded.
3. Press, hover, drag, long-press and short audio fades can use wall time.
   Keep textures, sound buffers, scroll position and renderer caches outside
   GameState. Follow [native audio](../native/src/app/connected_audio.cpp)
   for transport and [browser samplers](../src/views/timeline-presentation.js)
   for the original reference.

Check normal play, hold, rewind, jumps across a boundary and returning to
Present. Include a [reopened case](../native/README.md#native-cases) for
a change that can be demonstrated in a run.
