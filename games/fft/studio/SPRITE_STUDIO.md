# Sprite Studio: ripping FFT's sprites and poses, PS1 and TI side by side (plan, 2026-12-19)

The third ripper beside the map Studio (`fft-studio`, P2) and the Scene Studio (P5, built in
a parallel session). It is P3 of `../STUDIO_PLAN.md` ("Sprite bank and optimisation") made
concrete: the user asked (2026-12-19) to **rip the poses** and to see **each pose animated**,
on the PS1 and on the TI, side by side, to review it; on the web and as its own sub-menu on
the 3DS. With the map and scene rippers it should let everything be ripped.

The user's verdicts, looks, shifts and notes are also lines of the shared decision ledger
(`DECISION_LEDGER.md`, `fft-studio ledger`): `spritestudio.decide` / `approve` / `set_look` /
`set_shift` / `annotate` write them, a verdict with Claude's reason (native30, cluster,
converter, costume) as its bucket, so the ledger learns which of Claude's drops the user keeps.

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
- **Attack frames** come from another image: the SHP header's u16 at 4 is the first frame
  drawn from the sheet's attack half (TYPE1 84, TYPE2 76), the u16 at 6 the first from an SP2
  file (255: none) (`battle_gfx_unpack_unit_shp_data.c`). That half is a nibble-RLE image at
  SPR + 0x9200, 200 rows once expanded (`battle_gfx_decompress_attack_spritesheet.c`; the
  repository's `monster_combat_review.attack_pixels` reads it, checked against the retail MIPS),
  uploaded with the 32-row strip at + 0x8200 below it. Read from the upper sheet instead, a
  swing comes out in scattered pieces (the first S1 GIF did).
- **Event poses** are not in the battle sheets: animation ids 500+ come from
  `EVENT/EVTCHR.BIN` banks (0x7800 bytes each, their own SEQ, 40 SHP frames, CLUT, image),
  loaded per scene by `LoadEvtchr 0x58`. Chapter I shows 617 of their frames across 26 banks
  (`../campaign/CHAPTER1_EVENT_POSES_FX.md`).
- **Event extras**: event-only units (ids 0x80 and up) are often given a named character's
  sheet in the ENTD (Goug, event 0A5: units 129-133 on Ramza's) while an EvtchrPalette makes
  them draw both image and colours from the EVTCHR bank: they are someone else on a borrowed
  body. The Studio leaves such uses out of the sheet's person (`spritestudio.extra`: 516 of
  3,982 uses, chapters 1-4).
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
  kneel, KO, throw) plus the body family's armed poses `units.ARMED` (TYPE1: 86, 87, 89,
  90, 135, 136, 138, 139; TYPE2: 76, 79, 84, 140, 144, 147; `tools/actor_storage_study.py`)
  and its held still pose `units.STILL` (DEFEND 25 / 26 while Defending, every human family;
  Stop and Petrify hold the idle frame, STAND is not ripped; 2026-12-20). Anything else is a
  new cost.
