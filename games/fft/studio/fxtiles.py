"""The effects' animations for the 3DS Studio (user 2026-12-12: "une présentation des effets
avec des tuiles animées pour voir en direct l'effet avant de cliquer, 3x3 sur l'écran").

Each catalogue effect's review GIF (x/studio-review, 480x352: the TI's 160x100 at 3x over a
caption) becomes one file the console plays: the 160x100 screen in the TI's four greys, every
frame, XOR'd with the frame before and run-length coded (an effect changes few pixels a frame:
~10x smaller than raw). The file also names the busiest TILE_W x TILE_H window, the grid
tile's crop; the top screen shows the whole 160x100.

    FXA1  u16 w, h, frames, ms a frame, crop x, crop y, tile w, tile h   (little-endian)
    then per frame: u32 bytes, the bytes: 2 bits a pixel (0 white .. 3 black), 4 pixels a
    byte (first pixel in the top bits), rows of w / 4 bytes, XOR'd with the previous frame
    (the first with zeros), coded as runs: c < 128: c + 1 literal bytes follow; c >= 128:
    c - 126 zero bytes.

The files are made from Square-derived pictures: they live under x/ (never committed) and go
to the console's SD once (`studio/fx/ID.fxa`), the same for every map.
"""
from pathlib import Path

import numpy as np

import effects as fx

W, H = 160, 100
TILE_W, TILE_H = 104, 58                 # the grid's tile: three across the bottom screen
FFT = Path(__file__).resolve().parent.parent
OUT = FFT / 'x/studio-review/fxa'
GREYS = np.array([255, 170, 85, 0])


def frames(gif):
    """The GIF's frames as 160x100 arrays of 0..3 (0 white)."""
    from PIL import Image, ImageSequence
    out = []
    for im in ImageSequence.Iterator(Image.open(gif)):
        a = np.asarray(im.convert('L'), dtype=np.int16)[1:3 * H:3, 1:3 * W:3]     # each 3x3 block's middle
        out.append(np.abs(a[..., None] - GREYS).argmin(-1).astype(np.uint8))
    return out


def crop(fr):
    """The TILE_W x TILE_H window where the effect moves most (pixels changed over the loop),
    on even x so a byte boundary is kept for the console's blit."""
    return crop_weights(sum((a != b).astype(np.int32) for a, b in zip(fr, fr[1:] + fr[:1])))


def crop_weights(ch):
    """The TILE_W x TILE_H window of the largest sum of `ch` (160x100), x even."""
    c = np.pad(ch.cumsum(0).cumsum(1), ((1, 0), (1, 0)))
    s = c[TILE_H:, TILE_W:] - c[:-TILE_H, TILE_W:] - c[TILE_H:, :-TILE_W] + c[:-TILE_H, :-TILE_W]
    s = s[:, ::2]
    y, x = np.unravel_index(int(s.argmax()), s.shape) if s.max() > 0 else ((H - TILE_H) // 2, (W - TILE_W) // 4)
    return int(x) * 2, int(y)


def pack(a):
    """h x w of 0..3 (160x100: 4000 bytes) -> four pixels a byte, first in the top bits."""
    q = a.reshape(a.shape[0], a.shape[1] // 4, 4).astype(np.uint8)
    return (q[..., 0] << 6 | q[..., 1] << 4 | q[..., 2] << 2 | q[..., 3]).tobytes()


def rle(b):
    out, i, n = bytearray(), 0, len(b)
    while i < n:
        j = i
        while j < n and b[j] == 0 and j - i < 129:
            j += 1
        if j - i >= 2:                           # a run of 2..129 zeros
            out.append(126 + (j - i))
            i = j
            continue
        j = i                                    # literals up to the next run of two zeros
        while j < n and j - i < 128 and not (b[j] == 0 and j + 1 < n and b[j + 1] == 0):
            j += 1
        if j == i:                               # a lone zero at the end
            j = i + 1
        out.append(j - i - 1)
        out += b[i:j]
        i = j
    return bytes(out)


def unrle(b):
    out, i = bytearray(), 0
    while i < len(b):
        c = b[i]
        i += 1
        if c < 128:
            out += b[i:i + c + 1]
            i += c + 1
        else:
            out += bytes(c - 126)
    return bytes(out)


def encode(fr, ms_frame=70, at=None):
    h, w = fr[0].shape                   # 160x100, or a preview's whole view (fxprev.film)
    x, y = at or crop(fr)
    head = b'FXA1' + np.array([w, h, len(fr), ms_frame, x, y, min(TILE_W, w), min(TILE_H, h)], '<u2').tobytes()
    body, prev = bytearray(), bytes(w * h // 4)
    for a in fr:
        cur = pack(a)
        d = rle(bytes(p ^ q for p, q in zip(cur, prev)))
        body += len(d).to_bytes(4, 'little') + d
        prev = cur
    return head + bytes(body)


def decode(data):
    """The frames back (for the tests): list of 160x100 arrays of 0..3, and the crop."""
    w, h, n, ms_frame, x, y, tw, th = np.frombuffer(data[4:20], '<u2')
    out, prev, i = [], bytes(w * h // 4), 20
    for _ in range(n):
        k = int.from_bytes(data[i:i + 4], 'little')
        cur = bytes(p ^ q for p, q in zip(unrle(data[i + 4:i + 4 + k]), prev))
        i += 4 + k
        q = np.frombuffer(cur, np.uint8).reshape(h, w // 4)
        out.append(np.stack([q >> 6, q >> 4 & 3, q >> 2 & 3, q & 3], -1).reshape(h, w))
        prev = cur
    return out, (int(x), int(y))


def set_id(ids):
    """A duo or trio's animation: its effects' ids joined ('28d-24d')."""
    return '-'.join(ids)


def build(ids=None):
    """Every effect's file under x/studio-review/fxa (only those whose GIF is newer), each
    water duo or trio's (effects.WATER_SETS, drawn by x/studio-review/water10/combos.py) and
    each weather set's (effects.SKY_SETS: the game's own frames on Gariland, filmed by
    check_capacity_render.py --film, x/studio-review/terrain/combos/film.sh)."""
    OUT.mkdir(parents=True, exist_ok=True)
    made = []
    every = [(e[0], e[7]) for lst in fx.MENUS.values() for e in lst] + \
        [(set_id(w), 'water10/combos/%s.gif' % set_id(w)) for _, w, _ in fx.WATER_SETS] + \
        [(set_id(w), 'terrain/combos/%s.gif' % set_id(w)) for _, w, _ in fx.SKY_SETS]
    for key, path in every:
        if ids and key not in ids:
            continue
        gif, f = FFT / 'x/studio-review' / path, OUT / ('%s.fxa' % key)
        if not gif.exists() or (f.exists() and f.stat().st_mtime >= gif.stat().st_mtime):
            continue
        f.write_bytes(encode(frames(gif)))
        made.append(key)
    return made


if __name__ == '__main__':
    import sys
    print(build(sys.argv[1:] or None))
