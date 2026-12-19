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
(`battle.Disc.skillset`, ability -> effect from `g_battle_effect_ability_ids`), so any
staged ability of a human skill set can be filmed; monster techniques need a monster caster
(M2). Window: the dim/brightness/motion rule of `battle_frames`, the decoder's length.

**TI: the engine's own battle frame** (`effect_review.build_carrier` + `film`, the
`check_capacity_render.c` battle-fx carrier: Gariland's real board, the real camera, the
dim, the victim's pain, the damage number; the duel board of `swordart_gif.py`). Shipped
effects are filmed from their `effects.json` arguments; an unshipped one from a candidate
bank (`effect_export.py`, the recipe's "normale" variant), labelled as a candidate. The
carrier is the battle's C compiled on the PC: its screens are the calculator's by the
project's PC = TI checksum contract; the 68000 film on ti3ds-pc comes with M4.

**One clock** (`effect-to-ti.md` §0a "it plays at x1"): PS1 at 59.5 fps, TI at 30, each side
indexed by its own rate, the shorter one holds its last picture.

## Milestones

| | Milestone | State |
|---|---|---|
| **E1** | The catalogue: plan V3's 86 assets (16 shipped + 30 + 20 + 20) with their abilities, tier, category, kind (picture / generator), shipped bytes or the triage's upper bounds; reuse groups (plan factoring + same category); web client on port 8095; **3 effects** (Fire 2 shipped, Cure 2 and Ice 2 candidates) filmed both sides; the 3DS sub-menu "Studio effets" playing both films (PS1 top, TI bottom) | **done** 2026-12-19 (measures below; checked in Azahar) |
| E2 | Every human-ability asset of the plan filmed both sides (batch job, resumable, cached); monster techniques staged on a monster caster (the formation's own unit, `chapter_audit.py`'s battles); reuse proposals measured (silhouette and colour similarity of the decoded effects, not only names), shown as groups with one representative | planned |
| E3 | Notes and decisions both ways (web, 3DS, CLI `fft-effects notes/reply/decide`), as the map Studio: per effect a verdict (keep / variant / share with X / drop), the variant knobs (`--keep`, `--scale`, `--fit`, gain pool) as proposals Claude renders on the PC and pushes back | planned |
| E4 | The 68000 film: the battle build with the candidate bank staged, filmed on ti3ds-pc through the DEBUG page's Cast action (`gen-cast-keys`), cycles per frame against 418,810 / ~310,000 for a new effect; then on the console's own emulator (as `fxfilm.c`) | planned |
| E5 | Ship path, only after the freeze is lifted by the user: an approved verdict writes the `effects.json` entry, the `Makefile` line and the `EFFECT_CHOICES` row (`effect-to-ti.md` §11m), measured against the 180,000-byte nominal earmark | planned, frozen |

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

## How to run it

```sh
fft-effects serve                  # http://<PC>:8095/ (map 8091, scenes 8093, sprites 8096)
fft-effects list [--tier 1]        # the catalogue: tier, category, abilities, sizes
fft-effects film E017              # both sides again (PS1 minutes, cached; TI ~20 s)
fft-effects push-3ds [E017 ...]    # the list and the films to the console's SD
```

Code: `studio/fxstudio.py` (catalogue, films, encodings, push), `studio/fxserver.py` (HTTP),
`studio/web/effects.html` (the page, no build step), `tools/bin/fft-effects` (CLI),
`studio/test_fxstudio.py` (in `make studio-test`, no disc), console side
`tools/ti3ds/src/studio_efx.inc`. Local only, never committed: `x/studio/effects/`
(catalogue cache, films, candidate banks: disc-derived).
