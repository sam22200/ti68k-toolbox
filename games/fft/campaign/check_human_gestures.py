#!/usr/bin/env python3
"""A human attacker's gestures, on Ramza, through the battle's own clock (~10 s).

One case per gesture (skill fft-unit-gestures), its kind read from the disc by
action_anims.gesture_table: the pose changes only where the original moves, the action waits for
the theft and the shot (a crossbow's bolt in the air at its end: bolt.inc), the blade shows for a weapon's blow alone; PC and ASan/UBSan.
--film DIR writes one PNG a tick of --case N (--before: the poses before the gestures; one past
the last case: a spell being charged), seen from --dir 0..3.
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from check_flow import HERE, ROOT, data_links, run
sys.path.insert(0, str(HERE.parent/'tools'))
import action_anims  # noqa: E402

GK_AIM, NEED = 9, {3: 20, 9: 23, 10: 50, 11: 61, 12: 50}      # fft.c: GK_*, monster_body_hold; the casting lights
# ability (None: the plain Attack), the weapon's range in tiles (0: bare hands)
CASES = [(None, 1), (None, 0), (None, 4), (None, 5), (None, 8), (None, 3), (138, 1), (169, 1), (102, 0), (148, 1),
         (108, 1), (150, 1), (116, 1), (86, 3), (146, 1), (153, 1), (181, 1), (1, 1), (368, 1),
         (17, 1), (63, 1), (75, 1), (234, 1), (147, 1)]


def kind(ability, reach, table):
    if ability is not None:
        k = table[ability >> 1]
        k = k & 15 if ability & 1 else k >> 4
        if k != action_anims.GK['STRIKE']:
            return k
    return GK_AIM if reach > 3 else action_anims.GK['SWAY'] if reach == 3 else action_anims.GK['STRIKE']


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--out', type=Path, default=HERE/'x/human-gestures')
    ap.add_argument('--film', type=Path)
    ap.add_argument('--case', type=int, default=0)
    ap.add_argument('--dir', type=int, default=0)
    ap.add_argument('--before', action='store_true')
    args = ap.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    table = action_anims.gesture_table()
    rows = [(a, r, kind(a, r, table)) for a, r in CASES]
    (out/'human_gesture_cases.h').write_text(''.join('{%s,%d,%d,%d},\n' % (
        'NO_ABIL' if a is None else a, r, k, NEED.get(k, 0) - (k == GK_AIM)) for a, r, k in rows))
    logs = []
    for label, flags in [('pc', []), ('san', ['-fsanitize=address,undefined', '-fno-sanitize=shift', '-fno-pie', '-no-pie'])]:
        run(['cc', '-std=gnu99', '-O1', '-g', '-w', *flags, '-I', out, '-o', out/label, HERE/'check_human_gestures.c',
             ROOT/'runtime/core/rt_core.c', ROOT/'runtime/platform-sw/rt_sw.c'])
        with tempfile.TemporaryDirectory(prefix='fft-human-') as name:
            data = Path(name)
            data_links(data)
            one = [str(args.case+100*args.before), str(args.dir)] if args.film else []
            result = subprocess.run([str(out/label), *one], cwd=data, text=True, stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0',
                                                                       UBSAN_OPTIONS='halt_on_error=1'))
            if result.returncode:
                sys.exit(result.stdout[-4000:])
            logs.append(result.stdout)
            if args.film:
                args.film.mkdir(parents=True, exist_ok=True)
                for p in data.glob('gesture-*.png'):
                    (args.film/p.name).write_bytes(p.read_bytes())
                return
    assert logs[0] == logs[1], 'sanitizer replay differs'
    print(f'{len(rows)} gestures, {logs[0].strip()}')


if __name__ == '__main__':
    main()
