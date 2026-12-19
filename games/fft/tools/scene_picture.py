#!/usr/bin/env python3
"""A story scene's picture as the scene player reads it (campaign/scene.c, a STORY step):
one view of the scene map from the source camera, cut to a window of 100 rows.

The recipe is the shipped chapel's (opening_assets.py, ffoch), shared with the Scene Studio
(studio/scenes.py), whose rip of the chapel gives ffoch back byte for byte:
- the map's shipped polygons (extract.shipped_polygons) under the scene's trim (the walls on
  the camera's side, everything above a height: extract.trimmed);
- four greys at the light's 25th, 55th and 82nd percentiles of the drawn pixels;
- under them, two depth layers a byte column at a time: the frontmost view diagonal of its 8
  pixels and which pixels are at it, then the same once those are removed (the scene player
  hides an actor's pixels behind them).
Planes: colour 1, colour 2, depth, mask, depth, mask, each a canvas row x 40 bytes; the
window keeps 100 rows of w / 8 byte columns, blank outside the canvas.

A shipped scene's view, trim and window are its Studio record's decisions
(manifest/scenes/SSS.json, committed when the scene ships): the generators `from-iso` runs
read them here, so whatever the Studio rips is what the extractor rebuilds from the disc.
"""
import json
import struct
from pathlib import Path

import numpy as np

import extract

GREYS = (25, 55, 82)
LAYERS = 2
RECORDS = Path(__file__).resolve().parent.parent / 'manifest' / 'scenes'


def in_force(d):
    """A decision's value in force: a proposal leaves the previous value in force."""
    if d.get('state') == 'proposed':
        return (d.get('previous') or {}).get('value')
    return d.get('value')


def decisions(sid):
    """A committed scene record's map and decisions in force: (map, view, trim, frame)."""
    rec = json.loads((RECORDS / ('%s.json' % sid)).read_text())
    d = rec['decisions']
    return rec['map'], in_force(d['view']), in_force(d['trim']), in_force(d['frame'])


def render(disc, files, m, rot, trim=None, canvas=None):
    """(lum, diag, cidx, pal, (SC_OY, rows)) of map m's view rot at K x the TI's pixels, its
    trim in force, on a canvas that holds the whole trimmed map (the chapel's 320 x 212 at
    SC_OY 64 when it fits), or the canvas given."""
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
        lum, diag, _, _, cidx = extract.render(polys, tex, pal, rot, nx, nz, rows, return_depth=True,
                                              return_index=True)
    finally:
        extract.MAP, extract.SOURCE_CAMERA, extract.SC_OY = saved
        if had:
            extract.OVERRIDE[(m, 'trim')] = old
        else:
            extract.OVERRIDE.pop((m, 'trim'), None)
    return lum, diag, cidx, pal, (oy, rows)


def picture(lum, diag, cidx, pal, canvas):
    """The whole canvas: grey levels (0 white .. 3 black), the source colours unlit (the PS1
    reference the Studio shows), and the six planes."""
    K = extract.K
    H = lum.shape[0] // K
    small = lum.reshape(H, K, 320, K).mean((1, 3))
    bg = (lum == extract.BG).reshape(H, K, 320, K).mean((1, 3)) > .5
    q = np.percentile(small[~bg], GREYS)
    g = np.where(small > q[2], 0, np.where(small > q[1], 1, np.where(small > q[0], 2, 3))).astype(np.uint8)
    g[bg] = 0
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
