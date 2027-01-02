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
- Stored once as an LZSA1 stream in the common banks `ffca..ffcf` (the job bodies in the core's,
  a chapter's own people after them)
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
   ships with its record committed and `golden.json` re-recorded (by the merge gate for the
   files its build moves, from-iso nightly: `campaign/MERGE_GATE.md`). The first reader (2026-12-19): `units.approved_look(file)` -- an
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
  WalkToAnim 0x79, UnitAnimRotate 0x8c; unit 0, every unit there is, gives one use per unit
  of the ENTD, `everyone`), with LoadEvtchr's bank; the EVTCHR banks decoded
  (SEQ, 40 SHP frames, 256 x 200 image, CLUTs). Matches the Chapter I census exactly (26
  banks, 617 frames shown).
- `tools/action_anims.py`: which battle actions play which animation (BATTLE.BIN ability
  animation table 0x80093e10, charge sets 0x80093de8, weapon table 0x80094364, and 49
  systemic uses with the decompilation function that triggers each).
- `studio/sprite_server.py` (under `/sprites/` on the Studio server, `fft-studio serve`, port 8091;
  alone on 8096) and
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

Bulk proposals (a person's poses) go to the shared batch approval, not a screen of their
own: entries from `batch.entry('sprites', person, 'pose:PID', verdict, confidence, why)` (or
`'anim:AKEY'`, `'look'`), then `batch.create`; the user judges them on `/batch/`
(`STUDIO_CORE.md` § P1-M1).

**A look approved makes that batch on its own** (`lookposes.py`, user 2026-12-23): from the web,
the console or a batch, the live hub proposes the character's poses at once, and only the ones
the TI draws (`manifest/useful_poses.json`):
- battle: native30, already shipped and under the approved look. The engine plays nothing else,
  so no other battle pose is ever proposed;
- scenes: the event poses left on screen after the chapter's budget (P2 below), the ones already
  seen in a film left out (`manifest/scene_poses.json`). An approved one is drawn at the next build
  of its scene (`lookposes.allowed`).
  One the user drops for another (`decide(..., 'dropped', substitute=)`) is drawn as that other
  (`lookposes.swapped`: 01c's last ring E6:248, broken at the TI's scale, as E6:247).
  An actor's time on screen ends with the first snapshot without it (`posebudget.leaves`).
- Chapter I, 2026-12-23: 40 poses to show in all, 26 for the eight approved characters that have
  any, out of some 200 to 500 poses each.
Every other pose is `useless` (hidden on the web unless asked, `Poses` filter; not on the
console; no scene gate waits for it) or `later` (a scene not traced yet, a story battle's lines).
After new traces or a budget change: `lookposes.py --refresh CHAPTER` (~5 min); `--list` shows
what is left, `--all` runs the chain for every approved look.

A sheet the disc holds under two ids (KNIGHT_M is 61 and 100; seven of Chapter I's jobs) has one
owner (`person()['twins']`): in the scenes too it follows its approved look and the budget.

## 6. Milestones

| # | Milestone | Done when |
|---|---|---|
| **S1** | **By character: battle and scene poses animated, PS1 vs TI, uses, costs, arbitration (web)** | done 2026-12-19, below |
| S2 | Every person opens: the human sheets are there; creatures and monsters (CYOKO, MON, OTHER, ARUTE, KANZEN, RUKA) need the `other_actors` / `monster_body_assets` converters behind the same API; global pivots across characters (all scene-unique poses of Chapter I, with their kilobytes) | every catalogue entry opens and plays; a converter failure shows with its reason |
| **S3** | **The 3DS client (Studios > Sprites), separate from the map Studio's: PS1 top, TI bottom, same player, verdicts and notes synced both ways** | done 2026-12-19, below |
| S4 | Scene poses in context: a scene's gesture sequence (consecutive UnitAnim ops of one unit, with the event's waits) played as one animation; each line linked to its moment in the Scene Studio (`?scene=SSS&t=<ps1>`, the picture from its `/api/scenes/SSS` timeline); EvtchrPalette CLUT swaps; the 77 Chapter I frames wider than 16 TI px with options (two records, crop, rescale) | each scene pose plays in its scene's order; the link opens the scene |
| S5 | Bank and budget: kept set per chapter charged to `campaign/budget_ledger.json` as measured; substitutions (a dropped pose replaced by its representative) written where scenes need them | `budget_ledger.py --check` green with the kept set |
| S6 | Ship: the kept set becomes the chapter's actor frames through `common_actors` (descriptor committed, frames rebuilt by `make from-iso`), try-in-game on ti3ds-pc | a kept pose plays in a battle or scene on ti3ds-pc. Producer done 2026-12-19 (`tools/sprite_kept.py`, rule 7); the bank entry comes with the Scene Studio's M2b |
| S7 | Per-character TI look: done in S1 (below), read by every generator (2026-12-19). Per-pose shift inside the 16 x 26 cell, up to 4 TI pixels each way, done 2026-12-19: record `poses[pid].shift`, the arrows in the pose panel, `fft-sprites shift`, and a pose's touch-up `poses[pid].pixels` (`fft-sprites pixels`, 2026-12-28: single pixels, valid under the look they were drawn on; the 3DS shows the PC's picture for it), `units.sprite(look['shift'])` (Ramza 151: +2 columns bring back its 28 cut source pixels). Left: a per-pose crop, if a shift is ever not enough | a tuned pose rebuilds byte for byte from its record |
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
  actions, scenes (count, appearances, list with links to the Scene Studio, `http://<host>:8091/scenes/?scene=<scenario>`), measured bytes, the nearest pose on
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
  requests in the Studios' one outbox (`studio/out/`, `"studio": "sprites"`) as the user's. A round costs 0.5 s; a character is rebuilt when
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

## 8. The user's 3DS review (2026-12-20): the plan

What they asked, relayed by the session that started this one (their ten points, in their
order), and what the Studio does about each. Claude proposes, the user decides; every rip
stays reproducible by `make from-iso` + golden.

**Structure first (R1-R3): it changes the flow.**

| # | Their point | The change |
|---|---|---|
| R1 | 1, 2, 9: who is who; every job is open from Chapter I; monsters missing; fast scroll | The list in five groups: **jobs** (the 20 generic jobs, men and women, whatever the chapter), **main** (Ramza, Delita, Orlandu), **secondary, battle and scene**, **secondary, scene only** (Chapter I's cast split by whether a battle's ENTD, story or random, holds them: a proposal, the user moves a character), **monsters** (Chapter I's). Each row shows the character from the front (PS1 frame 9, head and shoulders). Up/down held scrolls fast. Monsters are listed; opening one waits for their converter (the battle draws them through FMB1, not `units.sprite`) |
| R2 | 4: one base setting per character first | Opening a character starts on its **base look**: a few representative poses, PS1 above, TI below, the knobs editable on the console (light, contrast, fill, black line, FFT line, face, eyes, scale), the PC re-rendering each change. Claude proposes a look; until the user validates one, the animations stay closed. It governs every frame of the character (`units.approved_look`, rule 7) |
| R3 | 3: work by animation, not by pose; say what the pictures are | After the look, the character's **animations to rip**: one line each (both facings together), its uses (battle actions, scene appearances), its frames, how many are new beyond native30 and how many Claude proposes to drop (indistinguishable on the TI, or already in another kept animation). A verdict on an animation writes its poses' verdicts (kept: its poses kept but the ones proposed dropped with a substitute; dropped: its poses dropped unless another kept animation plays them), so `sprite_kept` and the generators are unchanged. The animation page plays it, PS1 reconstruction above and TI below, with a legend on screen: which picture is which, which facing |

**Then (R4-R7):**

| # | Their point | The change |
|---|---|---|
| R4 | 5, 6: the top screen; consistency | The top screen labelled "reconstruction PS1"; beside it the same pose on the main characters whose look is already validated, for their greys and contrast |
| R5 | 7: see it in the game | A validated animation played on a TI battle background (a shipped map view), at the unit's place and size |
| R6 | 8: portraits | Portraits ripped with several settings (milestone SP) |
| R7 | 10: a bug reporter in every ripper | Factored by the Scene Studio's session for the three Studios; the Sprite Studio plugs it in |

**State (R1-R3 done, 2026-12-20, `feat/fft-sprite-studio-flow`).** Measured in the sandbox:
- **R1**: 64 rows (38 job sheets, 3 main, 7 + 5 secondary, 11 monsters); `faces.spp` carries
  their 28 x 26 faces under one 255-colour palette (24 KB, 0.8 s).
- **R2**: `look.txt` + `tilook.spp`, with the poses REPS + the first armed one.
  - A knob change is a `looktry` request. It is held in `sprite_tds.TRIAL` and nothing is
    saved. The page shows how many poses the frame cuts under the trial against the look
    in force (0.7 s).
    - Ramza: scale 0.5 cuts 35 poses, 0.6 cuts 120, 0.65 cuts 423, 0.7 cuts 511 (of 534).
    - The console draws the trial itself on each press (2026-12-23), portrait included:
      `tools/ti3ds/src/studio_sprlook.inc`, the C twin of `units.sprite` and
      `common_portraits.convert`, on `looksrc.spp` / `psrc.spp` (the source drawings). 3 ms in
      Azahar; it was 3 s through the PC (polled every 2 s). The PC gets the trial after half a
      second of rest and still counts the cut poses. **A rule changed in `units.sprite` is
      changed there too**: `make -C games/fft sprlook-test`.
    - The animations and pose pages too (user 2026-12-24: ~10 s through the PC after a new look):
      `src.txt` / `src.spp` hold every pose's source and face, sent once (Ramza, 375 poses: 197 KB);
      `spr_fresh` draws a pose the first time it is shown under the knobs, tried ones included.
  - A validates the look: `set_look(by='user')`, then the ledger.
  - A cut pose stays listed with its warning. Only a converter error hides one: before
    this, a scale change silently hid the poses it cut, and their animations with them.
- **R3**: `animlist.txt`. Each battle animation adding poses beyond native30 is one item,
  named in French from the decompilation's names (`battle.h` and the ability tables, via
  `action_anims`). Each Chapter I scene holding the character's gestures is one more item.
  - Ramza: 389 SEQ animations become 75 items, Algus 62, a Chemist 57.
  - `spritestudio.decide_anim` writes the verdict down to the poses, and the ledger
    (`anim`, subject `KEY/anim:K`) records it.
    - kept: all its poses kept, except one the user dropped. A Claude drop with a
      substitute is approved instead.
    - dropped: all its poses dropped, except native30 poses, the user's own verdicts, and
      poses another kept animation plays.
- **Combat or scene, verified (user's idea, 2026-12-20).** Every generic job, Ramza, Delita,
  Algus and Orlandu play the same base frames in battle: 176 on TYPE1, 184 on TYPE2, every one
  flagged combat by the decompilation's tables. Every scene-only pose is an event-bank pose
  (`E<bank>:<frame>`). So a combat pose is a base frame and a scene pose an event-bank frame,
  with no exception. Generic jobs do have scene poses: soldiers in Chapter I scenes, 180 uses.
- **R7 (2026-12-20)**: the shared reporter (`studio_rep.inc`, `reports.py`) is plugged into
  every character page.
  - It opens with START or a tap on the header, or with the pose page's Signaler button,
    which replaces the old text-only Note.
  - It shows the pose on screen, PS1 or TI (on the look page, the trial's TI pose), and the
    animation holds while the report is open.
  - Kinds (`reports.KINDS['sprites']`): gris / contraste, contour, pixels coupés,
    yeux / visage, mauvaise pose, pose manquante, rythme, autre.
  - The pull makes it a note of the character (pose, animation), with its kind, side, point
    or zone and page in `note.report`, and the ledger records it.
  - The old `note` request is still read.
- **S1-S17 (user's notes, 2026-12-21)**, each handled under its name:
  - S1: the look page's knob help sits in a two-line band at the top screen's foot, never
    cut.
  - S12: `spritestudio.STAGED` sorts people a battle loads but who never act into the
    scenes-only group. Their ENTD flags cannot tell them apart: Teta at Zeakden is 0x84,
    always present and immortal, like Delita, who fights. Their battle animations are not
    listed.
  - S13: a step's mirror reaches the console (`pose:wait:1`), which is how Spin Fist turns.
    A scene gesture is held `SCENE_HOLD` (30/60 s): Teta's 01C was twelve held poses played
    2/60 s apiece. Dash has only two poses; its forward lunge is the battle engine's
    movement, not the animation's.
  - S16: battle animations showing the same poses are one row, and they play in turn. One
    verdict decides them all; its key is the member that already holds a verdict. On the
    animations page, A or X moves to the next animation still to decide. SELECT shows only
    those still to decide: the others are dimmed and skipped, and the header counts them.
  - S17, widened by P2: Claude's proposal (`propose`) also drops a battle animation's middle
    images, with the kept image before it as substitute. `posebudget.frame_rule` keeps the
    first, the last, the longest held and one in two of the others. An evenly paced
    animation (a turn, a cycle, Treasure's eight facings) gets the same rule, flagged moyenne.
    - The rule keeps a pose that a kept image of any other battle animation shows.
    - Most of a person's poses are one-image scene gestures (Ramza: 492 of 535), where the
      S16 prefilter is the lever.
- **P2, sprites by rules (user 2026-12-22)**: `posebudget.py CHAPTER [--json F] [--propose]`
  keeps about a quarter of the poses only a chapter's scenes play; the room won stays margin.
  - Score per scene gesture, from the PS1 traces (`x/studio/scenes/S/ps1/cast.json`): time on
    screen x distance to the nearest native30 pose / LZSA1 bytes. A speaker's unique gesture
    during their line is always kept; a kept gesture ships its frame-rule images; every other
    pose becomes its nearest battle pose.
  - Each proposal carries `confidence` (haute, moyenne, basse) and its reason. Basse:
    no battle pose to compare, or held 2 s or more and over 64 px from it.
  - A gesture shorter than the traces' 0.5 s sampling is never seen there: it counts as brief.
  - S2: the look page's Par défaut button (Y) tries the look shipped today (`units.LOOK`);
    A validates it.
  - S7, S6, S8, S9 are new converter knobs (`units.sprite`), each neutral in `units.LOOK`:
    `fftu.bin`, `fftw.bin`, `units.h` and `weapons.h` are rebuilt byte for byte.
    - S7: Tête éclaircie lightens the rows above the chin, the skin apart; Vêtements foncés
      darkens the rows under it.
    - S6: Matières marquées finds the materials as the palette's ramps of rising luminance
      (`units.ramps`) and darkens the cells where two of them meet.
    - S8: the height, gap and row of the redrawn eyes.
    - `inks` (Cape blanche, rouge noir; the user, 2027-01-01): a white mage's palette given greys
      one by one (`units.INKS`: cloth white, red black, skin white; 1 the man, 2 the woman with
      light locks); in the head the plain vote, so that the face stays white on every pose.
    - `wide` (Corps élargi): k source columns repeated under the chin (`units.widened`; the male
      Geomancer, 3).
    - S9: Reflet blanc des yeux makes FFT's white CRT glint in the face (colour 2) skin.
- **Yeux protégés** (`eye_guard`, user 2026-12-23, on in `units.LOOK`): « éviter les yeux en carré
  noir 2x2 ou en L », and the ones that swing during the walk; the model is Delita's walk.
  - The walk raises the whole body 0, 1 or 2 source pixels; at 0.6 each height was cut into TI
    rows another way, so the face flickered. Every frame is now cut at the middle height
    (`walk_bob` in `units.py`), the one that keeps the most shades in the hair. The legs take up
    the difference (`SHIN`): taken at the neck, it ate the chin, the collar and the shoulder.
  - Steady did not mean frozen (« on a l'impression que la tête est figée »): the low frames
    (9, 13) sit one whole TI row lower, eyes included, and the hair keeps the shades of the
    frame's own cut, slid onto the steady head. The user chose this « D » on GIFs over a peak-only
    bounce, a two-row one, and the hair with its outline too (closer to the unguarded one).
  - The eyes are the pair two columns apart in the lightest skin, not the two largest black
    groups: the knight's lock of hair was taken for an eye.
  - Both eyes on one row; black beside them turns dark grey, a dark pixel right over or under
    them one grey lighter (Algus's brow and collar made them longer), and no other pixel of the
    face moves: a white cut there wiped its shades (user 2026-12-23, « trop violent »).
    Between the two eyes, light grey at most (Ramza, user 2026-12-23; 18 bodies).
  - The eyes look ahead (user 2026-12-23: « on a voulu trop centrer les yeux »; the game's bodies
    stand at 45 degrees): a turned face's front eye is against the edge of the face, softened to
    dark grey (80 bodies of 85), in a column worked out once a body on the walk's middle frame, so
    no step moves it. Pose 4 is pose 2 mirrored.
    Pose 3, facing us, is centred.
  - The other poses: the walk's face is searched in them (`find_walk_face`) and its eyes used;
    Ramza's pose 36 had them on a shadow. No eyes on a body seen from the back.
  - Knobs `eye_mid` (the darkest grey between the eyes), `eye_dx`, `eye_dy` (position, the greys
    around them follow). All the eyes' knobs are in the « Yeux » list: a section of the web page,
    the « Yeux » tab (or SELECT) on the console. The rules, to read first: `fft-assets`' `references/faces-and-eyes.md`.
  - Front walk, frames 9-13, without -> with: bodies whose eyes move 90 -> 8 (three of them
    beasts), a black pixel beside an eye 370 images of 445 -> 0.
  - S10: S8 and S9 are the « Yeux » list's knobs (« Avancé » until 2026-12-23): the tabs Base | Yeux | Portrait in the look page's header (2026-12-24), or SELECT, switch lists, and the
    list scrolls (9 rows).
  - S3: the look page's Claude button (L) asks the Claude session left open on the PC for a
    look; no API credits are used. `ss.ask(key, 'look')` puts it in the record's `asks`,
    and `fft-studio asks --watch` lists it as `ASK sprites KEY … un look de base proposé`.
    - Claude answers with `fft-sprites look KEY KNOB=V... --propose`, which closes the
      request.
    - On a person with no approved look, the answer is the proposed look. Beside an approved
      look it waits in `look_claude`: the button becomes « Sa propo », L tries it and A
      validates it.
  - S14: the console lists every monster on the disc, whatever its chapter, like the jobs:
    sixteen ordinary families (sheets 134-149, DORA2 the Hydra) and the special ones
    (Byblos, the Lucavi, Reis's dragon…), each under its name. Those on their own SHP
    (MON, CYOKO) open since S2 (below); the demons and bosses since 2026-12-25
    (`monster_appearance.BOSSES`, in no bank; Altima's two forms at their own scale); DAMI, a test card, stays « bientôt ».
    The web list shows the console's groups, titles and French names, and every monster's
    PS1 picture (user 2026-12-21: « pourquoi t'as pas listé les monstres »).
  - Scene people (user 2026-12-21: « il manque le père de Ramza »): a person a scene draws
    whole from an EVTCHR bank on a borrowed body has no sheet; `EVENT_PERSONS` gives each a
    virtual sheet (`EVT_SHEET` + n) in its bank's CLUT, scene poses only, its record naming
    the bank (`EVT3_0`), never the body. Chapter I: Balbanes (bank 3 on Alma's body, 00D),
    Wiegraf's two unnamed men at the windmill (bank 26 CLUTs 2-3 on a monk's, 045): an
    archer's and a squire's design, so their pages hold only their own scene poses;
    Golagros carrying Teta off (bank 14 CLUT 1 on a thief's, 035), his only pose of his own.
    `EVENT_POSES` keeps a known person's such poses on its page: Dycedarg wounded in bed
    (bank 25, 037), Teta held at the windmill (bank 26 CLUT 4).
  - One version of a design, never a colour swap (user 2026-12-21: « on ne gérera pas les
    color swap (sprites, portrait), on rip qu'une version »): Gustav, Miluda and Golagros
    in battle are a knight in another palette (ENTD palette 3), their portrait the knight's
    face recoloured, so they have no page of their own; each monster family is one sheet in
    one palette.
  - Monsters Chapter I's census meets head the list in their own titled group « Monstres du
    chapitre 1 » (group C, web and 3DS); the others stay under « Monstres » (X).
  - S2 (monsters, 2026-12-21; user: « Les deux, groupe d'abord »): the sixteen ordinary
    monster families open through the game's own FMB1 conversion (`monster_body_assets`):
    `fmb_of` reads each family's representative job (`monster_appearance`) on the disc's job
    table (sheet, palette), recomputes its approved scale and its flying flag; `ti_frame`
    is the 64 x 64 canvas, feet (32, 44), with the bank's white outline; `cost` is the frame
    `monster_body_bank.encode` packs, plus its 2-byte offset; `native_frames` = the five
    body poses front and back (hover and flight for a flyer). Checked: the 874 frames the bank ships come
    out identical. Frames from an SP2 file (special attacks) show their reason. Goblin,
    Piscodaemon and Skeleton, on a human SHP but drawn FMB1 in battle, move to it too: a
    look approved for them under the human converter no longer applies.
  - Monsters' look (user 2026-12-24: « Oui, ajoute-les »): one per family, six knobs
    (`FMB_KNOBS`: light, contrast, fill, vote, line, FFT line), on the web and on the 3DS, whose
    converter `spr_body_render` is checked pixel for pixel (`test_sprlook.py`).
    - Fill is .25/.5/.67: a TI pixel covers 1, 2 or 4 source pixels, so a human's .34 draws .5.
    - The scale stays the family's (the formation cell); no portrait, walk view or taste ledger.
    - Eyes and materials (user 2026-12-25), in the approved look of 13 families, neutral elsewhere
      (`tools/monster_eyes.py`; the drawing rules: `faces-and-eyes.md`, « Monsters »):
      - « Yeux » list (SELECT): `m_eyes` on/off, drawing (the monster's own, or a common one), ring, position. The Bomb
        (today's drawing preferred), the tree and the Malboro have none.
      - Base list: `mat1..3`, one knob a material, for the Goblin, Skeleton, Piscodaemon and Ghoul.
      - The PC finds the eyes and sends them in `look.txt` and `src.txt` (`sprite_tds.fam_head`, `fam_pose`); the console only draws.
    - `look_record` reads only a look marked `body: FMB1`; an older one is ignored.
    - `set_look` refuses a look under which a shipped pose leaves the 48 x 40 frame.
    - The game reads an approved look through `monster_appearance.approved_look`; a proposal
      never ships, and with none approved the three banks keep their bytes.
  - S5: ZR on the look page shows, at the top, the character under the look tried beside the
    characters already in the game (`units.CHARS`, each under its look in force), the same
    three poses (`ref.txt`, `ref.spp`).
  - ZR again: the walk of the character and four others side by side, the PS1 drawing over the TI
    one, drawn by the console under the knobs tried; ZL held shows each one's look in force
    (`walk.txt`, `walk.spp`; user 2026-12-23: « cette vue est parfaite pour se rendre compte »).
  - **The walk sheet** (« Planche de marche », the list's header button or SELECT; user
    2026-12-25: is one too black or too grey beside the others?): the walk of every character and
    monster whose look is decided, the approved first, then the proposed marked « ? »; 21 at a
    time, 2x on top and at the game's size below, on the battle's grey (SELECT: the light LCD).
    - The d-pad, the stick, L/R or a drag scrolls; A or a second tap opens the look page.
    - B comes back to the same place, that walk redrawn on the console under its knobs, « * »
      while the trial is not validated.
    - The PC sends the frames ready made (`sheet.txt`, `sheet.spp`, `sprite_tds.sheet_files`:
      one box, the feet on one row, each sheet's own SEQ walk), 90 KB for 54, only when a look
      moves; the characters drawn from a scene bank only (Balbanes, Golagros…) have no walk.
  - S11: the portrait is SELECT's third list on the look page. Its knobs are clarté,
    contraste and visage éclairci (`ss.PORTRAIT_KNOBS`), tried, validated or reset like the
    look's.
    - `ss.portrait_ti` is `common_portraits.convert`, the shipped converter; neutral, its
      bytes are those shipped before S11 on the 110 human sheets.
    - The top screen shows the PS1 portrait, the TI one in force and the one tried
      (`pps1.spp`, `pti.spp`).
    - A validated conversion is a Studio decision (`rec['portrait']`). `common_portraits.approved`
      reads the user's (a proposal is not shipped) for every sheet of the person, and
      `ffcp.bin` depends on the records: the next build ships it once the record is on main
      (user's OK, 2026-12-21).
