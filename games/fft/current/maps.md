# Maps: the current state

Battle-map rendering and cameras: views and their archive format, F1/F5 turns, the reach
display, units drawn on the map, per-map width and layer profile, and the camera
experiments kept outside the campaign. Extraction of a new map (C2 look, crop, depth
budget, props, water) is owned by the `fft-map-extraction` skill
(`.claude/skills/fft-map-extraction/SKILL.md`, `references/c2-pipeline.md`); the map
Studio by the `fft-studio` skill. Code is the final truth for every constant below.

## What ships

The campaign battle (`campaign/battle.c`, `native_battle.c`, `opening/opening.c`) is
built with `FFT_BATTLE` + `FFT_SOURCE_CAMERA`. `fft.h` then defines `FFT_CHAPTER`,
`FFT_TURN_LOWPOLY_NATIVE`, `FFT_REACH_CONTOUR`, `FFT_VIEW_SPLIT`, `FFT_WATER_BANK`,
`FFT_TABLES_ARCHIVED`; `fft.c` adds `FFT_ARCHIVE_COLOURS`, `FFT_BANDED_VIEWS`
(`FFT_BAND_LZSA1`, `BAND_SHIFT 5`), `FFT_SHARED_ROTATION_WORK`
and `FFT_ROT_IN_BG`. `FFT_EXPLORATION` (perspective) is a compile error in chapter
packages: **no perspective, fixed inspection, cinematic camera or textured turn ships.**

- **Shipped maps:** Gariland (MAP022, `campaign/data/ffgv*`) and Orbonne (MAP056,
  `opening/data/ffov*`) (`manifest/maps/progress.json`). Other maps go through the
  extraction skill and the Studio. A map may ship only some of its views (Studio decision,
  e.g. Fovoham keeps views 2 and 3): `views[rot]` is null and the camera never turns to it
  (`make -C campaign kept-views-test`).
- **One view in RAM.** The current orientation is decoded; a turn decodes the destination.
  Four cached views were measured and rejected: they exceed RAM and do not speed up a warm
  frame ([../scenery/README.md](../scenery/README.md), verdict "one complete orientation").
- **Look:** C2, baked offline (1px height/material edges, white prop silhouettes); no
  runtime contour pass; 1px only (the 2px width test was dropped 2026-10-24). Covered
  body interiors are drawn opaque white inside the unit's black/white contour; covered
  shadows stay transparent (`fft.c`, `make iso-silhouette-check`).

### View format and limits (`view_format.h`, `core_limits.h`)

| Tag | Content |
|---|---|
| R4 / R5 | raw colour planes, 320 px / 40-byte rows or 352 px / 44-byte rows; mask; ZX0 ragged depth |
| R6 / R7 | banded colours, ZX0, narrow / wide |
| RC / RD | banded colours **and** depth, LZSA1, stored by columns, narrow / wide (the shipping engine reads only these) |
| RA / RB | the same by rows, until 2026-12-23; converted |

- A band = 32 rows (light and dark planes together), independent stream; band index after
  the R4 header. One buffer of `2*32*SC_BYTES_MAX` = 2,816 bytes. The engine rejects a
  view of the other codec/width. `tools/band_views.py` (the layout) converts idempotently
  (`view_split.py`, `make packed`); the generated banks stay out of git.
- By columns since 2026-12-23 (`view_columns.inc` turns the bytes back; `make -C campaign
  view-columns-test`): the 34 views of nine maps 390,770 -> 291,710 bytes, the chapter 1 package
  581,189 -> 482,125, no pixel changed. A view loads in ~1.6 M cycles against ~1.35 M (+0.02 s);
  steady frames do not move ([campaign/CORE_REACH_ARCHIVE.md](../campaign/CORE_REACH_ARCHIVE.md)).
- Measured 2026-12-01: banding saved 69,750 bytes (Gariland four views 89,713 -> 54,405,
  Orbonne 86,478 -> 52,036). LZSA1 costs half of ZX0's cycles for 597 more bytes a map;
  LZSA1 depth (2026-12-04) made a rotation's depth decode x1.43 faster for +6.3 KB on
  chapter 1. A raw 16,160-byte colour transfer: 97,244 cycles vs 914,868 for ZX0 (2026-11-12).
