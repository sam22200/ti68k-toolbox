#!/usr/bin/env python3
"""A story scene's picture as the scene player reads it (campaign/scene.c, a STORY step):
one view of the scene map from the source camera, cut to a window of 100 rows.

The recipe is the shipped chapel's (opening_assets.py, ffoch), shared with the Scene Studio
(studio/scenestudio.py), whose rip of the chapel gives ffoch back byte for byte:
- the map's shipped polygons (extract.shipped_polygons) under the scene's trim (the walls on
  the camera's side, everything above a height: extract.trimmed);
- four greys at the light's 25th, 55th and 82nd percentiles of the drawn pixels;
- under them, two depth layers a byte column at a time: the frontmost view diagonal of its 8
  pixels and which pixels are at it, then the same once those are removed (the scene player
  hides an actor's pixels behind them).
Planes: colour 1, colour 2, depth, mask, depth, mask, each a canvas row x 40 bytes; the
window keeps 100 rows of w / 8 byte columns, blank outside the canvas.

The room's furniture can be outlined (the user, 2026-12-21: « on détoure en blanc ou couleur
inverse le mobilier, les objets importants qui habillent une pièce »): objects() finds the
polygon groups standing on the floor, keyed by their middle tile, proposed main (P1, P2..),
secondary (S1..) or a run along a wall (L1..), and what is set into a wall: windows (V1..),
doors (D1..), anything else (M1..: hangings, panels, beams), and carpets (T1..: found by colour); the record's outline decision gives each
object its own ring style among STYLES (the user: « contour à 50 % », « en gris plein
plutôt que pointillé », « que les stratégies de contours primaire et secondaire soient
paramétrables », then « qu'on puisse proposer un détourage pour chacun… tous les P, tous
les C, P1, P2, P3, P4 » -- S here for secondaire); proposed white for P, C and V, light grey for S and T, none for D, M and L. An
object painted in a texture (a carpet, a banner) is not a polygon group and is not found.

A shipped scene's view, trim and window are its Studio record's decisions
(manifest/scenes/SSS.json, committed when the scene ships): the generators `from-iso` runs
read them here, so whatever the Studio rips is what the extractor rebuilds from the disc.
"""
import json
import struct
from pathlib import Path

import numpy as np

import decision_rule
import extract

GREYS = (25, 55, 82)
# An outline decision's `tone`: other thresholds, and how far each pixel is pushed from its surroundings (relief: the
# lit side of a thing whitens, its shaded side blackens). None: GREYS, the recipe's. `fft-scenes variants` shows them all.
TONES = {'contrast': ((36, 55, 70), 0), 'light': ((13, 36, 66), 0), 'dark': ((40, 72, 92), 0), 'relief': (GREYS, 1)}
# Its `mix`: a second tone for the objects named (`objects`, their keys) and inside `areas` (polygons, canvas pixels), what
# the furniture finder has no name for: 035's gate. Under `edges`, `ground` alone, a level: what lies flat up to it, water
# left out, on the recipe's own greys in the second tone (039, the user: « E2 », with « l'herbe et les dalles de B1 »).
LAYERS = 2
RECORDS = Path(__file__).resolve().parent.parent / 'manifest' / 'scenes'


def in_force(d):
    """A decision's value in force (decision_rule: a proposal leaves the previous value in force)."""
    return decision_rule.value(d)


def decisions(sid):
    """A committed scene record's map and decisions in force: (map, view, trim, frame)."""
    rec = json.loads((RECORDS / ('%s.json' % sid)).read_text())
    d = rec['decisions']
    return rec['map'], in_force(d['view']), in_force(d['trim']), in_force(d['frame'])


def map_look(m, path=None):
    """The look the user gave scene map m in the map Studio (its record, manifest/maps/MMM.json),
    None until they touch it: the seed's C2, or a proposal over it, changes no scene."""
    path = path or RECORDS.parent / 'maps' / ('%03d.json' % m)
    if not path.exists():
        return None
    d = json.loads(path.read_text())['decisions'].get('look') or {}
    if d.get('state') == 'proposed':
        d = d.get('previous') or {}
    return None if d.get('state') not in ('approved', 'locked') or (d.get('author') or '').startswith('C2') \
        else d.get('value')


def foot(k):
    """The battle maps' black foot (extract.RIM_NO_UNDERSIDE pixels on the blank around the terrain) of
    a kit whose view stands on no underside: what the lowest drawn pixels are says it, for a room has
    no such decision and its map's skirt may lie elsewhere (skill fft-visual-design)."""
    low = ~k['bg'][:-1] & k['bg'][1:]
    if k['under'][:-1][low].mean() > .5:
        return np.zeros_like(k['bg'])
    return (k['rimd'] > 0) & (k['rimd'] <= extract.RIM_NO_UNDERSIDE)


def toned(small, drawn, tone=None):
    """(luminances, their three thresholds over the drawn pixels) of a tone: one of TONES, None the recipe's."""
    if not tone:
        return small, np.percentile(small[drawn], GREYS)
    from scipy import ndimage
    at, relief = TONES[tone]
    if relief:
        near = lambda a: ndimage.gaussian_filter(a, 10)
        around = near(np.where(drawn, small, 0)) / np.maximum(near(drawn.astype(float)), 1e-6)
        small = np.where(drawn, small + relief * (small - around), small)
    return small, np.percentile(small[drawn], at)


