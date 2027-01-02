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

**Target: under 10 KB a bank.** The plan is 30 nominal, 20 secondary and 20
optional effects (`EFFECT_PLAN.md`, 2026-12-14), and only the nominal tier is
sure to fit Chapter I, so anything much above ten is spending somebody else's
budget.

## Decided

| Ability | Effect | Retenu | Octets | Images | Pourquoi |
|---|---|---|---|---|---|
| `0x09b` Stasis Sword | E163 | `--keep 0,2,3,4,5,6,9,10 --fit 400` | 5 527 | 24 | les blocs de glace et la pointe ; sans le `--fit` la colonne arrive à moitié haute |
| `0x09c` Split Punch | E164 | `--keep 0,1,8 --fit 400` | 7 677 | 32 | la lame géante est l'effet ; elle doit faire la même hauteur que Lightning Stab |
| `0x09d` Crush Punch | E165 | `--keep 0,3,5` | 4 186 | 21 | la pointe, le nuage, les lames de sol |
| `0x09e` Lightning Stab | E166 | `--keep 0,1,8 --scale 0.62` | 3 824 | 13 | **l'éclair est accessoire, la lame est le sujet** ; agrandie à ~3 hauteurs de perso |
| `0x09f` Holy Explosion | E167 | natif `@126`, 41 ticks | 241 | — | routine MIPS, pas une fonte de quads : rendue par `fx_ringstack`, programme enregistré `ffpz_ring` (`effects.json`) |
| `0x0a0` Shellbust Stab | E168 | `--keep 0,1 --scale 0.50` | 4 135 | 11 | le grand croissant (em0) et **sa fumée (em1, `rim` 0,03, radial −0,76, 44 % du rendu), ajoutée le 2026-12-03 sur demande** : l'effet passe de 0,50 à 0,83 s. **em4 a été retiré le 2026-12-02 sur verdict :** une seule cellule d'atlas (39 px, `rim` 0,59, radial +0,19) tenue toute la séquence, c'est-à-dire la colonne de lumière de l'impact, pas un objet -- elle se dressait verticalement sur la victime pendant que le croissant balayait. Le nuage violet em2 porte 44 % du rendu et rien d'autre. À l'échelle 0,55 par défaut il passait de 1,8 % au-dessus du plafond |
| `0x0a1` Blastar Punch | E169 | `--keep 0,1,5 --fit 164` | 4 421 | 15 | la lame oblique, blanche (em0) dans son enveloppe bleue (em1), **plus em5 (`rim` 0,29, radial −0,84) ajouté le 2026-12-03 : il porte à lui seul la seconde moitié de l'animation**, 8 images / 16 ticks -> 14 / 28, soit 0,53 s -> 0,93 s, et la lame reste plantée. **La lame a été doublée le 2026-12-03 sur verdict** : `--fit 164`, soit deux fois la portée de la caméra. L'original balaie une lame courbe sur TOUT l'écran, sommet hors cadre ; à `--fit 82` toute la trajectoire était comprimée dans les 82 rangées atteintes et la lame sortait en copeau de 30x72. À 164 l'échelle passe de 0,215 à 0,440 et la boîte de 30x72 à 54x147 ; l'index garde le plafond 82, donc le haut de la chute sort par le haut comme sur la PlayStation. **`--scale` est le mauvais levier ici** : le `--fit` le domine. **L'effet le plus grand du disque parmi les onze** : 10 251 px bruts, il ne rentre qu'au quart. Sans `--fit` il monte à 92 px contre 82 atteints par la caméra |
| `0x0a2` Hellcry Punch | E170 | `--keep 1,5` | 4 723 | 15 | la lame (em5) et **la fumée em1 (`rim` 0,00, radial −0,77), ajoutée le 2026-12-03 : elle se pose à la BASE de la lame**, là où le disque la met. Sans elle, le seul nuage visible était la pointe de em5 en train de se dissoudre, en haut, ce qui se lit comme une fumée mal placée. 0,77 s -> 1,10 s ; **`--ti-roles` classait em0 comme l'objet le plus net et em0 ne dessine rien du tout** -- la planche de contact l'a dit, le classement non. **em9 a été retiré le 2026-12-03 sur verdict :** ce glyphe grumeleux de 44 px se tient SUR LA POINTE de la lame pendant tout l'impact et, face à l'original (une lance bleue nette sortant d'une gerbe blanche au sol), il se lit comme une seconde fumée du mauvais côté. Le retirer ramène aussi la tête de 88 px à 82 exactement, la portée de la caméra, donc plus rien ne sort par le haut, et le banc de 6 400 à 4 723 octets |
| `0x0a3` Icewolf Bite | E171 | `--keep 0,1` | 1 756 | 9 | **verdict rendu le 2026-12-03.** Le pic de glace (em0) et sa spirale d'éclats (em1) ; **em4 est une lueur diffuse qui coûtait 52 % du rendu** et ne porte rien. Pic 351 064 / 360 000 : sous le budget ordinaire, pas seulement sous le plafond |
| `0x0a4` Dark Sword | E172 | `--keep 0,3,4 --fit 64` | 3 114 | 22 | le croissant seul ; ses deux gerbes sont un disque blanc qui avale la case |
| `0x0a5` Night Sword | E173 | `--keep 0,1,2` | 6 385 | 32 | la boule, la lame, la traînée |
| `0x00e` Esuna | E014 | `--keep 0,1 --exact --step 2 --rim black --scale 0.60 --shift=0,8 --halo 20 --factor 1.20` | 3 839 | 23 | **verdict du 2027-01-02 : la version 3** sur trois (GIF 609) : les colonnes de lumière seules, qui tournent autour du corps. Refusées : avec les étincelles autour de la tête, contraste doux (GIF 607, 5 455 o) et contraste fort (GIF 608, 5 080 o). Les colonnes sont les enfants (émetteur 1) d'un point invisible (émetteur 0) : il faut garder les deux. Pic 289 408 cycles |
| `0x011` Fire 2 | E017 | `--keep 0,1 --scale 0.55 --speed 1.8 --pool $(FX_GAIN_POOL)` | 5 629 | 29 | **verdict rendu le 2026-11-30 : la variante gain.** 29 images sur 38 à 20,7 fps, et 1,5 Ko de moins que la normale |
| `0x002` Cure 2, aussi `0x001` Cure | E002 | `--keep 2,3,4 --exact --rim black --halo 60 --factor 1.3 --scale 0.70` | 3 965 | 22 | **verdict du 2026-12-27 : le rendu B**, halo gris fin et têtes blanches. Refusés : le rendu du Studio (387 o, la spirale ne se voyait pas), des étoiles redessinées à la main (trop voyantes, toutes du même gris), A (`--halo 45 --factor 2.0`, 4 301 o, la spirale fait pâté), C, des points seuls sans halo (3 745 o) ; pic 285 920 cycles |
| `0x170` Potion, aussi `0x171`..`0x17c` | E260 | `--keep 0,1,5,6 --exact --rim black --halo 60 --factor 1.3 --scale 0.70` | 1 588 | 16 | **verdict du 2026-12-27 : le rendu B**, comme Cure 2 ; le rendu du Studio (1 197 o) descendait sous les pieds et ne scintillait pas ; tous les consommables sauf Phoenix Down la jouent ; pic 286 070 cycles. L'original assombrit l'écran pour les 14 objets, Cure, Cure 2 et Fire (`effect_stage_set.py`, minimum 7,8 à 25,3 sur ~53) |
| `0x109` Choco Attack | E316 | `--keep 0,1,2 --exact --step 1 --rim black --scale 0.90 --halo 26 --factor 0.83 --shift=-5,8` | 2 722 | 19 | **verdict du 2027-01-01 : la version 6** parmi six (trois jeux de calques, chacun doux et fort) : étoiles d'impact (em0), flammes (em1) et étincelles (em2), contraste fort. Refusées : étoiles seules (589 et 570 o), étoiles et flammes (1 350 et 1 273 o), les trois calques en doux (`--halo 20 --factor 1.60`, 2 965 o). Une image par tick (30 images/s) : une étoile ne dure qu'une image de la TI ; pic 289 574 cycles. Recentré sur la victime à sa demande (`--shift`) : l'éclat de l'original tombait sur la tête |
| `0x10a` Choco Ball | E317 | `--keep 0,3,6,mesh --exact --step 2 --rim black --scale 0.65 --halo 26 --factor 0.83 --shift=0,8` | 4 880 | 21 | **verdict du 2027-01-01 : la version 4** parmi six (trois jeux de calques, chacun doux et fort) : halo, trois boules en éventail et leur retour, explosion, contraste fort. Refusées : tout (7 250 et 7 190 o : croissants, étincelles et flamme rose en plus), le même jeu en doux (4 972 o), sans la braise (4 756 et 4 683 o). Halo et boules partent du chocobo et plongent sur la cible, comme l'original (`flight` 25 ticks : les mêmes images, glissées par le moteur, 0 octet) ; recentré comme Choco Attack |
| `0x10b` Choco Meteor | E318 | `--keep 0,2 --exact --step 2 --rim black --scale 0.60 --halo 20 --factor 1.25 --cap 58 --shift=0,8 --still --top 100 --fall 9 --sky 7 --frames 0-8,10-30` | 5 390 | 16 | **verdict du 2027-01-01 : la version 3** parmi six (trois jeux de calques, chacun doux et fort) : rocher et explosion sans les flammes, contraste doux. Refusées : tout (5 993 et 6 045 o), sans les flammes en fort (5 433 o), sans le rocher (6 167 et 6 507 o). À sa demande la caméra fait comme celle du jeu (piste de l'effet : 106 unités vers le haut, images 13 à 41) : elle monte de 90 lignes dans le ciel, le rocher entre par le haut, elle redescend avec lui jusqu'au choc (`land`, tick 42 : chute et caméra calculées par le moteur, 30 images/s, 56 octets) ; pic 404 562 cycles |
| `0x123` Thunder Soul, aussi `0x124` Aqua, `0x125` Ice, `0x126` Wind Soul (et `0x127` Throw Spirit quand sa règle existera) | E342 | `--keep 0,1,2,3,8 --exact --step 2 --rim black --scale 0.75 --halo 12 --factor 0.5 --shift=0,4 --ball 344:10:0.60` | 5 174 | 44 | **verdict du 2027-01-02 : Thunder seul, pour tous** (GIF 550). Une boule commune aux trois Souls du disque : deux images fixes (123 o), montée puis vol calculés par le moteur à 30 images/s selon la loi de l'original (force qui grandit de 68/4096 par image : le chemin est le cube du temps ; `flight` 64 + 44). Refusées : la boule tirée des images du disque (trop grosse, saccadée, chaotique), une fin par Soul (Aqua 6 189 o, Ice 7 191 o) ; pic 289 258 cycles |
| `0x10f` Goblin Punch, aussi `0x10e` Tackle, `0x093` Dash, `0x110` Turn Punch, `0x111` Eye Gouge, `0x12e` Look of Fright (GIF 594, 2027-01-02, plutôt que ses flammes à 4,7 Ko) | E322 | `--keep 0 --exact --step 1 --rim black --scale 0.90 --halo 20 --factor 1.60 --shift=0,8 --on-body` | 2 570 | 12 | **verdict du 2027-01-02 : la version 5** parmi six (trois jeux de calques, chacun doux et fort) : l'éclat seul, contraste doux, recentré sur la victime (GIF 560 : chaque image est centrée sur sa colonne, la fumée de l'original dérivait de 10 pixels). Puis « choisis 560 pour les 3 » : Tackle et Dash le jouent aussi. Refusés : débris et étincelles ; la version 4 de Tackle (4 471 o). Le goblin fonce sur sa victime et l'éclat s'ouvre au contact ; pic 289 290 cycles |
| `0x114` Small Bomb, aussi `0x0e1` (Grenade) et `0x0e2` (Explosive) | E327 | `--keep 0,1 --exact --step 2 --rim black --scale 0.60 --shift=0,-2 --halo 26 --factor 0.83` | 4 186 | 37 | **verdict du 2027-01-02 : la version 2** sur deux (GIF 584), filmée en vrai combat par la vraie Grenade des deux côtés : petites bombes et explosions seules. Refusée : la version 1, bombes plus grosses, traînées et étincelles (6 911 o). Les bombes partent du lanceur, qui gonfle d'abord (première image au tick 18 du geste, `begin`) ; pic 289 050 cycles |
| `0x115` Self Destruct | E328 | `--keep 0,2,3 --exact --step 2 --rim black --scale 0.90 --shift=0,-2 --halo 26 --factor 0.83` | 6 205 | 11 | **verdict du 2027-01-02 : la version 1** sur deux (GIF 587), par la vraie Bombe des deux côtés : la boule de feu, puis les flammes et les braises ; l'onde de choc n'est qu'une lumière, écartée. Refusée : la version 2, la boule de feu seule (3 502 o). Une seule explosion centrée sur la Bombe (`once`), comme l'original ; pic 384 852 cycles |
| `0x11d` Tentacle, aussi `0x113` Bite, `0x122` Knife Hand, `0x145` Tentacle du Morbol, `0x150` Tail Swing (et `0x14b` Sudden Cry quand sa règle existera) | E336 | `--keep 1,2,mesh --exact --step 1 --rim black --scale 0.90 --shift=0,8 --halo 26 --factor 0.83 --frames 0-13 --speed 1.43` | 3 919 | 14 | **verdict du 2027-01-02 : la version 4** parmi six (GIF 570) : le fouet et l'éclat, contraste fort. Les directions du fouet sont tirées au hasard par l'original : le tirage 2819 (`effect_mesh.Ribbons.DRAWS`) est le plus proche du film PS1, trois bras sur la victime. Coupé après l'éclat : la queue restait sombre et vide, puis un trait seul. Refusés : les gouttes (+2 Ko), l’éclat seul ; pic 290 208 cycles |
| `0x11e` Black Ink | E337 | `--keep 0,1,2 --exact --step 2 --rim black --scale 0.65 --on-body --shift=0,5 --halo 90 --factor 0.83` | 3 078 | 27 | **verdict du 2027-01-02 : la version 2** sur deux (GIF 590), par la vraie pieuvre des deux côtés : le petit nuage net. Refusée : la version 1, le même à l'échelle 0,90 (5 070 o). Trajet corrigé sur sa remarque (GIF 591) : un jet en ligne de deux cases, de la bouche du lanceur jusque derrière la victime, joué une seule fois (`once`, `flight` 78), dans les quatre directions ; pic 289 282 cycles |
| `0x131` Scratch Up, aussi `0x118` Scratch et `0x11b` Poison Nail (« scratch up pour la panthère aussi ») | E356 | `--keep 0 --exact --step 1 --rim black --scale 0.90 --shift=0,8 --halo 26 --factor 0.83` | 883 | 10 | **verdict du 2027-01-02 : la version 6** parmi six (GIF 579) : les traits seuls, contraste fort. Les versions avec éclats et miettes (1,2 à 2,9 Ko) ne se distinguaient pas assez pour leur poids |
| `0x134` Feather Bomb | E359 | `--keep 4,1 --exact --step 2 --rim black --scale 0.80 --shift=0,4 --halo 26 --factor 0.83` | 1 647 | 20 | **verdict du 2027-01-02 : la version 2** sur trois (GIF 597), par le vrai oiseau des deux côtés : la plume qui tournoie au-dessus de la victime, puis son explosion. Refusées : Fire 2 réutilisé (GIF 596) et la plume avec braises et éclats (GIF 598, 3 749 o). Première image au tick 12 du geste (`begin`) |
| `0x12a` Drain Touch, **pas encore branché** | E349 | `--keep 0,2,6 --exact --rim black --step 2 --halo 26 --factor 0.83 --scale 0.75 --shift=0,4`, `flight` 84 | 4 524 | 27 | **verdict du 2027-01-02 : la version 1** (GIF 599), à condition qu'elle aille de la victime au monstre : GIF 601, la lueur sur la victime, les bulles qui volent en arc, le fantôme qui s'illumine. Refusée : deux halos sans bulles (GIF 600, 1 234 o). À brancher avec sa règle (formule 0x4d, vol de PV), absente du jeu : chapitre II |
| `0x151` Ice Bracelet, `0x152` Fire Bracelet, `0x153` Thunder Bracelet, **pas encore branchés** | E337 (Black Ink) | la banque `ffe337`, `head` 28, `flight` 78, première image au tick 12 du geste | 0 | 0 | **verdict du 2027-01-02 : l'encre de Black Ink** (GIF 602) : même forme et même trajet que le souffle, de la gueule à deux cases. Refusé : un souffle blanc à lui (GIF 603, E389 `--keep 0`, 4 165 o). À brancher avec leur règle (formule 0x4e), absente du jeu : chapitre III |
| `0x00f` Holy | E015 | natif `@126`, 77 ticks | 1 629 | — | `fx_holy` : colonne large à coutures sombres qui descend du ciel, étincelles autour, puis un dôme blanc qui s'ouvre sur la carte. Programme enregistré `ffpz_holy` (`effects.json`) |
| `0x02c` Meteor | E047 | natif `@126`, 150 ticks, `*` | 1 301 | — | `fx_meteor` : un rocher traverse l'image, l'impact ouvre le même dôme mais **cabossé**. Programme enregistré `ffpz_meteor` (`effects.json`), et `*` parce que ses émetteurs sont ancrés au centre de la carte |

**Les quatre Mighty Sword (0x0a0..0x0a3) sont expédiées depuis le 2026-12-03.**
Leurs règles d'export sont dans `campaign/Makefile`, leurs bancs dans
`FX_BANKS` et dans `packages/core.json`, et leurs lignes dans l'index `ffex` :
`0x0a0:ffe168:63 0x0a1:ffe169:82 0x0a2:ffe170:82 0x0a3:ffe171:68`. Mesuré après
l'ajout : noyau 775 744 octets de transport, cœur + chapitre 999 280 stockés.

**Et leur coût par image, mesuré pour la première fois le 2026-12-03** avec
`check_capacity_render.py --fx-abil`, une fois les lignes d'index en place (sans
elles la porte mesurait un chapitre qui ne connaissait pas ces aptitudes) :

