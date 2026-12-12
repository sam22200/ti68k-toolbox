# Surface effects in the battle: water and terrain (plan, 2026-12-12)

The Studio's two effect menus (`studio/effects.py`: Eau, Météo) priced ~60 animated
overlays measured under `ti-cycles` (`x/fxbench/`, scratch, Square-derived screens).
**User, 2026-12-12: integrate the masks and the whole catalogue in the battle**; the
masks' RAM is reserved only on a map whose decision picks a masked effect; warn if the
effects' archive passes 50-75 KB in all.

## What is decided

- Masks are never stored (`WATER_MASK_DEPTH.md`): water and terrain zones are rebuilt
  from the view's depth and the tile table. Zone effects freeze while the camera
  scrolls; water and terrain freeze during a spell and lend their RAM to `MOD_FX`.
- The effects draw after the scene's copy (`screen_scene`, `fft.c`), before the units,
  as optional work charged to `W->left`; a frame without the budget skips them (the
  effect holds still, the scenery under it is the plain view).

## Architecture

1. **Map data.** A Studio record's `fx_water` (ids) and `fx_weather` (id + zone or
   chimney tiles) become a per-map block of the chapter descriptor (a new `CD_` field,
   `tools/chapter_desc.py`, `chapter.h`). The DEBUG page can force any catalogue effect
   on the current battle, so every effect is testable on any map.
2. **Code.** The kernels and effects are module images (`MOD_SURF*`) built like the
   others, but installed ONCE per battle into their own block (`surf_block`, malloc'd
   only when the map has effects): `mod_zone` reloads on every other module call and
   would thrash at 30 fps. Only the images the map's effects need are installed.
3. **Masks** (`surf_mask.inc`):
   - water: the water tiles' top diamonds where the depth says the pixel is that tile's,
     kept for the whole view as scene-coordinate spans (rebuilt on an orientation change,
     spread over frames); screen spans re-cut from them when the camera moves.
   - zone: per (byte column, diagonal) table + the depth's two pairs
     (`zone_fill21_asm`), the zone's water tiles' tops cleared, for the window, once
     the camera stops (frozen while it moves).
   - derived masks the effects read (shore, deep water, near water, ground) by bit
     operations on the screen mask.
