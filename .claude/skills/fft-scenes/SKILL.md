---
name: fft-scenes
description: Rip and play Final Fantasy Tactics' story scenes (cutscenes, cinematics, dialogue scenes) on the TI from the PS1 game itself - read positions, side, depth order, riders, blows and camera from the running original, keep fixed shots, cut dead time, rip glued bodies as one picture, compare the PS1 and TI films, pack a scene for its chapter. Use when ripping, reviewing or fixing a story scene or its poses, when someone in a scene is misplaced, turned the wrong way or badly glued, when the scene camera moves too much, or when the storage of scenes or battle views by columns is concerned.
---

# FFT story scenes

How a scene goes from the disc to the TI, with the user's rules and the traps met on chapter I
(17 scenes and two events of 003, 2026-12-22 and 23). The reference, with every number:
`games/fft/studio/SCENE_STUDIO.md`. How the bytes are stored, scenes and battle views:
[references/column-storage.md](references/column-storage.md).

## STEP 0, before any rip: what does the game already hold?

**Run it before drawing, recording or announcing anything** (the user, 2026-12-28, after the mill was stored twice: « faut
que tu fasses ces checks là avant »). `fft-scenes gates S` starts with it too:

```sh
fft-scenes owned S            # or map:N, before a battle map
```

| It says | Then |
|---|---|
| a battle is fought on the map | show its views in place: 0 byte, scrolls and turns for free. Never a picture |
| that battle is not in the package yet | rip the battle first |
| another scene shows the map, in the game or later | **same view, trim, outline and window for both**: `scenes.linked` stores one picture (`OPENING`'s `frame` moves a scene onto the other's rows) |
| nothing | a picture of its own |

- Same question for **bodies, poses, portraits and texts**: the build lists what is new; the battle's walk and stances cost 0,
  `tools/pose_doubles.py` finds the same gesture stored twice.
- Announce the weight **after** this, shared parts counted once, and say what lends them.
- The build refuses a double: `scenes.py` stops on two pictures of one map and view, `scene_stage.battle_view` on a copy of
  a battle's map. What it cost before: 3.5 KB (Dorter in 021), 4 KB (Mandalia in 018), 5.6 KB (the mill, 044 and 04c).

## The method: read the game, do not guess

1. **The decompilation first** (`sources/fft_decomp`, local): it names the field that holds what
   you are about to deduce from a picture.
2. **Then the running original**: `fft-scenes record S` plays the scene headless and writes, for
   every snapshot (`cast.json`), what the game draws each actor with: screen place, depth, mirror,
   rider and mount link, weapon layers, and the camera with its yaw and zoom.
3. **The TI takes those values.** Side, order and place worked out again from the facing and the
   tile were wrong on 2,344 of 120,849 recorded sprites; the game's own tables leave 260.

A picture is the last check, never the source.

## The user's rules

- **The look follows [fft-visual-design](../fft-visual-design/SKILL.md)**: edges on every view, the main objects outlined, both
  mandatory; the secondary ones are proposed. Read it before drawing a scene.
- **A fade is full black in greys** (same skill, "Transitions"), never the dotted one, and **only where the original
  fades** (the user, 2027-01-01: « Ne pas rajouter des fondus quand il y en a pas »): an event has one, at its end.
  One exception (the user, 2026-12-28): **between two views of a battle map, the short low-poly turn**, drawn live by the
  battle's own code, one angle a quarter turn (scenes only: a battle's rotation keeps its three): [scene-to-game.md](references/scene-to-game.md) "A scene that turns".
- **A scene on a battle map turns and scrolls, for free** (2026-12-28): its four views are in the package, no picture to
  store; check first whether the scene's map is fought on (`fft-visual-design`). It takes the PS1's, in
  the PS1's order (`cast.json` `yaw`: view = (1 - (yaw - 512) / 1024) mod 4), and scrolls between its groups of people.
  The camera rests during a conversation; it moves between lines. List the shots (view, from, to) before anything else.
- **One view for a scene on its own map**, the PS1's: the one held the longest. 001 keeps view 1.
- **Who does not move stands on both feet** (the user, 2027-01-01), never on a step of the walk: `scene_stage.standing` does it
  from the record. Nameless speakers have their portrait and a number (skill `fft-battle-dialogues`).
- **Fixed shots**: « il faut que ce soit fixe ». The window does not move around a dialogue; a box
  hiding someone at the top is an acceptable price, a small move is not. Chapter I went from 525
  moves to 10.
- **Dead time is cut**: the black before the first picture, a silence over 2 s where nothing moves.
  After a narration card, the camera goes at once to where the PS1's comes to rest.
- **The scene keeps its opening move**: a PS1 camera that comes down on the stage before the first
  line does so on the TI too, at the PS1's length (001: 8 s). The fixed shots start after it.
