# Pictures stored by columns (scenes and battle views, 2026-12-23)

A scenery byte looks like the one **under** it, not like its neighbour: walls, trunks, dithering
repeat downwards. Stored column by column, the same pixels give the packer longer matches. No pixel
changes; the reader turns the bytes back into rows.

## What it saves

| What | By rows | By columns | Codec |
|---|---:|---:|---|
| 34 battle views, nine maps | 390,770 | 291,710 | LZSA1 |
| chapter 1 package | 581,189 | 482,125 | |
| 19 scene pictures | 92,854 | 67,347 | ZX0 |
| Chapter I's scenes whole (pictures, scripts, bodies) | 288 KB | 126,163 | ZX0 |

Cost: a battle view loads in about 1.6 M cycles against 1.35 M (+0.02 s), on a turn of the camera
or the battle's start. **Steady frames do not move: it saves archive, not cycles.** A scene
unpacks in the dark, 0.25 to 0.8 s.

## The layouts

- **Battle views, RC / RD** (`games/fft/tools/band_views.py` writes, `games/fft/view_columns.inc`
  reads, in asm): colours by byte column in bands of 32 rows; depth and masks by word column, each
  word XORed with the one above. R4 to R9, RA and RB banks convert in place.
- **Scenes, step PLAY** (`games/fft/tools/scene_pack.py`, `campaign/scene.c`): six planes column by
  column; the script a column per field, an actor against its last state; the bodies once for the
  chapter, in chunks of 48, by column, then row, then plane.

## Use it elsewhere

1. **Measure both orders on the real files** before choosing a codec: the order won more than the
   codec did. Sprites gain less (-16 % for bodies in groups of 32).
2. **Pick the unit**: bytes for colours, words for a depth whose rows start at different offsets.
   Try the XOR with the unit above: it helps masks and depth, little on scene pictures.
3. **Turn the bytes back in a buffer about to be overwritten anyway**: the battle's depth goes
   through the scene's two planes, so no RAM was added.
4. **LZSA1 on a frame path, ZX0 for what is unpacked once.** Not tried on what is unpacked every
   frame: turning back costs ~18 to 24 cycles a byte, on top of the decode.
5. **Keep every reader's layout**: only the loader knows the order, so nothing else changed.
6. A new layout takes a **new tag**, and the old engine must refuse it. Update the size budgets too:
   the Studio's estimates still counted the old size (`BUDGET_LEDGER.md`).

Checks: `make -C games/fft/campaign view-columns-test view-format-test scene-pack-test` (PC and
68000 rebuild the same bytes), then the cycles of a load under `ti-cycles`. Every variant tried and
its cost: `games/fft/campaign/CORE_REACH_ARCHIVE.md`.
