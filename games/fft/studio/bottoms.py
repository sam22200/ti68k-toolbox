"""The water bottoms baked into a map's views (0 cycles in the battle, the glints play over them):
the effects 2 pebbles, 8 dithered depth, 30 depth and pebbles, 32 pebbles under the caustics,
drawn exactly as the water mock-ups the Studio presents (x/studio-review/water10/water10.py p02,
p08, p30, p32; user 2026-12-27: "galets est mal rendu", nothing drew it since the underlayers
went, 2026-12-18). Computed from canvas coordinates on the ground plane: the same on every map."""
import numpy as np

PEBBLES, DEPTH = ('2', '30', '32'), ('8', '30')


def _bayer(y, x, level):
    """2x2 ordered dither: True on `level` of 4 pixels."""
    return np.array([[0, 2], [3, 1]])[y % 2, x % 2] < level


def _pebbles(y, x, cell=11.0, jitter=0.8):
    """Round stones of several sizes on sand: dark outlines, some darker stones, a white top, a
    shadow at the bottom right, a few grains between them."""
    a, b = y + x / 2.0, y - x / 2.0                    # the ground plane (isometric 2:1)
    gi, gj = np.floor(a / cell).astype(int), np.floor(b / cell).astype(int)
    d1 = np.full(a.shape, 1e9)
    idv, ca, cb = np.zeros(a.shape, int), np.zeros(a.shape), np.zeros(a.shape)
    for di in (-1, 0, 1):
        for dj in (-1, 0, 1):
            ci, cj = gi + di, gj + dj
            h = (ci * 73856093 ^ cj * 19349663) & 0xFFFF
            pa = (ci + 0.5 + jitter * (((h * 37) % 1000) / 1000 - .5)) * cell
            pb = (cj + 0.5 + jitter * (((h * 91) % 1000) / 1000 - .5)) * cell
            d = np.hypot(a - pa, b - pb)
            near = d < d1
            idv, ca, cb, d1 = (np.where(near, n, o) for n, o in ((h, idv), (pa, ca), (pb, cb), (d, d1)))
    sy, sx = y - (ca + cb) / 2.0, x - (ca - cb)        # a pixel's offset from its stone's centre
    r = cell * (0.30 + 0.12 * ((idv % 7) / 6.0))
    stone = d1 < r
    edge = stone & (d1 >= r - 1.3)
    dark = stone & (idv % 4 == 0)
    g = np.ones(y.shape, np.uint8)
    g[dark & _bayer(y, x, 2)] = 2
    g[stone & ~edge & ((2 * sy + sx) > 2.5)] = 2
    g[edge] = 2
    g[stone & ~edge & ((2 * sy + sx) < -1.5) & ~dark] = 0
    g[~stone & ((x * 7 + y * 13) % 23 == 0)] = 2
    return g


def paint(g, wet, ids, top):
    """The bottom of the water effects `ids` on g's wet pixels (view rows from canvas row `top`),
    in place; nothing when none of them has one."""
    from scipy import ndimage
    pebbles, depth = any(i in PEBBLES for i in ids), any(i in DEPTH for i in ids)
    if not (pebbles or depth):
        return
    y, x = np.mgrid[top:top + g.shape[0], 0:g.shape[1]]
    w = _pebbles(y, x) if pebbles else np.ones(g.shape, np.uint8)
    if depth:
        d = ndimage.distance_transform_edt(wet)
        if pebbles:
            w[(d > 6) & (w == 0)] = 1
        for deep, level in ((5, 1), (8, 2), (11, 4)) if pebbles else ((3, 1), (5, 2), (8, 3), (11, 4)):
            w[(d > deep) & (w == 1) & _bayer(y, x, level)] = 2
    g[wet] = w[wet]
