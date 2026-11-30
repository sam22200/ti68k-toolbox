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
| `0x011` Fire 2 | E017 | `--keep 0,1 --scale 0.55 --speed 1.8 --pool $(FX_GAIN_POOL)` | 5 629 | 29 | **verdict rendu le 2026-11-30 : la variante gain.** 29 images sur 38 à 20,7 fps, et 1,5 Ko de moins que la normale |

## Awaiting a verdict

All measured 2026-11-30. Sheets in `x/fx-review/`, pinned with
`ti-view --decision`.

| Ability | Effect | normale | gain | contraste |
|---|---|---|---|---|
| `0x01f` Flare | E031 | 6 345 o · 7,5 fps · 18 img | 3 010 o · 3,3 fps · 8 img | **6 035 o · 7,7 fps · 18 img** |
| `0x020` Haste | E032 | 10 316 o · 15,0 fps · 24 img | 5 483 o · 8,1 fps · 13 img | 10 711 o · 15,0 fps · 24 img |

All at `--scale 0.9` for Haste: see the correction below.

**Flare.** The contrast variant looks like the one to take: a clean white
against the dimmed scenery where the normal one is a mid-grey disc, **and it is
smaller** (6 035 against 6 345). That is a coincidence of how the fringe
compresses, not a rule.

## Refused

**`0x00f` Holy (E015) cannot be a bank, and nor can `0x02c` Meteor (E047).**
Both fail §0b's mechanical tests outright, and both are already known to work
drawn: Meteor as a falling rock plus a blast dome of circles, Holy as the MIPS
overlay of three native renderers it is. They want `@N` primitive entries, like
Holy Explosion, which costs zero bytes of archive.

    Holy    boite 125x143   128 px au-dessus des pieds   16 images sur 77
    Meteor  boite  34x115   167 px                       echelle 0.080

Their decision artefacts are `x/fx-review/holy-procedural.gif` and
`meteor-procedural.gif` -- films of the drawn version on the real board, not
bake sheets. The four-panel sheet for either is an empty sky: it says the bake
fails, which is true and useless once §0b has already said so.

**`0x020` Haste (E032) was refused in error, and the error is recorded because
it is the instructive part.** The sheet showed a grey crumple and the verdict
written here was "nothing in the source survives the quantisation". It was the
SCALE: at the default 0.55 the rings are 30 px across and they vanish; at 0.9
they are 61x85, 55 px above the feet -- inside the camera's reach -- and all 24
images survive the pool at 10,316 bytes. An earlier render of exactly this
effect, kept in the session's own scratchpad, read perfectly well.

**Before calling an effect illegible, try it bigger** (§11f). An effect made of
thin strokes needs the size that a solid shape does not.

## What the variants cost, in general

The gain variant is paid in frames per second and in nothing else: Fire 2 gives
up twenty-seven images to save 3.2 KB, which is 4.3 fps against 15.0. The
contrast variant is sometimes bigger and sometimes smaller than the normal one
-- a tighter threshold drops fringe pixels but compresses differently -- so it
is a legibility choice and never a budget one. The only free lever is
`--speed`, which shortens the wash without touching an image.
