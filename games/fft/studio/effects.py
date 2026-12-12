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

import numpy as np

# the measured battle (campaign/COMBAT_FX.md): mean frame 199k, ordinary peak 263k of 360k
PEAK_FREE = 96_600          # free at the peak: above it, frames drop while units act
MEAN_FREE = 160_000         # free on average: above it, the whole battle slows down

# the bench's reference screens, measured by `screen()` (pixels in the worst window)
REF = dict(water=2883, ground=15118)    # Lenalia 77 view 2; Zeklaus 76 view 0

# the TI's cycles a frame on Gariland (map 22, 38 water tiles in view), each effect alone
TI_K = {'1': 53, '3': 173, '3b': 173, '3c': 173, '5': 59, '5b': 58, '7': 61, '11': 53, '12': 224, '31': 113, '32': 58, '10': 80, '10b': 133, '10c': 80, '10e': 67, '10f': 215, '15': 31, '15b': 24, '17': 156, '18': 72, '19': 36, '19b': 86, '29': 30, '29b': 21, '9': 55, '9b': 53, '9c': 29, '23': 75, '24d': 23, '24e': 23, '25': 57, '25b': 57, '26': 83, '27': 131, '27b': 63, '28c': 45, '28d': 45, '33': 189, '34': 216, '35': 92, '36': 238, '37': 116, '38': 112, '39': 112, '40': 112, '46': 241, '42': 225, '43': 92, '44': 59, '45': 130, '47': 161, '47b': 76, '47c': 50, '48': 68, '49': 40, '52b': 37}

