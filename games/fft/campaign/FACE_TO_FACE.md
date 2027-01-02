# Face-to-face split for distant speakers (a per-scene option, implemented)

User decision, 2026-12-06 (QA report item E4). On 160x100 a dialogue between two camps, or two
characters far apart, shows only one of them: at Orbonne's gate Agrias speaks to the Goltana
knights while only the allies fit on the screen. When a scripted dialogue needs both, the screen
splits along a slightly oblique line (about 14 px of tilt over the height) and each half shows
its own speaker or camp from the same map. The halves slide in from the sides, then the ordinary
dialogue box (`opening_dialog_draw`) is drawn over the split.

- **Where:** cinematic / scripted scenes only, for now. The scene data decides when (the event
  extraction, A1/A3), never every battle start. Mid-battle dialogues between distant characters
  may use it later.
- **Not:** a per-battle VS screen. The VS variant (unit counts, a "VS" plate) is kept as an idea
  for the victory-condition screen and is not to be built for now.
- **Look:** no counts, no plate; the line is white | black | white, 3 px, full height, under the
  dialogue box. Each camp is framed in the band above the box.

## Cost (measured layout, estimated cycles)

- **RAM: no buffer.** During a battle the whole scene of the current orientation is decoded
  (colour planes up to `FFT_CORE_SCENE_MAX`, 16,544 bytes; Orbonne 320x192). Both halves are two
  windows of that scene, composed row by row straight into the hidden planes (`copy_view` with a
  per-row split word). The code (~0.6-0.8 KB) belongs in a module image: Orbonne starts with
  286 bytes of resident heap (`ram_baseline.json`).
- **Cycles:** the slide (~0.5 s) costs one view copy plus the junction (~120k) and the units
  each drawn with its own half's camera (~16k each at Orbonne): ~300-330k a frame for 11 units. Once still, the
  picture costs nothing (both planes settled); the typewriter costs what it costs today.
- **Units at the line:** each camp is framed at least 8 px off the line and the right half's
  units are drawn after the left half's; a scene whose camps cannot be framed so uses a pan.

Mock-ups (PC, real engine and dialogue): `x/prop/e4-face-a-face.gif` and the kept VS idea
`x/prop/e4-ecran-vs.gif` in `games/fft/campaign/`, local captures.

## Per scene: normal, face to face or Versus (2026-12-19)

The user, 2026-12-19: each scene's record in the Scene Studio carries a `staging` decision
(`studio/SCENE_STUDIO.md`), taken on the web or the 3DS: **normal** (today's single camera),
**face to face** (the split above) or **Versus**, "in the style of Advance Wars". This
supersedes the "not a per-battle VS screen" line above for the scenes the user picks, battle
dialogues included; nothing is built until the user approves the mock-ups.

Versus = the face-to-face split played as a clash: the halves slide in faster (~0.27 s) and
meet on a one-frame white flash, each camp's name and head count on a band across the top
(dark left, mid-grey right), a "VS" plate on the line; then the ordinary box, as face to face.

Cost against the 360k budget, **estimated** from the measured layout above, to be measured
under `ti-cycles` with the code:

| | face to face | Versus |
|---|---|---|
| slide frame (Orbonne, 11 units) | ~300-330k: view copy + junction ~120k, units ~16k each | the same + bands ~1k, two names ~10k, plate ~3k: ~315-345k |
| clash frames | - | two plane fills, ~15k |
| still frames | 0 (both planes settled) | 0 |
| RAM | no buffer (two windows of the resident scene) | the same |
| code (module image) | ~0.6-0.8 KB | +~0.3 KB (plate 104 bytes, bands, counts) |

Both fit the budget while sliding at Orbonne's 11 units; a scene with more units on screen
falls back to a slide without units, then draws them once still. Mock-up from the shipped
Orbonne opening filmed on the PC (the halves taken from its own frames, the box drawn over):
`x/studio/staging/staging-orbonne.gif` (local).


## The choice: face to face, per scene (2026-12-20)

The user, 2026-12-20, after the three mock-ups: face to face is the staging to build, and it
stays **an option a scene's record turns on**, never the default (`staging` = `normal` unless
the user picks `face`). Versus is not wanted. Two corrections to the first mock-up: no white
patches (the halves were cut from film frames, with blank bands where a frame had none), and
**each half centred on the characters who speak** in it.

