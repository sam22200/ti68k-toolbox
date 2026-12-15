# Du disque PS1 à la TI : le pipeline, étage par étage

Ce fichier est la **colonne vertébrale**. Les pièces existent déjà -- plus de
deux cents scripts dans `tools/`, et le catalogue du disque dans
`.claude/skills/fft-assets/references/disc-map.md`. Ce qui manquait, c'est
l'ordre : quel étage, pour quelle famille d'asset, et **qui tranche à chaque
étage**.

Il est écrit après avoir porté Holy et Meteor, qui ont coûté bien plus cher
qu'ils n'auraient dû. Les raisons sont dans
`campaign/EFFECT_CHOICES.md` -- *« Ce que cette session a coûté »* -- et
presque aucune n'était un bug de code. **C'était le pipeline qui n'était pas
écrit.**

---

## Les huit étages

Chaque étage répond à **une** question. Sauter un étage ne fait pas gagner du
temps : il revient plus tard, en dix allers-retours.

| # | étage | la question | qui tranche |
|---|-------|-------------|-------------|
| 1 | **LOCALISER** | où est-ce sur le disque ? | la machine |
| 2 | **DÉCODER** | quels octets, quelle géométrie ? | la machine |
| 3 | **OBSERVER** | à quoi ça ressemble QUAND LE JEU LE JOUE ? | la machine |
| 4 | **DÉCRIRE** | qu'est-ce que c'est, en une demi-page ? | **toi + la machine** |
| 5 | **RÉDUIRE** | qu'est-ce qui survit à 160x100 en quatre gris ? | **la règle §2** |
| 6 | **PLACER** | archive ou programme ? banc ou primitive ? | la mesure |
| 7 | **JUGER** | est-ce que ça se lit ? | **l'humain, toujours** |
| 8 | **CHIFFRER** | est-ce que ça tient dans la frame ? | le portique |

---

### 1. LOCALISER

    .claude/skills/fft-assets/references/disc-map.md     le catalogue
    tools/extract.py        disc_files() : table des fichiers du CD

Le disque est un ISO avec une table de fichiers. `disc-map.md` dit où vit
chaque famille : `BATTLE/*.SPR` les sprites d'unités, `BATTLE/*.SHP/SEQ` leurs
formes et séquences, `EVENT/FRAME.BIN` l'interface et les icônes,
`MAP/MAPxxx.GNS` les cartes, `EFFECT/E0NN.BIN` les effets, `EVENT/ATCHELP.LZW`
les descriptions d'objets.

**Le disque reste local.** Il n'est jamais dans le dépôt, et rien de ce qui en
dérive non plus (`.gitignore`). Ce qui est versionné, c'est **la commande qui
le reproduit**.