# (id, family, name, cycles a frame, kind, measured, what it draws, GIF under x/studio-review)
WATER = [
    ('1', 'Surface et fond', 'Écailles vivantes', 92611, 'area', True, 'motif d\'écailles qui ondule', 'water10/lenalia-v2/01-ecailles-vivantes.gif'),
    ('2', 'Surface et fond', 'Galets au fond', 0, 'area', True, 'cuit dans la vue : rien à l\'image', 'water10/lenalia-v2/02-galets-au-fond.gif'),
    ('3', 'Surface et fond', 'Galets + réfraction', 304306, 'area', True, 'lignes décalées d\'un pixel', 'water10/lenalia-v2/03-galets-et-refraction.gif'),
    ('3b', 'Surface et fond', 'Dalles + réfraction', 304306, 'area', False, 'lignes décalées d\'un pixel', 'water10/lenalia-v2/03b-dalles-et-refraction.gif'),
    ('3c', 'Surface et fond', 'Sable ridé + réfraction (réserve)', 304306, 'area', False, 'lignes décalées ; pas d\'eau sableuse dans FFT', 'water10/lenalia-v2/03c-sable-ride-et-refraction.gif'),
    ('4', 'Surface et fond', 'Dalles englouties', 0, 'area', True, 'cuit dans la vue', 'water10/lenalia-v3/04-dalles-englouties.gif'),
    ('5', 'Surface et fond', 'Caustiques', 103204, 'area', True, 'tuile qui glisse', 'water10/lenalia-v2/05-caustiques.gif'),
    ('5b', 'Surface et fond', 'Caustiques fines', 101975, 'area', True, 'tuile qui glisse', 'water10/lenalia-v2/05b-caustiques-fines.gif'),
    ('7', 'Surface et fond', 'Écume des berges', 107070, 'area', True, 'tuile sur le bord', 'water10/lenalia-v2/07-ecume-des-berges.gif'),
    ('8', 'Surface et fond', 'Profondeur tramée', 0, 'area', True, 'cuit dans la vue', 'water10/lenalia-v2/08-profondeur-tramee.gif'),
    ('11', 'Surface et fond', 'Écailles + galets', 92985, 'area', False, 'écailles sur galets cuits', 'water10/lenalia-v2/11-ecailles-et-galets.gif'),
    ('12', 'Surface et fond', 'Herbes ondulantes', 393974, 'area', True, 'points', 'water10/lenalia-v2/12-herbes-ondulantes.gif'),
    ('30', 'Surface et fond', 'Profondeur + galets', 0, 'area', True, 'cuit dans la vue', 'water10/lenalia-v2/30-profondeur-et-galets.gif'),
    ('31', 'Surface et fond', 'Écailles + écume', 197859, 'area', True, 'motif + tuile', 'water10/lenalia-v2/31-ecailles-et-ecume.gif'),
    ('32', 'Surface et fond', 'Galets + caustiques', 102006, 'area', True, 'tuile qui glisse', 'water10/lenalia-v2/32-galets-et-caustiques.gif'),
    ('10', 'Lumière et ciel', 'Reflet de nuages', 139952, 'area', True, 'tuile à deux niveaux', 'water10/lenalia-v2/10-reflet-de-nuages.gif'),
    ('10b', 'Lumière et ciel', 'Nuages sur écailles', 232635, 'area', False, 'tuile à deux niveaux', 'water10/lenalia-v2/10b-nuages-sur-ecailles.gif'),
    ('10c', 'Lumière et ciel', 'Nuages sur galets', 139998, 'area', False, 'tuile à deux niveaux', 'water10/lenalia-v2/10c-nuages-sur-galets.gif'),
    ('10e', 'Lumière et ciel', 'Ombres de nuages', 116985, 'area', False, 'tuile à deux niveaux', 'water10/lenalia-v2/10e-ombres-de-nuages.gif'),
    ('10f', 'Lumière et ciel', 'Nuages de nuit', 377117, 'area', False, 'tuile à deux niveaux', 'water10/lenalia-v2/10f-nuages-de-nuit.gif'),
    ('15', 'Lumière et ciel', 'Scintillement rare', 30501, 'fixed', True, 'points', 'water10/lenalia-v3/15-scintillement.gif'),
    ('15b', 'Lumière et ciel', 'Scintillement rare et lent', 23168, 'fixed', False, 'points', 'water10/lenalia-v3/15b-scintillement-lent.gif'),
    ('17', 'Lumière et ciel', 'Lune et étoiles', 273254, 'area', True, 'colonnes + points', 'water10/lenalia-v2/17-lune-et-etoiles.gif'),
    ('18', 'Lumière et ciel', 'Soleil couchant', 125752, 'area', True, 'lignes décalées + points', 'water10/lenalia-v2/18-soleil-couchant.gif'),
    ('19', 'Lumière et ciel', 'Éclats en étoile', 35008, 'fixed', True, 'trois croix', 'water10/lenalia-v2/19-eclats-en-etoile.gif'),
    ('19b', 'Lumière et ciel', 'Éclats sur eau qui glisse', 150881, 'area', False, 'croix + écailles', 'water10/lenalia-v3/19b-eclats-sur-eau-qui-glisse.gif'),
    ('29', 'Lumière et ciel', 'Miroir de la rive', 52756, 'area', True, 'lignes décalées', 'water10/lenalia-v2/29-miroir-de-la-rive.gif'),
    ('29b', 'Lumière et ciel', 'Miroir discret', 35787, 'area', False, 'lignes décalées', 'water10/lenalia-v3/29b-miroir-discret.gif'),
    ('9', 'Vie et météo', 'Ronds dans l\'eau', 54680, 'fixed', True, 'points', 'water10/lenalia-v2/09-ronds-dans-leau.gif'),
    ('9b', 'Vie et météo', 'Ronds lents', 52870, 'fixed', False, 'points', 'water10/lenalia-v3/09b-ronds-lents.gif'),
    ('9c', 'Vie et météo', 'Ronds lents et rares', 28010, 'fixed', False, 'moitié moins de points', 'water10/lenalia-v3/09c-ronds-lents-et-rares.gif'),
    ('23', 'Vie et météo', 'Bulles', 74813, 'fixed', True, 'points', 'water10/lenalia-v2/23-bulles.gif'),
    ('24d', 'Vie et météo', 'Poissons qui errent', 22950, 'fixed', True, 'points', 'water10/lenalia-v4/24d-poissons-qui-errent.gif'),
    ('24e', 'Vie et météo', 'Poissons, eau claire', 22950, 'fixed', False, 'points', 'water10/lenalia-v4/24e-poissons-qui-errent,-eau-claire.gif'),
    ('25', 'Vie et météo', 'Feuilles qui dérivent', 56909, 'fixed', True, 'points', 'water10/lenalia-v2/25-feuilles-qui-derivent.gif'),
    ('25b', 'Vie et météo', 'Feuilles, eau claire', 56909, 'fixed', False, 'points', 'water10/lenalia-v3/25b-feuilles,-eau-claire.gif'),
    ('26', 'Vie et météo', 'Courant (rivières)', 145187, 'area', True, 'tuile à deux niveaux', 'water10/lenalia-v2/26-courant.gif'),
    ('27', 'Vie et météo', 'Pluie fine', 130536, 'fixed', True, 'vingt gouttes', 'water10/lenalia-v2/27-pluie-fine.gif'),
    ('27b', 'Vie et météo', 'Pluie rare et lente', 62327, 'fixed', False, 'dix gouttes', 'water10/lenalia-v3/27b-pluie-rare-et-lente.gif'),
    ('28c', 'Vie et météo', 'Nénuphars ×4, eau claire', 44650, 'fixed', False, 'points', 'water10/lenalia-v4/28c-nenuphars,-eau-claire,-moins.gif'),
    ('28d', 'Vie et météo', 'Nénuphars ×4', 44650, 'fixed', False, 'points', 'water10/lenalia-v4/28d-nenuphars,-moins.gif'),
    ('33', 'Chaleur', 'Vapeur', 188053, 'fixed', True, 'points éclaircis', 'water10/lenalia-v4/33-vapeur.gif'),
    ('34', 'Chaleur', 'Mirage de chaleur', 379078, 'area', True, 'lignes décalées', 'water10/lenalia-v4/34-mirage-de-chaleur.gif'),
    ('35', 'Chaleur', 'Nappe de brume', 161044, 'area', True, 'voile tramé', 'water10/lenalia-v4/35-nappe-de-brume.gif'),
    ('36', 'Chaleur', 'Source chaude', 237903, 'fixed', True, 'points éclaircis', 'water10/lenalia-v4/36-source-chaude.gif'),
    ('37', 'Chaleur', 'Bouffées de fumée', 115096, 'fixed', True, 'sept disques voilés', 'water10/lenalia-v4/37-bouffees-de-fumee.gif'),
]
# the Weather menu: the terrain effects (user 2026-12-11: "mets ça dans les effets météo"),
# each placed in a zone of the map rather than everywhere ("ne pas généraliser les effets
# terrain partout"): the low third, the high third, all the ground, or tiles (chimneys)
WEATHER = [
    ('38', 'Brume', 'Brume des creux', 111670, 'area', True, 'voile tramé', 'terrain/38-brume-des-creux.gif'),
    ('39', 'Brume', 'Brume des hauteurs', 111662, 'area', False, 'voile tramé', 'terrain/39-brume-des-hauteurs.gif'),
    ('40', 'Brume', 'Brume de cimetière', 111650, 'area', False, 'voile tramé épais', 'terrain/40-brume-de-cimetiere.gif'),
    ('46', 'Brume', 'Brume stagnante', 240109, 'fixed', True, 'six nappes', 'terrain/46-brume-stagnante.gif'),
    ('42', 'Lumière et chaleur', 'Poussière dorée', 225047, 'area', False, 'rafale toutes les 30 s à 1 min : rais de lumière + quarante points', 'terrain/42-poussiere-doree.gif'),
    ('43', 'Lumière et chaleur', 'Mirage doux', 91855, 'area', True, 'lignes décalées, une sur trois', 'terrain/43-mirage-doux.gif'),
    ('44', 'Lumière et chaleur', 'Mirage au loin', 58618, 'area', False, 'mirage doux sur le fond seul', 'terrain/44-mirage-au-loin.gif'),
    ('45', 'Lumière et chaleur', 'Vent de sable', 129743, 'area', True, 'rafale toutes les 1 à 3 min : éclaircir en bandes', 'terrain/45-vent-de-sable.gif'),
    ('47', 'Vent et froid', 'Liserés de vent', 160632, 'fixed', True, 'cinq traînées', 'terrain/47-liseres-de-vent.gif'),
    # user 2026-12-11: "une variante avec 2 fois moins de traînées et une autre ... trait simple"
    ('47b', 'Vent et froid', 'Liserés de vent, moitié', 75919, 'fixed', True, 'trois traînées doublées', 'terrain/47b-liseres-de-vent-moitie.gif'),
    ('47c', 'Vent et froid', 'Liserés de vent, trait simple', 49569, 'fixed', True, 'trois traînées, un seul trait', 'terrain/47c-liseres-de-vent-trait-simple.gif'),
    ('48', 'Vent et froid', 'Neige fine', 67214, 'fixed', True, 'quarante-cinq flocons', 'terrain/48-neige-fine.gif'),
    ('49', 'Vent et froid', 'Givre', 39465, 'fixed', True, 'six croix', 'terrain/49-givre.gif'),
    ('52b', 'Villes', 'Fumée fine et lente', 12011, 'spot', True, 'trois bouffées en damier clair, rien en plein (user 2026-12-11 ; coût par cheminée)', 'terrain/52b-fumee-fine-et-lente.gif'),
    # user 2026-12-11: 52 (big smoke), 53 and 53b (lit windows) removed: "garde que 52b"
]
# user 2026-12-11: 41 (morning light) removed; 42 and 45 are too busy to stay on: a gust that
# passes now and then (42 "une fois toutes les 30s / 1 min", 45 "une fois par min ou 3 min").
# A gust costs its full price while it blows (the peak), and its share of the time on average.
RARE = {'42': (30, 60, 4), '45': (60, 180, 5)}   # id: (every s at most often, at least often, lasts s)
ZONES = ('all', 'low', 'high')         # a 'spot' effect takes tiles instead
WHOLE = ('44', '48')             # effects that are not placed: the far rows, snow
ZONE_FIXED = ('46',)             # placed, yet drawn through its zone's plane (fx_stagnant)
ZONE_FR = dict(all='tout le sol', low='parties basses', high='hauteurs')
FIELDS = ('id', 'family', 'name', 'cycles', 'kind', 'measured', 'what', 'gif')
MENUS = dict(fx_water=WATER, fx_weather=WEATHER)
BY_ID = {k: {i[0]: dict(zip(FIELDS, i)) for i in lst} for k, lst in MENUS.items()}
MENU_FR = dict(fx_water='Eau', fx_weather='Météo')
LIMIT = round(PEAK_FREE * 0.8)  # what a proposal may cost: the peak's margin less 20 % for the estimate
# A surface effect needs the map's masks per view (campaign/WATER_MASK_DEPTH.md):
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
# stands (the water cut alone is 73k, a pan frame ~300k without effects).
PAN_LIVE = ('15', '15b', '19', '24d', '24e', '28c', '28d')
PAN_LIGHT = ('1', '11', '5', '5b', '32', '9', '9b', '9c', '23', '25', '25b', '27b', '33', '36', '37')
# Weather with no zone plane draws during a pan too: 44, 47c, 49, 52b whole (worst pan frame
# 324-356k), 47, 47b and 48 lightened (WEATHER_LIGHT, surf_pan_mul).
WEATHER_LIGHT = ('47', '47b', '48')


