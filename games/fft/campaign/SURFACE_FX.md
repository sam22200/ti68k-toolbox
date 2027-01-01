# Surface effects in the battle: water and terrain (plan, 2026-12-12)

The Studio's two effect menus (`studio/effects.py`: Eau, Météo) priced ~60 animated
overlays measured under `ti-cycles` (`x/fxbench/`, scratch, Square-derived screens).
**User, 2026-12-12: integrate the masks and the whole catalogue in the battle**; the
masks' RAM is reserved only on a map whose decision picks a masked effect; warn if the
effects' archive passes 50-75 KB in all.

The current state of every effect and combo, with its measures, is in
[SURFACE_FX_REPORT.md](SURFACE_FX_REPORT.md). `surface_report.py` regenerates it after a
`check_fx_limits.py --each` on Gariland and Finath.

## What is decided

- Masks are never stored (`history/campaign/WATER_MASK_DEPTH.md`): water and terrain zones are rebuilt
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
- **Water effects stop while the camera scrolls** (user, 2026-12-12; superseded 2026-12-15 by
  the slid plane, "Never hidden while scrolling" below). A pan frame was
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
- **Duos and trios** (measured 2026-12-12, same carrier, `effects.py` `WATER_SETS`). A set
  is a composition: the descriptor lists its ids (4 bytes each), each effect's code is in
  `MOD_SURF` once. The pan carrier forces one with `check_capacity_render.py --surf A,B[,C]`
  (`SURF_FORCE_MORE`, which the module image must be built with too, or the TI draws the
  first effect alone and its checksum differs from the PC's). Each effect alone stays under
  360k, but they add up: the eleven sets' worst pan frames were 337-400k, seven over 360k
  (Étang 28d + 24d 394k, Eau vivante 15b + 9c + 24d 400k), and 4 still frames of the
  cursor's walk reached 364-377k. `surf_frame` draws the first effect of a set that goes
  on (catalogue order) always; the others draw only if `W->left` still has their
  `surf_costs` room (`surf_pcosts` while the camera moves, 2026-12-16), plus `SURF_PAN_ROOM` (40k; gone
  2026-12-18: a pan now draws every effect of a set, its price bounded at the battle-start
  draw by `SURF_PICK_PAN_LIMIT`, current/effects.md) -- the estimate ran
  ~40k short on pans (relaxing the old "the others hold while it moves" without it took 16
  of 32 sets to 360-397k). A mask step's frame counts as a first effect: the cut, the shore
  (now a frame of its own after the cut's, `surf_shore`: the two together were 403-440k)
  and the zones' anchors for a new orientation (`SURF_ZPTS_K`, 149k on Gariland: 74 + 73
  drawn beside it made 474k). Measured 2026-12-12 on the 27 sets the TI can run (below):
  no pan frame over 360k except 60 + 46's one at 362k; PC = TI.
- **Creatures, sky and light, ids 54-74** (user 2026-12-12; reviews `x/studio-review`
  water10/lenalia-v6, terrain v7b/v8/v9; none of them comes from the disc). Each built alone
  into `MOD_SURF` and measured on Gariland (`x/surf-bench/fx.sh`, `fxsum.py`: steady frames
  over the board without effects, worst pan frame; spot effects on three cells), PC = TI
  for all, at most three optimisation passes each:

  | id | effect | steady | worst pan | image | verdict |
  |---|---|---|---|---|---|
  | 54 | water bugs | +33k | 321k | 7,304 | OK |
  | 55 / 55b | frog / bank reeds | +2k / +45k | 313k / 338k | 9,546 / 7,142 | OK |
  | 56 / 56e | marsh / dragonflies | +51k / +10k | 350k / 313k | 7,780 / 7,856 | OK |
  | 57 | sun on the water | +43k | 336k | 4,930 | OK, held at scroll |
  | 58 | drifting branch | +2k | 305k | 7,880 | OK |
  | 60 / 60b | fireflies / on cells | +25k / +17k | 322k / 321k | 6,286 / 6,054 | OK |
  | 62 / 62b | birds / and shadows | +14k / +17k | 317k / 320k | 5,338 / 5,474 | OK |
  | 63 | cloud shadow | +56k | 358k | 4,808 | OK |
  | 65 / 65b | ripples / dust under the steps | +3k / +3k | 306k / 305k | 6,852 / 5,704 | OK |
  | 66b | slanted storm, its flash | +57k | 331k | 5,988 | OK, rain one in two at scroll |
  | 67 | light shafts | +50k a window | 462k (three) | 5,836 | degraded: two shafts 36 rows (was three of 48, 112k a window), one window |
  | 68b | crows | +36k | 338k | 7,070 | OK |
  | 69 | torches | +21k a torch | 354k | 7,152 | OK |
  | 70 | banners | +14k a banner | 335k | 7,484 | OK |
  | 71 | dead leaves | +31k | 326k | 6,772 | OK |
  | 72 | bats | +35k | 320k | 6,202 | OK |
  | 73 | surf and boat | +65k | 353k | 7,246 | OK, held at scroll |
  | 74 | rain splashes | +56k | 330k | 5,500 | OK, one in two at scroll |

  61 (living trees) is impossible: a whole tree redrawn swaying is a full sprite pass per
  tree over the scenery, which has no layer to put back. 59c and 59e (falls) are built, below;
  59d was not picked. 75 and 76 were dropped
  by the user. The asm kernels they share: `surf_span` (one row's span, four ops), `surf_lt2`
  (two lightens in one long: shafts, torch halos), `surf_full` (the whole screen, 66b's
  flash), `surf_surf_rows` (73: the shore's longs only, both waves in one pass; 213k -> 65k)
  and the Bayer table `SURF_BAY`. Its `beq` over five unrolled kernels had to be `.w`: gas
  truncates a `.s` branch past 127 bytes without a word (`ti68k-asm.md`).
- **Falls, ids 55-56** (59c the sheet, 59e the ropes; reviews `x/studio-review/water10/
  lenalia-v6`, user 2026-12-13: "zirekile"). The map's own fall faces, not a mask: the
  descriptor's `SURF_FX` block carries a **falls block** (zone 4, `tools/surface_fx.py
  falls_block`, the Studio's `look.falls_tiles` over each view window): per view, the
  sheet's and the churn's runs `{u8 y, u8 n, u16 x}`, the foam's 2x2 blocks (sorted by
  row) and four ring centres, in scene coordinates, with the worst window's counts so the
  lists are reserved once. Zirekile (83): 8,992 bytes for four views; the lists take
  7.6 KB of RAM at worst (view 3: 243 sheet longs, 805 foam entries). Only a map with fall
  tiles is offered them (`effects.has_falls`).
  - **Cut** (`surf_falls_cut`, `surface_falls.inc`) when the camera stands, over three cut
    frames: the sheet's first rows, the rest, then churn, foam groups (by parity and phase,
    so each age draws as one run), rings and the 59c/59e pattern rows. `surf_fspans` is asm
    (a long's mask from a 33-entry table, no variable shift); the rope stream is shifted to
    the window in asm. Zirekile's board: one 210k cut frame -> three of 44k at most (C
    spans 120k, `%` in the pattern loops 113k/79k -> 10k/11.5k).
  - **Draw**: `surf_fsheet` (pattern row per screen row, both planes), `surf_fchurn`,
    `surf_ffoam` (three ages: white, thinning, fading), rings in C. +49k (59c) / +50.5k
    (59e) on every frame of Zirekile's board (was 89k/78k in the catalogue); a frame carries
    the draw or a cut step, never both. Held while the camera moves (`PAN_HELD`); it
    reappears three frames after it stops. `MOD_SURF` 7,884 / 7,562 bytes.
  - PC = TI on Zirekile's board, pan and rotations (`x/surf-bench/zfx.sh`, the arena built
    by `x/surf-bench/zirekile.py`). That arena is over 360k without any effect (board 361k,
    rotations 439k, pan 727k: a tall map), so its peaks measure the arena, not the falls.
    The PC churn needs `SURF_NAT` on its random longs (3 pixels differed). The Studio's
    route builds 83 as it is (`studio/trial.py`: its negative `SC_TOP`, -24, stored as a
    u16); `--arena-dir` adds Gariland's contour tail to a route's `ffgv0` for the PC and
    takes its twelve units. The whole Studio trial passes on ti3ds-pc (four views, heap).
- **Sets the TI cannot run** (`effects.COMBO_MEASURED`, never offered): 54 + 56, 55 + 56,
  56 + 56e and 68b + 40 make a `MOD_SURF` image of 9,798-11,782 bytes, over `MOD_ZONE`;
  60 + 46 never draws its fog (239k alone). Every other set is "scroll dégradé": a pan frame
  is ~300k before any effect, so no two whole effects fit while the camera moves.
- **Gating.** `SURF_HAS_EDGE/NEAR/ZONE/ZPTS` follow `SURF_USE`, so a chapter without
  terrain effects carries no zone code. Water effects add 0.4-1.4 KB each, the
  particle family ~2.9 KB once, a terrain effect 3.2-3.7 KB: a chapter with several
  water effects fits in 7-8 KB, under `MOD_ZONE`.

## Drawn on the TI (2026-12-13)

**User, 2026-12-13: the random draw runs in the engine, at every battle entry.** A
campaign battle whose scenario rains (ATTACK.OUT byte 3: 2 rain, 3-4 storm, in
`SOURCE_MAP`'s high byte) keeps its rain (`rain.inc`) and draws only effects that go
with it; any other battle draws a weather and its effects. `State.weather`, which the
rules read, stays the scenario's: the draw is the picture only.

- **The map's block carries candidates** (`tools/surface_fx.py effects_block`, bit 7
  of byte 1): after the Studio's own picks, `count` entries of `fx, zone, at, cost_k,
  weight` -- each effect already placed on that map (zone, chimney or shore tiles, low
  tiles, the falls block), priced there in k cycles a frame, weighted (`studio/fxpick.py
  pool`): 1 + 2 when the map's places suit it specifically (1 for a subtle one), times the
  user's rating (`RATE_W`: top 4, medium or unrated 2, poor 1), times 4 (`PICKED_W`) when the
  user put it on this map in the Studio's Effets pages, drawn where they put it (user
  2026-12-16: "fais peser mes choix du studio dans le tirage"; before, those picks only made
  the Settings' Design "the map's own"). The engine multiplies by 3 an effect that bears the
  weather drawn, never a subtle one. ~330 bytes a map.
- **The draw** (`surface_pick.inc surf_pick`, cold, once per battle): xorshift16 seeded
  by the calculator's clock (`rt_seed`, read and not advanced: the rules' rolls are
  unchanged) or by a fixed design; the weather (the option, the scenario's rain or, on a random
  battle, the season's: `calendar_weather`, 9 = dry, no wet weather drawn; else
  one the candidates have an explicit effect for), then one to four effects: the first
  shows the weather, one water layer, two water points, one ground / sky / wall effect,
  one per variant group, no pair the TI cannot run, the total under 96k (90k when it
  may rain: `rain.inc`'s 6k; 77k until 2026-12-16, below), the scroll option's levels; a set of subtle effects only
  gets one more that shows. **The water keeps moving** (2026-12-15: Design fixed 1, 2 and
  6 froze Gariland's water -- the rippling shore 29b alone, or no water effect): right
  after the weather's own pick (first when there is none) comes a water effect that moves
  (`fxpick.moving`: the water menu's, not subtle, at least 5k; `SURF_PICK_MV`), and a set
  still without one (one pick under a weather) takes it last, when one fits. A map can
  refuse an effect its places would call for (`effects.MAP_OFF`; Gariland's banners 70 went with the effect, 2026-12-19), and
  `effects.DRAW_OFF` takes one out of every map's draw (15, the fast sparkle, and every effect
  rated useless: 52b, the chimney smoke, and 31, 2026-12-16). Rain or storm drawn without an effect bringing its own drops
  (74, 66b) turns `rain.inc` on (`mod_entry` returns it, `SURF_RAINING()`); under the
  scenario's rain no block is kept for it. Tables: `surface_pick.h` (generated).
- **The same draw in Python** (`studio/fxpick.py pick`): same generator, same order of
  draws, integer weights, so a seed gives the same set on the Studio and the calculator.
  `check_fxpick.py` compares the compiled C with it (17,496 cases on 9 maps, Finath and
  Dorter's slums included, ~14 s, `make fxpick-test`, in the guard's `test` suite); `make surface-fx-test` adds the engine's own draws on Gariland
  (30 sets: options x designs) against it, and the Settings' Weather row by its keys.
- **Settings** (CATALOG / MODE, `config.inc`): Weather (auto, or one of eight), Design
  (a new draw each battle, the map's own set as the Studio fixed it -- none when it
  fixed none --, or fixed 1-6: the same set per map as the Studio's seed), Scroll (all
  effects, smooth only, smooth or light). A change draws again at once (`SURF_KEY`); a
  forced weather overrides the scenario's rain on screen. A won battle's save keeps them
  (`world.fx_opt`, the former zero pad, and `prefs` bits 3-5).
- **Effects shown** (2026-12-17, the Settings' last row, read-only, white on black through
  `ui_text`): MOD_SURF writes the set it kept into `Work.surf_seen` (`surf_note`: count,
  weather, rain/night bits, catalogue numbers; again after `surf_link` drops effects), 11
  bytes of the battle's heap. ENTER opens `st.config` 5, one line per effect: the names are
  the Studio's, ASCII-folded, NUL-separated at the end of `ffsurf1`'s tables (`data_blob`
  NAMES, `SURF_NAMES_AT` in `surface_ids.h`, ~1.1 KB of archive once). `surface-fx-test`
  checks the list is the set drawn for every effect and the row's keys.
- **What the image carries** (step 1, superseded by "Base and parts" below): the baked
  water bottoms and the cloud shadows only, `MOD_SURF` 7,382 bytes. The Settings' three
  rows grew SCREENS, the zone's largest image, by 246 bytes (`zone_baseline.json` 9,654 ->
  9,900).
- **At the limits** (`make fx-limits-check`, in the guard, ~30 s): the catalogue's heaviest
  map with water, Finath River (088: view 1 at 18,464 of 18,520 depth bytes, the most water
  tiles of all, 52, the scenario's storm), as a Studio trial route on the shipped core with
  the engine's whole unit table (`FFT_CORE_UNIT_MAX`, 13: six players against seven), played
  by the AI on both sides on ti3ds-pc: the scenario's storm and Weather forced to cloud, both
  with Design "fixed 2" (draws from the whole catalogue since "Base and parts": 30 + 55b + 58
  and 30 + 9 + 65, of which the RAM keeps the baked bottom 30), and the DEBUG page forcing the
  cloud shadows 63 (a part copied in). MOD_SURF must be in the heap exactly when the draw
  keeps a set; read in the base's RAM (`data/surface_layout.json`, written by `module.py`),
  the kept effects are the draw's first ones, linked, each with its part in the heap and no
  part held for nothing. A Studio
  trial (`studio/trial.py`) gives the map its own SURF_FX block: Gariland's, left in place,
  drew Gariland's cells and zones on another map.
- **Benchmark** (`make fx-limits-bench`, ~35 s, 30 s of AI per option; 2026-12-13):

  | options | set drawn | fps | dropped | longest frame | free at end |
  |---|---|---|---|---|---|
  | clear, the map's own (none) | no layer | 25.8 | 71 | 983k | 10,410 |
  | storm, the map's own (none) | rain.inc alone | 25.5 | 74 | 989k | 10,410 |
  | storm, fixed 2 | 30 + rain | 25.5 | 79 | 989k | 1,838 |
  | clear, fixed 2 | 30 (baked) | 25.8 | 75 | 983k | 1,838 |
  | cloud, fixed 2 (any Scroll) | 8 + 63 | 22.4 | 250 | 1,124k | 1,838 |
  | auto, a new draw | | 25.4 | 78 | 980k | 1,838 |

  The layer holds 8,572 bytes on this map (image 7,382 + its masks), whatever it draws; a
  baked bottom and the original rain cost the pace nothing, the cloud shadows 3.4 fps. The
  Scroll option changes nothing here yet: every carried effect passes all three levels.
  The lowest free block stays 1,826 in every option.
- `data/ffbm.bin` now depends on `data/surface_set.h`: `chapter_desc.py` writes it
  after the images were built, and a package shipped the previous set.

## Base and parts (2026-12-13)

The whole catalogue on the calculator (user: "intègre tous les effets", the shared code
factored, flag it past 100 KB). `MOD_SURF` is the layer's **base**; every effect's code,
every mask but the water's and the battle-start draw are **parts** in two archived banks,
copied in by the resident's door only when the battle's draw keeps them.

- **The base** (`surface.inc` with `SURF_PART 0`, `tools/module.py SURF_BASE_FLAGS`): the
  block, the water tiles and their cut, the frame, the link. **6,748 bytes** in RAM (4,562 since
  its setup runs in the zone, 2026-12-14 below; step 1's
  image held five effects in 7,382; the whole catalogue in one image would be 50,976).
- **A part** (`tools/surface_parts.py`): `battle.c` built again as an image of its own
  (`SURF_PART k`, its effects' `SURF_SET`, its `SURF_HAS_*` masks), run on the base's
  context through a pointer (`module.h`: `M` is `*mod_mp`), so it costs the RAM of its
  code and statics alone. Its entry `surf_part(op, Surf *, ModCtx *)`: op 0 registers its
  masks and draws in the block (`SurfHk`), op 1 lets go (its lists, its hooks).
  - Effects whose cases call the same routines share a part (9 / 9B / 9C, the row shifts of
    3, 29, 34, 43, 44, the veils 7, 10E, 35, 38-40...): 53 effect parts, 5 mask parts
    (edge, near, zone points, zones, chimney spots), the sprite part (below), 1 draw part.
  - The sprite rows, shapes, noise and the falls' sheet and ropes are **one archived copy**
    (`surface_fx.data_blob`, 9,252 bytes after the parts in `ffsurf1`) every part reads in
    place (`surface_data.h` under `SURF_DAT_EXT`, `surf_dat`): it was copied into each part
    that used it (113 KB of parts before, 91 KB after, the grouping included).
- **Banks** `ffsurf1` (the tables, then parts 1-n) and `ffsurf2` (the rest), core package:
  `'FSP1'`, first part, count, the tables' offset, an offset a part; a part: entry, RAM
  size, stored size, its bytes (the trailing zeros, its statics, left out). **93,662 bytes**
  of archive (64,784 + 28,878): under the 100 KB the user set, close to it (71,174 since the
  sprite part, 2026-12-14 below; 85,868 in the core now, [SURFACE_FX_REPORT.md](SURFACE_FX_REPORT.md)).
- **The door** (`surface_door.inc`): op 1 answers bit 3 when the draw is wanted -- the door
  copies part 7 (`surface_pick.inc`, 2,342 bytes) in, op 6 draws, the part is freed before
  the block is made -- then bit 2 when parts are wanted: op 3 lists them, each is copied
  into a block of its own (`malloc`, leaving `SURF_DOOR_KEEP` 256 bytes free) and written in
  the base's `surf_box` (op 5), op 4 links. The link leaves out an effect whose part or
  mask did not come, gives back a part only left-out effects needed, and the whole layer
  when nothing is left to draw. The base frees the parts' blocks.
- **The draw takes the whole catalogue** (`SURF_CARRIED`: every effect has a part or is
  baked); the RAM decides at battle start: `surf_begin` drops the draw's last effect
  until its block fits, the door drops an effect whose part does not.
- **Every effect forced alone at the limits** (`check_fx_limits.py --each`, 87 servers,
  8 at a time, ~45 s; Finath, 13 units, the heaviest case): 15 run -- the four baked
  bottoms, 44, 47 / 47b / 47c, 48, 49, 52b, 62 / 62b, 63, 74 -- at 19.4-23.7 fps, 47 at
  16.8; the 72 others are refused cleanly (no RAM for their planes, tiles or part: the
  layer gives everything back, 10,040 bytes free). Lighter battles keep more.

## RAM: the water on a shipped battle (2026-12-13)

Gariland (11 units, the chapter's wettest battle: 38 water tiles) leaves one free block of
~9.7 KB; at the first try no water effect fit (base + block with 64 bytes a tile + part:
300-6,800 bytes short). What was done, measured with `check_fx_limits.py --each --state`
on ram-check's Gariland state and `tools/surface_report.py` (need per effect and set):

- **Smaller block**: a zone's anchors (`zpts`, 256 bytes each) only for the zones that
  want them; `SurfTile` 64 -> 62 bytes (its `full` flag was unused).
- **The pose cache's tail** (`surface.inc surf_take`): the cache holds 32 entries for 13
  actors. When the first try leaves effects out (op 7: named, kept), the door tries again
  with op 1's argument set: the water tiles go into the cache's last entries (at most
  `SURF_AC_LEND` 12, 2,356 bytes at Gariland) instead of the block, or, for an effect
  without tiles, its part (op 8). Those entries leave `ac_live`, which every scan stops at
  (actors.inc, fft.c, monster_ko.inc), their keys free; the base gives them back with the
  block (`surf_free`, `surf_give`). No heap call: cutting the cache with `HeapRealloc`
  (tried first) left a hole between locked blocks, far from the free one, and let no water
  effect in. Each entry lent shows ~1.5 % fewer pose changes at Gariland (~2.2 % at
  Orbonne) on whole AI battles; the frame count does not move.
- **Baked sets give everything back**: a set left with baked effects alone (0k, already in
  the view) frees the base, block and parts (`surf_link`): Gariland's battle-start draw kept
  9.5 KB for effect 4.
- **The block keeps air** like the parts (`SURF_KEEP` 256): a transient at 12 bytes free.
- **Result at Gariland**: 30 effects run alone (10 before) -- water 1, 11, 15, 15b, 19,
  28c, 28d, 33, 37, 55b at 18.9-24 fps; weather 44, 47 / 47b / 47c, 48, 49, 52b, 60 / 60b,
  62 / 62b, 63, 65b, 66b, 67, 68b, 69, 71, 72, 74. Cost: the resident +136 bytes (ram-check
  start -500 against its baseline), the base 7,206 bytes. 24d, 24e and 54 fit at a base
  162 bytes smaller and miss by ~130 now; the water effects with a plane (2,000 bytes more)
  do not fit at Gariland.
- **Rejected**: the particles without a plane (cut by their tiles): the same pixels and
  2,000 bytes fewer, but +65-83k a still frame for 9, 23, 25, 27b.
- **Hidden tiles left out** (user, 2026-12-13: 10 %): a tile with fewer than
  `SURF_TILE_MIN` 15 of its 144 top pixels shown is not kept (`surf_tile` counts them, up to
  15, while it cuts the tile by the depth). Gariland keeps 28 / 24 / 28 / 22 of its 38 tiles
  per view; the water lost is 0.2-0.8 % of the pixels seen. Lent tiles take 12 entries while
  a view is built, then give back what they leave (7-9 kept, the tiles moved to the cache's
  end; a turn takes the 12 again). The same 30 effects start (the room is taken before the
  view is known); the water effects gain 0.4-1.9 fps (33: 18.9 -> 20.8). A per-map maximum
  over the four views, written offline, would take 9 entries from the start.
- **What was still short at Gariland** (2026-12-13, `tools/surface_report.py`, 256 bytes
  of air included): 2.4 KB for every effect alone but 7 and 73, 3.5 KB for every Studio set
  but two; the next section's work closed most of it.
- **A spell freezes the layer** (user, 2026-12-13): while a combat effect plays
  (`W->fx_sel`) the layer is not drawn and its clock stands; the kept picture shows it as
  it was. `surface-fx-test` checks it on Gariland (and the lending above).


## RAM: the base set up in the zone, one sprite part (2026-12-14)

The user: "go mod_Surf opti et go asm", then "go asm sur les parts aussi". Measured on the
real AMS (ti3ds-pc, `ram-check`, `check_fx_limits.py` and its `--each` on Gariland).

- **The base sets up in the module zone** (`tools/module.py surf_cold`): the setup code
  (`surf_needs`, `surf_want`, `surf_begin`, `surf_link`, the part and sprite tables) is
  moved after the statics, behind the label `surf_cold`, and the build fails if the frame's
  code reaches it (but `surf_frame`/`mod_entry` -> `surf_begin`, `mod_entry` -> `surf_link`).
  The door installs `MOD_SURF` in the zone, runs op 1 there (its argument's bit 1: the cold
  code is present) and the parts' copy-in, then copies only the image up to `surf_cold`
  (`surface_layout.json` `heap`, op 10) into the heap and rebinds the parts (op 9: each
  part's op 2 sets its `mod_mp`). The frame reads each effect's needs from `s->nd`, filled
  by the link. A changed draw key frees and reinstalls the layer. Heap copy 7,206 -> 4,562
  bytes; the resident +106 bytes (the door).
  The door's setup ops (3, 5 to 8: parts wanted, `surf_box`'s offset, the draw, named/kept,
  the cache's tail) went past `surf_cold` too, in `surf_setup_op` (2026-12-20): heap copy
  5,686 -> 5,486 bytes, the 4 bytes Gariland's draw part missed once Thieves Fort shipped.
- **One sprite part** (`SURF_PART_SPR` 6, the draw part is 7): `surf_spr_rows`, the blitter
  of the compiled shapes and banners, was compiled into every effect part that drew a
  sprite. It is now a part of its own, called through `surf->hk.spr_rows`; the effect's
  call carries an asm marker (`| SURF_USES_SPR`) that `tools/surface_parts.py` reads to
  write `SURF_FX_SPR[]`, so the base wants the part for those effects and the link drops
  one whose sprite part did not come. The tile cut's state (`surf_ct`, `surf_cn`) moved into
  the Surf block. 35 effects use it; their parts shrank 800-1,064 bytes each.
- **The sprite part in 68000** (`surface_fx.inc`, C kept for the PC): the setup in C (the
  clip, the words on screen as masks, the cut tiles' records), then two loops -- the three
  words on screen with no cut (a plane mask, or a row of ones read with a zero step), or the
  general one, which masks the words off screen and works the tiles' rows by a subroutine.
  1,110 -> 862 bytes. Same pixels: `check_capacity_render.py --case pan --surf 24|32` (TI
  checksum = PC's while the camera moves, i.e. through the tile cut); same cost: the 69
  effects kept at Gariland have the same longest frame and 0.11 fps more on average.
- **Free resident room**: LZ4/LZ4W left `lib/unpack68k.s` (unused, 222 bytes), and
  `tilog` in the launcher only under `STORY_LOG=-DFFT_STORY_LOG` (586 bytes).
- **Result at Gariland** (`check_fx_limits.py --each`, 11 units): 69 effects run alone
  (30 on 2026-12-13) plus the four baked bottoms; out for RAM: 7, 31, 34, 35, 38-40, 42, 43,
  45, 46, 59c, 59e, 73. `tools/surface_report.py`: 26 of the 32 Studio sets fit (15 before);
  short are "Miroir habité" (304 bytes) and "Eau vivante" (220) of the water sets, and four
  weather sets not meant for Gariland (2.7-6.1 KB). `ram-check` play margin +248 bytes on
  both battles. Finath at 13 units keeps every effect of the storm and cloud draws.
- **Archive**: `ffsurf1` 64,530 + `ffsurf2` 6,644 = **71,174 bytes** (93,662 before): the
  sprite rows no longer repeated in 35 parts.

## RAM: a lighter resident, zones without the wet plane (2026-12-14)

- **The resident gave back 1,711 packed bytes** (RESIDENT_BUDGET.md item 2): the Status
  plate in `MOD_SCREENS`, the settings in `MOD_CONFIG`, a battle's cold load in
  `MOD_SCENARIO`. Free at Gariland's start 10,410 -> 13,112 bytes (Orbonne 11,210 ->
  14,112), so 74 effects run alone there (69 before).
- **A zone needs no wet plane** (user's OK 2026-12-14): `surf_ztab` leaves the water tiles
  out of the zone's table, where the 2,000-byte wet plane (and the water tiles it needed)
  used to clear the water tops pixel by pixel. The table knows tiles, not faces, so a water
  tile's walls lose the zone too: only the "all" zone shows it (42, 43, 45: 6-752 pixels a
  view, mostly the map's skirt under the canals); the height thirds (38-40, 46) are the
  same pixels. Block -4,432 bytes. `check_surface_masks.py` takes the wet plane from a
  water effect (12) now.
- **Result at Gariland** (`check_fx_limits.py --each`, 11 units): **81 of 87 run alone**.
  The seven terrain effects all come in, forced alone (25.9 fps with no effect): 45
  23.8 fps, 42 23.1, 43 22.7, 38-40 22.1, 46 19.2 (230 dropped frames). Out: the four baked
  bottoms (2, 4, 8, 30: in the map's picture, no part) and the falls 59c, 59e (they read
  the map's falls block; Gariland has no falls -- not a RAM matter, which the report's RAM
  model does not see). The other effects' fps moved by up to +-0.8 both ways: the AI runs'
  own spread, mean -0.3.
- **Sets** (`tools/surface_report.py`): 29 of 32 fit Gariland's RAM (28): "Nuit de marais"
  (60+46) now does, "Cimetière aux corbeaux" (68b+40) is 1,434 bytes short (3,400). The
  verdicts did not move: 18 degraded, 14 impossible, all 14 for CPU (sum over 77k); the
  closest are 55b+54 79k, 52b+70 80k, 47c+71 81k, 54+56 and 7+24d 84k, 29+9 85k.
- **The 10 % tile cut** (`SURF_TILE_MIN`, now overridable for a bench): not a RAM gain --
  the block is sized before the view is known. Without it the same 74 effects ran, with
  0.13 fps less on average and 1.2 fps less at worst, so it stays. Sizing the block from a
  per-map offline maximum of the tiles kept would turn it into ~640 bytes at Gariland.
- **Archive**: `ffsurf1` 64,570 + `ffsurf2` 6,644 = 71,214 bytes. Superseded: 85,868 bytes in
  the core (`ffsurf1` 64,676 + `ffsurf2` 13,310 + base image 7,882,
  [SURFACE_FX_REPORT.md](SURFACE_FX_REPORT.md)); kept as the 2026-12-14 record.

## Night water: dark grey, the moon and clouds only (2026-12-14)

The maps stay as ripped (day); night is an effect. The water's colour is the effect's
(user 2026-12-14), so 17 (moon) and 10f (night clouds) paint their water dark grey first
and show nothing else on it: the moon's path for 17, the clouds and the moon for 10f.
No stars, and the map's own white glints are left out while either is in the set
(`surf_dark` in `surface.inc`, bit 4 of MOD_SURF's answer, `SURF_DARK_WATER()` in
`fft.c`): the drifting white points hid the effect (user's OK on the GIFs). A new night
water effect joins `surf_dark`.

Cost per frame on Gariland, `check_capacity_render.py --case board --surf N` on the
current banks, steady frames against the board without effect, PC checksum = TI checksum
and the same pixels at every pass:

| pass | 17 | 10f |
|---|---|---|
| as it was (per-pixel moon; 10f: `k_dark` then `k_two`) | 161k | 215k |
| 1. the moon a long at a time (`SURF_NOISE` stored bit-reversed: one rotate a row) | 64k | 121k |
| 2. 10f's darkening and clouds in one pass (`k_dtwo`) | 64k | 80k |
| 3. `k_dark` / `k_dtwo` in 68000 (inline asm, C on the PC) | **41k** | **56k** |

Both now fit the 77k a set may spend (`studio/effects.py` `TI_K`, `surface_data.h`
`SURF_COSTS`). The board's single 365k frame is the water cut (frame 6), the same for every
water effect, not the effect's draw.

**Bench trap.** The per-effect image bench (`x/surf-bench/fx.sh`: a private MOD_SURF base
built with `SURF_SET` masks) no longer measures anything since the base and parts split:
its base finds no matching part in `data/ffsurf*.89y`, so the TI draws no effect while the
PC does, and the checksum assert fails. Measure on the shipped banks instead: rebuild
`data/ffbm..ffbq.89y` and `data/ffsurf1/2.89y` (`make`), then `--surf N` without
`--module-dir`.

## Night drawn from the pool (2026-12-14)

The maps are ripped once, by day, and none is a night battle; night is drawn like the
weather (user's OK 2026-12-14). The draw takes the moment first (`studio/fxpick.py`
`pick`, `surface_pick.inc` `surf_pick`, step for step):

- the Settings' **Moment** row (`fx_opt` bits 6-7, `FX_OPT_MOMENT`): auto, day, night;
- auto: a map the Studio marks as a night battle (bit 6 of the SURF_FX block's zones byte)
  is always night; a forced sun is always day; else one battle in `SURF_NIGHT_IN` (4) is
  night -- 25.8 % of the auto cases of `make fxpick-test`;
- by night the day-only effects leave the candidates and the night ones (night or dark:
  10f, 17, 40's night word aside, 60, 60b, 69, 72) come in (`SURF_PICK_F` bits 6-7,
  `fxpick.light_class`); no sun is drawn by night; the rest of the draw is unchanged.

So the pool a map carries holds both lights (`effects.pool(m, light='both')`, the HARD
day / night contradictions left to the draw): Gariland's grew from 47 to 53 candidates
(the engine reads 64 at most).
`Surf.night` keeps the moment drawn (the engine's report, `check_surface_fx.c`). The
scenery stays as ripped; a night water effect paints its own water (above).

The Studio draws the same: its random proposals take a Moment option (web page select,
`effects.redraw(..., moment)`), and a night set's note starts with "nuit".
`make fxpick-test` checks C = Python on 32,400 cases (9 maps and Gariland's block marked
night, the four options), that no day effect is drawn by night nor a night one by day,
that night sets do draw night effects (2,111) and day sets day ones (4,229), and the auto
share stays between 18 and 32 %; `surface-fx-test` checks the engine's own 54 draws.

**17 and 10f in the pools.** The Studio priced them from the bench's reference screen
(`WATER` cycles); recalibrated so the Gariland figure is the TI's new measure (17: 72,207
on the reference, 41k at Gariland; 10f: 98,624, 56k). They now enter the pools where they
fit: Gariland and map 56 both, maps 77 and 32 only 17 (10f 101-103k there).

## The game first (2026-12-14)

The user's rule: the walk, the scrolling, the cursor, the plates, the menus and the next
action (the player's pointer or the AI's) answer at once; the water and the other effects
may lose frames, and they animate whenever the frame has room (user, same day: the walks and
the blows animated too, a quarter turn and a spell's own effect need not). `surf_frame`
(surface.inc) holds off entirely -- no draw, no mask step, its clock stopped, the water
keeping its scenery as on a pan -- only while a plate or menu is still being made
(`!W->hud_ok`) or the view turns; a spell already holds it (`W->fx_sel`). Through a key held
(the cursor gliding), a walk, the tile or target choice and an action it draws only what the
frame's estimate (`W->left`) still has room for, the first effect included. **An AI turn is
not one of them** (user 2026-12-16: "c'est la même chose" as the cursor's scroll): its first
effect draws on every frame, still or panning, as when nobody plays. Gariland on ti3ds-pc,
both sides AI, 1,231 AI frames: the layer skipped no frame for its estimate; it held only for
the battle-start banner, a spell and a plate being made, as on the player's turn.
Gariland on the PC, an auto-battle with a 53k water effect: the water moves on 72 % of the
walk frames and 69 % of the action frames (0 % when it held off through them); a 173k
effect never fits those frames and animates at the menus only.

`make -C games/fft/campaign fluidity-check` holds it (`check_fluidity.py`): Gariland on the
shipped packages (ti3ds-pc), without a layer and with the catalogue's costliest draw a fixed
Design makes that installs whole (`fx_worst.py`, forced from RAM: 15b+55b+62+65b, 77k of 77k,
on the 2026-12-16 catalogue, 15 and 52b out of the draw), each against its own numbers in `fluidity_baseline.json`. The first target was
the build before the surface effects (6a2b431); once the battle matched or beat it, the user
made the speed of 22fa453 the guard: at most 10 % slower (a frame at least), 5 % fewer frames
a second, checked before every commit (ti-commit). The table below is against 6a2b431. The scenario: the
cursor over four enemies with two quarter turns, [SHIFT] to the turn menu, Move, the longest
walk, Wait, then two AI turns, all read from RAM.

| | before the effects | sans | combo |
|---|---|---|---|
| plates (frames after the cursor lands) | 4 4 6 4 | 4 3 3 4 | 4 3 4 4 |
| cursor after a quarter turn (frames) | 4 4 | 3 4 | 4 3 |
| turn menu, reach tiles (frames) | 3, 8 | 1, 8 | 1, 7 |
| walk (game frames) | 33 | 33 | 33 |
| next unit's plate after Wait (frames) | 35 (64 on another run) | 11 | 13 |
| attack start (frames) | 6 | 5 | 6 |
| AI THINK, Delita then the Squire (frames) | 62 74 | 57 52 | 60 53 |
| the player's part: fps, dropped | 21.2, 14 | 23.1, 13 | 22.3, 15 |
| the whole run, AI included: fps, dropped | -- | 25.4, 26 | 24.7, 30 |

The reach tiles take 8 frames again since the Move's hidden dots are drawn whole (2026-12-14,
REACH_CONTOUR.md): the test that inverts a mostly hidden dot cost 3 more frames in C and
runs in 68000 asm (ring_scene.inc `ring_most_hidden`, 3,367 cycles a dot against 5,912).
Without that test they took 6, because the Move reach is computed in the turn menu's idle
frames (fft.c `reach_prepare`, keyed by the unit and `hl_seq`); the glints are drawn by an
asm loop (scene_asm.inc `glint_rows`) and the units' draw order is sorted from the previous
frame's; the plates' text, outline and mask are asm too (scene_asm.inc, text.inc). The same scenario side by side, the three builds at the same emulated time:
`x/fluidity/avant-apres.gif` (check_fluidity.py `--shots`, a picture every 2 frames); the
speed held since 22fa453, without a layer and with the combo: `x/fluidity/vitesse-garde.gif`.

Before the key freeze, the combo dropped 19 frames over the cursor's part (5 over the
target); before the game-phase freeze, the AI's reach and glide lasted 9 frames longer and the
menu after a walk came 5 frames later. The AI's thinking now draws every picture (fft.c
`AI_THINK_STEPS`, check_ai_pause.c): the old build drew one in four while it thought.

## The Settings on a raining scenario, the Studio's preview (2026-12-14)

User, on Orbonne: Storm gave the same rain as Rain, Snow lit chimney smoke, and Design
"fixed 1-6" always showed the basic animated water. Three causes, all fixed and checked on
the shipped packages (ti3ds-pc, Orbonne's battle state, `fx_opt` and the design bits
written in RAM, the layer read back by `check_fx_limits.layer_state`):

- **Orbonne's descriptor shipped a day-old pool**: `opening/data/ffod.bin` depended on
  neither `tools/surface_fx.py`, `studio/effects.py`, `studio/fxpick.py` nor the map's
  record. It does now (`opening/Makefile`); Gariland's `data/ffgd.bin` also depends on
  `manifest/maps/022.json`, so a Studio choice reaches the shipped map.
- **A forced weather replaces the scenario's** (`surface_pick.inc`, `fxpick.py pick`:
  `original = 0` when the option is set): Storm kept Orbonne's rain and excluded the
  effects bringing their own drops (74, 66b). Now Rain draws 4 + 55 + 74 + 65, Storm
  30 + 66b + 72, Snow 8 + 48 + 65, Fog 8 + 60 + 65 + 68b, Cloud 65 + 68b (29 left the catalogue 2026-12-18). On "auto"
  the scenario's rain stays, as in the original.
- **The weather shows in the set** (rule A, first draw with a weather): the weather's own
  candidates in the ground / sky / wall slots first, then its other candidates, then all.
- **Weight 0 = forced only**: a non-indoor map's pool also carries the sky effects of every
  weather it has none for (`fxpick.py pool`, Orbonne: 44, 48), drawn only when the
  Settings force that weather; an automatic draw skips them.

`check_fxpick.py` (32,400 cases, 0 failures) holds the rule; `check_surface_fx.c` hides
Gariland's own set on its catalogue board (the descriptor's `SURF_FX` offset zeroed in the
loaded file), since that set is now the Studio's choice and no longer empty.

**The Studio's preview is the engine's** (`studio/fxprev.py`, `tools/ti3ds/src/fxfilm.c`,
user 2026-12-16: filmed by the console's own emulator): `fxprev.route` builds the map's
Studio route once (`trial.route`'s packages, installed and walked into the battle on
ti3ds-pc, Design 1, then saved as `x/fxprev/NNN/ti/ready.t3s`, ~40 s while the decisions
other than the effects stay the same) and `fxprev.plan` writes what `fxfilm.c` needs: the
descriptor's `SURF_FX` offset, the State fields, the tiles' zone, water and spot bits, the
falls block, the game's idle loop and the camera windows of each kept view. To film a
choice, `fxfilm.c` loads that state, writes the choice's effects block into the archived
descriptor in place, flips `dbg_zone` so the layer re-keys, turns `State.rot` and puts the
camera on each window in turn. The battle is frozen by the KO pause (`morph_mask`: no
plate, no cursor), unit 0 hides on the anchor tile, the others are off the map. Each window
waits until the tick wraps, so every film starts at tick 0 and the windows join without a
seam. Only the windows where the choice can draw are filmed (its wet tiles, zone bits or
spot cells; all of them for a weather on every tile). The game's idle loop is skipped while
it films (ti3ds patch 0008, ~25 % of the time). Lenalia, 4 windows a view: 0.29 s on the
PC, 1.3-2.2 s in Azahar (380-620 emulated frames); the New 3DS itself is not measured yet.
The 3DS films with its own emulator from `studio/fxprev/NNN/` (`fxprev.push`: the state
and the plan, sent once per route); without them it plays the PC's film, made by the same
`fxfilm.c` on ti3ds-pc (`POST /fxfilm`) and put as `studio/fxprev.fxa` with its key. What
it shows is what ships:
- the zone changes the picture (38 "low" mists the hollows only, "high" greys the walls:
  58,604 pixels differ over the film on Gariland); the review GIF tiles are one film per
  effect and show no zone;
- the baked effects (2, 4, 8, 30) draw nothing on screen: their look is in the map's views.

**An effect drawn on plain water takes the glints off** (user 2026-12-18, replacing the
2026-12-14 rule "a water layer replaces the glints"): the water mock-ups the user rated put
most effects over the glints, the bottoms (pebbles, scales, depth) included, and a few on
plain water (rings, sparkles, star glints, rain, bubbles, steam, smoke, hot spring; the
caustics, the marsh and the slabs too). `effects.GLINTLESS` lists them, `SURF_NOGLINT` in
`surface_ids.h` is generated from it, and a set holding one leaves the map's glints out of
the frame (`surface.inc surf_dark`). The glints themselves are half the old lattice (one
even column in 16, the mock-ups' density, `fft.c make_glints`). The Studio lists the glints
as an Eau choice of their own, « Reflets de base » (`tds.BASE_FX`, id `base`, never a
catalogue number): choosing them takes the plain-water effects off, and one of those takes
them off. Otherwise they can be
taken off too (decision `fx_base` False, user 2026-12-16: « Vider » took everything but
them): `trial.route` then ships the DRY water block, so the map has no glints at all.

**On the main screen** the Studio's TI picture plays the choice in force: the film's pixels
where the engine drew (`fxprev.overlay`: the coverage bitmap `fxfilm.c` returns), the
picture's elsewhere and on the Studio's own units, so no plate or cursor shows and the
notes stay in place. A view's picture holds bands the battle's camera never reaches (the
camera follows a tile): the plan's `reach ROT X0 Y0 X1 Y1` (`fxprev.reach`, from the
windows' lowest to highest camera) bounds what it shows, and the 3DS greys the rest halfway
to mid grey on the filmed picture (user 2026-12-16; Lenalia: 19 to 706 drawn pixels a
view, `/studio`'s `fxreach` gives the box in force). A
line on that picture names the effects in force and the glints' state (3DS
`st_fx_reminder`). The web map page's Effets section shows « Reflets de base » the same
way. Every catalogue effect changes pixels on Gariland's preview except 65 / 65b, which
draw under a walking unit only. 58 (the moving branch) drew nothing there until `br_pick`
tried every start anchor: it now keeps the longest projected chain (1,802 px on Gariland,
2,549 on Orbonne). The Effets page's top screen shows the same whole view for the page's
own choice; L / R turn it at once (the view's picture until its film comes).
The ten duos no review GIF drew are filmed this way on map 77
(`fxprev.py --duos`), cropped where they differ from the same battle without effects (the
breathing units would win `fxtiles.crop`).

## A new draw at every battle, a dry weather by default, the lists rated (2026-12-14)

**The seed.** The user saw the same set at every entry ("ça me met toujours l'animation de
base"). The Design "a new draw" read `rt_seed`, and that seed is fixed for each battle: it is
the scenario's number, and Orbonne's opening sets 97. The door (`surface_door.inc`) now takes
the 256 Hz clock when the battle's effects are first set up (`SURF_SEED_TAKE`), and uses it in
place of `rt_seed` while the draw runs. The rules never see it. The seed is not taken in
`opening_start`: that runs before the title, always the same number of ticks after the launch.
- Measured on ti3ds-pc with the shipped packages: three Orbonne entries, with different time
  spent in the opening's beats, drew three different sets (free heap 2,800 / 12,362 / 4,428).
- The seed stays the same for the whole battle: going to Design fixed 2 and back to 0 redraws
  the same set.
- PC builds and check carriers keep `rt_seed`, so the checks still replay.

The 12,362 entry kept no effect at all. That is Orbonne's RAM, not the draw: `fxpick` never
draws an empty set on map 56 (2,000 seeds), but `surf_begin` drops a set's last effects while
the masks do not fit.

**The weather on auto.** A map with no weather of its own now draws a dry one: clear, sun,
cloud, fog or wind. The sun is drawn `SUN_WEIGHT` (3) times as often as each of the others.
- Rain, storm and snow come only from the scenario's flag (`original`), or from the Settings,
  which still force any weather, on any map.
- Gariland, 2,000 seeds: sun 33 %, fog, clear, cloud and wind 16 % each (night leaves the sun
  out one battle in four).
- `make fxpick-test`: C equals Python on 32,400 cases.

**The lists in the user's rating order.** The order comes from a review on Gariland, under the
77k budget. `effects.RATED` holds the tiers: top, medium, not rated (over the budget there, or
not seen), poor, useless (Écailles + écume).
- `catalogue()` and `tds.fx_text` list the effects, and the duos and trios, in that order.
- An E line gains a 16th field and a C line a 9th: the tier.
- The console marks each tile "top", "moyen", "bof" or "inutile".
- The draw weighs them (2026-12-16, `fxpick.RATE_W`: top 4, medium or unrated 2, poor 1); a useless one is out of it (`DRAW_OFF`).

**Zones within the budget (console).** A tap on a zone effect skips the zones the budget left
cannot pay, and the tile shows the price and name of the zone the tap gives. It is greyed only
when no zone fits.

**Herbes ondulantes (12), three passes** (user 2026-12-14: "mega gourmand"). Measured with
`check_capacity_render.py --case board --surf 11`: the median of the last 40 frames, against
the same board with the baked bottom 2. The checksum stays D864 at every pass, so the pixels
are the same and the PC equals the TI.

| pass | steady over the board | ffsurf1 |
|---|---|---|
| as it was (`surf_plot` a pixel: two multiplies, a `% 13` and a `% 5` a blade) | +142k | 64,218 |
| 1. a blade a call (`surf_blade`): the rows walk up by a stride, the modulos become counters | +101k | 64,218 |
| 2. its six rows unrolled, no bounds check when the blade is whole on the screen | +85k | 64,784 |
| 3. the pixel in asm: `btst`/`bset`/`bclr` on bit `~x`; the bend is `SIN >> 7` on rows 1-4 and `5 SIN >> 9` on row 5 | **+64k** | 64,480 |

`TI_K` and the catalogue price follow: 224k becomes 64k on Gariland.

**Ressac (73) and light shafts (67) were priced wrong, not slow.** Both already had their
three passes (the table above: 73 213k -> 65k in asm, 67 degraded to two shafts). The console
multiplied a spot effect's price by every chimney of the map, 3 on Gariland. That gave 73
196k and 67 149k, while the default placement puts each on one cell. 73's waves even run once
over the whole shore, whatever the number of cells. `effects.spot_tiles` now gives an
effect's default cells, and both the price and the console's choice use it: 66k and 50k.

## The snow is shared with the scenes (2026-12-31)

48, 48b and 48c's flakes live in `snow.inc`: the battle's layer and the scene player (`campaign/scene.c`, Fort Zeakden's opening)
include the same code.

## The straight rain is an effect, a forced weather shows its own (2026-12-14)

The user: "la pluie de base (24 gouttes toute droite) devrait être un effet", and "orage
devrait runner l'effet storm et snow l'effet snow". Orbonne kept rain.inc's drops whatever
the draw, and a scenario storm left 66b out.
- **77 "Pluie droite"** (Météo menu, sky, rain only) is rain.inc's 24 drops. MOD_SURF has no
  part for it: the core draws it (6k in asm).
  - The draw takes it out of the set and turns the rain on.
  - In a map's own set, or forced from the DEBUG page, it does the same.
  - Its pool cost is 0, because `RAIN_K` is already kept out of a wet weather's limit.
- **The scenario's weather is a forced one.** Rain (2) or storm (3-4) is drawn as if the
  Settings forced it: weight-0 entries come in, and 74 and 66b are no longer left out.
- **The first effect is the weather's own falling one.** A falling weather (rain, storm,
  snow: `FALLING`) takes its own sky-slot effect first.
  - For rain, that is the straight rain. 74 (slanted rain and crowns, rated poor, 57k) was then
    removed from the catalogue (user 2026-12-15: "les éclaboussures c'est nul"). Its rain and
    crowns (`fx_splash`) stay as part of 66b.
  - 9 maps x 300 seeds: a scenario storm draws 66b 300 times out of 300, a scenario rain the
    straight rain 300 out of 300, forced snow 48 300 out of 300.
- **One falling rain a set.** 66b and 77 share one variant group.
- **Who draws rain.inc.** While the layer runs (`SURF_ACTIVE`), the draw's rain flag decides.
  Without it (no surface block, or no RAM for it), the scenario's rain falls as before.
- **Sky effects leave indoor maps.** 66b and 77 join `SUITS['sky']`, so no rain falls
  indoors.
- **Checks.**
  - `make fxpick-test`: C equals Python on 32,400 cases. Its rule now checks that 77 never
    reaches the engine's set, and that rain falls only in rain or a storm.
  - Real-check: the 2-minute AI battle at Orbonne runs at 23.02 fps, against a baseline of
    22.93.
  - With 74 as rain's first effect, the same check ran at 21.58 fps (-5.9 %, a failure). This
    is why the straight rain comes first.

## The drifting branch's places (2026-12-15)

58 (a branch carried from one end of the water to the other) needs animated water on
screen, then one of two places. The user's rule: "forêt avec une eau qui descend ou des
cases d'eau qui sont collées au bord de la map".

- Running water in a forest.
- Water on a tile of the map's border, so the branch comes in from off the map and goes out.

Its cost is 36k (`TI_K`, ti3ds-pc, 2026-12-15), not the 3k first measured: that was a
Gariland where it drew nothing (a chain of one anchor). Since `br_pick` takes the longest
drift it draws two branches, the sprite part's rows included. Its path interpolation runs
in 16 bits (`fx_branch`, no `__mulsi3` a frame, identical output).

It is the HARD condition `drift` (`effects.edge_water`), so the draw never takes it
elsewhere. It used to be any map that was a forest or had running water, which drew it on
dry woods where it has nothing to float on. Among the ripped maps it now suits Gariland,
Dorter's slums, Orbonne, the Fovoham plains, Sweegy Woods, the Lenalia plateau and Finath.

## Every effect in 68000, 70k a frame at most (2026-12-15)

The user: "passe tous les effets en asm", and "viser 70k max par effet ou 85k maxmax", with
leave to degrade, lessen or slow an effect to get there. Before this pass 21 effects were
over the 77k budget and the draw never took them. Now none is: the dearest is 46 at 71k
(SURFACE_FX_REPORT.md).

**In asm, same pixels.** Each effect was built alone in Gariland's board (`check_capacity_render.py
--case board --surf N`). Its TI checksum stayed the same for all 87 effects.
- The kernels: `k_tile` skips an empty mask long, and a row whose tile row is 0. `k_two`
  tests `m & (w | g)` first. `k_pat` and `k_rowshift` are whole asm loops: a row's sine, its
  threshold and its empty mask are tested in registers.
- The batch plot `surf_plots` (`SURF_PT_BEGIN / SURF_PT / SURF_PT_END`) draws up to
  `SURF_PTB` points in one asm loop. `surf_col_light`, `surf_disc` and the veil loop of
  `surf_puff` are asm too.
- Whole effect loops in asm: wind, golden motes, the moon's column.
- Divisions became counters carried from frame to frame: steam, bubbles, rain, snow.
- **The whole loop in asm wins, an asm primitive inside C loses.** The wind went 186k ->
  163k with asm plots, then 179k with an inline register-bound plot (register pressure in
  the C loop), and 59k with the anchor loop itself in asm.

**Degraded** (before/after GIFs: `x/studio-review/opt70/*-avant-apres.gif`):
- 36 steam: one anchor in two.
- 46 stagnant mist: fewer and smaller sheets.
- 42 golden dust: one mote in two, its shafts one row in two.
- 35, 38, 39 and 40 mist: one row in two (`tools/surface_fx.py` FOG, FOG_THICK and SHAFT).
- 19b sliding glints: its scales one world row in two (`k_pat`'s `two`). It went 31k -> 18k
  on Gariland, and 83k -> about 48k on the river maps it suits.

**The prices.** `TI_K` is every effect drawn on Gariland today against the board without
MOD_SURF (197,854 cycles). Effects that draw nothing there keep their old price: 9, 19, 55,
56e, 58, 59c, 59e, 65 and 65b. 67 keeps its price too; its spot cells price it. Each
catalogue price was scaled by its effect's new/old `TI_K`.

**Checked against the engine (2026-12-16, piste 8, `make fx-costs-check`).** `check_fx_costs.py`
forces each effect alone in Gariland's shipped battle on ti3ds-pc and profiles it standing (240
emulated frames) and over game frames 9-39 of a camera glide (LEFT held from Ramza's menu: the
camera takes the same position at each game frame whatever the pace, so every run profiles the
same glide). A frame's work leaves out the idle loop and the interrupts (the addresses with the
same cycles, within 2 %, in every still run: ~2.3M a 4-second window, the grayscale driver).
Most water effects matched `TI_K` within 10 %; 12 and the weather and creature effects cost
10-37 % more (67 201k for 149k, 47 82k for 60k): `TI_K` holds the most of three builds'
measures now, never below its old figure (a rare or rhythmic effect, 9, 15, 58, keeps its full
frame). Panning, the plane's slide costs ~95k on that diagonal glide (`SURF_SLIDE_K` 55 -> 95),
and a draw differs from its still frame both ways (55 5k -> 56k, its tiles cut; 47 82k -> 33k,
lightened): the engine charges `surf_pcosts` (`PAN_K`) while the camera moves. Both tables live
past `surf_cold` (`tools/module.py`): `surf_link` copies the kept effects' into `Surf.kc`/`kp`,
and MOD_SURF's heap block went 5,616 -> 5,540 bytes. The catalogue prices follow `TI_K`
(each scaled by its new/old figure, as on 2026-12-12), so the Studio's draw prices with the
measure; with them, the 77k a set might spend (`effects.LIMIT`, the peak's 96.6k less 20 % for
the estimate) would have left 63, 47, 66b and 27 out of nearly every map, and the user lifted
it to the peak's 96k now that the prices are measured: one map loses 12, 13 gain an effect. The noise between builds: 1.6k standing,
4k panning (sd), hence the check's 6k margin panning. A pan frame with a water layer is the
scene's ~345k, the slide's 95k and the draw: 440-570k on Gariland, the open cost (`current/effects.md`).

Cheaper effects let more of them into a map's pool (Gariland: 69). `surface_pick.inc`'s
candidate arrays were 64 long and cut the pool, so the C draw parted from fxpick's. They now
hold the whole catalogue (`sizeof SURF_PICK_W`).

## A draw that installs, and checks on the worst case (2026-12-15)

**What went wrong.** The battle-start draw ignored the RAM: `surf_begin` and the door then
dropped what did not fit, last effects first. Gariland drew 11+58+68b and never installed
68b: 1,394 bytes free, and its part needs 1,314 + 256. The checks measured whatever set the
battle drew. Once the effects went to asm (e1b0fb4), the heaviest draw changed under
`fluidity-check`: three pace targets failed that were not regressions, and the lost part went
unseen.

**Every draw, enumerated** (`campaign/fx_worst.py`, `make fx-worst`, ~7 s, cached): the engine's
`surf_pick` compiled for the PC (`check_fxworst.c`) on each chapter battle's shipped SURF_FX
block, over every weather, scroll and moment option and every seed (5.3 M cases a battle), plus
Design "the map's own". Each distinct set comes with the Settings that make it when a fixed
Design does, its cost and its RAM. Before the rule: about 18 % of Gariland's distinct sets and
10 % of Orbonne's did not install whole; the worst, 29b+55+38+68b, wanted 21.9 KB of a 10 KB
hole.

**The draw keeps to what fits** (user's choice, 2026-12-15). With its RAM model
(`SurfPickRam`), `surface_pick.inc` draws an effect only when the set with it installs whole.
The model counts the Surf block as `surf_begin` makes it (planes, zone table, anchors, the water
tiles in the pose cache's tail when it can lend them), then each part the set needs, once. Part
sizes are read from the banks' headers. Every heap block has its 4-byte header, and the last
leaves 256 bytes. The draw stays random among the sets that fit, fixed Designs included.
- `surf_begin` fills the job with the free block: `HeapMax()` once MOD_SURF's base copy is in,
  before the draw's part is copied (it is given back before the block is made). It also counts
  the water tiles and records whether the cache can lend. The draw's part fills the rest: each
  effect's `surf_needs`, its parts, their sizes. This is cold code, run once per battle.
- `studio/fxpick.py` has the same rule: `ram_model`, `ram_bytes`, `ram_fits`, and `pick(...,
  ram=...)`. `make fxpick-test` holds C = Python under the rule at three heap sizes, and checks
  that every set fits.
- The water tiles come from the battle's own tiles (`map_tiles`, the `ff<p>i` bank), not the
  Studio's wet tiles. Orbonne had 20 in the Studio and none in the battle (its pools are
  water since 2026-12-16); with the Studio's count the model drew a set the engine did not.
- The draw's part is built last (`tools/surface_parts.py`), on the final `surface_parts.h`.
  Built with the first header, its `SURF_FX_SPR` was all zeros: it counted no sprite part, and
  on Finath at 13 units it drew sets the model refused (30+24d+68b for 24d+58+68b).
  `fx-limits-check` reads the free block the engine used (`surf_job.avail`, in
  `surface_layout.json`) and holds the engine's draw to fxpick's with that RAM.
- Measured on ti3ds-pc: at Orbonne (hole 11,528) and Gariland (10,528), the biggest set a fixed
  Design draws (1+47c+65, 11,252 bytes; 30+58+47, 10,210) is kept whole, and every one of the
  13,608 and 6,825 distinct draws fits. The lowest free block in play is 276 and 312 bytes.

**The checks force the worst case.** Each forces its set from RAM (`fx_opt`, the Design bits) and
saves its target under that set. When a catalogue change makes the forced set another one,
`fluidity-check` and `real-check` say the target is STALE (exit 3) and compare no pace measured
on another draw; the same set is compared as usual (2026-12-27). A deliberate change regenerates the target
with `--save-baseline`, the before and after shown in the ti-card.
- `fluidity-check`: Gariland under the costliest set a fixed Design draws.
- `real-check` (`ti3ds_check.py --worst`): Orbonne's AI battle under its costliest set.
- `ram-check` (`ti3ds_ram.py`): each battle under its biggest set in RAM. Every draw must install
  whole in the battle's measured hole, and the forced set must be kept whole. The heap is read
  between two game frames once the layer is in (128 bytes at least); the battle-start draw's
  own frame, its part held with no air, has a floor of its own (> 0, 2026-12-20), and must be
  seen wherever a forced set draws (every Chapter I battle today).

## Never hidden while scrolling, and the remarked effects (2026-12-15)

The user's review of Gariland: an effect that vanishes while the camera scrolls and comes back
after reads as a bug (the moon 17, the leaves 25b); frozen beats hidden. Random effects need
varied places and sparse timing.

- **The water plane slides with the scene** (`surf_slide`, asm): a pan shifts the wet plane by
  the camera's step (per row through `surf_srow`, `rol`/`eor`/`and`) and ORs only the tiles
  that reach the uncovered strips: the rows ~46k a pan frame on Gariland, ~95k with the two
  strips' tiles of a diagonal glide (`SURF_SLIDE_K` 95, `check_fx_costs.py` 2026-12-16), against
  the cut's 73k. `check_surface_fx.c` compares it with a cut in 19,848 steps over the four
  views (steps of every size, chains of small steps).
- **A pan cuts the plane instead when the cut costs less** (`surf_slide`, 2026-12-17): a slid
  row ~550 cycles, a cut ~1,300 a visible tile plus ~6k for the clear, so `Surf.nvis` (the
  tiles the last cut ORed in) against the plane's rows (`wy0..wy1`) picks the cheaper. Gariland's
  canal is 28 water tiles, 18 visible, 1 in a step's strips, over 86 rows: the slide was paying
  ~47k for the rows alone. ti3ds-pc, the diagonal glide (`check_fx_costs.py`, a pan frame over
  the 352k base): 27 160 -> 133k, 3 125 -> 96k, 12 102 -> 73k, 18 93 -> 71k, 29 84 -> 63k. A
  wide sea keeps sliding. `SURF_SLIDE_K` stays 95: it charges whichever runs, at most the old slide.
- **The plane slides only for a draw that reads it** (`Surf.pwet`, `SN_PWET`, 2026-12-17): a pan
  draws the lightened effects (`PAN_LIGHT` with anchors) and the `SN_TILE` ones by their own
  tiles, so a set made only of them left the plane where it was (~63k a pan frame on Gariland)
  and cuts it once the camera stands: one frame without them after a stop or a pause of the
  glide. 27 is lightened too (one drop in three while panning, `PAN_K` 72 -> 50, user's pick on
  side-by-side GIFs: one in two saved nothing, a drop cut by its tiles costs about two drawn on
  the plane). ti3ds-pc, the glide over the 352k base: 27 133 -> 49k, 9 90 -> 28k, 23 89 -> 31k,
  25/25b 77 -> 20k, 27b 86 -> 24k; 3, 12, 17, 18, 29 still slide. `surf_pan_mul`'s one-in-three
  set became a bit mask (the switch's extra case cost 34 bytes): MOD_SURF 9,572 -> 9,622 bytes,
  its heap block 5,678 -> 5,670.
- **A pan draws the first effect whatever the estimate** (`surf_frame`): a pan redraws the
  whole scene, so a skipped effect vanished. The soft gate (a key held, an AI turn) now holds
  only still frames; the effects after the first still wait for their room. ti3ds-pc,
  Gariland's cursor over four pans, effect drawn on pan frames: 15-21 of ~80 before, 73-78
  after (17, 25b, 27b, 23); pan pace 24.5 -> 22.1 fps (moon). The AI's camera glide is a pan
  too: under the costliest set an AI unit thinks 65 frames instead of 60, accepted (user
  2026-12-16, "jamais caché": `check_fluidity.THINK_MAX` 66). The layer's `shown` counts the
  draws (wrapping) for such checks.
- **Random places**: the rain drops (27b), bubbles (23) and leaves (25b) draw their anchor and
  offsets from a hash of their cycle (`surf_mix`), so each fall lands elsewhere; the leaves are
  four slots, one leaf in eight frames idle, no jump back while drifting.
- **The branch (58)**: one at a time, along a channel (a chain of neighbouring anchors down a
  random diagonal axis, the longest of four draws, A to B), then 30 s of nothing
  (`BR_GAP` 840 frames); the first ~2 s after the view. `check_surface_fx.c`: three
  branches in 3,000 frames, gap 841.
- **The crows (68b)** perch on the three highest dry tiles near the top (`effects.perches`).
- **Caustics (5, 5b, 32)** drift along world +X in every view (`surf_drift`: the screen signs
  of that axis, 2:1), no longer the same screen diagonal that turned with the camera.
- **Reeds (55b, 56)**: clumps chosen by a hash of the anchor and the view (no longer one bank
  in `step`, which read as a row); each clump's four frames are a sway cycle in which every
  stem has its own phase (`surface_fx.py REED`), each clump on its own phase.
- **Fog shows its own**: a forced weather's first pick takes the most specific of its effects
  (the fewest weathers allowed): Fog drew the crows (4 weathers, weight 3) over the hollows'
  mist (38, 2) 60 % of the time; now 38 or 35 in every draw (`surface_pick.inc`,
  `fxpick.pick`; `check_surface_fx.c` draws weather 6 too).
- **Narrow water** (HARD `wide`, `effects.wide_water`: at least 4 interior water tiles and a
  sixth of the water): the bottoms and patterns 1, 2, 3, 3b, 3c, 4, 8, 11 and 30 need an
  expanse; every ripped map with water (22, 32, 56, 72, 74, 77, 88) is narrow.
- **The Studio's units stay in front** of the engine's film (`fxprev.overlay`).
- **The draw's part ran over the pose cache (fixed 2026-12-16)**: when its 4,766 bytes plus
  the 256 bytes of air did not fit (Gariland: 14 short, after the pick grew), the door lent it
  the pose cache's tail, but op 8 counts 16-byte units in a byte: 298 wrapped to 42, four
  entries were taken, and the copy ran ~3.9 KB past the cache into `vbuf`'s header and depth
  rows -- an Address Error in `ring_most_hidden` at the first AI Move. A part over 4,080
  bytes never lends now, and the draw's part, given back by op 6 in the same frame, takes no
  air. `scenario_auto` (real-check, ram-check) fails a battle whose frame counter stops for
  5 s: ram-check had passed it as a quiet battle.
- **The draw's part borrows the pose cache (2026-12-21)**: after the critical and the dodge,
  Gariland's draw frame kept 12 bytes for its 4,784-byte part. When the heap cannot take it,
  op 8 bit 7 now lends it whole entries of the cache (up to 31 of 32, tiles lent or not; the
  door rounds to 208-byte entries, `acache` checked); op 6 gives them back in the same frame
  and the evicted poses are decoded again (at most one per unit on screen, 19-45k cycles each,
  once a battle). The heap keeps 4,722 bytes in that frame; ram-check reports such a part
  instead of walking it. Measured on ti3ds-pc: the draw kept at Gariland after New Game,
  after defeat and title, and after Save, defeat and Continue.
- **A water effect needs water tiles**: without them the shore part is never wanted and
  `surf_link` drops the effect, so the draw no longer picks one (`surf_ram_fits`,
  `fxpick.ram_bytes`): Orbonne's Studio record had water, its battle none, and its forced
  set 7+9c+68b kept 9c+68b only.
- **Orbonne's pools are water** (user 2026-12-16: "on veut des effets d'eau pour ce genre de
  cases"): its three depth-four 0x11 pools, never walked, now carry the water byte like
  every still-water surface (`extract.stand_water`, shared by Gariland's, Orbonne's and the
  Studio's tables), their stand raised to the surface (floor + depth - 1, so stand + water
  is where the water shows): 20 water tiles, 10-18 kept per view. Its draw went from 1,794
  draws without water effects to 600 with them (`fx_worst.py` keys its cache on each
  battle's water tiles now: the old key reused the dry draw).

## The sparkle's walk in 68000 (2026-12-16)

The user: "gagner des images sur le fluidity avec effet". Since 5d5e6f5 the fluidity combo is
15+24d+62, and 15 (`fx_sparkle`) took most of the layer's cost in the player part, profiled per
function on ti3ds-pc (datasheet cycles, 255-261 frames):

| fx_sparkle | its cycles | combo: player fps, dropped |
|---|---|---|
| four divisions an anchor, a `surf_plot` call a pixel | 6.9M + 2.1M | 19.8, 18 |
| the remainders carried along the drawing anchors (proved exhaustively: 44M anchors, 0 differ) | 3.1M + 2.1M | 20.6, 18 |
| the walk and the pixels one 68000 loop (`surface_sparks.inc`) | 2.45M | 20.7, 17 |
| not drawn at all (an experiment, not shipped) | 0 | 21.3, 17 |

The pixels stay the same: PC frames of 15, 15b and 18 in the four views are identical before
and after, and `surf-sparks-test` (in `make test`, ~2 s) gives the same planes on the PC and
the TI binary under `ti-cycles` for 300 random walks (every 2 and 5, h wrapping, tile cut, mask
and none). Sans layer the same build makes 22.1. The anchor of the drift guard (7af9610,
22.3) measured another combo (2+9c+28d+65b); even with no sparkle at all this one stays under
it on the ring (9 frames, 8 allowed). So 15 left the draw on every map (user: "vire les
étincelles alors et essayons de ne pas dériver", `effects.DRAW_OFF`; still selectable by hand
in the Studio); 15b, the slow one, and 18 keep the walk. The chimney smoke (52b) followed it,
rated useless (user: "rétrograde l'effet fumée en nul, ne le prend plus dans tes pools").

**Why the combo drifts, whatever its set** (Gariland, the player part, the same day):

| build | costliest draw | player fps | ring frames |
|---|---|---|---|
| 77k, without 15 | 15b+55b+62+65b | 20.8 | 9 |
| a 50k budget (`effects.LIMIT`, tried, not kept) | 28d+56e+62 | 20.6 | 9 |
| 50k, the first effect waiting for its room on pans too (an experiment) | 28d+56e+62 | 21.0 | 10 |
| no layer | -- | 22.1-22.2 | 8-9 |

The layer spends about the same (~6.5M over the part) at 50k as at 77k: it draws what the
frame's estimate leaves it, so a lighter set frees little. Drawing the first effect on every
pan ("jamais caché", 2026-12-15) costs ~0.4 fps; the rest is the layer's own fixed work (the
water tiles' cover made again on a quarter turn: `cover_bytes` +1M). The anchor (2026-12-14)
predates both that rule and the check's costliest draw (3874a60), and the ring and menu
latencies move 1-2 frames between runs of one build. The user kept 77k and accepted the drift
(`--accept-drift`, baseline_history.jsonl): the new target is the anchor.

## Wide water: the cores (2026-12-16)

The user: "un coeur peut tourner dans minimum un 2x2 ... 4x4 on peut monter a deux coeurs ...
6*6 ca peut monter a trois coeurs ... (mais pas 1*9 car cest un canal)". A **core** is an
effect that needs open water: 57, 17, 10f, 12, 28c, 28d, 55, 36, 36b, 24d, 24e, 18
(`effects.CORE`; today 55, 36, 36b, 24d, 24e and, since 2026-12-18, the agitated mirror 29c:
"pas onduler sur les canaux", the rows of the wide tiles only, `fx_core_ripple`). For 17, 10f and 18 only the moon's column and 18's points are the core:
their dark water and offset lines stay on every water tile.

- **Wide tile**: a water tile inside a 2x2 of water. The wide tiles group into stretches
  (4-neighbour). A stretch carries one core from 4 tiles, two from 16, three from 36
  (`effects.CORE_STEPS`). The sun (57) needs a stretch of 9 or more: 2x5 counts, a 1x9
  canal does not.
- **The draw**: a map with no 2x2 drops the core-only effects from its pool
  (`effects.CORE_ONLY`, `core_ok`). The SURF_FX block's pad byte after the entry count
  holds the map's core capacity (`surface_pick.inc` `SP_CORES`). The draw never takes more
  cores than that (`SURF_PICK_CR`, mirrored by `fxpick.pick(cores=)`; `fxpick-test` compares
  both). Today: Gariland 2, map 32 1, map 56 2, map 74 2, map 77 2, map 88 3; the other
  ripped maps have none.
- **The engine**: `surf_wides` marks the wide tiles once, in setup code (cold, no heap).
  With a core in the set, `surf_tiles` makes two passes: wide tiles first, so anchors
  `0..nwide-1` are the wide water's. A core walks those only (`WNC`, `EACH_WC`), so it costs
  fewer anchors. The frog's wake is cut by the tiles under the V (`surf_ct_box`, and
  `surf_plot` tests every tile `surf_ct` names): 0 pixels differ from the plane, against
  23,622 when it was cut by its pad's tile alone.
- **RAM**: the first version tested the 2x2 on every frame's tile pass, which grew MOD_SURF's
  heap copy by 308 bytes. On Gariland the battle-start draw's part (4,908 bytes) then no
  longer fitted beside the base (4,760 left), so the battle drew no effect at all.
  ram-check saw it only as "keeps nothing". With the bits made in setup: heap +92 bytes
  (5,540 -> 5,632), image 9,526 for the zone's 9,648, 4,976 bytes left for the part.
  ram-check now names that case: "the draw's part (N bytes) does not fit what the base
  leaves" (`fx_worst.pick_room`).

## Phases

| | phase | done when |
|---|---|---|
| P1 | data path Studio -> descriptor -> battle, DEBUG override | a battle reads its effect list |
| P2 | masks engine in the battle (PC + TI), RAM only when needed | PC test: masks = Studio's |
| P3 | surface block, frame hook, budget, freeze | an empty effect runs every frame |
| P4 | effects, family by family | each effect's frame = bench pixels, cycles measured |
| P5 | spell lending (not needed: see above) | guard + ram-check pass |
| P6 | checks: PC suite, `ti-cycles` film, guard, real-check, ram-check | all pass |
