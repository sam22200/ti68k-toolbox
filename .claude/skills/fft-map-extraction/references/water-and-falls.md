# Water, still or falling: detecting it on a map and the approved looks

Rain, storm, snow and the list of every ambient effect already coded: [weather.md](weather.md).

Learned on 2026-12-06 from E5, the waterfall proposal. Tested on Igros Castle (map 9, view 2,
the 01C cutscene) and Zirekile Falls (map 83). The decided look and its formulas are in
`games/fft/WATERFALL.md`. This file covers how to find the water, and when to ask the user.

## The terrain does not say where the falls are

- FFT's terrain surface type marks water tiles: 0x0E waterway, 0x0F river, 0x2D waterfall.
  Only map 83 carries 0x2D.
- Igros has 45 waterway tiles and no waterfall tile, yet its render shows three falls. Those
  falls are drawn on the side faces of polygons, and the terrain grid never describes side
  faces.
- Do not derive falls from surface types or from height steps between water tiles.

## The disc's animation table separates still water from falls (OBSERVED)

The mesh header word at 0x6C points to 32 records of 20 bytes each. Read them with
`struct.unpack_from('<10h', ...)`.

| Kind | Recognised by | Seen |
|---|---|---|
| Palette animation | word 1 == 480, word 2 == 16 (a whole 16-colour CLUT row); palette id = word 0 // 16 | byte 14 is 3 or 4, byte 15 is the frame count, byte 17 looks like a frame duration |
| Texture animation (VRAM rectangles) | word 0 is a VRAM x (≥ 768) | Zirekile's falls have mode 1 and 10 frames. Gariland and Orbonne have short ones with modes 5 to 8, not decoded |

`tools/opening_assets.py` already uses the first kind for Orbonne: `b[14] in (3,4)` and the
asserted water palette `{5}`.

Igros, per pixel, with the render's palette id (`idx // 16`), colour index (`idx % 16`) and
face (`face % 5`: 0 is the top, more than 0 is a side):

| Palette | Animation | Faces | What it is |
|---|---|---|---|
| 2 | mode 4, 3 frames, 15 | 3485 top px, 461 side px | still water. Its side pixels are the **map's cut edges**, not falls |
| 5, 7 | mode 3, 4 frames, 9 | side faces | **the three falls**, the same ones the user circled by hand |

- **Rule** (INTERPRETATION, true at Igros; re-check it on each map): a falling-water pixel is
  a side face, in an animated palette that cycles faster, with a colour index the animation
  changes (1 to 4 at Igros).
- Stone in the same palette uses indices 7 to 15 (the gazebo columns), which is why the index
  test matters. Without it, 272 stone pixels slip in.
- With it, the rule finds 927 of the 980 pixels the user marked, and nothing the user did not
  mark. The 53 missed pixels are pale edge colours of palette 7 (indices 6, 11, 12).
- A slow palette's top faces are still water. A slow palette's side faces are the map's cut
  edges: leave them as scenery.
- To make the index test exact, read which entries actually change between the animation's
  palette frames. That table is not decoded yet; the observed indices stand in for it.

The colour route (blue pixels where B > R + 25 and B > G + 5) also finds the water. It takes
the cut edges as well, and it needs per-map thresholds. Use it only to cross-check.

## When to ask the user, and how the answer is kept

Detection is a proposal. The user's eye decides, as it does for props and crops (compare
`cosmetic_prop_review.py`):

1. Show the map's view with an overlay: still water in blue, falls in orange, and what the
   rule rejected in another colour.
2. If the rule finds nothing, or disagrees with the picture (a fall drawn without a palette
   animation, or with a texture animation instead), ask the user to circle the falls in red
   on that same picture. At Igros the user did exactly that before the rule existed: "ce que
   je t'ai entouré, c'est des cascades".
3. Store the verdict as data per map and per view, in the style of `extract.PROPS_DROPPED`:
   rectangles in scene pixels, or "auto" when the rule was approved. The public extractor
   (`games/fft/ROADMAP.md`) then replays the decision and asks only about maps nobody has
   reviewed.
4. A cutscene has a single camera orientation (Igros: view 2). Do not build the other views.
5. The flow direction on still water mattered only for the rejected C3b seams. The approved
   look has no direction, so it needs no annotation.

## The looks (user's picks)

- **Scenery: C2** ([c2-pipeline.md](c2-pipeline.md)). Measure the light percentiles on
  textured pixels only. At Igros the untextured skirt was 27% of the pixels, put the 10th
  percentile at 0 and made everything dark.
- **Edges come first.** Without the height and material edges, the user could not tell the
  basins from the walls ("on comprend pas trop, beaucoup de masse noire").
- **Falls: C, swaying ropes** (white on light grey). They write the light plane only.
- **Still water** (2026-12-18: one flat grey under the water effects, the PS1 texture never kept;
  the stones and sand inside water tiles keep the look, `look.water_stones`). Formerly **A**: the texture split light/dark at its median, with
  the slow white glints (`draw_glints`, at most 64 per phase, one phase every 8 frames in battle, every 16 at Igros). Only
  the falls get strong motion, because "c'est de l'eau un peu limite stagnante".
- **Pace is part of the look.** Animation speed alone turns the same art into calm or
  violent water, a low or a high fall. At Igros the glints change every 16 frames, twice as
  slow as the battle's, because the basins are near-still. The ropes move 1 px every 2 frames.
  Each scene's water record carries both speeds, so choose them per scene, as a design
  decision, from what the original shows: a quiet moat, a river, a cliff fall.
  `games/fft/WATERFALL.md` ("Pace") has the four versions compared.
- **Kept for later: lit still water.** White and light grey, the glints XOR the light plane.
  Use it where the stone is darker than the water.
- **The Tile water byte** (`tools/extract.py stand_water`, shared by Gariland's, Orbonne's
  and the Studio's tables): 1 on every `STILL_WATER` surface. Walked water keeps its floor as
  `stand` (the rules wade there). Water nobody enters (walk 0, Orbonne's depth-four 0x11
  pools) gets `stand` = floor + depth - 1, so stand + water, where the surface layer and the
  glints anchor, is the visible surface; the floor alone put them three units under it.
  Walked water deeper than one unit still anchors one unit over its floor: the per-map water
  categorization (with the user) decides those.
- **For a real river** such as Zirekile (map 83), the C3b seams were the pick on the tops.
  They need a flow direction per region and per view.

Prototypes, kept local because they carry disc art: `games/fft/campaign/x/prop/e5_*.gif`.
