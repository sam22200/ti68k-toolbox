# Exterior-only movement reach: native comparison

2026-12-14 (later): **the dots read on the finished screen** (the user on the 3DS, Orbonne,
Ramza's Move). Two things drawn over a dot lost it. The dots are now composed in depth order,
farthest first (`ring_rev`: the map backwards when depth falls with z), because two dots
overlap only in one screen column, where the tiles differ by z: a hidden tile below a terrace
lands exactly on the terrace tile in front, and in map order its inverted dot covered the
visible one (the terrace beside Gafgarion read "hidden"). And the units, drawn after the
scene, covered the dots behind them (no mark at all behind Agrias, or under Gafgarion's
head): the ring pass lists the dots a unit's drawn box (outline, and the diamond above an
enemy) overlaps from behind, those the scenery hides in front of one (the unit's cover keeps
a visible dot in front, not a hidden one: Gariland), and those on the same pixels as a listed
one (`dot_under_units`, from the standing feet `W->feet`: `dov`, at most `DOV_N` 22 of 4
bytes, 20 at most in the eight views). `dots_over_units` draws them again over the units,
farthest first, whole: inverted where the scene has them inverted or where the dot lies
behind a unit with its centre inside the 16 x 26 body box (bit 0 of the listed x: a dot's x
is even). Decided once per pass, so a breathing unit cannot make one blink. A frame draws
each listed dot as a byte pair a row and plane (`dots_blit.inc`: 68000 on the TI, ~1.05k a
dot, the C beside it; `make dots-asm-test` compares them under ti-cycles), counted in the
frame budget once the pass is done (`n += dov_n`); a dot across a screen edge is not drawn
again. `make move-dots-test` reads every dot of the eight views of Orbonne and Gariland (the
code before failed 39 of its checks, these three cases among them).

