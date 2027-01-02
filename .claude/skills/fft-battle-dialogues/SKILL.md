---
name: fft-battle-dialogues
description: Dialogues played on a Final Fantasy Tactics battlefield, before, during or after the fight - find in the original which ones put their speakers on fixed tiles and which leave them where the fight left them (possibly at both ends of the map), and stage them on the TI with the dynamic VS (split only when the speakers are not on the screen together). Use for EVERY story battle added to games/fft, every new line in manifest/encounters.json, and whenever speakers talk without seeing each other, a camera goes back and forth, or a VS shows the same people twice.
---

# FFT battle dialogues: fixed positions or the fight's, and the dynamic VS

The user, 2026-12-31: a battle's dialogue has no fixed place in most cases, and the two who talk can stand at both ends
of the map. **VS (the split screen) only when they are not on the screen together; one still camera when they are.**

## 1. Ask the disc first

```sh
tools/pyenv/bin/python games/fft/tools/battle_talks.py DISC.cue 03F 043   # these events' rows
tools/pyenv/bin/python games/fft/tools/battle_talks.py DISC.cue           # rewrite the whole table
```

The table, four chapters: [references/battle-talks.md](references/battle-talks.md). Run it again after a change to
`manifest/encounters.json`: its last column says what the TI does, and **VS missing** names a battle in the game that
still needs it.

| Positions | Meaning | On the TI |
|---|---|---|
| **fight** | the script places nobody, two people or more talk | `who` + `"split": true` |
| **fight, partly** | some are placed (WARP_UNIT, WALK_TO, ADD_UNIT) | place those as the script does; `who` + `split` if a speaker is left |
| fight, alone | one speaker | `look` on his slot |
| script | everyone placed before his first line | the script's tiles, the script's camera |
| start | before the battle | the starting tiles; `split` only if they stand far apart (the player deploys Ramza) |

How it knows: an event moves nobody by itself. A unit is on a known tile only once the event warps, walks or adds it;
the original then pans from one speaker to the next with FOCUS, wherever they stand.

## Before the battle: the original's staging, line by line

The user, 2027-01-01, on Mandalia: « là on a vraiment toutes les vues, tu peux reprendre les mêmes scroll ». A battle map
has its four views, so its opening is the original's. `tools/event_staging.py` plays the event's own instructions and
gives, for each line, the view, who the camera is on and where everyone looks (`event_staging.py DISC.cue` prints them);
`story_encounter.py` writes them behind the line's text. Write no `view` and no facing by hand in such a sequence.

- **The view**: the original's first. Only when who the camera is on is hidden there on the TI, the nearest view that shows
  them (`map_view`, the `MOVE_SEEN` table). Case by case, on film. A scene on its own map (no four views) keeps our
  own choice of view (`fft-scenes`).
- **A turn** lasts the original's ~0.7 s a quarter: the three low-poly steps at the calculator's pace. The camera glides
  over the field to who will talk during the turn (`turn_path`), never through the void. A GIF of it shown to the
  user runs at the calculator's pace (a step ~0.2 s), not one step a picture: that looked three times too fast.
- **No black that the original has not.** One black at the very start, one at the very end, nothing in between: from one
  group to the next the camera turns or glides; from the last line to BATTLE START a plain cut, no scroll, the
  camera left where that line put it.