def held_on_scroll(e, menu):
    """True when the battle hides the effect while the camera moves (surface.inc surf_frame):
    every water effect but the baked ones, PAN_LIVE and PAN_LIGHT, and every effect on a
    zone mask."""
    return (menu == 'fx_water' and e['cycles'] > 0 and e['id'] not in PAN_LIVE + PAN_LIGHT) \
        or needs_mask(e, menu) == 'zone'


def catalogue():
    """The two menus for a client, the zones and the budget."""
    return dict(menus={k: [dict(zip(FIELDS, i), mask=needs_mask(dict(zip(FIELDS, i)), k),
                                held=held_on_scroll(dict(zip(FIELDS, i)), k),
                                pan_live=i[0] in PAN_LIVE, pan_light=i[0] in PAN_LIGHT + WEATHER_LIGHT) for i in lst]
                       for k, lst in MENUS.items()},
                zones=ZONE_FR, peak_free=PEAK_FREE, mean_free=MEAN_FREE, limit=LIMIT)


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


TOWN = ('city', 'town', 'gate', 'castle', 'church', 'cathedral', 'monastery', 'gariland', 'dorter', 'igros',
        'lesalia', 'zaland', 'goug', 'warjilis', 'bervenia', 'yardrow', 'riovanes', 'zeltennia', 'limberry',
        'orbonne', 'lionel', 'fort', 'slums', 'inn', 'quarter', 'roof')
