# The water mask rebuilt from the depth (study, 2026-12-11)

A surface water effect (scales, caustics, fish: `studio/effects.py`, menu Eau) needs, for
the window, the mask of the visible water pixels and its shore. The plan was to ship it as
archived pixel runs (water + shore 7.5 KB for Gariland's four views) and to decode them into
rings in Work. That costs archive on every map with water, and a column crossing costs up to
389k cycles with the fused asm (`groundbench`, water + shore + ground).

**Decision (user, 2026-12-11): the water mask is not stored. It is drawn from what the
battle already holds, with the reach rings' own routine, kept for the window and refreshed
on camera moves from a queue spread over frames at a 130k budget (about 2 frames).**
The ground/zone masks of the weather effects are not covered: they keep the runs.
**Decision (user, 2026-12-11): a zone (terrain) effect is frozen while the camera scrolls**:
no ring upkeep on a crossing; its rings are decoded again once the camera stops (a full
decode ~740k, spread over frames like the water queue). Revisit later if it shows.
**Decision (user, 2026-12-11): water and terrain are frozen during a spell too**, so their
~7.5 KB of RAM can be lent to the effects for the length of a wash. Planned layout (not
built): one block holding the module execution zone (`MOD_ZONE`) followed by the masks,
so `MOD_FX` can run 2-3 of the original's generators (ring mesh, ring stack, polar: 86
effects) from up to `MOD_ZONE` + ~7.5 KB without new RAM; after the wash the masks are
rebuilt through the same spread queues (water ~4 frames at 130k, terrain ~740k).

All the numbers below are `ti-cycles` (datasheet timings) on Gariland, map 022. Nothing is
integrated in the game yet; the bench sources are scratch, not in git.

## The method

- A pixel is water when its frontmost face is the top face of a water tile
  (`look.kit`: `face == tile * 5`). The tile table says which tiles are water and their
  height; the view's depth says, per pixel, the frontmost diagonal `u + v`.
- So each water tile's flat top diamond (`|dx| / 12 + |dy| / 6 <= 1` around its projected
  centre) is drawn into the mask wherever nothing nearer stands: exactly what
  `ring_into_scene` (`ring_scene.inc`, asm) does for a reach ring, with the dash pattern off
  (`hide_pat` 0, so a hidden pixel is never drawn) and the mask as the colour.
- In the game's depth format (per image byte the two frontmost diagonals and their pixels,
  a third dropped), the result still matches the true mask.

| Gariland view (wettest 160x100 window) | 0 | 1 | 2 | 3 |
|---|---:|---:|---:|---:|
| water pixels | 1,246 | 1,290 | 1,190 | 927 |
| wrong pixels | 12 | 0 | 4 | 4 |
| water tiles drawn | 34 | 33 | 33 | 33 |
| whole window | 532k | 521k | 514k | 521k |
| per tile, mean / max | 15.4k / 17.1k | 15.6k / 17.1k | 15.4k / 17.1k | 15.6k / 17.1k |

On the whole view 2 (2,464 water pixels): 8 wrong pixels in Python, 0 in the pan bench's
window.

**Pitfall:** `ring_into_scene`'s asm clips the right edge of the scene only. A marker
reaching left of the scene's first word corrupts the leftmost words. In the game the scene is
the whole view and the markers stay on it. A bench that cuts the window tightly showed 10-23 %
wrong pixels; with a 32-pixel margin, the figures above.

## Kept for the window, refreshed on moves

Cache: water 13 words x 102 rows and its shore, ~4.9 KB of RAM (same as the runs' rings;
circular rows, so a vertical move shifts nothing). The incremental cache is checked against
a whole rebuild and against the true mask: 0 bits differ.

On a camera move, only the incoming words are cleared and the water tiles touching them drawn
again, clipped to the strip (marker rows cut, row masks ANDed with the strip's columns), then
the shore of that strip. On a column crossing, the cache moves by one block move of the whole
cache (`movem`, 48 bytes per pair): the words that spill into the next row are the incoming
ones, cleared right after. That block move costs 28k per crossing, against 66k in C.

Same pan as `groundbench/pan6.c` (view 2, (30,20) to (129,72), easing a quarter of the
distance a frame, 17 frames):

| | worst frame | mean |
|---|---:|---:|
| fused asm, runs (water + shore + ground) | 389k | 126k |
| depth, all at once (water + shore) | 263k | 88k |
| **depth, spread at 130k a frame (chosen)** | **167k** | **129k** |
| depth, spread at 60k a frame | 119k | 73k |

- The cost of a crossing breaks down as the block move 28k, the incoming column 54k mean /
  87k max, and the shore 22k mean / 58k max. A few incoming rows cost 35k mean.
- Spread at 130k: the water is complete on the frame the camera arrives. During the move,
  up to a third of the visible word-rows wait: their water stays still for a frame or two.
- Spread at 60k (what `W->left` leaves during a pan): 13 more frames after arrival
  (~0.4 s), up to half the window waiting.
- Chunks of 8 rows are the best. At 4 or 2 rows the per-chunk overhead raises the mean, the
  peak stays ~166k, and the water ends 5-15 frames later.
- The peak above the budget is one chunk started with little budget left after the 28k
  block move. An estimated chunk cost checked before starting it would cap it.

## Left to do for the game

- A validity map (per cache word column and row band): the effect must not animate words
  still waiting. After a crossing they hold another row's words.
- Charge the queue from `W->left` (fixed `_K` estimates, as the other optional work).
- A full window (orientation change, 521k) is a queue like any other: about 4 frames at
  130k.
- Done: `studio/effects.py` prices water masks at 0 KB of archive and only zone masks as runs (`ZONE_KB`).