| aptitude | pic ordinaire | contre 418 810 (Meteor, accepté le 2026-12-01) |
|---|---|---|
| `0x0a1` Blastar Punch | 404 648 | −3,4 % |
| `0x0a2` Hellcry Punch | 406 084 | −3,0 % |
| `0x0a0` Shellbust Stab | 418 086 | −0,2 % |
| `0x0a3` Icewolf Bite | **419 534** | **+0,2 %, au-dessus** |

Pour mémoire, Stasis Sword mesure 322 626 et Lightning Stab 329 264 : les quatre
Mighty Sword sont les effets les plus chers du lot, et Icewolf Bite est le seul
à dépasser la ligne de Meteor. **Verdict rendu le 2026-12-03 : les quatre sont
acceptés, Icewolf Bite compris** -- 724 cycles au-dessus de la ligne, et à la
vitesse réelle de la bobine il se lit parfaitement. Un écart aussi serré se
tranche en regardant à ×1, pas en arithmétique.

**Et la commande de chaque effet n'est plus ici.** Elle vit dans
`campaign/effects.json`, une entrée par effet avec le **SHA-256 des octets
qu'elle produit** ; `../tools/effect_manifest.py` la lit, le Makefile construit
à travers lui, l'index `ffex` en est engendré, et `make test` réexporte chaque
banc depuis l'ISO pour comparer les empreintes (`effects-check`). Les colonnes
« Retenu » ci-dessus restent la trace du verdict humain ; **en cas de doute,
c'est le manifeste qui dit ce qui a été construit** -- E163 avait perdu son
`--fit 400` dans le Makefile alors que cette feuille le revendiquait encore.

