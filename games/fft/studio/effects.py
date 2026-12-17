"""Water and weather effects: the catalogue the Studio's two menus (Eau, Météo) pick from, and what a
choice costs the battle a frame (user 2026-12-11: "range ça dans deux menus", "un WARNING
dans Studio si la combinaison des effets choisis (eau + terrain)").

They are the effects reviewed as GIFs, coded in MOD_SURF (surface.inc, surface_fx.inc), first
(x/studio-review/water10, x/studio-review/terrain) and benchmarked under ti-cycles
(x/fxbench/RESULTS.md, 2026-12-11; second pass the same day: the same pixels, compiled shapes and
cached tile rotations, 1.1x to 4.5x cheaper). A cost is cycles a frame drawn after the scene's copy
was put back, on the bench's reference screen: Lenalia 77 view 2 for the water, Zeklaus 76
view 0 for the ground. `measured` False marks a variant priced from its measured parent.

Recalibrated on the TI itself (2026-12-12): every effect built alone into MOD_SURF and drawn in
Gariland's battle under ti-cycles (campaign/check_capacity_render.py --surf N, the board's steady
frames against the board without it; x/surf-bench). The TI cost 1.2x to 8x the bench's price,
so each price was scaled to make the Studio's Gariland figure (map 22, its worst window) the
TI's: a whole frame of the effect, masks steady. TI_K keeps those measures for the engine's
budget (surface_fx.py SURF_COSTS). Gariland's window had 1,287 water pixels; the cost grows with
the rows the water spans more than with its pixels, so a bigger water is priced high.

A map scales an 'area' effect by its water (or ground) on screen: the worst 160x100 window
of its four views, against the reference's. A 'fixed' effect (a number of particles) costs
the same anywhere. The shipped glints are not counted: the measured battle already pays them.
"""
import json
import re

import numpy as np

# the measured battle (campaign/COMBAT_FX.md): mean frame 199k, ordinary peak 263k of 360k
PEAK_FREE = 96_600          # free at the peak: above it, frames drop while units act
MEAN_FREE = 160_000         # free on average: above it, the whole battle slows down

# the bench's reference screens, measured by `screen()` (pixels in the worst window)
REF = dict(water=2883, ground=15118)    # Lenalia 77 view 2; Zeklaus 76 view 0

# the TI's cycles a frame on Gariland (map 22, 38 water tiles in view), each effect alone
# (58 again 2026-12-15, ti3ds-pc: 3 was a Gariland where it drew nothing, a chain of one anchor;
# since br_pick takes the longest drift, two branches, the sprite part's rows included, 36)
# 2026-12-16 (campaign/check_fx_costs.py, piste 8): each effect alone in Gariland's real battle
# on ti3ds-pc (shipped packages, the interrupts and the idle loop left out, per draw), the most
# of three builds' measures (sd 1.6k between them): the water effects cost up to 10 % more than
# these figures, 12 and the weather and creature effects up to 37 % (the old prices came from a
# ti-cycles board): each raised to the measure. A figure above the measure is kept: a rare or
# rhythmic effect (9, 15, 58...) is priced at its full frame, which the window averages away.
# 55 and 57 raised to that measure (2026-12-17: 69k and 60k a draw, against 5k and 51k).
TI_K = {'1': 38, '3': 49, '3b': 49, '3c': 49, '5': 32, '5b': 34, '7': 16, '11': 38, '12': 88, '31': 44, '32': 34, '10': 27, '10b': 56, '10c': 27, '10e': 17, '10f': 60, '15': 31, '15b': 23, '17': 43, '18': 23, '19': 36, '19b': 20, '29': 1, '29b': 1, '9': 55, '9b': 36, '9c': 20, '23': 50, '24d': 36, '24e': 36, '25': 29, '25b': 29, '26': 24, '27': 83, '27b': 45, '28c': 30, '28d': 30, '33': 80, '34': 55, '35': 18, '36': 84, '37': 69, '38': 46, '39': 46, '40': 46, '46': 71, '42': 69, '43': 33, '44': 20, '45': 51, '47': 82, '47b': 42, '47c': 36, '48': 58, '49': 48, '52b': 34, '54': 20, '55': 69, '55b': 47, '56': 71, '56e': 10, '57': 60, '58': 36, '33b': 53, '36b': 27, '59c': 49, '59e': 51, '60': 42, '60b': 27, '62': 23, '62b': 25, '63': 78, '66b': 82, '67': 201, '69': 86, '70': 61, '71': 42, '72': 32, '77': 9, '65': 5, '65b': 5, '68b': 47, '73': 65}
# What an effect costs a frame while the camera pans (surface.inc surf_pcosts: the same measure
# over 30 game frames of a LEFT glide from Ramza's menu, the most of two builds', the plane's
# slide, SURF_SLIDE_K, left out). A tile-cut or lightened draw differs from its still frame both
# ways (55: 5k still, 56k panning; 47: 82k, 33k). An effect the window could not price whole
# keeps its TI_K as a floor; one not drawn on Gariland pans at its TI_K.
PAN_K = {'1': 24, '3': 36, '3b': 36, '3c': 36, '5': 28, '5b': 29, '11': 24, '12': 131, '32': 29, '10': 29, '10b': 56, '10c': 29, '10e': 12, '10f': 57, '15': 31, '15b': 23, '17': 43, '18': 23, '19': 36, '19b': 19, '29': 1, '29b': 1, '9': 55, '9b': 29, '9c': 28, '23': 27, '24d': 38, '24e': 38, '25': 29, '25b': 29, '26': 23, '27': 50, '27b': 27, '28c': 33, '28d': 33, '33': 29, '36': 30, '37': 43, '44': 21, '47': 33, '47b': 28, '47c': 38, '48': 35, '49': 49, '52b': 21, '54': 35, '55': 56, '55b': 57, '56': 74, '56e': 36, '57': 49, '58': 36, '33b': 64, '36b': 41, '60': 42, '60b': 21, '62': 25, '62b': 27, '63': 67, '66b': 47, '67': 75, '69': 80, '70': 48, '71': 39, '72': 21, '65': 14, '65b': 6, '68b': 38}

