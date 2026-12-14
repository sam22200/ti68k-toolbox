# The surface masks the battle rebuilds from the depth (surface.inc) against the Studio's
# truth (studio/effects.py: the kit's water, the tiles' height thirds), Gariland, in its four
# views (campaign/SURFACE_FX.md). check_surface_fx dumps the masks the game keeps for the
# window; this compares them pixel for pixel.
#   water          every view, at most 3 % wrong (the depth keeps two diagonals a byte, a
#                  third is dropped: 0-16 pixels in 1,000-1,300)
#   low / high     the ground tops of the low and high thirds (the map's side skirt left
#                  out: the zones are ground), at most 3 % wrong (26-44 in 2,000-2,700)
# usage: check_surface_masks.py EXE   (run from the folder holding the battle's data)
import os, re, subprocess, sys, tempfile
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'studio'))
import look, effects as fx        # noqa: E402

MAP, EFFECT, WET = 22, '38', '12'  # Gariland; a zone effect, and a water one for the water plane (a zone
                                  # no longer keeps it, 2026-12-14: its table leaves the water tiles out)
CASES = [(0, 1), (1, 1), (2, 1), (3, 1), (0, 2)]   # (view, forced zone)


def pbm(path):
    raw = open(path, 'rb').read()
    i = raw.index(b'\n', raw.index(b'\n') + 1) + 1
    return np.unpackbits(np.frombuffer(raw[i:], np.uint8)).reshape(100, 160).astype(bool)


def main(exe):
    top = look.window(MAP)[0]
    h, _, lo, hi = fx.heights(MAP)
    bad = 0
    for rot, zone in CASES:
        with tempfile.TemporaryDirectory() as d:
            env = dict(os.environ, SURF_ROT=str(rot), SURF_ZONE=str(zone))
            if zone == 1:
                subprocess.run([exe, WET, d], env=env, capture_output=True, text=True)
            out = subprocess.run([exe, EFFECT, d], env=env, capture_output=True, text=True).stdout
            m = re.search(r'cam (-?\d+),(-?\d+) rot (\d)', out)
            if not m or int(m[3]) != rot:
                print(f'FAIL view {rot}: no dump ({out.strip()[:80]})'); bad += 1; continue
            cx, cy = int(m[1]), int(m[2])
            k, b = look.kit(MAP, rot), look.base(MAP, rot)
            face = np.fliplr(b['face'])
            cell = np.where(face >= 0, face // 5, -1)
            th = np.where(cell >= 0, h[np.clip(cell, 0, len(h) - 1)], np.nan)
            ground = ~k['bg'] & ~k['water'] & ~k['wall'] & (cell >= 0)
            truth = {'wet': k['water'], 'zone1': ground & (th <= lo), 'zone2': ground & (th >= hi)}

            def win(a):
                o = np.zeros((100, 160), bool)
                p = a[top + cy:top + cy + 100, cx:cx + 160]
                o[:p.shape[0], :p.shape[1]] = p
                return o
            for name in (('wet',) if zone == 1 else ()) + ('zone%d' % zone,):
                got, t = pbm(os.path.join(d, name + '.pbm')), win(truth[name])
                if name != 'wet':
                    got = got & ~win(k['wall'])        # the skirt and walls: not ground
                wrong = int((got ^ t).sum())
                ok = wrong <= max(8, t.sum() // 33)
                bad += not ok
                print(f'{"ok  " if ok else "FAIL"} view {rot} {name:5} truth {int(t.sum()):5} game {int(got.sum()):5}'
                      f' wrong {wrong} (missed {int((t & ~got).sum())}, extra {int((got & ~t).sum())})')
    print('surface masks: %s' % ('all match the Studio' if not bad else '%d FAILED' % bad))
    return bad != 0


if __name__ == '__main__':
    sys.exit(main(os.path.abspath(sys.argv[1])))
