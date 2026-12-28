# The Scene Studio: ripping story scenes, PS1 against TI on one timeline (plan and state)

What the user asked (2026-12-19): rip the story scenes the way the map Studio rips battle
maps. A **map step** first: choose the one view the scene needs (Igros: one view), rip the
scene map for that view only, the source's useless surroundings trimmed. Then a **scene
player**: the PS1 original on the left, the TI rendering on the right, played automatically
with a dialogue validation every 0.5 s, on a **timeline** of the scene so any moment can be
seen on both sides, with **notes** like the map Studio's. Then the same on the 3DS, as its
own sub-menu next to the map Studio's.

Every decision, approval and note the user makes here is also a line of the shared decision
ledger (`DECISION_LEDGER.md`, `fft-studio ledger`), written by `scenes.decide` / `set_state` /
`annotate`: what Claude learns the user's choices from.

Contracts this follows: `../STUDIO_PLAN.md` section 7 (the automaton: the original and the
port, frame against frame), section 8 (scene format, B1 expected), P5 and "Scene maps: a
Scene Studio, not the map ripper" (one orientation = the scene camera, surroundings trimmed,
cinematic mode; scene maps stay out of the combat list via `catalog.COMBAT`, and open from the Scènes one).

## How to run it

```sh
fft-studio serve                 # http://<PC>:8091/scenes/ (the four Studios, hub.py)
fft-scenes serve                 # the Scene Studio alone, http://<PC>:8093/
fft-scenes list --chapter 1      # census scenes and battles: PS1 film, TI side, notes
fft-scenes record 001            # both films again: PS1 ~15 s, TI ~40 s
fft-scenes timeline 001          # the lines of both sides, matched
fft-scenes notes | reply 001 ID "..." [--done]
fft-scenes decide 001 view 2     # Claude's proposals (the user approves on the page)
fft-scenes rip 001               # the one-view picture, measured
fft-scenes push-3ds [S...]       # the console's "Studio scènes": list, films, words (only what changed)
fft-scenes sync-3ds              # pull the console's notes and decisions, push again when a record changes
```

Code: `studio/scenestudio.py` (catalogue, records, films, timeline, map step, rip),
`studio/sceneserver.py` (HTTP), `studio/web/scenes.html` (the page, no build step, no
CDN), `tools/bin/fft-scenes` (CLI), `studio/test_scenes.py` (in `make studio-test`),
`studio/scenetds.py` (the 3DS client, PC side) and `tools/ti3ds/src/studio_scn.inc` (the console).

### On the 3DS (M3)