# (id, family, name, cycles a frame, kind, measured, what it draws, GIF under x/studio-review)
WATER = [
    ('1', 'Surface et fond', 'Écailles vivantes', 66400, 'area', True, 'motif d\'écailles qui ondule', 'water10/lenalia-v2/01-ecailles-vivantes.gif'),
    ('2', 'Surface et fond', 'Galets au fond', 0, 'area', True, 'cuit dans la vue : rien à l\'image', 'water10/lenalia-v2/02-galets-au-fond.gif'),
    ('3', 'Surface et fond', 'Galets + réfraction', 86191, 'area', True, 'lignes décalées d\'un pixel', 'water10/lenalia-v2/03-galets-et-refraction.gif'),
    ('3b', 'Surface et fond', 'Dalles + réfraction', 86191, 'area', False, 'lignes décalées d\'un pixel', 'water10/lenalia-v2/03b-dalles-et-refraction.gif'),
    ('3c', 'Surface et fond', 'Sable ridé + réfraction (réserve)', 86191, 'area', False, 'lignes décalées ; pas d\'eau sableuse dans FFT', 'water10/lenalia-v2/03c-sable-ride-et-refraction.gif'),
    ('4', 'Surface et fond', 'Dalles englouties', 0, 'area', True, 'cuit dans la vue', 'water10/lenalia-v3/04-dalles-englouties.gif'),
    ('5', 'Surface et fond', 'Caustiques', 55975, 'area', True, 'tuile qui glisse', 'water10/lenalia-v2/05-caustiques.gif'),
    ('5b', 'Surface et fond', 'Caustiques fines', 59779, 'area', True, 'tuile qui glisse', 'water10/lenalia-v2/05b-caustiques-fines.gif'),
    ('7', 'Surface et fond', 'Écume des berges', 28084, 'area', True, 'tuile sur le bord', 'water10/lenalia-v2/07-ecume-des-berges.gif'),
    ('8', 'Surface et fond', 'Profondeur tramée', 0, 'area', True, 'cuit dans la vue', 'water10/lenalia-v2/08-profondeur-tramee.gif'),
    ('11', 'Surface et fond', 'Écailles + galets', 66668, 'area', False, 'écailles sur galets cuits', 'water10/lenalia-v2/11-ecailles-et-galets.gif'),
    ('12', 'Surface et fond', 'Herbes ondulantes', 154776, 'area', True, 'points', 'water10/lenalia-v2/12-herbes-ondulantes.gif'),
    ('30', 'Surface et fond', 'Profondeur + galets', 0, 'area', True, 'cuit dans la vue', 'water10/lenalia-v2/30-profondeur-et-galets.gif'),
    ('31', 'Surface et fond', 'Écailles + écume', 77042, 'area', True, 'motif + tuile', 'water10/lenalia-v2/31-ecailles-et-ecume.gif'),
    ('32', 'Surface et fond', 'Galets + caustiques', 59796, 'area', True, 'tuile qui glisse', 'water10/lenalia-v2/32-galets-et-caustiques.gif'),
    ('10', 'Lumière et ciel', 'Reflet de nuages', 47234, 'area', True, 'tuile à deux niveaux', 'water10/lenalia-v2/10-reflet-de-nuages.gif'),
    ('10b', 'Lumière et ciel', 'Nuages sur écailles', 97951, 'area', False, 'tuile à deux niveaux', 'water10/lenalia-v2/10b-nuages-sur-ecailles.gif'),
    ('10c', 'Lumière et ciel', 'Nuages sur galets', 47249, 'area', False, 'tuile à deux niveaux', 'water10/lenalia-v2/10c-nuages-sur-galets.gif'),
    ('10e', 'Lumière et ciel', 'Ombres de nuages', 29683, 'area', False, 'tuile à deux niveaux', 'water10/lenalia-v2/10e-ombres-de-nuages.gif'),
    ('10f', 'Lumière et ciel', 'Nuages de nuit', 105669, 'area', True, 'eau gris foncé, nuages et lune seuls', 'water10/lenalia-v2/10f-nuages-de-nuit.gif'),
    ('15', 'Lumière et ciel', 'Scintillement rare', 30501, 'fixed', True, 'points', 'water10/lenalia-v3/15-scintillement.gif'),
    ('15b', 'Lumière et ciel', 'Scintillement rare et lent', 22203, 'fixed', False, 'points', 'water10/lenalia-v3/15b-scintillement-lent.gif'),
    ('17', 'Lumière et ciel', 'Lune et étoiles', 75729, 'area', True, 'eau gris foncé, colonne de lune seule', 'water10/lenalia-v2/17-lune-et-etoiles.gif'),
    ('18', 'Lumière et ciel', 'Soleil couchant', 40171, 'area', True, 'lignes décalées + points', 'water10/lenalia-v2/18-soleil-couchant.gif'),
    ('19', 'Lumière et ciel', 'Éclats en étoile', 35008, 'fixed', True, 'trois croix', 'water10/lenalia-v2/19-eclats-en-etoile.gif'),
    ('19b', 'Lumière et ciel', 'Éclats sur eau qui glisse', 35088, 'area', False, 'croix + écailles', 'water10/lenalia-v3/19b-eclats-sur-eau-qui-glisse.gif'),
    ('29', 'Lumière et ciel', 'Miroir de la rive', 1759, 'area', True, 'lignes décalées', 'water10/lenalia-v2/29-miroir-de-la-rive.gif'),
    ('29b', 'Lumière et ciel', 'Miroir discret', 1704, 'area', False, 'lignes décalées', 'water10/lenalia-v3/29b-miroir-discret.gif'),
    ('9', 'Vie et météo', 'Ronds dans l\'eau', 54680, 'fixed', True, 'points', 'water10/lenalia-v2/09-ronds-dans-leau.gif'),
    ('9b', 'Vie et météo', 'Ronds lents', 36000, 'fixed', True, 'points', 'water10/lenalia-v3/09b-ronds-lents.gif'),
    ('9c', 'Vie et météo', 'Ronds lents et rares', 19317, 'fixed', False, 'moitié moins de points', 'water10/lenalia-v3/09c-ronds-lents-et-rares.gif'),
    ('23', 'Vie et météo', 'Bulles', 49876, 'fixed', True, 'points', 'water10/lenalia-v2/23-bulles.gif'),
    ('24d', 'Vie et météo', 'Poissons qui errent', 35922, 'fixed', True, 'points', 'water10/lenalia-v4/24d-poissons-qui-errent.gif'),
    ('24e', 'Vie et météo', 'Poissons, eau claire', 36000, 'fixed', True, 'points', 'water10/lenalia-v4/24e-poissons-qui-errent,-eau-claire.gif'),
    ('25', 'Vie et météo', 'Feuilles qui dérivent', 28954, 'fixed', True, 'points', 'water10/lenalia-v2/25-feuilles-qui-derivent.gif'),
    ('25b', 'Vie et météo', 'Feuilles, eau claire', 28954, 'fixed', False, 'points', 'water10/lenalia-v3/25b-feuilles,-eau-claire.gif'),
    ('26', 'Vie et météo', 'Courant (rivières)', 41982, 'area', True, 'tuile à deux niveaux', 'water10/lenalia-v2/26-courant.gif'),
    ('27', 'Vie et météo', 'Pluie fine', 83000, 'fixed', True, 'vingt gouttes', 'water10/lenalia-v2/27-pluie-fine.gif'),
    ('27b', 'Vie et météo', 'Pluie rare et lente', 44520, 'fixed', False, 'dix gouttes', 'water10/lenalia-v3/27b-pluie-rare-et-lente.gif'),
    ('28c', 'Vie et météo', 'Nénuphars ×4, eau claire', 29767, 'fixed', False, 'points', 'water10/lenalia-v4/28c-nenuphars,-eau-claire,-moins.gif'),
    ('28d', 'Vie et météo', 'Nénuphars ×4', 29767, 'fixed', False, 'points', 'water10/lenalia-v4/28d-nenuphars,-moins.gif'),
    ('33', 'Chaleur', 'Vapeur', 79599, 'fixed', True, 'points éclaircis', 'water10/lenalia-v4/33-vapeur.gif'),
    ('34', 'Chaleur', 'Mirage de chaleur', 96524, 'area', True, 'lignes décalées', 'water10/lenalia-v4/34-mirage-de-chaleur.gif'),
    ('35', 'Chaleur', 'Nappe de brume', 31509, 'area', True, 'voile tramé', 'water10/lenalia-v4/35-nappe-de-brume.gif'),
    ('36', 'Chaleur', 'Source chaude', 83966, 'fixed', True, 'points éclaircis', 'water10/lenalia-v4/36-source-chaude.gif'),
    ('37', 'Chaleur', 'Bouffées de fumée', 68463, 'fixed', True, 'sept disques voilés', 'water10/lenalia-v4/37-bouffees-de-fumee.gif'),
    # the second wave (rounds 5-6, user 2026-12-12 "Wow tout est incroyable"): surface_life.inc
    ('54', 'Vie et météo', 'Punaises d\'eau', 41250, 'fixed', True, 'une punaise pour dix cases, qui pivote et tressaille', 'water10/lenalia-v6/54-punaises-d-eau-v2.gif'),
    ('55', 'Vie et météo', 'Grenouille', 5000, 'fixed', True, 'sur son nénuphar, plonge, nage en arc, remonte', 'water10/lenalia-v6/55-grenouille-v2.gif'),
    ('55b', 'Vie et météo', 'Roseaux des berges', 47000, 'fixed', True, 'touffes sur les cases du bord, qui ondulent', 'water10/lenalia-v5/55b-roseaux.gif'),
    ('56', 'Vie et météo', 'Marais (roseaux, souche)', 71000, 'fixed', True, 'roseaux partout au bord, une touffe sur cinq ondule, une souche', 'water10/lenalia-v6/56-marais.gif'),
    ('56e', 'Vie et météo', 'Libellules', 10000, 'fixed', True, 'deux libellules : vol stationnaire, élan, touchent l\'eau', 'water10/lenalia-v6/56e-marais-et-libellules.gif'),
    ('57', 'Lumière et ciel', 'Soleil sur l\'eau', 53429, 'fixed', True, 'disque d\'éblouissement clair, bord blanc qui ondule', 'water10/lenalia-v6/57-soleil-et-galets.gif'),
    ('58', 'Vie et météo', 'Branche qui dérive', 36000, 'fixed', True, 'deux branches suivent l\'eau d\'un bout à l\'autre', 'water10/lenalia-v6/58-branche-qui-derive.gif'),
    ('33b', 'Chaleur', 'Vapeur légère', 53000, 'fixed', True, 'quatre volutes blanches lentes', 'water10/lenalia-v6/33b-vapeur-legere.gif'),
    ('36b', 'Chaleur', 'Source chaude légère', 27000, 'fixed', True, 'deux points qui bouillonnent et leurs volutes', 'water10/lenalia-v6/36b-source-chaude-legere.gif'),
    # the falls (user 2026-12-13 "Oui, zirekile"): a map's own fall faces, read from its bank
    # (surface_fx.falls_block, surface_falls.inc); only on a map with falls (SUITS falls)
    ('59c', 'Chutes', 'Nappe et écume en contrebas', 49000, 'fixed', True, 'la nappe qui tombe en colonnes, l\'écume qui bout dans le bassin, quatre ronds', 'water10/lenalia-v6/59c-ecume-en-contrebas-seule.gif'),
    ('59e', 'Chutes', 'Cordes et écume en contrebas', 51000, 'fixed', True, 'les cordes blanches qui ondulent sur la chute, l\'écume du bassin', 'water10/lenalia-v6/59e-cascade-livree-et-ecume.gif'),
]
# the Weather menu: the terrain effects (user 2026-12-11: "mets ça dans les effets météo"),
# each placed in a zone of the map rather than everywhere ("ne pas généraliser les effets
# terrain partout"): the low third, the high third, all the ground, or tiles (chimneys)
WEATHER = [
    ('38', 'Brume', 'Brume des creux', 45864, 'area', True, 'voile tramé', 'terrain/38-brume-des-creux.gif'),
    ('39', 'Brume', 'Brume des hauteurs', 45861, 'area', False, 'voile tramé', 'terrain/39-brume-des-hauteurs.gif'),
    ('40', 'Brume', 'Brume de cimetière', 45856, 'area', False, 'voile tramé épais', 'terrain/40-brume-de-cimetiere.gif'),
    ('46', 'Brume', 'Brume stagnante', 70738, 'fixed', True, 'six nappes', 'terrain/46-brume-stagnante.gif'),
    ('42', 'Lumière et chaleur', 'Poussière dorée', 69014, 'area', False, 'rafale toutes les 30 s à 1 min : rais de lumière + quarante points', 'terrain/42-poussiere-doree.gif'),
    ('43', 'Lumière et chaleur', 'Mirage doux', 32948, 'area', True, 'lignes décalées, une sur trois', 'terrain/43-mirage-doux.gif'),
    ('44', 'Lumière et chaleur', 'Mirage au loin', 19871, 'area', False, 'mirage doux sur le fond seul', 'terrain/44-mirage-au-loin.gif'),
    ('45', 'Lumière et chaleur', 'Vent de sable', 50899, 'area', True, 'rafale toutes les 1 à 3 min : éclaircir en bandes', 'terrain/45-vent-de-sable.gif'),
    ('47', 'Vent et froid', 'Liserés de vent', 81813, 'fixed', True, 'cinq traînées', 'terrain/47-liseres-de-vent.gif'),
    # user 2026-12-11: "une variante avec 2 fois moins de traînées et une autre ... trait simple"
    ('47b', 'Vent et froid', 'Liserés de vent, moitié', 41955, 'fixed', True, 'trois traînées doublées', 'terrain/47b-liseres-de-vent-moitie.gif'),
    ('47c', 'Vent et froid', 'Liserés de vent, trait simple', 35690, 'fixed', True, 'trois traînées, un seul trait', 'terrain/47c-liseres-de-vent-trait-simple.gif'),
    ('48', 'Vent et froid', 'Neige fine', 57329, 'fixed', True, 'quarante-cinq flocons', 'terrain/48-neige-fine.gif'),
    ('49', 'Vent et froid', 'Givre', 47358, 'fixed', True, 'six croix', 'terrain/49-givre.gif'),
    ('52b', 'Villes', 'Fumée fine et lente', 11037, 'spot', True, 'trois bouffées en damier clair, rien en plein (user 2026-12-11 ; coût par cheminée)', 'terrain/52b-fumee-fine-et-lente.gif'),
    # user 2026-12-11: 52 (big smoke), 53 and 53b (lit windows) removed: "garde que 52b"
    # the second wave's ground and sky (rounds 7-9, user 2026-12-12 "je les valide tous", "70 à
    # 74 ok"): surface_sky.inc. One version of each map: nothing darkens or relights it.
    ('60', 'Vie', 'Lucioles', 42000, 'fixed', True, 'des lucioles qui s\'allument lentement, cerclées de sombre', 'terrain/v7b/60-lucioles.gif'),
    ('60b', 'Vie', 'Lucioles sur des cases', 9000, 'spot', True, 'deux lucioles par case choisie (coût par case)', 'terrain/v7b/60b-lucioles-sur-cases.gif'),
    ('62', 'Ciel', 'Vol d\'oiseaux', 18158, 'fixed', True, 'un V de quatre oiseaux traverse le haut de l\'écran', 'terrain/v7b/62-vol-doiseaux.gif'),
    ('62b', 'Ciel', 'Vol d\'oiseaux et ombres', 20238, 'fixed', True, 'le V et son ombre au sol', 'terrain/v7b/62b-vol-doiseaux-et-ombres.gif'),
    ('63', 'Ciel', 'Ombre de nuage', 78000, 'fixed', True, 'une ombre douce traverse la carte en 30 s', 'terrain/v7b/63-ombre-de-nuage.gif'),
    ('66b', 'Pluie et orage', 'Orage, pluie en biais', 82000, 'fixed', True, 'pluie en biais, couronnes au sol et un éclair toutes les 30 s', 'terrain/v9/66b-orage-pluie-en-biais.gif'),
    ('67', 'Lumière et chaleur', 'Rais de lumière (intérieur)', 66999, 'spot', True, 'deux rais obliques et leurs poussières (coût par fenêtre)', 'terrain/v8/67-rais-de-lumiere-en-interieur.gif'),
    ('69', 'Lumière et chaleur', 'Torches', 28666, 'spot', True, 'flamme et halo qui palpitent, cartes sombres (coût par torche)', 'terrain/v8/69-torches-et-braseros.gif'),
    ('70', 'Villes', 'Étendards au vent', 20332, 'spot', True, 'un étendard qui ondule, liseré blanc (coût par étendard)', 'terrain/v9/70-etendards-au-vent.gif'),
    ('71', 'Vie', 'Feuilles mortes', 42000, 'fixed', True, 'seize feuilles tombent, se posent, s\'effacent', 'terrain/v9/71-feuilles-mortes.gif'),
    ('72', 'Vie', 'Chauves-souris', 10666, 'spot', True, 'quatre chauves-souris autour d\'un perchoir', 'terrain/v9/72-chauves-souris.gif'),
    # user 2026-12-15: 74 (slanted rain and crowns) removed, "les éclaboussures c'est nul"; its rain
    # and crowns stay as 66b's (fx_splash)
    ('65', 'Vie', 'Ondes sous les pas', 5000, 'fixed', True, 'un rond part des jambes à chaque pas de l\'unité qui marche dans l\'eau', 'terrain/v8/65-ondes-sous-les-pas.gif'),
    ('65b', 'Vie', 'Poussière sous les pas', 5000, 'fixed', True, 'deux bouffées claires à chaque pas de l\'unité qui marche sur le sol sec', 'terrain/v8/65b-poussiere-sous-les-pas.gif'),
    ('68b', 'Vie', 'Corbeaux', 15667, 'spot', True, 'un corbeau par case, perché sur un point haut ; il s\'envole quand une unité approche et revient (coût par corbeau)', 'terrain/v8/68b-corbeaux-v2.gif'),
    ('73', 'Eau et ports', 'Ressac au port', 65000, 'spot', True, 'deux vagues montent contre le quai et se retirent ; une barque amarrée tangue sur la case choisie', 'terrain/v9/73-ressac-au-port.gif'),
    # user 2026-12-14: "la pluie de base (24 gouttes toutes droites) devrait être un effet": rain.inc, the
    # scenario's rain (the E2 pick), drawn by the core (6k in asm), no MOD_SURF part
    ('77', 'Pluie et orage', 'Pluie droite', 9000, 'fixed', True, 'vingt-quatre gouttes noires tombent tout droit (la pluie du scénario)', 'terrain/v10/77-pluie-droite.gif'),
]
# user 2026-12-11: 41 (morning light) removed; 42 and 45 are too busy to stay on: a gust that
# passes now and then (42 "une fois toutes les 30s / 1 min", 45 "une fois par min ou 3 min").
# A gust costs its full price while it blows (the peak), and its share of the time on average.
RARE = {'42': (30, 60, 4), '45': (60, 180, 5)}   # id: (every s at most often, at least often, lasts s)
ZONES = ('all', 'low', 'high')         # a 'spot' effect takes tiles instead
WHOLE = ('44', '48', '62', '62b', '63', '77')   # effects that are not placed: the far rows, snow, the sky's
ZONE_FIXED = ('46',)             # placed, yet drawn through its zone's plane (fx_stagnant)
ZONE_FR = dict(all='tout le sol', low='parties basses', high='hauteurs')
FIELDS = ('id', 'family', 'name', 'cycles', 'kind', 'measured', 'what', 'gif')
MENUS = dict(fx_water=WATER, fx_weather=WEATHER)
BY_ID = {k: {i[0]: dict(zip(FIELDS, i)) for i in lst} for k, lst in MENUS.items()}
MENU_FR = dict(fx_water='Eau', fx_weather='Météo')
LIMIT = PEAK_FREE              # what a proposal may cost: the peak's margin (less 20 % for the estimate until
                               # the prices were measured in the battle, check_fx_costs.py; user 2026-12-16)
