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
| **The outer edge follows one rule on battle maps and scenes** (below): solid line, black foot, nothing beside water | every view of every map **and every story scene** | **mandatory** (2026-12-27) |
| **Black around an indoor scene**, with a light grey line round the room; white around an outdoor scene and any map also fought on (below) | story scenes | **mandatory** (2026-12-28) |
| **A graded sky** (sunset, evening) instead of the white (below) | outdoor story scenes | proposed scene by scene; the user decides (2026-12-29) |
| Windows, doors, carpets, wall panels | scenes | proposed only when it helps |
| **White outline around every character** | everywhere | **mandatory** |
| **The camera turns and scrolls** on a scene played on a ripped battle map, as the original's does (below) | story scenes on battle maps | **mandatory** (2026-12-28) |
| **No scenery cut to white**: what a view's window leaves out above is still drawn, at least its edges (below) | battle maps | **mandatory** (2026-12-27) |

- A scene on a battle map takes that map's rip, edges included. A scene on its own map gets the
  same edges: a raw extraction (« mal rippée », 11C, 2026-12-22) is never a finished scene.
- **A ripped battle map gives scrolling and rotations for free: use them** (the user, 2026-12-28). As soon as a map is
  fought on, its four orientations are in the package: a scene there scrolls and turns with no picture stored (10 bytes a
  turn). Ask it for every new scene: is its map fought on? Then plan its camera with both.
- **A scene on a battle map uses its four views** (the user, 2026-12-28: « on a déjà les 4 vues [...] on peut faire des
  rotations [...] et même des scrollings »). The four orientations are ripped and in the package: a scene there never stays
  on one view while the PS1's camera turns, and never lets a wall hide the people it shows. Take the original's views in its
  order, scroll with it from one group to the next, climb or come down with it. Orbonne's abduction (003, event 6) kept to
  one view, with everybody behind the church: reported as a broken scene. Still true: the camera is **at rest while people
  talk**, it moves between two lines. A scene on its own map (one view ripped) scrolls only.
- **Between two views, the short low-poly turn** (the user, 2026-12-28, on Orbonne's end, five transitions side by side:
  « je préfère la variante D »): one picture at 45 degrees for a quarter turn, two (67.5 and 112.5) for a half turn, with the
  battle's own turn engine, the camera gliding from one framing to the next; 0.4 s and 1 s on screen (measured).
  **This fast turn is for story scenes only: a battle's rotation keeps its three angles.** Refused: the
  bare cut (« des grosses coupures »), the full turn (0.8 to 1.6 s: too slow). The next view's poses are ready before it shows.
- **An outline must contrast with what is behind it**: white on dark, black on light (`inverse`), softer for a
  secondary object (`soft`). White around a bed on a white floor cannot be seen.
- Trees and other thin props already have the maps' white outline: do not draw a second one over it.
- **The greys are cut on what the scene shows** (its trimmed view), not on the whole map: with the whole map's
  thresholds, a small room turns white (00D, 035, 044).
