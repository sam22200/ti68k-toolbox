# Sprite Studio: ripping FFT's sprites and poses, PS1 and TI side by side (plan, 2026-12-19)

The third ripper beside the map Studio (`fft-studio`, P2) and the Scene Studio (P5, built in
a parallel session). It is P3 of `../STUDIO_PLAN.md` ("Sprite bank and optimisation") made
concrete: the user asked (2026-12-19) to **rip the poses** and to see **each pose animated**,
on the PS1 and on the TI, side by side, to review it; on the web and as its own sub-menu on
the 3DS. With the map and scene rippers it should let everything be ripped.

## 1. What a pose is here (OBSERVED, `sources/fft_decomp`)

- A **sheet** is `BATTLE/<NAME>.SPR` (16 palettes x 16 BGR555, a 256-wide 4bpp image).
  `BATTLE.BIN` gives each sheet id its file (`0x80094cd4 + 8*id`) and its shape/sequence
  family (`0x80094748 + 4*id`: byte 0 the SHP, byte 1 the SEQ: TYPE1, TYPE2, CYOKO, MON,
  OTHER, ARUTE, KANZEN...). `chapter_census.Census` reads both.
- A **frame** is a SHP record: up to 8 tiles of the sheet, offsets from the feet anchor,
  drawn last to first (`units.shp_frames`). Frames 9-13 face the camera, 14-18 face away;
  FFT draws two directions and mirrors them for the other two.
- An **animation** is a SEQ script, index `anim*2 + facing` (0 front, 1 back), run by
  `battle_gfx_run_unit_seq_script.c`: byte pairs `(frame, wait)`; `0xff op` escapes for
  loops (`0xd5` restart, `0xfc` counted jump back), ends (`0xfe`, `0xff`), frame bias
  (`0xd8`), slowdown (`0xdb`), sub-animation (`0xdd` / `0xdc`), unit moves (`0xcb..0xd2`,
  `0xee..0xf0`, `0xfa`), flips (`0xeb`, `0xec`), weapon/effect blocks (`0xf2`). The wait
  counts down once per tick, `g_main_system_animation_speed` ticks per game frame (1 or 2).
  `battle.h` names the animations the code picks by number (2 stand, 3 idle, 0x19 hurt,
  0x1a dead, 0x41 swing level, 0x34 death...).
- **Event poses** are not in the battle sheets: animation ids 500+ come from
  `EVENT/EVTCHR.BIN` banks (0x7800 bytes each, their own SEQ, 40 SHP frames, CLUT, image),
  loaded per scene by `LoadEvtchr 0x58`. Chapter I shows 617 of their frames across 26 banks
  (`../campaign/CHAPTER1_EVENT_POSES_FX.md`).
- TIMING (INTERPRETATION): one tick is 1/60 s at animation speed 2 (`units.py` reads the
  idle as 6 8 10 8 ticks of 60 Hz). The Studio plays waits at 60 ticks a second and says so.

## 2. What a pose costs on the TI (OBSERVED, this repository)

- A TI actor frame is the 208-byte record of `fft-assets` (16 x 26, light, dark, mask, inner
  mask, white outline, feet on row 21), made by `units.sprite()` (humans: scale 0.6, black
  line, face lightened, eyes placed) or `other_actors` (creatures).
- Stored once per chapter as an LZSA1 stream in the common banks `ffca..ffcf`
  (`tools/common_actors.py`), a mirrored frame not stored. The ledger rate is 161 bytes a
  frame (`../STUDIO_PLAN.md` section 9, mean 158.6 + offset); the plan's "322 per pose" is
  a front + back pair.
- The shipped pose profile is **native30**: `units.FRAMES` (idle 9-18, hit, wind-up, blow,
  kneel, KO, throw) plus frames 86, 87, 89, 90, 135, 136, 138, 139
  (`tools/actor_storage_study.py`). Anything else is a new cost.
- The engine plays its own fixed sequences (idle, walk, the blows): a pose ripped here is
  a frame in the bank first; making the engine *play* a new animation is separate work
  (section 6, S4-S6).

## 3. Rules the Studio keeps (from the map Studio, unchanged)

1. No Square data in git: frames, sheets and renders stay under `x/` (ignored); records
   hold decisions, the disc hash and the converter's code hash, never pixels.
2. Claude proposes, the user decides: a `kept` / `dropped` verdict is the user's; Claude may
   write `proposed`. Every open note gets an answer on the page.