- **Everyone stands still, both feet down** before the first line (the source's STAND, UNIT_ANIM 2: our pose 2), not on a
  step of the walk. Who the event holds crouched (UNIT_ANIM 0x24: Algus at Mandalia) stays so until the battle starts.
- **Who comes in later is not there before**: an event that draws, warps or reveals a unit between two lines
  (`DRAW` 0x44, `ADD_UNIT` 0x45, `WARP_UNIT` 0x5F, `REVEAL`) hides them until that line; `SPRITE_MOVE` 0x3B with its byte 6 set is somebody
  still inside a door. Orbonne: Agrias and the knight speak, then Gafgarion, Rad and Ramza walk out of the
  monastery's door one after the other, and Gafgarion answers. `event_staging.py` reads them, `mapcold.inc`
  (`line_arrivals`, `come_in`) plays them: outline, shadow and cursor hidden too until then.
- **Scenery in front of somebody hides them here too**, as in the battle: the covered part is their white shape. Orbonne's
  Alicia, below the ledge, was drawn whole over it, right where Gafgarion comes to stand (2027-01-01, `map_still`).
- **A choice belongs to its speaker**: their portrait, name and box, the two answers a row each inside it.
- **Every speaker who has a portrait in the original gets it**, nameless soldiers and thieves too (the bodies' sheets hold
  them: nothing to rip). Two people of one name with two faces are numbered: « Thief 1 », « Thief 2 »
  (`tools/common_portraits.py`; in a scene, the stage's `speakers`). A voice off or a caption has no face.
- **A GIF made on the PC does not prove the calculator**: the launch has its own path there (`scenario_load.inc` `map_start`),
  which lost the first framing for a day: no sky, nobody hidden. `make -C games/fft/campaign opening-check` compares both, pixel for pixel.
- **Never a blank screen between two speakers** (the user, 2027-01-01, Mandalia): toward someone far the view
  scrolls first over the field, as it is, until they are near (`TURN_NEAR`), then turns around them. Whoever comes in
  with that line is there before the camera starts: a speaker still marked `IN_LATER` has no place, and the turn
  aimed outside the map. Check: `never_blank` in `check_flow_battle.c`, on every opening.
- `tools/story_faithful.py` (~3 s, in `make test`) compares all of this with the disc, battles and scenes.

## 2. Stage it (`games/fft/manifest/encounters.json`)

```json
{"when": "after", "event": 67, "messages": [15, 16, 17],
 "who": {"Miluda": 1, "Ramza": 7, "Delita": 0}, "split": true, "falls": true, "look": 1}
```

- `who`: every speaker and his slot (ENTD slot; Ramza = the number of ENTD units). A cue waits until they all stand.
- `split`: the dynamic VS. Decided **at each line**, between the speaker and the one he answers (across the field
  before a friend, then the last who spoke, then the nearest): `f2f_pair` in `mapcold.inc`.
  - both on the screen above a two-row box (136x44 px between their feet):
    one still camera between them, raised as far as the longest box asks (`f2f_room`);
  - else the split; it closes by itself on a later line whose two people are close.
- **The view is chosen too** (the user, 2026-12-31: a battle map has its four views, take the one where the speakers are
  not behind a building). Nothing to write: `map_view` asks the map's `MOVE_SEEN` table at each cue and after the battle;
  a cue turns the battle to that view before its first line. Before the battle the original's view comes first (above);
  `view` is only for a split opening (the Windmill).
- `falls`: the beaten enemy says the first line on one knee, then lies there, rewards screen included. For an event
  whose speaker is KO and who raises herself to talk (SPRITE_MOVE jerks before her line, then down again).
- No `split`, `who` alone: the camera glides from speaker to speaker. Never for two people who answer each other from
  afar (the user, 2026-12-28).
- **Everyone turns to the one who will talk** (the user, 2026-12-31: as the original after most battles). Nothing to
  write: `story_encounter.turned` reads the disc for a FACE_UNIT (0x53) on a group before the first line, and sets
  `MS_TURNS` on that `after` sequence (FACE_TILE, 0x69, too); the units standing turn to the disc's person or tile (`MS_MORE`) one after the other once the picture is
  back (`TURNS_AT`). The original turns by sixteenths and rests on any of them, with five standing pictures (sheet
  frames 3 front, 2 three-quarter front, 1 profile, 8 three-quarter back, 7 back); the TI has the two three-quarter
  ones and their mirrors, the three others are proposed (~18 KB for 38 bodies).
- An enemy who talks after the battle must be in `who`, a single speaker too: the others are hidden
  (`opening_after`). The build refuses `falls` without it.

- **After the battle**, who stops, gets up crouched, kneels, turns or vanishes: the disc's, read for you, table and rules in
  `fft-story-battle`, "The end of every battle".

## 3. Check it with the speakers moved

The first film always shows the easy case. Film the same dialogue on ti3ds-pc with the positions poked in RAM
(`Unit.x`, `Unit.z`), at least:

1. everyone close: one camera, nobody shown twice;
2. the two camps at both ends: the split, each in his half;
3. one friend beside the enemy, the other far away: the split opens on the far one's line only;
4. one straight above the other: the lower one not a second time at the edge of the box (`f2f_pair` shifts the halves);
5. the speakers on tiles hidden in the current view (`MOVE_SEEN`): the battle turns first, then they speak. Poke `Unit.cell`
   with `x` and `z`: the table is read by cell.

Do not give HP back to a unit the script reads as KO: the ending then plays with her standing (a test's fault, 2026-12-31).

Then: `check_flow.py` (`windmill`: no camera moves inside a dialogue), `check_zone.py` (`MOD_BEATS` and `MOD_STAGE` are the
zone's biggest images), and the usual battle guard (`fft-combat-checks`).

## Read also

- `games/fft/campaign/FACE_TO_FACE.md`: the split's drawing, its costs, the battles that use it.
- `games/fft/campaign/FLOW.md`: every key of an encounter.
- `fft-scenes`: scenes on their own map, where the script does place everyone.
