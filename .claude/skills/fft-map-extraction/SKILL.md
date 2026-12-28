---
name: fft-map-extraction
description: Extract and adapt Final Fantasy Tactics PS1 battle maps to the TI project's four-grey scenery, using the approved C2 material and prop contours. Use for new arena views, map framing, source-color references and chapter map banks, and for a map too tall for the engine (a roof or heights cut from a view, a unit floating on white); combat rules and campaign scripting are separate work.
---

# FFT map extraction

The user approved **C2** on2026-11-23: light readable terrain, retained source
textures,1px geometric height/material boundaries and thin white silhouettes
around protruding props such as cacti. This is the default graphical direction
for subsequent FFT map extractions. Preserve this approval instead of reopening
the A..E style choice. Its palette IDs and numeric thresholds are map-specific.

**Before extracting a map, `fft-scenes owned map:N`**: a battle already fought there lends its banks (a second battle costs its
descriptor alone, ~6 KB), and the scenes on that map will show these views: never the same picture twice.

The banks are stored **by columns** (RC / RD, a quarter smaller, same pixels): how and why, in
[fft-scenes' column storage page](../fft-scenes/references/column-storage.md).

The rules common to maps, scenes and people: [fft-visual-design](../fft-visual-design/SKILL.md).

Read [the C2 recipe and integration gates](references/c2-pipeline.md) when
extracting or adapting a map. Its depth-budget section decides whether a map fits
`FFT_CORE_DEPTH_MAX` at all, sorts an overrunning map into cosmetic or structural,
and gives the arbitration order: drop the **fewest** props that clear the cap,
shrink them instead to keep them all, shorten the scene last. A half-removed prop
saves nothing, and a prop standing inside the silhouette saves nothing either.
`depth_budget.py` does the sorting, from FFT's crossed-but-not-stopped-on tile
flag — but **that flag alone is not decoration**, it means "you cannot stop here"
and a wall carries it too, so a prop must also rise above the ground and be
free-standing rather than part of the room's edge-hugging enclosure.

Three rules follow from maps already reviewed, and breaking them has already cost
a rework:

- **Review the removal on the picture before trusting the arithmetic.** The first
  automatic pass demolished the Chapel of Orbonne. `cosmetic_prop_review.py`
  renders source / tinted / result side by side in the source's own colours,
  `--minimal` the version that drops only what is needed, `--shrink S` the one
  that keeps every prop smaller.
- **Know whether the map is fought on.** `battle_maps.py` answers it from the disc
  by joining the compendium's ENTD ids to `ATTACK.OUT`. On a battle map the
  tactical camera must see every unit, so a wall is itself a candidate; on a scene
  map the framing is the author's. Its positive list is sound, its negative one is
  not — the compendium is incomplete.
- **Approved drops are data, not edits.** `extract.PROPS_DROPPED` holds them per
  map and `extract.views()` applies them; a tile carrying no prop raises.
- **The untextured underside is a depth remedy, not a style.** Dropping the skirt
  under a map's terrain is what brings most structural maps under the cap, but a
  map that fits with it keeps it: without the skirt the terrain floats and its
  lower edge dissolves into the white background. `underside_census.py` measures
  every map both ways on its shipping window and `extract.KEEP_UNDERSIDE` is the
  verdict. It is nearly free in archive bytes -- R4 colour planes are raw and a
  fixed row count, so only the ZX0 depth grows (4,077 bytes over nine Chapter I
  maps) -- and the grey percentiles never move, being measured on the full
  geometry. Re-run the census after changing a map's crop, its props or the cap.
  A map drawn without it gets a 2-pixel black rim around its terrain instead
  (`extract.RIM_NO_UNDERSIDE`, user 2026-12-09): `views()` draws it on the
  background, around the terrain alone (`ground_polygons`: props get none), so it
  costs no depth byte and no terrain pixel; the Studio's look draws the same one.
- **The canvas is the whole map** (`extract.frame`, 2026-12-09). fft.h placed every
  view with Gariland's SC_OY (MAXH 10), so 39 combat maps lost their top (up to 74
  rows: high ground) and the low wide ones their front (Mandalia 26 rows). `views()`
  now frames each map on its bounds, the underside included: OY grows by what the
  top needs (the chapter's sc_top goes negative by as much: `s16`, only `scene_y`
  reads it) and SC_H by the bottom. Gariland and Orbonne keep their canvas
  (`FRAME_SHIPPED`: their banks are byte-identical). `MAP_CROP` offsets are on the
  new canvas: the old windows were converted to keep the same pixels.