The console cannot run the PS1, so the PC sends films: per filmed scene one PS1 picture in
five (6 a second; sparser when the film is long, the chapel gets one in seven) plus each
line's finished picture (the one before the A press that closes it), at most 400, as FXC1
(one palette, XOR'd frames); the TI film whole at its own rate (FXA1, every stride-th frame
when over 1200: 4 KB a frame in the console's RAM, the chapel's 589 all sent) with the
timeline's anchors, so the console takes the TI frame from its clock and plays it smoothly
between the PS1 samples (2026-12-20, Azahar: the chapel's TI 9 frames a second where the
original moves, was 3; app at 58-60 fps); a text with the clock, the lines, the map
decisions, the gates, why there is no TI film yet (`scenes.ti_why`: the missing gates, or
the record command; the web client says the same) and the notes. The API's state gives
`ps1_fps` and `ti_fps`, the frames drawn in the last second. List: a long press on up/down
scrolls fast (`list_step` in `studio_rep.inc`, for every Studio list). Player: PS1 on the
top screen beside the current line (speaker, text, TI same / different / absent), TI x2
below, a timeline of the lines and notes. A play / pause,
L/R line by line, d-pad one sample, touch the bar to seek, X a report at this moment (the
Studios' shared reporter, `tools/ti3ds/src/studio_rep.inc`: the bottom screen shows the TI or,
reduced, the PS1 picture; a tap pins a point, a stroke outlines a zone; its kind -- mal placé,
mauvaise pose, mauvais sprite, mauvais moment, texte, cadrage, autre -- then ✎ or the micro;
the PC reads it with `studio/reports.py` into the note's `report`: kind, x, y, region),
Y the scene's page: its map decisions (A approves, X refuses a proposal; approving a
default makes it the user's), the dialogues' staging (left/right, then A) and the notes with Claude's replies; Y there
opens the « Recadrage » page (see "The default crop of the scene maps"). What the console writes
(the Studios' one outbox, studio/out/, "studio": "scenes") becomes the user's own in the record, as on the web page; `sync-3ds`
pushes the record again so the console shows the replies. Claude's QA without the command
grid: `POST /studio?act=scn&scene=S&do=line+|line-|play|page|note:TEXT|report|report:TEXT|approve:KEY|reject:KEY|crop|crop:K:D|crop-save|crop-reset|outline|outline:R:D|outline-save`
(Azahar, a test gateway). On the console: the « Studios » command, then « Scènes ».

Records `manifest/scenes/SSS.json` (`FFT_STUDIO_SCENE_1`, not committed while the scene is
being reviewed, committed when it ships, like the map records); films and rips under `x/studio/scenes/SSS/` (local:
disc-derived); events `x/studio/scenes/events.jsonl`.

**Everything ripped is reproduced by the ISO extractor** (the user's rule, 2026-12-19: what
we rip must be expressed so that our extractor produces it). The Studio decides; it never
ships a file. A scene ships when its record is committed (`manifest/scenes/SSS.json`, its
approved decisions: view, trim, frame, then beats) and a generator run by
`make -C games/fft from-iso` reads it and writes the data file with the shared recipe
(`tools/scene_picture.py` for the picture); `x/studio/scenes/SSS/rip/` is only the
Studio's preview and measure. A shipped file that changes moves `manifest/golden.json`
(re-recorded by the merge gate for the files its build moves, from-iso nightly:
`campaign/MERGE_GATE.md`). Today:

| Scene | Shipped file | Reproduced from the ISO by | Reads the record? |
|---|---|---|---|
| 001 chapel | `opening/data/ffs0.bin`, `ffsq.bin` | `tools/scene_stage.py` from `manifest/scenes/stages/001.json` (in `from-iso`) | yes: `manifest/scenes/001.json` (committed); view 1 for the whole scene since 2026-12-23 (the user), its people placed by `scenecrop.screen` and `scenepilot.seen_from`; a change of 001's view, trim or frame rebuilds the opening's assets |
| 01c Igros | none (M2b) | M2b's scene generator, from a committed 01c.json | M2b ships nothing that the generator does not build |

## How each side is played

**PS1: emulation, not a re-decoding** (decided 2026-12-19, user's question). The pinned
headless core (`psxrun.py`, pcsx_rearmed, the one `make from-iso` uses) boots cold and jumps
straight into the scenario: `CURRENT_EVENT = scenario - 1`, `NEXT_SCENARIO = 1` written
until the scenario loader moves (`attack_load_scenario_conditionals` adds one; the oracle's
Academy jump). No save state needed. CIRCLE is pressed every 0.5 s (30 frames) while a message
box is open (`g_battle_menu_window_buffers[6]` at 0x8016e43c, `active` and `message_id`,
fft_decomp `menu.h`); a picture is kept every 2 frames (30 a second, JPEG). A line = a new
(event, message) in an active window; its text comes from the disc (`story_text.message`).
The original is the truth: its 3D camera, walking and timings are recorded, not guessed.
Re-decoding the event script (~130 opcodes) is for the TI side (the extractor, M2), judged
against this film.

**TI: the shipped scene player on the PC.** `fftscn_pc` (the same `scene.c` / `beats.inc`
as the calculator's `fftscn`), headless, `--film` (rt_sdl: every frame, 2 bits a pixel).
ENTER is pressed every 0.5 s (16 frames) **only while a line is open**, like the PS1 side:
the presses are found a run at a time from the PC-only log line `dlg FRAME BEAT
SPEAKER|TEXT` (`beats.inc`, `tilog`, `#ifndef __m68k__`: no TI byte), then one run films.

**Timeline.** The PS1 film is the clock. Lines both sides open (same event and message;
the TI beat -> event/message from the scene set's `story.json`) are anchors; between two
anchors the TI frame follows linearly. Notes carry the PS1 picture index, a side (PS1, TI,
both, map) and the line.

## Before a scene is ripped: three gates (the user, 2026-12-19)

A cinematic is ripped only once its preconditions are approved, each by the user in a tool;
the rip itself then adapts the original (simplified against the PS1), it does not copy it.

1. **The view.** The map step (this Studio, close to the map ripper): which view the scene
   keeps (usually one), its trim and its frame. No camera rotation on the TI: where the
   original turns or travels, the scene scrolls (the frame's pan). Approved in the record.
2. **The characters.** Every person in the scene's cast (M2a's sheets) is ripped and
   approved in the Sprite Studio (`fft-sprites`, port 8096: one canonical body per person,
   `manifest/sprites/`), with a portrait for each speaker.
3. **The poses.** Every pose the scene plays is ripped and approved in the Sprite Studio
   (its scene poses: how many scenes use it, kept or dropped).

The Studio shows the three gates per scene (green / missing, with a link to the tool that
closes each) and refuses to start the scene rip until all three are green.

How each gate is read (`scenes.gates`, `GET /api/scenes/S/gates`, `fft-scenes gates S`,
exit 1 while one is missing; the bar above every tab of the page):
- view: `view`, `trim` and `frame` approved and not a default;
- characters: the persons of the scene are the Sprite Studio's census of the scenario's
  event scripts (`scene_poses.uses`: every UnitAnim, WalkToAnim, UnitAnimRotate; event
  extras on a borrowed body left out, as that Studio does), each with its **look approved**
  in its record (`manifest/sprites/<person>.json`); a sheet the Sprite Studio does not know,
  a use with no sheet and a body it does not open yet (non-human: chocobo...) are missing.
  An animation played on unit 0 is played by every unit there is: in a scene it counts for
  the people the PS1 film shows (the ENTD without a film), in a battle for nobody;
- poses: each pose those animations show (battle SEQ frames of the person's canonical
  body, or `E<bank>:<frame>` of an EVTCHR bank) with a verdict, kept or dropped,
  **approved** there; a gesture whose EVTCHR bank is unknown is missing.
Without the Sprite Studio in the tree its two gates say "unavailable". With it (main since
3258b9e): 001 has 7 persons and 75 poses, 01c 6 and 69, Orbonne's battle 003 9 and 79,
none approved yet; the whole catalogue, 120 entries, 471 person entries and 3,998 poses,
gated in ~9 s with no failure. Speakers' portraits are not a gate yet: they come
with the Sprite Studio's portrait milestone (SP). Only then:
beats, timing and the simplifications, as decisions in the record (M5), rebuilt by a
`from-iso` generator.

## Milestones

| | Milestone | State |
|---|---|---|
| **M1** | Orbonne chapel (scenario 001, events 1-2, map 62): map step (four views PS1/TI, the view to rip, trim, TI frame), one-view rip measured; PS1 film headless; TI film; timeline; notes both ways (web, CLI) | **done 2026-12-19** |
| M2a | Actors in the PS1 film: the actor table (`opening_scene_oracle.actors`) at each line and every 0.5 s (`cast.json`; every 0.1 s when an actor appears, leaves or crosses a tile, `PS1_MOVE`), the sheets named from the disc (`units.sheet_table`), the player's "Acteurs (PS1)" panel | **done 2026-12-19** |
| M2c | The rip gains its two coverage-depth layers and becomes the scene set's picture: one recipe (`tools/scene_picture.py`, the shipped chapel's), and the round-trip: the chapel's `ffoch` rebuilt from the record, byte for byte | **done 2026-12-19** |
| M2g | The three gates in the Studio: per scene the view (approved record), the characters and the poses (read from the Sprite Studio's approved records; its scene-pose census lists which scene uses which pose), green / missing with links; the scene rip refused until all are green | **done 2026-12-19** (live once the Sprite Studio is merged) |
| M2b | Igros citadel (01c, events 0x1C/0x1D, map 9, view 2), once its three gates are green: the scene extractor's first piece, a generator in `from-iso` reading the committed record. Beats from the PS1 film (M2a's actors at each line: tiles, facings, poses; speakers and their portraits; text from the disc) on the ripped view (M2c's picture) with Igros's water kept (the user, 2026-12-21): `ffs3`'s falls as swaying white ropes and its still water with the chapel's glints (WATERFALL.md, picked 2026-12-06; masks read from the disc by `tools/igros_scene.py`, which the generator reuses), all three falls inside the proposed frame (x 128, y 48), the palette to settle at the rip (the scene recipe's 25/55/82 against the C2 10/34/65 picked for Igros); played by `fftscn_pc` so the timeline gets its TI side. Starts only when `fft-scenes gates 01c` passes: Algus, Zalbag, Alma, Teta, Ramza and Delita with their looks and poses approved in the Sprite Studio, and their portraits (none on the TI yet) | next, gated |
| M3 | 3DS sub-menu "Studio scènes" (PS1 top, TI bottom, L/R line by line, timeline scrub, notes, map decisions, sync with the web client): player, notes and decisions done and checked in Azahar (2026-12-19, see "On the 3DS"); opened from the « Studios » chooser (« Scènes ») | done |
| M4 | The automaton of STUDIO_PLAN section 7: per anchor, speaker and text equal, the same actors, tiles and facings through the documented world-to-screen convention; a failure names the anchor and the field; the reel; the regression check of an approved scene | planned |
| M5 | Editing in the Studio: beat timing, pan, actor positions as decisions with apply/undo; opens the scene format benchmark (B0 / B1 / A / C, SCENE_FORMAT_AUDIT) | planned |
| M6 | Chapter I's scene rooms (9) through the Studio, then II-IV with their packs | planned |

## M1: what was measured (2026-12-19)

| What | Number |
|---|---|
| PS1 film, chapel (boot + jump + scene) | 5,321 frames in ~13 s; 2,656 pictures, 53 MB (JPEG, local) |
| PS1 film, Igros citadel (probe, not yet a Studio scene) | 8,264 frames in 15 s, 66 window changes |
| TI film, chapel | 589 frames (18.4 s at 32 Hz), 20 lines, 27 presses, 28 runs, ~40 s (PNG writing) |
| Lines matched | 20 / 20 (event 2, messages 0-19); 22 anchors with both ends |
| Scene length, same 0.5 s presses | PS1 88.5 s, TI 18.4 s: the TI chains its lines without the original's walking pauses (a pacing point for the user's review, not a bug of the tool) |
| Rip, view 2, trim walls 2 / hmax 9, frame 160x100 at (88, 121) | 2,903 bytes ZX0 (4,000 raw colour planes), 13,332 trimmed pixels |
| M2a: actors, chapel 001 | 20 / 20 lines equal to `x/opening/choreography/scene-02.json` (tile, height, facing, pose; off-map entries such as sheet 79 left out) |
| M2a: actors, Igros 01c | 36 lines, 313 snapshots; film 8,299 frames in ~26-31 s (the table copied once a snapshot: per-byte reads took 41 s) |
| M2c: rip of 001, view 1, trim walls [0, 4] / hmax 9, 224x100 at (48, 40) | 5,817 bytes ZX0 (16,800 raw, six planes): `opening/data/ffoch.bin` byte for byte (view 2, until 2026-12-23: 4,182) |
| M2c: rip of 01c, view 2, default trim and frame, 160x100 at (104, 52) | 4,468 bytes ZX0 (12,000 raw, six planes); ~5 s |

The trim of 001 is the shipped chapel's (`opening_assets.map_assets`: the near wall cut on
four tiles, nothing above height 9), a decision (`extract.trimmed`, read by
`shipped_polygons`; `None` for every combat map, so nothing else moves). A scene view is the
whole canvas, not a battle view's `SC_HMAX` window: the 100-row TI frame is the window.

`walls` is one count for both camera sides or a pair `[left, right]` (the screen's left is
the view's u axis, its right w); a wall standing on the row line itself is cut, which leaves
the chapel's set unchanged (594 polygons). The page and the 3DS show both sides.

### The default crop of the scene maps (proposals, 2026-12-21)

The original zooms on the middle of a room; drawn whole, many scene maps show only the
walls around it. Every scene of the 31 scene maps (`catalog.scene_maps()`, 001 excluded:
shipped by hand) got a proposed trim and frame, never approved:
- the actors' tiles: the PS1 film's (`cast.json`) when the scene is filmed, else the
  scenario's ENTD start tiles (present units; on the filmed scenes they match the film's);
- interiors (19 maps): `walls` cut up to the row in front of the actors on each side,
  `hmax` their highest floor + 6 (ceilings and beams); exteriors (12): nothing cut;
- the 160x100 frame centred on the actors (their feet, raised 12 rows), on the canvas the
  trim gives.
A map is an interior when most of its actors are hidden from the camera in the untrimmed
view (one probe a unit, 10 rows above its tile); that probe missed five interiors
(maps 94, 14, 8, 95, 18) and wrongly cut one exterior (115), classed by hand. Before/after
sheets: `x/studio/scenes/recadrage/`.
The user found the first proposals' cut walls leaving their flat tops, beams, sills and
upper floors floating in mid-air (Lesalia, Lionel, Bethla, Yardow, Zeltennia, the windmill):
a trim with `caps` (every default and console crop) also drops, on the cut rows, whatever
stands more than one unit above its tile's lowest polygon (`extract.trimmed`); the shipped
chapel's trim has none and its picture is unchanged, byte for byte.
`studio/scenecrop.py` keeps that rule (`measure`: the actors, how many are hidden, inside or
out, the crop it proposes; `FORCED` the maps classed by hand) for the console's « Recadrage »
page (2026-12-21): Y on a scene's page opens it, the source colours around the frame on top
(actors ringed, the frame outlined, those measures in words) and the TI window below.
Left/right picks a setting (cut, walls left and right, height, frame x and y), up/down
changes it; a quarter of a second after the last press the console asks the PC for a
preview (`"type": "crop"`), answered in the pull that reads it (`S.crop.fxc`, `.fxa`, `.txt`).
A records trim and frame together as the user's (`"type": "set"`), X goes back to the crop
proposed or in force.
Prerendered (2026-12-21, the user: the HTTP exchanges and the waits, not the rendering,
were most of the 3 to 4.5 s a step): the scene's page warms its crop (`"type": "warm"`);
while a crop page is open the loop turns the scenes every 0.25 s and a thread renders the
crop shown and its neighbours (each setting a step either way, the step just taken first)
into `scenetds.PREVIEWS`; a burst honours its last request only (`*-crop.json`, the older
ones deleted unread); an answer is three PUTs, no index. Measured on 00d in Azahar (the real
console answers HTTP as fast, ~0.1 s a request): opening 14 s to 1.8 s, a step's median
3.3 s to 1.8 s (most of it the 97 KB source picture's PUT and the outbox listing).

### Scenes on a battle map take the battle rip's picture (the user, 2026-12-21)

A scene whose map is also fought on (17 scenes on 15 maps: Mandalia Plains 018 and 03b,
Thieves Fort 033, Fort Zeakden 059, Orbonne 074 and 0f8, Zirekile Falls 089, Lionel's gate
09b, Goland 0d0, Lesalia's back gate 0e6, the book storage 0e8, Dorter 0fa, Grog Hill 103,
Riovanes's roof 127 and inside 148, the church 15f, Limberry's cemetery 1aa) does not get its
own picture: it shows the look ripped and shipped by the map Studio for that map (one ripped
version per map), in the scene's view. The Scene Studio decides only the view, the frame and
the camera there; no trim (a battle map has none).
Done (2026-12-23): `scenestudio.scene_picture`, which every page, film and TI build draws from,
takes those maps' greys from `build.canvas_picture` (the map record's look in force, its water
baked: on the bank's rows, the bank's own pixels, checked against the shipped ffdv2 and ffqv2),
as soon as the map is `ripped`, `approved` or `shipped` in the map Studio; a look changed there
shows in the scene. The depth layers stay the scene's: same polygons, same projection. Before
the rip (059: map 49), the scene recipe's picture stands in and the pages say so; the scene's
view gate then waits for the map's approval. A trim or an outline is refused there. 02a is not
one of them: map 94 is only a scene map. Replayed by the real player with the rips: 018 335,268
cycles at most, 03b 322,800, 033 346,526, PC = TI.

### The look of a map only scenes use (2026-12-24)

The user: « J'aimerais pouvoir ripper la map / vue de la scène ». A scene map now opens in
the map Studio like a combat map (web: « Ripper la vue » in the Scènes list; 3DS: a second
touch in Cartes > Scènes, or the same button; « Ouvrir la scène » goes to the Scene Studio).
It opens on the view its scenes are seen from (`orientations` follows them), each view without
the walls all its scenes cut and the objects they take out, and blank outside what they show
(`frame`, or `frame.span` when the camera moves, 8 px of margin): `scenestudio.map_scenes`, a
proposal included, `extract.SCENE_TRIM`, `mapstudio.view_polys` / `unshown`. Two scenes on one
view: what either shows stays. `fft-scenes crop S...` proposes the final film's own view, walls
and window (`scenepilot.film_crop`): the user starts from the framing they approved in it. No depth budget, no Rip + test and no Livrer there: no battle.

The look the user sets there is the scenes' (`scene_picture.map_look`: neither the seed's C2
nor a proposal): each scene draws it with its own view, trim, outline and frame, its depth
unchanged. Until then a scene keeps the scene recipe's picture, byte for byte; undo gives it
back. The opening's builder reads the same rule (`opening_assets.py`, map 062's record).

`scenepilot_ti.py S publish` makes the real player's film (`play`) the TI film of the Studio's
pages and of the console; until 2026-12-24 they still showed Orbonne's first version.

### The scene camera, read from the script (2026-12-21)

The camera of a scene is not filmed: it is in the event script, read from the disc
(`studio/scenecam.py`, `fft-scenes camera S`). The instruction CAMERA (0x19) gives the point
looked at (x, z, y), tilt, yaw, roll, zoom and a frame count, 10000 keeping a component
(`battle_camera_thread.c`); the point is (x, y, z) / 4 world units, so tile x / 112, tile y
/ 112 and height level -z / 48. Projected with the TI scene's camera (`scenecrop.screen`), it
is where the TI window has to look. The TI only scrolls (the user: no zoom, no tilt; up,
down, left or right, a rotation rarely): every shot's point is a scroll target whatever its
zoom, and the summary gives the scrolls, how far across and down, and the yaw's turn for the
rare rotation. FOCUS (0x1f) aims a shot at a unit (its x, y, z are placeholders, counted,
not placed): only 1 of the 65 story scenes uses it; the battles follow their units with it.
The « Recadrage » page draws the shots' points as a yellow path on the source picture and
says the summary on its fourth line. Measured: 01c opens on Alma's group and pans to the
bridge, comes back halfway on Alma's « You came back »; 037 opens in the sky and scrolls
220 px down. Most scenes scroll vertically more than they pan (the opening descent); the
frame stays 160 or 224 x 100 until M5 decides the scrolls.

### The scene pilot: a scene from the PS1 trace (trial, 2026-12-22)

`studio/scenepilot.py S [VIEW] [--no-gif]` places a filmed scene from its replayed RAM
(`cast.json`); nothing ships. View: yaw Y -> (1 - (Y - 512) / 1024) mod 4 (INTERPRETATION:
chapel 3584 / view 2; 00d 4608 / view 1, as on the PS1). The record's approved crop, else the measured one; actors by `scenecrop.screen`, the PS1's mirror and order (below). Poses: the chapter's budget
(frame rule: first, last, held, every other frame; side GIFs take PS1 images by the cast's (i, f)). Checks: in frame, not hidden (depth),
not under the box, PS1 against TI (tile, facing, pose within 8 px); a unit never on the map is an
overlay; a still tail after the scene (the replay's cap) is cut. `scenepilot_ti.py S [--rows N] [play|measure|compare|gifs]` feeds the real
player (FSC1/B0: ffs3, ffp3, ffcc, ffcp) under `x/studio/scenes/S/ti-real/`: 00d plays 103 s
(PS1 102), PC = 68000 checksums. Three box rows, the text pre-drawn half a row a frame; bit 7
of a beat's event puts its box at the top. Beats aim at their end, gfx 12 actors glide; a line page shows one stage. `frame_windows`: the picture is the scene's reach (160 px across, 348 rows
down and 248 of white sky above, drawn, unstored: 9 of the 17 chapter I scenes open in the sky or end there, 035 by 260 rows; a beat's 8-row step from the sky's top, low 3 bits in its pan byte and high 4 in its actor count's high nibble, scene.c `beat_vpan`: no byte more; a picture over 65,520 bytes shortens the windows' reach; a closing pull-back lifts the window, `Stage.rise`; the stage opens as the PS1 picture lights up, `scenepilot.lit_time`, 16 scenes had actors popping in in the dark), windows and box sides as below (`scenepilot.tracks` reads the trace first: a walk cycle on the spot shows the actor's next standing pose; positions as drawn: +0x40 + script +0x50 + event +0x60; persons: `posebudget.snapshots`, 16 records, an id reused by another sheet is another person; front or back sprite by the game's rule for the kept view, `seen_from`), centred on the action first (`FOCUS`: the actors that move, during holds only; a still hold takes the movers of a beat within 3 s; still actors weigh 0.5 out of frame), then on the PS1 camera (`cam` in each cast snapshot: g_battle_camera_integer_coords, 0x800f5b9c; a hold ends at each 8 px step of it, « hors cadre » counts only actors the PS1 shows;
01c pans up 41-42.5 s and back 46.5-48.5 s as the PS1; what the PS1 does not frame together is not split, FACE_TO_FACE.md). Slots by presence (13), one actor enters a frame; FMB1 bodies as two 16 x 26 strips;
faces from EVTFACE.BIN (Balbanes 0, Death Corps fencer 48) or `BY_NAME`. `scenebatch.py [CH]`
runs it on a chapter's traced scenes (not battles): view rule (the yaw while lines are read)
vs the record with a proof PNG, `posebudget.budget` (a trial; builds read `sprite_kept`),
objects to remove or ring, a confidence and points to settle (`x/studio/scenes/placement/`);
event poses not in `manifest/scene_poses.json` (seen by the user) are held: nearest battle pose.

### Read from the game, not guessed: side, order, riders, glued bodies (2026-12-23)

`scenestudio.ps1_actors` reads, for each actor, what the game draws it with (fft_decomp
`battle_gfx_draw_unit_sprite_layers.c`): its screen place, ordering-table depth, mirror, and
its rider / mount link; each snapshot holds the camera's yaw and zoom. From the PS1's view the
TI takes them as they are; from another view `seen_from` applies the game's own tables (260 of
120,849 recorded sprites off, corpses and units caught turning; the former rule: 2,344). The
player draws a beat's actors in its order, so `Stage.near` sorts them back to front.

`003@6` is event 6 of scene 003 as a scene of its own (`scenepilot.part`), in the view the PS1
holds the longest in it (0: the abduction was hidden behind the chapel from view 2). In the game it is
five shots, one record a view (`003@6.0` to `.4`), the map turning between them (2026-12-28).

People carried, hugged or riding are ripped as ONE picture (`scenegroups.py`): the bodies laid
out at the source's size as the PS1 lays them out, each in its own palette, one white outline
around the whole, cut in 16 x 26 strips the player draws as ordinary actors. A rider's frame is
the SHP's second table, cut at the legs (`units.shp_frames(low=True)`). The strips enter behind
the people they replace, then all change on one frame. Only while the TI has the PS1's view.
Chapter I: 14 moments in 7 scenes. Pictures the user has not approved
(`manifest/scene_poses.json`, `groups`) are not drawn; `scenebatch.py --all-groups` films them.

### Fixed shots, dead time, blows (2026-12-23)

The user on the first films: « il faut que ce soit fixe [...] trop de micro-mouvements ». The
windows were chosen one line at a time: up for each box, back down after it. `shots` now picks
the cheapest sequence of windows over the whole scene (dynamic programming): a move costs
`SHOT`, more as a line opens, one under `NUDGE` px is never made, two are `SHOT_MIN` s apart at
least; the box keeps its side unless it hides more there. Chapter I went from 525 moves (356 of
them under 24 px) to 10. A camera that moves just before a line has arrived when its box opens.

`scenepilot.stills` cuts a scene's dead time: the black before its first picture, and any
silence over 2 s where the PS1's camera stands and nobody on its screen moves. A narration card
keeps the PS1's framing, and once it is read the camera goes at once where the PS1's comes to
rest (`settles`): 035 waited 13 s in the sky after « Meanwhile, at Igros ».

A weapon is not part of its bearer's body: the game draws it, and the blow's trail, as layers
of their own (`battle_unit_sprite_block_t`). `ps1_arms` records them (every other frame while a
blade is out) and `scenegroups.blows` draws bearer, blade (white, two pixels, ringed in black)
and trail as one picture, five at most, each held `BLOW` s: the PS1's swing lasts a third of a
second. A new blow is a group picture: approved like the others. The 51 of chapter I are (« Oui,
tout », 2026-12-23): 13.2 KB net, the people's own poses they replace deducted; the blow 1 KB.

### Storage (2026-12-23)

A scene ships as one PLAY step (`tools/scene_pack.py`, `campaign/scene.c`): nothing is lost, the
player rebuilds in RAM the bytes it used to read from the archive. 17 scenes and 003's two events,
bytes:

| | Before | Packed | How |
|---|---:|---:|---|
| pictures | 92,854 | 67,347 | ZX0, each plane column by column instead of row by row |
| sequences, texts, pose tables | 104,466 | 23,708 | ZX0, a column per field, an actor against its last state |
| bodies | 90,633 | 35,108 | each once for the chapter (588 -> 468), ZX0 by 48, by column then row then plane |
| **total** (with the sets' headers) | **288 KB** | **126,163** | the ledger's lines for them: 142,686 |

- The 19 films are the same pixel for pixel as before, alone and over the chapter's one pose bank
  (`scenepilot_ti.pooled`), PC = TI. Frame peaks do not move (a pose is copied, not unpacked).
- Entry, in the dark: 3.0 M cycles (01a, 0.25 s) to 9.8 M (035, 0.8 s; its picture alone was 2.1 M).
- RAM: the script and the scene's own poses stay in one block, 35,056 bytes for 035. On the real AMS
  (ti3ds-pc, `fftscn(3)` from HOME) 035 leaves 45 KB free, 003@6 59 KB; 035 played to its end.
- The bodies were to be LZSA1 per frame, ZX0 kept for a pack that overflows (2026-12-21): pooled
  in LZSA1 they are 70,525 bytes.
- Tried, not kept: the texts of all scenes in one stream (-2.8 KB, 23 KB more to unpack a scene), planes
  xor'ed or interleaved (0.5 KB at most), one picture for 044 and 04c, same room and view (-3 KB, but 5
  rows apart: a framing would move).
- The scenes on battle maps read the battle's own view (2026-12-27, `view_window.inc`, step VIEW): 018 and
  021 store no picture, -7.5 KB, the films identical pixel for pixel; 03b, 033, 059 will do the same.
- The parts of a scene map never on screen are not stored: the picture is the rectangle its
  window travels. Blanking what a pan leaves out inside it gains 0.6 % on the 12 films of
  scene-only maps, 4.9 % on the best one (035) (2026-12-25; the user's bar for making it a pass: 10 %).
- The battle views took the same idea the same day (campaign/CORE_REACH_ARCHIVE.md).

### A scene in the package: its stage record (2026-12-25)

`manifest/scenes/stages/SID.json` holds what the pilot worked out from the PS1's own run, in
numbers only: the picture's window and trim, the poses by sheet, each beat's hold, window and
actors, each line as a message number and its first and last characters. No picture, pose or
text: `tools/scene_stage.py` takes them from the disc, so `make from-iso` rebuilds the scene
without the trace. Written by `scenepilot_ti.py SID record`, once the user has approved the film.

- 001, the first: `ffs0` (title, then the chapel) and `ffsq` (17 poses the common banks lack),
  7,272 and 1,526 bytes against 5,681 for the fixed shots before it.
- Its opening (`scenepilot.OPENING`): the PS1 comes down from the vault in 8 s, zoomed and
  turning; the TI's picture is 80 rows taller, the walls whole, and the window comes down it a
  row every 3 frames. A silent beat's bit 7 (`beats.inc`) spreads the window's rows over the
  beat's hold. The trim's `tops` takes out the near walls' cornice, left hanging in mid-air.
- Its end climbs back up the same 80 rows ("The way out", below).
- Measured on the 68000 (`scenepilot_ti.py 001 measure`): 2,422 frames, peak 384,580 cycles, PC = TI.

### The way out: up to the sky after the last line (2026-12-25)

Seven of chapter I's 19 films end on a camera move the TI used to drop: 035, 033, 039, 03b, 04c
and 003@6 climb to the sky, 037 goes down; 001 zooms out. `Stage.leaves` reads it from the
trace: from the camera's first move after the last line to the picture losing three quarters of its light.
The window then glides over the last holds (bit 7), a row a tick at most, half as long again as
the PS1's at most. **A zoom out is a climb on the TI** (the user, 2026-12-25), 001's by
the 80 rows its opening came down. The other scenes keep their camera still, as the PS1 does.

- Films checked, PC = TI: 035 peaks at 407,614 cycles, 033 352,172, 003@6 367,518, 001 384,580.
- Sky costs nothing (not stored); scenery above the stage does: 035's picture 5,587 bytes for 4,632.

`far_pairs` lists the lines whose two speakers the PS1 shows together and the TI's window cannot
(`build.json`, `splits`): where a face to face is worth proposing. The user decides
(`staging`, [FACE_TO_FACE.md](../campaign/FACE_TO_FACE.md)). The scene player has it too, from a `split`
in the stage record (01C). None among the eight films built that day.

### The furniture outline, « Détourage » (2026-12-21)

The furniture of an interior scene (tables, chairs, beds, cabinets, vases, crates) can get a
one-pixel ring, so it reads against the floor in four greys. `scene_picture.objects` finds it
in the map's polygons: what stands on a tile (its top 0.5 to 8 above the lowest corner of
that tile), not a face lying in the map's edge plane, joined by shared vertices, at most 6
tiles; each object is keyed by its middle tile (`x.z`), gets a proposed category and a
name the user reads: P1, P2.. main (at least 3 tall or 2 tiles; a long table or a bench up
to 16 tiles, at most 3 tall and 3 across), S1.. secondary, C1.. a free-standing column (floor
all round, 5 tall or more, slender; up to 40 tall, keyed `c` + tile: 035's cypress `c2.5`), L1.. a thin run along a wall (wainscot), numbered left
to right on the picture (`scene_picture.named`). Then what is set into a wall with its own
palette (`wall_features`: upright, beside a wall, a palette under a fifth of the upright
area, a frame and its glass joined): V1.. a window (bright, bluish, see-through or stained
texels, at most 2 tiles across (the chapel's is 1.64); glass 2 tall or less at the floor is a pool's side, 148),
D1.. a door (from the floor, 3 tall or more, .6 to 2 across, a level of wall above it: a
panel up to the ceiling is none), M1.. anything else (hangings, pilasters, beams). And the
carpets (`carpets`, T1..): the floor is one painted picture, the carpet often in the floor's
own palette (00d), so it is found by colour, tile by tile -- regions of like colour (within
22 of their mean) whose rim meets floor at their height on 3/4 of their sides (a tile under
an object counts for neither), neighbours joined (a border and its field), 2 to 40 tiles, 2
wide. Measured on ten interiors (2026-12-21): the windows hold (01a, 02c, 00d's stained
glass, 044, 158, 184); carpets 00d, 184, 158's runner and part of 0df's; doors 112's two
arches, with two false ones (184's curved wall, a crate side in 044); no free-standing
column (pillars there stand against the wall: M). Still missed: a carpet in the floor's own
colours (112) or running to a wall or a stair (1b9), a door painted in the wall's texture,
axes, banners and half-timbering painted on a wall: a stylus marking later.
`edges` in the decision adds the battle maps' lines to a scene map without a look of its own: 1 heights
and silhouettes (00D), 2 the folds too (busy on a bed). With `own`, the lines go on the scene's own greys instead of the map
look's (001: its parquet stays); an object with a ring then keeps its own drawing, no line across it.
`shade` is `{key: 1 | 2 | 3}`: the lightest grey left on an object (01a's table, a white cloth under people outlined
in white: 2). Not offered on the pages yet: set in the stage record. There a pose's fourth field, 1, keeps
the body alone: a piece cut off from it goes (01a's Algus, a foot his chair hides on the PS1).

The decision `outline` is None (no ring, the default) or `{objects: {key: style}}`: every
object its own style (the user: « que les stratégies de contours primaire et secondaire
soient paramétrables », then « qu'on puisse proposer un détourage pour chacun »), one of
`scene_picture.STYLES`: solid white, light grey, dark grey, black; inverse (white on the dark
greys, black on the light ones); soft inverse (light grey / dark grey); dotted (white on
every other pixel); under (the row just below the object); right (the column just right of
it); remove (« retiré »: out of the picture and its depth, 035's cypress `c2.5`). Proposed:
white for P, C and V, light grey for S and T, none for D, M and L (doors and wall pieces are
too often false to ring unasked). The ring is drawn after quantisation on the pixels next to the object that are not
its own, so a scene with no outline is unchanged byte for byte (the chapel's hash is
checked).

On the console, Y on the « Recadrage » page opens « Détourage » (page 4), the list the map
Studio's menus have: Contour (on/off), one row per letter found, « Tous les P · principaux »
to « Tous les L · lambris » (one style for the whole group, « mixte » when they differ), then every object, name, key and style;
up/down the row, left/right the style (a style turns the outline on). Top screen: the
outlined TI window at 2x with the names on the objects, the selected one in blue (R: its name
alone, to see the rings under the labels; L: the source colours instead, outlined objects
tinted red, the selected one boxed). A records the outline (`"type": "outline"`, with the
crop's values so the objects are the same), X goes back to the proposal or the decision in
force, B to the crop page. The first answer is already in the form the console sends back
(caps on), so the names do not move at the first press.

Since M2c the TI side of the map step is the scene picture itself, not the battle look: the
shipped chapel's recipe (`tools/scene_picture.py`), the source camera, four greys at the
light's 25th, 55th and 82nd percentiles, and two depth layers a byte column at a time (the
frame's x and width are on byte columns, so a decided x is rounded down to a multiple of 8).
The canvas grows past the chapel's 212 rows when the trimmed map needs it. `fft-scenes rip S`
writes `x/studio/scenes/S/rip/scene-picture.bin` and, for a scene the TI ships
(`TI_SCENES[...]['picture']`), compares it with the shipped file: exit 1 if it differs.
`opening_assets.py` builds `ffoch` from 001's record through the same recipe, so the rip and
the shipped file cannot drift. The rip's measures stay in `x/` (`rip/report.json`): a record
holds decisions only, so a committed one does not change when the Studio rips.

## The dialogues' staging

Each record carries `staging`: how the scene's dialogues are presented on the TI, `normal`
or `face` (face to face), as `campaign/FACE_TO_FACE.md` describes and measures it. Default
normal; the user picks on the web (the row under the gates) or on the 3DS (scene page,
left/right then A); Claude proposes (`fft-scenes decide S staging face`). A choice of
presentation, not a rip gate. A committed record whose decision in force is `face` sets
`MS_FACE` on that scene's map-beat sequences (`tools/scene_staging.py`, read by
`chapter_desc.py` and `flow_assets.py`, so `from-iso` rebuilds it).

## The forced weather

Each record also carries `weather`: the weather the disc forces on the scene, in the map
Studio's words and by its rule (one table for both Studios): the census reads the strength
(`tools/forced_weather.py`: ATTACK.OUT byte 3, else the strongest 0x3C WEATHER its events
apply), `scenestudio.scene_weather` turns it into `none | rain | storm | strong-storm | snow`
through `mapstudio.weather_of` (snow when the scene map's GNS sets SNOW), and its TI effect is
`FORCED_FX`'s (rain 77, storms 66b, snow 48). Seeded `author: disc` ("imposée (disque)" on the
3DS's scene page); the lists show the badge (🌧 ⚡ ❄ on the web, ☂ ⚡ ❄ on the console). 2026-12-20:
17 scenarios force one in the four chapters, Fort Zeakden's two snow.

## Who joins and who leaves

The census gives every scenario its party changes (`roster`, `tools/roster_changes.py`, the
rules of the decompilation): a unit joins as a guest or for good, a guest becomes a member, a
guest or a member leaves. The scene page says them in one line ("équipe : + Delita (invité) ·
+ 6 recrues" on the web; "Équipe : …" under the gates on the 3DS, the `R` line of `S.txt`).
2026-12-21, chapters I-IV with the side scenarios: 10 guests join, 22 units join for good
(generic recruits and monsters counted one by one), 9 leave; the story's guests check out
(Delita, Algus, Gafgarion, Agrias, Ovelia, Mustadio, Alma, Rafa; Mustadio, Agrias, Rafa,
Malak, Orlandu, Meliadoul join; Beowulf, Reis, Cloud on their side quests). The rules, and
what the campaign does with them: `campaign/GUESTS.md` "Who joins and leaves, per scenario".

## Story battles filmed (chapter I up to Dorter, 2026-12-19)

| Battle | Frames | Lines filmed | Lines the script has that the film lacks |
|---|---|---|---|
| 003 Orbonne | 26,014 (64 s) | 17: before, start, after | none found |
| 009 Gariland | 48,453 (106 s) | 2 | 1-5, Delita and Ramza before the fight (Delita not in the jumped party) |
| 00f Mandalia | 22,745 (52 s) | 16 | 10, 12-14: Algus dying, Ramza's other answer (immortal side, one branch) |
| 01e Sweegy Woods | 28,923 (69 s) | 5 | none found among the readable messages |
| 021 Dorter slums | 31,710 (70 s) | 14 | 14-16, Delita and Algus after the fight (Delita not in the jumped party) |

Since 2026-12-20 the jump writes the scenario's party guests into the roster (below): 021
now has Delita and Algus beside Ramza (they drew Wiegraf's frames before), 17 lines in
34,337 frames; 009 now has Delita's lines before the fight. 00f and 01e are not filmed
again yet.

"Lines the script has" = the readable messages of the scenario's text block not filmed; the
block also holds menus and unreadable entries. The missing ones need the real party (the
Academy's recruits, Delita) and, for conditional lines, a run where the condition happens.

## Limits now

- The catalogue holds the census's 65 story scenes and its 55 story battles (chapters
  I-IV, the user 2026-12-19: a battle's dialogues are ripped here too), marked "combat".
  A battle's view gate is its battle map, approved or shipped in the map Studio (its four
  views stay: no single-view rip). Its PS1 film plays the battle to its end with every unit
  handed to the AI (`oracle.ai_plays`): the dialogues before, inside and after the fight at
  full rate, the fight between them as a 15x time-lapse (`lapses` in the track, shaded on
  the web timeline); the battle's own windows (ability names) are not lines. The jump from
  cold boot brings Ramza alone, so `join_party` writes each named unit the scenario's ENTD
  loads from the roster (unit flag LOAD_FORMATION 0x08, a story sprite set: Delita and
  Algus at Gariland, Sweegy, Dorter...) into a free roster slot, as a
  copy of Ramza's record with its own sprite set, job and name (a reconstruction, not the
  real party: levels and equipment are Ramza's). The deployment is confirmed
  (START, CIRCLE) and the player's side made immortal (unit byte 5: team 0x30, flag 0x04),
  so the fight always ends; a line the script gives to a party member the jump does not
  bring may be missing. The film stops when the scenario leaves its last event. On the TI stage each lapse between two events' lines, or after the last line, is cut to 1 s on each side (`scenepilot.cuts`, `clock`): 003's 328 s fight between events 5 and 6 left its last 9 lines past the TI film's 6000 frames and played as 772 beats (49.8 KB); cut, the 10 chapter I battles run 52 to 128 s. `compare.json` timing keeps `ps1` (the film's time), `at` (the stage's) and `ti`; `cuts` in build and compare.
- Shipped TI side: `scenes.TI_SCENES` (001) only; the placement extractor plays under `x/`.
- A scene's place card is loaded on the way from the world map, which the jump never runs:
  it still held the new game's "Orbonne Monastery" (Igros's office showed it), so the film
  skips its pictures until the map is up. A battle's deployment screen still shows that
  title: poking `CURRENT_MAP` (0x33) or the location (0x31) at the jump does not change it.
- The PS1 film starts at the scenario load, restarts from cold boot (~15 s); JPEG, local.
- Actors are read on the PS1 side only (M2a); the timeline still anchors on lines, and the
  actors' comparison with the TI is M4. Facing is shown as the RAM's quarter turn (0-3), not
  an on-screen direction, until M4 checks it against the world-to-screen convention.
- The frame is placed by a click on the chosen view (no drag), its width 160 or 224.
