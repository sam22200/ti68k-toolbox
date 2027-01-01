# One scene, from the approved film to the game

What the first scenes of chapter I taught (00D, 018, 01A, 01C, 2026-12-26). SKILL.md has the rules;
this is the order of work, the weights to announce and the traps.

## The order

1. **Read its row** in [story-triggers.md](story-triggers.md): what starts it, the one before and after, and what
   it **opens in the towns**. 01C opens the shops' tier 2: found by the user, not by us.
2. **The picture: is the map fought on?** (`scenestudio.battle_map(sid)`). Yes: nothing to draw or store, the
   scene shows the battle's view, read in place ("A map already in the game" below). No: edges, main objects, water. Propose variants on the real picture, next to the PS1's.
3. **The poses**: `gates S` lists those not approved. Enlarge them, say which look alike, propose to drop them
   (6 of Alma's became 4). A pose dropped is replaced in the record by the one kept.
   **Then the doubles pass** (the user, 2026-12-27), once the record exists: `tools/pose_doubles.py [--png F]` names every stored
   pose that is **the same gesture** as another one, the battle's included, and those never drawn. Write the kept pose in the
   record, the battle's first (0 byte), and mind its `mirrored`. A head that turns or an arm that rises is another gesture (01C:
   Zalbag E6:240, Algus E6:211): it differs by a few cells here and stays. The tool compares the PS1's two frames from the head to
   the hips; the merge gate runs it (`pose-doubles-test`).
4. **Record** (`scenepilot_ti.py S`, then `record`), then `tools/scenes.py` `CHAPTER` (the Makefile finds the record).
5. **The film, beside the PS1**: `tools/scene_film.py SET SID OUT_DIR`. Read every pair: places, facing, who is there.
   Then enlarge the moments where a pose was replaced and where people touch.
6. **The chain**: `packages/chapter-NN.json` step and `completion_flag`, the next chapter's `requires_flag`,
   `check_chapter_packages.py`, `check_handoff.c`, `test_chapter_packages.c` (the chain, and **a save made just
   before the scene existed: it plays first**), `world_assets.py` `STORY` if the map starts it.
