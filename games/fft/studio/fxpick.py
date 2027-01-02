"""The surface effects drawn ON THE CALCULATOR when a battle starts (user 2026-12-13: "il faut
que ça tourne sur TI, surtout dans le moteur"), and the same draw in Python for the Studio.

Offline, `pool(m)` lists what suits map m -- its places, its light, no HARD contradiction
(effects.pool), each priced on the map and placed where it belongs -- and the chapter
descriptor carries it in the map's SURF_FX block (tools/surface_fx.py). At battle start the
engine (surface.inc surf_pick) draws from it with `pick`'s rules, under the Settings' three
options: the weather (0 auto, else WEATHERS[w - 1]), the scroll (0 all, 1 scroll OK, 2 OK or
degraded) and the design (0 a new draw at every battle entry, 1 the map's own set as the
Studio fixed it, none when it fixed none, 2.. a fixed draw). A campaign battle whose original
weather is rain or a storm keeps it, as if the Settings forced it (user 2026-12-14: "orage
devrait runner l'effet storm"): the set's first effect is that weather's own falling one --
66b for a storm, the straight rain for rain, 48 for snow -- and
rain.inc falls when none of them made it in.

The moment (user 2026-12-14: "la nuit doit pouvoir être tirée du pool"): the maps are ripped
once, by day, and night is a draw like the weather -- the Settings' fourth option (0 auto,
1 day, 2 night); auto draws one battle in four by night, never under a forced sun, and a map
the Studio marks as a night battle is always night. By night the day effects leave the draw
and the night ones come in (effects.CAT light); the pool carries both (pool(m)).

`pick` is written the way the C is (surface.inc surf_pick): the same 16-bit generator, the same
order of draws, integer weights, so that a seed gives the same set on both (make fxpick-test).
The weather drawn is the picture's only: State.weather, which the rules read, stays the
original's.
"""
import math

import effects as fx

SLOTS = ('bottom', 'surface', 'point', 'ground', 'sky', 'wall')
LEVELS = ('baked', 'live', 'light', 'held')
# effects that show only now and then or under a walking unit: never a set's only drawn effect
SUBTLE = ('55', '58', '65', '65b', '56e')
# The user's Studio choices weigh in the draw (user 2026-12-16: "fais peser mes choix du studio
# dans le tirage"): an entry's weight is its places' (1, 3 when they suit it specifically; 1 for
# a subtle one) times its rating's (effects.RATED: top, medium or unrated, poor), times PICKED_W
# when the user put it on this map in the Studio (its Effets pages), drawn where they put it.
RATE_W = (4, 2, 2, 1, 0)                 # by effects.RANKS: top, moyen, '', bof, inutile (DRAW_OFF)
PICKED_W = 4
SLOT_MAX = (1, 1, 2, 1, 1, 1)            # bottom and surface share one (SLOT_WATER)
LIMIT_K = fx.LIMIT // 1000               # what a set may cost a frame, k cycles (96)
RAIN_K = 6                               # rain.inc's drops, k cycles (make rain-test: ~6k in asm)
# What a set may cost a frame while the camera pans (effects.PAN_K, measured on Gariland): a pan
# draws every effect of the set, none skipped (user 2026-12-18: an effect that vanished while
# the camera moved and came back when it stood, "dépop, repop", must go), so a set costs a pan
# frame no more than the dearest lone effect already does (69's torches, 80k)
PAN_LIMIT_K = 80
# effects that bring their own falling rain: without one, a rain or storm draw turns rain.inc on
OWN_RAIN = ('66b',)
# rain.inc as a catalogue effect (user 2026-12-14): drawn by the core, not by MOD_SURF; the
# draw takes it out of the set and turns rain.inc on (its cost is RAIN_K, already kept out)
STRAIGHT_RAIN = '77'
RAIN, STORM = fx.WEATHERS.index('rain'), fx.WEATHERS.index('storm')
SUN = fx.WEATHERS.index('sun')
SUN_WEIGHT = 3                           # auto: the sun drawn 3 times as often as another dry weather
WET_ONLY = (RAIN, STORM, fx.WEATHERS.index('snow'))   # auto draws them rarely (WET_IN); the scenario's flag, the Settings
WET_IN = 8                               # auto: one battle in WET_IN rain, storm or snow, when the pool has one (user 2026-12-17)
FALLING = sum(1 << b for b in WET_ONLY)   # their own effect falls from the sky: the sky slot first
NIGHT_IN = 4                             # auto: one battle in NIGHT_IN by night
# zone codes of a pool entry (the block's picks use 0-4 already): 5 a shore tile, 6 low tiles
Z_ALL, Z_LOW, Z_HIGH, Z_CELLS, Z_FALLS = 0, 1, 2, 3, 4
# how many tiles a spot effect takes (effects._placed): where it goes, from `cells`
SPOT_N = {'52b': 3, '68b': 3, '60b': 2, '67': 1, '69': 1, '72': 1}
# a water effect that moves (user 2026-12-15: Design fixed 1, 2 and 6 froze Gariland's water --
# the rippling shore 29b alone, or no water effect at all): the water menu's, not subtle, at
# least MOVING_K k cycles (a baked bottom is 0). A set with none takes one more that moves.
MOVING_K = 5
_MOVING = None