- **Animated meshes are not in the primary mesh** (header 0x90..0xAC: maps 2, 6, 36, 38, 40, 41, 47, 53, 55, 73, 83, 103):
  a windmill's sails, a mill's gears were simply missing. `extract.STILL_PARTS` names the maps that draw theirs, stopped
  at their first keyframe (`still_parts`); `look._still` paints them over the finished look, so no grey of the map moves:
  sails white with black beams (user 2026-12-28), gears in their own greys, one line around. No cycle at run time; they
  vanish during the low-poly turn (tiles only). Look at the original's picture for a missing moving part at every rip.

Water is its own pass: [still water and falls](references/water-and-falls.md)
says how to find them (the terrain does not mark side-face falls; the disc's
palette animations at mesh 0x6C separate still water from falls), when to ask the
user to circle them in red, how that verdict is kept as data, and the approved
looks (C ropes on falls, the shipped slow glints on still water).

Weather and every other ambient effect already coded (the shipped rain, picked as E2: 24
black drops in asm over the units; glints; ropes; the free flash of the combat layer) and
what the original does for rain, storm, snow and night: [weather.md](references/weather.md).
Read it before drawing any of them: reuse, do not redo.

Current scripts live in `games/fft/tools/`;
resource ownership rules are `games/fft/campaign/CORE_RESOURCES.md`.

## Extract and adapt

- Reuse the existing disc/GNS/mesh decoder, archived physical sprites and
  projection helpers. Extract only the requested map; use the existing chapter
  census for selection rather than rerunning every map.
- Retain source geometry, per-pixel coverage/depth and source camera handedness
  together. Keep full views before deciding any crop. **A map too tall for the engine** (heights
  that do not fit): the missing roof, its squares and the camera, [tall-maps.md](references/tall-maps.md). Check every stoppable
  tile center, full actor extents and marker extents in all four orientations.
  A matching PC/TI checksum cannot detect a mirror or crop error shared by both.
- Start from unquantized source luminance and explicit opacity, then quantize
  to four greys. C2 favors light sand/readable ground. Tune different materials
  using their original palette/UV/terrain identity, not noisy quantized edges.
- Draw height edges where top/sloping geometry meets a wall. Draw material
  edges only where different source materials meet; ignore same-material seams
  and triangulation diagonals. Use the existing visibility-tested1px treatment.
- **The map's outer edge is one solid line, above every option, and none beside
  water** (user 2026-12-25, Mandalia; 2026-12-27, Lenalia: `look._border`, the `edge`
  knob, `fft-visual-design`). A height edge on the silhouette falls by turns on the
  background (black) and on the terrain's border pixel (white, darkened by the
  background it is averaged with): dots all along the back of the map. No knob
  asks for them (`seams` 3, one pixel in two, is not the cause) and none may bring
  them back: `look._drawn` settles it in the kit, so the game, the web and the
  3DS agree; `test_lookkit.py` refuses one dot in any look. A new line or knob
  leaves those pixels (`ledge` on the drawn `bg`) alone. Only the decor's white silhouette
  may cut the line.
- Isolate protruding props using source mesh/material records. Add a1px external
  white silhouette at final output size, excluding hidden parts and nearer
  foreground geometry. Preserve opacity; white must not become transparent.
  Shrubs, cacti and foliage are FFT's **decor cards**: upright textured polygons
  with colour-0 (transparent) texels, found on any map by `extract.card_polygons`
  (36 combat maps carry some; terrain textures are opaque). The Studio's look
  draws their silhouette (`look.outline_mask`, the `outline` knob) -- Zeklaus's
  64 cactus triangles are exactly the C2 control's palette-9 cards.
  Keep these static treatments offline in scenery colors, without a frame shader.
- Show four comparable source-color references and four TI-scale views with
  existing actors. Keep camera/scale/positions fixed across alternatives.
  Label reconstructed/unlit color references accurately; they are not PS1 captures.

## Integrate and verify

Use the actual production archive codecs/readers and shared battle renderer.
Retain the approved picture and validate projection, left/right input, rotation
endpoints, depth/cover, movement, targeting and reentry on PC. Preserve reusable
caches and set-sized buffers; allocate every required color/depth plane.

Keep bytes, stored/transfer archive sizes, scene rows/width, ragged-depth peak,
navigation/state allocations and CPU costs distinct. A format validator accepting
a cropped bank is not evidence that the entire map is playable. A wider scene
requires a coherent shared projection/stride, not individual actor offsets or
silently removed cells. Match executable overlays and declarations to the build;
never load a private wide-layout bank into an incompatible shipping core.

PC tests and sanitizers come first. Use selected68000 checks for a changed
layout/arithmetic/overlay/CPU path; reserve TiEmu for actual hardware-dependent
milestones. Reuse unchanged evidence. Publish art in ti-view when it helps the
requested review, preserving earlier verdict files and their dates.

Do not commit extracted commercial artwork or generated banks. Keep the
reproducible code, source hashes, approved style decision and remaining limits
in project docs/handover. Existing C2 approval authorizes its integration; ask
for a new visual verdict only for a materially changed picture/crop/scale.
