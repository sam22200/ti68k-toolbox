---
name: fft-visual-design
description: The visual design rules every FFT picture on the TI must follow - edges on every map and scene view, outlines on the main objects of a room, white outline around characters, contrast and greys, no shadows, portraits, menus, transitions, water. Read it BEFORE drawing, ripping, reviewing or showing any FFT map, story scene, sprite, menu or effect, and check the picture against its list before the user sees it.
---

# FFT visual design: the rules of every picture

The user's rules (« un visual design à respecter tout le temps », 2026-12-26). They come before any
taste of ours. A picture that breaks a **mandatory** line is not shown as finished, nor shipped.

## Story scenes and battle maps

| Rule | Where | Status |
|---|---|---|
| **Edges**: the one-pixel lines of the battle maps (heights, folds, silhouettes) | every view of every map **and every story scene** | **mandatory** |
| **Main objects outlined** (table, bed, altar, statue, column) | every scene | **mandatory** |
| **Secondary objects outlined** (chair, crate, stool) | scenes | proposed scene by scene; the user decides |
| Windows, doors, carpets, wall panels | scenes | proposed only when it helps |
| **White outline around every character** | everywhere | **mandatory** |
| **No scenery cut to white**: what a view's window leaves out above is still drawn, at least its edges (below) | battle maps | **mandatory** (2026-12-27) |

- A scene on a battle map takes that map's rip, edges included. A scene on its own map gets the
  same edges: a raw extraction (« mal rippée », 11C, 2026-12-22) is never a finished scene.
- **An outline must contrast with what is behind it**: white on dark, black on light (`inverse`), softer for a
  secondary object (`soft`). White around a bed on a white floor cannot be seen.
- Trees and other thin props already have the maps' white outline: do not draw a second one over it.
- **The greys are cut on what the scene shows** (its trimmed view), not on the whole map: with the whole map's
  thresholds, a small room turns white (00D, 035, 044).
- The map's outer edge is one solid black line, above every option.
- Every scene is refined **with the user**, one by one: show today's picture beside the proposal.

How: edges are `studio/look.py` (style `c2`, `outline`, `volumes`); objects are `tools/scene_picture.py`
(`objects`, names P main, S secondary, C columns, V windows, D doors, T carpets) and the scene's `outline`
decision, whose `edges` turns the lines on: 1 heights and silhouettes, 2 the folds too. In a small room take 1:
the folds scribble over a bed (00D). `own` keeps the scene's own greys under the lines: take it when the map
look's harder greys lose a texture worth keeping (001's parquet); a ringed object then keeps its own drawing.
People in front of a **white** object lose their white outline: darken it (`shade`, 01A's tablecloth, dark blue on the PS1). A decision by the user is recorded in the Studio; ours are proposals.

### A map too tall for the engine

A view holds **202 rows** (`SC_HMAX`) and 18,520 bytes of depth; every view of a map has the same window
(`extract.MAP_CROP`). Above it the screen is white, and a unit standing there floats: Dorter (32), an
archer on the high roof, 60 rows missing in view 2 (« on pourrait pas au moins avoir les edges de la partie coupée ? »).

1. **Look for it at every rip**: compare the four views' whole canvas with the window, `look.base(m, rot)['diag'][:top] >= 0`.
   Usually one or two views lose something, and little of it.
2. **Draw the missing rows** (`band_views.with_head`, `studio/build.py` `HEADS`): 64 rows at most, read in place from the
   archive by `copy_view`. 5 KB of archive a view, no RAM of its own, nothing lost in fluidity (Dorter: 32 frames a
   second still, 24 to 31 moving). Edges alone and the whole picture cost the same; for Dorter the user took the **whole picture**
   (2026-12-27): propose it first, beside today's.
   The picture is `look.render` with the kit's window opened to the whole canvas, or its lines miss the folds.
   Then look at the highest edge: a pale roof on the white screen has none (`build.bank` blackens it).
3. **The reach squares need nothing stored**: a tile above the window is computed and drawn on the
   screen each frame, before the units (`tiles_above`, `tile_blit.inc`, ~3k cycles a tile), in the style of the others
   (a contour shows as full tiles). Check the Move's **and an attack's**, a unit put on the roof. The camera climbs `CAM_HEAD` rows more on such a view: check a unit on the highest tile, head included.
4. Limits, to say to the user: no depth there (a unit behind that roof is drawn in front of it), more than 64 rows does not fit, and nothing replaces rows cut at the **bottom**.
5. Skipping the view, or cropping its street, comes after that: it takes something from the player.

## Greys

- Four greys, **strong contrast**, a little black, mostly dark grey, light grey and white. Our first tries were too pale.
- One material, one tone in the four views. A tree is one tone. Ground in blocks, not in speckle.
- Keep what says what a thing is: slabs, roof tiles, half-timbering, banners.
- Never darken a scenery for the night or an effect.
- **No shadow under anyone**: it costs storage and blurs the feet.

## People, screens, motion

- Characters: eyes and faces as in [faces-and-eyes](../fft-assets/references/faces-and-eyes.md);
  gestures as in [fft-unit-gestures](../fft-unit-gestures/SKILL.md): few frames, first and last kept.
- A known speaker has their **portrait and name** beside the box.
- Menus: the eleven rules of `games/fft/campaign/CHOICE_MENU.md`; a full-screen view replaces the one it opens from.
- **Transitions, mandatory** (the user, 2026-12-26: « la règle c'est full fade noir »): in every story scene, on a
  fixed picture or on a battle map, between two shots, two scenes or two programs, the picture goes down to **full
  black through the greys** and comes up the same way (`games/fft/scene_fade.inc`, `campaign/loading.c`). Never the
  old dotted fade (`fade.inc`), never a plain cut.
  - The dotted fade is for the **town's services only** (bar, shop, fur shop, soldier office): those stay as they are.
  - One exception, asked by the user: Alazlam's introduction, whose pictures replace each other without black.
  - "Now Loading" pulses on the black, never beside a place's name.
- A story point on the world map pulses slowly through the four greys.
- A new screen also gets its sound: [fft-sound](../fft-sound/SKILL.md).

- A seated or kneeling pose is never replaced by a standing battle pose to save storage: 01A's put legs on the
  table. Reuse another seated frame of the same body instead.

## Water

- Still water is light and slow: Lenalia's light scales (`scales-light`). Falls: white ropes that wave.
- Igros's citadel (01C), decided 2026-12-26: scenery with edges, light scales, rope falls on the columns
  (`games/fft/WATERFALL.md`).

## Before showing a picture

1. Edges on? Main objects outlined, and does each outline stand out from its background?
2. People outlined in white, no shadow, faces readable at 1x?
3. Some black and some white, and no half of the screen in one flat grey or burnt white?
4. The picture shown is what the calculator draws (160x100, enlarged by whole pixels), beside today's.
5. Transitions: grey, down to full black? No dots outside the town's services?
6. Secondary objects: said as a proposal, with and without.

## State (2026-12-26)

018, 033 and 03b have their edges, from their battle maps. 00D has them too, its bed ringed in white, no ring on the
carpet nor the windows (approved 2026-12-26). 001 has them on its own greys (approved the same day). 01A too, its table
and chairs ringed in black, the cloth dark grey (approved the same day). The other
chapter I scenes do not: they are owed, with the user, as each scene is refined.
