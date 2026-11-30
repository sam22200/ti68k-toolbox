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

| Ability | Effect | Variantes proposées | Fiche |
|---|---|---|---|
| `0x011` Fire 2 | E017 | normale 7 126 o / 15,0 fps · gain 3 967 o / 4,3 fps · contraste 7 288 o / 15,0 fps | `x/fx-review/review-e017.gif` |

Fire 2's three were measured on 2026-11-30. Its trim is `--keep 0,1`, and that
set is itself the finding: emitter 0 is only the trail, and the explosion is the
flat-heavy emitter 1 that the "drop the light" heuristic would throw away
(`effect-to-ti.md` §2). It is **staged** -- the original dims to 7.2 of a bright
52.9 for 4.55 s, measured with `effect_stage_set.py 0x0b 1`.

Note what the gain variant actually buys: 3.2 KB for eleven frames instead of
thirty-eight, which is **4.3 frames a second**. The disk saving is paid in
smoothness and in nothing else. And the contrast variant is *bigger* than the
normal one (7 288 against 7 126): a tighter luminance threshold drops fringe
pixels but compresses slightly worse, so contrast is a legibility choice and
never a budget one.
