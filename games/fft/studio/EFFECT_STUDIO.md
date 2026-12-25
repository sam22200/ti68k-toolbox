# The Effects Studio: combat effects, PS1 original against the TI battle (plan and state)

What the user asked (2026-12-19, dictated): a ripper for the combat and magic effects, used
**mainly on the 3DS** as its own sub-menu beside the map Studio's, to see where the effects
are going. It lists the effects -- starting from the ones already selected (plan V3,
`../campaign/EFFECT_PLAN.md`; verdicts in `../campaign/EFFECT_CHOICES.md`) -- with their size
and look; for each one it shows the **PS1 original** next to the **TI rendering in a real
battle** (the engine drawing it on a real battlefield, not a mock-up). **Categories**: one
ripped effect can serve several abilities that look alike, so the Studio groups them and
proposes reuse (one bank for similar effects). The PS1 side is rendered on the PC and pushed
to the console; the conversion choices may be made by Claude on the PC.

**Effects shipping is frozen** (user 2026-12-17: the campaign first). This is a review and
rip tool: it never changes what the shipped build draws, its banks, `effects.json`, the
`Makefile` export lines or the budgets. A candidate bank it exports lives under
`x/studio/effects/` and is staged only in the review carrier.

**Everything ripped ships through the ISO extractor** (the user's rule, 2026-12-19: « tout
ce qu'on rip doit derrière être exprimé pour être extrait via notre extracteur ISO »). The
Studio records choices; it never supplies bytes:
- Its outputs (PS1 and TI films, decoded frames, features, `groups.json`, candidate banks,
  all under `x/studio/effects/`) are review material. No generator reads them and no bank
  is copied from them; `make from-iso` neither needs nor builds them.
- An effect reaches the TI only through its line in `campaign/effects.json`
  (`tools/effect_manifest.py`): the `effect_export.py` arguments a human chose and the
  SHA-256 of the bank they produce. The campaign `Makefile` rebuilds every bank from the
  disc with that line, `make effects-check` re-exports and compares the hashes, and
  `golden.json` holds the banks (`make from-iso`, then `tools/golden.py check`).
- E3's verdicts are also lines of the shared decision ledger (`DECISION_LEDGER.md`):
  `ledger.write('effects', EID, 'verdict', ...)` through `ledger.safe`, with the options
  offered and their features (group, bytes, cycles), as the other Studios do.
- E3's verdicts go to a committed record, `manifest/effects/<EID>.json` (verdict, the
  export arguments of the chosen variant, the representative a shared effect points to;
  choices only, no disc bytes), as the map records in `manifest/maps/`.
