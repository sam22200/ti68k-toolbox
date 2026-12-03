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

**And the reel plays at x1.** The two sides have different clocks -- 59.5 fps
for the libretro film, 30 for the carrier -- so they are resampled onto one
real-time timeline at 20 fps rather than paired frame for frame. Pairing them
by index stretches the shorter window over the longer one, and a flat 90 ms a
frame slowed the whole thing again: the first four Sword Art reels played the
calculator about 6x slow and the PlayStation about 2.7x. A reel that lies
about pace is worse than no reel, because pace is half of what the verdict is.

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


# THE TWO SIDES DO NOT SHARE A CLOCK, SO THE REEL IS BUILT ON TIME, NOT ON
# FRAME INDICES. The PS1 film is one libretro frame a picture at 59.5 fps and
# the carrier one picture an engine frame at 30 -- the same two constants
# `effect_review.compose()` works from. Mapping index i of one window onto
# index i of the other, which is what this did until 2026-12-02, stretches the
# SHORTER window over the longer one's length: Icewolf Bite's TI window is
# 0.70 s and its PS1 window 1.75 s, so the calculator was played 2.5x slow on
# top of a flat 90 ms a frame that already slowed BOTH sides by 2.7. The reel
# read as a slideshow and said nothing true about either pace.
PS1_FPS = R.PS1_FPS                    # 59.5, libretro
TI_FPS = R.TI_FPS                      # 30.0, one carrier picture an engine frame
# A GIF counts in hundredths of a second and browsers turn anything under 20 ms
# into 100; nothing under ~50 plays evenly (measured, `effect_review.compose`).
# 50 ms is the fastest even step, so the reel samples both sides at 20 fps and
# every frame is held exactly that long: x1, real time, no stretch factor.
STEP_MS = 50


# THE REEL IS A DUEL, NOT A CAPACITY BOARD. `effect_review.film` installs the
# thirteen-actor worst case, because the SHEET is also a price tag. A reel is
# only a picture, and Gariland's nine bystanders stand in it -- one of them a
# black silhouette at the left edge that reads as a bar someone forgot to
# erase, and that cost a round of "is the bank drawing that?" (it was not: the
# same shape is there before the effect, and with an empty bank).
#
# The carrier stages `act_start(8, 10)`, so units 8 and 10 are the blow. The
# others cannot simply be dropped -- `st.atk`/`st.tgt` are INDICES and the
# harness needs `NUNIT > 10` -- so they are walked off the camera instead, onto
# the walkable tiles farthest from the victim.
ATTACKER, VICTIM = 8, 10