def moving():
    """The catalogue numbers of the water effects that move (surface_pick.h SURF_PICK_MV)."""
    global _MOVING
    if _MOVING is None:
        import surface_fx
        water = {e[0] for e in fx.WATER}
        _MOVING = {k for k, i in enumerate(catalogue())
                   if i in water and i not in SUBTLE and surface_fx.cost_k(i) >= MOVING_K}
    return _MOVING


def catalogue():
    import surface_fx
    return surface_fx.catalogue()


_PAN = None


def pan_k(i):
    """Catalogue number i's price while the camera pans, k cycles (surface_fx.pan_cost_k)."""
    global _PAN
    if _PAN is None:
        import surface_fx
        _PAN = [surface_fx.pan_cost_k(x) for x in catalogue()]
    return _PAN[i]


def menu_of(i):
    return 'fx_water' if i in fx.BY_ID['fx_water'] else 'fx_weather'


def group(i):
    """Variants of one effect share a group (24d / 24e, 47 / 47b / 47c): one per set."""
    import re
    if i in OWN_RAIN + (STRAIGHT_RAIN,):  # one falling rain a set
        return 'rain'
    return i if i in ('55b', '56e', '65b', '33b', '36b') else re.match(r'\d+', i)[0]


def table():
    """Per catalogue number: (explicit weather mask, slot | level << 3 | subtle << 5 | day only
    << 6 | night only << 7, group): the engine's SURF_PICK_W / _F / _G (surface_data.h)."""
    cat = catalogue()
    groups = []
    out = []
    for i in cat:
        env, weather, light, slot = fx.CAT[i]
        wm = 0 if weather == ('any',) else sum(1 << fx.WEATHERS.index(w) for w in weather)
        lvl = fx.scroll_level(fx.BY_ID[menu_of(i)][i], menu_of(i))
        g = group(i)
        if g not in groups:
            groups.append(g)
        out.append((wm, SLOTS.index(slot) | LEVELS.index(lvl) << 3 | (i in SUBTLE) << 5
                    | light_class(light) << 6, groups.index(g)))
    return out


def light_class(light):
    """An effect's light words as the draw reads them (effects._light_ok): 1 day only, 2 night
    only (night or dark), 0 any time."""
    if 'any' in light:
        return 0
    night = 'night' in light or 'dark' in light
    return 0 if night and 'day' in light else 2 if night else 1 if 'day' in light else 0


def forbidden():
    """The pairs the TI cannot run (effects.COMBO_MEASURED 'none'), as catalogue numbers."""
    cat = catalogue()
    return [tuple(cat.index(x) for x in k.split('-')) for k, v in fx.COMBO_MEASURED.items() if v == 'none']


def cells(m):
    """Where the spot effects go: the high dry tiles (roofs, perches), low dry tiles (60b's
    fireflies); [[x, z], ...] each."""
    import mapstudio as ms
    g = ms.geometry(m)
    h, wet, lo, hi = fx.heights(m)
    nx, nz = g['nx'], g['nz']
    low = []
    for c in range(nx * nz):
        x, z = c % nx, c // nx
        if not wet[c] and h[c] <= lo:
            low.append((x, z))
    spread = []
    for x, z in low:
        if all(abs(x - a) + abs(z - b) >= 4 for a, b in spread):
            spread.append([x, z])
        if len(spread) == 2:
            break
    return dict(high=fx.chimneys(m, 3), perch=fx.perches(m, 3), low=spread)


