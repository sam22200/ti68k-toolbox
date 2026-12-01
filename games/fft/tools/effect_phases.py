#!/usr/bin/env python3
"""Read an effect's PHASES off the original playing it, as numbers.

What this is for
----------------
A primitive is written from an understanding of the effect, and that
understanding has to come from somewhere. Twice now it came from a memory of a
GIF, and twice it was wrong in the same way: the thing the effect is NAMED
after was drawn at a tenth of its real size, and the loudest second of it was
drawn as a blank screen.

So the understanding is written down first, in one shape, from one source --
the original playing the ability in a real battle (`effect_film_ps1.py`, cached
under `x/fx-review/ps1-eNNN/`). This prints the part of that description which
is measurable, and `effect-to-ti.md` §0a-ter says what to do with it.

    effect_phases.py x/fx-review/ps1-e047 [--rows 64]

Two curves, per frame:

  * **brightness**, the mean of the frame. The original DARKENS for a cast and
    flares for an impact, and the distance from the resting level is what says
    which phase a frame is in. Meteor rests at 53, falls to 7, and ends three
    seconds at 253.
  * **fire**, the share of the screen that is lit or coloured. This is the one
    that settles SCALE, and scale is what §0c is about: Meteor's mass reaches
    82 % of the screen, and knowing that is the difference between drawing a
    fireball and drawing a pebble.

`--rows N` also prints the mapping onto a shape table of N rows
(`fx_shape_*.h`), because that is the form the primitive reads the effect in,
and the two have to be lined up by hand exactly once.
"""
import argparse
import pathlib
import sys


def curves(folder):
    from PIL import Image
    import numpy as np
    files = sorted(pathlib.Path(folder).glob('p*.png'))
    if not files:
        sys.exit('%s: no frames (run effect_film_ps1.py first)' % folder)
    lum, fire = [], []
    for f in files:
        a = np.asarray(Image.open(f).convert('RGB').resize((128, 120)), dtype=np.int16)
        L = a.mean(axis=2)
        r, g, b = a[:, :, 0], a[:, :, 1], a[:, :, 2]
        # "on fire" is either saturated colour or a bright core; an effect that
        # is neither is not drawing anything over the battlefield.
        hot = (L > 150) | ((r > 90) & (r > g + 40) & (r > b + 40)) \
                        | ((b > 90) & (b > r + 40) & (b > g + 40))
        lum.append(float(L.mean()))
        fire.append(float(hot.mean()))
    return lum, fire


def phases(lum, fire):
    """Cut the film into runs that differ from rest in the same way.

    Four labels and no more, because four is what a primitive can carry: REST,
    DARK (the cast), FIRE (the effect's own body) and WHITE (the flash).

    Both thresholds are measured AGAINST THE RESTING FRAMES and not against
    zero. Gariland's roofs are red and its river is blue, so a fifth of the
    board answers to any "is this pixel on fire" test before anything has been
    cast -- the first version of this called the whole opening FIRE. What the
    effect adds is the EXCESS over what the board already shows.
    """
    rest = sum(lum[:5]) / 5.0
    rest_fire = sum(fire[:5]) / 5.0
    def label(i):
        over = fire[i] - rest_fire
        if fire[i] > 0.90 and lum[i] > rest * 2.5:
            return 'WHITE'
        if over > 0.15:
            return 'FIRE'
        if lum[i] < rest * 0.6:
            return 'DARK'
        return 'rest'
    out, start = [], 0
    for i in range(1, len(lum) + 1):
        if i == len(lum) or label(i) != label(start):
            if i - start >= 6:              # a run shorter than 0.1 s is noise
                out.append((label(start), start, i - 1))
            elif out:
                out[-1] = (out[-1][0], out[-1][1], i - 1)
            start = i
    return rest, out


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('folder', help='x/fx-review/ps1-eNNN, the cached battle film')
    ap.add_argument('--fps', type=float, default=59.5)
    ap.add_argument('--rows', type=int, default=0,
                    help='also map the phases onto a shape table of this many rows')
    a = ap.parse_args()
    lum, fire = curves(a.folder)
    rest, runs = phases(lum, fire)
    rest_fire = sum(fire[:5]) / 5.0
    body = [r for r in runs if r[0] != 'rest']
    first = body[0][1] if body else 0
    last = body[-1][2] if body else len(lum) - 1
    span = max(1, last - first)
    print('%s : %d images a %.1f fps, repos lum %.1f / feu %.1f %%'
          % (a.folder, len(lum), a.fps, rest, 100 * rest_fire))
    print('fenetre de l effet : %d..%d  (%.2f s)' % (first, last, span / a.fps))
    print()
    print('phase   images       duree   lum       ecran en feu    %s' %
          ('lignes de table' if a.rows else ''))
    for name, i, j in runs:
        seg = slice(i, j + 1)
        row = ''
        if a.rows:
            r0 = max(0, (i - first) * a.rows // span)
            r1 = min(a.rows - 1, (j - first) * a.rows // span)
            row = '   %d..%d' % (r0, r1)
        print('%-6s  %4d..%-4d  %5.2f s  %5.1f    %4.1f %% -> %4.1f %%%s' % (
            name, i, j, (j - i) / a.fps,
            sum(lum[seg]) / max(1, j - i + 1),
            100 * min(fire[seg]), 100 * max(fire[seg]), row))
    print()
    print('pic de couverture : %.1f %% a l image %d' %
          (100 * max(fire), fire.index(max(fire))))


if __name__ == '__main__':
    main()