So each half is the scene at **its own camera**, centred on its speakers' group (allies at
the gate: camera 140,22; Goltana knights: 150,70, scene pixels at Orbonne, rotation 2), the
units drawn with that camera; the halves glide from today's single camera to their own over
14 frames, each glide frame a full render, then the ordinary box. Nothing outside the scene
is ever shown, so no blank fill. Mock-up from the real PC engine, the camera forced per half
by a scratch patch (not committed): `x/studio/staging/face-orbonne.gif`, its script
`x/studio/staging/f2f_mock.py` (local).

## Implemented (2026-12-20)

What the engine does, and what was measured. The sections above are the history of the
choice; where they disagree with this one, this one is true.

- **Turned on per scene.** `tools/scene_staging.py` reads every committed scene record
  (`manifest/scenes/SSS.json`) and sets `MS_FACE` (16) on the map-beat sequences whose event
  belongs to a scene whose `staging` in force is `face`; a proposal is not in force, a
  sequence whose actors the beats place (`MS_PLACED`) keeps one camera. Orbonne's script
  (`chapter_desc.py`) and Gariland's (`flow_assets.py`) go through it, so `make from-iso`
  rebuilds the same flags from the same records. On since 2026-12-28: 003 (Orbonne's gate) and
  009 (Gariland); the scene player has its own (last section).
- **Framing** (`mapbeats.inc` `f2f_aim`): two camps, the enemies and everyone else, living
  and on the map. Each camp's feet box gives its centre (body middle = feet - 13); a camp
  wider than 52 px (`F2F_WIDE`) is framed on the line's speaker (`unit_name` = the beat's
  speaker), and stays where it was while the other camp speaks. The camp further left in the
  scene goes left. The band the box leaves: centre 27 with the box at the bottom, 72 at the
  top. Camera x on a word column (16 px): the settled copy needs no rotation; the camp is at
  most 8 px off its exact centre. Clamped inside the scene, never a blank fill.
- **Glide**: from the sequence's camera, a quarter of the way each frame, snapped within 3 px;
  aimed again on a new line or when the box moves. A sequence without `MS_FADE` that follows
  a split sequence goes on from its cameras.
- **Copy** (`f2f_copy.inc`, in MOD_BEATS): per row the left camera's longs 0-2 and the
  right one's 2-4, the third merged under the line (x 87 at the top, 73 at the bottom),
  white | black | white. 68000 asm in ~15 bands of constant line column, C under
  `#ifndef __m68k__`. `make f2f-test`: equal to two plain copies merged at the line (0
  pixels of 24 random trials, both planes), asm = C.
- **Units**: one pass per unit, drawn once per half it shows in with that half's camera,
  cut at the line row by row (`opening_clip` in `beats.inc`, `f2f_clip` in asm: 4,152 cycles
  for a unit's 26 rows against the C's 6,354, equal on 200 random trials); a unit wholly past
  the line is not fetched at all (fetching it cost +190k a frame).
- **The box at the top** ([MODE], the 3DS's Select; `DLG_TOP_KEY`): in every dialogue (map
  beats and the scene player), toggles the box between the bottom and the top of the screen;
  at the top the name tab hangs under the box (the user, 2026-12-20: the screen's top rows
  kept for the scene). Not saved: each program starts with the box at the bottom.
- **Checks**: `make -C opening face-check` (PC, MS_FACE forced on the gate: each half equal
  to the ordinary renderer at that half's camera, the line, the framing, the wide-camp
  speaker, the box at the top and its name tab; ~3 min with the build, not in a suite);
  `make f2f-test` (68000 copy, in `test`); `make -C campaign scene-staging-test` (the flag
  from the records, in `test`).

Measured on the shipped packages, ti3ds-pc, datasheet cycles, the gate's lines with a local
record of scene 003 at `face` (deleted after):

| | normal | face to face |
|---|---|---|
| frame, mean | 586k (20.5 fps) | 621k (19.3 fps) |
| scenery copy | 90k (`cv_rows`, column 0) | 62k (settled on word columns; the glide's frames pay the rotations, ~160k at worst) |
| unit sprites | 77k | 110k (every unit whole on screen) |
| story heap, free | 628 bytes | 568 bytes |
| MOD_BEATS | | +~1.4 KB |

The gate's frames were already over the 360k budget before the split (586k: the 11 unit
sprites, `__gray_plane_index`, the dialogue): a problem of the map beats of its own. The
module banks are nearly full: after the split, two placements (`placement.py --apply`,
ids swapped in `fft.h`) leave 118-192 bytes in each of the four 65,000-byte banks.