def placed(m, i, where=None):
    """Weather effect i placed on map m: {id, zone} or {id, tiles}, or None when it has no room."""
    e = fx.BY_ID['fx_weather'][i]
    if e['kind'] != 'spot':
        return dict(id=i, zone=fx.ZONE_OF.get(i, 'all'))
    where = where or cells(m)
    lst = where['low'] if i == '60b' else where.get('perch', where['high']) if i == '68b' else where['high']
    lst = lst[:SPOT_N.get(i, 1)]
    return dict(id=i, tiles=lst) if lst else None


def pool(m):
    """Map m's candidates for the engine's draw: [{id, fx (catalogue number), cost (k cycles,
    rounded up), weight, place (a weather pick, or None for water)}], catalogue order. Water
    effects only on animated water the window shows (they draw nothing elsewhere), a zone only
    where it has ground, a spot only where it has tiles, nothing over LIMIT alone."""
    import mapstudio as ms
    cat = catalogue()
    anim = ms.decision(m, 'water') in ('still', 'rapid', 'falls')
    mine = {str(i): None for i in ms.decision(m, 'fx_water') or []}      # the user's picks on m
    mine.update({str(e['id']): e for e in ms.decision(m, 'fx_weather') or []})
    pattern = ms.decision(m, 'water_pattern')
    s = fx.screen(m)
    env = fx.map_envs(m)
    where = cells(m)
    p = fx.pool(m, light='both')          # day and night both: the draw takes the moment's
    # a weather's own sky the map's places would not call for (snow off the cold maps, the
    # desert's sun elsewhere): weight 0, drawn only when the Settings force that weather
    # (user 2026-12-14: "snow active des fumées de cheminées")
    forced = set() if 'indoor' in env else {i for i, c in fx.CAT.items() if c[3] == 'sky'
                                            and i in fx.BY_ID['fx_weather'] and i not in p['fx_weather']
                                            and i not in fx.unsuited(m, True)}
    bad = fx.unsuited(m, True)
    out = []
    for i in cat:
        menu = menu_of(i)
        if i not in p[menu] and i not in forced and (i not in mine or i in bad):
            continue
        if menu == 'fx_water':
            if not (anim and s['water'] > 0) or not fx.core_ok(m, i):   # a core: its wide water
                continue
            if not fx.suits(i, pattern):     # a mirror only ripples the baked reflection: none, nothing seen
                continue
            if fx.glintless(i) and i not in mine and ms.scales(m):   # the scales keep their glints
                continue                     # (user 2026-12-27): no drawn effect takes them off
            c, place = fx.cost(m, [i], [], True)['total'], None
        else:
            place = mine.get(i) or placed(m, i, where)
            if place is None or ('zone' in place and place['zone'] != 'all' and not s[place['zone']]):
                continue
            c = fx.cost(m, [], [place], anim)['total']
        k = 0 if i == STRAIGHT_RAIN else math.ceil(c / 1000)   # (RAIN_K, kept out of the limit)
        if k > LIMIT_K:
            continue
        specific = set(fx.CAT[i][0]) & env - {'ground', 'water'}
        w = (1 if i in SUBTLE else 1 + 2 * bool(specific)) * RATE_W[fx.rank(menu, i)[0]] * (PICKED_W if i in mine else 1)
        out.append(dict(id=i, fx=cat.index(i), cost=k, weight=0 if i in forced else w,
                        place=place, zone=zone_code(i, place)))
    return out


def zone_code(i, place):
    """The block's zone byte of effect i placed so (tools/surface_fx.py effects_block): 0 all,
    1 low, 2 high, 3 tile cells, 4 the falls."""
    import surface_fx
    if place is None:
        return 4 if str(i) in surface_fx.FALLS else 0
    if 'tiles' in place:
        return 3
    return surface_fx.ZONE[place.get('zone', 'all')]