TRAITS = dict(cemetery=('cemetery', 'graveyard', 'tomb'), desert=('desert', 'sand', 'zeklaus', 'wasteland'),
              cold=('snow', 'ice', 'frost', 'peak', 'mount '), hills=('hill', 'plain', 'highland', 'mountain', 'field'),
              town=TOWN)


def traits(m):
    import mapstudio as ms
    name = (ms.record(m).get('name') or '').lower()
    t = {k for k, words in TRAITS.items() if any(w in name for w in words)}
    if ms.decision(m, 'night'):
        t.add('night')
    return t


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
                                  '%d cheminée%s' % (len(x['tiles']), 's' if len(x['tiles']) > 1 else '')
                                  if 'tiles' in x else ZONE_FR[x['zone']]) for x in weather)


def auto(m, n=5):
    """n sets of effects for map m (user 2026-12-11: "fais-en 5"), each costing at most LIMIT
    a frame: the ti-cycles measures scaled to the map's water and zones on screen. From the
    plainest to the richest, the weather effects placed where they belong (mist in the
    hollows or on the heights, smoke on the roofs) instead of everywhere. Candidates are
    tried in order; a set that the budget trims to one already kept, or to nothing, is skipped."""
    import mapstudio as ms
    anim = ms.decision(m, 'water') in ('still', 'rapid', 'falls')
    wet = anim and screen(m)['water'] > 0
    t = traits(m)
    roofs = chimneys(m) if 'town' in t else []
    sky = ['17'] if 'night' in t else ['15b']
    place = ([dict(id='52b', tiles=roofs)] if roofs else []) + (
        [dict(id='40', zone='low'), dict(id='47', zone='high')] if 'cemetery' in t else
        [dict(id='44', zone='all'), dict(id='47', zone='high')] if 'desert' in t else
        [dict(id='49', zone='high'), dict(id='48', zone='all')] if 'cold' in t else
        [dict(id='39', zone='high'), dict(id='47', zone='high')] if 'hills' in t else
        [] if roofs else [dict(id='38', zone='low'), dict(id='47', zone='high')])
    W = lambda ids: ids if wet else []
    cheap = min(place, key=lambda x: cost(m, [], [x], anim)['total']) if place else None
    if roofs:
        cheap = dict(id='52b', tiles=roofs[:1])
    cands = [
        ('Sobre', W(sky), [cheap] if cheap and not wet else [], 'le moins cher qui se voit'),
        ('Eau vivante', W(['1', '24d']), [], 'l\'eau seule, vivante'),
        ('Ambiance du lieu', W(sky), place[:1], 'l\'effet du lieu, placé où il a un sens'),
        ('Eau + ambiance', W(['5b']), place[:1], 'l\'eau et le lieu'),
        ('Riche', W(['1', '24d', '19']), place, 'tout ce qui tient, dans l\'ordre'),
        ('Eau calme', W(['29b', '9c']), place[1:2], 'l\'eau au repos'),
        ('Courant', W(['26']), [], 'l\'eau qui file (rivières)'),
        ('Hauteurs', [], [dict(id='47', zone='high'), dict(id='49', zone='high')], 'vent et givre sur les sommets seuls'),
        ('Brume des creux', [], [dict(id='38', zone='low')], 'une brume basse, les creux seulement'),
        ('Brume des hauteurs', [], [dict(id='39', zone='high')], 'des nuages accrochés aux sommets'),
        ('Neige fine', [], [dict(id='48', zone='all')], 'des flocons sur toute la carte'),
    ]
    out, seen = [], set()
    for name, water, weather, note in cands:
        if name.startswith(('Eau', 'Courant')) and not wet:
            continue                                   # a set about the water, on a map without
        water, weather, c, dropped = _fit(m, valid('fx_water', water), valid('fx_weather', weather), anim)
        sig = json.dumps([water, weather])
        if (not water and not weather) or sig in seen:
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
    return dict(prices=out, screen=screen(m), animated=anim, chimneys=chimneys(m),
                town='town' in traits(m), limit=LIMIT, peak_free=PEAK_FREE, mean_free=MEAN_FREE)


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