### 2. DÉCODER

    tools/effect_anim.py     EFFECT/E0NN.BIN -> quads, scripts, cast, caméra
    tools/units.py           BATTLE/*.SPR + SHP/SEQ -> images d'unités
    tools/battle_maps.py     MAP/*.GNS -> maillage texturé + profondeur
    tools/common_portraits.py, tools/interface.py, tools/status_glyphs.py
    tools/item_help.py, tools/story_text.py

Et, décisif : **`sources/fft_decomp` est une décompilation octet-exacte**. Elle
nomme chaque fonction et porte sa géométrie en commentaire. C'est comme ça
qu'on a su que les 110 fichiers d'effet « code » sont **trente générateurs
paramétrés, dont quatre couvrent 113 fichiers**. Lis-la avant de mesurer quoi
que ce soit sur le comportement de l'original.

### 3. OBSERVER -- l'étage qu'on saute, et celui qui coûte

    tools/effect_film_ps1.py SET INDEX OUT     l'original JOUANT la capacité
    .claude/skills/ti-port-ps1/scripts/psxrun.py   le disque sous pcsx_rearmed

**Un asset décodé sur fond noir ne dit pas à quoi il ressemble dans le jeu.**
Il ne porte ni échelle, ni fond, ni cadrage, ni contraste -- et ces quatre-là
sont tout ce qui se perd entre le disque et la calculatrice. Haste a été
exporté à presque deux fois sa taille réelle pour avoir sauté cet étage ;
Meteor a été dessiné à un dixième de la sienne.

La course de l'émulateur est **mise en cache** (`x/fx-review/ps1-eNNN/`,
680 images) : elle prend des minutes une fois, puis plus jamais.

### 4. DÉCRIRE -- la description pivot

    tools/effect_phases.py x/fx-review/ps1-eNNN --rows N
    + finalfantasy.fandom.com        (le VOCABULAIRE, jamais un chiffre)
    + sources/fft_decomp             (ce que la chose EST faite de)

Une demi-page, dans `campaign/EFFECT_CHOICES.md`, **avant la moindre ligne de
code**. Sa forme et les quatre questions qu'elle force sont dans
`effect-to-ti.md` §0a-ter. En résumé :

    SUJET    l'objet que l'asset EST          <- ce qu'on garde
    LUMIERE  ce qui l'entoure                 <- ce qui saute en premier
    PHASES   une ligne par phase, MESUREE (duree, luminosite, % d'ecran)
    FOND     l'original clair ou sombre ? la TI est BLANCHE
    ANCRAGE  attache a un acteur, ou a l'ecran ?

Le wiki donne les mots -- « un météore énorme sur vingt-cinq cases » -- et
c'est ce qui a rendu l'impact large et plat au lieu d'un disque. **Il ne donne
jamais une taille, une durée ni une couleur** : celles-là viennent du film.

### 5. RÉDUIRE -- §2 : garder l'objet, jeter la lumière

    tools/effect_export.py --keep 0,2    les emetteurs retenus
    tools/effect_shape.py --keep ...     la forme, une ligne par image TI

160x100 en quatre gris, c'est **1/12 de la surface du PS1 et 1/64 000 de ses
couleurs**. Quelque chose doit partir, et la règle est toujours la même : le
**sujet** reste, la **lumière** part. Le rocher, pas le halo. Le pilier, pas la
nappe blanche. C'est aussi la règle de budget quand ça ne rentre pas en
cycles.

Deux pièges payés comptant :

* **le fond est inversé.** L'original pose du clair sur un ciel qu'il noircit ;
  notre ciel est blanc et `fx_dark()` ne peut pas noircir du blanc. La
  transposition honnête est le négatif.
* **deux niveaux ne suffisent pas.** Un bord noir autour d'un grand centre
  blanc est un **anneau**, parce que le centre est le même blanc que le fond.

### 6. PLACER -- l'archive, pas le programme

    tools/effect_index.py    ffex : l'index ET les tables de formes
    fx_bank.h                lu en place depuis l'archive

**Le programme est l'espace le plus cher du projet** : AMS refuse au-delà de
65 514 octets, et la bataille doit en plus laisser un trou de ~53 Ko pour sa
scène. L'archive, elle, est de la Flash adressable : une table y est lue aussi
vite qu'en RAM et ne coûte rien au résident.

Donc **tout ce qui est donnée va dans l'archive**, et le programme ne garde que
du code. `fx_bank.h` le dit : *« adding an effect is a data change : no
compiled table, no rebuilt core »*. Un effet qui réutilise une primitive
existante coûte aujourd'hui **une ligne d'index et rien d'autre**.

Trois résidences, et elles ne sont pas interchangeables :

| | pour quoi | prix |
|---|---|---|
| **le résident** | ce qui tourne à chaque image | le plus cher, presque plein |
| **le bloc compagnon** | installé une fois, appelé par image | 12 798 / 13 312 o |
| **la zone de modules** | code froid, une fois par action | **48 612 cycles** par installation |

### 7. JUGER -- la tuile de décision

    tools/effect_review.py <id> --abil <ab> --prim <N> --ticks <T> \
                           --set <SET> --index <N> --cycles
    ti-view --decision x/fx-review/review-eNNN.gif

**Les deux panneaux sont sur le terrain** : l'original jouant la capacité dans
une vraie bataille à gauche, le moteur TI à droite, alignés image par image.
Une tuile dont le panneau gauche est le décodage sur fond noir **ne compare
rien** et ne doit jamais être épinglée.

Le bandeau porte ce que ça pèse et ce que ça coûte :
`PRIMITIVE, 0 o d'archive + 320 o de table | pic 357 714 / 360 000 cycles`.

**Avant de montrer, regarde toi-même** (§0a-bis) : empile la rangée de
l'original au-dessus de la tienne, image pour image, et réponds à « est-ce que
c'est la même chose ». Trois passes à toi ; jamais dix à l'humain.

### 8. CHIFFRER

    python3 campaign/check_capacity_render.py --case battle-fx \
        --fx-abil 0x02c --combat-fx --fx-baked --fx-keep

Treize acteurs, le 68000, 360 000 cycles. Le portique vérifie d'abord
**l'égalité des checksums PC/TI**, puis la porte des cycles. Ce qu'une frame
laisse réellement au dessin, une fois le plateau et l'image gardée payés, est
d'environ **148 000 cycles** : c'est contre ce chiffre-là qu'on se mesure, pas
contre 360 000 qui est déjà dépensé.

---

## Les deux exemples complets

### Holy -- `EFFECT/E015.BIN` -> abilité `0x00f`

    effect_film_ps1.py 0x0a 15 x/fx-review/ps1-e015        # 3. observer
    effect_phases.py x/fx-review/ps1-e015 --rows 77        # 4. decrire
    effect_shape.py 15 --name holy --keep 'mesh,0,1,2' \
        --bin campaign/data/ffsh_holy.bin                  # 5. reduire
    # 6. placer :  0x00f:@2:66:77:data/ffsh_holy.bin       dans campaign/Makefile
    effect_review.py 15 --abil 0x00f --prim 2 --ticks 77 --head 66 \
        --set 0x0a --index 15 --cycles                     # 7. juger
    # 8. chiffrer : 355 034 / 360 000

Trim retenu : `mesh,0,1,2` -- *le pilier et le faisceau*. 77 lignes de table,
388 octets, dans l'archive.

### Meteor -- `EFFECT/E047.BIN` -> abilité `0x02c`

    effect_film_ps1.py 0x0c 12 x/fx-review/ps1-e047
    effect_phases.py x/fx-review/ps1-e047 --rows 64
    effect_shape.py 47 --name meteor --centre 42,96,0 --keep '0,2' \
        --bin campaign/data/ffsh_meteor.bin
    # 0x02c:@3:66*:150:data/ffsh_meteor.bin
    effect_review.py 47 --abil 0x02c --prim 3 --ticks 150 --frames 200 \
        --head 66 --global --set 0x0c --index 12 --bodies --cycles
    # 359 676 / 360 000

Trim retenu : `0,2` -- *le rocher*. 64 lignes, 323 octets. `*` parce que
l'effet est **global**, ancré à l'écran. `150` ticks parce que **la durée est
une mesure** : l'original dure 8,64 s et une table de 64 lignes jouée un tick
par ligne en fait 2,13.

---

## Ce qui généralise -- la carte pour l'extracteur

Les huit étages ne sont pas propres aux effets. Chaque famille d'asset les
traverse, avec ses propres outils aux étages 1, 2 et 5 :

| famille | décoder | réduire | juger |
|---|---|---|---|
| **unités** | `units.py` | échelle 0,6 + contour blanc | `original_sprite_review.py` |
| **portraits** | `common_portraits.py` | boîte de dialogue partagée | `management_review.py` |
| **cartes** | `battle_maps.py`, `map_layers.py` | traitement C2 quatre gris + profondeur | `map_art_review.py` |
| **interface** | `interface.py`, `status_glyphs.py` | `slot_icons.py` | `check_interface.py` |
| **textes** | `item_help.py`, `story_text.py` | fonte proportionnelle | `shop_scene.py` |
| **monstres** | `monster_body_assets.py` | `monster_body_bank.py` | `monster_body_review.py` |
| **effets** | `effect_anim.py` | `effect_export.py` / `effect_shape.py`, pilotés par `effect_manifest.py` + `campaign/effects.json` | `effect_review.py`, `swordart_gif.py`, `effects-check` |

**Les étages 3, 4, 6, 7 et 8 sont les mêmes pour tout le monde**, et ce sont
ceux où ça se perd. Un extracteur générique, c'est donc :

1. une **table famille -> outils** pour 1, 2 et 5 (ci-dessus) ;
2. un **étage 3 commun** -- faire jouer l'original et filmer, quelle que soit
   la famille (`psxrun.py` sait déjà le faire ; `effect_film_ps1.py` est son
   cas particulier « lance cette capacité ») ;
3. un **étage 7 commun** -- une planche à deux panneaux sur le terrain, un
   bandeau qui dit le poids et le coût, épinglée pour verdict. `effect_review.py`
   est déjà presque générique : ce qui est spécifique aux effets, c'est le
   choix de la fenêtre et le porteur compilé. `swordart_gif.py` en est la
   variante « bobine » : l'original et la TI côte à côte sur une seule horloge
   réelle (59,5 et 30 im/s rééchantillonnés à 20, ×1), nommée d'après l'effet
   et filmée sur un plateau réduit au duel ;
4. un **étage 6 commun** -- tout ce qui est donnée part dans une archive lue en
   place, et le programme ne garde que du code ;
5. un **étage 9 commun, le manifeste** -- la commande qui a produit l'asset,
   enregistrée avec le **SHA-256 de ses octets**. Les effets l'ont depuis le
   2026-12-03 : `campaign/effects.json`, une entrée par effet (aptitude, fichier
   disque, `--keep`/`--scale`/`--fit`, pool, tête caméra, hash, taille, images,
   ticks, boîte), lue par `tools/effect_manifest.py`. Le Makefile construit à
   travers lui, l'index `ffex` est engendré depuis lui, et `make test` réexporte
   chaque banc depuis l'ISO et compare les empreintes (`effects-check`).
   **L'export est déterministe** : même disque, mêmes arguments, mêmes octets.
   C'est ce qui rend « 50 à 70 effets extraits de l'ISO » rejouable, et c'est
   le modèle à reprendre pour les autres familles -- les arguments vivaient
   avant dans le Makefile ET dans la feuille de décision, et ils ont divergé
   (E163 avait perdu son `--fit 400` d'un côté seulement).

---

## Les invariants, qui valent pour tout asset

1. **L'original qui JOUE est la seule source d'échelle.** Un décodage sur fond
   noir n'en porte aucune.
2. **Le fond de la TI est blanc**, et l'assombrissement préserve le blanc par
   définition. Tout ce qui est clair sur sombre doit être inversé.
3. **Une absence dans un décodage est souvent un maximum**, pas un vide : pas
   de « plus gros blob » quand tout est allumé.
4. **La durée est une mesure**, pas un nombre de lignes de table.
5. **La donnée va dans l'archive, le code dans le programme.** Le programme est
   ce qui manque.
6. **On vérifie sur l'artefact qu'on va montrer**, pas sur le moteur. Et un
   transport se vérifie **par film**, pas par checksum : les deux machines
   peuvent avoir tort ensemble.
7. **Aucun asset ne part sans verdict humain**, sur une planche à deux
   panneaux, sur le terrain.
