#!/usr/bin/env python3
"""The shape of an effect, per frame, TAKEN FROM THE DECODER.

A drawn primitive used to be me fitting curves by eye to a GIF: `rx` grows
14 -> 154, `ry` 6 -> 40, the camera rises 46 rows. Every one of those numbers
was a guess, every guess cost a round trip, and the loop could not converge
because there was no source of truth in it -- only my eye on a picture someone
else had to judge.

There IS a source of truth, and the accepted four-grey mock-up was already
using it. `scratchpad/ship.py` does not draw anything: it DECODES the original
(`EFFECT/E015.BIN`), thresholds it into four greys, and replaces only the
largest blob with the ellipse the port would draw. Its camera comes from the
effect file's own track. So the mock-up is the original, quantised -- and the
primitive's job is to replay it, not to re-invent it.

This writes that out as a table the primitive reads: per TI frame, the camera
offset and the largest blob's centre and radii. Five bytes a frame.

    effect_shape.py 15 --ticks 77 --name holy  > ../fx_shape_holy.h

What is NOT in the table is deliberate: the sheaf of bars inside Holy's
column, Meteor's embers, the outline. Those are texture, they cost nothing to
draw procedurally, and they are not what was wrong. What was wrong is the big
shape's size, where it sits, when it arrives and what the camera does, and
that is exactly what five bytes a frame fix.
"""
import argparse, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / 'games/fft/tools'))
sys.path.insert(0, str(ROOT / '.claude/skills/ti-port-ps1/scripts'))

FEET = (80, 56)


def lum(a):
    import numpy as np
    a = a.astype(np.int32)
    return (a[:, :, 0] * 77 + a[:, :, 1] * 151 + a[:, :, 2] * 28) >> 8