7. **What it opens**: `TIER_FLAG` (`tools/shop_assets.py`), `rumor_events` (chapter file), `TI` (`tools/story_triggers.py`).
8. **The speakers' portraits**: `common_portraits.py` `EVENT_FACES` for a face no bank holds (Teta).
9. **The sound**: `tools/ti3ds/test/check_audio.py --story INSTALLED.t3s`, its expected tunes extended. Skill `fft-sound`.
10. **The real game** on ti3ds-pc, from the scene before to the map after, then the shop if it changed.
11. **Cycles** of the scene's frames under `ti-cycles` (418k at most), on the PACKAGED set (`--arg SET`, `ffsa` and `ffsr`): `scenepilot_ti
   measure` times the trial, without the walk's cycle (02C: 408,638 there, 416,540 packaged; 01C 440k and 02A 470k are over), `packages`, `scene-test`, `scene-pack-test`, `pose-doubles-test` and the scene's
    audio; then the card. No guard, fluidity or golden-refresh by hand: a record-only change takes the gate's fast lane, which
    runs what a scene reaches (`campaign/MERGE_GATE.md`).

## What a scene weighs (bytes, packed)

| | Picture | Water | Script and texts | New poses | Total |
|---|---:|---:|---:|---:|---:|
| 00D, father's room, 21 lines | 2,775 | - | 1,119 | 850 (10) | 4.7 KB |
| 018, after Mandalia, 14 lines | **0** (the battle's; 4,024 before) | - | 758 | 568 (8) | 1.4 KB |
| 01A, office, 13 lines | 1,920 | - | 753 | 460 (8) | 3.1 KB |
| 01C, citadel, 36 lines, moving camera | 4,427 | 1,696 | 2,678 | 3,520 (58) | 12.3 KB |
| 021, Wiegraf in Dorter, 9 lines, rain | **0** (the battle's) | - | 703 | 1,612 (27 strips and poses) | 2.3 KB (and 0.7 of portraits) |
| 04E's opening at Fort Zeakden, 25 lines, snow, a shot, a quarter turn | **0** (the battle's) | - | 1,814 | 1,570 (33) | 3.4 KB |
| 059, the chapter's last, two blasts (`STEP_BLAST`, `tools/blast_assets.py`), the original's still picture with live flames (`tools/still_picture.py`) | **0**, the still | - | - | (18) | 28.2 KB, most of it the blasts and the still |

- **Count about 60 bytes a new pose**, and count them from the record, not from the event poses alone: 01C was
  announced at 40 poses, 2.3 KB, and has 58. People who never fight (Alma, Teta, Zalbag at home) bring their
  standing and walking poses too; the next scenes with them reuse those.
- Say the weight as **picture + water + texts + poses**: a bare total reads as poses alone.
- A picture wider than the screen costs by its area; animated water costs as much as a small room.
- The plan for the 17 scenes: 126 KB measured before the edges, 143 KB booked.

## A map already in the game

- `scene_stage.battle_view(sid)` finds the battle's bank of the map (`packages/shipped.json`) and the window in it;
  `scenes.py` then writes a **VIEW** step instead of a picture; `view_window.inc` unpacks that window, colours and
  depth, from the bank in the archive. **0 byte stored**, 3.5 to 3.8 M cycles once, in the dark, 16 KB of RAM for that time.
- The greys must be the same, pixel for pixel: **the build stops** when the bank does not hold the window (a look
  changed on one side only, a window past the battle's rows). Fix the window or the look, never add a copy.
- Checked by `view-columns-test` (PC and 68000). 018 and 021: the films with and without the copy are identical.
- Two battles on one map already share their banks (Mandalia y/d, Sweegy 4/k, Dorter 5/l): the package's duplicate audit.

## A scene that turns

A scene on a map that is fought on changes view as a battle does, but **with one low-poly picture a quarter turn**
(the battle draws three; the user, 2026-12-28: "dropper des angles"), two for a half turn (one alone was tried and
refused the same day), then the next view, no fade. **Nothing is stored but 10 bytes a turn**: the scene player draws the pictures with the battle's own code
(`turn_map.inc`, `poly_fill.inc`, included by `fft.c` and by `campaign/scene_turn.inc`). Never bake them: storing them
was tried first and refused by the user (« faut le faire avec l'algorithme qu'on a déjà »). The same holds for anything the engine
already draws.

- One record a view: `003@6.0` ... `003@6.4` are the shots of event 6 of scene 003, one entry `003@6` in `CHAPTER`.
- `scenepilot_ti.record` writes the shot's last beats and its `"turn"` (view left, pivot tile, angle and pivot's place on
  each picture); `scene_stage.turn` packs the TURN step; `scene.c` plays it (`turn_picture`).
- Cost (68000, datasheet cycles, 003@6): 2.05 M a picture on average, 2.69 M at most (0.17 to 0.22 s), then 3.4 M
  (4.7 M at most) to unpack the next view, the last picture on screen meanwhile. The PS1's own turns take 0.3 to 1.1 s.
- A window that rises into the sky holds only the rows the battle drew (`sky` counts the others).
- A body wider than 16 columns beside others: `["half", H, sheet, pose, mirrored]` is one of its strips (the chocobo).

## Rain

`"rain": N` in the stage record: it rains from beat N (`rain.inc`, the battle's, 6,000 cycles a frame, no storage). The
event's `WEATHER` instruction says when.

## People who touch

Two bodies drawn one over the other show two white outlines crossing in the middle. In the stage record, one
pose replaces both:

    ["together", [28, "E21:220", true, 0, 0], [4, "E21:229", false, 5, 1]]

Bodies back to front; the last two numbers are each one's offset from the first in **source pixels**
(`scenegroups.drawn`, field `at`). Its actor takes a **slot nobody uses** (a slot that changes hands glides), at the first
body's place plus the strip's offset (`scenegroups.strips`). A picture wider or taller than one 16 x 26 strip takes **one actor a
strip**: `["together", N, body, body...]` is its strip N (021's grip and shove: 3 strips each). The moments just before and after stay two bodies.

Cells the conversion lost (an eye: 025's Delita) are redrawn by a fifth field of a single pose, `[sheet, pose, mirrored, false,
[[x, y, grey], ...]]`, from the feet. **A gesture that falls inside a line's pages is lost** by the automatic staging (025's
second kick): look at every blow in the film beside the PS1, and write its beats by hand after the line.

A sword drawn in its bearer's body turns into a black line: a sixth field `[x0, y0, x1, y1]` on that body redraws its
blade white, one pixel wide, pointed, ringed in black (tip first, from the feet, in TI pixels; 021's raised and pointed
sword). A scene not recorded yet takes it from `manifest/scene_blades.json` instead (next section).

## A fight in a small room (02A, approved 2026-12-28)

What the fight between Wiegraf and Gustav taught, in the order to work. Everything the user chose by hand for one scene
sits in **one place, `scenepilot.CUT[scene]`**; nothing is patched in the record afterwards.

1. **List the gesture on the PS1 first**: raised, leap, charge, run through, falls, on the floor. Keep one picture a
   step (`keep`) and say what replaces the others (`sub`). Without it the automatic pass had kept neither the leap nor
   the fall, and the fight read as two people standing.
2. **Who is in front?** Two bodies on neighbouring tiles have the same depth: read it on the film and name the sheet in
   `front`. Then check it **in every phase: the gesture, the lines, the wait after**. The sword on the floor came over
   Wiegraf only while someone spoke: the line's still picture put all the wide bodies at one depth
   (`scenepilot_ti.line_state`, now each at its own). A fault that shows in one phase alone is in what builds that phase.
3. **Someone behind a pillar, a wall or a tree** is hidden whole, white outline included (`hide`, by sheet; a group of glued
   bodies when all its people are named); before, his outline stood on the pillar. One the PS1 fades out on the spot walks on until the scenery hides him (`walk_on`, a direction and seconds).
4. **Swords**: tip and guard measured on the PS1 picture, tip first. Two pixels read as a club; one, with the last
   2.5 pixels as a black point (`scenegroups.POINT`), reads as a sword. Same for the one left on the floor.
5. **The flash** falls on the frame the blade goes in, not on the shout or the recoil (`flash`, seconds on the PS1's film).
   It lasts 4 frames only in a beat that long: on a one-frame beat it is one frame (035), move it to the next held picture.
6. **Lying bodies** go lower than a 26-row cell: `lift_of` raises them, else they stand or lose their sword.
7. **Film it, then look at every frame around a change of pose**, not a contact sheet: a stray strip lasted one frame
   (the strips changed one frame before their place did), a body was missing for one frame (one picture decoded a frame).
   Both are fixed in the player (`ACTOR_WAITS`, `scene.c`'s one-frame beats): a new one is a new fault, not a known limit.
8. **A slab, a beam in the middle of the room** that the PS1's camera never shows: take it out (`trim.remove`) after
   checking on the film. Indoors: black around, a light grey line at the picture's edge.
9. Show it as a GIF beside the PS1 **at the real pace** (each frame's own duration): a GIF with merged frames drifted
   and made good timing look wrong.

## Glued bodies and blows (035, approved 2026-12-29)

- `scenepilot_ti.py S --all-groups` draws every group for the review film; the plain command draws those approved in
  `manifest/scene_poses.json` (`groups`), and `record` never drops one of them as a passing picture.
- A weapon the PS1 draws beside its body (Zalbag's sword) becomes the thin pointed blade by itself (`scenegroups.wielded`).
- Two pictures the eye takes for one: `CUT[S]['same'] = {id: id kept}`. The rain a trial film must show: `CUT[S]['rain']`.
- **`check_audio.py --story` skips a scene whose tune it does not wait for**: a scene with a tune is played whole there, else its
  missing music goes unseen (035's tune 76).

## A small room, a body in bed (037, approved 2026-12-29)

- **The room's black lids** (flat one-texel tops of the walls) are unseen on the PS1's black and come out ringed here:
  `OPENING[S]['trim']['lids']`. Its walls cut at the side: `OPENING[S]['dx']` shifts the window, in pixels.
- The camera leaves the way the PS1's does: down here, so the fall before the exit is not climbed again.
- **Event poses worn by another body's sheet** (`posebudget.EVENT_POSES`: Dycedarg in bed under Alma's): drawn with the person's own look.
- Two poses of one body that differ by a pixel make it slide: `CUT[S]['rooted']` holds those sheets where they first stand.
  A pose the budget replaces by a standing one although it shows: `CUT[S]['keep']`.
- **Read an event pose on the PS1 enlarged before naming it**: the "eyes shut" one was him raising his head, his eye lost by
  the conversion. A lost eye goes back by `fft-sprites pixels PERSON POSE y,x,g`.

## People who leave a terrace (039, approved 2026-12-29)

- **A walker the PS1 lets out where the TI's picture ends** walks on another way: `CUT[S]['walk_on']`, a fourth value is the
  second from which the PS1's way is dropped.
- **The trial film walks as the package does** (`scene_stage.walking` in both): it did not, and the user saw Delita slide
  in a film whose package walked. A walk under a pixel a frame moves in evenly spread frames (`beats.inc`, `glide_step`).
- **A gesture the PS1 makes in one pixel** is unseen here: `CUT[S]['play']` plays it larger and more times (Ramza's cough,
  head up and down twice).
- A graded sky (`outline`'s `sky`): skill `fft-visual-design`. Its rows over the scenery are stored, not filled.

## Snow, and a shot

- **Snow** is the battle's own (`snow.inc`, included by `surface_fx.inc` and by `scene.c`): a stage record's weather asks for it, nothing is stored.
- **A bolt or an arrow** is the battle's too (`bolt.inc`): the record names the shooter and the victim in `scenepilot.CUT[part]['bolt']`, the
  stage gets one actor of kind `ACTOR_BOLT`. Who shoots is left out of `scenegroups.blows`, which draws a blade for a sword's blow.
- **A standing pose that is a walk picture a pixel apart**: `CUT[part]['sub']` names the walk's, in `pose_doubles.py`'s words.
- A short line's box that hides what it talks about goes to the bottom (`CUT[part]['box']`).

## Traps

- **A second scene at a place already visited** (02C at Igros after 01A): its `STORY` entry counts only once its own flag shows it
  (`worldmap.c` `story`). Without that the party could not leave Igros after 01A: `map-test` walks both ways, keep it so.
- **The headless walk's hand** (`ti3ds_ram.HAND`): a place on the way catches it (Lenalia, before Fovoham). Go round it, and give the
  way from each field where a random battle can stop the party.
- **`fftscn_pc` does not follow the `.inc` files**: `make -B`, or the film shows yesterday's code.
- **A film of ti3ds can show the two greys swapped for 0.3 s**: TiEmu's guess of the light and dark planes over a
  window of 16 copies (`gscales.c`), not the game. Judge greys on `scene_film.py`'s film.
- **A scene right after another**: the finished one's text stays in memory while the next loads; the sound
  layer named its tune again (`audio_screens.c`, `past`). Walk the pair, not the scene alone.
- **A cinematic's end is a fade like any other**: look at the last 10 frames too, not only the first.
- A WATER step comes before the PLAY; its glint rows count from the picture's top, not the screen's.
- Matching a TI box to a PS1 line by its first words must go forward only: short lines repeat (`......`).
