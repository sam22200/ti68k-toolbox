# Water effects redrawn: what was wrong, what was redone, what is left

The tracking sheet of the water effects compared with their presentation. **The presentation is
the truth**: the GIF tiles the user sees in the map ripper (Look, bottom screen), whose films are
the `.fxa` of `x/studio-review/fxa/` and whose generator is `x/studio-review/water10/water10.py`
(both local). An effect "badly drawn" is one whose engine picture differs from them. Add a line
here each time one is redone.

## The sheet

| Effect | What the user saw (2026-12-27) | Cause | Redone | State |
|---|---|---|---|---|
| base, Reflets | "mal rendu" | the scales under the glints went on 2026-12-18 (one flat grey) | `water_tone` `scales-light` gives them back | look OK; a choice again since 2026-12-27 (Lenalia, the user prefers them), never the default |
| 1 Écailles vivantes (and 11, dithered) | "mal rendu" | one word repeated on every row: vertical stripes | Lenalia's 24 x 12 tile, `SURF_SCALES`, `k_scales` / `surf_tscales` in asm | engine done, look OK |
| 2 Galets (and 30, 32) | "mal rendu" | nothing drew the pebbles any more | baked in the view, `studio/bottoms.py` | done, look OK |
| 8 Profondeur (and 30) | - | same | same file | done, not shown to the user |
| 5b, 32 Caustiques | the 3DS preview is wrong, the engine was not to change; it needs a white background | the preview dots the net | engine left as it was | white background: mock-up only (E2) |
| Orbonne (56), reflection baked | "bcp plus beau avec l'eau cuite", "sans les galets" (2027-01-01) | plain flat grey | `water_pattern` mirror-light (GIF 495, 496) | done |
| 29, 29b Miroir de la rive | "bizarre" | none found: the bank's scenery reflected upside down, rippling | nothing | explained, the user's view awaited |
| the three dark "leaves" by Sweegy's rock | "3 feuilles / 3 cœurs" | `look.water_stones` took the blue between the marsh's green for stones | hues 5 and 6 are water | done |

"Look OK" is the user's "tes rendus des effets sont bons maintenant" (2026-12-27), on the GIFs of
Sweegy and Dorter. **Decided: Sweegy (74) plays
2 Galets with the glints** (`fx_water` 2, `fx_base` on; the user on the in-game film, 2026-12-27,
against Reflets). **Dorter (32) plays 29c Miroir agité with 9c Ronds lents et rares**, no glints
(`fx_water` 29c 9c; "O est super stylé s'il passe les cycles", 2026-12-27: it does, below).

## An effect needs its own background

Since 2026-12-18 water is one flat grey. That suits the effects drawn on plain water
(`effects.GLINTLESS`) and hides the others: a white pattern on white, a pebble on nothing.
Proposed, not coded: the effect chosen for a map brings its background with it, and the random
draw leaves out the effects that would not show on that map's.

## What they cost

Real packages on ti3ds-pc, Gariland, camera still, 234k a frame without any effect:

| Effect | Added a frame | `TI_K` says | Heap left |
|---|---|---|---|
| 1 Écailles | 82k (316k) | 38 | 442 bytes |
| 5b, 32 Caustiques | 51k (285k) | 34 | ~1,420 |
| 29 Miroir | 28k | 19 | ~1,420 |
| 29b Miroir discret | 23k | 15 | ~1,420 |
| Reflets, 2 Galets, 8, 30 (baked) | ~0 | - | no change |

`TI_K` and `PAN_K` are too low for these; changing them moves the random draws, so it comes with
the user's choice of effects.

**A map can refuse every moving water effect for want of RAM.** The layer then never loads and
nothing says so. Sweegy (monsters): about 6,900 bytes free, and Écailles lack ~1,200, the
caustics ~2,400, the mirror ~2,600; only the baked ones work there. Four small weather effects do
fit (44, 48, 63, 77: 794 bytes left) and cost 0 to 6 frames a second.

**Dorter, on a trial battle** (Studio route, Gariland's units, 13 of them, datasheet cycles, 2026-12-27;
frames a second, average of the four views, slowest case in brackets):

| | Cursor, camera still | Camera moving | Heap left |
|---|---|---|---|
| no effect | 31.1 (28.3) | 27.8 (21.6) | 11,496 |
| 8 + 9c | 30.4 (28.3) | 27.5 (21.6) | 650 |
| 29c | 30.4 (28.7) | 25.1 (21.6) | 926 |
| **29c + 9c** | 30.1 (28.3) | 24.8 (21.6) | 284 |
| 29c + 9c, rain | 30.2 (28.3) | 25.0 (20.4) | 284 |

**In the real battle** (door 1400, 9 units, 2026-12-27) it holds: 32 frames a second with the camera
still, 24 to 32 moving, 706 bytes of heap left. The set needs 11,212 bytes and 256 of air where the
heap has 11,052, so the pose cache lends twice: its tail to the water tiles, then to a part under them
(`surface.inc` op 8, `SURF_AC_BOTH` 17: 15 entries stay live, more than the 13 actors a frame draws).
`fx_worst.fits` follows the same order. Two things to know:

- **A battle normally draws its water at random** from the map's pool; the user's picks only weigh more.
  `own_effects` in `manifest/encounters.json` makes a story battle play the map's own set, always.
- **The layer is given back before the pose cache** (`fft.c` `release`): the other way round, a lent part
  was freed as a block, an Address Error after the rewards. `ram-check` now wins and leaves every
  battle with its layer in; before, it left them before the layer came.

## Redoing one

1. Film the engine and the presentation side by side, on the map it is for, at the real speed.
   Never judge on the 3DS preview alone.
2. Copy the presentation's own pattern (its generator, its phase), not a look-alike.
3. Both paths: through the water plane (camera still) and by tiles (camera moving).
4. PC = TI (`make surface-fx-test`, then `check_capacity_render.py --surf N --case board` and
   `pan`), the cost on the real packages, the heap left on the poorest map.
5. A baked bottom changes the banks, so `golden.json`. When filming one before it is decided,
   compare the shipped bank's checksum with the one just made: `make packages` can make the banks
   again from the record and film the old water (2026-12-27).
6. The user's OK on the GIF, then the line above.
