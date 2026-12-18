# The water mask the battle rebuilds from the depth (surface.inc) against the Studio's truth
# (studio/effects.py: the kit's water), Gariland, in its four views (campaign/SURFACE_FX.md).
# check_surface_fx dumps the masks the game keeps for the window; this compares them pixel for
# pixel: every view at most 3 % wrong (the depth keeps two diagonals a byte, a third is
# dropped: 0-16 pixels in 1,000-1,300). (The zones' low and high thirds went with the last
# effect drawn through a zone's plane, 2026-12-18.)
# usage: check_surface_masks.py EXE   (run from the folder holding the battle's data)
import os, re, subprocess, sys, tempfile
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'studio'))
import look                        # noqa: E402

MAP, WET = 22, '9'                # Gariland; a water effect that keeps the water plane
VIEWS = (0, 1, 2, 3)


def pbm(path):
    raw = open(path, 'rb').read()
    i = raw.index(b'\n', raw.index(b'\n') + 1) + 1
    return np.unpackbits(np.frombuffer(raw[i:], np.uint8)).reshape(100, 160).astype(bool)


def main(exe):
    top = look.window(MAP)[0]
    bad = 0
    for rot in VIEWS:
        with tempfile.TemporaryDirectory() as d:
            env = dict(os.environ, SURF_ROT=str(rot))
            out = subprocess.run([exe, WET, d], env=env, capture_output=True, text=True).stdout
            m = re.search(r'cam (-?\d+),(-?\d+) rot (\d)', out)
            if not m or int(m[3]) != rot:
                print(f'FAIL view {rot}: no dump ({out.strip()[:80]})'); bad += 1; continue
            cx, cy = int(m[1]), int(m[2])
            k = look.kit(MAP, rot)

            def win(a):
                o = np.zeros((100, 160), bool)
                p = a[top + cy:top + cy + 100, cx:cx + 160]
                o[:p.shape[0], :p.shape[1]] = p
                return o
            got, t = pbm(os.path.join(d, 'wet.pbm')), win(k['water'])
            wrong = int((got ^ t).sum())
            ok = wrong <= max(8, t.sum() // 33)
            bad += not ok
            print(f'{"ok  " if ok else "FAIL"} view {rot} wet   truth {int(t.sum()):5} game {int(got.sum()):5}'
                  f' wrong {wrong} (missed {int((t & ~got).sum())}, extra {int((got & ~t).sum())})')
    print('surface masks: %s' % ('all match the Studio' if not bad else '%d FAILED' % bad))
    return bad != 0


if __name__ == '__main__':
    sys.exit(main(os.path.abspath(sys.argv[1])))