def look_greys(m, rot, trim, edges=0, own=None, tone=None):
    """(greys on the map Studio's canvas, its tile (0, 0) row) of scene map m's view under its
    look there and the scene's own trim (objects taken out included). edges: no look of the user's
    there: the default's lines (heights and silhouettes; 2: the folds too, busy in a small room) on
    this recipe's greys, cut on what the trimmed view shows -- on the whole map's, a small room turns
    white (skill fft-visual-design). own: a picture() of the view, the lines go on its own greys
    instead (001: its parquet stays)."""
    import sys
    studio = str(Path(__file__).resolve().parent.parent / 'studio')
    if studio not in sys.path:
        sys.path.append(studio)
    import build
    import mapstudio
    key, had = (m, 'trim'), (m, 'trim') in extract.OVERRIDE
    with mapstudio._render:
        old = extract.OVERRIDE.get(key)
        extract.OVERRIDE[key] = dict(trim, view=rot) if trim else None
        try:
            if edges:
                import look
                k = look.kit(m, rot)
                if own:
                    oy = mapstudio.geometry(m)['oy']
                    g = np.zeros(k['bg'].shape, np.uint8)
                    off = own['canvas'][0] - oy
                    b, e = max(0, off), min(len(own['grey']), off + len(g))
                    g[b - off:e - off] = own['grey'][b:e]
                    g = look.edges(k, g, edges)
                    g[foot(k)] = 3
                    return g, oy
                small, q = toned(k['small'], ~k['bg'] & ~k['under'], tone)
                k = dict(k, small=small)
                g = look.render(k, dict(mapstudio.decision(m, 'look'), volumes=edges), q)[0]
                g[foot(k)] = 3
                return g, mapstudio.geometry(m)['oy']
            return build.canvas_picture(m, rot), mapstudio.geometry(m)['oy']
        finally:
            if had:
                extract.OVERRIDE[key] = old
            else:
                extract.OVERRIDE.pop(key, None)


TALL_REACH = 40           # a column taller than FLOOR_REACH (035's cypresses: hidden behind, never proposed)
FLOOR_REACH = 8          # an object rises at most this many levels above the floor around it
EDGE = .05               # a polygon lying this close to the grid's edge plane is the wall itself
WIDEST = 6               # an object over more tiles is a dais or a wall run, not furniture
LONG = (3, 3, 16)        # ...unless at most 3 levels tall and 3 tiles across: a long table, a bench (16 tiles at most)
COLUMN = (5, 1.5, 2.5)   # a column, a pillar: free-standing, 5 levels tall or more, 1.5 tiles across at most, 2.5 times taller
MAIN = 3                 # an object this many levels tall, or over two tiles, is proposed main
# A ring's style: a solid grey (0 white .. 3 black), the inverse of the grey under it (strong:
# white on the dark greys, black on the light ones; soft: light grey / dark grey), dotted
# (white on every other ring pixel), or one side only, in white (under: the pixels just
# below it; right: just right of it) -- the user's list, 2026-12-21; the last one takes the
# object out of the picture and its depth (the user, 2026-12-22, 035's cypress: « faudrait le virer »).
REMOVE = 'remove'
STYLES = ('white', 'light', 'dark', 'black', 'inverse', 'soft', 'dotted', 'under', 'right', REMOVE)
PROPOSED = {1: 'white', 2: 'light', 0: None, 3: 'white', 4: None, 5: None, 6: 'light', 7: 'white'}   # per level found (D none: tall panels pass for doors)
LETTERS = {1: 'P', 2: 'S', 7: 'C', 3: 'V', 5: 'D', 6: 'T', 4: 'M', 0: 'L'}   # P main, S secondary, C columns, V windows,
                                                                              # D doors, T carpets, M on a wall, L wall runs
WALL_DEPTH = .35         # tiles: a feature's plane and its wall's, apart at most
WALL_NEAR = .3           # the wall beside a feature covers at least this times its area
WALL_SHARE = .2          # a palette over more of the map's upright area is a wall texture
FEATURE_WIDE = 4         # tiles: a wider feature is a wall of its own
WINDOW_WIDE = 2          # tiles: a wider glassy feature is a wall hanging, not a window
RUG = (22, .75, 2, 40, 2)  # a carpet: colour within 22 of its region, 3/4 of its rim on floor, 2-40 tiles, 2 wide
WET = (2, 1)             # glass at most 2 levels tall and at most 1 over the floor: a pool's side
DOOR = (3, .6, 2, 1)     # a door: from the floor, 3 levels tall or more, .6 to 2 tiles wide, 1 level of wall above