- **The map's outer edge (its four sides) is one solid line, never dots**, whatever the look's knobs say: black at the
  back, white beside the black underside. **Beside water it has no line at all**: the surface runs to the picture's end
  (the user's choice B on Lenalia, 2026-12-27). Look's `edge` knob (`--edge 1`, web « Bord de la map », 3DS Look ▸ Traits)
  puts the line there too; the default is B, on every map. The wall under the water keeps its own tone: no light pixel
  every other row along it (`look._shore_wall`).
- **A view that stands on no underside gets the battle maps' black foot**: two black pixels on the white around the
  terrain, so that a floor never melts into the page or floats (the user, 2026-12-27: same rules for a battle map and a
  scene). Automatic: `extract.RIM_NO_UNDERSIDE` for a battle map, `scene_picture.foot` for a scene (what the view shows
  decides, not a setting). A view whose black skirt shows has none: the skirt is its thickness.
- **Around the scenery: black indoors, white outdoors** (the user, 2026-12-28: « rendre en noir les pourtours des scènes
  cinématiques d'intérieur et garder le blanc pour les scènes cinématiques d'extérieur »). Automatic: the map's `indoor`
  decision, unless the map is fought on. Black wherever the PS1 draws nothing (`scene_picture.indoors`), the black foot
  included, since black needs none, and **one light grey line round what it draws** (picked over none, dark grey and white).
  A battle map stays white, in battle and in its scenes: tried black on Gariland, « ça fait pas beau ». **Ask again for a
  battle fought indoors.** Black behind people shows what white hid: film the scene and look at every body.
- **A graded sky, proposed on outdoor scenes** (the user, 2026-12-29, on 039: « franchement c'est vraiment stylé, pour
  certaines scènes extérieures on pourrait le proposer »). Propose it when the PS1 shows a sky (sunset, evening, dawn),
  above all when the camera goes up or comes down; show it beside the white one. What they chose:
  - the fine 8 x 8 weave, over the plain dots and the bands;
  - **hardly any black, much dark grey**, then short fringes of light grey and white: black is « bizarre » by day. A night
    scene may take more, asked first;
  - fixed to the scenery, not to the screen: dark over the roofs, **white at ground level**, so that the people talk in
    front of white and light grey. A dark roof against the dark half gets a white line (automatic).
  How: the scene's `outline`, `sky=[[row, grey], ...]` from the top down (`scene_picture.sky`; 039's in `scenepilot.CUT`).
  Painted offline, no cycle: 333 bytes on 039, and 12 KB more of RAM while it plays, for the rows above the scenery.
  - **On a battle map's scene too** (the user, the same day: « reprendre cette idée de soleil couchant », Mandalia's evening
    with Ramza and Delita), when no battle comes right before or after it and a loading screen separates them: a map must not
    change its sky from the scene to its fight. **Built for 03B** (2026-12-30), 0 byte of map: its picture is
    the battle's own bank, read in place, and the scene player paints the sky once while loading, where the bank has neither
    grey nor depth (`scene_stage.painted`, `scene.c` `paint_sky`; `CUT[S]['outline']`: `sky`, its tones, and `over`: `sun`
    x, y, radius, halo, and `clouds`). A low sun's halo twinkles by the water's glints (`scene_picture.glitter`), 2,500 cycles
    a frame. The user's sun: half set behind the rocks, still read as a disc; larger and flatter was refused. Not settled:
    a turn between two views under such a sky. The battle itself keeps its white.
- **A wall cut for the view leaves no slab in the air**: 00D shipped with the top of a cut wall floating, white on white,
  over two people by the bed; seen only once the surroundings were black (`extract.trimmed`, `caps`, 2026-12-28).
- A scene with a painter of its own (`tools/igros_scene.py`) takes its outer edge from the look kit too
  (`ledge`, `border`, `shore`): 01C kept dots on its back edge until 2026-12-27.
- Every scene is refined **with the user**, one by one: show today's picture beside the proposal.
- **Every scene ripped is shown as variants, and the user picks** (the user, 2026-12-28: « propose 3 variantes et je
  décide »), before any film, pose or packing: 1 without lines, 2 the edges, 3 the edges with the main and secondary objects
  ringed. Each in five tones, since it costs nothing (« tu peux faire plus de variantes »): normal, contrasted, lighter,
  darker, lights pushed. One command, 5 s; **the whole step stays under 5 minutes** (the user):
  `fft-scenes variants S sheet.png`. The pick (« B2 ») is the scene's `outline`: `edges`, `objects`, `tone`, and `mix`, a second
  tone for named objects and areas (035: « base C1 avec le gate de B1 »). The mandatory
  lines above say what to recommend, never a reason to skip the sheet. Objects the finder misses are named by hand first.