The heap is the price: the battle's program is unpacked in RAM, and Gariland's heaviest surface
draw (`fluidity-check`'s combo, 2+9c+28d+65b) copies 65b's part (950 bytes) only with 256 bytes
left after it. The first version (~800 bytes of program, 133 of Work) left 1,078 free there
and lost 65b; the asm kernel, the inverted bit in x, `DOV_N` 32 -> 22 and tighter loops gave
back ~180 bytes: 65b is in again with ~290 bytes free after it. The earlier versions read the
screen on every frame: up to 1166 bytes and 504 frames dropped.

2026-12-14: **the dots are drawn whole where the scenery hides them** (the user: behind
the house below Ramza at Gariland, every dot was a few dashes). A dot more than half hidden
(`ring_most_hidden`, the rings' own depth rule counted over its mask) is drawn inverted,
white around black, so it reads as "behind"; Settings' third row (`Hidden tiles: inverted`
/ `Hidden tiles: whole` / `Tiles: over scenery`, save `prefs` 0x40 = `SCENERY_HIDDEN_WHOLE`) can draw them
whole in the normal look instead. Aims and the cursor keep the dashes. A water tile's marker
sits on the water's surface, not on the wading floor (fft.c `marker`): 12 of the canal's 14
dots were "hidden" in the first view by the water drawn over them. Gariland's Move, mostly
hidden dots per view: 7, 18, 19, 20 (`x/reach-behind/final-G-C.png`, inverted | whole).
The test runs in 68000 asm in the chapter build (ring_scene.inc `ring_most_hidden`, checked
against the C by `make ring-asm-test`): 3,367 cycles a dot against the C's 5,912; in C the
player's Move showed its dots 3 frames later and an AI's facing lasted 3 frames longer.

2026-12-06: a third style, **Move: dots**, is the default (QA E1). Each reach tile gets an
8 x 4 white diamond outlined in black at its centre, composed by the rings' own routine
(`ring_into_scene`: the same depth rule and hidden dashes) on four rows instead of the
tile's twelve. Opening Gariland's 45-tile Move (ti-cycles, campaign carrier): full tiles
1,456,336 cycles, contour 1,212,252, dots 925,874. ENTER/RIGHT steps full tiles -> contour
-> dots, LEFT the other way; the save's `prefs` keep the choice between battles (`(style +
1) % 3`, so a save that never chose reads dots). Attack and ability ranges keep their
inverted full tiles. A dedicated routine (one depth test at the centre, eight bytes
written) measured 0.74M but costs ~220 more bytes than the battle program has; the
`AIMING` test became a function to pay for the dots' 82 bytes.

2026-10-23: MODE/CATALOG now opens a three-row chapter settings menu. Move style
retains its behavior; scenery width and highlight cover are separate choices.
See [history/campaign/EDGE_WIDTH.md](history/campaign/EDGE_WIDTH.md) for those controls and native
checks (the width row now exists only in the `FFT_EDGE_WIDTH_REVIEW` build, `config.inc`). The following notes retain the original contour measurements.

2026-10-19. Orbonne and campaign Gariland expose the contour in CATALOG:
unchecked **Move: full tiles** (default), checked **Move: contour**. ENTER/2nd or
left/right toggles it; CATALOG, ESC or SHIFT closes settings. The battle, CT,
RNG and actor animation pause while the menu is open. APPS retains the turn list.
The choice lasts for the current battle, including Move, rotations and AT-list;
a new battle resets to full tiles. Attack and ability ranges keep filled tiles.
No perspective cache or renderer is enabled by this chapter setting.

## Method

Compute four-neighbour membership boundaries from the unchanged movement reach.
Skip cells with no exposed side, then draw only the exposed edges of the other
cells. Unreachable holes and disconnected jump landing regions retain their
boundaries. This is an exterior contour, not a row of filled boundary diamonds.
The selected cursor remains visible; attack/ability ranges retain their existing
complete tiles. Gameplay, occupancy, movement costs and target selection do not
change.

The renderer reuses the existing black/white cursor, including sloped shapes,
depth tests and hidden dashes. `tools/contour_assets.py` partitions that artwork
into four edge-selection masks offline. No new character or scenery art.
World-neighbour bits are rotated/reflected using the source camera convention;
an independent test projects neighbouring world positions to check each edge.

## Results

Same direct Ramza position, four orientations per map, with Move opened on
frame120 after the camera/cache have settled. Each variant executes the actual
68000 binary and a matching PC replay. Native/PC pixels and state match in all
24 views. Original and optimized filled variants have identical pictures;
all three variants have identical tactical state and exact reach-cost bytes.

**MC68000 datasheet CPU time at nominal12MHz**, excluding grayscale, frame waits,
real AMS overhead and packed startup. These are creation-event costs, not FPS.
Means across the four views:

| Map | Original full frame | Optimized full frame | Contour frame | Contour gain vs optimized |
|---|---:|---:|---:|---:|
| Orbonne |114.69ms|105.71ms|86.62ms|18.1%|
| Gariland |134.40ms|123.15ms|87.67ms|28.8%|

| Map | Optimized reach-drawing stage | Contour stage | Stage reduction |
|---|---:|---:|---:|
| Orbonne |78.69ms|59.54ms|24.3%|
| Gariland |98.36ms|62.83ms|36.1%|

The previous grouped-patch optimization therefore also helps Orbonne:6.9–9.4%
on the complete entry frame, depending on camera. The selected contour control saves another18.1% on average there, versus28.8%
on Gariland (including its current setting and archived constants).

Warm rendering is effectively unchanged: the selected controls differ by about
300–600 cycles/update, below0.05ms at12MHz. This does not accelerate every frame by18–29%.
Orbonne has35 reachable cells,28 boundary cells and54 exposed edges. Gariland
has44 reachable cells,30 boundary cells and50 exposed edges. Orbonne's narrow,
fragmented area contains relatively few interior cells to eliminate.

## Native packaging follow-up

The setting adds four aligned State bytes (Orbonne1,086 ->1,090), with Work
unchanged at35,540 after the previous cache optimization. Mask data remains
3,408 bytes. Another1,640 bytes hold existing own render tables and UI strings,
which move out of the nearly-full native executable and are read from archive.
The combined5,048-byte tail plus10-byte footer and one alignment byte are appended
to each chapter's first compressed view. No ninth file slot or new heap block.
Equal numeric tables are deduplicated offline. PC uses the same original tables;
native/PC pixels check their archived equivalents, including menus and turns.

The footer stores a version signature, original stream length, aligned offset
and payload length. The loader accounts for the native six-byte OTH trailer.
Asset preparation is idempotent and precedes compilation; mixing an old header
with a newly generated tail is invalid. Old banks without this footer require
regeneration; they are never used to dereference relocated tables.

The current instrumented contour fixtures are98 bytes smaller than the filled
control on Orbonne and450 smaller on Gariland, because they also relocate those
existing constants. This is not the isolated code size of the checkbox.

The first implementation exceeded both AMS's65,514-byte executable payload
ceiling and TTPack's64,936-byte input limit. Archiving immutable constants fixes
packaging without deleting tactical features. The new bundle remains headless
validated; no new AMS heap/TiEmu lifetime claim.

## Historical prototype memory and readability

- 3,408 bytes of own mask data, plus one alignment byte in these fixtures,
  appended to the already loaded first view bank. No ninth file: the PC runtime
  has eight file-cache slots and Orbonne already uses all eight.
- No additional heap allocation or Work growth over optimized filled rendering;
  one native pointer and slightly larger temporary marker records.
- Instrumented native container growth versus optimized filled:362 bytes Orbonne,
  404 bytes Gariland. These benchmark executables are not a new packed campaign
  or a stock-HW2 launch validation.
- The scenery remains visible inside the area. On a detailed monochrome map,
  the boundary is less conspicuous than white filled tiles, especially where
  terrain occludes it. Keep the full version as the default during review.

## Reproduction and artifacts

```sh
make -C games/fft contour-bench
```

Requires the existing local opening/campaign banks and Git history at
`5cbffb5` (the pre-cache source control; override `--baseline-ref` if needed).
The script compiles native variants sequentially and removes its temporary C
wrappers. It creates private bank fixtures; it does not rewrite production art.
The first compressed view stream ends normally before the appended masks and render tables.
Align that tail to an even address before native word/long reads.

Local outputs in `campaign/x/contour/`:

- `benchmark.json`: all24 CPU/size/count/pixel results.
- `comparison.png`: native160x100 crops, filled versus contour, both maps.
- Per-map/variant/view PC and native PNGs, keys and cycle logs.

The current focused tests pass320 complete-scene/cache comparisons across four
views in both active maps, including styles, holes, changed costs and interrupted
removal. They independently check the neighbour-to-screen edge mapping.
No TiEmu keys were sent and the user's live session was not restarted.

## Location-title correction

The original `MAPTITLE.BIN` Orbonne lettering was present, but title skipping
accepted ENTER on the first update. The old presentation replay also pressed
ENTER at frame0, omitting the title entirely. The title now finishes its sweep
and holds until update110 before accepting a skip; automatic continuation stays
at update150. This protects against a launch key carried into the game.

`make -C games/fft/opening check` now includes launch-key and complete-title
native/PC checkpoints (16 total). A launch press produces the same title pixels
as no input. For a standalone PC presentation GIF, not a speed benchmark:

```sh
tools/pyenv/bin/python games/fft/opening/review.py --title-only
```

Output: `opening/x/review/orbonne-title.gif` (50 sampled frames).