def objects(polys, top, nx, nz, reach=None):
    """The furniture: polygons standing over the floor of their tile (its lowest top around,
    by more than half a level and at most FLOOR_REACH; not a face lying in the grid's edge
    plane, a wall: a vase against it stays), joined by shared vertices, an object over more
    than WIDEST tiles left out. [(key 'x.z' of its middle tile, polygon indices, tiles, levels
    tall, proposed level: 1 main, 2 secondary, 7 a column or pillar (« les colonnes aussi ou
    piliers », 2026-12-21), 0 a thin run along a wall)]."""
    cand = []
    for i, q in enumerate(polys):
        v = q[0]
        x, z, h = v[:, 0] / 28, v[:, 2] / 28, -v[:, 1] / 12
        tx, tz = int(x.mean()), int(z.mean())
        if not (0 <= tx < nx and 0 <= tz < nz) or x.max() <= EDGE or z.max() <= EDGE \
                or x.min() >= nx - EDGE or z.min() >= nz - EDGE:
            continue
        near = [top[(tz + dz) * nx + tx + dx] for dz in (-1, 0, 1) for dx in (-1, 0, 1)
                if 0 <= tx + dx < nx and 0 <= tz + dz < nz and top[(tz + dz) * nx + tx + dx] is not None]
        if near and min(near) + .5 < h.max() <= min(near) + (reach or FLOOR_REACH) and h.min() >= min(near) - .1:
            cand.append(i)
    parent = {i: i for i in cand}

    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i
    seen = {}
    for i in cand:
        for pt in map(tuple, np.round(polys[i][0]).astype(int)):
            j = seen.setdefault(pt, i)
            if j != i:
                parent[find(i)] = find(j)
    groups = {}
    for i in cand:
        groups.setdefault(find(i), []).append(i)
    out, keys = [], set()
    for g in sorted(groups.values()):
        V = np.concatenate([polys[i][0] for i in g])
        x, z, h = V[:, 0] / 28, V[:, 2] / 28, -V[:, 1] / 12
        tiles = len({(int(polys[i][0][:, 0].mean() / 28), int(polys[i][0][:, 2].mean() / 28)) for i in g})
        if tiles > WIDEST and not (np.ptp(h) <= LONG[0] and min(np.ptp(x), np.ptp(z)) <= LONG[1] and tiles <= LONG[2]):
            continue                               # a dais or a wall run; a long table or a bench stays
        key = base = '%d.%d' % (int(x.mean()), int(z.mean()))
        for n in range(1, 26):                     # two objects on one tile: the later one b, c...
            if key not in keys:
                break
            key = base + chr(97 + n)
        keys.add(key)
        tall = float(h.max() - h.min())
        ex, ez = x.max() - x.min(), z.max() - z.min()
        run = (min(ex, ez) < .4 and max(ex, ez) >= 3       # a thin run along a wall: wainscot, not furniture
               or tall >= 7 and max(ex, ez) >= 3 and min(ex, ez) < 1)   # a panel up to the ceiling
        cx, cz = min(nx - 1, max(0, int(x.mean()))), min(nz - 1, max(0, int(z.mean())))
        around = [top[v * nx + u] if 0 <= u < nx and 0 <= v < nz else None
                  for u, v in ((cx + 1, cz), (cx - 1, cz), (cx, cz + 1), (cx, cz - 1))]
        free = all(t is not None and t <= h.min() + 1 for t in around)   # floor all round: no wall behind
        column = free and tall >= COLUMN[0] and max(ex, ez) <= COLUMN[1] and tall >= COLUMN[2] * max(ex, ez)
        out.append(dict(key=key, polys=g, tiles=tiles, tall=round(tall, 1),
                        level=0 if run else 7 if column else 1 if tall >= MAIN or tiles >= 2 else 2))
    return out


def furniture(polys, tex, pal, top, nx, nz):
    """objects(), the wall features and carpets, then the columns taller than FLOOR_REACH
    (key 'c' + their tile: 035's cypress 'c2.5' hid Alma and the thieves)."""
    objs = objects(polys, top, nx, nz)
    objs += wall_features(polys, tex, pal, {i for o in objs for i in o['polys']}, top, nx, nz)
    objs += carpets(polys, tex, pal, {i for o in objs for i in o['polys']}, top, nx, nz)
    used = {i for o in objs for i in o['polys']}
    objs += [dict(o, key='c' + o['key']) for o in objects(polys, top, nx, nz, TALL_REACH)
             if o['level'] == 7 and o['tall'] > FLOOR_REACH and not used & set(o['polys'])]
    return objs


def render(disc, files, m, rot, trim=None, canvas=None, found=False):
    """(lum, diag, cidx, pal, (SC_OY, rows)) of map m's view rot at K x the TI's pixels, its
    trim in force, on a canvas that holds the whole trimmed map (the chapel's 320 x 212 at
    SC_OY 64 when it fits), or the canvas given. found adds a sixth: (labels, objects), each
    TI pixel's object (its index in objects(), -1 none: half its samples or more), then the level it lies flat at (level())."""
    saved = extract.MAP, extract.SOURCE_CAMERA, extract.SC_OY
    had = (m, 'trim') in extract.OVERRIDE
    old = extract.OVERRIDE.get((m, 'trim'))
    try:
        extract.MAP, extract.SOURCE_CAMERA = m, True
        remove = set((trim or {}).get('remove') or ())      # objects taken out (keys 'x.z')
        extract.OVERRIDE[(m, 'trim')] = dict({k: v for k, v in trim.items() if k != 'remove'}, view=rot) \
            if trim else None
        recs = extract.gns_records(disc, files)
        mesh = extract.mesh_blob(disc, files)
        t = np.frombuffer(disc.read(*next(r[1:] for r in recs if r[0] == 0x1701)), np.uint8)
        tex = np.empty((1024, 256), np.uint8)
        tex[:, ::2] = (t & 15).reshape(1024, 128)
        tex[:, 1::2] = (t >> 4).reshape(1024, 128)
        pal = np.frombuffer(mesh, '<u2', 256, struct.unpack_from('<I', mesh, 0x44)[0]).reshape(16, 16)
        at = struct.unpack_from('<I', mesh, 0x68)[0]
        nx, nz = mesh[at], mesh[at + 1]
        polys = extract.shipped_polygons(mesh, nx, nz, m)
        if remove:                          # the scene's « retirer » (scenebatch's proposals)
            top = extract.terrain(mesh, nx, nz)[1]
            objs = furniture(polys, tex, pal, top, nx, nz)
            gone = {i for o in objs if o['key'] in remove for i in o['polys']}
            polys = [q for i, q in enumerate(polys) if i not in gone]
        drawn = polys + extract.still_parts(mesh, m)       # a mill's stopped gears: drawn whole, not furniture
        oy, rows = canvas or canvas_rows(drawn, rot, nx, nz)
        extract.SC_OY = oy
        out = extract.render(drawn, tex, pal, rot, nx, nz, rows, return_depth=True, return_index=True,
                             return_poly=found)
        lum, diag, cidx = out[0], out[1], out[4]
        if found:
            K = extract.K
            top = extract.terrain(mesh, nx, nz)[1]
            objs = furniture(polys, tex, pal, top, nx, nz)
            of = np.full(len(drawn) + 1, -1, np.int16)
            for k, o in enumerate(objs):
                of[o['polys']] = k
            lab = of[out[5]].reshape(rows, K, 320, K)        # pid -1 reads of[-1], no object
            labels = np.full((rows, 320), -1, np.int16)
            for k in range(len(objs)):
                labels[(lab == k).mean((1, 3)) >= .5] = k
            named(labels, objs)
            flat = np.array([level(q[0]) for q in drawn] + [np.inf])
            ground = np.median(flat[out[5]].reshape(rows, K, 320, K).swapaxes(1, 2).reshape(rows, 320, -1), 2)
    finally:
        extract.MAP, extract.SOURCE_CAMERA, extract.SC_OY = saved
        if had:
            extract.OVERRIDE[(m, 'trim')] = old
        else:
            extract.OVERRIDE.pop((m, 'trim'), None)
    if found:
        return lum, diag, cidx, pal, (oy, rows), (labels, objs, ground)
    return lum, diag, cidx, pal, (oy, rows)