def shapes(effect_id, halo, centre, keep):
    """(dy, cx, cy, rx, ry) per TI frame, straight out of the decoder."""
    import numpy as np
    from scipy import ndimage
    import effect_anim as A, core_audit, extract
    disc, files = extract.disc_files(str(core_audit.DEFAULT_DISC))
    raw = disc.read(*files['EFFECT/E%03d.BIN' % effect_id])
    sec = A.sections(raw)
    fr, seqs, cs = A.frames(sec[0]), A.script(sec[1]), A.cast(sec[3])
    ims = A.render(raw, fr, seqs, cs, (A.TI_W, A.TI_H), FEET, A.TI_SCALE, sec, True,
                   effect_id=effect_id, eye=True, centre=centre, keep=A.parse_keep(keep))
    first, last, _ = A.ti_window(ims, halo)
    shown = ims[::2][first:last + 1]
    ph = A.phases(sec[7]) or {}
    flat = A.camera()
    cam = A.camera_play(sec[7], ph.get('total', 0), centre=centre)
    pan = [int(round(-flat(*c['position'])[1] * A.TI_SCALE)) for c in cam]
    out = []
    for k, im in enumerate(shown):
        # The climb only, as the mock-up clamps it: above a map there is sky and
        # the picture can be slid down into it; below it there is ground, and
        # sliding up leaves a white band where the street should be.
        dy = max(0, pan[min((first + k) * 2, len(pan) - 1)])
        hm = lum(np.asarray(im)[:, :, :3]) > halo
        if not hm.any():
            out.append((dy, 80, 0, 0, 0))
            continue
        lab, n = ndimage.label(hm)
        sz = ndimage.sum(hm, lab, range(1, n + 1))
        j = int(np.argmax(sz)) + 1
        ys, xs = np.nonzero(lab == j)
        out.append((dy,
                    (int(xs.min()) + int(xs.max())) // 2,
                    (int(ys.min()) + int(ys.max())) // 2,
                    (int(xs.max()) - int(xs.min()) + 1) // 2,
                    (int(ys.max()) - int(ys.min()) + 1) // 2))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('id', type=int)
    ap.add_argument('--name', required=True)
    ap.add_argument('--halo', type=int, default=12)
    ap.add_argument('--centre', default=None, help='e.g. 42,96,0 for a map-centred effect')
    ap.add_argument('--keep', default=None)
    ap.add_argument('--out', type=Path, default=None)
    ap.add_argument('--bin', type=Path, default=None,
                    help="ecrit la table en BINAIRE pour l'archive au lieu d'un .h : "
                         "N, PEAK, TAIL en u8 puis N lignes de 5 octets. C'est la "
                         "forme qui rend un effet de plus gratuit en resident "
                         "(fx_bank.h : 'adding an effect is a data change')")
    a = ap.parse_args()
    centre = tuple(int(v) for v in a.centre.split(',')) if a.centre else None
    rows = shapes(a.id, a.halo, centre, a.keep)
    up = a.name.upper()
    # THE CAMERA TRACK IS SCALED, NOT CLAMPED. Clamping it at the screen
    # height was the mistake: the original's track rises to 551 and the SHAPE
    # of it is the whole point --
    #
    #     0 x12 | 23 95 184 281 376 458 518 549 551 | 535 505 463 412 358 306
    #           |      up, very fast, 9 frames      |  back down FASTER: the
    #                                                  camera overshot
    #           | 259 222 198 190 189 186 182 ... 22 9 0
    #           |   then a long, slow descent all the way to the crash
    #
    # -- the fast climb, an overshoot past the rock, a quicker correction back
    # onto it, then a long slow fall with it to the ground. Saturating at 110
    # turned the first three of those into one flat plateau, which is exactly
    # what "ton scrolling ne va pas assez haut" was: not the height, the shape.
    #
    # Scaled to PAN_PEAK, the engine's own usable range (cam_clamp stops the
    # camera 97 rows above its rest on Gariland), every ratio in the curve is
    # kept and nothing is flattened.
    peak = max((r[0] for r in rows), default=0)
    PAN_PEAK = 95
    body = []
    for dy, cx, cy, rx, ry in rows:
        d = (dy * PAN_PEAK + peak // 2) // peak if peak else 0
        body.append('    { %3d, %3d, %4d, %3d, %3d },' %
                    (min(d, 255), max(0, min(255, cx)), max(-128, min(127, cy)),
                     min(rx, 255), min(ry, 255)))
    print('// camera: peak %d rows in the original, scaled to %d' % (peak, PAN_PEAK),
          file=sys.stderr)
    big = [i for i, r in enumerate(rows) if r[3] >= 10]
    peak_i = max(range(len(rows)), key=lambda i: rows[i][3]) if rows else 0
    tail_i = (big[-1] + 1) if big else len(rows)
    if a.bin:
        # THE TABLE AS DATA, NOT AS CODE. Compiled in, every effect was ~350
        # bytes of the battle resident and a rebuilt core; read in place out of
        # `ffex` it is neither, and the next effect that reuses a primitive
        # costs nothing at all. Three bytes of header then five a frame, which
        # is exactly the FxKey the engine reads.
        out = bytearray([min(255, len(rows)), min(255, peak_i), min(255, tail_i)])
        for dy, cx, cy, rx, ry in rows:
            d = (dy * PAN_PEAK + peak // 2) // peak if peak else 0
            out += bytes((min(d, 255), max(0, min(255, cx)),
                          max(0, min(255, cy + 128)),      # cy signed, biased by 128
                          min(rx, 255), min(ry, 255)))
        a.bin.write_bytes(bytes(out))
        print('%s : %d lignes, %d octets' % (a.bin, len(rows), len(out)), file=sys.stderr)
        return
    print('// Generated by tools/effect_shape.py %d --name %s -- DO NOT EDIT.' % (a.id, a.name))
    print('// The original decoded, one row per TI frame: the camera, and the')
    print('// largest blob\'s centre and radii. Five bytes a frame.')
    print('#define FX_%s_N %d' % (up, len(rows)))
    # Where the big shape has finished: everything after it is the tail the
    # original shows and a primitive forgets -- Holy's column of white balls
    # rising out of the ground, which is a third of its running time.
    print('#define FX_%s_PEAK %d' % (up, peak_i))
    print('#define FX_%s_TAIL %d' % (up, tail_i))
    print('static const FxKey fx_%s_key[FX_%s_N] = {' % (a.name, up))
    print('\n'.join(body))
    print('};')


if __name__ == '__main__':
    main()