# A surface effect needs the map's masks per view (history/campaign/WATER_MASK_DEPTH.md):
# - WATER (and its shore) is not stored: the battle draws it from the tile table and the view's
#   depth with the reach rings' routine, ~4.9 KB of RAM for the window, refreshed on camera moves
#   from a queue spread at 130k a frame. 0 bytes of archive.
# - a ZONE (low ground, heights, all the ground) is not stored either (user 2026-12-12): the
#   battle rebuilds it once the camera stops from the same depth (a zone byte per window byte
#   column and diagonal, the zone water tiles' tops taken out), 280-490k for a whole window,
#   ~2.6 KB of RAM, 0 bytes of archive; frozen while the camera scrolls.
# Both are frozen during a spell, their RAM lent to the effects module. Baked effects (0 cycles),
# the far rows and the particle effects (positions listed offline, like the glints) need none.


def needs_mask(e, menu):
    """'water', 'zone' or False: which mask the effect reads."""
    if e['id'] in ZONE_FIXED:
        return 'zone'
    if e['kind'] != 'area' or e['cycles'] <= 0 or e['id'] in WHOLE:
        return False
    return 'water' if menu == 'fx_water' else 'zone'


# While the camera moves (surface.inc surf_frame, ti-cycles on the Gariland pan 2026-12-12):
# PAN_LIVE draw whole, cut by their own tiles (SN_TILE: worst pan frame 325-352k);
# PAN_LIGHT draw lightened (SN_PAN): scales and caustics one row in two (348-352k), the
# particles one in two to six (342-358k). Every other water effect holds until the camera
# stands (the water cut alone is 73k, a pan frame ~300k without effects). A set of PAN_LIVE and
# PAN_LIGHT effects only leaves the water plane unslid (SN_PWET, 2026-12-17: 27 133 -> 49k).
PAN_LIVE = ('15', '15b', '19', '24d', '24e', '28c', '28d', '54', '55', '55b', '56', '56e', '58')
PAN_LIGHT = ('1', '11', '5', '5b', '32', '9', '9b', '9c', '23', '25', '25b', '27', '27b', '33', '36', '37', '33b', '36b')
# Weather with no zone plane draws during a pan too: 44, 47c, 49, 52b whole (worst pan frame
# 324-356k), 47, 47b and 48 lightened (WEATHER_LIGHT, surf_pan_mul).
WEATHER_LIGHT = ('47', '47b', '48', '66b')
# Menu effects on the water plane: they hold while the camera moves (73's surf reads the shore)
PAN_HELD = ('73', '59c', '59e')


def held_on_scroll(e, menu):
    """True when the battle hides the effect while the camera moves (surface.inc surf_frame):
    every water effect but the baked ones, PAN_LIVE and PAN_LIGHT, and every effect on a
    zone mask."""
    return (menu == 'fx_water' and e['cycles'] > 0 and e['id'] not in PAN_LIVE + PAN_LIGHT) \
        or needs_mask(e, menu) == 'zone' or e['id'] in PAN_HELD


def scroll_level(e, menu):
    """'baked' (draws nothing), 'live' (scroll OK: whole while the camera moves), 'light'
    (scroll dégradé: fewer particles or a row in two, never frozen) or 'held' (frozen until the
    camera stands): what surface.inc surf_frame does with it."""
    if e['cycles'] <= 0:
        return 'baked'
    if held_on_scroll(e, menu):
        return 'held'
    return 'light' if e['id'] in PAN_LIGHT + WEATHER_LIGHT else 'live'


def catalogue():
    """The two menus for a client, the zones and the budget; each effect with its categories
    (CAT) and its scroll level."""
    def one(i, k):
        e = dict(zip(FIELDS, i))
        env, weather, light, slot = CAT[e['id']]
        return dict(e, mask=needs_mask(e, k), held=held_on_scroll(e, k), scroll=scroll_level(e, k),
                    pan_live=i[0] in PAN_LIVE, pan_light=i[0] in PAN_LIGHT + WEATHER_LIGHT,
                    env=list(env), weather=list(weather), light=list(light), slot=slot)
    return dict(menus={k: ranked(k, [dict(one(i, k), rank=RANKS[rank(k, i[0])[0]]) for i in lst], lambda e: e['id'])
                       for k, lst in MENUS.items()},
                zones=ZONE_FR, peak_free=PEAK_FREE, mean_free=MEAN_FREE, limit=LIMIT,
                weathers=WEATHER_FR, combos=ranked('sets', combos(), lambda x: x['name']))


def valid(key, value, nx=None, nz=None):
    """A menu's decision. Water: a list of distinct effect ids. Weather: a list of
    {id, zone} (zone all / low / high) or, for a chimney effect, {id, tiles: [[x, z], ...]}.
    Returned in catalogue order, one entry per effect."""
    if not isinstance(value, list):
        raise ValueError('%s: a list' % key)
    order = list(BY_ID[key])
    if key == 'fx_water':
        if any(not isinstance(x, str) or x not in BY_ID[key] for x in value):
            raise ValueError('fx_water: unknown effect in %s (fft-studio effects)' % value)
        return sorted(set(value), key=order.index)
    out = {}
    for x in value:
        x = dict(id=x) if isinstance(x, str) else x
        e = BY_ID[key].get(x.get('id')) if isinstance(x, dict) else None
        if e is None:
            raise ValueError('fx_weather: unknown effect %r (fft-studio effects)' % (x,))
        if e['kind'] == 'spot':
            tiles = [list(map(int, t)) for t in x.get('tiles') or []]
            if not tiles or any(len(t) != 2 for t in tiles):
                raise ValueError('fx_weather %s: tiles [[x, z], ...] where the smoke rises' % e['id'])
            if nx is not None and any(not (0 <= t[0] < nx and 0 <= t[1] < nz) for t in tiles):
                raise ValueError('fx_weather %s: a tile outside the %dx%d map' % (e['id'], nx, nz))
            out[e['id']] = dict(id=e['id'], tiles=tiles)
        else:
            zone = x.get('zone', 'all')
            if zone not in ZONES:
                raise ValueError('fx_weather %s: zone one of %s' % (e['id'], ', '.join(ZONES)))
            out[e['id']] = dict(id=e['id'], zone=zone)
    return [out[i] for i in order if i in out]