def parts():
    """What the calculator holds of each effect (campaign/SURFACE_FX.md "Base and parts"):
    {'base': MOD_SURF's base bytes, 'fx': {id: (part number, RAM bytes with the sprite part)},
    'own': {id: its own part's block}, 'spr': the ids using the sprite part, 'spr_ram'} -- a
    baked effect has none --, read from the last build (campaign/data: surface_parts.h, ffsurf1/ffsurf2.bin,
    surface_layout.json); None before a build."""
    import json
    import re
    import struct
    from pathlib import Path
    data = Path(__file__).resolve().parent.parent / 'campaign/data'
    try:
        text = (data / 'surface_parts.h').read_text()
        base = json.loads((data / 'surface_layout.json').read_text())['heap']   # (its heap copy)
        ram = {}
        for name in ('ffsurf1', 'ffsurf2'):
            b = (data / (name + '.bin')).read_bytes()
            first, count = struct.unpack_from('>2H', b, 4)
            for j in range(count):
                at = struct.unpack_from('>H', b, 10 + 2 * j)[0]
                ram[first + j] = struct.unpack_from('>H', b, at + 2)[0]
    except (OSError, ValueError, KeyError):
        return None
    fx_part = [int(v) for v in re.search(r'SURF_FX_PART\[\d+\] = \{([^}]*)\}', text)[1].split(',')]
    m = re.search(r'SURF_FX_SPR\[\d+\] = \{([^}]*)\}', text)   # the sprite part, shared (2026-12-14)
    fx_spr = [int(v) for v in m[1].split(',')] if m else [0] * len(fx_part)
    sp = re.search(r'#define SURF_PART_SPR (\d+)', text)
    sp = int(sp[1]) if sp else 0
    cat = catalogue()
    return dict(base=base, spr_part=sp, spr={cat[i] for i, f in enumerate(fx_spr) if f and i < len(cat)},
                spr_ram=ram[sp] if sp in ram else 0,
                own={cat[i]: ram[k] for i, k in enumerate(fx_part) if k and i < len(cat)},   # (its block)
                fx={cat[i]: (k, ram[k] + (ram[sp] if fx_spr[i] else 0))   # (alone: its part and the sprites')
                    for i, k in enumerate(fx_part) if k and i < len(cat)})


def seed_of(design, m, entropy=0):
    """The draw's seed: design 2.. a fixed one per map (the Studio shows the same), else the
    battle's entropy (the calculator's clock through rt_seed); never 0 (xorshift)."""
    s = (design * 40503 ^ m * 2654) if design >= 2 else entropy
    return (s & 0xFFFF) or 1


class Rng:
    """xorshift16 (7, 9, 8): no multiply on the 68000, period 65,535 (surf_rnd)."""
    def __init__(self, seed):
        self.x = (seed & 0xFFFF) or 1
        for _ in range(2):
            self.step()

    def step(self):
        x = self.x
        x ^= x << 7 & 0xFFFF
        x ^= x >> 9
        x ^= x << 8 & 0xFFFF
        self.x = x

    def next(self, n):
        """0 .. n-1 (n > 0)."""
        self.step()
        return self.x % n


def level_ok(level, scroll):
    """An effect's scroll level against the option (effects.SCROLLS): 1 'scroll OK' keeps the
    baked and live ones, 2 'OK or degraded' everything but the held ones."""
    return scroll == 0 or level < 2 or (scroll == 2 and level == 2)


RAM_HEAP = 4                             # an AMS heap block's header (surface_pick.inc SURF_RAM_HEAP)
RAM_KEEP = 256                           # what a part must leave (SURF_RAM_KEEP, surface_door.inc)


