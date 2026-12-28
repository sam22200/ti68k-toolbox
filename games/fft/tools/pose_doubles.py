#!/usr/bin/env python3
"""The story scenes' poses that look like one already stored (the user, 2026-12-27: "rajoute une passe
d'optimisation de sprites en doublon quand on ajoute des poses").

    pose_doubles.py [--png OUT.png]     exit 1 when a picture is to replace or stored and never drawn

Exact copies and mirrors cost nothing already (scene_stage.poses, scene_pack.PoseBank). This one compares
every picture the scenes store with the battle's (ffca, ffcb) and with one another, both ways round. A double
is THE SAME GESTURE (the user, 2026-12-27): at most LIMIT cells apart on the 16 x 26 frame, and the PS1's own
two frames alike from the head to the hips (GESTURE). A head that turns or an arm that rises is another
gesture, however few cells it moves here: it stays. Name the kept pose in the stage record, the battle's
first. The strips of a wide picture are left out: a foot looks like any other."""
import argparse
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(HERE / 'studio'), str(HERE / 'tools')]
import scene_stage  # noqa: E402
import scenes       # noqa: E402

LIMIT, SMALL = 35, 100
GESTURE = 35                # PS1 pixels: the 10 doubles of 2026-12-27 measured 0-20, the 9 gestures 50-85


def grid(r):
    """A 208-byte record -> its 26 x 16 greys, -1 transparent."""
    w = np.frombuffer(r, '>u2').reshape(4, 26)[:3, :, None] >> np.arange(15, -1, -1) & 1
    return np.where(w[2] == 1, -1, w[0] + 2 * w[1]).astype(np.int8)


def name(p):
    return '%s %s' % (p[0], p[1])


def stored():
    """({record: [(scene, its pose entry)]} of the pictures the scenes store, the never drawn ones, the battle's)."""
    where, idle, old = {}, [], scene_stage.bank_frames('ffca') + scene_stage.bank_frames('ffcb')
    for sid in ['001', '007'] + [s for c in scenes.CHAPTER for s in scene_stage.shots(c[0])]:
        new, table, n = scene_stage.poses(sid)
        rec = scene_stage.record(sid)
        drawn = {a[4] for b in rec['beats'] for a in b[4]}
        seen = {table[k][0] for k in drawn}
        for (k, _), p in zip(table, rec['poses']):
            if k >= n:
                where.setdefault(new[k - n], []).append((sid, p))
                if k not in seen:
                    idle.append((sid, name(p)))
    return where, idle, old


def battle_pose(sheet, r):
    """(pose, mirrored) of this sheet's battle pose that a common frame draws, or None."""
    import spritestudio
    import units
    for pid in map(str, range(140)):
        s = spritestudio.ti_frame(sheet, pid)[0]
        if s is not None:
            for m in (False, True):
                if r == units.frame_record(s[:, ::-1] if m else s):
                    return pid, m
    return None


def gesture(sheet, pose, other, mirrored):
    """PS1 pixels that differ between two poses from the head to the hips, at the best offset."""
    import spritestudio
    side = []
    for p, m in ((pose, False), (other, mirrored)):
        a = spritestudio.ps1_rgba(sheet, p).astype(int)
        a = np.where(a[..., 3:] > 0, a, 0)[:, ::-1 if m else 1]
        y, x = np.nonzero(a[..., 3])
        side.append((a, y.min(), y.max(), x.min()))
    (a, top, foot, left), (b, btop, _, bleft) = side
    rows = (foot - top + 1) * 3 // 5
    return min(int((np.abs(a[top:top + rows] - np.roll(b, (top - btop + dy, left - bleft + dx), (0, 1))[top:top + rows])
                    .sum(-1) > 60).sum()) for dy in range(-2, 3) for dx in range(-3, 4))


def doubles(where, old, limit=LIMIT):
    """[(cells apart, mirrored, picture, the one like it)], the closest first."""
    recs = [r for r in where if (grid(r) >= 0).sum() >= SMALL and where[r][0][1][0] not in ('together', 'half')]
    all_ = np.stack([grid(r) for r in recs + old])
    out = []
    for i, r in enumerate(recs):
        for m, g in enumerate((all_[i], all_[i][:, ::-1])):
            d = (all_[i + 1:] != g).sum((1, 2))
            out += [(int(d[j]), bool(m), r, (recs + old)[i + 1 + j]) for j in np.flatnonzero(d <= limit)]
    return sorted(out, key=lambda x: x[0])


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--png')
    a = ap.parse_args()
    where, idle, old = stored()
    left = []
    for d, m, r, q in doubles(where, old):
        sid, (sheet, pose, flip, *_) = where[r][0]
        if q in where:
            to, like, turned = where[q][0][1][0], where[q][0][1][1], m
        else:
            to, (like, turned) = sheet, battle_pose(sheet, q) or (None, m)
            turned = turned != m                    # the common frame may be the pose's mirror
        if to != sheet or like is None or gesture(sheet, pose, like, turned) > GESTURE:
            continue
        left.append((d, m, r, q))
        print('%2d cells: %s %s %s is %s%s' % (d, sid, sheet, pose, like, ', mirrored' if turned else ''))
    for sid, n in idle:
        print('never drawn: %s %s' % (sid, n))
    if a.png and left:
        from PIL import Image
        c = np.array([[255, 255, 255], [170, 170, 170], [85, 85, 85], [0, 0, 0], [120, 150, 190]], np.uint8)
        rows = [np.hstack([c[grid(r)], c[np.full((26, 2), -1)], c[grid(q)[:, ::-1] if m else grid(q)]]) for _, m, r, q in left]
        im = np.vstack(rows)
        Image.fromarray(im).resize((im.shape[1] * 8, im.shape[0] * 8), 0).save(a.png)
    print('pose doubles: %d pictures stored, %d to replace, %d never drawn' % (len(where), len(left), len(idle)))
    return 1 if left or idle else 0


if __name__ == '__main__':
    sys.exit(main())