3. A byte count shown as measured comes from the real serializer (`lzsa -f 1 -r` on the
   208-byte record, mirror pooling as `common_actors` does), never an estimate.
4. PS1 pictures are the original's frames in the sheet's own colours composed from the SHP:
   an unlit **reconstruction**, labelled so.
5. Visibility is judged at 1:1 on the TI side (160 x 100, four greys): the white outline
   must close, no detail that matters under 2 px.
6. Its own port (8096), its own server process and files: the map Studio (8091) and the
   Scene Studio are never restarted or edited by it. Shared files (`tds.py`, `tools/ti3ds`
   menus) are touched only in S3, coordinated with their owners.

## 4. What the user asked for (2026-12-19, second message)

- **By character**, not by sheet: one entry per person, its canonical body (one canonical
  body per person, decided 2026-11-24) with its other sheets listed as **costume changes**,
  proposed dropped by default ("too much for too little").
- Two categories kept apart: **battle poses** (the nominal ones) and **scene poses**.
  - Battle: for each pose, **which actions** play it (Attack per weapon, each ability's
    charge / cast / release, reactions, status idles, moves), because some actions will not
    exist in the port and their poses go with them.
  - Scene: **in how many scenes** a pose appears (colour code: 1 red, 2-3 orange, 4+ green),
    **which scenes** (chapter, scenario, map), **how many appearances**, a link to the Scene
    Studio. A pose seen once in one scene is the first candidate to drop.
- **Claude arbitrates and optimises**: at 16 x 26 in four greys many poses cannot be told
  apart; not every pose is worth a record. Claude proposes, the user decides.
- The **kilobytes** each choice costs, always shown.
- **Pivots and filters**: character first; then category, number of scenes, verdict, TI
  duplicates, chapter.
- A **portraits** section, to rip them better (milestone SP below).

## 5. Architecture

- `studio/spritestudio.py`: the model (no HTTP): sheets and persons, the SEQ interpreter
  (`timeline`: frame, wait, flips, moves, loop point, end), PS1 poses (RGBA, the sheet's
  colours), TI poses (`units.sprite`, the shipped converter), the measured pose cost
  (`units.frame_record` + `extract.lzsa1pack`, mirror pooled), TI distances, clusters and
  `propose`, records, notes and events.
- `tools/scene_poses.py`: which animations each event of chapters 1-4 plays (UnitAnim 0x11,
  WalkToAnim 0x79, UnitAnimRotate 0x8c), with LoadEvtchr's bank; the EVTCHR banks decoded
  (SEQ, 40 SHP frames, 256 x 200 image, CLUTs). Matches the Chapter I census exactly (26
  banks, 617 frames shown).
- `tools/action_anims.py`: which battle actions play which animation (BATTLE.BIN ability
  animation table 0x80093e10, charge sets 0x80093de8, weapon table 0x80094364, and 49
  systemic uses with the decompilation function that triggers each).