def duel_board(descriptor, interface, actors=13):
    """The chapter's own board with every bystander parked out of shot."""
    import struct
    sys.path.insert(0, str(R.CAMPAIGN.parent / 'tools'))
    from surface_data import detach_descriptor, attach_descriptor
    original, surface = detach_descriptor(descriptor)
    data = bytearray(original)
    off = struct.unpack_from('>H', data, 2 * 17)[0]
    n = struct.unpack_from('>H', data, 2 * 50)[0]
    tile_off = struct.unpack_from('>H', data, 2 * 21)[0]
    width, height = (struct.unpack_from('>H', data, 2 * f)[0] for f in (9, 10))
    tgt = (data[off + VICTIM * 28 + 8], data[off + VICTIM * 28 + 9])
    keep = {ATTACKER, VICTIM}
    busy = {(data[off + i * 28 + 8], data[off + i * 28 + 9]) for i in keep}
    far = sorted(((i % width, i // width) for i in range(width * height)
                  if interface[tile_off + i * 12 + 9] == 1),
                 key=lambda t: -((t[0] - tgt[0]) ** 2 + (t[1] - tgt[1]) ** 2))
    spare = [t for t in far if t not in busy]
    for i in range(n):
        if i in keep:
            continue
        x, z = spare.pop(0)
        data[off + i * 28 + 8], data[off + i * 28 + 9] = x, z
    return attach_descriptor(data, surface)


def timeline(ps, ti):
    """Both windows resampled onto one real-time clock at `STEP_MS`.

    Each side is indexed by ITS OWN rate and holds its last picture once its
    window ends, so a short TI window freezes instead of being stretched.
    """
    span = max(len(ps) / PS1_FPS, len(ti) / TI_FPS)
    n = max(2, int(round(span * 1000.0 / STEP_MS)))
    out_ps, out_ti = [], []
    for k in range(n):
        t = k * STEP_MS / 1000.0
        out_ps.append(ps[min(int(round(t * PS1_FPS)), len(ps) - 1)])
        out_ti.append(ti[min(int(round(t * TI_FPS)), len(ti) - 1)])
    return out_ps, out_ti, span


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
    # `film` imports descriptor13 by name at call time, so replacing the module
    # attribute is enough and `effect_review` itself is untouched.
    sys.path.insert(0, str(R.CAMPAIGN))
    import check_core_boundaries
    check_core_boundaries.descriptor13 = duel_board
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
    ps, ti = ps[p0:p1 + 1], ti[t0:t1 + 1]
    ps, ti, span = timeline(ps, ti)
    H = a.height
    ps = [x.resize((int(x.width * H / x.height), H), Image.NEAREST) for x in ps]
    ti = [x.resize((int(x.width * H / x.height), H), Image.NEAREST) for x in ti]
    W = ps[0].width + ti[0].width + 12
    # EACH PANEL SAYS HOW LONG ITS OWN WINDOW IS. They are not the same length
    # -- the original's staged ability carries its dim, its approach and the
    # camera's return, the bank only the drawn images -- so the shorter panel
    # holds its last picture while the other finishes. Without the two figures
    # that freeze reads as the capture having stopped.
    ps_s, ti_s = (p1 - p0 + 1) / PS1_FPS, (t1 - t0 + 1) / TI_FPS
    caption = '%s o   %.1f fps   %d img   %.2f s' % (size, fps, images, ti_s)
    reel = []
    for x, y in zip(ps, ti):
        f = Image.new('RGB', (W, H + 22), (16, 16, 20))
        f.paste(x, (0, 22))
        f.paste(y, (x.width + 12, 22))
        d = ImageDraw.Draw(f)
        d.text((4, 6), '%s  -  PS1 Gariland  30.0 fps   %.2f s'
               % (name or 'E%03d' % a.id, ps_s), fill=(200, 200, 255))
        d.text((x.width + 16, 6), 'TI Gariland   ' + caption, fill=(160, 230, 160))
        reel.append(f)
    # PIL DROPS A FRAME IDENTICAL TO THE ONE BEFORE IT, which with a uniform
    # duration silently shortens the reel's real time. Nudge one corner pixel
    # so no two frames are ever byte-equal, and check the count afterwards.
    for i, f in enumerate(reel):
        f.putpixel((W - 1, H + 21), (16, 16, 20 + (i & 1)))
    reel[0].save(a.out, save_all=True, append_images=reel[1:],
                 duration=STEP_MS, loop=0)
    from PIL import ImageSequence
    wrote = sum(1 for _ in ImageSequence.Iterator(Image.open(a.out)))
    if wrote != len(reel):
        sys.exit('GIF lost %d frames of %d' % (len(reel) - wrote, len(reel)))
    print('%s  PS1 %d..%d (%.2f s), TI %d..%d (%.2f s), %d frames x %d ms'
          ' = %.2f s x1, banque %d o, %.1f fps TI'
          % (a.out, p0, p1, (p1 - p0 + 1) / PS1_FPS, t0, t1,
             (t1 - t0 + 1) / TI_FPS, len(reel), STEP_MS,
             len(reel) * STEP_MS / 1000.0, size, fps))


if __name__ == '__main__':
    main()
