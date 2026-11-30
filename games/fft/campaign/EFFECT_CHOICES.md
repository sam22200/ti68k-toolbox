# Which extraction was chosen for each effect, and why

**A bank in `data/` whose command was never written down is a dead end.** The
disc is the source of truth and the bank is a derivative: a year from now the
only way to make the same picture again is the exact `effect_export.py` line
that made it. The `Makefile` holds that line so the build reproduces it; this
file holds the *decision* -- which of the variants was picked, what the other
two cost, and what the person who looked at them was weighing.

The procedure is `effect-to-ti.md` §0a: `effect_review.py` renders four panels
(the original, then TI normale / gain / contraste), each captioned with its own
size and frame rate, filmed on Gariland's real board. A human picks one. The
chosen line goes into the `Makefile`, the row goes here, and the review GIF's
`ti-view --decision` marker is cleared.

**Target: under 10 KB a bank.** The plan is seventy-five effects against roughly
400 KB of archive once Chapters II to IV are reserved for, so anything much
above ten is spending somebody else's budget.

## Decided

| Ability | Effect | Retenu | Octets | Images | Pourquoi |
|---|---|---|---|---|---|
| `0x09b` Stasis Sword | E163 | `--keep 0,2,3,4,5,6,9,10 --fit 400` | 5 527 | 24 | les blocs de glace et la pointe ; sans le `--fit` la colonne arrive à moitié haute |
| `0x09c` Split Punch | E164 | `--keep 0,1,8 --fit 400` | 7 677 | 32 | la lame géante est l'effet ; elle doit faire la même hauteur que Lightning Stab |
| `0x09d` Crush Punch | E165 | `--keep 0,3,5` | 4 186 | 21 | la pointe, le nuage, les lames de sol |
| `0x09e` Lightning Stab | E166 | `--keep 0,1,8 --scale 0.62` | 3 824 | 13 | **l'éclair est accessoire, la lame est le sujet** ; agrandie à ~3 hauteurs de perso |
| `0x09f` Holy Explosion | E167 | natif `@1`, 41 ticks | 0 | — | routine MIPS, pas une fonte de quads : rendue par `fx_ringstack`, zéro archive |
| `0x0a4` Dark Sword | E172 | `--keep 0,3,4 --fit 64` | 3 114 | 22 | le croissant seul ; ses deux gerbes sont un disque blanc qui avale la case |
| `0x0a5` Night Sword | E173 | `--keep 0,1,2` | 6 385 | 32 | la boule, la lame, la traînée |

## Awaiting a verdict

All measured 2026-11-30. Sheets in `x/fx-review/`, pinned with
`ti-view --decision`.

| Ability | Effect | normale | gain | contraste |
|---|---|---|---|---|
| `0x011` Fire 2 | E017 | 7 126 o · 15,0 fps · 38 img | 3 967 o · 4,3 fps · 11 img | 7 288 o · 15,0 fps |
| `0x01f` Flare | E031 | 6 345 o · 7,5 fps · 18 img | 3 607 o · 1,7 fps · 4 img | **6 035 o · 7,7 fps** |
| `0x020` Haste | E032 | 5 055 o · 15,0 fps · 24 img | 4 070 o · 7,5 fps · 12 img | 5 210 o · 15,0 fps |

**Fire 2.** The trim `--keep 0,1` is itself the finding: emitter 0 is only the
trail, and the explosion is the flat-heavy emitter 1 that "drop the light"
would throw away (`effect-to-ti.md` §2). **Staged** -- the original dims to 7.2
of a bright 52.9 for 4.55 s (`effect_stage_set.py 0x0b 1`). Shipped at
`--speed 1.8`: 42 ticks instead of 76, 1.40 s instead of 2.53, and not one byte
different.

**Flare.** The contrast variant looks like the one to take: a clean white
against the dimmed scenery where the normal one is a mid-grey disc, **and it is
smaller** (6 035 against 6 345). That is a coincidence of how the fringe
compresses, not a rule.

**Haste does not read at all.** Green and blue sparkles with no silhouette; in
four greys at this scale the TI shows a grey crumple over the target that the
eye cannot separate from the scenery, in all three variants alike. Not a budget
or a trim problem -- §11j has the four ways out, and the ripping plan already
factors Haste onto Haste 2 and Slow, so one good picture could serve the family.

## What the variants cost, in general

The gain variant is paid in frames per second and in nothing else: Fire 2 gives
up twenty-seven images to save 3.2 KB, which is 4.3 fps against 15.0. The
contrast variant is sometimes bigger and sometimes smaller than the normal one
-- a tighter threshold drops fringe pixels but compresses differently -- so it
is a legibility choice and never a budget one. The only free lever is
`--speed`, which shortens the wash without touching an image.