- `studio/sprite_server.py` (port **8096**; 8093 is the Scene Studio's) and
  `studio/web/sprites.html` (plain JS, no build step).
- `tools/bin/fft-sprites`: the CLI (`characters`, `show`, `anims`, `notes`, `reply`,
  `decide`, `propose`, `gif`, `serve`).
- Records: `manifest/sprites/<person>.json` (`FFT_STUDIO_SPRITE_1`): disc and converter
  hashes, per pose and per costume sheet a verdict {kept|dropped} {proposed|approved} with
  note and substitute, notes with replies. Not committed while the user reviews (like the map
  records, they ship with their milestone). Events in `x/sprite-studio/events.jsonl`.
- Pose ids: `"84"` is frame 84 of the canonical sheet's SHP; `"E3:210"` is frame 0xd2 of
  EVTCHR bank 3 (frames from 0xd2 come from the bank, `battle_gfx_select_unit_shp_frame`).
- `make -C games/fft sprite-studio-test` (~2 s, the local disc): SEQ idle timing, TI frames
  = `fftu.bin` byte for byte, Chapter I's 617 EVTCHR frames, clusters, verdict rules.

## 6. Milestones

| # | Milestone | Done when |
|---|---|---|
| **S1** | **By character: battle and scene poses animated, PS1 vs TI, uses, costs, arbitration (web)** | done 2026-12-19, below |
| S2 | Every person opens: the human sheets are there; creatures and monsters (CYOKO, MON, OTHER, ARUTE, KANZEN, RUKA) need the `other_actors` / `monster_body_assets` converters behind the same API; global pivots across characters (all scene-unique poses of Chapter I, with their kilobytes) | every catalogue entry opens and plays; a converter failure shows with its reason |
| S3 | The 3DS sub-menu "Studio sprites" (ti3ds), separate from the map Studio's: PS1 top, TI bottom, same player, verdicts and notes synced both ways | a verdict on the console shows on the web page within 2 s and the reverse; bridge test in memory |
| S4 | Scene poses in context: a scene's gesture sequence (consecutive UnitAnim ops of one unit, with the event's waits) played as one animation; each line linked to its moment in the Scene Studio (`?scene=SSS&t=<ps1>`, the picture from its `/api/scenes/SSS` timeline); EvtchrPalette CLUT swaps; the 77 Chapter I frames wider than 16 TI px with options (two records, crop, rescale) | each scene pose plays in its scene's order; the link opens the scene |
| S5 | Bank and budget: kept set per chapter charged to `campaign/budget_ledger.json` as measured; substitutions (a dropped pose replaced by its representative) written where scenes need them | `budget_ledger.py --check` green with the kept set |
| S6 | Ship: the kept set becomes the chapter's actor frames through `common_actors` (descriptor committed, frames rebuilt by `make from-iso`), try-in-game on ti3ds-pc | a kept pose plays in a battle or scene on ti3ds-pc |
| S7 | Per-pose TI tuning as decisions (scale, crop, face rule, grey thresholds), previewed live | a tuned pose rebuilds byte for byte from its record |
| SP | Portraits: every speaker portrait (unit sheets, `management_assets.py`) PS1 vs TI side by side, notes and verdicts, crop and greys tuned per character | the Chapter I speakers reviewed |

### S1 as built (2026-12-19)

- **Catalogue by character** (122 persons; named first, then generics; filter by chapter):
  canonical body, costume sheets (proposed dropped), verdict counts, open notes. Human
  bodies (TYPE1/TYPE2) open; other families are listed, marked S2.
- **Combat / Scènes tabs**: every animation of the sheet's SEQ, named from `battle.h`, with
  its battle uses (action_anims); every scene gesture the events play for this person
  (all its sheets), with its scenes and a colour code by number of scenes.
- **The player**: PS1 x2 | TI 1:1 | TI x3 on one clock, original waits at 60 ticks/s,
  pause, step, facing, speed, the TI background (four LCD greys).
- **The poses**: per pose its PS1 and TI pictures, native30 or not, EVTCHR or not, battle
  actions, scenes (count, appearances, list with links to the Scene Studio, `http://<host>:8093/?scene=<scenario>`), measured bytes, the nearest pose on
  the TI (pixels, mirror counted), converter warnings, the verdict; pivots by animation,
  category, number of scenes, verdict, TI duplicates; filters by category, verdict, chapter.
- **Budget** per character: native30, kept, undecided, "if the verdicts are followed",
  combat / scenes, all.
- **Arbitration** (`fft-sprites propose`): native30 kept; poses the converter cannot make
  dropped; poses within 8 TI pixels of their group's representative (mirror counted;
  representatives by native30, battle use, appearances) dropped with it as substitute;
  costume sheets dropped. Never overrides an approved verdict.

Ramza, measured (all four chapters, his three sheets): 720 poses; 110 battle animations
(89 with a known battle or scene use) and 492 scene gestures, 480 of them a single held
pose; 176 battle poses, 543 poses seen only in scenes, every one of those in a single
scene; all of them 103.7 KB, native30 5.1 KB, combat 23.0 KB, scenes 83.2 KB. The
arbitration proposes 150 drops (139 indiscernible on the TI, 11 the converter cannot make),
leaving 95.6 KB, nearly all of it scene-unique poses for the user to judge. Chapter I
alone: 75 scene-unique poses, 12.7 KB.

## 7. Open questions for the user

- Characters after Ramza: the Chapter I cast in census order is proposed.
- The duplicate threshold: 8 TI pixels proposed (0 px already pools 46 of Ramza's poses).
- A dropped scene pose: substituted by its representative (S5) or cut from the scene.
- Event poses wider than 16 TI px: two records (+77 x 161 bytes in Chapter I) or a crop.
