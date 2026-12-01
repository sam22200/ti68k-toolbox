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
| `0x00f` Holy | E015 | natif `@2`, 56 ticks | 0 | — | `fx_holy` : colonne large à coutures sombres qui descend du ciel, étincelles autour, puis un dôme blanc qui s'ouvre sur la carte. Zéro archive |
| `0x02c` Meteor | E047 | natif `@3`, 64 ticks, `*` | 0 | — | `fx_meteor` : un rocher traverse l'image, l'impact ouvre le même dôme mais **cabossé**. Zéro archive, et `*` parce que ses émetteurs sont ancrés au centre de la carte |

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

**La forme n'est pas une interprétation : elle a été composée, regardée et
acceptée avant d'être codée**, et la première version codée ne lui ressemblait
pas du tout -- c'est la régression qu'il a fallu rattraper. `x/fx-review/holy-procedural.gif` et
`meteor-procedural.gif` (`scratchpad/ship.py`) montrent l'effet décodé en quatre
gris sur le vrai plateau, son gros blob remplacé par une forme dessinée. Les
deux primitives dessinent CETTE forme.

**Holy.** Une colonne LARGE -- 23 px, blanche avec des coutures sombres qui la
parcourent -- descend du ciel sur la cible, des étincelles dérivent autour, puis
un dôme blanc net s'ouvre sur la carte, bordé de gris et cerné de noir. Pire
image sur la porte 13 acteurs : **348 780 / 360 000**.

**Meteor.** Un rocher éclairé traverse l'image depuis le coin haut, et l'impact
ouvre le même dôme avec le bord **cabossé** : un nuage, pas une lentille. Il
enfle, puis s'amincit, et les braises sont la dernière chose avant que l'image
revienne. 64 ticks, `*` parce que ses émetteurs sont ancrés au centre de la
carte, et **la caméra monte à la rencontre du rocher puis redescend avec lui**
(`fx_cam_rise`, le pan de 593 px de l'original ramené à 46 lignes de visée).

Meteor est aussi le seul effet qui prend le **cut-away sur tout son lavage** :
l'original efface la carte (4,8 sur 52,9) et c'est la seule chose qui paie le
travelling, puisqu'une caméra qui bouge rend l'image gardée inutile. Pire
image : **300 034 / 360 000**, contre 416 960 sans ni l'un ni l'autre.

**La première version ne dessinait ni l'un ni l'autre** : elle lavait tout
l'écran en blanc par un tramage. Un lavage à plat n'a ni bord ni centre, et ça
se lit comme un écran qui s'éteint. C'est la régression que la planche acceptée
a rattrapée.

Both sheets are two panels, `effect_review.py --prim`: there is no size to
weigh and no three variants to choose between, only whether the drawn version
reads as the original beside it.

**What a drawn effect is paid in is CYCLES, and the first versions did not
fit**: 451,944 for Holy, 739,536 for Meteor, and 619,440 / 562,420 once the
shape replaced the wash. The whole of how that came down is `effect-to-ti.md`
§11k -- longs instead of bytes, masks looked up instead of shifted, the
column's constant masks hoisted out of its row loop, and the blast's row loop
written out inline because four calls a row cost more than the pixels.

**`0x020` Haste (E032) was refused in error, and the error is recorded because
it is the instructive part.** The sheet showed a grey crumple and the verdict
written here was "nothing in the source survives the quantisation". It was the
SCALE: at the default 0.55 the rings are 30 px across and they vanish; at 0.9
they are 61x85, 55 px above the feet -- inside the camera's reach -- and all 24
images survive the pool at 10,316 bytes. An earlier render of exactly this
effect, kept in the session's own scratchpad, read perfectly well.

**Before calling an effect illegible, try it bigger** (§11f). An effect made of
thin strokes needs the size that a solid shape does not.

## La carte reste, et ce que le travelling de Meteor coute

Meteor prenait un **cut-away** : la carte devenait un champ plat et seules les
deux unites de l'action etaient dessinees, pour tout le lavage. Regarde image
par image sur la planche de revue, ce n'etait pas un compromis mais un trou --
sur douze images tirees du panneau, quatre montraient le plateau, deux
l'explosion, et le reste un rectangle gris vide avec une silhouette debout
dedans. Le cut-away est retire pour **tout effet baked** (`fx_play.inc`,
`fx_tall` et `fx_cutaway_action`).

Le prix est le travelling. `bg_usable()` (`fft.c`) exige
`W->bg_y == st.camy` : l'image gardee est une copie alignee sur l'ecran, et la
camera qui bouge d'une ligne la rend inutile. Mesure, sur le meme porteur a 13
acteurs :

    cut-away + pan (avant)            300 034   0 image servie
    carte + pan                       384 348   25 servies
    + les poses tenues pendant le lavage  371 772   25 servies

La derniere ligne tient la concession que l'image gardee faisait deja -- pendant
un lavage les unites qui ne sont pas dans l'action tiennent leur pose -- etendue
aux images ou la camera bouge et ou la copie ne peut donc pas servir. Elle rend
aussi Night Sword meilleur : 344 074 -> 342 920.

**Meteor depasse donc le budget de 3,3 %**, sur l'image de pointe seulement :
29 images/s au lieu de 30 pendant le pan. PC et 68000 sont d'accord (checksum
0051 des deux cotes), ce qui etait le vrai risque : le palier de camera etait
reputé sur *parce que* Meteor prenait le cut-away.

