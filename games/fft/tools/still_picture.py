#!/usr/bin/env python3
"""A scene's still picture and its narration: the scene player's NARRATE step after the PLAY (campaign/scene.c).

059, Chapter I's last scene: the burning fort, EVENT/END1.BIN (256x240, 15-bit colour, no header). The user's pick
of fifteen (2026-12-31): number 9, the medium frame, in grain, the ruins two greys down; the rows under the text
go dark. It comes through white, as the PS1's does after the last blast, and leaves to black. Its flames move (the user,
2027-01-01), up and to the right as its streaks go, drawn live: two masks and two tiles of noise behind the picture (scene.c draw_flames).

usage: still_picture.py SCENE OUT.png      (local output, never committed)"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parents[1]
CAPTION, WHITE, FLAMES = 2, 8, 16                  # scene.c: the text under the picture; in through white; the flames move
TEXT_ROWS = 74                                     # scene.c CAPTION_Y
FLAME_H, FLAME_PLANE, FLAME_TILE = 72, 2960, 218   # scene.c's: 148 rows of 20 bytes, for the room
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
    """The screen, 100 x 160: 0 white .. 3 black; its burning sky, the blaze round the fort and the flames' points, masks."""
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
    burning = (nd.gaussian_filter(rgb[0] - rgb[2], 1.2) > .22) & (yy < FLAME_H)
    burning &= ~nd.binary_dilation(box & (out <= 1), iterations=1)
    bright = nd.gaussian_filter(lum, 2.2)
    lab, n = nd.label(burning)
    burning = np.isin(lab, 1 + np.flatnonzero(nd.sum(burning, lab, range(1, n + 1)) >= 40))
    burning &= (out > 0) | (yy < 50) | (xx > 84)   # the hill's black
    lit = burning.copy()
    lab, n = nd.label(burning & (bright > .5 * bright.max()) & (yy < 62))
    blaze = lab == np.bincount(lab[lab > 0]).argmax()
    # what the wind brings there burns too: no wall, no hill smeared over the fire
    for dx, dy in ((2, 1), (4, 2)):
        burning[:-dy, dx:] &= lit[dy:, :-dx]
    burning[:, :4] = False
    # the points the flames end in, at the right: the wind drops there and they climb, a little over their edge too
    far = ((xx - 68) * 2 - (yy - 45)) / 5 ** .5 + 22 * ragged(7, 1.3)
    glow = np.roll(nd.gaussian_filter(lum, (3, 1.5)), -3, 0) > (.30 + .12 * ragged(9, 1.2)) * bright.max()
    tips = burning & (far > 38) & (yy < 50) & glow
    return 3 - out, burning & ~tips, blaze & ~tips, tips


def ragged(seed, soft):
    from scipy import ndimage as nd
    a = nd.gaussian_filter(np.random.default_rng(seed).random((100, 160)) - .5, soft)
    return a / abs(a).max()


def noise(seed, along, across, share, wind=(2, 1)):
    """A tile of clumps lying along the wind, 32 x 64, `share` of it set: it repeats 64 rows down, and 32 pixels on
    and 13 rows up. FLAME_TILE rows of it, 4 bytes each."""
    from scipy import signal
    white = np.random.default_rng(seed).random((64, 32))
    y, x = np.mgrid[0:256, 0:160]
    white = white[(y + 13 * (x // 32)) % 64, x % 32]
    v, u = np.mgrid[-16:17, -16:17]
    (dx, dy), size = wind, (wind[0] ** 2 + wind[1] ** 2) ** .5
    a, c = (dx * u - dy * v) / size, (dy * u + dx * v) / size
    soft = signal.fftconvolve(white - .5, np.exp(-(a / along) ** 2 / 2 - (c / across) ** 2 / 2), 'same')
    tile = soft[38:102, 64:96]                     # column 2's, 26 rows up: row 0 of the tile
    return np.packbits((tile > np.quantile(tile, 1 - share))[np.arange(FLAME_TILE) % 64], axis=1).tobytes()


def step(sid):
    """[the NARRATE step], [] for a scene without a still."""
    if sid not in STILLS:
        return []
    import extract
    import prologue
    import scenes
    import scenestudio
    (g, burning, blaze, tips), s = picture(sid), STILLS[sid]
    plane = [np.packbits(p, axis=1).tobytes() for p in (g & 1, g >> 1, burning[:FLAME_H], blaze[:FLAME_H])]
    plane = [plane[0] + np.packbits(tips[:FLAME_H, 64:], axis=1).tobytes(), plane[1], plane[2] + plane[3], b'', b'', noise(5, 2.2, .9, .42) + noise(6, 3.4, .8, .32) + noise(8, 3., .75, .30, (1, 2))]
    planes = b''.join(p.ljust(FLAME_PLANE, b'\0') for p in plane)
    adv = (HERE / 'campaign/data/ffcu.bin').read_bytes()[:95]
    text = scenestudio.line_text(s['event'], s['message'])[1]
    rows = [r for part in text.replace('. ', '.\n').split('\n') for r in prologue.wrap(part, adv)]
    beat = bytes(4) + b'\0' + '\n'.join(rows).encode('ascii') + b'\0'
    return [(scenes.NARRATE, CAPTION | WHITE | FLAMES, [extract.zx0pack.pack(planes), 20 | 6 << 8, scenes.beat_block([beat])])]


if __name__ == '__main__':
    from PIL import Image
    sys.path[:0] = [str(HERE / 'studio')]
    Image.fromarray(np.array([255, 170, 85, 0], np.uint8)[picture(sys.argv[1])[0]]).save(sys.argv[2])
    print(len(step(sys.argv[1])[0][2][0]), 'bytes')
