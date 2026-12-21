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
secondary (S1..) or a run along a wall (L1..); the record's outline decision gives each
object its own ring style among STYLES (the user: « contour à 50 % », « en gris plein
plutôt que pointillé », « que les stratégies de contours primaire et secondaire soient
paramétrables », then « qu'on puisse proposer un détourage pour chacun… tous les P, tous
les C, P1, P2, P3, P4 » -- S here for secondaire); proposed white for P, light grey for S, none for L. An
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


FLOOR_REACH = 8          # an object rises at most this many levels above the floor around it
EDGE = .05               # a polygon lying this close to the grid's edge plane is the wall itself
WIDEST = 6               # an object over more tiles is a dais or a wall run, not furniture
MAIN = 3                 # an object this many levels tall, or over two tiles, is proposed main
# A ring's style: a solid grey (0 white .. 3 black), the inverse of the grey under it (strong:
# white on the dark greys, black on the light ones; soft: light grey / dark grey), dotted
# (white on every other ring pixel), or one side only, in white (under: the pixels just
# below it; right: just right of it) -- the user's list, 2026-12-21.
STYLES = ('white', 'light', 'dark', 'black', 'inverse', 'soft', 'dotted', 'under', 'right')
PROPOSED = {1: 'white', 2: 'light', 0: None}      # the style proposed per level found
LETTERS = {1: 'P', 2: 'S', 0: 'L'}                 # names: P main, S secondary, L wall runs


def objects(polys, top, nx, nz):
    """The furniture: polygons standing over the floor of their tile (its lowest top around,
    by more than half a level and at most FLOOR_REACH; not a face lying in the grid's edge
    plane, a wall: a vase against it stays), joined by shared vertices, an object over more
    than WIDEST tiles left out. [(key 'x.z' of its middle tile, polygon indices, tiles, levels
    tall, proposed level: 1 main, 2 secondary, 0 a thin run along a wall)]."""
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
        if near and min(near) + .5 < h.max() <= min(near) + FLOOR_REACH and h.min() >= min(near) - .1:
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
        if tiles > WIDEST:
            continue
        key = '%d.%d' % (int(x.mean()), int(z.mean()))
        while key in keys:                         # two objects on one tile: the later one b, c...
            key += 'b'
        keys.add(key)
        tall = float(h.max() - h.min())
        ex, ez = x.max() - x.min(), z.max() - z.min()
        run = min(ex, ez) < .4 and max(ex, ez) >= 3       # a thin run along a wall: wainscot, not furniture
        out.append(dict(key=key, polys=g, tiles=tiles, tall=round(tall, 1),
                        level=0 if run else 1 if tall >= MAIN or tiles >= 2 else 2))
    return out


def render(disc, files, m, rot, trim=None, canvas=None, found=False):
    """(lum, diag, cidx, pal, (SC_OY, rows)) of map m's view rot at K x the TI's pixels, its
    trim in force, on a canvas that holds the whole trimmed map (the chapel's 320 x 212 at
    SC_OY 64 when it fits), or the canvas given. found adds a sixth: (labels, objects), each
    TI pixel's object (its index in objects(), -1 none: half its samples or more)."""
    saved = extract.MAP, extract.SOURCE_CAMERA, extract.SC_OY
    had = (m, 'trim') in extract.OVERRIDE
    old = extract.OVERRIDE.get((m, 'trim'))
    try:
        extract.MAP, extract.SOURCE_CAMERA = m, True
        extract.OVERRIDE[(m, 'trim')] = dict(trim, view=rot) if trim else None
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
        ys = []
        for v, *_ in polys:                 # the view's rows (opening_assets' crop assert)
            x, z, h = v[:, 0] / 28, v[:, 2] / 28, -v[:, 1] / 12
            u, w = ((x, z), (nz - z, x), (nx - x, nz - z), (z, nx - x))[rot]
            ys.append((u + w) * 6 - h * 6)
        ys = np.concatenate(ys)
        oy = max(64, int(np.ceil(-ys.min())) + 4)
        rows = max(212, -(-(oy + int(np.ceil(ys.max())) + 8) // 4) * 4)
        if canvas:
            oy, rows = canvas
        extract.SC_OY = oy
        out = extract.render(polys, tex, pal, rot, nx, nz, rows, return_depth=True, return_index=True,
                             return_poly=found)
        lum, diag, cidx = out[0], out[1], out[4]
        if found:
            K = extract.K
            objs = objects(polys, extract.terrain(mesh, nx, nz)[1], nx, nz)
            of = np.full(len(polys) + 1, -1, np.int16)
            for k, o in enumerate(objs):
                of[o['polys']] = k
            lab = of[out[5]].reshape(rows, K, 320, K)        # pid -1 reads of[-1], no object
            labels = np.full((rows, 320), -1, np.int16)
            for k in range(len(objs)):
                labels[(lab == k).mean((1, 3)) >= .5] = k
            named(labels, objs)
    finally:
        extract.MAP, extract.SOURCE_CAMERA, extract.SC_OY = saved
        if had:
            extract.OVERRIDE[(m, 'trim')] = old
        else:
            extract.OVERRIDE.pop((m, 'trim'), None)
    if found:
        return lum, diag, cidx, pal, (oy, rows), (labels, objs)
    return lum, diag, cidx, pal, (oy, rows)


def named(labels, objs):
    """Each object's name and where it shows: P1, P2.. (proposed main), S1.. (secondary),
    L1.. (a run along a wall), numbered left to right by the middle of its pixels on the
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
    key -> one of STYLES) a one-pixel ring, on the pixels next to it that are not its own."""
    if not value:
        return g
    g = g.copy()
    odd = (np.add.outer(np.arange(g.shape[0]), np.arange(g.shape[1])) & 1).astype(bool)
    for k, o in enumerate(objs):
        st = value.get('objects', {}).get(o['key'])
        if not st:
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


def picture(lum, diag, cidx, pal, canvas, found=None, outlined=None):
    """The whole canvas: grey levels (0 white .. 3 black), the source colours unlit (the PS1
    reference the Studio shows), and the six planes; outlined (an outline decision) draws the
    furniture's rings on the greys, found being render()'s sixth."""
    K = extract.K
    H = lum.shape[0] // K
    small = lum.reshape(H, K, 320, K).mean((1, 3))
    bg = (lum == extract.BG).reshape(H, K, 320, K).mean((1, 3)) > .5
    q = np.percentile(small[~bg], GREYS)
    g = np.where(small > q[2], 0, np.where(small > q[1], 1, np.where(small > q[0], 2, 3))).astype(np.uint8)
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


def window(planes, x, y, w):
    """The planes' window: 100 rows from y, w / 8 byte columns from x (both on byte columns),
    blank outside the canvas, as the scene set stores it before packing."""
    if x % 8 or w % 8:
        raise ValueError('window: x and w on byte columns (multiples of 8)')
    out = np.zeros((planes.shape[0], 100, w // 8), np.uint8)
    rows = planes.shape[1]
    for j in range(w // 8):
        c = x // 8 + j
        if 0 <= c < planes.shape[2]:
            for r in range(100):
                if 0 <= y + r < rows:
                    out[:, r, j] = planes[:, y + r, c]
    return out