- **Who waits in another room stays unseen until they come in** (« ça casse l'effet de surprise », 02C's Larg): automatic,
  `scene_stage.waiting` leaves out whoever the scenery hides, before the entrance and after the exit, at the packing (the
  shipped records too) and in the pilot. The window goes to an entrance (`ENTER`): nobody comes in headless.
- **People carried, hugged or riding are one picture**, one outline around the whole.
- **A blow is one picture**: bearer, blade and trail.
- **Swords show, and a mortal blow flashes** (the user, 2026-12-28: « dans les scènes cinématiques rends bien
  visibles les épées et essaie de mettre un flash quand un coup d'épée mortel intervient »), in every scene:
  - a blade the PS1 draws inside the body comes out as a black line: give its two ends, tip and guard, in
    `manifest/scene_blades.json` (sheet, pose, source pixels from the feet) and it is drawn white, **one pixel wide,
    pointed** (two read as a club), ringed in black. Drawn, held, planted, and **left on the floor** by whoever falls;
  - the flash is `CUT[scene]['flash'] = (seconds,)`, the moment the blade goes in: the PS1 film's brightness peak
    gives it. Four frames, two of them two greys lighter, two one grey lighter (`scene.c` `scene_flash`);
  - two bodies in contact: the one the PS1 draws in front goes in `front`; a gesture that carries the action (blade
    raised, planted, the body down) goes in `keep`, what it replaces in `sub`. Check on film, frame by frame: no
    piece of a body missing or astray for one frame.
  - The nine lessons of the first fight done this way: [scene-to-game.md](references/scene-to-game.md) "A fight in a small room".
- **A scene on a map that is also fought on shows the map Studio's rip.** The scene decides view,
  frame and camera only: no trim, no look of its own.
- **Poses**: the base look is approved first, then Claude makes the poses the scenes really draw and
  presents one batch. No picture ships, or is drawn in a film, before the user has approved it.
- **Few frames per movement** (2026-12-26): keep its first and last pictures, drop the ones in between, and
  take a frame another animation already ships when it is close enough. Say what was dropped, and the bytes.
- **An action the game already animates plays that animation** (the user, 2026-12-28, on the Academy's knight who
  slid away: « quand on a déjà des animations qui modélisent une action, bah autant utiliser »). The walk first:
  the battle's five pictures a side are in the common banks for most bodies, so it costs no picture; whoever moves
  in a beat wears it (`scene_stage.walking`, `scene.c` plays the cycle) and stands on its middle picture. The
  frame economy above never takes a step out. Before showing: is it the same gesture as the PS1's in this scene,
  and does it look good on the film? If not, say so and propose the scene's own pictures.
- **Nobody jumps or appears on a line**: a beat with a line places at once, so whoever walks to his place gets a
  walking beat before it (0.8 px a tick, 1.1 at most), and enters by the edge the PS1 uses.
- **People walk slowly in the scenes** (the user, 2026-12-29, on 02C's Larg: « il semble marcher super excité », « dans
  les scènes les gens se déplacent lentement en général »): a cycle of steps takes ~1 s there, against 0.5 s in battle.
  `scene_stage.walking` gives the slow cycle to everybody and holds a rushed beat longer; only the sheets of the record's
  `run` list run (animations 0x18-0x1B in the PS1's trace: `scenepilot_ti.record` fills it in).
- **Loading may be slow** (0.8 s at most today), and brief peaks near 400k cycles are accepted.
  Battles keep their budget.
- Effects stay frozen until chapter I is done; the forced rain and snow are still missing in the
  scene player, and the user asked for them.

## The steps

```sh
export PATH=$PWD/tools/bin:$PATH
fft-scenes gates S                       # view, characters, poses: what is not approved yet
fft-scenes variants S sheet.png          # MANDATORY: the user picks the look (lines x tones) before anything below
fft-scenes record S                      # the PS1 film and its trace
fft-scenes camera S                      # the script's shots
PY=tools/pyenv/bin/python
$PY games/fft/studio/scenepilot.py S     # the placement from the trace, with its checks
$PY games/fft/studio/scenepilot_ti.py S  # the same through the real player (then play, measure, compare, gifs)
$PY games/fft/studio/scenebatch.py 1     # a whole chapter; --scenes 003@6,035 ; --all-groups
```

### The scroll

- **Automatic**: the window follows the PS1's camera from the trace (`frame_windows`, `settles`),
  the picture is the rectangle it travels, a blank sky above it is not stored. Nothing to set.
- **By hand, one line in `scenepilot.OPENING`**: an opening the PS1 plays zoomed or turning
  (the TI has neither). Give the rows to come down, the TI frames per row, the PS1 pictures it
  stands for, and a trim that keeps the walls whole up there. How to tell: lay out the film's pictures before the first
  line; a camera whose zoom or yaw changes there needs it. Rows in multiples of 8.
- **Exaggerate the vertical moves** (the user, 2026-12-28: the screen is smaller): where the PS1's camera comes down, start
  higher than it does, above the whole map, in the white; where it climbs, go on until the map is out of sight.
  Never lower than the stage. The white rows are free (`PIC_SKY`, 248 at most); an `OPENING` line does both ways.
- Check above the stage at full height first: a near wall cut low leaves its cornice in mid-air (the trim's `tops`).
- **The way out is automatic too** (`Stage.leaves`): after the last line the window climbs to the sky, or goes
  down, as the PS1's camera does. A zoom out becomes a climb: the user's rule.
- Do not look for never-shown parts to strip: 0.6 % measured (SCENE_STUDIO.md, "Storage").

### Into the game, once the user has approved the film

**The whole order of work, the weights to announce and the traps: [references/scene-to-game.md](references/scene-to-game.md).**
Its film beside the PS1, line by line: `tools/scene_film.py SET SID OUT_DIR`.

```sh
$PY games/fft/studio/scenepilot_ti.py S record    # manifest/scenes/stages/S.json: numbers only, committed
```

Then its set in `tools/scenes.py` (001's `opening()` is the model: `scene_stage.compiled`), its rule in the
Makefile, its variables and step in `campaign/packages/chapter-NN.json`, `test_scene.c`. No picture
or text goes in git: they come from the disc at build time. Several scenes share one pose bank
(`ffsr`) and the variables `ffsa` (sixteen scenes, full) then `ffsb`: add the scene to `scenes.py` `CHAPTER` (the Makefile finds its record); its step is 16 + its rank.
A film nobody has put in the package is not in the game: say so when showing it.

`003@6` is event 6 of scene 003, played as a scene of its own. Output goes to `x/studio/scenes/`:
local, disc-derived, never committed. Show the user PS1 and TI films side by side, then a sheet of
the new pictures to approve.

| File (`games/fft/`) | What it holds |
|---|---|
| `studio/scenestudio.py` | records, films, `ps1_actors` and `ps1_arms` (what the game draws), `scene_picture` |
| `studio/scenepilot.py` | the stage: `tracks`, `seen_from`, `shots`, `stills`, `settles` |
| `studio/scenegroups.py` | glued bodies and blows as one picture |
| `studio/scenepilot_ti.py`, `scenebatch.py` | the build for the real player, the comparison, a chapter |
| `tools/scene_picture.py`, `tools/scene_pack.py` | the picture's recipe, the shipped layout |
| `tools/scene_stage.py`, `manifest/scenes/stages/` | a scene of the package from its stage record |
| `tools/scene_film.py` | a shipped scene's film from the real player, beside the PS1's |
| `campaign/scene.c`, `beats.inc` | the player on the calculator |

## When a scene starts: look it up, never guess

**A new step also ships what its event opens in the towns** (column "Opens in the towns": shop tier, rumours).
[references/story-triggers.md](references/story-triggers.md) lists the 145 scenes and story battles of the
four chapters in order, with what starts each one and what the TI plays today. **Read its row before wiring a
scene, and the row before and after it**: the scenes between two battles are the ones that get forgotten
(00D, Ramza's father, was: the map went straight from Gariland to Mandalia).

- **Leaving a place** (seven story steps: 00D, 094, 0A6, 0AD, 0E1, 0FE, 1AC): confirming any destination plays the
  scene instead of the journey, and the map comes back where the party stood. **Arriving** is the common case.
  Some start from a line of the place's own menu. The others follow the one before at once.
- On the TI: a `from_map` step in `campaign/packages/chapter-NN.json` and a row in `tools/world_assets.py` `STORY`
  (a place can have several, in the story's order). `worldmap.c` starts a waiting scene on leaving, a battle on
  arriving or ENTER; its point pulses from the moment it is unveiled until its flag is set.
- A scene or battle that enters a package: update the `TI` table of `tools/story_triggers.py`, run it, commit
  the table. Those marked **waiting** are the next ones owed.

### What the world map unveils: the disc's roads, in its order

The user, 2027-01-01: after Gariland the original draws the road to Mandalia, then the road to Igros; we showed the first only.
Each step of the story has its list in the map's own scripts (`DRAW_PATH` 0x20, `DRAW_LOCATION` 0x22, guarded by the
story counter): [references/story-triggers.md](references/story-triggers.md) prints it per chapter, "The map unveils".

- The first time the map is seen after that step, each road is drawn from its start to its end, its place appears,
  then the next road; the view follows, and comes back to the party. ENTER shows it all at once.
- **A place shows as soon as the disc says so, often well before its story waits there** (Zeakden, from Igros).
  Its `STORY` row in `tools/world_assets.py` says only when the story waits; `reveals()` reads the rest from the disc.
- **Every place unveiled stays red until its own story is over**, all of them at once (Mandalia and Igros together
  after Gariland; Lenalia, Fovoham and Zeakden too): script variable 0x267 + place, 0 until its first event is done
  (`wldcore_map_color_and_draw_dots`), then blue for a town, green for a field. On the TI red = the ball whose inside
  goes through the greys (`worldmap.c` `place_kind`). The original never turns a town red again for a later visit
  in Chapter I (Igros after Zeklaus); ours pulses there too, since the story waits.
- **A road not in the list is closed**, even between two places on the map: Igros to Zeakden has its own road, which
  would jump over Lenalia and Fovoham. It opens with Chapter II.
- A new chapter: add its steps to `REVEAL_FLAG` (story counter -> our flag + 1). `map-test` plays every step.

## White names over a dark picture

The user, 2027-01-01, on the father's death: « The end of the 50 Year War / The Beoulve Residence. » was missing.
It is `SHOW_MAP_TITLE` (op 0x91): the map's name as a picture, `EVENT/MAPTITLE.BIN`, entry map - 1, after the narration
and before the picture lights up. **Eight events only in the whole game**: 008 and 00E in Chapter I, then 09A, 0C9,
0CB, 0FF, 12C, 14B. The chapter's own name before it at the Academy is `SHOW_GRAPHIC 1` (op 0x7D).

- On the TI: the stage record's `narration` (how many beats are said over the dark picture) and a row in `PLACES`
  (`tools/scenes.py`), its words in `tools/shared_font_assets.py` `TEXTS`.
- `tools/story_faithful.py` fails when a scene in the game has the op and no row.

## Face to face: propose, never decide

`scenepilot_ti.py S` lists in `build.json` (`splits`) the lines whose two speakers the PS1 shows together but the
TI's 160x100 cannot. Show them to the user, who picks normal or face to face per scene (`staging`,
web or 3DS). Never for a shot and reverse shot the PS1 cuts between. On map beats the scene's
record turns it on; a cinematic scene takes a `split` in its stage record (01C): `campaign/FACE_TO_FACE.md`.
**Exception, decided (2026-12-28)**: lines said on the battlefield by two people far apart, whom one camera
would visit in turn, take `"split": true` in `encounters.json`; the camera never goes back and forth.

## Checks

- **Before showing any film: the list in [references/film-checks.md](references/film-checks.md)** (hidden people, entrances, angle, gestures, ends).
- `make -C games/fft/campaign scene-test scene-pack-test`; the player's films: PC = 68000 checksums.
- `scenepilot.checks`: in the frame, not hidden, not under the box; tile, facing and pose as the PS1.
- A storage change: the films stay the same **pixel for pixel**, before and after.
- `ps1_actors` or the trace changed: record the scenes again, an old `cast.json` lacks the field.

## Traps

- **A TI sprite is 16 pixels wide**: glued bodies are laid out at the source's size, converted
  together, then cut in strips. Converted one by one, each rounded alone, they came apart.
- A rider's frame is the SHP's **second** table, cut at the legs (`units.shp_frames(low=True)`).
- An event gesture has one side only: a glued picture holds only in the PS1's view.
- The weapon is not in its bearer's body: the game draws it as layers of its own.
- An actor's place adds up several fields (+0x40, script +0x50, event +0x60).
- A walk cycle on the spot is someone standing: show the next standing pose.
- An actor id reused by another sheet is another person.
- The stage opens when the PS1's picture lights up, or people pop in in the dark.
- The film jumps to the scenario with Ramza alone: a guest's line can be missing.
- A walker between two tiles takes the depth of the nearer one (`scene_stage.walking`): the far one's hid the
  lady-in-waiting behind the pews (001, 2027-01-01). A step followed by a PLAY puts its people down first
  (`campaign/scene.c` `next_step`), else one picture shows half of them.
- Do not flip the view in record 001 by hand: the shipped opening is built from it.

## State (2027-01-01)

In the game, from their stage records: 001, 00D, 018, 01A, 01C (its water moving), 021 (its rain), 025, 02A, 02C, 033, 035, 037, 039, 03B, 044, 04C, 04E's opening (Fort Zeakden in the snow), 059 (the chapter's last: blasts, shake, the burning fort). The other scenes of chapter I
play as films and were reviewed; they enter one by one, with the user.
**A scene on a map that is fought on carries no picture**: the player reads the battle's own view (018, 021, 033, 03B, 04E).
**Lines said on the battlefield itself**, before, during or after the fight: skill `fft-battle-dialogues`.
