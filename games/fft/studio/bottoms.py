"""Baked water bottoms: what lies under a map's water, drawn into its views at rip time (0 cycles
in the battle; the glints and the drawn effects go over it). The patterns are the water mock-ups'
(x/studio-review/water10/water10.py: 02 pebbles, 04 the slabs the user picked at 7 px, 03c sand,
03d cobbles, 03e mosaic), computed from canvas coordinates on the ground plane, so a bottom is the
same on every map; only the water's shape differs. All keep the flat water's light grey as their
base (user 2026-12-18: the effects' draw does not read the water, so no effect changes), and
none keeps white or black (vis: the effects draw white glints and dark rings, drops and leaves;
reserving white for them took the effects' visibility on 072 from 43-73 % to 73-80 % of the
flat water's, user 2026-12-18 "sans blanc"). The order of BOTTOMS is the clients' (the kit's
two bits per bottom, lookkit.js, lookkit.h tones 5-9)."""
import numpy as np

# id -> French label (the Studio's menus)
BOTTOMS = {'galets': 'Galets', 'dalles': 'Dalles englouties', 'sable': 'Sable ridé',
           'paves': 'Pavés', 'mosaique': 'Mosaïque'}


def _grid(top, rows, W):
    y, x = np.mgrid[top:top + rows, 0:W]
    return y, x, y + x / 2.0, y - x / 2.0          # a, b: the ground plane (isometric 2:1)


def _bayer(y, x, level):
    """2x2 ordered dither: True on `level` of 4 pixels."""
    return np.array([[0, 2], [3, 1]])[y % 2, x % 2] < level


def _voronoi(a, b, cell, jitter=0.8):
    """(nearest stone's hash, distance to it, second distance, its centre a, b) of a jittered grid
    of stones in the ground plane."""
    gi, gj = np.floor(a / cell).astype(int), np.floor(b / cell).astype(int)
    d1 = np.full(a.shape, 1e9)
    d2 = np.full(a.shape, 1e9)
    idv = np.zeros(a.shape, int)
    ca = np.zeros(a.shape)
    cb = np.zeros(a.shape)
    for di in (-1, 0, 1):
        for dj in (-1, 0, 1):
            ci, cj = gi + di, gj + dj
            h = (ci * 73856093 ^ cj * 19349663) & 0xFFFF
            px = (ci + 0.5 + jitter * (((h * 37) % 1000) / 1000 - .5)) * cell
            py = (cj + 0.5 + jitter * (((h * 91) % 1000) / 1000 - .5)) * cell
            d = np.hypot(a - px, b - py)
            c = d < d1
            d2 = np.where(c, d1, np.minimum(d2, d))
            idv = np.where(c, h, idv)
            ca = np.where(c, px, ca)
            cb = np.where(c, py, cb)
            d1 = np.where(c, d, d1)
    return idv, d1, d2, ca, cb


def _pebbles(y, x, a, b):
    """Round stones of several sizes on sand: dark outlines, some darker stones, lit from the top
    left (a white top), a shadow at the bottom right, a few grains between them (water10 02)."""
    idv, d1, _, ca, cb = _voronoi(a, b, 11.0)
    sy, sx = y - (ca + cb) / 2.0, x - (ca - cb)
    r = 11.0 * (0.30 + 0.12 * ((idv % 7) / 6.0))
    inside = d1 < r
    edge = inside & (d1 >= r - 1.3)
    dark = inside & (idv % 4 == 0)
    hi = inside & ~edge & ((2 * sy + sx) < -1.5)
    lo = inside & ~edge & ((2 * sy + sx) > 2.5)
    sand = ~inside & ((((x * 7 + y * 13) % 23) == 0))
    g = np.ones(y.shape, np.uint8)
    g[dark & _bayer(y, x, 2)] = 2
    g[lo] = 2
    g[edge] = 2
    g[hi & ~dark] = 0
    g[sand] = 2
    return g


def _slabs(y, x, a, b, size=7.0, joint=1.0, crack_mod=9):
    """Sunken slabs in running bond: joints, a few cracks, three shades, a lit edge (water10 04,
    the 7-px slabs)."""
    sa = np.floor(a / size)
    bb = b + (size / 2) * (sa % 2)
    sb = np.floor(bb / size)
    join = ((a % size) < joint) | ((bb % size) < joint)
    crack = (((sa * 7 + sb * 13) % crack_mod) == 0) & (np.abs((a % size) - (bb % size)) < 0.7)
    shade = (sa * 5 + sb * 3) % 3
    lit = ((a % size) >= joint) & ((a % size) < joint + 1) & ((bb % size) >= joint)
    g = np.ones(y.shape, np.uint8)
    g[(shade == 1) & _bayer(y, x, 1)] = 2
    g[(shade == 2) & _bayer(y, x, 2)] = 2
    g[join | crack] = 2
    g[lit] = 0
    return g


def _sand(y, x, a, b):
    """Rippled sand: dark ridges, a white dithered crest beside each, scattered grains (water10 03c)."""
    ripple = (a * 0.8 + 2.2 * np.sin(b / 5.0)) % 5.0
    g = np.ones(y.shape, np.uint8)
    g[ripple < 1.0] = 2
    g[(ripple >= 1.0) & (ripple < 1.8) & _bayer(y, x, 2)] = 0
    g[((x * 11 + y * 7) % 37) == 0] = 2
    return g


def _cobbles(y, x, a, b):
    """Small cobbles, dark joints, some darker stones (water10 03d)."""
    idv, d1, d2, _, _ = _voronoi(a, b, 4.0)
    g = np.ones(y.shape, np.uint8)
    g[(idv % 3 == 1) & _bayer(y, x, 1)] = 2
    g[(idv % 5 == 0) & _bayer(y, x, 2)] = 2
    g[(d2 - d1) < 0.9] = 2
    return g


def _mosaic(y, x, a, b, size=12.0):
    """A tiled floor: alternate tiles dithered darker, a diamond in each with a white heart, dark
    joints (water10 03e)."""
    ma, mb = np.floor(a / size), np.floor(b / size)
    ua, ub = (a % size) - size / 2, (b % size) - size / 2
    r = np.abs(ua) + np.abs(ub)
    g = np.ones(y.shape, np.uint8)
    g[((ma + mb) % 2 == 0) & _bayer(y, x, 1)] = 2
    g[(r < 3.2) & (r > 2.0)] = 2
    g[r <= 1.0] = 0
    g[((a % size) < 1.0) | ((b % size) < 1.0)] = 2
    return g


_DRAW = {'galets': _pebbles, 'dalles': _slabs, 'sable': _sand, 'paves': _cobbles, 'mosaique': _mosaic}


def bottom(kind, top, rows, W):
    """The bottom `kind` on canvas rows top..top+rows of a view W wide, as greys 1 light .. 2 dark
    (the caller keeps the water's pixels): the drawing's white becomes the water's light grey, its
    black dark grey -- white and black stay the effects'."""
    y, x, a, b = _grid(top, rows, W)
    return np.clip(_DRAW[kind](y, x, a, b), 1, 2).astype(np.uint8)