4. **Effects** (`surf_fx.inc`): the bench's tuned kernels (`opt2.inc`) on the game's
   screen planes and spans: tile, two-level tile, veil, lighten, rowshift (from
   `W->bg`, the scene's screen copy), compiled shapes, plots, discs, puffs. Particle
   paths are made at run time on the current masks (the bench's were precomputed on
   one screen). Tiles and shape tables come from a generator tool, archived.
5. **Freeze/lend.** `W->fx_sel` (a spell) stops them; their blocks are lent to
   `MOD_FX`'s pool and rebuilt after the wash.

## What was built (2026-12-12)

The plan above held, with these differences:

- **One image, `MOD_SURF`** (id 32, `surface.inc` + `surface_fx.inc`), not one per
  family. It is built for the chapter with only the effects its maps chose
  (`campaign/data/surface_set.h`, two u32 masks written by `tools/chapter_desc.py`;
  `SURF_USE(id)`), so its size follows the Studio's choices: 3,124 bytes with none
  (the mask passes nobody uses are compiled out too, below).
  Every other build (PC checks, the DEBUG page) carries the whole catalogue.
- **The resident door** (`surface_door.inc`, +334 bytes of resident): the image is
  copied into its own heap block only when the map's descriptor has a `SURF_FX` block
  or the DEBUG page forces an effect; the image makes its own block for the masks
  (`surf_begin`). A refusal (no room, an effect this build does not carry) frees both
  and is not retried until the battle or the forcing changes. `tools/module.py --own`
  keeps the image out of `MOD_ZONE` (9,702, unchanged).
- **Water surface height.** The surface is the wading floor plus the water:
  `scene_y - stand*(HU/2) - water*HU` (`stand` is `lower()`'s floor), and a tile's top
  is the source's diamond (rows 2, 6, 10, 14, 18, 22, 22, ... wide), not a 24x12 box.
- **No lending.** A spell's pool borrows the companion block and the nav buffer,
  both reserved at battle start (`fx_baked.inc`, `fx_pool_block`): there is nothing a
  wash allocates that the masks could give back. The masks just hold still while
  `W->fx_sel` is set and the effects are not drawn.
- **DEBUG page** (`debug_battle.inc`): a fifth row, "Surface", steps LEFT/RIGHT through
  the catalogue number + 1 (0 = the map's own) in `st.dbg_surf`; the zone it draws on
  is `st.dbg_zone` (0 all, 1 low, 2 high), set from RAM only. Both sit in State's
  alignment bytes (after `morph_t`, after `movement[]`): State keeps 2,336 / 2,282 bytes.
- **Checks.** `make surface-fx-test` (~20 s, proposed for the guard, listed in
  `checks_outside.txt` until then): the 60 effects each draw 48 frames on Gariland,
  the masks match the Studio's pixel for pixel in the four views (water at most 16
  wrong in 826-1,271, zones at most 44 in 2,042-2,738: `check_surface_masks.py`), and
  the DEBUG row forces an effect and gives it back with the real keys.
- **RAM today.** No Chapter I map chooses an effect yet (Gariland's and 072's
  `fx_water`/`fx_weather` are empty), so the layer costs the shipped battles nothing.
  A forced effect on the real AMS needs the image (up to ~19 KB with the whole
  catalogue) plus its masks (1.3-7.5 KB) out of ~9 KB free at Gariland's start
  (`ram-check`): a map's choice must stay small, or a RAM chantier must free room.

## Measured on the TI (2026-12-12)

`check_capacity_render.py --case board|pan --surf N` runs the Gariland battle with
effect N forced, under `ti-cycles`, PC checksum = TI checksum (`pan`: Move, then the
cursor walks the camera). `-DSURF_PROF` adds zones 40-53 around each mask step.

- **The catalogue was 1.2-8x too low** (it was measured on bench screens, not in the
  battle). Steady TI cost per frame, Gariland window: 1 53k, 24d 23k, 5 59k, 7 61k,
  10 80k, 19 35k, 38 112k, 47 161k, 3 173k, 34 215k, 12 224k, 42 225k, 36 238k,
  46 240k; baked effects 1.6k. `studio/effects.py` `TI_K` holds them and the Studio
  prices with them (`surface_data.h` `SURF_COSTS`, regenerated).
- **Mask steps in asm** (inline `asm volatile`, C fallback for the PC): the water cut
  189k -> 73k, the shore edge 176k -> 96k, near water 631k -> 236k, a zone row
  8.7k -> 4.7k, the zone table 110k (now two 55k halves). Tiles cost ~17k each.
- **Budget.** One mask step per frame, after the effects' own draw cost (`draw_k`,
  the sum of `SURF_COSTS`) is reserved out of `W->left`; near water is four steps
  (sideways, then vertical passes 1, 2, 4), the zone table two. The water cut waits
  for the camera to stand (below), then runs whatever the budget, alone in its frame.
- **Near water fixed**: the vertical passes cascaded downward and covered everything
  under the water; they are now a symmetric dilation limited to the water's rows +-7
  (effects 34/35 look different: review before shipping them).
- **Peaks** (board): 0 361k, 38 385k, 7 403k (the frame of the cut + edge), 34 always
  over (its draw alone is 215k).
- **Water effects stop while the camera scrolls** (user, 2026-12-12). A pan frame was
  300-357k without them (the scene's shift); the cut alone is 73k and the
  cheapest draw 23k, so every animated water effect put pans at 400-650k.
  The pan itself was then profiled (`TIC_ZLOG`, per-call zones) and cut in asm: the
  units' composed rows slide to the new `x & 15` instead of being composed again
  (127k -> 89k a pan frame), the view copy uses `swap` + `ror.l` from a shift of 10
  (104k -> 89k at worst): pan frames 349k -> ~300k at worst, 312k -> ~270k on average.
  Still, the water cut alone then took the worst pans to 370k before any draw, so the
  hold stays. A moving
  camera now clears `wet_ok` and nothing is cut or drawn; the first still frame cuts,
  the next draws (the zones already waited for a still camera). Measured on the pan
  carrier: effects 1, 24d and 5 leave the same three frames over 360k as no effect
  at all (the battle's start). The Studio marks them "❄ coupé au scroll"
  (`effects.py` `held_on_scroll`). The weather effects that read no zone plane (47,
  47b, 47c, 49, 44, 48, 52b) still draw during a pan (worst pan frames below).
- **Light particles stay live while scrolling** (user, 2026-12-12). 15b, 19, 24d, 24e,
  28c and 28d (`SN_TILE`) are cut by the tops of their own water tiles (`SurfTile.m`)
  instead of the window's plane: an anchored particle by its anchor's tile, the fish by
  every tile under its shape (`surf_ct_under`, it swims between anchors that are not
  neighbours). When no other chosen effect needs the plane (a held water effect, a zone
  effect), the battle allocates no plane and never cuts: block 5392 -> 3392 bytes on
  Gariland, no 73k cut on the first still frame, and the effect draws on every frame.
  Pixels: `surface-fx-test` draws each both ways in the four views, 45 cameras and 80
  clock steps: 0 pixels differ. Worst frame over the whole pan carrier (pans included):
  15b 325k, 19 338k, 28c/28d 340k, 24d/24e 352k (no effect: 303k). The tiles' row
  combine stays C: the same loop in inline asm cost 28c 7k more a frame and saved the
  fish 3.5k. Rejected: sliding the plane (24-46k, 24d 361k), a scene-wide plane (+4-6 KB),
  half-row variants (stripes); ripples, bubbles, leaves and rain cross into neighbouring
  tiles (15-30 % of their pixels wrong by their anchor's tile) and stay held, like every
  area effect. The Studio marks the six "✓ vivant au scroll", and "❄" again when the
  map's list also holds a plane effect.
- **Lightened while scrolling** (user, 2026-12-12: "not 100 % of the effect"). `SN_PAN`
  effects stay live during a pan, degraded, and draw in full again once the camera stands:
  - white textures 1, 11, 5, 5b, 32 are drawn straight through the visible tiles' rows,
    with no plane at all (`surf_twhite`, asm: the tile row rotated by `ror`, the texture
    pre-rotated per word parity in `surf_tx`; one row in two while moving). Added per pan
    frame: effect 1 47k (C 68k), 5 44k (C 80k), same TI checksum.
  - particles 9, 9b, 23, 25, 25b, 27b keep one in three while moving, 9c and 37 one in two,
    33 one in four, 36 one in six (`surf_pan_mul`), cut by their anchor's tile and the
    neighbours their shape meets (`SurfTile.nb`, up to 8 within one tile; `surf_ct_near`).
    Still frames read the plane as before (33 and 37 read no mask at all); the stop frame
    holds once for the cut.
  - while the camera moves, every `SN_TILE`/`SN_PAN` effect uses its tiles even when a
    held plane effect shares the map, so mixing them no longer holds the light ones.
  Worst pan frame on the carrier (no effect: 303k): 9c 317k, 9b/25/25b 341k, 9 345k,
  5 348k, 5b/32 348k, 15 348k, 27b 349k, 1/11 349k, 23 350k, 33 353k, 36 357k, 37 358k.
  Pixels: `surface-fx-test` draws the 20 tile-cut effects both ways (tiles at full count
  vs the plane): 0 pixels differ. Left over 360k: 33 and 36's still frames (their full
  draw, 189k and 238k, unchanged) and 37's last two frames of the cursor's walk after the
  pan (364k, against 418k before). The Studio marks them "◐ allégé au scroll"
  (`effects.py` `PAN_LIGHT`). Still held: water 3, 3b, 3c, 7, 10, 10b, 10c, 10e,
  10f, 12, 17, 18, 19b, 26, 27, 29, 29b, 31, 34, 35, and the zone effects 38-46.
- **Weather during a pan** (measured 2026-12-12, same carrier). 52b 324k, 47c 343k, 49 347k
  and 44 356k draw whole. 47 (453k, 36 pan frames over 360k), 47b (376k) and 48 (374k) are
  lightened like the water particles (`SN_PAN`, no tile cut): 47 one gust in three -> 351k,
  47b one in two -> 335k, 48 one flake in two -> 342k. 46 (stagnant fog) is placed but
  drawn through its zone's plane, so it holds like the zone effects; the Studio had it
  "live" (`effects.py` `ZONE_FIXED`, now "❄"). 47's still frames stay at its full draw
  (161k, up to 406k).
- **Gating.** `SURF_HAS_EDGE/NEAR/ZONE/ZPTS` follow `SURF_USE`, so a chapter without
  terrain effects carries no zone code. Water effects add 0.4-1.4 KB each, the
  particle family ~2.9 KB once, a terrain effect 3.2-3.7 KB: a chapter with several
  water effects fits in 7-8 KB, under `MOD_ZONE`.

## Phases

| | phase | done when |
|---|---|---|
| P1 | data path Studio -> descriptor -> battle, DEBUG override | a battle reads its effect list |
| P2 | masks engine in the battle (PC + TI), RAM only when needed | PC test: masks = Studio's |
| P3 | surface block, frame hook, budget, freeze | an empty effect runs every frame |
| P4 | effects, family by family | each effect's frame = bench pixels, cycles measured |
| P5 | spell lending (not needed: see above) | guard + ram-check pass |
| P6 | checks: PC suite, `ti-cycles` film, guard, real-check, ram-check | all pass |