_screens = {}


def _worst(mask):
    """The most pixels of mask any 160x100 window holds."""
    h, w = min(100, mask.shape[0]), min(160, mask.shape[1])
    c = np.pad(mask.astype(np.int32).cumsum(0).cumsum(1), ((1, 0), (1, 0)))
    return int((c[h:, w:] - c[:-h, w:] - c[h:, :-w] + c[:-h, :-w]).max())


def heights(m):
    """Each tile's height, and the low / high thresholds (the thirds of the dry tiles)."""
    import mapstudio as ms
    g = ms.geometry(m)
    h = np.array([ms.tile(m, i % g['nx'], i // g['nx'])['h'] for i in range(len(g['cells']))])
    wet = np.array([(b[0] & 0x3F) in ms.WATER for b in g['cells']])
    dry = h[~wet] if (~wet).any() else h
    return h, wet, float(np.percentile(dry, 33)), float(np.percentile(dry, 67))


# Wide water (user 2026-12-16: on a one-tile canal, Gariland's, only an effect's surface pattern;
# its core, the sun, the moon's column, the herbs, the pads, the frog..., only where the water is
# at least 2x2). A water tile is wide when a 2x2 of water holds it (the engine's anchor test,
# surface.inc surf_wide); a stretch of wide tiles (4-neighbours) carries cores by its size: one
# from 4 tiles (2x2, 3x3, 2x5), two from 16 (4x4, 5x5), three from 36 (6x6, 4x9); a canal one
# tile wide (1x9) carries none. The sun's disc needs a stretch of 9 (3x3, 2x5).
CORE = ('57', '17', '10f', '12', '28c', '28d', '55', '36', '36b', '24d', '24e', '18')
CORE_ONLY = ('57', '12', '28c', '28d', '55', '36', '36b', '24d', '24e')   # nothing outside the core
CORE_MIN = {'57': 9}                     # the stretch a core needs, tiles (else 4)
CORE_STEPS = (4, 16, 36)                 # the cores a stretch carries: one per step reached


def wide(m):
    """Map m's wide water tiles (a flat mask, the battle's tile order) and the sizes of its wide
    stretches, the largest first."""
    import mapstudio as ms
    g = ms.geometry(m)
    nx, nz = g['nx'], g['nz']
    w = np.array([(b[0] & 0x3F) in ms.WATER for b in g['cells'][:nx * nz]], bool).reshape(nz, nx)
    q = w[:-1, :-1] & w[1:, :-1] & w[:-1, 1:] & w[1:, 1:]       # the 2x2 windows all water
    wd = np.zeros_like(w)
    for dz in (0, 1):
        for dx in (0, 1):
            wd[dz:dz + nz - 1, dx:dx + nx - 1] |= q
    seen, sizes = np.zeros_like(wd), []
    for z0, x0 in zip(*np.nonzero(wd)):
        if seen[z0, x0]:
            continue
        seen[z0, x0], todo, n = True, [(z0, x0)], 0
        while todo:
            z, x = todo.pop()
            n += 1
            for z1, x1 in ((z + 1, x), (z - 1, x), (z, x + 1), (z, x - 1)):
                if 0 <= z1 < nz and 0 <= x1 < nx and wd[z1, x1] and not seen[z1, x1]:
                    seen[z1, x1] = True
                    todo.append((z1, x1))
        sizes.append(n)
    return wd.ravel(), sorted(sizes, reverse=True)


def cores(m):
    """How many core effects map m's wide water carries at once (CORE_STEPS per stretch)."""
    return sum(sum(n >= s for s in CORE_STEPS) for n in wide(m)[1])


def core_ok(m, i):
    """Effect i may be drawn on map m: no core, or a wide stretch big enough for it."""
    if str(i) not in CORE_ONLY:
        return True
    sizes = wide(m)[1]
    return bool(sizes) and sizes[0] >= CORE_MIN.get(str(i), CORE_STEPS[0])


def screen(m):
    """Pixels in the worst 160x100 window of map m's four views (~1 s, kept per process):
    its water, its dry ground, and the ground of the low and high thirds."""
    import look
    import mapstudio as ms
    key = (m, look._polyset(m), json.dumps([ms.decision(m, 'crop'), ms.decision(m, 'underside')]))
    if key not in _screens:
        top, rows = look.window(m)
        h, wet, lo, hi = heights(m)
        out = dict(water=0, ground=0, low=0, high=0)
        for r in range(4):
            k = look.kit(m, r)
            sl = slice(top, top + rows)
            water = k['water'][sl]
            ground = ~k['bg'][sl] & ~water
            face = np.fliplr(look.base(m, r)['face'])[sl]
            cell = np.where(face >= 0, face // 5, -1)
            th = np.where(cell >= 0, h[np.clip(cell, 0, len(h) - 1)], np.nan)
            for name, mask in (('water', water), ('ground', ground),
                               ('low', ground & (th <= lo)), ('high', ground & (th >= hi))):
                out[name] = max(out[name], _worst(mask))
        _screens[key] = out
    return _screens[key]


def cost(m, water, weather, animated=True):
    """What the effects chosen cost map m a frame: each line, the total and its level
    (ok / warning above the peak's free cycles / over above the mean's). Water effects
    cost nothing on a map whose water is not animated (none / static)."""
    s = screen(m)
    lines = []
    for i in (water if animated else []):
        e = BY_ID['fx_water'][i]
        scale = s['water'] / REF['water'] if e['kind'] == 'area' else 1.0 if s['water'] else 0.0
        lines.append(dict(menu='fx_water', id=i, name=e['name'], cycles=round(e['cycles'] * scale),
                          measured=e['measured'], scale=round(scale, 2), where='eau', share=1.0))
    for x in weather:
        e = BY_ID['fx_weather'][x['id']]
        if e['kind'] == 'spot':
            scale, where = float(len(x['tiles'])), '%d cheminée%s' % (len(x['tiles']), 's' if len(x['tiles']) > 1 else '')
        else:
            area = 'ground' if x['zone'] == 'all' else x['zone']
            scale = s[area] / REF['ground'] if e['kind'] == 'area' else 1.0
            where = ZONE_FR[x['zone']]
        r = RARE.get(e['id'])
        if r:
            where += ', une rafale de %d s toutes les %d s à %d min' % (r[2], r[0], r[1] // 60)
        lines.append(dict(menu='fx_weather', id=e['id'], name=e['name'], cycles=round(e['cycles'] * scale),
                          measured=e['measured'], scale=round(scale, 2), where=where,
                          share=r[2] / r[0] if r else 1.0))
    total = sum(x['cycles'] for x in lines)                  # while every gust blows: the peak
    mean = round(sum(x['cycles'] * x['share'] for x in lines))
    level = 'over' if mean > MEAN_FREE else 'warning' if total > PEAK_FREE else 'ok'
    return dict(lines=lines, total=total, mean=mean, level=level, peak_free=PEAK_FREE, mean_free=MEAN_FREE,
                limit=LIMIT, screen=s, ref=REF)


# ---------------------------------------------------------------- proposals

def chimneys(m, n=3):
    """Where smoke would rise in a town: the highest dry tiles under a roof line, at least
    three tiles apart (roofs are the highest tiles of FFT's towns). Claude moves them by hand."""
    import mapstudio as ms
    g = ms.geometry(m)
    h, wet, lo, hi = heights(m)
    out = []
    for i in np.argsort(-h, kind='stable'):
        x, z = int(i % g['nx']), int(i // g['nx'])
        if wet[i] or h[i] < hi:
            break
        if all(abs(x - a) + abs(z - b) >= 3 for a, b in out):
            out.append([x, z])
        if len(out) == n:
            break
    return out


def perches(m, n=3):
    """Where crows sit: the highest dry tile, and the next highest within six tiles of it, two
    apart -- a flock one screen shows (user 2026-12-15: chimneys() spread them over the map's
    corners and only one crow was ever seen)."""
    import mapstudio as ms
    g = ms.geometry(m)
    h, wet, lo, hi = heights(m)
    order = [int(i) for i in np.argsort(-h, kind='stable') if not wet[i] and h[i] >= hi]
    if not order:
        return []
    x0, z0 = order[0] % g['nx'], order[0] // g['nx']
    out = [[x0, z0]]
    for i in order[1:]:
        x, z = i % g['nx'], i // g['nx']
        if abs(x - x0) + abs(z - z0) <= 6 and all(abs(x - a) + abs(z - b) >= 2 for a, b in out):
            out.append([x, z])
        if len(out) == n:
            break
    return out


TOWN = ('city', 'town', 'gate', 'castle', 'church', 'cathedral', 'monastery', 'gariland', 'dorter', 'igros',
        'lesalia', 'zaland', 'goug', 'warjilis', 'bervenia', 'yardrow', 'riovanes', 'zeltennia', 'limberry',
        'orbonne', 'lionel', 'fort', 'slums', 'inn', 'quarter', 'roof')
TRAITS = dict(cemetery=('cemetery', 'graveyard', 'tomb'), desert=('desert', 'sand', 'zeklaus', 'wasteland'),
              cold=('snow', 'ice', 'frost', 'peak', 'mount '), hills=('hill', 'plain', 'highland', 'mountain', 'field'),
              town=TOWN, forest=('wood', 'forest', 'grove'), marsh=('swamp', 'marsh', 'bog', 'mire', 'fen'),
              warm=('spring', 'volcan', 'lava'))

# Water in twos and threes (user 2026-12-12: "propose des duos / trios si ça passe"): the engine
# draws a map's effects in catalogue order (surface_fx.inc surf_draw), so one baked bottom
# (2, 4, 8, 30: 0 cycles) or one surface (29b...) takes the water, then point effects draw
# over it as sprites. Mocked up on Sweegy Woods (x/studio-review/water10/combos.py); a set is
# proposed whole or not at all. A set is a composition, never new code: the map's descriptor
# lists its ids. While the camera moves the engine draws one effect of it, the first in
# catalogue order that goes on, and the second or third when it stands only if the frame's
# estimate has their room (surf_frame): the eleven sets' worst Gariland pan frame went from
# 337-400k (seven over 360k) to 327-353k (ti-cycles 2026-12-12).
WATER_SETS = [
    ('Étang', ['28d', '24d'], 'nénuphars et poissons, les poissons seuls en scroll'),
    ('Miroir habité', ['29b', '24d', '15b'], 'la rive qui tremble, poissons, scintillement'),
    ('Fond clair et vif', ['2', '24d', '15b'], 'galets au fond, poissons, scintillement'),
    ('Mare profonde', ['30', '28d', '9c'], 'profondeur et galets, nénuphars, ronds'),
    ('Miroir et ronds', ['29b', '9c'], 'la rive qui tremble, quelques ronds'),
    ('Sous-bois', ['2', '25'], 'galets au fond, feuilles qui dérivent'),
    ('Plein soleil', ['2', '19', '24d'], 'galets au fond, éclats de soleil, poissons'),
    ('Miroir au soleil', ['29b', '19'], 'la rive qui tremble sous les éclats de soleil'),
    ('Eau vivante', ['15b', '9c', '24d'], 'scintillement, quelques ronds, poissons'),
    ('Nénuphars au soleil', ['2', '15b', '28d'], 'galets au fond, scintillement, nénuphars'),
    ('Averse', ['30', '27b'], 'profondeur et galets, pluie rare et lente'),
    # the second wave's duos (rounds 5-6, x/studio-review/water10/lenalia-v6: 56b-d, 57b-c,
    # 33c, 36c, 29r, 29s, 7r), composed from the catalogue's own effects
    ('Marais et punaises', ['54', '56'], 'roseaux, souche, punaises qui patinent'),
    ('Marais et grenouille', ['55', '56'], 'roseaux, souche, la grenouille sur sa feuille'),
    ('Marais et pluie', ['27b', '56'], 'roseaux, souche, pluie rare et lente'),
    ('Marais et libellules', ['56', '56e'], 'roseaux, souche, deux libellules'),
    ('Soleil et galets', ['2', '57'], 'galets au fond, l\'éblouissement du soleil'),
    ('Soleil et profondeur', ['8', '57'], 'profondeur tramée, l\'éblouissement du soleil'),
    ('Soleil et poissons', ['24d', '57'], 'poissons, l\'éblouissement du soleil'),
    ('Vapeur légère et ronds', ['9', '33b'], 'volutes lentes, ronds dans l\'eau'),
    ('Source légère et galets', ['2', '36b'], 'galets au fond, bouillons et volutes'),
    ('Miroir et poissons', ['29', '24d'], 'la rive qui tremble, poissons'),
    ('Miroir et ronds vifs', ['29', '9'], 'la rive qui tremble, ronds dans l\'eau'),
    ('Écume et poissons', ['7', '24d'], 'écume des berges, poissons'),
    ('Étang vivant', ['55b', '54'], 'roseaux des berges, punaises'),
]
# Weather in twos (64 "ciel de beau temps", round 7: the birds and their shadow under a cloud's)
SKY_SETS = [
    ('Ciel de beau temps', ['62b', '63'], 'vol d\'oiseaux et leur ombre, une ombre de nuage'),
    ('Ville au vent', ['52b', '70'], 'fumée des cheminées, étendards'),
    ('Automne', ['47c', '71'], 'feuilles mortes, liserés de vent'),
    ('Nuit de marais', ['60', '46'], 'lucioles, brume stagnante'),
    ('Cimetière aux corbeaux', ['68b', '40'], 'corbeaux sur les tombes, brume de cimetière'),
    ('Château aux torches', ['69', '72'], 'torches aux murs, chauves-souris'),
    ('Marche au vent', ['65b', '47c'], 'poussière sous les pas, liserés de vent'),
    ('Port sous la pluie', ['73', '77'], 'ressac au quai, pluie droite'),
]
# Alone over the budget, so in no set: the sunset 18 (71k on Gariland, 79-138k elsewhere), the
# fine rain 27 (131k), the waving weeds 12 (302k) and the heat effects 33-37 (115-379k).

# ---------------------------------------------------------------- categories (user 2026-12-12)
# "Catégorise chaque effet ... pour sélectionner un pool d'effets selon la météo et
# l'environnement de la map". Each effect: where it belongs (env), under which weather, in
# which light, and the place it takes on screen (slot: a set holds one 'bottom' or 'surface'
# and points over it). The scroll level comes from the engine (scroll_level).
#   env: 'water' any water, 'still', 'flow', 'marsh', 'warm' (hot springs), or the ground's
#        'ground' anywhere, 'town', 'forest', 'desert', 'cold', 'cemetery', 'hills', 'indoor'
#   weather: 'clear', 'sun', 'cloud', 'rain', 'storm', 'fog', 'wind', 'snow' ('any': all)
#   light: 'day', 'night' (a night battle), 'dark' (a map ripped dark: no relighting, user
#          2026-12-12), 'any'
# The sets measured on the TI (2026-12-12, Gariland's board and pan carrier under ti-cycles,
# campaign/SURFACE_FX.md): a pan frame is ~300k before any effect, so no set keeps two effects
# whole while the camera moves: the later ones draw only with SURF_PAN_ROOM to spare. 'none':
# impossible -- the MOD_SURF image passes MOD_ZONE (9,654 bytes: 9,798-11,782) or an effect
# never fits beside the other (46's stagnant fog, 239k). Keyed by fxtiles.set_id.
COMBO_MEASURED = {'54-56': 'none', '55-56': 'none', '56-56e': 'none', '68b-40': 'none', '60-46': 'none'}


def combo_scroll(water, weather):
    """A set's scroll level (surface.inc surf_frame): while the camera moves the first effect
    that goes on always draws, the others only when the frame's estimate has their room plus
    SURF_PAN_ROOM, which a pan frame never has for two whole effects -- so a set of two drawn
    effects or more is 'light' (scroll dégradé) when one of them draws while moving, 'held'
    when none does, 'live' when it draws one effect only and that one live; COMBO_MEASURED's
    verdicts first ('none': impossible)."""
    key = '-'.join(list(water) + list(weather))
    if key in COMBO_MEASURED:
        return COMBO_MEASURED[key]
    es = [(BY_ID['fx_water'][i], 'fx_water') for i in water] + [(BY_ID['fx_weather'][i], 'fx_weather') for i in weather]
    drawn = [(e, k) for e, k in es if e['cycles'] > 0]
    on = [(e, k) for e, k in drawn if not held_on_scroll(e, k)]
    if not drawn:
        return 'baked'
    if not on:
        return 'held'
    return scroll_level(*on[0]) if len(drawn) == 1 else 'light'


def combos():
    """Every set (WATER_SETS, SKY_SETS) with its categories: the places all its effects
    share (or their union when none is shared), the weather they share, its scroll level."""
    out = []
    for kind, lst in (('fx_water', WATER_SETS), ('fx_weather', SKY_SETS)):
        for name, ids, what in lst:
            cats = [CAT[i] for i in ids]
            env = set.intersection(*[set(c[0]) for c in cats]) or set.union(*[set(c[0]) for c in cats])
            ws = [set(c[1]) for c in cats if c[1] != _A]
            weather = sorted(set.intersection(*ws)) if ws else ['any']
            water, weath = (ids, []) if kind == 'fx_water' else ([], ids)
            if combo_scroll(water, weath) == 'none':
                continue                           # impossible on the TI (COMBO_MEASURED)
            out.append(dict(name=name, menu=kind, ids=list(ids), what=what, env=sorted(env),
                            weather=weather or ['any'], scroll=combo_scroll(water, weath)))
    return out


# The user's ratings (2026-12-14, a review on Gariland under the 77k budget: "refaire les
# listes ... du mieux noté au moins bien noté", the useless last): the lists the clients show
# (catalogue, tds.fx_text) go top, medium, not rated (over 77k there, or not seen), poor, useless;
# in each the order of the review, then the catalogue's. The draw weighs it (user 2026-12-16,
# fxpick.RATE_W: top twice a medium or unrated one, poor half); a useless one is out of it (DRAW_OFF).
RANKS = ('top', 'moyen', '', 'bof', 'inutile')
RATED = dict(
    fx_water=(('1', '2', '5', '5b', '8', '11', '30', '32', '10e', '18', '29', '29b', '9b', '9c', '24d',
               '25', '25b', '27b', '28c', '28d', '54', '55', '55b', '56e', '57'),
              ('7', '15b', '19', '9', '23', '24e'), (), ('4',), ('31',)),
    fx_weather=(('62', '62b', '63', '66b', '77', '70', '65', '65b', '68b'), ('47b', '47c', '38'), (), (), ('52b',)),
    sets=(('Étang', 'Miroir habité', 'Fond clair et vif', 'Mare profonde', 'Miroir et ronds', 'Sous-bois',
           'Plein soleil', 'Miroir au soleil', 'Averse'), ('Eau vivante', 'Nénuphars au soleil'), (), (), ()))


def rank(menu, key):
    """(tier, place in the review): `key` an effect id, or a set's name with menu 'sets'."""
    for t, ids in enumerate(RATED[menu]):
        if key in ids:
            return t, ids.index(key)
    return RANKS.index(''), 0


def ranked(menu, items, key):
    """`items` in the user's rating order (a stable sort: the catalogue's within a tier)."""
    return sorted(items, key=lambda x: rank(menu, key(x)))


ENVS = ('water', 'still', 'flow', 'marsh', 'warm', 'ground', 'town', 'forest', 'desert', 'cold',
        'cemetery', 'hills', 'indoor')
WEATHERS = ('clear', 'sun', 'cloud', 'rain', 'storm', 'fog', 'wind', 'snow')
WEATHER_FR = dict(clear='beau temps', sun='plein soleil', cloud='nuageux', rain='pluie', storm='orage',
                  fog='brume', wind='vent', snow='neige')
_A = ('any',)
CAT = {   # id: (env, weather, light, slot)
    '1': (('still', 'water'), ('clear', 'sun', 'wind'), _A, 'surface'),
    '2': (('water',), _A, _A, 'bottom'), '4': (('still', 'town'), _A, _A, 'bottom'),
    '8': (('water',), _A, _A, 'bottom'), '30': (('water',), _A, _A, 'bottom'),
    '3': (('still',), ('clear', 'sun'), _A, 'surface'), '3b': (('still', 'town'), ('clear', 'sun'), _A, 'surface'),
    '3c': (('still',), ('clear', 'sun'), _A, 'surface'),
    '5': (('water',), ('sun',), ('day',), 'surface'), '5b': (('water',), ('sun',), ('day',), 'surface'),
    '32': (('water',), ('sun',), ('day',), 'surface'),
    '7': (('flow', 'water'), ('wind', 'rain', 'storm', 'cloud'), _A, 'surface'),
    '11': (('still', 'water'), ('clear', 'sun', 'wind'), _A, 'surface'),
    '12': (('still', 'marsh'), _A, _A, 'surface'), '31': (('flow', 'water'), ('wind',), _A, 'surface'),
    '10': (('still',), ('cloud',), ('day',), 'surface'), '10b': (('still',), ('cloud', 'wind'), ('day',), 'surface'),
    '10c': (('still',), ('cloud',), ('day',), 'surface'), '10e': (('water',), ('cloud',), ('day',), 'surface'),
    '10f': (('still',), ('cloud',), ('night',), 'surface'),
    '15': (('water',), ('sun', 'clear'), ('day',), 'point'), '15b': (('water',), ('sun', 'clear'), ('day',), 'point'),
    '17': (('still',), ('clear',), ('night',), 'surface'), '18': (('water',), ('sun', 'clear'), ('day',), 'surface'),
    '19': (('water',), ('sun',), ('day',), 'point'), '19b': (('flow',), ('sun',), ('day',), 'surface'),
    '29': (('still',), ('clear', 'sun', 'cloud'), _A, 'surface'), '29b': (('still',), ('clear', 'sun', 'cloud'), _A, 'surface'),
    '9': (('still', 'water'), ('rain', 'clear', 'cloud'), _A, 'point'), '9b': (('still', 'water'), ('clear', 'cloud'), _A, 'point'),
    '9c': (('still', 'water'), ('clear', 'cloud', 'sun'), _A, 'point'),
    '23': (('still', 'marsh', 'warm'), _A, _A, 'point'),
    '24d': (('still', 'flow', 'water'), ('clear', 'sun', 'cloud'), _A, 'point'),
    '24e': (('still', 'water'), ('clear', 'sun'), ('day',), 'point'),
    '25': (('forest', 'water'), ('wind', 'clear', 'cloud'), _A, 'point'), '25b': (('forest', 'water'), ('wind', 'clear'), _A, 'point'),
    '26': (('flow',), _A, _A, 'surface'), '27': (('water',), ('rain',), _A, 'point'),
    '27b': (('water',), ('rain', 'cloud'), _A, 'point'),
    '28c': (('still', 'marsh'), ('clear', 'sun', 'cloud'), _A, 'point'), '28d': (('still', 'marsh'), ('clear', 'sun', 'cloud'), _A, 'point'),
    '33': (('warm', 'cold'), ('clear', 'cloud', 'snow', 'fog'), _A, 'point'), '34': (('desert', 'water'), ('sun',), ('day',), 'surface'),
    '35': (('water', 'marsh', 'cold'), ('fog',), _A, 'surface'), '36': (('warm',), _A, _A, 'point'),
    '37': (('warm',), _A, _A, 'point'),
    '54': (('still', 'marsh'), ('clear', 'sun'), ('day',), 'point'), '55': (('still', 'marsh'), ('clear', 'sun', 'cloud', 'rain'), _A, 'point'),
    '55b': (('still', 'marsh', 'water'), _A, _A, 'point'), '56': (('marsh',), _A, _A, 'point'),
    '56e': (('marsh', 'still'), ('clear', 'sun'), ('day',), 'point'), '57': (('water',), ('sun',), ('day',), 'surface'),
    '58': (('water',), _A, _A, 'point'), '33b': (('warm', 'cold'), ('clear', 'cloud', 'snow', 'fog'), _A, 'point'),
    '36b': (('warm',), _A, _A, 'point'),
    '59c': (('flow',), _A, _A, 'surface'), '59e': (('flow',), _A, _A, 'surface'),
    '38': (('ground', 'marsh', 'forest'), ('fog', 'cloud'), _A, 'ground'), '39': (('hills', 'cold'), ('fog', 'cloud'), _A, 'ground'),
    '40': (('cemetery', 'marsh'), ('fog',), ('night', 'dark', 'any'), 'ground'), '46': (('marsh', 'cemetery'), ('fog',), _A, 'ground'),
    '42': (('ground', 'indoor', 'desert'), ('sun',), ('day',), 'ground'), '43': (('desert',), ('sun',), ('day',), 'ground'),
    '44': (('desert',), ('sun',), ('day',), 'sky'), '45': (('desert',), ('wind',), _A, 'ground'),
    '47': (('hills', 'cold', 'desert', 'ground'), ('wind',), _A, 'ground'), '47b': (('hills', 'cold', 'desert', 'ground'), ('wind',), _A, 'ground'),
    '47c': (('hills', 'cold', 'desert', 'ground'), ('wind',), _A, 'ground'), '48': (('cold',), ('snow',), _A, 'sky'),
    '49': (('cold',), ('snow', 'clear'), _A, 'ground'), '52b': (('town',), _A, _A, 'wall'),
    '60': (('forest', 'marsh', 'ground'), ('clear', 'fog'), ('dark', 'night'), 'ground'),
    '60b': (('forest', 'marsh', 'ground'), ('clear',), ('dark', 'night'), 'ground'),
    '62': (('ground', 'hills', 'water', 'town'), ('clear', 'sun'), ('day',), 'sky'),
    '62b': (('ground', 'hills', 'water', 'town'), ('clear', 'sun'), ('day',), 'sky'),
    '63': (('ground', 'hills', 'town', 'desert'), ('cloud', 'sun'), ('day',), 'sky'),
    '66b': (('ground', 'town', 'hills', 'forest', 'water'), ('storm',), _A, 'sky'),
    '67': (('indoor',), ('sun',), ('day',), 'wall'), '69': (('indoor', 'town', 'cemetery'), _A, ('dark',), 'wall'),
    '70': (('town',), ('wind', 'clear', 'sun'), _A, 'wall'), '71': (('forest',), ('wind', 'cloud'), _A, 'ground'),
    '72': (('indoor', 'cemetery', 'town'), _A, ('dark', 'night'), 'wall'),
    '77': (('ground', 'town', 'hills', 'forest', 'water', 'marsh', 'desert', 'cold', 'cemetery'), ('rain',), _A, 'sky'),
    '65': (('water', 'still', 'marsh'), _A, _A, 'point'),
    '73': (('water', 'town'), ('clear', 'cloud', 'wind', 'rain'), _A, 'surface'),
    '68b': (('cemetery', 'town', 'ground', 'hills'), ('clear', 'cloud', 'fog', 'wind'), _A, 'wall'),
    '65b': (('desert', 'ground', 'hills'), ('sun', 'clear', 'wind'), _A, 'ground'),
}
SLOT_FR = dict(bottom='fond', surface='surface', point='points', ground='sol', sky='ciel', wall='murs et toits')
SCROLL_FR = dict(baked='cuit (rien à l\'image)', live='scroll OK', light='scroll dégradé', held='coupé au scroll')


def traits(m):
    import mapstudio as ms
    name = (ms.record(m).get('name') or '').lower()
    t = {k for k, words in TRAITS.items() if any(w in name for w in words)}
    if ms.decision(m, 'night'):
        t.add('night')
    return t


# What each effect suits (user 2026-12-12: "catégoriser les effets ... mais reste assez permissif
# pour ne pas ne plus voir certains effets"): a hint, never a filter. Every effect stays in the
# menus; one that does not suit the map is marked with why (advice), and the automatic proposals
# leave it out only when it contradicts the map (HARD): a sky under a roof, the moon by day, the
# sun by night, a current on a pond. Lily pads or a mirror on a river are only marked (a river
# has calm reaches). A watercourse is the water's rapid or falls animation, or its name.
SUITS = dict(
    sky=('10', '10b', '10c', '10e', '10f', '17', '18', '19', '19b', '27', '27b',
         '42', '45', '47', '47b', '47c', '48', '52b', '66b', '77'),
    day=('10', '10b', '10c', '10e', '18', '19', '19b', '42'),
    night=('17', '10f'),
    still=('28c', '28d', '29', '29b'),
    flow=('26',),
    trees=('25', '25b'),
    town=('52b',),
    falls=('59c', '59e'),
    drift=('58',),
    wide=('1', '2', '3', '3b', '3c', '4', '8', '11', '30'),
)
HARD = ('sky', 'day', 'night', 'flow', 'falls', 'drift', 'wide')
WHY = dict(sky='carte en intérieur, pas de ciel', day='combat de nuit', night='combat de jour',
           still='eau courante', flow='eau calme, sans courant', trees='pas de forêt reconnue',
           town='pas reconnue comme une ville', falls='pas de chute d\'eau sur la carte',
           drift='ni eau courante en forêt, ni eau au bord de la carte',
           wide='eau étroite : un fond ou un motif a besoin d\'une étendue')
# An indoor map, guessed from its name (a whole word); the Studio's `indoor` decision corrects it.
INDOOR = ('inside', 'hall of', 'office', 'underground', 'cellar', 'chapel', 'storage', 'colliery',
          'auditorium', 'granary', 'room', 'pub', 'house', 'shed')
FLOW = ('river', 'falls', 'sluice', 'canal', 'stream')


def _words(name, words):
    return any(re.search(r'\b%s\b' % re.escape(w), (name or '').lower()) for w in words)


def indoor_guess(name):
    return _words(name, INDOOR)


def conditions(m):
    """The map's side of SUITS: {condition: holds}."""
    import mapstudio as ms
    t, water = traits(m), ms.decision(m, 'water')
    flow = water in ('rapid', 'falls') or _words(ms.record(m).get('name'), FLOW)
    return dict(sky=not ms.decision(m, 'indoor'), day='night' not in t, night='night' in t,
                still=not flow, flow=flow,
                trees='forest' in t, town='town' in t, falls=has_falls(m),
                drift=('forest' in t and flow) or edge_water(m), wide=wide_water(m))


def wide_water(m):
    """Water wide enough for a bottom or a pattern (SUITS wide): at least four water tiles whose
    four neighbours are all water, a sixth of the water at least. Canals one or two tiles across
    have none (Gariland 0 of 38; user 2026-12-15: scales, pebbles and dithered depth looked bad
    there)."""
    import mapstudio as ms
    g = ms.geometry(m)
    wet = heights(m)[1].reshape(g['nz'], g['nx'])
    nz, nx = wet.shape
    inner = sum(1 for z in range(1, nz - 1) for x in range(1, nx - 1)
                if wet[z, x] and wet[z - 1, x] and wet[z + 1, x] and wet[z, x - 1] and wet[z, x + 1])
    return inner >= 4 and inner * 6 >= int(wet.sum())


def edge_water(m):
    """Water on a tile of the map's border: a drifting branch (58) comes in from off the map
    and goes out (user 2026-12-15: "forêt avec une eau qui descend ou des cases d'eau qui sont
    collées au bord de la map")."""
    import mapstudio as ms
    g = ms.geometry(m)
    nx, nz = g['nx'], g['nz']
    wet = heights(m)[1]
    return any(wet[c] for c in range(nx * nz) if c % nx in (0, nx - 1) or c // nx in (0, nz - 1))


def has_falls(m):
    """A waterfall tile on the map (the terrain's 0x2D faces, the falls 59c/59e animate)."""
    import look
    return bool(len(look.falls_tiles(m)))


def advice(m):
    """{menu: {id: why}}: the effects that do not suit map m, and why (still selectable)."""
    c = conditions(m)
    out = dict(fx_water={}, fx_weather={})
    for menu, d in out.items():
        for i in BY_ID[menu]:
            why = [WHY[k] for k, ids in SUITS.items() if i in ids and not c[k]]
            if why:
                d[i] = ' ; '.join(why)
    return out


# Effects a map's places would call for but its look does not have (the user's review):
# left out of its proposals and of its battle-start draw, as a HARD contradiction is.
MAP_OFF = {22: ('70',)}                  # Gariland: no banners on its roofs (user 2026-12-15)
# Effects left out of every map's draw and proposals: 15, the fast sparkle (user 2026-12-16:
# "vire les étincelles", the fluidity check's combo then under its anchor; 15b, the slow one,
# stays), 52b, the chimney smoke (user 2026-12-16: "rétrograde ... en nul, ne le prend plus
# dans tes pools d'effets"; rated useless), and with it every effect rated useless (user
# 2026-12-16: the ratings weigh in the draw, a useless one stays out of it). Still selectable
# by hand.
DRAW_OFF = ('15',) + tuple(i for menu in ('fx_water', 'fx_weather') for i in RATED[menu][RANKS.index('inutile')])


def unsuited(m, both=False):
    """The effect ids the automatic proposals leave out on map m: a HARD contradiction,
    MAP_OFF or DRAW_OFF. `both`: day and night are drawn at battle start (fxpick, the moment),
    so neither contradicts the map."""
    c = conditions(m)
    return ({i for k in HARD if not c[k] and not (both and k in ('day', 'night')) for i in SUITS[k]}
            | set(MAP_OFF.get(m, ())) | set(DRAW_OFF))


def excluded(m):
    """{menu: {id: why}}: the effects map m leaves out of its battle-start draw and of its
    proposals (unsuited, the moment drawn: a day or night effect is not one), and why -- marked
    as such in the Studio's selector (user 2026-12-16: "marque les bien par carte", Gariland's
    scales and pebbles). Still selectable by hand."""
    c, off = conditions(m), set(MAP_OFF.get(m, ()))
    out = dict(fx_water={}, fx_weather={})
    for menu, d in out.items():
        for i in BY_ID[menu]:
            why = [WHY[k] for k in HARD if k not in ('day', 'night') and not c[k] and i in SUITS[k]]
            if i in off:
                why.append('écarté à la revue de cette carte')
            if i in DRAW_OFF:
                why.append('retiré du tirage (toutes les cartes)')
            if why:
                d[i] = ' ; '.join(why)
    return out


def _fit(m, water, weather, animated):
    """Take the effects in order (water first), each one only if the set still costs no
    more than LIMIT: what was asked first is kept first. Returns (water, weather, cost, dropped)."""
    keep_w, keep_t, dropped = [], [], []
    for menu, x in [('fx_water', i) for i in water] + [('fx_weather', x) for x in weather]:
        w2, t2 = (keep_w + [x], keep_t) if menu == 'fx_water' else (keep_w, keep_t + [x])
        if cost(m, w2, t2, animated)['total'] <= LIMIT:
            keep_w, keep_t = w2, t2
        else:
            dropped.append(BY_ID[menu][x if menu == 'fx_water' else x['id']]['name'].lower())
    return keep_w, keep_t, cost(m, keep_w, keep_t, animated), dropped


def _where(weather):
    return ', '.join('%s (%s)' % (BY_ID['fx_weather'][x['id']]['name'].lower(),
                                  '%d case%s' % (len(x['tiles']), 's' if len(x['tiles']) > 1 else '')
                                  if 'tiles' in x else 'toute la carte' if x['id'] in WHOLE else ZONE_FR[x['zone']])
                     for x in weather)


def auto(m, n=5, weather=None, seed=None, scroll=None):
    """n sets of effects for map m (user 2026-12-11: "fais-en 5"), each costing at most LIMIT
    a frame: the ti-cycles measures scaled to the map's water and zones on screen. From the
    plainest to the richest, the weather effects placed where they belong (mist in the
    hollows or on the heights, smoke on the roofs) instead of everywhere, the water in the
    duos and trios of WATER_SETS (leaves first in a wood). Candidates are tried in order; a
    set that the budget trims to one already kept, or to nothing, is skipped, and so is a
    water set the budget would split."""
    import mapstudio as ms
    if weather or seed is not None or scroll:
        return draw(m, n, weather, seed or 0, scroll)   # the random draws, with their options
    anim = ms.decision(m, 'water') in ('still', 'rapid', 'falls')
    wet = anim and screen(m)['water'] > 0
    t = traits(m)
    roofs = chimneys(m) if 'town' in t else []
    sky = ['17'] if 'night' in t else ['15b']
    smoke = bool(roofs) and '52b' not in DRAW_OFF
    place = ([dict(id='52b', tiles=roofs)] if smoke else []) + (
        [dict(id='40', zone='low'), dict(id='47', zone='high')] if 'cemetery' in t else
        [dict(id='44', zone='all'), dict(id='47', zone='high')] if 'desert' in t else
        [dict(id='49', zone='high'), dict(id='48', zone='all')] if 'cold' in t else
        [dict(id='39', zone='high'), dict(id='47', zone='high')] if 'hills' in t else
        [] if roofs else [dict(id='38', zone='low'), dict(id='47', zone='high')])
    W = lambda ids: ids if wet else []
    cheap = min(place, key=lambda x: cost(m, [], [x], anim)['total']) if place else None
    if smoke:
        cheap = dict(id='52b', tiles=roofs[:1])
    env = map_envs(m)
    fits = {x['name'] for x in combos() if set(x['env']) & env}
    sets = [x for x in WATER_SETS if x[0] in fits]       # the duos of its kind of water first
    sets = sorted(sets, key=lambda x: (x[0] != 'Sous-bois' if 'forest' in t else 0, -len(set(CAT[x[1][-1]][0]) & env)))
    duo = [(name, ids, [], note, True) for name, ids, note in sets]
    cands = [
        ('Sobre', W(sky), [cheap] if cheap and not wet else [], 'le moins cher qui se voit', False),
        duo[0],
        ('Ambiance du lieu', W(sky), place[:1], 'l\'effet du lieu, placé où il a un sens', False),
        ('Eau + ambiance', ['2', '24d'], place[:1], 'galets et poissons, et le lieu', True),
    ] + duo[1:] + [
        ('Riche', ['2', '24d', '15b'], place, 'tout ce qui tient, dans l\'ordre', True),
        # the second wave (user 2026-12-12: the whole new panel in the proposals)
        ('Ciel de beau temps', [], [dict(id='62b', zone='all'), dict(id='63', zone='all')], 'oiseaux, leur ombre, une ombre de nuage', False),
        ('Feuilles mortes', [], [dict(id='71', zone='all')], 'feuilles qui tombent et se posent', False),
        ('Étendards', [], [dict(id='70', tiles=chimneys(m, 2))] if roofs else [], 'étendards au vent sur les hauts', False),
        ('Pluie droite', W(['27b']), [dict(id='77', zone='all')], 'la pluie droite du scénario', False),
        ('Orage', [], [dict(id='66b', zone='all')], 'la pluie en biais et un éclair toutes les 30 s', False),
        ('Courant', ['26'], [], 'l\'eau qui file (rivières)', True),
        ('Hauteurs', [], [dict(id='47', zone='high'), dict(id='49', zone='high')], 'vent et givre sur les sommets seuls', False),
        ('Brume des creux', [], [dict(id='38', zone='low')], 'une brume basse, les creux seulement', False),
        ('Brume des hauteurs', [], [dict(id='39', zone='high')], 'des nuages accrochés aux sommets', False),
        ('Neige fine', [], [dict(id='48', zone='all')], 'des flocons sur toute la carte', False),
    ]
    out, seen, bad = [], set(), unsuited(m)
    for name, ask, weather, note, whole in cands:
        if whole and (not wet or bad & set(ask)):
            continue                                   # a set about the water, on a map without, or one that does not suit it
        ask, weather = [i for i in ask if i not in bad], [x for x in weather if x['id'] not in bad]
        water, weather, c, dropped = _fit(m, valid('fx_water', ask), valid('fx_weather', weather), anim)
        sig = json.dumps([water, weather])
        if (not water and not weather) or sig in seen or (whole and len(water) < len(set(ask))):
            continue
        seen.add(sig)
        what = ', '.join([BY_ID['fx_water'][i]['name'].lower() for i in water] + ([_where(weather)] if weather else []))
        out.append(dict(name=name, water=water, weather=weather, cycles=c['total'],
                        note='%s : %s ; ~%dk cycles par image (budget %dk)%s' % (
                            note, what, round(c['total'] / 1000), round(LIMIT / 1000),
                            ' ; sans %s, qui ne tien%s pas' % (', '.join(dropped), 'nent' if len(dropped) > 1 else 't') if dropped else '')))
        if len(out) == n:
            break
    return out


# ---------------------------------------------------------------- pools and draws
def map_envs(m):
    """Map m's places, CAT's env words: 'ground' always, its traits, 'indoor' without a sky,
    and its water's kind when it has animated water on screen."""
    import mapstudio as ms
    t, c = traits(m), conditions(m)
    env = {'ground'} | (t & {'town', 'forest', 'desert', 'cold', 'cemetery', 'hills'})
    if not c['sky']:
        env.add('indoor')
    if ms.decision(m, 'water') in ('still', 'rapid', 'falls') and screen(m)['water'] > 0:
        env |= {'water', 'flow' if c['flow'] else 'still'} | (t & {'marsh', 'warm'})
    return env


def _light_ok(light, night):
    """An effect's light words against the battle's (one ripped version: a night battle is
    the only dark one, user 2026-12-12)."""
    return 'any' in light or (('night' in light or 'dark' in light) if night else 'day' in light)


SCROLLS = {None: ('baked', 'live', 'light', 'held'), 'ok': ('baked', 'live'), 'degraded': ('baked', 'live', 'light')}


def pool(m, weather=None, scroll=None, light=None):
    """{menu: [ids]}: the effects that suit map m (its places, its light, no HARD
    contradiction) under `weather` (None: any) and drawn at least at `scroll` ('ok': whole
    while the camera moves, 'degraded': whole or lightened, never frozen). `light` None the
    map's own (a night battle or a day one), 'day' / 'night' one moment, 'both' the two (the
    battle-start draw picks the moment: fxpick)."""
    env, bad = map_envs(m), unsuited(m, light is not None)
    night = 'night' in traits(m) if light is None else light == 'night'
    return {menu: [i for i, e in d.items() if i not in bad and set(CAT[i][0]) & env
                   and (weather is None or 'any' in CAT[i][1] or weather in CAT[i][1])
                   and (light == 'both' or _light_ok(CAT[i][2], night)) and scroll_level(e, menu) in SCROLLS[scroll]]
            for menu, d in BY_ID.items()}


def weathers(m, scroll=None, light=None):
    """The weathers map m has an effect of its own for (not only 'any' ones)."""
    return [w for w in WEATHERS if not (light == 'night' and w == 'sun')
            and any(w in CAT[i][1] for ids in pool(m, w, scroll, light).values() for i in ids)]


ZONE_OF = {'38': 'low', '40': 'low', '46': 'low', '39': 'high', '47': 'high', '47b': 'high', '47c': 'high', '49': 'high'}


def spot_tiles(m, i):
    """The cells a spot effect is put on by default on map m: one window, perch or quay (67, 72,
    73), three roofs (smoke, crows), else two -- what its price counts (user 2026-12-14: the
    console multiplied 73 and 67 by every roof, 196k and 149k for one cell)."""
    if i == '68b':
        return perches(m, 3)
    return chimneys(m, 1 if i in ('67', '72', '73') else 3 if i == '52b' else 2)


def _placed(m, i):
    """A weather effect where it belongs: its zone, or tile cells for a spot one."""
    if BY_ID['fx_weather'][i]['kind'] == 'spot':
        tiles = spot_tiles(m, i)
        return dict(id=i, tiles=tiles) if tiles else None
    return dict(id=i, zone=ZONE_OF.get(i, 'all'))


MOMENTS = (None, 'day', 'night')        # the Settings' Moment option: auto, day, night (fxpick)
MOMENT_FR = dict(day='jour', night='nuit')


def draw(m, n=5, weather=None, seed=0, scroll=None, moment=None):
    """n sets drawn for map m as the CALCULATOR draws them at battle entry (user 2026-12-13:
    fxpick.pick, the same generator and rules as surface_pick.inc): `weather` one of
    WEATHERS, 'random' (one the map has effects for, by the seed) or None (the draw picks
    one); `seed` the page: set k of page s is design 2 + s * n + k, so page 0 shows the
    Settings' fixed designs 1-5 exactly as the TI draws them on this map; `scroll` 'ok' /
    'degraded' the Settings' Scroll option; `moment` None (auto: one battle in four by night),
    'day' or 'night' the Settings' Moment option. A set that does not show the weather asked,
    an empty one or one already shown is skipped."""
    import mapstudio as ms
    import random
    import fxpick as P
    if weather == 'random':
        ws = weathers(m, scroll, moment or 'both')
        weather = random.Random(int(seed) * 7919 + int(m)).choice(ws) if ws else None
    anim = ms.decision(m, 'water') in ('still', 'rapid', 'falls')
    entries, tab, bad, cat = P.pool(m), P.table(), set(P.forbidden()), P.catalogue()
    own = {cat.index(i) for i in P.OWN_RAIN}
    wopt = WEATHERS.index(weather) + 1 if weather else 0
    sopt = {None: 0, 'ok': 1, 'degraded': 2}[scroll]
    mopt, nmap = MOMENTS.index(moment), P.night_map(m)
    out, seen = [], set()
    for k in range(n * 4):
        d = 2 + int(seed) * n + k
        w, picks, rain, night = P.pick(entries, tab, bad, wopt, sopt, P.seed_of(d, m), 0, own, None, mopt, nmap,
                                       cores=cores(m))
        water = [e['id'] for e in picks if e['place'] is None]
        placed = [e['place'] for e in picks if e['place'] is not None]
        sig = json.dumps([water, placed])
        if not picks or sig in seen:
            continue
        if weather and not any(weather in CAT[i][1] for i in water + [x['id'] for x in placed]):
            continue                                   # the weather asked shows in the set itself
        c = cost(m, water, placed, anim)
        if c['total'] > LIMIT:                         # (the TI's own budget is in whole k a frame)
            continue
        seen.add(sig)
        sc = combo_scroll(water, [x['id'] for x in placed])
        wk = WEATHERS[w] if w is not None else None
        what = ', '.join([BY_ID['fx_water'][i]['name'].lower() for i in water] + ([_where(placed)] if placed else []))
        name = 'Design fixe %d (TI)' % (d - 1) if d <= 7 else 'Tirage %d' % (d - 1)
        out.append(dict(name=name[:40], water=water, weather=placed, cycles=c['total'], scroll=sc, weather_kind=wk,
                        rain=rain, night=night,
                        note='%s%s%s%s ; %s ; ~%dk cycles par image (budget %dk)' % (
                            'nuit, ' if night else '', WEATHER_FR[wk] + ' : ' if wk else '', what,
                            ' + pluie' if rain else '', SCROLL_FR[sc],
                            round(c['total'] / 1000), round(LIMIT / 1000))))
        if len(out) == n:
            break
    return out


def redraw(m, what='design', scroll=None, weather=None, moment=None):
    """The Studio's random proposals (web and 3DS buttons): 'weather' changes the weather to
    the next one the map has effects for, 'design' draws other sets under the same weather;
    `scroll` None, 'ok' or 'degraded' (the scroll-only option); `weather` forces one;
    `moment` None (auto), 'day' or 'night'. The state (weather, seed, scroll, moment) is kept
    in the record's fx_draw; the sets are proposed."""
    import mapstudio as ms
    st = dict(ms.record(m).get('fx_draw') or {})
    seed, cur = int(st.get('seed', 0)) + 1, st.get('weather')
    ws = weathers(m, scroll, moment or 'both')
    if weather:
        cur = weather
    elif what == 'weather' or cur not in ws:
        cur = ws[(ws.index(cur) + 1) % len(ws)] if cur in ws else ws[0] if ws else None
    sets = draw(m, 5, cur, seed, scroll, moment)
    with ms._lock:
        rec = ms.record(m)
        rec['fx_draw'] = dict(weather=cur, seed=seed, scroll=scroll, moment=moment)
        ms.save(rec)
    propose(m, sets, 'auto')
    return dict(weather=cur, weather_fr=WEATHER_FR.get(cur, 'tout temps'), seed=seed, scroll=scroll, moment=moment,
                sets=sets)


def propose(m, sets, author='claude'):
    """Sets of effects proposed side by side for the user to pick (the Studio's second
    proposals menu, user 2026-12-11): [{name, water, weather, note}] kept in the record's
    `fx_proposals`, each priced on the map. A set over LIMIT is refused: what Claude
    proposes must fit the measured budget. An empty list clears them."""
    import mapstudio as ms
    g = ms.geometry(m)
    anim = ms.decision(m, 'water') in ('still', 'rapid', 'falls')
    out = []
    for x in sets[:5]:
        water = valid('fx_water', x.get('water', []))
        weather = valid('fx_weather', x.get('weather', []), g['nx'], g['nz'])
        c = cost(m, water, weather, anim)
        if c['total'] > LIMIT:
            raise ValueError('effects %r: ~%dk cycles a frame, over the %dk a proposal may cost'
                             % (x.get('name'), round(c['total'] / 1000), round(LIMIT / 1000)))
        out.append(dict(name=str(x.get('name', ''))[:40], water=water, weather=weather, cycles=c['total'],
                        note=str(x.get('note', ''))[:200], author=author))
    with ms._lock:
        rec = ms.record(m)
        rec['fx_proposals'] = out
        ms.save(rec)
    ms.event('effects', map=m, author=author, names=[x['name'] for x in out])
    if out and author == 'claude':           # the auto button does not answer a request to Claude
        ms.ask_done(m, 'effects', author=author)
    return out


def pick(m, i, author='user'):
    """Proposal i taken whole: both menus decided (the user's, so approved)."""
    import mapstudio as ms
    x = ms.record(m)['fx_proposals'][int(i)]
    note = 'proposition « %s »' % x['name']
    ms.decide(m, 'fx_water', x['water'], author, note=note)
    ms.decide(m, 'fx_weather', x['weather'], author, note=note)
    return x


def prices(m):
    """Each effect's cost on map m, for the menus: water ids -> cycles; weather ids ->
    {zone: cycles} or, for chimneys, the cost of one; plus the chimneys a town would get."""
    import mapstudio as ms
    anim = ms.decision(m, 'water') in ('still', 'rapid', 'falls')
    out = dict(fx_water={}, fx_weather={})
    for e in BY_ID['fx_water'].values():
        out['fx_water'][e['id']] = cost(m, [e['id']], [], True)['total']
    for e in BY_ID['fx_weather'].values():
        if e['kind'] == 'spot':
            out['fx_weather'][e['id']] = dict(spot=e['cycles'])
        else:
            out['fx_weather'][e['id']] = {z: cost(m, [], [dict(id=e['id'], zone=z)])['total'] for z in ZONES}
    # glints: the map's own white glints show (still or rapid water) until a water layer, a
    # bottom or a surface, replaces them (fft.c; the Studio's « Reflets de base », tds.BASE_FX)
    return dict(prices=out, screen=screen(m), animated=anim, chimneys=chimneys(m),
                glints=ms.decision(m, 'water') in ('still', 'rapid'),
                town='town' in traits(m), advice=advice(m), excluded=excluded(m), conditions=conditions(m), limit=LIMIT, peak_free=PEAK_FREE, mean_free=MEAN_FREE,
                coherent=sorted({i for ids in pool(m).values() for i in ids}))   # listed first (tds.fx_text: the same)


def describe(m):
    """The catalogue's lines for the CLI: id, menu, name, cost on map m."""
    s = screen(m) if m is not None else None
    out = []
    for key, lst in MENUS.items():
        out.append('%s :' % MENU_FR[key])
        for e in (dict(zip(FIELDS, i)) for i in lst):
            if s is None or e['kind'] == 'fixed':
                c = e['cycles']
            elif e['kind'] == 'spot':
                c = e['cycles']
            else:
                c = e['cycles'] * s['water' if key == 'fx_water' else 'ground'] / REF['water' if key == 'fx_water' else 'ground']
            out.append('  %-4s %-34s %6dk %s%s' % (e['id'], e['name'], round(c / 1000),
                                                   {'area': 'surface', 'fixed': 'fixe', 'spot': 'par cheminée'}[e['kind']],
                                                   '' if e['measured'] else ' (estimé)'))
    return out
