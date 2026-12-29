#!/usr/bin/env python3
"""Who a scene of the package leaves undrawn because the scenery hides them (scene_stage.waiting), and when.

usage: scene_hidden.py [SID...]                 every scene of the package by default (~20 s)
       scene_hidden.py SID --png F --beats 1,38   those beats before and after, as the player draws them

A name listed over a whole scene, or in the middle of it, is to be looked at beside the PS1's film.
The PNG is derived from the disc: never commit it."""
import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(HERE / 'studio'), str(HERE / 'tools')]
import scene_picture  # noqa: E402
import scene_stage as g  # noqa: E402
import scenes  # noqa: E402
import scenestudio  # noqa: E402

LCD = np.array([[206, 212, 190], [148, 155, 132], [88, 94, 78], [30, 33, 28]], np.uint8)


def load(sid):
    """The record, its picture's planes, frame(pose), its beats' actors before and after the rule."""
    rec, w = g.walking(g.record(sid)), g.record(sid)['window']
    new, table, _ = g.poses(sid)
    held = g.bank_frames('ffca') + g.bank_frames('ffcb') + new
    p = scenestudio.scene_picture(g.whole(sid), rec['view'], trim=rec['trim'], outline=rec['outline'])
    planes = scene_picture.window(p['planes'], w['x'], w['y'], w['w'], w['h'], p['around'])

    def frame(q):
        k, flip = table[q & ~g.WALK]
        return held[k], flip
    acts = [b[4] for b in rec['beats']]
    return rec, planes, frame, acts, g.waiting(acts, planes, frame)


def draw(img, planes, frame, a):
    """One actor as beats.inc draws it: what stands in front leaves the white outline, unless bit 0 hides it whole."""
    rec, flip = frame(a[4])
    light, dark, mask, inner = np.unpackbits(np.frombuffer(rec, np.uint8)).reshape(4, 26, 16)[:, :, ::-1 if flip else 1]
    rows, cols, depth = planes.shape[1], planes.shape[2] * 8, a[1] >> 2
    cover = np.zeros((26, 16), bool)
    at = [(r, c, a[3] - 21 + r, a[2] - 8 + c) for r in range(26) for c in range(16)]
    at = [q for q in at if 0 <= q[2] < rows and 0 <= q[3] < cols]
    for r, c, y, x in at:
        cover[r, c] = any(planes[k, y, x >> 3] > depth and planes[k + 1, y, x >> 3] & 0x80 >> (x & 7) for k in (2, 4))
    for r, c, y, x in at:
        behind = cover[min(r, 16), c] if a[1] & 1 else cover[r, c] and inner[r, c]
        if not mask[r, c] and not (behind and a[1] & 1):
            img[y, x] = 0 if behind else light[r, c] + 2 * dark[r, c]


def picture(sid, beats, path):
    rec, planes, frame, *both = load(sid)
    base, lines = np.unpackbits(planes[0], axis=1) + 2 * np.unpackbits(planes[1], axis=1), []
    for acts in both:
        cells = []
        for n in beats:
            img, (_, _, x, down, *_) = base.astype(int), rec['beats'][n]
            for a in acts[n]:
                draw(img, planes, frame, a)
            y = max(0, 8 * down - rec['window']['sky'])
            cells.append(np.pad(np.kron(LCD[img[y:y + 100, x:x + 160]], np.ones((3, 3, 1), np.uint8)), ((0, 6), (0, 6), (0, 0))))
        lines.append(np.hstack(cells))
    Image.fromarray(np.vstack(lines)).save(path)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('sid', nargs='*')
    ap.add_argument('--png')
    ap.add_argument('--beats', default='0')
    args = ap.parse_args()
    if args.png:
        return picture(args.sid[0], [int(n) for n in args.beats.split(',')], args.png)
    for sid in args.sid or ['001', '007'] + [s for c in scenes.CHAPTER for s in g.shots(c[0])]:
        rec, _, _, before, after = load(sid)
        out = {}
        for n, (x, y) in enumerate(zip(before, after)):
            for a in x:
                if a[0] >> 4 not in {b[0] >> 4 for b in y}:
                    out.setdefault(a[0] >> 4, ([], rec['poses'][a[4] & ~g.WALK]))[0].append(n)
        print(sid, '%d beats:' % len(before), '; '.join('slot %d (%s) beats %d-%d, %d of them' % (
            k, p[0], v[0], v[-1], len(v)) for k, (v, p) in out.items()) or 'nobody')


if __name__ == '__main__':
    main()