- **Every character whose look the user has not chosen is shown as fifteen looks, and the user picks, one character at a
  time** (the user, 2026-12-28: « fais des planches de 15 propositions et je te les choisis un par un »), before any pose
  of theirs is made or drawn in a scene: `fft-sprites variants PERSON sheet.png`, a few seconds. **Read first what the
  user already chose** ([faces-and-eyes.md](../fft-assets/references/faces-and-eyes.md), family by family for the monsters):
  its eye rules hold in every cell, and a settled one gets no sheet (the Bomb was sent twice although « today's » had
  been chosen on 2026-12-25; the tool refuses those now, `lookvariants.SETTLED` and the approved records). **Fifteen that really
  differ**: a light and a contrast can cancel out (the user spotted two the same), so the tool picks the furthest apart and
  prints by how much. Above them: the other body's look when the user approved it (the male knight for the female
  one) and, on its right, « M », the look that brings this body closest to it (the user, 2026-12-28). The pick (« 7 ») is proposed to their record with the user's words in its note.
  The sheet shows six poses, both steps and the front among them: on four, the white mage's 13 was chosen, then refused
  once seen whiter elsewhere. Two bodies of a job must look as dark as each other: the same knobs do not do it (the
  geomancers' 9), `lookvariants.match` does. **Then show the picks walking**, all together (`fft-sprites walk OUT.gif
  PERSON ...`), with the faces tuned as `fft-assets`' `references/faces-and-eyes.md` says (« Tuning a face with the user »).
  At the start of a scene or a battle, list who is in it (`fft-scenes gates S`) and make the missing sheets first.

How: edges are `studio/look.py` (style `c2`, `outline`, `volumes`); objects are `tools/scene_picture.py`
(`objects`, names P main, S secondary, C columns, V windows, D doors, T carpets) and the scene's `outline`
decision, whose `edges` turns the lines on: 1 heights and silhouettes, 2 the folds too. In a small room take 1:
the folds scribble over a bed (00D). `own` keeps the scene's own greys under the lines: take it when the map
look's harder greys lose a texture worth keeping (001's parquet); a ringed object then keeps its own drawing.
**The finder misses furniture that touches a wall or the ground's mesh** (the mill's chests and hopper, a column, a dais): an empty
`objects` list is not « nothing to ring ». Look at the picture beside the PS1's, name the objects by hand, and show the
user edges alone / main objects / main and secondary. `studio/test_scenes.py` refuses a scene without them (2026-12-28).
People in front of a **white** object lose their white outline: darken it (`shade`, 01A's tablecloth, dark blue on the PS1). A decision by the user is recorded in the Studio; ours are proposals.
A carpet too worn for its colour to find it whole (025's hut): `outline`'s `rug`, `{"tiles": [x0, z0, x1, z1], "level", "light"}`,
one grey inside a black line; `light` keeps the window's panes on it in white (the user's choice, 2026-12-27).

### A map too tall for the engine

A view holds 202 rows; above its window the screen is white, a unit on a high roof floats (Dorter, 32). **Look for it
at every rip**, and never leave it white: the missing rows are drawn whole from the archive (the user took the whole
picture over the edges alone, 2026-12-27; same cost), with their top edge, their Move and attack squares, and a
camera that climbs to them. How, the maps concerned, the limits to tell the user:
[tall-maps.md](../fft-map-extraction/references/tall-maps.md).

## Greys

- Four greys, **strong contrast**, a little black, mostly dark grey, light grey and white. Our first tries were too pale.
- One material, one tone in the four views. A tree is one tone. Ground in blocks, not in speckle.
- Keep what says what a thing is: slabs, roof tiles, half-timbering, banners.
- Never darken a scenery for the night or an effect.
- **No shadow under anyone**: it costs storage and blurs the feet.

## People, screens, motion

- Characters: eyes and faces as in [faces-and-eyes](../fft-assets/references/faces-and-eyes.md);
  a few pixels the user corrects on one pose: `fft-sprites pixels PERSON POSE Y,X,G ...`, kept in the record under the
  look they were drawn on; the same fault on the walk's other frames is corrected with it, or the face flickers;
  gestures as in [fft-unit-gestures](../fft-unit-gestures/SKILL.md): few frames, first and last kept.
- A known speaker has their **portrait and name** beside the box.
- Menus: the twelve rules of `games/fft/campaign/CHOICE_MENU.md`; a full-screen view replaces the one it opens from.
- **Reuse the animation the game already has** (the user, 2026-12-28), in scenes as in battle: whoever moves walks,
  with the battle's walk; nobody slides on one still picture. Check it on the film beside the PS1's: same gesture,
  and it looks good; otherwise propose, with and without.
- **Transitions, mandatory** (the user, 2026-12-26: « la règle c'est full fade noir »): in every story scene, on a
  fixed picture or on a battle map, between two shots, two scenes or two programs, the picture goes down to **full
  black through the greys** and comes up the same way (`games/fft/scene_fade.inc`, `campaign/loading.c`). Never the
  old dotted fade (`fade.inc`), never a plain cut.
  - **Only where the original fades** (the user, 2027-01-01). In a battle: one black at the very start, one at the very end.
    Between two groups who talk the camera turns or glides; to BATTLE START, a plain cut.
  - The dotted fade is for the **town's services only** (bar, shop, fur shop, soldier office): those stay as they are.
  - One exception, asked by the user: Alazlam's introduction, whose pictures replace each other without black.
  - "Now Loading" pulses on the black, never beside a place's name.
- A story point on the world map pulses slowly through the four greys.
- A new screen also gets its sound: [fft-sound](../fft-sound/SKILL.md).

- A seated or kneeling pose is never replaced by a standing battle pose to save storage: 01A's put legs on the
  table. Reuse another seated frame of the same body instead.

## Water

- Still water is light and slow: Lenalia's light scales (`scales-light`, a choice of the Look page again since
  2026-12-27; one flat grey is the default), always with at least the base glints moving over them. Falls: white ropes that wave.
- Igros's citadel (01C), decided 2026-12-26: scenery with edges, light scales, rope falls on the columns
  (`games/fft/WATERFALL.md`).

## How to show the user (2027-01-01)

- **Pictures to compare are sent one by one, in the conversation, each with its number**, never assembled in a montage (the
  user: « juste print-les ici, ne fais pas un assemblage »). Two exceptions they asked for: the sheet of fifteen looks, and
  a GIF that holds the PS1 beside our versions.
- **A GIF of a battle, a dialogue or a turn runs at the calculator's own pace**: each picture lasts what its frame costs
  there, not one tick. A turn shown at one step a picture looked three times too fast.
- **A GIF shows today's code.** Film again before sending one made earlier in the day: Mandalia's opening was sent with two
  people unpainted behind a rock, a fault already corrected.
- **Watch a film for the empty frames too**: three blank pictures at Mandalia went out in a GIF sent for something else.
- **A screen about installing, saving or the calculator itself is drawn in the game's medieval world**, never with modern
  devices: the chapter's end is a parchment between Ramza and Delita (a computer and a calculator were refused).
- Opening a story or battle film: the checklist of `fft-scenes`, `references/film-checks.md`.

## Before showing a picture

1. Edges on? The map's four sides without one dot, no line beside water, a black foot where no underside shows? Black and its light grey line around an indoor scene? The same on a scene as on a battle map. Main objects outlined, and does each outline stand out from its background?
2. People outlined in white, no shadow, faces readable at 1x?
3. Some black and some white, and no half of the screen in one flat grey or burnt white?
4. The picture shown is what the calculator draws (160x100, enlarged by whole pixels), beside today's.
5. Transitions: grey, down to full black? No dots outside the town's services?
6. A scene on a battle map: does it turn and scroll where the PS1's camera does, everyone in sight?
7. Whoever moves, walks? An action the game already animates plays that animation?
8. Secondary objects: said as a proposal, with and without.

## State (2026-12-26)

018, 033 and 03b have their edges, from their battle maps. 00D has them too, its bed ringed in white, no ring on the
carpet nor the windows (approved 2026-12-26). 001 has them on its own greys (approved the same day). 01A too, its table
and chairs ringed in black, the cloth dark grey (approved the same day). The other
chapter I scenes do not: they are owed, with the user, as each scene is refined.
The user's choices on the variants, 2026-12-28, kept in `test_scenes.py`: the mill (044, 04C), the cellar (02A), the
chapel (001) and the Academy (007) take the edges alone (`EDGES_ONLY`; « e2 »: tone `relief` for the last three); the hut
(025) takes « e1 », no line at all (`PLAIN`), its own carpet instead of the drawn one. The Beoulve residence (035,
2026-12-29) is `PLAIN` too: light tone, its gate and trees contrasted.
Dycedarg's room (037, the same day, « E3 ») takes edges, objects and tone `relief`: the whole sheet, bed ringed in white.
The residence's terrace at dusk (039, the same day, « E2 ») takes the edges alone, tone `relief`; its flat ground in B1's greys (`mix`'s `ground`), its graded sky.
