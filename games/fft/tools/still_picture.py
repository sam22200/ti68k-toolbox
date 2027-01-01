#!/usr/bin/env python3
"""A scene's still picture and its narration: the scene player's NARRATE step after the PLAY (campaign/scene.c).

059, Chapter I's last scene: the burning fort, EVENT/END1.BIN (256x240, 15-bit colour, no header). The user's pick
of fifteen (2026-12-31): number 9, the medium frame, in grain, the ruins two greys down; the rows under the text
go dark. It comes through white, as the PS1's does after the last blast, and leaves to black.

usage: still_picture.py SCENE OUT.png      (local output, never committed)"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parents[1]
CAPTION, WHITE = 2, 8                              # scene.c: the text under the picture; in through white
TEXT_ROWS = 74                                     # scene.c CAPTION_Y
STILLS = {'059': dict(file='EVENT/END1.BIN', size=(256, 240), frame=(20, 16, 212, 136), event=90, message=4,
                      ruins=(71, 64, 101.5, 84, 80.5, 78.5))}     # the walls: x, y, right, then left of 84 down to 80.5, else 78.5


def grain(g):
    """Floyd-Steinberg to four greys, 0 black .. 3 white."""
    v, out = np.clip(g, 0, 1) * 3, np.zeros(g.shape, int)
    h, w = v.shape
    for y in range(h):
        for x in range(w):
            k = int(np.clip(round(v[y, x]), 0, 3))
            out[y, x], e = k, (v[y, x] - k) * .85
            for dx, dy, f in ((1, 0, 7), (-1, 1, 3), (0, 1, 5), (1, 1, 1)):
                if 0 <= x + dx < w and y + dy < h:
                    v[y + dy, x + dx] += e * f / 16
    return out


def picture(sid):
    """The screen, 100 x 160: 0 white .. 3 black."""
    import core_audit
    import extract
    from PIL import Image
    from scipy import ndimage as nd
    s = STILLS[sid]
    disc, files = extract.disc_files(str(core_audit.DEFAULT_DISC))
    w, h = s['size']
    q = np.frombuffer(disc.read(*files[s['file']]), '<u2')[:w * h].reshape(h, w)
    x0, y0, x1, y1 = s['frame']
    rgb = [np.asarray(Image.fromarray((((q >> b & 31) / 31)[y0:y1, x0:x1] * 255).astype(np.uint8)).resize((160, 100), Image.LANCZOS), float) / 255
           for b in (0, 5, 10)]
    lum = rgb[0] * .55 + rgb[1] * .42 + rgb[2] * .12                # fire is red and yellow: plain luminance sinks it
    g = np.clip(lum / np.percentile(lum, 99.5), 0, 1)
    out = grain(np.clip(g + 1.1 * (g - nd.gaussian_filter(g, 1.3)), 0, 1) ** .9 * 1.08)
    # the walls in front of the blaze: darker than what is around them
    k, (yy, xx) = 160 / (x1 - x0), np.mgrid[0:100, 0:160]
    a, b, c, mid, left, right = s['ruins']
    x, y = x0 + xx / k, y0 + yy / k
    box = (x > a) & (x < c) & (y > b) & (y < np.where(x < mid, left, right))
    around = nd.gaussian_filter(nd.maximum_filter(lum, int(7 * k)), 2 * k)

    def big(m):
        lab, n = nd.label(m, np.ones((3, 3)))
        return np.isin(lab, 1 + np.flatnonzero(nd.sum(m, lab, range(1, n + 1)) >= 9 * k * k))
    out[big(box & (lum < around * .80))] = np.minimum(out[big(box & (lum < around * .80))], 1)
    out[big(box & (lum < around * .66))] = 0
    out[TEXT_ROWS - 3:] = np.maximum(out[TEXT_ROWS - 3:] - 1, 0)
    out[TEXT_ROWS - 1:] = 0
    return 3 - out


def step(sid):
    """[the NARRATE step], [] for a scene without a still."""
    if sid not in STILLS:
        return []
    import extract
    import prologue
    import scenes
    import scenestudio
    g, s = picture(sid), STILLS[sid]
    planes = b''.join(np.packbits(g >> b & 1, axis=1).tobytes() for b in (0, 1)) + bytes(8000)
    adv = (HERE / 'campaign/data/ffcu.bin').read_bytes()[:95]
    text = scenestudio.line_text(s['event'], s['message'])[1]
    rows = [r for part in text.replace('. ', '.\n').split('\n') for r in prologue.wrap(part, adv)]
    beat = bytes(4) + b'\0' + '\n'.join(rows).encode('ascii') + b'\0'
    return [(scenes.NARRATE, CAPTION | WHITE, [extract.zx0pack.pack(planes), 20, scenes.beat_block([beat])])]


if __name__ == '__main__':
    from PIL import Image
    sys.path[:0] = [str(HERE / 'studio')]
    Image.fromarray(np.array([255, 170, 85, 0], np.uint8)[picture(sys.argv[1])]).save(sys.argv[2])
    print(len(step(sys.argv[1])[0][2][0]), 'bytes')