def ram_model(m, avail, lend=True, nw=None):
    """The RAM rule's model for map m (surface_pick.inc SurfPickRam): `avail` the free block the
    Surf block and the parts go in, `lend` the water tiles may go into the pose cache's tail;
    each effect's needs (surface.inc surf_needs), parts and their RAM bytes (the last build's
    banks, campaign/data); nw the battle's water tiles (fx_worst.battle; None: the Studio's wet
    tiles, which a battle may not have). None before a build."""
    import json
    import re
    from pathlib import Path
    import effects as fx_
    import mapstudio as ms
    import surface_report as R
    data = Path(__file__).resolve().parent.parent / 'campaign/data'
    try:
        lay = json.loads((data / 'surface_layout.json').read_text())
        text = (data / 'surface_parts.h').read_text()
        banks = R.banks()[0]
    except (OSError, ValueError):
        return None
    g = ms.geometry(m)
    k = R.needs()
    cat = catalogue()
    arr = lambda n: [int(v) for v in re.search(r'%s\[\d+\] = \{([^}]*)\}' % n, text)[1].split(',')]
    num = lambda n: int(re.search(r'#define SURF_PART_%s (\d+)' % n, text)[1])
    part, spr = arr('SURF_FX_PART'), arr('SURF_FX_SPR')
    npart = int(re.search(r'#define SURF_PARTS (\d+)', text)[1])
    return dict(avail=avail, nw=sum(1 for w in fx_.heights(m)[1] if w) if nw is None else nw, surf=lay['surf_size'],
                tile=lay['tile_size'], plane=lay['plane'],
                ztab=((21 * (g['nx'] + g['nz']) + 1) & ~1) + lay['zbuf'], zpts=lay['zpts'], lend=int(bool(lend)),
                p_spr=num('SPR'), p_edge=num('EDGE'), p_near=num('NEAR'), p_zpts=num('ZPTS'), p_zone=num('ZONE'),
                needs=[k[i] for i in range(len(cat))], part=part + [0] * (len(cat) - len(part)),
                spr=spr + [0] * (len(cat) - len(spr)),
                psize=[banks.get(n, (0, 0))[0] for n in range(npart + 1)])


def ram_text(r):
    """The model as check_fxpick.c / check_fxworst.c read it: five lines of numbers."""
    head = [r[f] for f in ('avail', 'nw', 'surf', 'tile', 'plane', 'ztab', 'zpts', 'lend',
                           'p_spr', 'p_edge', 'p_near', 'p_zpts', 'p_zone')]
    return '\n'.join(' '.join(map(str, x)) for x in (head, r['needs'], r['part'], r['spr'],
                                                      [len(r['psize'])] + r['psize'])) + '\n'


def ram_fits(set_, r, zbits=(True, True, True)):
    """The set (entries with fx and zone) installs whole in r['avail'] (surface_pick.inc
    surf_ram_fits): ram_bytes, the last block leaving RAM_KEEP bytes."""
    return ram_bytes(set_, r, zbits) + RAM_KEEP <= r['avail']


def ram_bytes(set_, r, zbits=(True, True, True)):
    """What the set (entries with fx and zone) takes once the base is in: the Surf block
    surf_begin makes and each part the door copies, each block with its header (surface_pick.inc
    surf_ram_fits). zbits[z]: the block has zone z's bits."""
    need = zneed = zpneed = 0
    parts = []
    for e in set_:
        k, zn = r['needs'][e['fx']], e['zone']
        if not r['nw'] and k & (2 | 4):
            return 1 << 30                # no water tiles: no shore part (surface.inc surf_link drops it)
        if zn < 3:
            zn = zn if zn and zbits[zn] else 0
            if k & 8:
                zneed |= 1 << zn
            if k & 32:
                zpneed |= 1 << zn
        need |= k
        if r['part'][e['fx']]:
            parts.append(r['part'][e['fx']])
        if r['spr'][e['fx']]:
            parts.append(r['p_spr'])
    nw = r['nw']
    if not nw:
        need &= ~(1 | 2 | 4 | 16)
    nplanes = bool(need & 1) + bool(need & 2) + bool(need & 4) + bin(zneed).count('1')
    if not need & (1 | 16 | 64):
        nw = 0
    b = r['surf'] + (0 if r['lend'] else nw * r['tile']) + nplanes * r['plane'] + (r['ztab'] if zneed else 0)
    b += r['zpts'] * bin(zpneed).count('1')
    if need & 2:
        parts.append(r['p_edge'])
    if need & 4:
        parts.append(r['p_near'])
    if zpneed:
        parts.append(r['p_zpts'])
    if zneed:
        parts.append(r['p_zone'])
    return b + RAM_HEAP + sum(r['psize'][p] + RAM_HEAP for p in set(parts))