**Les octets des bancs ci-dessus et ci-dessous sont plus anciens que le manifeste : ceux de
`effects.json` (champ `bytes`) font foi.**

**Les colonnes Octets et Images datent d'avant le 2026-12-02.** Le verdict (la
liste `--keep`) tient toujours ; ce qui a changé, c'est le pool : 23 090 octets
en quatre blocs, puis 12 512 en deux, parce que la cache de poses et la zone
d'exécution ont été rendues pour que la bataille démarre (`COMBAT_FX.md`,
« `FX_POOL` lied for a week »). Le même `--keep` retient donc moins d'images :

| effet | avant | maintenant | archive |
|---|---|---|---|
| `0x020` Haste E032 | 24 img · 10 316 o (`--scale 0.9`) | **28/28** (`--scale 0.55`) | 4 953 |
| `0x09d` Crush Punch E165 | 21 img · 4 186 o | **21/21** | 4 084 |
| `0x09e` Lightning Stab E166 | 13 img · 3 824 o | **13/13** | 2 180 |
| `0x0a4` Dark Sword E172 | 22 img · 3 114 o | **22/22** | 3 104 |
| `0x09b` Stasis Sword E163 | 24 img · 5 527 o | 22/26 (85 %) | 4 832 |
| `0x09c` Split Punch E164 | 32 img · 7 677 o | 21/32 (66 %) | 5 285 |
| `0x0a5` Night Sword E173 | 32 img · 6 385 o | 18/32 (56 %) | 4 128 |
| `0x011` Fire 2 E017 (gain) | 29 img · 5 629 o | 17/38 (45 %) | 2 762 |
| `0x01f` Flare E031 (gain) | 8 img · 3 010 o | 6/36 (17 %) | 1 708 |

