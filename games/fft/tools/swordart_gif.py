#!/usr/bin/env python3
"""One effect, side by side: the PlayStation on Gariland and the TI on Gariland.

The decision sheet (`effect_review.py`) answers "does it read"; this answers
"is it the same effect". Left is the original filmed in a real battle by
`effect_film_ps1.py`, right is the TI carrier's own framebuffer with the bank
staged -- not a crop out of the sheet's GIF, which carries panel furniture and
captions that a crop gets subtly wrong.

    swordart_gif.py 171 --abil 0x0a3 --keep 0,1 --head 68 \
        --ps1 x/swordarts/e171/ps1 --out x/swordarts/e171-ps1-vs-ti.gif

The PS1 window is found by brightness: the original dims the whole screen for
a staged ability, so the frames far from the opening brightness ARE the effect.
"""
import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import effect_review as R  # noqa: E402


def ps1_window(frames, lo=0.75, hi=1.25):
    lum = [np.asarray(f.convert('L').resize((80, 60)), dtype=float).mean() for f in frames]
    rest = sum(lum[:5]) / 5.0
    off = [i for i, v in enumerate(lum) if v < rest * lo or v > rest * hi]
    if not off:
        return 0, len(frames) - 1
    return max(0, off[0] - 4), min(len(frames) - 1, off[-1] + 4)


def ti_window(frames):
    """The frames the effect is ON, and NOT every frame that differs.

    The carrier's camera eases for the whole film and the damage plates slide
    in afterwards, so "differs from frame 0" is true nearly everywhere: taking
    it whole gave 5..119 of 120 for a nine-image effect. Walk out from the
    BUSIEST frame instead, and stop where the difference falls below a third
    of it -- one contiguous block, which is what an effect is.
    """
    # ONLY THE TOP OF THE SCREEN. The damage plates and the unit cards slide
    # in along the bottom after the blow and they are the biggest change in
    # the whole film: taking the frame as a whole picked 98..103 of 120 for
    # Blastar Punch, which is the UI arriving, not the effect. An effect is
    # drawn above the victim's feet, so judge there.
    g = [np.asarray(f.convert('L'), dtype=float)[:int(f.height * 0.62)] for f in frames]
    d = [np.abs(x - g[0]).mean() for x in g]
    peak = int(np.argmax(d))
    thr = d[peak] / 3.0
    lo = hi = peak
    while lo > 0 and d[lo - 1] > thr:
        lo -= 1
    while hi < len(d) - 1 and d[hi + 1] > thr:
        hi += 1
    return max(0, lo - 2), min(len(frames) - 1, hi + 2)


def strip(a, b, n):
    return [a[min(i * len(a) // n, len(a) - 1)] for i in range(n)], \
           [b[min(i * len(b) // n, len(b) - 1)] for i in range(n)]


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('id', type=int)
    ap.add_argument('--abil', required=True)
    ap.add_argument('--keep', default=None)
    ap.add_argument('--scale', default=None)
    ap.add_argument('--fit', default=None)
    ap.add_argument('--head', type=int, default=82)
    ap.add_argument('--name', default='')
    ap.add_argument('--ps1', type=Path, required=True, help="effect_film_ps1.py's directory")
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--frames', type=int, default=120)
    ap.add_argument('--height', type=int, default=240)
    a = ap.parse_args()
    abil = int(a.abil, 0)

    import tempfile
    work = Path(tempfile.mkdtemp(prefix='swordart-'))
    cmd = [R.PY, HERE / 'effect_export.py', str(a.id), '--pool', R.POOL,
           '--out', work / ('ffe%03d.bin' % a.id)]
    if a.keep:
        cmd += ['--keep', a.keep]
    if a.scale:
        cmd += ['--scale', a.scale]
    if a.fit:
        cmd += ['--fit', a.fit]
    out = R.sh(cmd)
    size = (work / ('ffe%03d.bin' % a.id)).stat().st_size
    binary = R.build_carrier(abil, work)
    ti, _ = R.film(binary, work, 'cmp', a.id, abil, a.head,
                   work / ('ffe%03d.bin' % a.id), False, a.frames)

    ps = [Image.open(p).convert('RGB') for p in sorted(a.ps1.glob('p*.png'))]
    if not ps:
        sys.exit('no PS1 frames in %s' % a.ps1)
    p0, p1 = ps1_window(ps)
    t0, t1 = ti_window(ti)
    ps, ti = ps[p0:p1 + 1:2], ti[t0:t1 + 1]
    n = max(len(ps), len(ti))
    ps, ti = strip(ps, ti, n)
    H = a.height
    ps = [x.resize((int(x.width * H / x.height), H), Image.NEAREST) for x in ps]
    ti = [x.resize((int(x.width * H / x.height), H), Image.NEAREST) for x in ti]
    W = ps[0].width + ti[0].width + 12
    caption = '%s  %s o  %d img' % (a.name or ('E%03d' % a.id), size, len(ti))
    reel = []
    for x, y in zip(ps, ti):
        f = Image.new('RGB', (W, H + 22), (16, 16, 20))
        f.paste(x, (0, 22))
        f.paste(y, (x.width + 12, 22))
        d = ImageDraw.Draw(f)
        d.text((4, 6), 'PS1  -  Gariland', fill=(200, 200, 255))
        d.text((x.width + 16, 6), 'TI  -  Gariland   ' + caption, fill=(160, 230, 160))
        reel.append(f)
    reel[0].save(a.out, save_all=True, append_images=reel[1:], duration=90, loop=0)
    print('%s  PS1 %d..%d, TI %d..%d, %d frames, banque %d o'
          % (a.out, p0, p1, t0, t1, len(reel), size))


if __name__ == '__main__':
    main()
