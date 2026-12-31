#!/usr/bin/env python3
"""The scenery a view's window cuts above it, as one full sprite for the fall from the sky (the user, 2026-12-31:
Orbonne's roof): its map's canvas is 192 rows and its tower stands a hundred rows higher. Drawn only while the
camera comes down (mapcold.inc sky_art): no unit, no tile and no depth up there. band_views.with_head is the
other way, for a view the player's own camera climbs in: raw rows 320 wide, 64 at most.
The bank: rows, the camera's start column / 2, then per row from the top its first word column, its count of words, the
light words, the dark ones.
usage: sky_art.py MAP ROT OUT [PNG]
"""
from pathlib import Path
import sys

import numpy as np

HERE = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(HERE / 'studio'), str(HERE / 'tools')]
MARGIN = 128                                    # rows added above the canvas: more than any tower
SCREEN = 160


def scenery(m, rot):
    """The greys above view rot's window (0 where nothing stands), in the record's look."""
    import build
    import look
    import mapstudio as ms
    params = look.normal(ms.decision(m, 'look'))
    levels = look.thresholds(m, params['percentiles'], params['thresholds'])      # the shipped views' own
    top = build.planes(m, rot, params)[1]['top']
    real, g = ms.geometry, ms.geometry(m)
    tall = dict(g, oy=g['oy'] + MARGIN, sc_h=g['sc_h'] + MARGIN, polyset=f'{look._polyset(m)}+{MARGIN}')
    ms.geometry = lambda n, *a, **k: tall if n == m else real(n, *a, **k)
    try:
        k = look.kit(m, rot)
        grey = look.render(dict(k, top=0, rows=len(k['small'])), params, levels)[0]
        lit = look.base(m, rot)['diag'][:, ::-1] >= 0
    finally:
        ms.geometry = real
    n = MARGIN + top
    out = np.pad(lit, 1)
    edge = lit & ~(out[:-2, 1:-1] & out[1:-1, :-2] & out[1:-1, 2:])      # its outline against the white, black
    return np.where(edge, 3, np.where(lit, grey, 0))[:n].astype(np.uint8), lit[:n]


def bank(m, rot, png=None):
    grey, lit = scenery(m, rot)
    first = int(np.flatnonzero(lit.any(1))[0])
    assert first, 'taller than MARGIN'
    grey, lit = grey[first:], lit[first:]
    x = np.flatnonzero(lit.any(0))
    start = max(0, min(320 - SCREEN, int(x[0] + x[-1] + 1) // 2 - SCREEN // 2)) & ~1
    out = bytearray((len(grey), start // 2))
    for g, l in zip(grey, lit):
        w = np.flatnonzero(l.reshape(-1, 16).any(1))
        a, b = (int(w[0]), int(w[-1]) + 1) if len(w) else (0, 0)
        out += bytes((a, b - a)) + np.packbits(g[16 * a:16 * b] & 1).tobytes() + np.packbits(g[16 * a:16 * b] >> 1).tobytes()
    if png:
        from PIL import Image
        Image.fromarray(np.array([255, 170, 85, 0], np.uint8)[grey]).resize((960, 3 * len(grey)), 0).save(png)
    return bytes(out)


if __name__ == '__main__':
    data = bank(int(sys.argv[1]), int(sys.argv[2]), *sys.argv[4:5])
    Path(sys.argv[3]).write_bytes(data)
    print(f'sky art: map {sys.argv[1]} view {sys.argv[2]}: {data[0]} rows from column {2 * data[1]}, {len(data)} bytes')