Total des neuf : **33 036 octets d'archive**. Les chiffres de la colonne de droite
datent du 2026-12-02, après la correction de l'offset de palette ci-dessous.

### L'offset de palette, verdict rendu le 2026-12-02

`effect_rip.atlas` lisait les couleurs à l'offset 4 de la section alors que la
palette commence à 0 (`battle_effect_init_palette` passe `data` tel quel) : tout
l'art rippé était décalé de deux entrées, et les deux perdues sont les plus
sombres. **Planche avant/après approuvée** (`games/fft/x/palette-review/palette-offset.png`,
épinglée par `ti-view --decision`) :

| effet | pixels changés | ce qu'on voit |
|---|---|---|
| E031 Flare | 8,03 % | la goutte, bloc blanc plein, redevient un cœur blanc dans un halo gris clair |
| E017 Fire 2 | 1,73 % | un ou deux pixels de bord |
| E032 Haste | 1,66 % | un ou deux pixels de bord |
| E172 Dark Sword | 0,21 % | rien de visible |
| E163 Stasis Sword | 0,00 % | identique |

Les quatre autres banques sont identiques au pixel près. Le gris retrouvé est
exactement ce que la contrainte de lisibilité demande : une forme qui se lit au
lieu d'une tache. L'archive des neuf baisse de 35 636 à 33 036 octets et trois
effets retiennent une image de plus.