- The engine plays its own fixed sequences (idle, walk, the blows, and since 2026-12-20 the
  level-up cheer, SEQ 0x1c from frames already in the bank: `cheer.inc`): a pose ripped here is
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
7. Everything ripped ships through the ISO extractor (the user's rule, 2026-12-19: « tout ce
   qu'on rip doit derrière être exprimé pour être extrait via notre extracteur ISO »). The
   Studio writes decisions only (`manifest/sprites/<person>.json`: verdicts, substitutes, the
   look); the generators (`units.py`, `weapons.py`, `common_actors.py`, `opening_assets.py`)
   read them and rebuild every shipped frame from the disc, so `make from-iso` in an empty
   clone reproduces it and `tools/golden.py check` holds. Nothing the Studio renders (TI
   frames, GIFs, sheets under `x/`) is ever copied into a bank. A decision that moves a bank
   ships with its record committed and `golden.json` re-recorded (`make golden-refresh`,
   run by the ship-gate). The first reader (2026-12-19): `units.approved_look(file)` -- an
   **approved look** applies to every frame the generators convert from that person's
   sheets (`fftu`, `fftw`, the opening's actors and scene poses, the menus' job sprites,
   the world map's Ramza, the campaign scenes' standing actors; `save()` writes the
   person's `sheets` for it). No approved record: the shipped converter, no byte moves.
   With a frame, `approved_look(file, frame)` adds that pose's **approved shift** (S7)
   as the look's `shift`: `units.sprite` moves the pose by (dx, dy) TI pixels inside its
   16 x 26 cell, eyes included. Claude only proposes a shift (`fft-sprites shift`); the
   user's (the arrows in the pose panel) is the one the generators read.
   The second (S6, producer side): `tools/sprite_kept.py`, what a scene generator asks
   for each pose a scene plays -- `resolve(person, pid)` (itself if native30 or kept and
   approved, its substitute if dropped with one, else None), `record(person, pid)` (its
   208-byte frame from the disc under the approved look and shift), `kept(person)`; only approved
   verdicts count. Its consumer is the Scene Studio's scene generator (M2b): a kept pose
   enters a bank when a scene that plays it is built, not before. The armed-pose fix (2026-12-19) is the model:
   a generator change, from-iso clean, 202/221 golden files identical, the rest re-recorded.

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
- `tools/bin/fft-sprites`: the CLI (`characters`, `show`, `anims`, `notes`, `reply`, `look`,
  `decide`, `propose`, `gif`, `serve`).
- Records: `manifest/sprites/<person>.json` (`FFT_STUDIO_SPRITE_1`): disc and converter
  hashes, per pose and per costume sheet a verdict {kept|dropped} {proposed|approved} with
  note and substitute, notes with replies. Not committed while the user reviews (like the map
  records, they ship with their milestone): once approved, a record is committed and the
  generators read it (rule 7), never a Studio output. Events in `x/sprite-studio/events.jsonl`.
- Pose ids: `"84"` is frame 84 of the canonical sheet's SHP; `"E3:210"` is frame 0xd2 of
  EVTCHR bank 3 (frames from 0xd2 come from the bank, `battle_gfx_select_unit_shp_frame`).
- `make -C games/fft sprite-studio-test` (~2 s, the local disc): SEQ idle timing, TI frames
  = `fftu.bin` byte for byte, Chapter I's 617 EVTCHR frames, clusters, verdict rules.

## 6. Milestones

| # | Milestone | Done when |
|---|---|---|
| **S1** | **By character: battle and scene poses animated, PS1 vs TI, uses, costs, arbitration (web)** | done 2026-12-19, below |
| S2 | Every person opens: the human sheets are there; creatures and monsters (CYOKO, MON, OTHER, ARUTE, KANZEN, RUKA) need the `other_actors` / `monster_body_assets` converters behind the same API; global pivots across characters (all scene-unique poses of Chapter I, with their kilobytes) | every catalogue entry opens and plays; a converter failure shows with its reason |
| **S3** | **The 3DS client (Studios > Sprites), separate from the map Studio's: PS1 top, TI bottom, same player, verdicts and notes synced both ways** | done 2026-12-19, below |
| S4 | Scene poses in context: a scene's gesture sequence (consecutive UnitAnim ops of one unit, with the event's waits) played as one animation; each line linked to its moment in the Scene Studio (`?scene=SSS&t=<ps1>`, the picture from its `/api/scenes/SSS` timeline); EvtchrPalette CLUT swaps; the 77 Chapter I frames wider than 16 TI px with options (two records, crop, rescale) | each scene pose plays in its scene's order; the link opens the scene |
| S5 | Bank and budget: kept set per chapter charged to `campaign/budget_ledger.json` as measured; substitutions (a dropped pose replaced by its representative) written where scenes need them | `budget_ledger.py --check` green with the kept set |
| S6 | Ship: the kept set becomes the chapter's actor frames through `common_actors` (descriptor committed, frames rebuilt by `make from-iso`), try-in-game on ti3ds-pc | a kept pose plays in a battle or scene on ti3ds-pc. Producer done 2026-12-19 (`tools/sprite_kept.py`, rule 7); the bank entry comes with the Scene Studio's M2b |
| S7 | Per-character TI look: done in S1 (below), read by every generator (2026-12-19). Per-pose shift inside the 16 x 26 cell, up to 4 TI pixels each way, done 2026-12-19: record `poses[pid].shift`, the arrows in the pose panel, `fft-sprites shift`, `units.sprite(look['shift'])` (Ramza 151: +2 columns bring back its 28 cut source pixels). Left: a per-pose crop, if a shift is ever not enough | a tuned pose rebuilds byte for byte from its record |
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

- **The TI look per character** (tab « Look TI du personnage », user 2026-12-19, like the map
  Studio's Look): the knobs of `units.sprite` (scale, light, contrast, fill, grey vote, black
  line, FFT line, face lightening, eyes; `units.LOOK` is the shipped look, and with it
  `fftu.bin`, `units.h` and `fftw.bin` rebuild byte for byte). Many poses of the character
  at once (native30, combat, scenes, kept + undecided, the chosen animation, all), each
  with its PS1 reference above; a **sweep** shows one row per value of a knob. A look saved
  on the page is approved for that character (Claude only proposes: `fft-sprites look
  PERSON KNOB=V --propose`) and applies across the Studio: TI pictures, duplicates and bytes.
  « Mesurer les Ko » measures the set under the look beside the shipped look.

Ramza, measured (all four chapters, his three sheets, event extras left out): 535 poses,
176 of them in battle, 358 seen only in scenes, every one of those in a single scene; all
of them 78.1 KB, native30 5.2 KB, combat 24.1 KB, scenes 56.5 KB. The arbitration proposes
131 drops (indiscernible on the TI within 8 px, or frames the converter cannot make),
leaving 70.2 KB, mostly scene-unique poses for the user to judge.

### S3 as built (2026-12-19)

- **The Studios chooser** (`tools/ti3ds/src/studio_spr.inc`): the 3DS command grid had room
  for one button, so a single « Studios » command opens Cartes, Effets, Sprites and Scènes
  (the Scene Studio's player, `studio_scn.inc`).
- **Sprites** lists Chapter I's 27 characters that open (verdict counts, look state, open
  notes). A character's page: the PS1 pose on the top screen (x4, with its verdict, uses,
  bytes, notes) and the TI pose below (x6 on the LCD's greys, SELECT a map grey), its
  neighbours x2 with a verdict bar. Keys: d-pad left/right a pose, up/down or L/R the
  next pose with no verdict of the user's, A keep, X drop, Y an animation of the pose (L/R
  another), B back; buttons Garder, Écarter, Valider (Claude's proposal as it is), Note
  (keyboard), Look OK (the look in force approved).
- **Sync** (`studio/sprite_tds.py`; `fft-sprites sync`, or `fft-sprites serve --3ds`): the
  PC pushes `studio/spr/list.txt` and the open character's poses, animations, info and two
  SPP1 picture files (only what changed, shas in `index.txt`), and applies the console's
  `studio/spr/out/*.json` as the user's. A round costs 0.5 s; a character is rebuilt when
  its record changes (3-8 s, Ramza's 404 poses: 192 KB PS1 + 105 KB TI).
- QA in Azahar (a private home, port 8097, test gateway 8792): verdict, approval, note and
  look went console -> record -> console; `test_3ds_bridge` replays it in memory.
- FURAIA (Teta) has no attack half (one byte past +0x9200): its attack frames now say so
  instead of failing the whole character.

**Fixed (2026-12-19)**: the shipped armed bodies (`fftw.bin`, the opening's actors) were
built from the upper sheet, not the attack half, and the Chemists (TYPE2 bodies, whose
strike is `TYPE3.SEQ`) from TYPE1's frame numbers. Every generator now reads a frame
through `units.page()` and the poses of `units.ARMED`, re-derived from the disc's scripts by
`test_armed_frames`.

## 7. Open questions for the user

- Characters after Ramza: the Chapter I cast in census order is proposed.
- The duplicate threshold: 8 TI pixels proposed (0 px already pools 46 of Ramza's poses).
- A dropped scene pose: substituted by its representative (S5) or cut from the scene.
- Event poses wider than 16 TI px: two records (+77 x 161 bytes in Chapter I) or a crop.