def pick(entries, tab, bad, weather=0, scroll=0, seed=0, original=0, own=(), carried=None, moment=0,
         night_map=False, straight=None, ram=None, zbits=(True, True, True), cores=0):
    """The engine's draw (surface.inc surf_pick), on a pool's entries (each with fx, cost,
    weight). `weather` the option (0 auto, else 1 + a WEATHERS index), `scroll` the option,
    `seed` the draw, `original` the scenario's weather byte (2 rain, 3-4 storm: kept; 9 dry, neither drawn), `moment`
    the option (0 auto, 1 day, 2 night), `night_map` a night battle (always night on auto).
    `own` the catalogue numbers of OWN_RAIN, `carried` those the build holds (None: all), `ram`
    the RAM rule's model (ram_model; None or avail 0: no rule; the entries then need their zone),
    `zbits` which zones the block has bits for, `cores` the core effects the map's wide water
    carries (effects.cores; 0: no rule, the pool holds no core-only effect then). Returns (the
    weather index or None, [entries], rain.inc on, by night)."""
    rng = Rng(seed)
    if straight is None:
        straight = catalogue().index(STRAIGHT_RAIN)
    dry = original == 9                  # a random battle the calendar keeps dry (fft.c SKY_WEATHER)
    if weather or dry:                   # a forced weather replaces the scenario's (user 2026-12-14:
        original = 0                     # Storm on Orbonne kept its rain and left 66b out)
    elif original >= 2:                  # the scenario's weather is a forced one (user 2026-12-14)
        weather = 1 + (RAIN if original == 2 else STORM)
    core = {catalogue().index(i) for i in fx.CORE}
    if carried is not None:              # the build holds only these (surface_pick.inc SURF_CARRIED)
        entries = [e for e in entries if e['fx'] in carried]

    def flags(e):
        f = tab[e['fx']][1]
        return f & 7, f >> 3 & 3, f >> 5 & 1

    # the moment first: forced, a night battle's, never under a forced sun, else one in NIGHT_IN
    if moment:
        night = moment == 2
    elif night_map:
        night = True
    elif weather and weather - 1 == SUN:
        night = False
    else:
        night = rng.next(NIGHT_IN) == 0
    leaves = 1 if night else 2           # the light class that leaves: day ones by night (light_class)
    entries = [e for e in entries if tab[e['fx']][1] >> 6 != leaves]
    # the weather: forced, the scenario's rain, or one the pool has an effect of its own for
    # (no sun by night)
    if not weather:                      # weight 0: a forced weather's only (pool)
        entries = [e for e in entries if e['weight']]
    if weather:
        w = weather - 1
    elif original >= 2:
        w = RAIN if original == 2 else STORM
    else:
        # a map with no weather of its own draws a dry one, the sun SUN_WEIGHT times as likely; one
        # battle in WET_IN rain, storm or snow, among those the pool has an effect for (user
        # 2026-12-17: "juste peu souvent"; snow's sky has weight 0 off the cold maps)
        ok = [b for b in range(len(fx.WEATHERS)) if not (night and b == SUN)
              and any(tab[e['fx']][0] >> b & 1 and level_ok(flags(e)[1], scroll) for e in entries)]
        wets = [b for b in ok if b in WET_ONLY]
        have = [b for b in ok if b not in WET_ONLY for _ in range(SUN_WEIGHT if b == SUN else 1)]
        if wets and not dry and rng.next(WET_IN) == 0:
            w = wets[rng.next(len(wets))]
        else:
            w = have[rng.next(len(have))] if have else None
    wbit = 1 << w if w is not None else 0
    wet = w in (RAIN, STORM)                 # rain.inc may fall: its room kept out of the budget
    limit = LIMIT_K - RAIN_K if wet else LIMIT_K
    plimit = PAN_LIMIT_K - RAIN_K if wet else PAN_LIMIT_K
    pk = lambda e: pan_k(e['fx']) if e['cost'] else 0   # (a baked one draws nothing on a pan either)
    cands = [e for e in entries if (tab[e['fx']][0] == 0 or tab[e['fx']][0] & wbit) and level_ok(flags(e)[1], scroll)]
    n = 1 + rng.next(4)
    picks, used, total = [], [0] * len(SLOTS), 0

    def fits(e):
        slot, level, _ = flags(e)
        s = 0 if slot < 2 else slot          # bottom and surface: one water layer
        if any(tab[p['fx']][2] == tab[e['fx']][2] for p in picks):
            return False
        if used[s] >= SLOT_MAX[s] or total + e['cost'] > limit:
            return False
        if sum(pk(p) for p in picks) + pk(e) > plimit:   # the whole set on a pan (PAN_LIMIT_K)
            return False
        if any((p['fx'], e['fx']) in bad or (e['fx'], p['fx']) in bad for p in picks):
            return False
        # scroll OK: one drawn effect at most, the others baked (effects.combo_scroll)
        if scroll == 1 and e['cost'] and any(p['cost'] for p in picks):
            return False
        # the set with it installs whole in the battle's RAM (user 2026-12-15)
        if ram and ram['avail'] and not ram_fits(picks + [e], ram, zbits):
            return False
        # no more cores than the wide water carries (user 2026-12-16, effects.CORE)
        if cores and e['fx'] in core and sum(p['fx'] in core for p in picks) >= cores:
            return False
        return True

    def choose(lst):
        ws = [(e['weight'] or 1) * (3 if tab[e['fx']][0] & wbit and not flags(e)[2] else 1)   # subtle: its
              for e in lst]        # own weight only (pool), never the weather's x3
        r = rng.next(sum(ws))
        for e, x in zip(lst, ws):
            if r < x:
                return e
            r -= x
        raise AssertionError

    mv = moving()
    for k in range(n):
        ok = [e for e in cands if fits(e)]
        if k == (1 if wbit else 0) and not any(p['fx'] in mv for p in picks):
            # the water keeps moving (user 2026-12-15): a mover right after the weather's own,
            # before the budget is gone (surface_pick.inc mode 3)
            ok = [e for e in ok if e['fx'] in mv] or ok
        elif k == 0 and wbit:                  # the weather shows in the set itself: by an effect
            # of its own in the ground, sky or wall slot first (66b for a storm, 63 the clouds),
            # a water one that bears it only without (user 2026-12-14: Storm drew water)
            # a falling weather's own sky first (66b, the straight rain, 48's snow: user 2026-12-14)
            mine = [e for e in ok if tab[e['fx']][0] & wbit]
            sel = ((wbit & FALLING and [e for e in mine if flags(e)[0] == 4]) or [e for e in mine if flags(e)[0] >= 3]
                   or mine)
            if sel:                            # the most specific first: the fewest weathers allowed
                bits = lambda e: bin(tab[e['fx']][0]).count('1')   # (user 2026-12-15: Fog drew the
                lo = min(bits(e) for e in sel)                      # crows, 4 weathers, over the
                ok = [e for e in sel if bits(e) == lo]              # hollows' mist, 2)
            # rain's own is the straight rain (the scenario's, 6k; user 2026-12-14 "la pluie de
            # base devrait être un effet")
            ok = [e for e in ok if e['fx'] == straight] or ok
        if not ok:
            break
        e = choose(ok)
        slot = flags(e)[0]
        used[0 if slot < 2 else slot] += 1
        total += e['cost']
        picks.append(e)
    if picks and all(flags(p)[2] or not p['cost'] for p in picks):   # only subtle ones: one more
        ok = [e for e in cands if fits(e) and not flags(e)[2] and e['cost']]
        if ok:
            e = choose(ok)               # (counted, as surface_pick.inc does: the mover below fits after it)
            slot = flags(e)[0]
            used[0 if slot < 2 else slot] += 1
            total += e['cost']
            picks.append(e)
    if not any(p['fx'] in mv for p in picks):
        ok = [e for e in cands if fits(e) and e['fx'] in mv]
        if ok:                           # (n was 1 under a weather: the mover comes last)
            picks.append(choose(ok))
    rain = wet and not any(p['fx'] in own for p in picks)
    picks = [p for p in picks if p['fx'] != straight]   # (rain.inc draws it: rain is on)
    return w, sorted(picks, key=lambda e: e['fx']), rain, night


def night_map(m):
    """The Studio marks map m as a night battle (ATTACK.OUT's byte 4, mapstudio 'night')."""
    import mapstudio as ms
    return bool(ms.decision(m, 'night'))


def draw(m, weather=0, scroll=0, seed=0, original=0, entries=None, moment=0):
    """map m's draw as the engine makes it: (weather index or None, water ids, weather picks,
    rain.inc on, by night)."""
    entries = pool(m) if entries is None else entries
    cat = catalogue()
    w, picks, rain, night = pick(entries, table(), set(forbidden()), weather, scroll, seed, original,
                                 {cat.index(i) for i in OWN_RAIN}, None, moment, night_map(m), cores=fx.cores(m))
    return (w, [e['id'] for e in picks if e['place'] is None], [e['place'] for e in picks if e['place'] is not None],
            rain, night)