Review film: the PC engine on the gate with MS_FACE forced (`face_checks.c`, `FACE_FILM=F`):
`x/studio/staging/face-real.gif` (local).

## Only what the PS1 shows together (2026-12-22)

The user, on 11c (Riovanes, Wiegraf and Ramza 101-107 rows apart): « si la ps1 ne montre pas
les deux bah ne montre pas les deux ». A split (face to face or Versus) is for two speakers
the PS1 frames together; when the PS1 cuts from one to the other (shot and reverse shot),
the TI follows its camera like any scene (`studio/SCENE_STUDIO.md`, the placement
extractor's windows). 11c: no staging. Chapter I: none either (02a's Ramza and Wiegraf fit
in 100 rows; the seven face-to-face candidates of 315 lines all fit with the box placed).

## Shipped: Orbonne's gate, Gariland, Igros (2026-12-28)

The user asked for a « VS » in the three on 2026-12-27, saw the films, then: « Ajoute le VS d'abord ».
It is the face to face above: no plate, no counts.

- **Orbonne's gate** (003): events 4 and 5, one split over both.
- **Gariland** (009): before the battle (event 10). The thieves stand on two levels, so a camp higher
  than `F2F_TALL` (48 px) is framed on its speaker too, as a wide one. Not the quarrel (event 11): by
  Ramza's first turn both camps are on one screen and a split shows the same people twice; its one
  camera glides to the speaker. Nor after the victory: no enemy stands.
- **Igros** (01C, in the scene player): Teta's group up at the door, Ramza's down by the stairs.

- **The Windmill Shed** (046; the user, 2026-12-28: the camera going back and forth between Wiegraf and
  Ramza was « un peu débile »): before, during (three cues) and after the battle. Rule: two people who
  answer each other from afar in a battle get the split, never a camera that goes from one to the other.

**Lines whose speakers are told: the dynamic VS** (`who` in `manifest/encounters.json`, `"split": true` there sets
`MS_FACE`, on a cue too; the user, 2026-12-31: a split only when the speakers are not on the screen together). Decided at
each line between two people, the speaker and the one he answers (`f2f_pair`, `mapcold.inc`: across the field before a
friend, then the last who spoke, then the nearest). Within 136x44 px (`F2F_NEAR_W/H`: both on the screen above a two-row
box): one still camera between them, raised as far as the sequence's longest box asks (`f2f_room`). Else the split, which
closes by itself on a later line whose two people are close. The rest of the battle is drawn in both halves
(`map_still`); a monster is not cut at the line, it shows only wholly on its side. A cue gives the speakers' facings back
at its end (`st.open_next`). Measured on ti3ds-pc over Delita's cue: 19 images/s on average, 17 with the gliding camera;
10 at worst in both. `check_flow.py` (`windmill`): no camera moves from the first line to the last. Which dialogues of the
disc leave their speakers where the fight did, and which of ours still lack this: skill `fft-battle-dialogues`.

**The view first** (`map_view`, `mapcold.inc`; the user, 2026-12-31: never on speakers hidden by a building). Before a
cue's first line, and as a sequence after the battle (or with `who`) opens, the view is the one whose `MOVE_SEEN` nibbles
(the map's `MOVE_SEEN` table, no byte more) show the most of the speakers; the current one on a tie. In a cue the battle's own
turn plays first (half a turn in one pass), then the lines; the battle goes on in that view. Elsewhere the scene opens on
it. The table says whether a tile's ground shows: it agrees with the Studio's body measure on 87 to 96 % of tiles and
views of seven maps, and misses a hidden body on 2.5 %.

**In the scene player**, a stage record's `split` {from, to, left, right} becomes a SPLIT step
(`tools/scenes.py`) before the picture's. Over those beats the halves leave the scene's window for their
own cameras, then come back to it, and the line goes where they meet (`scene.c` `split_move`). The
cameras are chosen by hand, x on a byte column. People the PS1 shows only later must be in the split's
beats, in the record. `draw_split` copies by bytes: a picture's stride can be odd (01C: 27), which
`f2f_rows`' longs cannot read. Datasheet cycles, a whole frame of 01C: 183k before, 239k split and
still, 311k gliding, 358k at most (the box opening). `scene-test`: each half is the plain view at its
camera, the line is whole, the halves meet again.