- Limits: `FFT_CORE_SCENE_MAX` 16,544 (320x202 or 352x188, never 352x202); depth
  `FFT_CORE_DEPTH_MAX` 18,520 (MAP067 fits exactly); 256 tiles, axis 18, 2 layers, 13 units.
  All four views of a map share stride and height. A bigger view is refused at packaging and load.
- Scene sizes: Orbonne 320x192 (15,360 colour bytes), Gariland 320x202 (16,160, navigation
  3,000), Zeklaus 352x188 (16,544, navigation 3,600). The scene/Work block follows the
  active map at cold entry (RESOURCES op 10): the old block is freed first, failure clears
  the slot and keeps depth/actors for a retry; no allocation in a frame.
- The contour masks (3,408 bytes) and archived render tables/strings (1,640) ride the
  first view's tail, shipped once in `ffcu` ([../campaign/CORE_RESOURCES.md](../campaign/CORE_RESOURCES.md)).

### Coordinates and handedness

`FFT_SOURCE_CAMERA` mirrors the projection (`scene_x = SC_W - (u - v + view_h) * HW`,
corner heights, facing sprites `^2`, reach edge bits reflected); this is the convention of
the original's camera. PS1 X stays world X and PS1 Y becomes world Z, mesh centres
`(28x+14, 28z+14)`, no reflection or transposition in unit placement (checked against the
original's live RAM, Gariland's eleven units). Unit facing comes from the logical byte at
unit+0x49, not the transient scene angle (fixed for Ramza at Orbonne). The root tech demo
(`make pc ti` in `games/fft`, `fft()`) and the camera research builds keep the old projection
and are historical controls: they never supply assets or defaults to the campaign.

### F1/F5 turns

- Native 160x100 low poly (`FFT_TURN_LOWPOLY_NATIVE`): three intermediate angles (22.5, 45,
  67.5 degrees, `TURN_FRAMES 3`) drawn from the tactical height grid (tile tops and sides in
  mean material shades, painter order), then the destination view. Units have no scenery
  cover during the motion. Live 1px height contours on the turn frames
  ([../TURN_EDGES.md](../TURN_EDGES.md)).
- The shades (`Tile.look`) are each side's mean grey over the four views of the shipped
  look: `trial.greys`, for a Studio-shipped map and, through `record_views.py MAP --tiles`,
  for Orbonne (ffoi) and Gariland (ffgi), whose views come from their records. Before
  2026-12-19 those two kept the shades of the extraction preceding their records: Orbonne's
  turn showed no white top at all (now 36 of 140, the footbridge among them).
- Scratch lives in `W->bg` (3,668 of its 4,000 bytes, with each tile's four neighbours and
  its wall faces found once a turn, `turn_neighbours`); the kept screen copy is rebuilt once
  the view stands. Byte sort keys/buckets (256 nodes wrap correctly).