Les quatre premiers sont intacts ou meilleurs. Les cinq derniers perdent des
images et **attendent un verdict** : garder la coupe plus maigre, ou sortir Fire 2
et Flare du `FX_GAIN_POOL` (34/38 pour 6 307 o et 11/36 pour 3 843 o, c'est-à-dire
tout le pool pour un seul effet pendant le lavage).

## Awaiting a verdict

All measured 2026-11-30. Sheets in `x/fx-review/`, pinned with
`ti-view --decision` (planches supprimées le 2026-12-01) ; les mesures ci-dessous font foi.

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
`meteor-procedural.gif` (`scratchpad/ship.py`) montraient l'effet décodé en quatre
gris sur le vrai plateau, son gros blob remplacé par une forme dessinée ; **les deux
ont été supprimés le 2026-12-01**, et c'est la description ci-dessous qui fait foi.
Les deux primitives dessinent CETTE forme, et `ti-cycles` la refilme à la demande.

**Holy.** Une colonne LARGE -- 23 px, blanche avec des coutures sombres qui la
parcourent -- descend du ciel sur la cible, des étincelles dérivent autour, puis
un dôme blanc net s'ouvre sur la carte, bordé de gris et cerné de noir, et des
boules blanches montent du sol après le bloom. Pire image sur la porte
13 acteurs : **352 790 / 360 000**.