def level(v):
    """The level a polygon lies flat at, or nearly flat: ground, paving, a wall's top. inf: it stands or slopes."""
    p3 = np.stack([v[:, 0], v[:, 2], -v[:, 1] * 28 / 12], 1).astype(float)
    n = np.cross(p3[1] - p3[0], p3[2] - p3[0])
    return -v[:, 1].mean() / 12 if abs(n[2]) > .85 * (np.linalg.norm(n) or 1) else np.inf


def canvas_rows(polys, rot, nx, nz):
    """(tile (0, 0)'s row, rows) of a scene's canvas: the view's rows (opening_assets' crop assert)."""
    ys = []
    for v, *_ in polys:
        x, z, h = v[:, 0] / 28, v[:, 2] / 28, -v[:, 1] / 12
        u, w = ((x, z), (nz - z, x), (nx - x, nz - z), (z, nx - x))[rot]
        ys.append((u + w) * 6 - h * 6)
    ys = np.concatenate(ys)
    oy = max(64, int(np.ceil(-ys.min())) + 4)
    return oy, max(212, -(-(oy + int(np.ceil(ys.max())) + 8) // 4) * 4)


_T = np.linspace(0, 1, 9)


def _texels(q, tex, pal):
    """A textured polygon's texels on a 45-point barycentric grid (extract.card_polygons'):
    their RGB (0..255) and whether each is colour 0 (clear)."""
    a, b = np.meshgrid(_T, _T)
    a, b = a[a + b <= 1], b[a + b <= 1]
    c = 1 - a - b
    v, uv, pl, pg = q
    uv = np.asarray(uv, float)
    U = np.clip((a * uv[0][0] + b * uv[1][0] + c * uv[2][0]).astype(int), 0, 255)
    V = np.clip((a * uv[0][1] + b * uv[1][1] + c * uv[2][1]).astype(int), 0, 255) + pg * 256
    col = pal[pl][tex[V, U]].astype(int)
    return np.stack([col & 31, col >> 5 & 31, col >> 10 & 31], 1) * 255 // 31, col == 0


def wall_features(polys, tex, pal, taken=(), top=None, nx=0, nz=0):
    """What is set into a wall with its own palette: windows, stained glass, doors, hangings,
    timber beams (the user, 2026-12-21: « rajoute la détection des vitres », « les portes
    aussi »). The textured
    polygons not in an object (taken), joined by shared vertices within one palette and page,
    mostly upright, on a plane (x or z constant, within WALL_DEPTH) where upright polygons of
    other palettes cover at least WALL_NEAR times their area, of a palette under WALL_SHARE
    of the map's upright area (more: a wall's own texture), at most FEATURE_WIDE tiles
    across; two whose boxes (a quarter tile wider) share half the larger joined, a window if
    either part is. Kind 3 (V, a window: bright, bluish, see-through or stained texels, at
    most WINDOW_WIDE across, not WET[0] levels tall or less with its bottom WET[1] or less
    over the floor around: a pool's side, blue too), 5 (D, a door: standing on the floor around it,
    top being extract.terrain's, DOOR[0] levels tall or more, DOOR[1] to DOOR[2] tiles across, with DOOR[3] levels of
    wall above it: a panel up to the ceiling is no door) or 4 (M,
    anything else on a wall). [dict(key 'mx.z', polys, tiles, tall, level)]."""
    up, plane, area = {}, {}, {}
    for i, q in enumerate(polys):                  # every upright polygon is wall; a free one may be a feature
        if q[1] is None:
            continue
        p3 = np.stack([q[0][:, 0], q[0][:, 2], -q[0][:, 1] * 28 / 12], 1) / 28
        n = np.cross(p3[1] - p3[0], p3[2] - p3[0])
        area[i] = np.linalg.norm(n) / 2
        if abs(n[2]) < .3 * (np.linalg.norm(n) or 1):
            ax = 0 if abs(n[0]) > abs(n[1]) else 1
            up[i] = True
            plane[i] = (ax, float(p3[:, ax].mean()))
    parent = {i: i for i in area}

    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i

    def join(ids, same):
        seen = {}
        for i in ids:
            for pt in map(tuple, np.round(polys[i][0]).astype(int)):
                j = seen.setdefault((same(i), pt), i)
                if j != i:
                    parent[find(i)] = find(j)
    free = [i for i in area if i not in taken]
    join(free, lambda i: (polys[i][2], polys[i][3]))
    comps = {}
    for i in free:
        comps.setdefault(find(i), []).append(i)
    total, share = sum(area[i] for i in up), {}
    for i in up:
        k = (polys[i][2], polys[i][3])
        share[k] = share.get(k, 0) + area[i] / (total or 1)
    feats = []
    for g in comps.values():
        ua = sum(area[i] for i in g if i in up)
        if ua < .5 * sum(area[i] for i in g) or ua < .05:
            continue
        ax, off = max(((plane[i], area[i]) for i in g if i in up), key=lambda t: t[1])[0]
        wall = sum(area[j] for j in up if plane[j][0] == ax and abs(plane[j][1] - off) <= WALL_DEPTH
                   and (polys[j][2], polys[j][3]) != (polys[g[0]][2], polys[g[0]][3]))
        V = np.concatenate([polys[i][0] for i in g]) / 28
        if wall < WALL_NEAR * ua or share[(polys[g[0]][2], polys[g[0]][3])] > WALL_SHARE \
                or max(np.ptp(V[:, 0]), np.ptp(V[:, 2])) > FEATURE_WIDE:
            continue
        lo, hi = V.min(0) - .25, V.max(0) + .25    # its box, x / height / z in tiles, a quarter tile wider
        feats.append((g, lo, hi))
    owner = list(range(len(feats)))                # one inside the other (a frame and its glass): one

    def root(k):
        while owner[k] != k:
            k = owner[k]
        return k
    for a_ in range(len(feats)):
        for b_ in range(a_ + 1, len(feats)):
            (_, lo1, hi1), (_, lo2, hi2) = feats[a_], feats[b_]
            inter = np.prod(np.clip(np.minimum(hi1, hi2) - np.maximum(lo1, lo2), 0, None))
            if inter >= .5 * max(np.prod(hi1 - lo1), np.prod(hi2 - lo2)):   # alike: a frame and its glass
                owner[root(b_)] = root(a_)
    def glassy(g):
        """Bright, bluish, see-through or stained (many hues) texels: a window."""
        rgb, clear = zip(*(_texels(polys[i], tex, pal) for i in g))
        rgb, clear = np.concatenate(rgb), np.concatenate(clear)
        seen = rgb[~clear] if (~clear).any() else rgb
        sat = seen.max(1) - seen.min(1)
        hue = np.arctan2(np.sqrt(3) * (seen[:, 1] - seen[:, 2]), 2 * seen[:, 0] - seen[:, 1] - seen[:, 2])[sat > 40]
        return bool(np.percentile(seen.mean(1), 90) >= 150 or (seen[:, 2] - seen[:, 0]).mean() > 10
                    or clear.mean() > .3 or len(hue) > 5 and np.std(hue) > 1)
    merged = {}
    for k, f in enumerate(feats):
        m = merged.setdefault(root(k), [[], False])
        m[0].extend(f[0])
        m[1] = m[1] or glassy(f[0])
    out, keys = [], set()
    for g, glass in sorted(merged.values()):
        V = np.concatenate([polys[i][0] for i in g])
        x, z, h = V[:, 0] / 28, V[:, 2] / 28, -V[:, 1] / 12
        key = base = 'm%d.%d' % (int(x.mean()), int(z.mean()))
        for n in range(1, 26):                     # several on one tile: b, c, d...
            if key not in keys:
                break
            key = base + chr(97 + n)
        keys.add(key)
        wide = max(np.ptp(x), np.ptp(z))
        floor = None
        if top is not None:
            tx, tz = min(nx - 1, max(0, int(x.mean()))), min(nz - 1, max(0, int(z.mean())))
            near = [top[(tz + dz) * nx + tx + dx] for dz in (-1, 0, 1) for dx in (-1, 0, 1)
                    if 0 <= tx + dx < nx and 0 <= tz + dz < nz and top[(tz + dz) * nx + tx + dx] is not None]
            floor = min(near) if near else None
        wet = floor is not None and np.ptp(h) <= WET[0] and h.min() <= floor + WET[1]   # a pool's side
        kind = 3 if glass and not wet and wide <= WINDOW_WIDE else 4
        if kind == 4 and floor is not None and h.min() <= floor + .5 and np.ptp(h) >= DOOR[0] \
                and DOOR[1] <= wide <= DOOR[2]:
            ax, off = max(((plane[i], area[i]) for i in g if i in up), key=lambda t: t[1])[0]
            span = (x, z)[1 - ax]
            lintel = max((float((-polys[j][0][:, 1]).max() / 12) for j in up
                          if plane[j][0] == ax and abs(plane[j][1] - off) <= WALL_DEPTH
                          and (polys[j][2], polys[j][3]) != (polys[g[0]][2], polys[g[0]][3])
                          and (polys[j][0][:, (0, 2)[1 - ax]] / 28).min() < span.max()
                          and (polys[j][0][:, (0, 2)[1 - ax]] / 28).max() > span.min()), default=-99)
            if h.max() <= lintel - DOOR[3]:        # wall above it: a door; up to the ceiling: a panel
                kind = 5
        out.append(dict(key=key, polys=g, tiles=len({(int(x_), int(z_)) for x_, z_ in zip(x, z)}),
                        tall=round(float(np.ptp(h)), 1), level=kind))
    return out


def carpets(polys, tex, pal, taken=(), top=None, nx=0, nz=0):
    """Carpets, rugs and runners (the user's list, 2026-12-21: « tapis », « et même les
    tapis »). The floor is one painted picture (00d: every floor triangle its own texels, the
    carpet in the floor's palette), so a carpet is found by colour, tile by tile: each tile's
    free floor (flat textured triangles at its terrain height, not in an object) gets the mean
    colour of its texels; tiles of like colour grow into regions (within RUG[0] of the
    region's mean, same height); a region whose rim meets other floor at its height on RUG[1]
    of its sides (not the map's edge, a wall or a step; a tile under an object counts for
    neither) is part of a carpet, neighbouring ones (a border and its field) join, and a
    carpet is RUG[2] to RUG[3] tiles, RUG[4] tiles wide or more (a one-tile strip is a step's
    edge). Kind 6 (T). Missed: a carpet in the floor's own colours (112's), one running to a
    wall or a stair (1b9's)."""
    if top is None:
        return []
    acc, w, tri = np.zeros((nz, nx, 3)), np.zeros((nz, nx)), {}
    for i, q in enumerate(polys):
        if q[1] is None or i in taken:
            continue
        p3 = np.stack([q[0][:, 0], q[0][:, 2], -q[0][:, 1] * 28 / 12], 1) / 28
        n = np.cross(p3[1] - p3[0], p3[2] - p3[0])
        if abs(n[2]) < .9 * (np.linalg.norm(n) or 1):
            continue
        x, z = min(nx - 1, max(0, int(p3[:, 0].mean()))), min(nz - 1, max(0, int(p3[:, 1].mean())))
        t = top[z * nx + x]
        if t is None or abs(-q[0][:, 1].mean() / 12 - t) > .5:
            continue
        rgb, clear = _texels(q, tex, pal)
        if clear.all():
            continue
        a = np.linalg.norm(n) / 2
        acc[z, x] += rgb[~clear].mean(0) * a
        w[z, x] += a
        tri.setdefault((x, z), []).append(i)
    ok = w > .2
    c = acc / np.maximum(w, 1e-9)[..., None]
    H = np.array([[-99 if top[z * nx + x] is None else top[z * nx + x] for x in range(nx)] for z in range(nz)], float)
    inside = lambda u, v: 0 <= u < nx and 0 <= v < nz
    near = lambda x, z: ((x + 1, z), (x - 1, z), (x, z + 1), (x, z - 1))
    reg, r = -np.ones((nz, nx), int), 0
    for z in range(nz):
        for x in range(nx):
            if not ok[z, x] or reg[z, x] >= 0:
                continue
            todo, n_, s_ = [(x, z)], 1, c[z, x].copy()
            reg[z, x] = r
            while todo:
                a, b = todo.pop()
                for u, v in near(a, b):
                    if inside(u, v) and ok[v, u] and reg[v, u] < 0 and abs(H[v, u] - H[b, a]) <= .5 \
                            and np.linalg.norm(c[v, u] - s_ / n_) <= RUG[0]:
                        reg[v, u] = r
                        n_, s_ = n_ + 1, s_ + c[v, u]
                        todo.append((u, v))
            r += 1
    good = set()
    for k in range(r):
        tiles = {(int(x), int(z)) for z, x in zip(*np.nonzero(reg == k))}
        if len(tiles) > min(RUG[3], .6 * ok.sum()):
            continue
        on = rim = 0
        for a, b in tiles:
            for u, v in near(a, b):
                if (u, v) in tiles or inside(u, v) and not ok[v, u] and H[v, u] > -99:
                    continue                       # its own, or under an object
                rim += 1
                on += inside(u, v) and bool(ok[v, u]) and abs(H[v, u] - H[b, a]) <= .5
        if rim and on >= RUG[1] * rim:
            good.add(k)
    root = {k: k for k in good}

    def find(k):
        while root[k] != k:
            k = root[k]
        return k
    for z in range(nz):
        for x in range(nx):
            for u, v in ((x + 1, z), (x, z + 1)):
                if inside(u, v) and reg[z, x] in root and reg[v, u] in root:
                    root[find(reg[z, x])] = find(reg[v, u])
    out, keys = [], set()
    for k0 in sorted({find(k) for k in good}):
        tiles = [(int(x), int(z)) for z, x in zip(*np.nonzero(np.isin(reg, [k for k in good if find(k) == k0])))]
        xs, zs = [t[0] for t in tiles], [t[1] for t in tiles]
        if not RUG[2] <= len(tiles) <= RUG[3] or min(np.ptp(xs), np.ptp(zs)) + 1 < RUG[4]:
            continue
        key = base = 't%d.%d' % (int(np.mean(xs)), int(np.mean(zs)))
        for n in range(1, 26):
            if key not in keys:
                break
            key = base + chr(97 + n)
        keys.add(key)
        out.append(dict(key=key, polys=sorted(i for t in tiles for i in tri[t]), tiles=len(tiles), tall=0.0, level=6))
    return out


def named(labels, objs):
    """Each object's name and where it shows: P1, P2.. (proposed main), S1.. (secondary),
    C1.. (columns), V1.. (windows), D1.. (doors), T1.. (carpets), M1.. (set into a wall), L1.. (a run along a wall), numbered left to right by the middle of its pixels on the
    canvas (o['at'], TI pixels; None when hidden, numbered last)."""
    ys, xs = np.nonzero(labels >= 0)
    ks = labels[ys, xs]
    for k, o in enumerate(objs):
        m = ks == k
        o['at'] = (int(xs[m].mean()), int(ys[m].mean())) if m.any() else None
    for lv, letter in LETTERS.items():
        same = sorted((o for o in objs if o['level'] == lv),
                      key=lambda o: (o['at'] is None, o['at'] or (0, 0), o['key']))
        for n, o in enumerate(same, 1):
            o['name'] = '%s%d' % (letter, n)
    return objs


def outline(g, labels, objs, value):
    """g with the outline decision drawn: around each object it names (value['objects']:
    key -> one of STYLES) a one-pixel ring, on the pixels next to it that are not its own.
    value['shade']: key -> the lightest grey left on it (a white cloth under white outlines)."""
    if not value:
        return g
    g = g.copy()
    odd = (np.add.outer(np.arange(g.shape[0]), np.arange(g.shape[1])) & 1).astype(bool)
    for k, o in enumerate(objs):
        st = value.get('objects', {}).get(o['key'])
        dark = value.get('shade', {}).get(o['key'])
        if dark:
            g[labels == k] = np.maximum(g[labels == k], dark)
        if not st or st == REMOVE:
            continue
        m = labels == k
        grow = m.copy()
        grow[1:] |= m[:-1]
        grow[:-1] |= m[1:]
        grow[:, 1:] |= m[:, :-1]
        grow[:, :-1] |= m[:, 1:]
        ring = grow & ~m
        if st == 'dotted':
            ring &= ~odd
        elif st == 'under':
            ring = np.zeros_like(m)
            ring[1:] = m[:-1]
            ring &= ~m
        elif st == 'right':
            ring = np.zeros_like(m)
            ring[:, 1:] = m[:, :-1]
            ring &= ~m
        if st in ('inverse', 'soft'):
            light, dark = (0, 3) if st == 'inverse' else (1, 2)
            g[ring] = np.where(g[ring] >= 2, light, dark)
        else:
            g[ring] = {'white': 0, 'light': 1, 'dark': 2, 'black': 3}.get(st, 0)
    return g


def rug(p, corners, light=False):
    """A worn carpet whose colours carpets() cannot join (025: half of it under the window's light), drawn
    in place on a picture(): light grey, ringed in black along its frayed edge; light: the sun's panes
    on it stay white. corners: its rectangle of tiles on the canvas, [(x, y)...] in turn."""
    from PIL import Image, ImageDraw
    from scipy import ndimage
    area = Image.new('1', p['grey'].shape[::-1])
    ImageDraw.Draw(area).polygon([(round(x), round(y)) for x, y in corners], fill=1)
    area = np.array(area)
    r, g, b = p['rgb'].astype(int).transpose(2, 0, 1)
    dyed, lit = (r > 75) & (r - g > 25), (r > 100) & (g > 90)
    m = ndimage.binary_closing(np.pad(area & (dyed | lit), 8), iterations=4)[8:-8, 8:-8] & area
    lab, n = ndimage.label(m)
    m = lab == 1 + np.argmax(ndimage.sum(m, lab, range(1, n + 1)))
    m = ndimage.binary_fill_holes(ndimage.binary_opening(m, iterations=2))
    out = p['grey'].copy()
    out[ndimage.binary_dilation(m) & ~m & area] = 3
    out[m] = 1
    if light:
        lab, n = ndimage.label(m & (np.minimum(np.minimum(r, g), b) >= 100))
        out[np.isin(lab, 1 + np.flatnonzero(ndimage.sum(lab > 0, lab, range(1, n + 1)) >= RUG_PANE))] = 0
    repaint(p, out, p['canvas'][0])


RUG_PANE = 12             # a pane of light under this many pixels is a speck


def mixed(mix, shape, found):
    """Where an outline decision's `mix` puts its second tone: its objects and its areas."""
    from PIL import Image, ImageDraw
    im = Image.new('1', shape[::-1])
    for area in mix.get('areas', ()):
        ImageDraw.Draw(im).polygon([tuple(p) for p in area], fill=1)
    ks = [k for k, o in enumerate(found[1]) if o['key'] in mix.get('objects', ())] if found else []
    return np.array(im) | (np.isin(found[0], ks) if ks else False)


def picture(lum, diag, cidx, pal, canvas, found=None, outlined=None):
    """The whole canvas: grey levels (0 white .. 3 black), the source colours unlit (the PS1
    reference the Studio shows), and the six planes; outlined (an outline decision) draws the
    furniture's rings on the greys, found being render()'s sixth."""
    K = extract.K
    H = lum.shape[0] // K
    small = lum.reshape(H, K, 320, K).mean((1, 3))
    bg = (lum == extract.BG).reshape(H, K, 320, K).mean((1, 3)) > .5
    greys = lambda s, q: np.where(s > q[2], 0, np.where(s > q[1], 1, np.where(s > q[0], 2, 3))).astype(np.uint8)
    mix = (outlined or {}).get('mix')
    g = greys(*toned(small, ~bg, (outlined or {}).get('tone')))
    if mix:
        g = np.where(mixed(mix, g.shape, found), greys(*toned(small, ~bg, mix['tone'])), g)
    g[bg] = 0
    if outlined and found:
        g = outline(g, found[0], found[1], outlined)
    c = cidx[K // 2::K, K // 2::K]
    col = pal.reshape(-1)[np.maximum(c, 0)].astype(int)
    rgb = (np.stack([col & 31, col >> 5 & 31, col >> 10 & 31], -1) * 255 // 31).astype(np.uint8)
    rgb[c < 0] = 255
    pack = lambda a: np.packbits(a, axis=1).astype(np.uint8)
    dep, layers = diag[K // 2::K, K // 2::K], []
    for _ in range(LAYERS):
        thr = dep.reshape(H, 40, 8).max(2)
        front = (dep == np.repeat(thr, 8, 1)) & (dep >= 0)
        layers.extend([np.maximum(thr, 0).astype(np.uint8), pack(front)])
        dep = np.where(front, -1, dep)
    return dict(grey=g, rgb=rgb, planes=np.stack([pack(g & 1), pack(g >> 1)] + layers), canvas=canvas)


def repaint(p, grey, oy, found=None, outlined=None):
    """picture()'s p with these greys instead of its own, in place: another canvas, the same
    projection, its tile (0, 0) on row oy (a battle map's rip, studio/build.canvas_picture).
    The depth layers stay: the geometry is the same. found and outlined: picture()'s rings,
    drawn again on these greys."""
    g = np.zeros_like(p['grey'])
    off = p['canvas'][0] - oy
    a, b = max(0, off), min(len(g), off + len(grey))
    g[a:b] = grey[a - off:b - off]
    if outlined and found:
        g = outline(g, found[0], found[1], outlined)
    p['grey'] = g
    p['planes'][0], p['planes'][1] = np.packbits(g & 1, axis=1), np.packbits(g >> 1, axis=1)


ABOVE = 256                                     # rows of sky() over the canvas: as far as a window goes up


def sky(p, *tones, void=None, sun=None, clouds=()):
    """A sky where picture()'s p draws nothing (or in `void`), in place: tones, its (row of the canvas, grey 0-3) from the top
    down, the greys between two of them in a fine 8 x 8 weave. A dark roof before its dark half gets a white
    line. It is part of the picture, it scrolls with it; the rows over the canvas are p['around'] (window's).
    sun: (x, y, radius, its halo's radius) on the canvas, a white disc ringed in light grey, its glow taking up to
    1.5 greys off; clouds: (x, y, half width, half height) each, dark grey, light near the sun, lit below (03B)."""
    from scipy import ndimage
    bit = lambda n, k: n >> k & 1  # noqa: E731
    rows, cols = p['grey'].shape
    y, x = np.mgrid[-ABOVE:rows, :cols]
    weave = sum((bit(x ^ y, k) * 2 + bit(y, k)) << 2 * (2 - k) for k in range(3))
    level = np.interp(y, *zip(*tones))
    if sun:
        cx, cy, r, halo = sun
        far = np.hypot(x - cx, y - cy)
        level = level - 1.5 * (1 - np.clip((far - r) / (halo - r), 0, 1)) ** 1.6
    g = np.clip(np.floor(level + (weave + .5) / 64), 0, 3).astype(np.uint8)
    if sun:
        g[far <= r + 1.3], g[far <= r] = 1, 0
    if clouds:
        c = np.zeros(g.shape, bool)
        for a, b, w, h in clouds:                      # (a ripple along each: not one plain lens)
            c |= ((x - a) / w) ** 2 + ((y - b) / h) ** 2 * (1 + .5 * np.sin(x / 5. + a)) <= 1
        g[c] = np.where(far[c] < 36, 1, 2) if sun else 2
        if sun:
            g[np.roll(c, 1, 0) & ~c & (far < 58) & (far > r)] = 0
    p['around'] = np.stack([np.packbits(g[:ABOVE] >> k & 1, axis=1) for k in (0, 1)])
    void = (p['rgb'] == 255).all(2) if void is None else void                    # (a white texel is at most 248)
    g = np.where(void & (p['grey'] == 0), g[ABOVE:], p['grey']).astype(np.uint8)
    p['void'] = void & (p['grey'] == 0)
    g[void & ((g >= 2) if sun else (level[ABOVE:] > 1.5)) & ndimage.binary_dilation(~void & (p['grey'] >= 2))] = 0
    repaint(p, g, p['canvas'][0])


def glitter(p, sun, x, y, w, h):
    """A low sun's halo twinkling (sky's sun): the four phases of white dashes the scene player draws over the
    window, as the still water's glints (igros_scene.water_record), 14 a phase, none on a cloud or a rock."""
    cx, cy, r, _ = sun
    pts = []
    for b in range(max(0, y), min(len(p['grey']), y + h)):
        for a in range(x, x + w, 2):
            if r + 2 < np.hypot(a + .5 - cx, b - cy) < r + 17 and p['void'][b, a:a + 2].all() and set(p['grey'][b, a:a + 2]) == {0, 1}:
                pts.append((a - x, b - y))
    kept = []
    for a, b in [pts[i] for i in np.random.default_rng(3).permutation(len(pts))]:       # apart from each other
        if all(abs(a - c) + abs(b - d) > 4 for c, d in kept):
            kept.append((a, b))
    return [kept[k:56:4] for k in range(4)]


def indoors(grey, blank):
    """An indoor scene's greys on black instead of white: black where the source draws nothing
    (`blank`: the black foot added under a floor to end it on white goes with it), and a light
    grey line around what it draws (the user, 2026-12-28)."""
    from scipy import ndimage
    parts, _ = ndimage.label(blank)
    wide = np.isin(parts, np.nonzero(np.bincount(parts.ravel()) > 400)[0]) & blank    # not a gap inside the room
    g = np.where(blank, 3, grey).astype(np.uint8)
    g[~blank & ndimage.binary_dilation(wide, np.ones((3, 3)))] = 1
    return g


def window(planes, x, y, w, h=100, around=0):
    """The planes' window: h rows from y, w / 8 byte columns from x (both on byte columns),
    blank outside the canvas (the grey `around`: scenestudio.scene_picture's, or
    sky()'s rows over it), as the scene set stores it before packing."""
    if x % 8 or w % 8:
        raise ValueError('window: x and w on byte columns (multiples of 8)')
    out = np.zeros((planes.shape[0], h, w // 8), np.uint8)
    above = around if isinstance(around, np.ndarray) else None
    out[:2] = 255 if above is None and around else 0
    rows = planes.shape[1]
    for j in range(w // 8):
        c = x // 8 + j
        if 0 <= c < planes.shape[2]:
            for r in range(h):
                if 0 <= y + r < rows:
                    out[:, r, j] = planes[:, y + r, c]
                elif above is not None and y + r < 0:
                    out[:2, r, j] = above[:, y + r, c]
    return out
