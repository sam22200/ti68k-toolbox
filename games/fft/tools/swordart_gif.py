#!/usr/bin/env python3
"""One effect, side by side: the PlayStation on Gariland and the TI on Gariland.

The decision sheet (`effect_review.py`) answers "does it read"; this answers
"is it the same effect". Left is the original filmed in a real battle by
`effect_film_ps1.py`, right is the TI carrier's own framebuffer with the bank
staged -- not a crop out of the sheet's GIF, which carries panel furniture and
captions that a crop gets subtly wrong.

    swordart_gif.py 171 --abil 0x0a3 --keep 0,1 \
        --ps1 x/swordarts/e171/ps1 --out-dir x/swordarts

**The reel is named after the effect, never after its number.** `E171` says
nothing to anyone looking at a gallery of thirty files; `icewolf-bite` says
which blow it is. The name comes from `effect_names.json` -- the disc's own
`g_battle_effect_ability_ids` inverted -- so it is the game's name and not a
guess, and `--out-dir` is the normal form. Only an unnamed effect falls back
to `e%03d`.

**And the TI panel carries its own frame rate**, because the two sides do not
run at the same one: the PlayStation plays an effect at 30 fps and the TI bank
holds each kept image for several ticks. A reel without the figure invites the
reading that the TI is simply slower, when what it is doing is showing N images
over the original's M ticks: `30 * images / ticks`, the same number
`effect_review.py` prints on the decision sheet.

The PS1 window is found by brightness: the original dims the whole screen for
a staged ability, so the frames far from the opening brightness ARE the effect.
"""
import argparse
import json
import re
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import effect_review as R  # noqa: E402

NAMES = HERE / 'effect_names.json'


def effect_name(effect_id):
    """The game's own name for E%03d, from the inverted disc table."""
    if not NAMES.exists():
        return ''
    names = json.loads(NAMES.read_text()).get('E%03d' % effect_id) or []
    return names[0] if names else ''


def slug(name, effect_id):
    """`Icewolf Bite` -> `icewolf-bite`; an unnamed effect keeps its number."""
    s = re.sub(r'[^a-z0-9]+', '-', name.lower()).strip('-')
    return s or ('e%03d' % effect_id)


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
    ap.add_argument('--name', default='', help="the effect's name; read from effect_names.json")
    ap.add_argument('--ps1', type=Path, required=True, help="effect_film_ps1.py's directory")
    ap.add_argument('--out', type=Path, help='the GIF; or --out-dir and be named after the effect')
    ap.add_argument('--out-dir', type=Path, help='where <slug>-ps1-vs-ti.gif goes')
    ap.add_argument('--frames', type=int, default=120)
    ap.add_argument('--height', type=int, default=240)
    a = ap.parse_args()
    abil = int(a.abil, 0)
    name = a.name or effect_name(a.id)
    if not a.out:
        if not a.out_dir:
            ap.error('give --out or --out-dir')
        a.out = a.out_dir / ('%s-ps1-vs-ti.gif' % slug(name, a.id))
    a.out.parent.mkdir(parents=True, exist_ok=True)

    import tempfile
    work = Path(tempfile.mkdtemp(prefix='swordart-'))
    extra = ['--pool', R.POOL]
    for flag, value in (('--keep', a.keep), ('--scale', a.scale), ('--fit', a.fit)):
        if value:
            extra += [flag, value]
    bank, size, images, ticks, head = R.export(a.id, work / ('ffe%03d.bin' % a.id), extra)
    # 30 fps is the engine's rate for an effect; the bank holds `images` of the
    # original's `ticks`, so this is what the TI panel actually plays.
    fps = 30.0 * images / ticks if ticks else 0.0
    binary = R.build_carrier(abil, work)
    ti, _ = R.film(binary, work, 'cmp', a.id, abil, a.head or head, bank, False, a.frames)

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
    caption = '%s o   %.1f fps   %d img' % (size, fps, images)
    reel = []
    for x, y in zip(ps, ti):
        f = Image.new('RGB', (W, H + 22), (16, 16, 20))
        f.paste(x, (0, 22))
        f.paste(y, (x.width + 12, 22))
        d = ImageDraw.Draw(f)
        d.text((4, 6), '%s  -  PS1 Gariland  30.0 fps' % (name or 'E%03d' % a.id),
               fill=(200, 200, 255))
        d.text((x.width + 16, 6), 'TI Gariland   ' + caption, fill=(160, 230, 160))
        reel.append(f)
    reel[0].save(a.out, save_all=True, append_images=reel[1:], duration=90, loop=0)
    print('%s  PS1 %d..%d, TI %d..%d, %d frames, banque %d o, %.1f fps TI'
          % (a.out, p0, p1, t0, t1, len(reel), size, fps))


if __name__ == '__main__':
    main()