**Meteor** (réécrit le 2026-12-01 ; ce qui suit remplace la description
précédente, qui décrivait un rocher et un dôme et ne ressemblait pas à
l'original). Quatre phases, mesurées sur le film et non racontées :

    noir      1,55 s   l'écran tombe de 54 a 7, quelques etincelles
    le feu    1,38 s   une masse qui atteint 89,6 % de l'ecran
    l'impact  1,60 s   elle s'ecrase, large et plate
    le blanc  2,96 s   tout l'ecran, et ca tient

La masse est un **météore** : tête ronde en feu, **queue en cône** qui remonte
la ligne de chute, cœur blanc dans la tête. Une fois qu'elle prend l'écran, le
champ est deux `memset` et le météore est dessiné **blanc et entier** dessus --
ce qui garde la carte cachée jusqu'à 5,0 s au lieu de 2,17.

`*` parce que l'effet est **global, ancré à l'écran** : le repère du décodeur
est déjà un écran de 160x100 avec la caméra du fichier appliquée. **150 ticks**
(5 s) et non 64, parce que la durée est une mesure ; et **la caméra est
interpolée** entre les lignes de la table.

Meteor ne prend **plus** le cut-away : la carte reste sous tous les effets
cuits, et le travelling est payé par le **glissement de l'image gardée**
(`fx_keep.inc`), pas en effaçant le plateau.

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
a 66 la carte remplit l'image. L'index : `0x00f:@2:66:56 0x02c:@3:66*:96` (aujourd'hui
l'entrée `@126`, 77 et 150 ticks : `effects.json`).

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

## Ce que Holy et Meteor prennent vraiment

Superseded: Holy, Meteor et Holy Explosion sont des programmes enregistrés `@126`, 1 629 /
1 301 / 241 octets d'archive (`effects.json`) ; gardé comme relevé du 2026-12-01.

Mesuré en construisant le binaire 68000 deux fois, avec et sans chaque
primitive -- pas estimé :

    programme complet                    63 385 o
    sans fx_meteor                       61 790 o   ->  Meteor  1 595 o
    sans fx_holy                         61 137 o   ->  Holy    2 248 o
    sans les deux                        58 803 o   ->  ensemble 4 582 o

    dont tables de formes  fx_shape_holy.h    77 lignes x 5 =  385 o
                           fx_shape_meteor.h  64 lignes x 5 =  320 o

    archive                                                       0 o

Les 739 octets d'écart entre `1 595 + 2 248` et `4 582` sont les primitives de
dessin que les deux partagent et que l'éditeur de liens ne jette que si les
deux partent.

**À comparer avec ce qu'un banc aurait coûté** : le banc de Meteor mesuré au
même moment fait **11,5 Ko d'archive** pour 64 images à 11 fps -- et §0b le
refuse de toute façon (167 px au-dessus des pieds, échelle 0,080). Les deux
primitives ensemble tiennent dans **4,6 Ko de programme**, soit moins de la
moitié d'un seul banc, pour deux effets qui ne rentraient dans aucun.

Le programme est l'espace le plus cher du projet (AMS 2.xx refuse au-dessus de
24 576 o, et le noyau de FFT vit déjà avec des images de module). Donc cette
ligne est le vrai prix d'une primitive, et c'est elle qu'il faut citer, pas
« 0 octet d'archive ».

---

## Ce que cette session a coûté, et ce qu'elle a appris

Elle a été longue et pénible, et presque aucune des pertes n'était un bug de
code. Toutes sauf une étaient **une mauvaise compréhension de l'effet, ou une
vérification faite au mauvais endroit**. Elles sont listées ici parce que la
prochaine se fera exactement de la même façon si elles ne le sont pas.

### 1. Je regardais le moteur, pas l'artefact

Le travelling de Meteor a été tracé dans le moteur à 46 lignes et rapporté
comme fonctionnel **dix fois**, alors que la planche n'en montrait aucun : sa
fenêtre commençait au blast et coupait la montée. Le juge, c'est la planche.

Et la variante du même défaut, trouvée beaucoup plus tard : deux images
parasites en tête de **toutes** les planches TI. J'ai cherché dans le moteur --
une horloge résiduelle, un statique qui survit, la boucle du GIF. Filmer le
porteur directement et regarder ses huit premières images a pris une minute :
elles étaient propres. La faute était dans la planche. Le porteur finit par
`sw_write_png(argv[4])`, ce qui avec un `%d` dans le chemin écrit un fichier
appelé **littéralement `f%03d.png`** contenant le **dernier** écran -- et `%` se
trie avant `0`.

### 2. La tuile de décision ne comparait rien

Le panneau de gauche était les quads du décodeur **sur fond noir**. Ça ne porte
ni échelle, ni fond, ni cadrage, ni contraste -- et ces quatre-là sont tout ce
qui se perd entre le disque et la calculatrice. Avec la carte des deux côtés,
le défaut a sauté aux yeux en une seconde : le climax de l'original couvre 82 %
de l'écran, le mien faisait cinq pixels.

`--set SET --index N` était là depuis le début. Je ne le passais pas.

### 3. Les lignes VIDES de la table sont le moment où l'effet est le plus gros

`effect_shape.py` écrit le plus gros blob par image. Quand 90 % des pixels sont
allumés, **il n'y a plus de plus gros blob à trouver**. Les lignes 16 à 27 de
Meteor sont vides, et ce sont précisément celles de sa boule de feu. Les lire
comme « la chute continue » a dessiné un caillou ; le code remontait, trouvait
une ligne trop grosse pour être un rocher, et faisait `return` : **écran vide
sur 19 % de l'effet**.

### 4. Le fond est inversé, et ça change tous les niveaux

L'original **noircit le ciel** (luminosité 54 -> 7) et y pose une masse claire.
Notre ciel est blanc et `fx_dark()` ne peut pas noircir du blanc -- c'est sa
définition même. Une masse claire transposée fidèlement est **invisible**. La
transposition honnête est le négatif : corps sombre, cœur clair.

Et deux niveaux ne suffisent pas : un bord noir autour d'un grand centre blanc
est un **anneau**, parce que le centre est le même blanc que le ciel.

### 5. L'ancrage : le repère du décodeur EST un écran

Il porte déjà la caméra du fichier d'effet. Le convertir en coordonnées-pieds
par `FX_KEY_FEET_X/Y` **compte le travelling deux fois**. La caméra monte de
95 lignes, les pieds de la victime se retrouvent 150 lignes plus bas, et la
boule de feu atterrit sous l'écran. Pire : `fx_play` sortait dès que la victime
n'était plus visible, c'est-à-dire pendant toute la phase la plus bruyante.

### 6. La durée du lavage est une mesure, pas le nombre de lignes de la table

Les deux octets après la tête dans `ffex` valaient `64` parce que la table a
64 lignes. Mesuré : l'original dure **8,64 s**, la TI **2,13 s**. L'effet
entier jouait **3,5 fois trop vite**. Et personne ne lit ça comme « c'est
rapide » : on le lit comme « la partie que je regardais est trop courte ».
Trois demandes successives sur le scrolling étaient ce seul chiffre.

La table n'a pas à grandir avec : 64 lignes sur 150 ticks, c'est une forme qui
saute à 12,8 im/s, ce que fait aussi l'art de l'original. **Mais la caméra doit
être interpolée** -- un cadrage qui saute trois lignes puis attend est un
hoquet.

### 7. Ce qui coûte cher n'est pas ce qu'on croit

    4 ellipses imbriquees, taille de l'impact   fx_play  281 386
    les memes 4 niveaux en BANDES concentriques fx_play  404 690   <- PIRE
    2 niveaux, corps + coeur                    fx_play  153 680
    une ellipse quasi plein ecran                        127 000
    deux memsets couvrant les memes pixels                 5 000

Les bandes écrivent chaque pixel une seule fois au lieu de quatre et sont
quand même plus lentes : **c'est l'APPEL à `fx_wide_row` qui coûte, pas les
octets**. Donc le levier est le nombre de niveaux, jamais le recouvrement.

Et une forme pleine coûte ses **lignes**, pas sa surface : 10 px de plus en
largeur contre 4 de moins en hauteur, c'est **-11 000 cycles**, là où 3 px de
largeur seuls n'en valaient que 800.

`memmove` de la bibliothèque bat une boucle de long mots écrite à la main
(396 804 contre 401 392) -- la règle du projet sur le réemploi du mesuré.

### 8. La forme : une demi-ellipse étirée n'est pas une queue

Elle garde presque toute sa largeur jusqu'à la pointe et se lit comme une
**arche**. Une queue s'effile sur toute sa longueur : c'est une droite, donc un
**cône**. Et le cœur blanc doit être **dans la tête**, pas au centre de
l'ensemble -- c'est ça qui fait lire la queue comme une queue.

### 9. La signature de l'image gardée ne doit pas connaître la visibilité

Une caméra qui grimpe sort toutes les unités de l'écran et les ramène, donc la
signature changeait à presque chaque image de la montée : **2 glissements sur
48**. La visibilité est un fait sur la caméra, déjà dans `bg_x`/`bg_y`.
Retirée : 35 glissements, et Meteor passe de 438 802 à 396 804.

### 10. Vérifier un transport par film, pas par checksum

Le glissement a été vérifié en filmant 90 images avec et 90 sans
(`-DFX_SLIDE_MAX=0`) et en comparant pixel à pixel. Les images 26 à 40 -- toute
la montée, caméra dans le ciel, aucune unité à l'écran -- sont **identiques**.
Les écarts restants sont tous dans les silhouettes : la concession déjà
documentée du lavage. Un checksum PC/TI n'aurait rien dit : les deux machines
peuvent avoir tort ensemble.

### Le bilan chiffré

    Meteor   438 802  ->  357 714      (-18,5 %)
    Holy     388 306  ->  352 790      (-9,1 %, dessin bit-identique)
    budget                360 000

---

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

## `FXN_SHAPE` (`@4`) : les neuf rippés reviennent comme formes, pas comme banques

Les neuf abilités rippées en 2026-11 existaient en **banque** : les images du
PS1, décodées et packées. Remises telles quelles (2026-12-02), elles
construisent et passent la parade, puis butent sur deux murs mesurés :

* le résident de bataille monte à **66 128 octets, 614 au-dessus de la limite
  AMS** -- le dépaqueteur ZX0 et `fx_baked_draw` en pèsent **1 387** (mesuré en
  neutralisant le blitter : 65 636) ;
* cinq des neuf sont des banques en quatre parties, et la partie 3 va dans la
  **zone d'exécution** où tourne MOD_FX ; `AC_N` vaut 13 depuis leur retrait,
  donc le bloc 2 fait **416 octets** contre les 6 448 pour lesquels elles ont
  été exportées.

Ce qui revient à la place, c'est leur **forme** : `effect_shape.py` lit le plus
gros blob par image TI dans le même original (5 octets la ligne), `FXN_SHAPE`
la dessine, et l'enregistreur en fait un programme comme les autres. Zéro
résident, zéro conflit de pool.

| Ability | Table | Programme | La banque qu'il remplace |
|---|---:|---:|---:|
| `0x09b` Stasis Sword | 123 o | voir `data/` | 5 642 |
| `0x09c` Split Punch | 163 o | | 6 185 |
| `0x09d` Crush Punch | 108 o | | 3 859 |
| `0x09e` Lightning Stab | 68 o | | 2 614 |
| `0x0a4` Dark Sword | 113 o | | 3 521 |
| `0x0a5` Night Sword | 163 o | | 6 369 |
| `0x020` Haste | 143 o | | 10 316 |
| `0x011` Fire 2 | 193 o | | 5 629 |
| `0x01f` Flare | 183 o | | 3 010 |

**Un cône, pas une ellipse.** La table donne une boîte deux fois plus haute que
large pour les neuf, parce que ce qui la remplit est une lame ou une flamme :
large au sol, en pointe en haut. Dessinée en `blob`, elle revenait en **œuf gris
posé sur la case** -- la bonne taille, la bonne place, et rien de la forme.
`fx_cone` lit les deux mêmes nombres comme l'original les dessine.

**Et trois cônes, pas un.** Un cône gris uni est la même erreur à une autre
forme : le bon contour avec rien dedans, et sur un plateau assombri une masse
d'un seul gris se lit comme un trou découpé dans l'image. Bord blanc, corps gris
clair, cœur blanc au tiers de la largeur -- la veine brillante que les neuf ont
tous -- et une gerbe d'étincelles au-dessus de la pointe, qui reste procédurale.
Le `lumpy` suit le **tick** et non la ligne de table : la ligne ne change qu'un
tick sur deux et le bord restait figé par paires d'images.
