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
| `0x00f` Holy | E015 | natif `@2`, 56 ticks | 0 | — | `fx_holy` : faisceau étroit qui descend du ciel, étincelles autour, et l'image qui blanchit. Zéro archive |
| `0x02c` Meteor | E047 | natif `@3`, 64 ticks, `*` | 0 | — | `fx_meteor` : la nuit tombe, un rocher traverse, le souffle prend tout l'écran. Zéro archive, et `*` parce que ses émetteurs sont ancrés au centre de la carte |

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

## Refused as banks, and drawn instead

**`0x00f` Holy (E015) cannot be a bank, and nor can `0x02c` Meteor (E047).**
Both fail §0b's mechanical tests outright:

    Holy    boite 125x143   128 px au-dessus des pieds   16 images sur 77
    Meteor  boite  34x115   167 px                       echelle 0.080

So both are DRAWN, and the choice to record is not a trim but a reading of the
original. Films: `effect_film_ps1.py 0x0a 15` and `0x0c 12`, measured at
Gariland.

**Holy.** The scene drops to 27.7 of 52.6, a column comes down out of the sky
onto the target -- 6 px across on a 256-wide frame, so about 4 here -- sparks
drift up around it over a field twenty times its width, and then the whole
picture climbs to 252: white. `fx_holy` is exactly that, in four phases over 56
ticks, with the beam's body light grey and its core white (§11e: a white beam
on a white sky is a pair of black lines). Worst frame on the 13-actor gate:
**328 896 / 360 000**.

**Meteor.** The scene drops to 4.8 of 52.9 -- the map is simply gone -- a lit
rock falls across the black, and the impact fills every pixel of the frame
white before it burns down to scattered embers. `fx_meteor` darkens the picture
itself the rest of the way (the staged dim only reaches 84 %), drops a black
rock with a white core across it, then floods. 64 ticks, `*` because its
emitters are anchored to the map centre. Worst frame: **320 192 / 360 000**.

Both sheets are two panels, `effect_review.py --prim`: there is no size to
weigh and no three variants to choose between, only whether the drawn version
reads as the original beside it.

**What a drawn effect is paid in is CYCLES, and the first versions did not
fit**: 451,944 for Holy and 739,536 for Meteor. The whole of how that came down
is `effect-to-ti.md` §11k -- longs instead of bytes, row pointers instead of
multiplies, half the rows for the levels that need not be opaque, and a blast
that floods rather than growing a circle to 120 pixels.

**`0x020` Haste (E032) was refused in error, and the error is recorded because
it is the instructive part.** The sheet showed a grey crumple and the verdict
written here was "nothing in the source survives the quantisation". It was the
SCALE: at the default 0.55 the rings are 30 px across and they vanish; at 0.9
they are 61x85, 55 px above the feet -- inside the camera's reach -- and all 24
images survive the pool at 10,316 bytes. An earlier render of exactly this
effect, kept in the session's own scratchpad, read perfectly well.

**Before calling an effect illegible, try it bigger** (§11f). An effect made of
thin strokes needs the size that a solid shape does not.

## Known, and not fixed: Flare is over the frame budget

`check_capacity_render.py --combat-fx --fx-keep --fx-baked --fx-abil 0x01f
--case battle-fx` measures **405 114 cycles** on the 13-actor board, against a
360 000 ceiling, on frame 53. Every other entry of the index passes:

    0x011 Fire 2 297 502   0x020 Haste 297 496   0x09b Stasis Sword 332 754
    0x09c Split Punch 333 644   0x09d Crush Punch 321 182
    0x09e Lightning Stab 342 416   0x0a4 Dark Sword 335 126
    0x09f Holy Explosion 325 706   0x00f Holy 328 896   0x02c Meteor 320 192

It predates the two primitives and has nothing to do with them -- Flare is a
bank and goes through `fx_baked_draw` -- but it is the one effect in `ffex`
that would not hold 30 fps on a full board, and it should come down before the
layer is switched on in the shipped chapter. The likely lever is the one §11h
names: a fireball is a solid block of six bytes a row where a blade is one.

## What the variants cost, in general

The gain variant is paid in frames per second and in nothing else: Fire 2 gives
up twenty-seven images to save 3.2 KB, which is 4.3 fps against 15.0. The
contrast variant is sometimes bigger and sometimes smaller than the normal one
-- a tighter threshold drops fringe pixels but compresses differently -- so it
is a legibility choice and never a budget one. The only free lever is
`--speed`, which shortens the wash without touching an image.
