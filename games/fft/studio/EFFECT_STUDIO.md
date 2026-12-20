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
  record`, and ships with `golden.json` re-recorded by the ship-gate's `golden-refresh`.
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
waits for E4 and the film keeps the PS1 side alone, saying why.

**One clock** (`effect-to-ti.md` §0a "it plays at x1"): PS1 at 59.5 fps, TI at 30, each side
indexed by its own rate, the shorter one holds its last picture.

## Milestones

| | Milestone | State |
|---|---|---|
| **E1** | The catalogue: plan V3's 86 assets (16 shipped + 30 + 20 + 20) with their abilities, tier, category, kind (picture / generator), shipped bytes or the triage's upper bounds; reuse groups (plan factoring + same category); web client on port 8095; **3 effects** (Fire 2 shipped, Cure 2 and Ice 2 candidates) filmed both sides; the 3DS sub-menu "Studio effets" playing both films (PS1 top, TI bottom) | **done** 2026-12-19 (measures below; checked in Azahar) |
| E2 | Every human-ability asset of the plan filmed both sides (batch job, resumable, cached); monster techniques staged on a monster caster (the formation's own unit, `chapter_audit.py`'s battles); reuse proposals measured (silhouette and colour similarity of the decoded effects, not only names), shown as groups with one representative | **done** 2026-12-19 (measures below; web and Azahar checked) |
| E3 | Notes and decisions both ways (web, 3DS, CLI `fft-effects notes/reply/decide`), as the map Studio: per effect a verdict (keep / variant / share with X / drop), the variant knobs (`--keep`, `--scale`, `--fit`, gain pool) as proposals Claude renders on the PC and pushes back; verdicts committed as `manifest/effects/<EID>.json` (the record E5 builds from); **coverage suggestions** (the user, 2026-12-20: « tu me guides / suggères qu'un effet pourra être utilisé pour couvrir tel ou tel autre effet, genre Potion pourrait servir Ether »): every ability of the game whose effect has no bank of its own (393 distinct effects on the disc, 86 in the plan) gets the planned bank that would cover it, ranked by the decoded likeness (shape first: a colour swap is cheap in four greys) and by family (items, same spell line), each proposal a one-click "partager avec X" verdict | planned |
| E4 | The 68000 film: the battle build with the candidate bank staged, filmed on ti3ds-pc through the DEBUG page's Cast action (`gen-cast-keys`), cycles per frame against 418,810 / ~310,000 for a new effect; then on the console's own emulator (as `fxfilm.c`) | planned |
| E5 | Ship path, only after the freeze is lifted by the user: an approved record writes the `effects.json` entry, the `Makefile` line and the `EFFECT_CHOICES` row (`effect-to-ti.md` §11m), measured against the 180,000-byte nominal earmark; the bank is rebuilt from the disc (`from-iso`, `golden-refresh`), never taken from the Studio | planned, frozen |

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
  0xB3, range widened to 4 when below 2). No TI film for five: Holy, Meteor and Holy
  Explosion are native programs (their 68000 film is E4), Shell has nothing to export,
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

## How to run it

```sh
fft-effects serve                  # http://<PC>:8095/ (map 8091, scenes 8093, sprites 8096)
fft-effects list [--tier 1]        # the catalogue: tier, category, abilities, sizes
fft-effects film E017              # both sides again (PS1 minutes, cached; TI ~20 s)
fft-effects batch [E017 ...] [--force|--retry] [--workers 4]   # film every asset not yet filmed
fft-effects groups [--refresh]     # the measured groups (decoded frames; first run ~17 min)
fft-effects push-3ds [E017 ...]    # the list and the films to the console's SD
```

Code: `studio/fxstudio.py` (catalogue, films, encodings, push), `studio/fxserver.py` (HTTP),
`studio/web/effects.html` (the page, no build step), `tools/bin/fft-effects` (CLI),
`studio/test_fxstudio.py` (in `make studio-test`, no disc), console side
`tools/ti3ds/src/studio_efx.inc`. Local only, never committed: `x/studio/effects/`
(catalogue cache, films, candidate banks: disc-derived).
