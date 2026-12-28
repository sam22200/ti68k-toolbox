"""Characters walking side by side in one GIF, and whether their eyes keep their place on the head
(skill fft-assets, faces-and-eyes.md): a still sheet shows neither a jump nor a frozen head."""
import numpy as np

import spritestudio as ss

STEPS = '9', '10', '11', '12', '13'
CYCLE = STEPS + STEPS[-2:0:-1]
ROWS = range(6, 10)                         # where a human's eyes are on the walk, the hats above left out
GREY = np.array([255, 170, 85, 0], np.uint8)


def _shift(t, ref):
    """(rows, columns) the head moved by since ref."""
    p = np.pad(t, 3, constant_values=-1)
    n = {(dy, dx): (p[4 + dy:10 + dy, 3 + dx:19 + dx] == ref[1:7]).sum() - abs(dy) - abs(dx)
         for dy in (-2, -1, 0, 1, 2) for dx in (-1, 0, 1)}
    return max(n, key=n.get)


def _eyes(t):
    """The black 1 x 2 cells inside the head: neither the outline nor a wider shadow."""
    b = np.pad(t, 2, constant_values=-1)
    halo = lambda y, x: b[y + 2, x + 2] < 0 or (b[y + 2, x + 2] == 0 and b[y + 1:y + 4, x + 1:x + 4].min() < 0)
    return {(y, x) for y in ROWS for x in range(2, 14) if (t[y:y + 2, x] == 3).all() and t[y - 1, x] < 3 and t[y + 2, x] < 3
            and (t[y:y + 2, [x - 1, x + 1]] < 3).all() and not any(halo(y, c) and halo(y + 1, c) for c in (x - 1, x + 1))}


def jumps(frames):
    """{step: the eyes' cells that are not the middle frame's, once the head's own bounce is taken off}."""
    want, out = _eyes(frames['10']), {}
    for p, t in frames.items():
        dy, dx = _shift(t, frames['10'])
        if (d := {(y - dy, x - dx) for y, x in _eyes(t)} ^ want):
            out[p] = sorted((int(y), int(x)) for y, x in d)
    return out


def _look(key):
    """The look to judge: Claude's proposal beside an approved look, unless touch-ups were drawn on that one."""
    r = ss.record(key)
    touched = any('pixels' in p for p in r.get('poses', {}).values())
    return ss.look_of(key) if touched or not r.get('look_claude') else ss.look_norm(r['look_claude']['value'])


def plate(keys, out, per_row=7):
    """Writes the GIF, a proposed look drawn as proposed; {key: its jumps}."""
    from PIL import Image, ImageDraw, ImageFont
    font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 13)
    drawn = {k: {p: ss.ti_frame(ss.person(k)['canonical'], p, _look(k))[0] for p in STEPS} for k in keys}

    def pic(t, z):
        return Image.fromarray(np.where(t < 0, 170, GREY[np.maximum(t, 0)]).astype(np.uint8)).resize((t.shape[1] * z, t.shape[0] * z), 0)
    film = []
    for p in CYCLE:
        im = Image.new('RGB', (150 * min(per_row, len(keys)), 196 * -(-len(keys) // per_row)), (170, 170, 170))
        d = ImageDraw.Draw(im)
        for n, k in enumerate(keys):
            x, y = n % per_row * 150, n // per_row * 196
            d.text((x + 6, y + 4), k.replace('fixed_', '').replace('_', ' '), fill=0, font=font)
            im.paste(pic(drawn[k][p], 6), (x + 6, y + 26))
            im.paste(pic(drawn[k][p], 2), (x + 110, y + 128))        # near its size on the calculator
        film.append(im)
    film[0].save(out, save_all=True, append_images=film[1:], duration=133, loop=0)
    return {k: jumps(f) for k, f in drawn.items()}