- Turn frame cost (2026-12-18, `check_qa_turns` under ti-cycles, 24 frames): Orbonne mean
  3.51M -> 2.17M, peak 4.72M -> 3.07M; Gariland 3.60M -> 2.20M. Each top and wall is one asm
  call (`turn_quad`, as mode7's `TriSpans`): the top vertex, a y-monotone test (else
  `fill_poly`'s spans), both edges stepped in registers and each row filled in the same loop,
  one `or.w`/`and.w` per end word in four copies of the row loop (the shades are solid); the
  same x per row as `fill_poly`, so the same pixels. The faces drawn come from the turn's wall
  masks and the frame's facing mask; the lips are an asm Bresenham with a `ror.b` mask. A
  tile is culled below the screen from its own highest corner (`MAXH` hid Orbonne's tall
  walls on the bottom row). Orbonne now: fills 1.1M (~400 cycles a row), units 300k (the
  board's own blits), lips 236k, per-tile C ~210k, neighbours and walls 117k on a turn's
  first frame. The module banks were rebalanced for it (`placement.py banks --apply`:
  MOD_SCREENS/MOD_NUMBERS and MOD_ACTION/MOD_NATURE swapped).
- Keys: [F1] (the 3DS's L) turns +1, [F5] (R) -1, swapped on the user's word (2026-12-17).
- **Dynamic camera** (Settings "Camera: dynamic", the default; 3DS report LDA_04): as the
  original's `battle_camera_rotate_when_unit_tile_not_visible`, a player's turn opening and
  a player's action starting turn a quarter when the unit (the action: its actor or target)
  is more than half hidden, to the view hiding it least (`cam_want`, `ai_camera.inc`, from
  the same `view_hides` as the AI's camera); the action waits for the turn and the view
  stays turned. An AI turn that only walks (3DS report 33ec1740, its chemist left hidden)
  turns before the walk to the view hiding the unit least on the tile it walks to
  (`ai_camera`, in MOD_AI_SETUP: no resident byte), "dynamic" only; a plan that acts after its walk
  still turns after it. Every action is framed, even with both units on screen. "Camera: still"
  (`SCENERY_CAM_STILL`, saved as `SAVE_PREF_CAM_STILL`) keeps the former camera: no turn
  for the player, no framing while both are seen. Resident cost 30 bytes
  (`make -C campaign cam-dynamic-test`).
- **Move camera** (part of "Camera: dynamic"; 3DS report 6e0c6cf3, 2026-12-20): the player's
  own Move, once its reach stands, turns to the view showing the most of its markers, when
  that view shows at least `MOVE_GAIN` (2) more than the current one; ties keep a quarter
  turn before a half one, and the view stays turned; a view the player turned by hand
  ([F1] / [F5]) is theirs until the next turn, Move leaves it (`st.cam_hand`, 3DS report
  3a0d79f3) (`ai_camera.inc` `move_step`,
  MOD_AI_SETUP's op 7; the resident keeps a flag and the call). Counted from the map
  descriptor's `MOVE_SEEN` table: a nibble a tile, bit q set when view q shows the tile's Move
  dot by the rings' own rule (`ring_most_hidden`), which the engine computes at extraction
  on each shipped view's depth (`campaign/water_dump.c` -> `seen.bin`, read by
  `tools/chapter_desc.py` and `studio/trial.py`; Orbonne 70 bytes, Gariland 75); a map
  without one keeps still. Rejected: the map's corner heights alone (they miss the props, and
  at Orbonne's first Move picked the tower's view, 19 markers seen against 26 where the
  camera stood), and the depth decoded at run time (2.5-3.1 M cycles a view, ti3ds-pc). The
  Camera row cycles "dynamic" -> "actions only" (`CAM_NO_MOVE`, st.dbg's top bit, saved as
  guest_raw's `SAVE_RAW_NO_MOVE`: prefs is full) -> "still". `make -C campaign
  move-cam-test`: on Orbonne and Gariland, every tile's bit in every view equals the rings'
  rule on the view the game composes; from every free tile and starting view the pick is the
  best in one call, vbuf untouched; the game turns, "actions only" and "still" keep the view.
  Cost (ti3ds-pc, datasheet, Orbonne, 2026-12-20): the frame that opens Move is unchanged
  (2.8 M); move_step starts the turn itself (st.turn, not st.want), so a half turn is ONE
  animated pass (st.turn 2, three frames, one view decoded: 4.2 / 3.0 / 2.4 M) where two
  quarter turns cost twice an [F1] quarter (4.8 / 2.1 / 2.7 M each). An [F1] turn's first
  frame: the turn animation (MOD_TURN) 2.4 M, the new view's LZSA1 decode 1.2 M, its depth
  0.2 M; the next two are the animation alone. `move-cam-test` checks the half turn's single
  pass and its frames against an [F1] quarter turn; `move-turn-check` (in the guard, ~1 min,
  ti3ds-pc) holds the Move turn and a half turn to an [F1] quarter turn's animation frames
  and cycles + 10 % (F1 9.56 M, Move 9.70 M, half 9.56 M). `fluidity-check`
  plays its scenario with "Camera: actions only" (its target measures the same player's part
  as before; Gariland's Move would turn a half turn there).
- Presentation: the battle builds with `RT_GRAY_COPY_PRESENT` (finished planes copied to fixed
  addresses): with flipped buffers TiEmu showed the turn frames in order 2, 1, 3.
- Gariland tech-demo camera review, 2026-10-17 (Gariland, Ramza, eight turns): 1.083 s CPU
  mean (1.048-1.113), TiEmu 1.273-1.355 s; with live contours 1.209 s CPU (+125 ms,
  +11.55 %, +552 bytes of code, no RAM). Campaign: a rotation frame 5,676,802 cycles
  banded (2026-12-01, before LZSA1 depth); Zeklaus cold turn 4.31M (2026-11-23).
- Checks: `make -C campaign rotation-check rotation-covers-test`, `make turn-direction-check`
  (42,240 projected corners, signed sweep per key).

### Reach display (Move and ranges)

Reference: [../REACH_CONTOUR.md](../REACH_CONTOUR.md) (styles, dots, hidden tiles) and
[../campaign/CORE_REACH_ARCHIVE.md](../campaign/CORE_REACH_ARCHIVE.md) (ring pass, spread).

- Move styles: **dots** (default; 8x4 outlined diamond), full tiles, contour; saved in the
  save's `prefs`. Attack/ability ranges keep inverted full tiles. A dot more than half
  hidden is drawn inverted (or whole / over scenery: Settings row, `SCENERY_HIDDEN_WHOLE`).
  Dots are composed farthest first; the dots a unit's box overlaps are listed (`dov`,
  `DOV_N` 22) and redrawn over the units (`dots_blit.inc` asm, ~1.05k a dot).
- The ring pass never reads the view: occluded pixels are masked out of the write (the scene
  already holds the view's colours). `ring_most_hidden` is asm: 3,367 cycles a dot vs 5,912 in C.
- Composition is spread off screen (`W->ring_i`, `RING_MIN` 4, `RING_K` 25k) and revealed at
  once when `bg_patch` copies the union (`PATCH_K` 150k, own frame if needed); spreading only
  while `bg_usable()`. The player's Move spread itself is sliced (`REACH_START_K` 60,
  ~2,580 cycles a tile; readers force completion on input). Cost-only changes keep the
  composed rings (`ring_bits`, `ring_style`).
- Rule (GAME_DESIGN, user's decision 2026-12-15): opening a range may take a few frames;
  the reach appears at once, never more than six frames after the key.
- Measured: reach opening worst frame 2,479,248 -> **336,300** cycles (2026-12-02, Gariland
  scenario 61, no frame over 360k); opening Gariland's 45-tile Move: full tiles 1,456,336,
  contour 1,212,252, dots 925,874 cycles (2026-12-06).
- Checks: `make rings-test rings-variant-test ring-asm-test dots-asm-test`,
  `make -C campaign archive-reach-check move-dots-test`, `tools/profile_reach.py`.

### Units drawn on the map

Reference: [../campaign/RENDER_OPTIMIZATION.md](../campaign/RENDER_OPTIMIZATION.md).
Humans keep up to 25 pre-shifted composed rows in `Cover.bc` (hit 2,539 cycles, miss
~8,300 to recompose); a hit skips the pose lookup (`UNIT_BLIT_FRESH`). Monster bodies keep
8 pre-shifted slots (`MB_SHIFT_N`). Decoded-frame LRU `AC_N` 32, `ACTOR_BUDGET` 1 decode a
frame, charged `ACTOR_MISS_K` 19k plain / +`ACTOR_FLIP_K` 26k mirrored. Pose rings (asm
`actor_animate`, `POSE_RING` 40 px): the action's units every frame, near ring every 2nd,
screen every 4th, cropped every 16th; on odd frames one unit of rings 1-3 in turn is looked
at and composed, so an idle unit on screen takes a new pose within ~2 s (`pose-fair-test`). Blades: three phase slots
([../BLADE_CACHE.md](../BLADE_CACHE.md)).

### The scene's 68000 kernels, and the resident's RAM window (measured, 2026-12-19)

The asm study of the shipped build (`ti3ds-pc`, datasheet cycles, every function per
60 Hz window) ranked five C paths; four moved to `scene_asm.inc` kernels, each with
its C reference and a case in `test_scene_asm.c` (`make scene-asm-test`: 0 diffs).
Cycles a call, C against 68000, on the test's random cases:

| kernel | where | C | asm |
|---|---|---:|---:|
| `cover_row` | `cover`, `cover_bytes` (a unit's 26 cover rows) | 406 | 242 |
| `depth_xor` | `depth_rows` (a view's masks after its decode) | 1,137 | 560 |
| `shade_longs` | `bn_shade` (MOD_ORDER's banners) | 526 | 340 |
| `mask_words` | `bn_draw` (MOD_ORDER's banners) | 844 | 692 |
| `blit_rows` | `unit_blit_covered`'s cache hit (a unit, ~14 rows) | 2,843 | 2,312 |

In the battle: `cover` 21.3k -> 15.0k a call, a view's decode -111k, and the turn
frames -90k: with no cover, no flash and no plain outline, the record's own planes
are what the row loop rebuilt, so `draw_unit_covered` hands them to the sprite as
they stand -- the TI only, the PC's records being big-endian bytes.

**The resident is the heap.** Every resident byte is a byte of the battle's heap, and
`ram-check` forces the biggest effect draw that fits it (`fx_worst.py`): at Gariland
the same draw holds for a hole of 10,704 to 10,738 bytes only. The first version
cached the flashing units too (the start banner's pulsing enemies, ~78k a banner
frame): +418 bytes, and Gariland's draw no longer fitted at all ("the battle draws
no effect"). Without it, with `unit_rows` (one compositor for the wading and the
uncached units) and `blit_rows` in place of the unrolled C rows, the resident is
116 bytes smaller than before -- a bigger draw, so a baseline to record again.
Measure a change's resident before its cycles: `resident_report.py link` on the
`fftbat` link line takes 3 s.

Three smaller paths of a scrolling frame followed. `surf_clear_rows` (the water
layer's cleared rows) is one `movem.l` of five zero registers a row: 9,360 -> 3,300
cycles a call, ~10k a pan frame at Orbonne's moat before. `unit_at_cell` (asked by
every Move dot) and `unit_picto` (five status bytes per unit drawn) walk a pointer
instead of indexing `st.unit[i]`, whose multiply by `sizeof(Unit)` cost ~70 cycles
each time: ~5.8k a scrolling frame for the dots. An
asm `arc_trace` (4,337 cycles a call against C's 4,202) was tried and left in C. The
cursor's tile is in asm since 2026-12-27 (`tile_blit.inc`, for the resident's bytes).

**Spending RAM on the scroll.** Copying the view in one pass (both loop variants
kept) saves ~12k on the frames that keep the view, for ~150 resident bytes; caching
the flashing units' rows saves ~78k a banner frame, for 316. Neither is in: each
byte comes out of the hole above, and the 316 risk Gariland's draw.

### Per-map layer profile

`surface_flags` / `surface_profile` skip absent upper-layer rules per map (no map IDs in the
runtime). Census of 109 maps: 77 have no upper stop cell, 66 no unblocked upper movement, 64
no positive-height upper ray span ([../campaign/CORE_MAP_PROFILE.md](../campaign/CORE_MAP_PROFILE.md),
`make -C campaign core-profile-check`).

## Budgets and other measured numbers

| What | Value |
|---|---|
| Ordinary frame budget | 360,000 cycles (combat-effect frames excepted, see COMBAT_FX) |
| Ordinary peak, banded views (manual replay, 2026-12-01) | 325,270 |
| Gariland 13 units, board / rotation ordinary frames (2026-11-26) | mean 228,209 / 254,811, peak 286,044 / 338,332 |
| Zeklaus 13 units (borrowed roster), board / rotation peak (2026-11-23) | 339,962 / 356,832; cold load/turn 2.17M / 4.31M |
| Initial load of a view, banded (2026-12-01) | 2,079,060 |
| Orbonne scroll over the army (ti3ds-pc, 2026-12-15) | 31.1 fps, 233.6k work a frame |

Zeklaus (MAP076, not shipped; diagnostic): 10x18, 180 nodes, 176 stoppable, max corner
height 5, 716 triangles, mesh 336 px wide (hence R5), full-width depths
16,880/17,280/17,088/17,056; 13 units left 436 free / 430 contiguous bytes (ABI99).

## Settings rows that touch the map (`config.inc`)

MODE or CATALOG opens Settings outside actions/turns/banners: Move style, hidden tiles
(inverted / whole / over scenery), status icons, effects decoded/plain, F2/F4 cycle, the
camera (dynamic / still), and the four surface-effect rows (weather, design, scroll, moment). Battle, CT, RNG pause.
`FFT_EDGE_WIDTH_REVIEW` (1px/2px row) and `FFT_CONFIG` (close/wide, textured/filled mesh)
exist only in review builds.

## Open problems and next

- Maps beyond Gariland/Orbonne: extraction, depth arbitration and Studio review per map
  (`fft-map-extraction`, `fft-studio`); Sweegy/Fovoham depth adaptation.
- Remaining over-budget frames on the reach scenario: f130 (ring drop re-decoding bands,
  needs RAM) and f45 (cursor move, unit recomposition).
- Battle program at its size wall ([../campaign/RESIDENT_BUDGET.md](../campaign/RESIDENT_BUDGET.md));
  RAM ([../campaign/CORE_RAM_MARGIN.md](../history/campaign/CORE_RAM_MARGIN.md),
  [../campaign/INSTALLED_RAM_ABI99.md](../history/campaign/INSTALLED_RAM_ABI99.md)).

## Camera experiments outside the campaign (Gariland tech demo)

Entry point: `experiments/fft-perspective/` (`make -C experiments/fft-perspective check`).
Sources stay in `games/fft` (`perspective.inc`, `fixed.inc`, `cinema.inc`, `prefetch.inc`,
`turn_texture.inc`, `ultra_transition.inc`, `texture_preview.inc`). Decisions: direct
close/wide inspection only (2026-10-16), no perspective travel or attack shots
(`FFT_CAMERA_MOTION` reproduces them), textured turns and their banks retired, free
tactical play in perspective rejected and removed, perspective out of the campaign (2026-10-23).

| Experiment | Key measurements still true for its build |
|---|---|
| Fixed close/wide inspection (`make fixed`, `make camera-config` -> `fftcfg`) | TiEmu warm 32.0 / 28.4 / 28.5 / 32.0 FPS (close front/back, wide front/back), first frame 1.7-4.4 s; warm 200,579-273,424 cycles; textured load +36,268 cycles |
| Idle preparation (`prefetch.inc`) | TiEmu close cold 1,804 / prepared 453 ms, wide 1,871 / 207 ms; cache 20,284 B in 4 blocks (largest 13,600) |
| Perspective cost to integrate | data 20,487 B (`fftmesh` 16,585 + `fftlook` 3,902), +15,672 B code, scratch 52,320 B vs 30,720 in a chapter; full tactical+camera exceeds one variable (67,708-79,380 vs 65,514) |
| Gariland mesh | 479 vertices, 866 triangles, 75 planes, 6 building components, 451 creases, 76 water triangles |
| Perspective travel (rejected) | TiEmu ISO->close 28.4 s, cinematics 36.3 / 36.8 s; 46-face proxy (`fftlod` 1,670 B) 3.8-5.1 s, cinematics 8.5 / 7.4 s |
| Textured F1/F5 (retired) | TiEmu mean 3.412 s (initial), 2.379 s (merged 80x50), 1.896 s (80x25), 2.773 s (40x100); banks atlas 131,072 + UV 6,936 + `fftsurf` 31,270 B |
| Tech-demo camera review storage | active data 399,328 -> 158,468 B; `ffti` 16,284, `fftw` 22,992; bounded Work 22,762 B |
| ISO contrast + contours (`[8]` in the demo) | four packed views 38,869 / 39,108 / 41,505 B (original / contrast / contours), ~2.19M cycles a view decode |
| 2px width as a mask (review fixture) | 6,140 B for Gariland's four views vs 45,576 for second banks |

## Rules carried from these experiments

- Label every GIF: PC preview, datasheet-paced estimate, or actual TiEmu capture. A playback
  cadence is never a measured FPS; matching PC/TI checksums prove equivalence, not speed.
- Before promising an animated interaction, build its native path and measure one cold frame
  plus consecutive moving frames under `ti-cycles`; report cold and warm costs separately.
- A moving camera invalidates depth, masks and pose caches: count that, not the warm frame.
- AMS: total free memory and the largest block both matter (33.5 KB failed with 33,806
  free and HeapMax 10,418); split allocations, compact before locking.

## History

Live docs of the domain are linked inline above.

- Perspective and fixed inspection: [../history/PERSPECTIVE.md](../history/PERSPECTIVE.md), [../history/FIXED_SHOULDER.md](../history/FIXED_SHOULDER.md), [../history/PERSPECTIVE_WATER.md](../history/PERSPECTIVE_WATER.md), [../history/PERSPECTIVE_CAMERA.md](../history/PERSPECTIVE_CAMERA.md), [../history/PERSPECTIVE_DASHED.md](../history/PERSPECTIVE_DASHED.md), [../history/PERSPECTIVE_REVIEW.md](../history/PERSPECTIVE_REVIEW.md).
- Perspective PC reviews: [../history/PERSPECTIVE_SPRITES.md](../history/PERSPECTIVE_SPRITES.md), [../history/PERSPECTIVE_TEXTURES.md](../history/PERSPECTIVE_TEXTURES.md), [../history/PERSPECTIVE_MOTION.md](../history/PERSPECTIVE_MOTION.md).
- Perspective timing: [../history/SCENERY_FPS.md](../history/SCENERY_FPS.md), [../history/PREFETCH.md](../history/PREFETCH.md), [../history/CONFIGURATION.md](../history/CONFIGURATION.md).
- Camera motion, cuts and attack shots: [../history/ATTACK_CAMERA.md](../history/ATTACK_CAMERA.md), [../history/CAMERA_AUDIT.md](../history/CAMERA_AUDIT.md), [../history/CAMERA_CUTS.md](../history/CAMERA_CUTS.md), [../history/TIEMU_CAMERA_DEMO.md](../history/TIEMU_CAMERA_DEMO.md), [../history/ULTRA_TRANSITION.md](../history/ULTRA_TRANSITION.md), [../history/WIDE_PLAY.md](../history/WIDE_PLAY.md).
- Turns: [../history/ROTATION_LOWPOLY.md](../history/ROTATION_LOWPOLY.md), [../history/ROTATION_TEXTURES.md](../history/ROTATION_TEXTURES.md), [../history/NATIVE_TEXTURED_TURNS.md](../history/NATIVE_TEXTURED_TURNS.md), [../history/SURFACE_TURNS.md](../history/SURFACE_TURNS.md), [../history/HORIZONTAL_TURNS.md](../history/HORIZONTAL_TURNS.md), [../history/TURN_COMPARISON.md](../history/TURN_COMPARISON.md).
- Scenery style and storage: [../history/ISOMETRIC_STYLE.md](../history/ISOMETRIC_STYLE.md), [../history/STORAGE_AUDIT.md](../history/STORAGE_AUDIT.md), [../history/STORAGE_CLEANUP.md](../history/STORAGE_CLEANUP.md), [../history/campaign/EDGE_WIDTH.md](../history/campaign/EDGE_WIDTH.md), [../history/campaign/UI_SIZE_STUDY.md](../history/campaign/UI_SIZE_STUDY.md).
- Reach and map costs: [../history/REACH_CACHE.md](../history/REACH_CACHE.md), [../history/MAP_COSTS.md](../history/MAP_COSTS.md).
- Wide maps: [../history/campaign/WIDE_SCENES.md](../history/campaign/WIDE_SCENES.md), [../history/campaign/ZEKLAUS_REVIEW.md](../history/campaign/ZEKLAUS_REVIEW.md).