**La hauteur de camera des deux primitives passe de 82 a 66.** A 82 la victime
etait collee au bas de l'ecran et la cloche de Holy jouait a moitie hors cadre ;
a 66 la carte remplit l'image. L'index : `0x00f:@2:66:56 0x02c:@3:66*:96`.

## Known, and not fixed: Flare is over the frame budget

`check_capacity_render.py --combat-fx --fx-keep --fx-baked --fx-abil 0x01f
--case battle-fx` measures **405 114 cycles** on the 13-actor board, against a
360 000 ceiling, on frame 53. Every other entry of the index passes:

    0x011 Fire 2 297 502   0x020 Haste 297 496   0x09b Stasis Sword 332 754
    0x09c Split Punch 333 644   0x09d Crush Punch 321 182
    0x09e Lightning Stab 342 416   0x0a4 Dark Sword 335 126
    0x09f Holy Explosion 334 914   0x00f Holy 354 274   0x02c Meteor 371 772*
    0x0a5 Night Sword 342 920      0x09b Stasis Sword 343 418
    (* Meteor : 3,3 % au-dessus, assume -- la section ci-dessus)

It predates the two primitives and has nothing to do with them -- Flare is a
bank and goes through `fx_baked_draw` -- but it is the one effect in `ffex`
that would not hold 30 fps on a full board, and it should come down before the
layer is switched on in the shipped chapter. The likely lever is the one §11h
names: a fireball is a solid block of six bytes a row where a blade is one.

## Description pivot -- Meteor (E047 / 0x02c)

`effect-to-ti.md` §0a-ter. Ecrite APRES coup pour Meteor, et c'est exactement
ce qui a coute cher : chacune des quatre questions qu'elle pose avait une
mauvaise reponse dans le code, et aucune n'etait visible dans un chiffre.

    EFFET    Meteor   E047 / 0x02c
    SOURCES  film   effect_film_ps1.py 0x0c 12   -> x/fx-review/ps1-e047 (680 img)
             phases effect_phases.py x/fx-review/ps1-e047 --rows 64
             table  effect_shape.py 47 --name meteor --centre 42,96,0 --keep 0,2
             code   sources/fft_decomp (generateur parametre, cf. CLAUDE.md)

    SUJET    le meteore : une masse de feu qui tombe sur la zone
    LUMIERE  les braises, la trainee, le rougeoiement de la carte

    PHASES   (effect_phases.py, repos lum 54.4 / feu 35.4 %)
             DARK   148..240   1.55 s   lum  14.4   feu  0.2 -> 33.7 %   lignes  0..11
             FIRE   241..363   1.38 s   lum 110.8   feu 50.4 -> 89.6 %   lignes 11..26
             impact 364..459   1.60 s   lum  69.5   feu 29.6 -> 47.8 %   lignes 26..38
             WHITE  480..656   2.96 s   lum 244.1   feu 91.8 -> 100  %   lignes 41..63
             pic de couverture : 100 % a l'image 493

    FOND     l'original : il NOIRCIT le ciel (lum 54 -> 7) et y pose une masse
             claire.  la TI : le ciel est blanc et `fx_dark()` ne peut pas
             noircir du blanc, c'est sa definition meme (§11e).
             -> inversion : corps sombre, coeur clair. Et les quatre gris, pas
                deux : blanc / gris clair / gris fonce / bord noir, sinon la
                masse se lit comme un ANNEAU parce que son coeur blanc est le
                meme blanc que le ciel derriere.

    CAMERA   la piste du fichier monte a 551 px ; mise a l'echelle de la portee
             reelle de `cam_clamp` elle fait 95 lignes (fx_shape_meteor.h).

    TABLE    0..11    la chute : rx 5, ry 7, cy 1 -> 60
             12..27   VIDES -- et ce sont les images ou l'effet est le PLUS
                      GROS : a 90 % de couverture il n'y a plus de "plus gros
                      blob" a trouver. Les lire comme "il ne se passe rien" a
                      dessine un ecran vide sur un cinquieme de l'effet.
             15       46x50, le seul temoin de la masse dans le trou
             28..46   l'impact, rx 57 -> 31, qui s'ecrase et s'etale
             47..63   rx 29 -> 66 qui grandit : c'est le blanc total vu par un
                      detecteur de blob, pas une boule qui regrandit

**ANCRAGE.** L'entree d'index porte `*` : l'effet est global. Le repere du
decodeur EST deja un ecran de 160x100 avec la camera du fichier appliquee, donc
le convertir en coordonnees-pieds par `FX_KEY_FEET_X/Y` compte le travelling
deux fois. La camera monte de 95 lignes, les pieds de la victime se retrouvent
150 lignes plus bas, et la boule de feu atterrit sous l'ecran. Pire : `fx_play`
sortait des que la victime n'etait plus visible -- c'est-a-dire pendant toute
la phase la plus bruyante de l'effet.

---

## What the variants cost, in general

The gain variant is paid in frames per second and in nothing else: Fire 2 gives
up twenty-seven images to save 3.2 KB, which is 4.3 fps against 15.0. The
contrast variant is sometimes bigger and sometimes smaller than the normal one
-- a tighter threshold drops fringe pixels but compresses differently -- so it
is a legibility choice and never a budget one. The only free lever is
`--speed`, which shortens the wash without touching an image.