- E5 turns an approved record into its `effects.json` line (a shared effect: its abilities
  mapped onto the representative's bank, never a copied file), runs `effect_manifest.py
  record`, and ships with `golden.json` re-recorded by the merge gate (the files its build moves; from-iso
  nightly, `campaign/MERGE_GATE.md`).
- The three natives (Holy, Meteor, Holy Explosion) are the manifest's existing exception:
  recorded programs, hashed, nothing to rebuild. E4 films them and changes nothing.
- E1 and E2 moved no shipped byte: `golden-refresh` on the E2 merge left `golden.json`
  unchanged (221/221).

## What the 3DS can and cannot do (checked 2026-12-19)

| Question | Answer |
|---|---|
| Play the PS1 original on the console | **No.** The console runs the TI-89 emulator only; a PS1 battle needs the disc, the pinned pcsx core and minutes of emulation a cast (`effect_film_ps1.py`). The PC films it and pushes the frames. |
| Show the PS1 frames | **Yes.** The top screen is 400x240 RGB565 (`studio_top`): a 320x240 PS1 frame fits at 1:1. A new colour film format (`FXC1`: one 256-colour palette, frames XOR'd with the last and run-length coded, like `FXA1`) keeps a 2-3 s cast to a few hundred KB on the SD. |
| Show the TI rendering | **Yes, two ways.** (1) the PC's film of the engine (`FXA1`, the map Studio's tile format, decoded by `st_fx_decode`), (2) later, the console's own emulator running the battle build with the effect staged, as `fxfilm.c` does for surface effects. M1 uses (1). |
| Convert (trim, scale, keep layers) on the console | **No**, and not needed: `effect_export.py` and the carrier are Python and PC C. The console shows the result and carries the user's notes and choices back. |
| Measure the frame cost | On the PC (`check_capacity_render.py --fx-abil`, `effect_triage.py`); the console shows the figures. |

## How each side is made

**PS1: the original in a real Gariland battle** (`effect_review.battle_frames` /
`effect_film_ps1.py`): the ability's skill set poked onto Ramza, all of it learned, MP held,
the menu driven to it, the battle filmed. The skill set and index come from the disc
(`battle.Disc.skillset`, ability -> effect from `g_battle_effect_ability_ids`). **Monster
techniques (E2)** are cast by Ramza too: Goblin's monster set 0xB3 gets the technique in its
slot 0 (`g_main_ability_monster_skillset_abilities`, 0x80065bc4, poked in RAM), and a
monster set's Act menu lists its techniques directly, one level less than a human set's
(`effect_film_ps1.py` takes that path for a set >= 0xB0). A range under 2 is widened to 4
in RAM (`g_main_ability_range_data`, vertical tolerance off) so the default aim, a unit on
the roofs, is a valid target; a range-0 ability is cast on Ramza. Nothing on the disc
changes (`fxstudio.stage`, `effect_film_ps1.py --poke`). Window: the dim/brightness/motion
rule of `battle_frames`, the decoder's length; a film where nothing dims or moves is
flagged "cast not seen".

**TI: the engine's own battle frame** (`effect_review.build_carrier` + `film`, the
`check_capacity_render.c` battle-fx carrier: Gariland's real board, the real camera, the
dim, the victim's pain, the damage number; the duel board of `swordart_gif.py`). Shipped
effects are filmed from their `effects.json` arguments; an unshipped one from a candidate
bank (`effect_export.py`, the recipe's "normale" variant), labelled as a candidate. The
carrier is the battle's C compiled on the PC: its screens are the calculator's by the
project's PC = TI checksum contract; the 68000 film on ti3ds-pc comes with E4. The TI window
is known, not detected (`effect_review.ti_span`: from the carrier's first frame, the wash's
`ticks` plus 20). Holy, Meteor and Holy Explosion ship as native programs: their TI side
is filmed off the chapter's own `@N` index entry and `ffpz_*.bin` program
(`fxstudio.native_entry`, effect_review's prim path), on the same carrier and board.

**An effect that only darkens** (every part B-F: Black Ink, E337) draws nothing on the
exporter's black ground and came out empty. `effect_export.drawn_ims` then draws it on white
and turns it over: a black body, light grey edges, a white outline for the dimmed map. Only a
render with nothing lit takes that path, so every other bank keeps its bytes. The black needs
no engine change: a pixel both opaque and in the rim plane is black on any map (`rows_of`).
`--factor 0.5` gives a larger body. « Couches » still draws such an effect empty.

**One clock** (`effect-to-ti.md` §0a "it plays at x1"): PS1 at 59.5 fps, TI at 30, each side
indexed by its own rate, the shorter one holds its last picture.

## Milestones

| | Milestone | State |
|---|---|---|
| **E1** | The catalogue: plan V3's 86 assets (16 shipped + 30 + 20 + 20) with their abilities, tier, category, kind (picture / generator), shipped bytes or the triage's upper bounds; reuse groups (plan factoring + same category); web client on port 8095; **3 effects** (Fire 2 shipped, Cure 2 and Ice 2 candidates) filmed both sides; the 3DS sub-menu "Studio effets" playing both films (PS1 top, TI bottom) | **done** 2026-12-19 (measures below; checked in Azahar) |
| E2 | Every human-ability asset of the plan filmed both sides (batch job, resumable, cached); monster techniques staged on a monster caster (the formation's own unit, `chapter_audit.py`'s battles); reuse proposals measured (silhouette and colour similarity of the decoded effects, not only names), shown as groups with one representative | **done** 2026-12-19 (measures below; web and Azahar checked) |
| E3 | Notes and decisions both ways (web, 3DS, CLI `fft-effects notes/reply/decide`), as the map Studio: per effect a verdict (keep / variant / share with X / drop), the variant knobs (`--keep`, `--scale`, `--fit`, gain pool) as proposals Claude renders on the PC and pushes back; verdicts committed as `manifest/effects/<EID>.json` (the record E5 builds from); **coverage suggestions** (the user, 2026-12-20: « tu me guides / suggères qu'un effet pourra être utilisé pour couvrir tel ou tel autre effet, genre Potion pourrait servir Ether »): every ability of the game whose effect has no bank of its own (393 distinct effects on the disc, 86 in the plan) gets the planned bank that would cover it, ranked by the decoded likeness (shape first: a colour swap is cheap in four greys) and by family (items, same spell line), each proposal a one-click "partager avec X" verdict | **built** 2026-12-20 (below; web and Azahar checked) |
| E4 | The 68000 film: the battle build with the candidate bank staged, filmed on ti3ds-pc through the DEBUG page's Cast action (`gen-cast-keys`), cycles per frame against 418,810 / ~310,000 for a new effect; then on the console's own emulator (as `fxfilm.c`) | **built, no figure yet**: the carrier it drives (`check_capacity_render.py`, `core-capacity-render-check`) is broken on this tree, even with no effect (below); the console's own film is not done |
| E5 | Ship path, only after the freeze is lifted by the user: an approved record writes the `effects.json` entry, the `Makefile` line and the `EFFECT_CHOICES` row (`effect-to-ti.md` §11m), measured against the 180,000-byte nominal earmark; the bank is rebuilt from the disc (`from-iso`, `golden-refresh`), never taken from the Studio | **built as a dry run** (`fft-effects ship ID`); applying stays frozen |

## E1: what was measured (2026-12-19)

| Effect | TI side | TI | PS1 | Console files |
|---|---|---|---|---|
| E017 Fire 2 | shipped bank, 2,666 B, 17 pictures, 12.1 fps | 1.50 s | 3.65 s (217 frames) | `ps1.fxc` 2.6 MB, `ti.fxa` 18 KB |
| E025 Ice 2 | candidate "normale", 4,576 B, 23 pictures, 12.3 fps | 1.97 s | 3.78 s (225 frames) | 2.3 MB, 21 KB |
| E002 Cure 2 | candidate "normale", 387 B, 12 pictures, 15 fps | 0.90 s | 3.55 s (211 frames) | 1.6 MB, -- |

- A film costs ~25 s of PS1 emulation (cached under `ps1raw/`) and ~20 s for the TI carrier.
- What the pairs show already: the shipped Fire 2 plays in 1.5 s against the original's 3.65 s
  (`--speed 1.8` in `effects.json`); the Cure 2 candidate keeps the light column but loses
  most of the green sparkles (387 B: a variant to try in E3, not a verdict).
- The PS1 film is the heavy part on the SD: ~2 MB per effect at 30 fps (every other PS1
  frame). 86 effects would be ~180 MB: fine on the SD, a few seconds of Wi-Fi each.
  Halving the frame rate or cropping to the effect's box are the levers if it matters.
- The catalogue's sizes for unfilmed effects are the triage's upper bounds or the plan's
  6 KB rate; a filmed effect shows its exported bank's real bytes.
- The 3DS sub-menu pauses the calculator while open (no emulation behind the film) and
  restores its speed on exit. Keys: up/down list, A play, L/R or left/right the previous or
  next filmed effect, Y slow (x1/4), B back.
- The commands grid now holds 13 buttons at a 27-pixel pitch; it fits 14. A fifteenth needs
  a "Studios" chooser (scenes, sprites and effects behind one button).

## E2: what was measured (2026-12-19)

- **All 86 assets filmed on the PS1 side, 81 on the TI side.** 47 staged on Ramza's own
  human set, 39 through a monster set (`--poke`: the technique written into the Goblin set
  0xB3, range widened to 4 when below 2). No TI film then for five: Holy, Meteor and Holy
  Explosion were native programs (filmed since 2026-12-21, point 4), Shell has nothing to export,
  Quake does not fit the pool even as one picture (9,512 B against 3,000).
- **One cast still not seen**: Sword Spirit (E133) through the monster set; the film is
  kept, flagged "CAST NON VU", and left out of the groups' saving.
- The batch: `fft-effects batch` (4 workers, resumable: a film already made is skipped,
  `--force` redoes, `--retry` redoes the failed), ~2.5 min per film at 4 workers, the 77
  remaining in one run with no failure. `x/studio/effects/` holds 3.4 GB (2.3 GB of raw
  PS1 frames, 221 MB of console PS1 films, 1.8 MB of TI films).
- **Likeness is measured on the decoded effect, not on the battle film**: `effect_anim.py
  --render` draws the effect alone on black from the disc's data (generators included,
  3-40 s each, cached under `decoded/`). The battle film failed as a measure: the camera
  pans and zooms, the dim fades and status labels came up, so idle or tiny melee hits
  looked alike (0.95-0.98) and Ice 2 / Ice 4 did not (0.66).
- Features: silhouette (heat map cropped to itself, 8x8, scale-free) 0.30, colours (12 hues
  by saturation + 3 greys) 0.45, size 0.10, length 0.10, rhythm 0.05. Over 83 effects the
  pair scores sit at median 0.49, p90 0.73, p99 0.84; grouping at 0.80 (average link) gives
  **18 groups, 55 effects, ~155 KB** that one bank per group would spare (a ceiling: a
  shared bank still needs E3's verdict and E4's measure).
- What the measure agrees with: Fire 2 / Fire 4 0.80, Flare / Fire 4 0.88, Stasis Sword /
  Split Punch 0.91, Dark Sword / Shellbust Stab 0.89. What it does not: the plan's
  colour-swap pairs (Protect / Shell, Poison / Poison Nail, Cure 2 / Potion, Slow / Stop
  0.30-0.58): same shape, other colours; a palette swap is cheap on the TI's four greys,
  so E3 judges those by eye, not by this score.

## E3-E5: how a verdict becomes a bank (2026-12-20)

- **The record** `manifest/effects/<EID>.json` (`FFT_EFFECT_1`, choices only, committed):
  the verdict (`keep` / `variant` + its name / `share` + `share_with` / `drop`, its state,
  who, when, a note), the variants (`args`, pool `fx` or `gain`, who proposed them) and the
  notes with their replies. `studio/fxdecide.py`. The user's verdict (web, 3DS, CLI
  `--by user`) is approved at once and written to the decision ledger; Claude's
  (`fft-effects decide`) is a proposal the user validates in one click (web "Valider la
  proposition", 3DS X > "Valider la proposition de Claude").
- **Variants**: `fft-effects variant E025 petit -- --scale 0.45 --keep 0,1` exports from
  the disc into `x/studio/effects/E025/variants/petit/` and films it on the same TI carrier
  as E1 (`ti.gif`, figures in `meta.json`); the web shows each next to the shipped or
  candidate film, "Choisir" makes it the verdict.
- **Coverage** (`fft-effects coverage [--refresh]`, `x/studio/effects/coverage.json`, the
  web's "Couverture" view): every effect an ability of the disc plays that the plan does
  not rip, with the three planned banks closest to it. Weights: silhouette 0.45, size,
  length and rhythm 0.15 each, colour 0.10 (a palette swap is free in four greys), plus 0.05
  for the same family (`Hi-`/`X-`/`Mega` and the trailing number stripped: Ether / Hi-Ether,
  Fire / Fire 3). A reason is written beside each ("même famille, même silhouette, autre
  couleur (recoloriable)"); "Partager avec X" records the share verdict on the unplanned
  effect. On the catalogue each planned card says how many it could cover ("couvre N").
  **Memory** (2026-12-20: twice a ~20 GB python took the whole Claude app down): each
  `effect_anim` render runs in its own systemd scope under `RENDER_MEM` (2G), at most
  `HEAVY_WORKERS` (3) at once, a frame past 1 Mpx is shrunk before it is read, and only the
  per-effect `features.json` summaries are held. A render past `RENDER_SECONDS` (240 s) is
  stopped and kept as failed (`decoded/failed`), like a crash: E071-E080 never end
  (`effect_anim --render` loops on them, a tool bug not fixed yet), and a coverage run does
  not try them again. Run the whole job in a scope too:
  `systemd-run --user --scope -p MemoryMax=6G -p MemorySwapMax=0 fft-effects coverage --refresh`.
- **Every effect of the game, by category** (2026-12-21, `studio/fxcatalog.py`; web
  "Catégories", `fft-effects categories` / `category ID KEY`): the 384 effect files the
  disc's abilities play, not only the plan's 86, each with its family (Fire 3 -> Fire), its
  skill sets and jobs. The category is CLAUDE'S PROPOSAL, computed, never stored: the plan's
  own, else a planned family's, else support abilities "Sans effet visible", else Claude's
  hand list, else the name rules, else the skill set; six categories join the plan's
  (Invocation, Chant/danse, Parole, Géomancie, Sans effet visible, À classer). The user's
  pick lands in the record (`category` {value, by, at}, a ledger line) and wins everywhere,
  the catalogue's rows included. On 2026-12-21 none was left "À classer".
- **Share picked by hand** (2026-12-21, `fxcatalog.share_pick`/`similar`; web "Partager à la
  main" in the decision panel, 3DS decision "Partager…"): the whole game's list (not the
  "Sans effet visible" ones) sorted by likeness (coverage.json and the measured near ones
  first, then the same family, the same category, the rest), by category or by job; Y cycles
  the sort on the console, L/R jumps a group. A planned effect LENDS its bank to an unplanned
  one (Fire 2 picks Fire: Fire is played by Fire 2's bank); otherwise the effect borrows the
  picked one's. The console writes `{"type": "share", "key", "share_with"}` and reads
  `all.txt` (every effect: id, name, category, label, jobs, family, planned, light) and
  ID.txt's line 16 (the ids most like it), both pushed by `push_3ds`. On the console
  (user 2026-12-21, "il faudrait pouvoir lire l'effet ressemblant côte à côte en mode PS1"):
  X plays the chosen row's PS1 film beside the effect's own on the top screen, one clock,
  in a loop (an unfilmed one says `fft-effects film EID`; the 86 filmed PS1 films, every
  one already pushed, take 230 MB of SD); Select shows the legend (the light, grey = not
  planned, ▶ = a PS1 film, the groups); A asks first, saying who plays whose bank.
- **TI light** (2026-12-21, thresholds the user approved; `fxstudio.light`): every filmed
  TI bank gets green, orange or red, the worse of its speed and its size: green at >= 10 fps
  and <= 4 KB, red under 6 fps or over 6 KB (Fire 2 12.1 fps / 2.6 KB green, Flare 2.5 fps
  red). The pool is no criterion: the exporter builds every bank against it. Shown as a pill
  on the web cards and detail, a dot on the 3DS list, a line under the thumbnail, the
  detail's TI line and the decision screen (list.txt's last column g/o/r). On 2026-12-21:
  35 green, 25 orange, 21 red, 5 without a TI film.
- **E4, cycles** (`fft-effects cycles E025 [--variant N]`, web "Mesurer", `studio/fxcycles.py`):
  the export staged alone in an arena directory with a one-row `ffex` index (a shipped
  effect uses the chapter's own banks), then `check_capacity_render.py --case battle-fx
  --fx-abil ... --measure-only` with the shipping effect flags: the 13-actor board, PC
  checksum = TI checksum, `ti-cycles` per frame over the whole cast (`--fx-frames`, the
  effect's ticks plus 60, at least 90). Kept in `cycles.json` (or the variant's
  `meta.json`): peak, mean, frames over 310,000 (the authoring budget) and over 418,810
  (the accepted combat-effect peak).
- **E4's carrier fixed (2026-12-21)**: `check_capacity_render.c` now asks for Gariland's
  door with its chapter (`261`: the 68000 scenario module has no FFT_DEFAULT_CHAPTER and
  read a bare 61 as Orbonne's), so PC = TI holds; and with `--fx-image` the wind-up's bank
  unpack is marked a stall again (it ran in MOD_FX and set the image's own `frame_stall`).
  `fxcycles` prices the ordinary frames only: the cold ones (the scenario's load, the
  unpack) are kept apart (`cold_peak`, `cold`). Meteor shipped: peak 329,152, mean 234,770;
  Fire 4's candidate: 876,906 on 29 frames (its bank as exported is too dear).
  The 84 filmed effects measured 2026-12-21 (all PC = TI): 50 within the 310,000 authoring
  budget, 30 between it and 418,810, 4 above: Fire 4 876,906, Shock! 485,302, Bolt 4
  479,146, Ultima 454,354 (candidates, not shipped). The shipped ones peak at 366,780
  (Flare) at most.
  `core-capacity-render-check` itself stays red, now for a true reason: the board with no
  effect peaks at 385,754 on its 15th frame (the idle menu's reach, outside the Studio).
- **E5, the ship plan** (`fft-effects ship E025`, `studio/fxship.py`, shown on the web as
  "Livraison (E5, à blanc)"): refused without the user's approved verdict. `keep` /
  `variant`: a `bank` line in `campaign/effects.json` for the effect's main ability (its
  args and pool), a `shared` line for every other ability the disc plays the same file
  with, `ffeNNN` in `FX_BANKS`, the export rule in the campaign Makefile, a row in
  `EFFECT_CHOICES.md`; then `effect_manifest.py record` exports from the disc and stores
  the sha256. `share`: only `shared` lines pointing at the representative's bank, which
  must already ship. `drop`: nothing. **`--apply` is never run without the user's explicit
  request, effect by effect** (effects frozen since 2026-12-17); the web has no route to it.
- `shared` is a new `effects.json` kind: the index row `abil:bank:head` points another
  ability at a shipped bank (no export, no sha); `effect_manifest.py check` and `record`
  skip it, the Studio's catalogue ignores it.
- **The 3DS**: the list gains the verdict ("garder +" in orange for Claude's proposal) and
  the open-note count; in the player, X opens the decision panel (keep, share with the
  measured group's representative or the nearest effect, drop, validate Claude's proposal,
  write a note). Each choice is one JSON file in `studio/efx/out/`; the hub's effects sync
  (`fft-studio serve --3ds` runs `studio/fxtds.py` in a thread since 2026-12-25; `fft-effects
  sync` runs it alone, never beside the hub's) applies them as the user's and pushes back what changed. Checked in
  Azahar 2026-12-20: a validation and a share from the console reached the record and the
  ledger (`via` 3ds).

## The user's 3DS feedback (2026-12-20)

- **Framing**: the TI films used the export's head (Choco Meteor 140 px) while the
  shipped index caps it at the camera's reach (`CAM_REACH` 82, as Blastar Punch's line
  says): the camera pointed at the sky and the effect was off screen. The films (and E4)
  now cap it like the index; the 16 films over 82 were filmed again.
- **Jobs and monsters**: `disc_tables` (version 3) reads every job's skill set (human sets
  and the monster families' 3 + 1), so each effect lists the jobs that hold its abilities;
  an effect whose abilities are only in monster sets carries the "monstre" tag (web filter
  "Monstres", console " · monstre").
- **Sizes**: an unfilmed effect showed `~6000`, which the console's font draws as
  `-6000`. Sizes are now "2,7 Ko" (shipped or filmed) and "est. 6 Ko" (the plan's rate);
  the measured group's "~ X" became "proche de X".
- **What each bank covers**: the console's list and the web show the abilities that play
  the same file ("Joue", e.g. Potion's items) and the unplanned effects its bank would
  cover at 0.70 or more ("Couvrirait aussi").
- **Near-identical groups proposed by Claude** (`fft-effects twins [--propose]`): the plan's
  effects grouped shape-first (cover_score, average link at 0.80): 18 groups, 54 effects.
  Each non-representative got a **proposed** share verdict (31 records, the user approves
  or rejects each); a group whose representative is a recorded program (Meteor, Holy
  Explosion) is skipped. Poison Nail / Goblin Punch measures 0.67 (silhouette 0.82, size
  and rhythm apart) and was proposed by hand, as the user's own example.
- **Forgotten effects** (`fft-effects forgotten`, web "Oubliés", console tier "Oublié" at
  the end of the list): unplanned effects that no planned bank covers at 0.70, ranked by
  abilities and jobs. Suggestions to read, never ripped.
- **Autoplay on the console's list** (user 2026-12-20): the chosen effect's PS1 film plays
  on the top screen as soon as the cursor rests 0.25 s, its TI film beside it at x1 (the
  centre 144 of 160 columns: the PS1 keeps 256 of the 400); the top screen is not touch, so
  A, or a tap on the row's ▶, opens the TI detail. Built; not yet seen in Azahar (the shared
  instance was another session's).
- **Fast scroll**: on the console list, up/down held past a third of a second moves one
  row every two frames.
- **Bug reporter**: the map Studio's reporter is being factored for every ripper by the
  Scene Studio's session; the Effects Studio will plug into it rather than carry its own.

## Decision menu, the user's second round (2026-12-21)

The user will spend a long time in the console's decision menu, with many round trips:
its experience comes first. Order approved: 1+2, 6, 5, 3, 4; 7 planned after 5.
1. Text under the TI thumbnail cut off: one line a fact (c6789e4).
2. Decision: the TI x2 on top, the PS1 at a third beside it (c6789e4).
6. TI light green / orange / red (0d75f07, thresholds above).
5. Every effect pre-categorised by Claude, the user decides (da7b65b); the share picked by
   hand from the whole game, by likeness, category or job (2cb0524).
3. Notes dictated: the decision's "Note" opens the Studios' shared reporter
   (studio_rep.inc): dictated through the paired gateway or typed, on the whole picture,
   a point or a zone of the PS1 or the TI, with the core's effect kinds
   (`reports.KINDS['effects']`); the clock stops while it is open; `fxtds` reads it with
   `reports.read` (the frames shown land in the note's context).
4. Effects ripped as code (Holy, Meteor, Holy Explosion) now have their TI film: the
   carrier already played an `@N` entry (effect_review `--prim`), only the Studio refused
   it. No carrier change. Their variants stay out (a program is not a bank). Their light
   counts a picture a tick (30 fps) and the program's bytes: all three green.
7. **Several Claude renders on one click** (built 2026-12-21): web « 🤖 Rendus par Claude »
   (« ↻ Nouveaux rendus » once Claude made some) in the decision panel, 3DS decision
   « Rendus par Claude (3 variantes) » (outbox `{"type": "ask"}`). The request lands in the
   record's `asks` (`fxdecide.ask`, the studio core's `ask_add`: the same one twice while it
   waits is one); no API credit: the open session sees it in `fft-studio asks --watch`
   (`ASK effets E019 #1 …`) or `fft-effects asks`, picks three export settings from the
   effect's light, size and fps, and answers `fft-effects claude-variants E019
   "petit=--scale 0.6" "court=--keep 0,2" "gain=--scale 0.8@gain"`: recorded by Claude,
   filmed three at once (~25 s), the request closed.
   - Cache: a variant's `meta.json` keeps `hash` (`fxdecide.settings_hash`: the effect, its
     arguments, the pool's numbers, effect_export.py and effect_review.py); settings already
     filmed for that effect are copied, not filmed again. A new exporter films again.
   - Shown side by side with their lights (web: the Variantes row, 🤖 on Claude's; 3DS: in
     the decision panel ◀▶/L/R swaps the TI film for a variant, its light and figures on the
     top screen, the first entry then reads « Retenir la variante X »). The console gets
     ID.txt's line 17 (`name|light|bytes|fps|peak;…`, the last four, peak empty until
     measured) and `ID~NAME.fxa`.

## Layers, tone and kept images on the console (user 2026-12-21, order c, a, b)

- **(c) Kept images** (built): the decision's « Images gardées… » shows the bank's images (6
  a row, each the centre of the first filmed frame that draws it); A drops or keeps one, X
  keeps all, Y « retenir ». The top screen replays the effect without the dropped ones as
  the engine would (`(tick - 1) * kept / ticks`, the same duration), with the kept count,
  fps, size and light at once. The size is an estimate (the film's ZX0 rate on the kept
  raw bytes: ZX0 packs whole pool blocks, not images); « Retenir » sends the source indices
  (`{"type": "frames"}`), `fxdecide.kept_variant` records `images-N` (the effect's own
  arguments + `--frames`) and films it: the exact figures and light come back as a variant.
  - `effect_export --frames 0,2,5-9` (the source images kept, before the pool's own
    decimation, the pace kept) and `--sizes JSON` (each image's raw bytes and source
    index, the archive): both neutral by default, the shipped banks unchanged (byte-equal).
  - The carrier built with `-DCAP_FX_TRACE` prints `fxshow FRAME TICK IMAGE` a filmed
    frame (test code only); `fxstudio._ti` keeps it as `EID/images.json`, the console's
    `ID.img`. `fft-effects images [ID ...]` makes it for a film made before.
- **(a) Layers** (built): a layer is one emitter of the effect file (`--keep`'s numbers,
  plus `mesh`). `effect_export --layers DIR` renders each alone at the export's own scale,
  framing and thresholds (neutral: the bank is byte-equal with or without it):
  `layers.npz` (0 none, 1 light, 2 white, the TI's 160x100 window, ground at row 86),
  `layers.json` (draws, pixels) and `sheet.png` (a row a layer, to name them).
  `fft-effects layers [ID ...]` runs it for every bank effect into `EID/layers/`
  (`studio/fxlayers.py`).
  - Titles: `manifest/effects/EID.json` `layers {inst: {title, by, core}}`, written by
    Claude (`fft-effects layer ID INST "TITRE" --core|--light`) from the sheet, corrected
    by the user on the web page (a field a layer under « Couches »). `core` marks the
    effect's heart, ticked first; without it, the export's `--keep`, else every layer.
  - Console: Décision → « Couches… » lists the layers (✓, number, title); A ticks, X goes
    back to the proposal, Y « rendu exact sur le PC ». The top screen plays the ticked layers composited
    (highest level, black rim, over the TI film's first picture; a layer's film is cropped
    to its emitter, so it decodes at any size -- the 160x100 check had left it grey until
    2026-12-21) at the bank's pace, with the estimated images,
    fps, bytes and light. The estimate counts the composite as `rows_of` lays an image out,
    calibrated by the PC on the export's own layers (ID.lay's `calib`: Stasis Sword 1.135)
    and decimated to the pool; « Retenir » sends `{"type": "layers"}`,
    `fxlayers.kept_variant` records `couches-…` (the effect's own arguments, `--keep`
    replaced) and films it: the exact figures come back as a variant.
  - Files: `ID.lay` (line 1 `n frames ticks archive raw parts cap x y calib`, then
    `inst|ticked|title`), `ID_L<inst>.fxa` (FXA1, cropped to the whole effect).
- **(b) Tone** (built): `effect_export --tone L,C`, like a sprite's light and contrast:
  L adds 8 luminance a step, C spreads it around the middle of the halo and core cuts
  (15 % a step); the cuts are still measured on the untoned picture. None or `0,0`:
  byte-equal (Fire 2 checked; L or C moves the bank: 4,944 o -> 4,917 at +1,0, 5,069 at
  0,+2). The layers follow the same tone. Console: Décision → « Ton… », two knobs -3..+3,
  Y « filmer »: `{"type": "tone"}` -> `fxlayers.tone_variant` records `ton-lLcC` (the
  effect's own arguments + `--tone`) and films it; it comes back as a variant.

## Claude's look: categories and families (user 2026-12-21)

The user asked for "un gros travail d'IA pour catégoriser les effets magiques, genre pour les
regroupements". Every effect the game plays (384) was looked at by Claude, as pictures:
`fxai.sheets(dest)` decodes eight active frames per effect into one cropped sheet (k <= 2),
next to the measured neighbours (`fxai.neighbours`, `cover_score`).

- **What is stored**: the record's `ai {shape, motion, element, scale, summary, family {id,
  head, confidence}, by: claude, at, state}`. The words come from `fxai.TAXONOMY` (shape,
  motion, element, scale), checked by `fxai.check`; the summary is one French sentence of
  what is seen. Colour is ignored: on four greys a family is the same silhouette, motion and
  rough size, so one bank could play for all its members.
- **States**: `proposed` until the user decides; `approved` keeps it, `overridden` stores
  the user's fields (`ai.user`, shown over Claude's by `fxai.view`). A new pass never
  overwrites a decided look: it lands beside it as `ai.next`. Decisions go to the ledger.
- **How it was made (2026-12-21)**: six agents looked at 64 sheets each and named free
  families (145 slugs, 70 single); five agents, one per shape group, reconciled them on the
  sheets: 136 families, 55 of one effect, plus `nothing-visible` for the 37 effects whose
  decoded frames draw nothing. Heads prefer a shipped, then a planned member.
- **Where it is used**: the web Catégories view groups by family (head first, ★, sentence,
  confidence, Valider / Corriger), « Partager… » sorts « par famille (IA) » first, the
  detail shows the sentence with Valider (POST `/api/effects/ID/ai`). The console's
  `all.txt` carries two more columns (family, head 1/0) for its new first share sort
  « famille (IA) »; `ID.txt` line 18 (`state|summary|words`) shows under the Decision films,
  and the Decision menu's « Valider la description de Claude » (« regard » until 2026-12-21)
  sends `ai approved` back.
  `fxcatalog.similar` puts the family's members before any measure.

- **Every console request says where it is** (user 2026-12-21: "il faut absolument un
  spinner ou indicateur clair"): the Decision panel and the Ton, Couches and Images pages
  show a strip for the last request: three turning dots and « envoyé au PC… N s » while the
  JSON is on the SD, « le PC calcule (export
  + film)… » once `pull` took a ton, layers or images request (deleted as soon as taken, its
  `.err` read in that state too), then ✓ « prêt » when
  the effect's ID.txt changes (an FNV hash of the file: the SD's stat has no mtime): the
  new variant is reloaded and shown by itself. A failed request comes back as
  `out/NAME.json.err` (fxtds.pull writes it, deletes the request): ✕ and the PC's reason.
  « Demander 3 variantes à Claude » goes « Demandé à Claude : en attente qu'il le prenne »,
  « Claude y travaille » (`claude_variants` marks the request `working`), « prêt » (`done`):
  ID.txt's line 19, `fxdecide.ask_state`. The decision panel stays open meanwhile, that row
  grey with moving dots, and a request still waiting is followed again after another effect
  or a restart (`efx_ask_resume`, user 2026-12-24); a Claude session keeps `fft-studio asks --watch`
  under Monitor and answers each with `fft-effects claude-variants`.
- **Who listens, before sending** (user 2026-12-25: "peut-être le client peut faire un ping
  avant", after a request nobody had read): with no request followed, the Decision panel's
  strip says « PC absent : tes choix restent sur la 3DS », « PC relié · aucune session Claude
  n'écoute » or « PC relié · Claude écoute » (red, orange, green), and a request sent meanwhile
  says it is kept. The console is the HTTP server, so the ping is the PC's own: a read or
  write in `studio/efx/` in the last 30 s (`api_efx_t`); `claude.txt` is 1 while a session ran
  `fft-studio asks` or `fft-effects asks` in the last 60 s (`core.watching`,
  `x/studio/claude-watch`). The console opens it, like a followed request's `ID.txt`, only once
  the PC has written it (`api_fs_gen`): an open in `studio/efx/`, hundreds of files, takes the SD
  about 0.35 s, and four a second left the page at 2.7 fps (2026-12-25). For the same reason never
  list that folder on the real console (`ti-3ds ls studio/efx`: ten minutes, the API waits). `efxstate` gives `pc` (-1 not known yet) and `claude`.
  **Time per change** (Fire 2, 2026-12-21): 27.5 s was export 9.1 + the battle carrier's
  build 18.0 + film 0.3. The carrier is data-independent: `fxstudio.carrier` builds it once
  per ability, defines and code state (`x/studio/carriers/`), so a change is now the export
  alone, 3.9-8.1 s for one to three layers, and the sync loop ticks every second (3 s
  before). The 68000's peak of each variant (`fxcycles.measure`, ~22 s) runs in a thread
  after the film is pushed (`fxtds.measure_later`): the console says « cycles : mesure… »
  until the next push carries it, as line 17's fifth field, coloured against the 310k
  author budget and the 418,810 accepted peak. The pull reads the console each second; the
  push (it hashes every film, ~250 MB) goes at once after a request, else every 5 s.
  **Second pass** (2026-12-22, user's « B+C+H et les bugs », « Aussi le cache D »), measured
  click to picture in Azahar, carrier built: Ton 13.2 → 3.8 s (Fire 2), 15.2 → 6.3 s
  (Reflect); a set with no combo 12.5 → 9.8 s; retaining a combo 2.9 → 2.0 s. What moved:
  the decoder's render (`effect_anim.render`, 7 of the export's 8.6 s) is kept on disk when
  `$FFT_RENDER_CACHE` names a folder (`fxstudio` sets `x/studio/renders/`, ~80 KB an
  effect): a Ton re-quantises a kept render (export 8.6 → 1.2 s, the bank byte for byte the
  same); `fft-effects renders` keeps every filmed effect's render ahead (~6 s each). The
  carrier's key is now the C it is built from (games/fft and runtime, indexed blobs and
  diff, plus effect_review.py): a Studio decision (a tracked `ledger.jsonl` line) or a
  Python change no longer rebuilds it (+17 s). After a request the push sends that effect
  only (`push_3ds(keys)`, ~0.2 s of CPU; Azahar's HTTP ~0.5 s a file); the web's PNGs and
  GIF are written behind (`fxdecide.web_later`, 1.6 s). The PC reads the console every
  0.25 s, the console its job every 0.25 s. On the Couches page, once the PC's film of a set
  with no combo is back, the top plays it with its exact bytes, fps and cycles.
  **Layer combinations filmed ahead** (the user, 2026-12-21, « Oui, lance-le »): every
  combination is out of reach (80 effects with layers, 179,212; E027 alone 32,767), so
  `fft-effects combos` films those of the 49 effects with at most six layers, 939 films
  (~35 min on three workers, ~20 MB: Fire 2's 63 are 1.34 MB), resumable, into
  `EID/combos/<mask hex>/` (mask bit i = layers.json's i-th layer). The push sends `ID.cmb`
  ("mask bytes fps" a line; a combo whose layers changed is left out) and `ID_K<mask>.fxa`;
  on the console's Couches page the ticked set's film plays at once with its exact bytes and
  fps (« film TI exact (calculé d'avance) »), no strip; Y retains it, the PC serving the
  combo's film without filming again (`_filmed_with` looks in combos/ too). A set with no
  combo keeps the composite and the strip. Combos carry no cycles (939 x 22 s); a retained
  one is measured like any variant. The
  exact render cannot run on the console: the bank is built by the Python exporter from the
  PS1 source; the console's immediate approximation is the layers' composite. Rows that can
  do nothing are grey with the reason (no proposal from Claude, no description yet, an
  effect made by a routine: « générateur », no images and no layers, also said on its sheet).

## P5: colour-blind likeness and verdicts by family (2026-12-22)

Tooling only: effects stay frozen until the end of Chapter I, nothing is approved here.

- **Colour-blind likeness** (`fxshape.py`): each pixel's brightest channel over the
  effect's own 99th percentile, thresholded at 0.25, cropped in space and time, 16 steps of
  a 12 x 12 grid, blurred; score = 0.70 shape (mean cosine) + 0.15 size + 0.15 length.
  On the 345 decoded effects: **162 pairs at 0.95+, 26 groups, 86 effects**
  (`x/studio/effects/colour_twins.json`). E2's colour-weighted likeness had 105 of them
  under 0.80; `cover_score` only two (Frog / Zombie / Chicken, 0.99 here). **Protect /
  Shell and Cure 2 / Potion are not colour swaps**: their art differs (Cure 2 / Potion
  0.39, Protect / Protect 2 0.43), and Shell's decoded film is empty (its PS1 film is not).
  Inside plan V3 the only pair is Death Sentence / Accumulate (0.99).
  `fxshape.propose` writes Claude's `share` toward a planned or shipped representative
  (high at 0.97+, medium else), never over the user's verdict.
- **Verdicts by family** (`fxfamily.py`): `fxai.families` (136), the user judges a head,
  each member inherits it as Claude's proposal (keep/variant -> share with the head, share
  X -> share X, drop -> drop) with a confidence (high: family 0.80+ and colour-blind 0.80+
  to the head; low: under 0.60 or unmeasured), which the batch approval reads
  (`fxdecide.decide(confidence=)`; `studio/batch.py`: high = the block, judged on a
  sample, the rest one by one). `nothing-visible` (37) never inherits.
  On the server's 384 records: 135 heads, 212 members would inherit (74 high, 89 medium,
  49 low); the 20 biggest families' heads cover 128 effects, the 40 biggest 200.

## How to run it

```sh
fft-studio serve                   # http://<PC>:8091/effects/ (the four Studios, hub.py)
fft-effects serve                  # the Effects Studio alone, http://<PC>:8095/
fft-effects list [--tier 1]        # the catalogue: tier, category, abilities, sizes
fft-effects film E017              # both sides again (PS1 minutes, cached; TI ~20 s)
fft-effects batch [E017 ...] [--force|--retry] [--workers 4]   # film every asset not yet filmed
fft-effects groups [--refresh]     # the measured groups (decoded frames; first run ~17 min)
fft-effects push-3ds [E017 ...]    # the list and the films to the console's SD
fft-effects 3ds play id=E017 --shot DIR   # Claude drives the console's « Studio effets » (state, tap, key, verdict, note...)
fft-effects notes | reply E025 1 "texte" | decide E025 share --share E023 --note "..."
fft-effects variant E025 petit -- --scale 0.45    # recorded, exported, filmed on the TI side
fft-effects colour-twins [--proof F.png] [--propose]   # P5: same shapes, colours aside
fft-effects families [--propose]   # P5: each family's head, what its members inherit
fft-effects coverage [--refresh]   # unplanned effects -> the planned banks that could play them
fft-effects cycles E025            # E4: ti-cycles per frame of the cast on the battle carrier
fft-effects asks [--all]           # « Rendus par Claude » waiting (also in fft-studio asks)
fft-effects claude-variants E019 "petit=--scale 0.6" ...   # Claude's answer: three renders
fft-effects ship E025              # E5: what an approved verdict would write (dry run)
fft-effects sync [--once]          # the hub's effects sync alone (never beside fft-studio serve --3ds)
```

Code: `studio/fxstudio.py` (catalogue, films, encodings, push), `studio/fxdecide.py`
(records, variants, coverage), `studio/fxcycles.py` (E4), `studio/fxshape.py` and `studio/fxfamily.py` (P5), `studio/fxship.py` (E5),
`studio/fxtds.py` (3DS sync), `studio/fxserver.py` (HTTP),
`studio/web/effects.html` (the page, no build step), `tools/bin/fft-effects` (CLI),
`studio/test_fxstudio.py` (in `make studio-test`, no disc), console side
`tools/ti3ds/src/studio_efx.inc`. Local only, never committed: `x/studio/effects/`
(catalogue cache, films, candidate banks: disc-derived).
