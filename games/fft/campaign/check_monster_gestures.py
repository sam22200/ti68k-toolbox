#!/usr/bin/env python3
"""The monsters' own gestures (FMG1, `ffme`), every technique, on the shipped banks.

Generates one case a technique from monster_gestures.py's report, plays each action's clock on
PC and ASan/UBSan, four facings and once behind scenery: the action waits for the gesture's own
strike and no longer. --native plays them all on the 68000 (same screens, cycles a draw).
--film DIR writes one PNG a tick of the technique --ability N (--before: as without the bank).
"""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from check_flow import HERE, ROOT, data_links, run
sys.path.insert(0, str(HERE.parent/'tools'))
import action_anims  # noqa: E402
import monster_gestures as mg  # noqa: E402

DRAW_MAX = 90000                                # cycles of the costliest gesture frame


def cases():
    """[(job, ability, need, front ticks, back ticks)], the techniques struck with 0x3e included."""
    info = json.loads((HERE/'x/monster-gestures/gestures.json').read_text())
    sets, out = action_anims._disc()['sets'], []
    body = mg.bank
    for f in range(16):
        raw = next(r for r in ((HERE/f'data/{n}.bin').read_bytes() for n in ('ffmb', 'ffmc', 'ffmd'))
                   if r[8+3*f] != 255)
        fams = raw[5]
        at = body.HEADER+4*fams+4*(body.ANIMS*raw[8+3*f]+4)
        own = raw[at+3], raw[at+7]
        for k in range(3*f, 3*f+3):
            for ab in sets[action_anims.HUMAN_SET_COUNT+k]:
                if not mg.FIRST <= ab <= mg.LAST or any(c[1] == ab for c in out):
                    continue
                g = info['abilities'].get(hex(ab))
                row = info['gestures'][g-1] if g else None
                need = info['begins'].get(hex(ab)) or (row['strike'] if row else info['strikes'][f])
                out.append((94+3*f, ab, need, *(row['ticks'] if row else own)))
        out.append((94+3*f, 0xffff, info['lands'][f], *own))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--out', type=Path, default=HERE/'x/monster-gestures/check')
    ap.add_argument('--native', action='store_true')
    ap.add_argument('--film', type=Path)
    ap.add_argument('--ability', type=lambda v: int(v, 0), default=0x109)
    ap.add_argument('--before', action='store_true', help='film without ffme: the gesture cut at the impact')
    args = ap.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    rows = cases()
    (out/'monster_gesture_cases.h').write_text(''.join('{%d,%s,%d,{%d,%d}},\n' % (
        c[0], 'NO_ABIL' if c[1] == 0xffff else c[1], *c[2:]) for c in rows))
    common = [HERE/'check_monster_gestures.c', ROOT/'runtime/core/rt_core.c']
    env, logs = dict(os.environ, ASAN_OPTIONS='detect_leaks=0', UBSAN_OPTIONS='halt_on_error=1'), []
    for label, flags in [('pc', []), ('san', ['-fsanitize=address,undefined', '-fno-sanitize=shift', '-fno-pie', '-no-pie'])]:
        run(['cc', '-std=gnu99', '-O1', '-g', '-w', *flags, '-I', out, '-o', out/label, *common,
             ROOT/'runtime/platform-sw/rt_sw.c'])
        with tempfile.TemporaryDirectory(prefix='fft-gestures-') as name:
            data = Path(name)
            data_links(data)
            one = [str([c[1] for c in rows].index(args.ability)+1000*args.before)] if args.film else []
            result = subprocess.run([str(out/label), *one], cwd=data, env=env, text=True,
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            if result.returncode:
                sys.exit(result.stdout[-4000:])
            logs.append(result.stdout)
            if args.film:
                args.film.mkdir(parents=True, exist_ok=True)
                for p in data.glob('gesture-*.png'):
                    (args.film/p.name).write_bytes(p.read_bytes())
                return
    assert logs[0] == logs[1], 'sanitizer replay differs'
    match = re.search(r'monster-gestures (\w+) failures 0 checks (\d+)', logs[0])
    print(f'{len(rows)} actions, {match[0]}', flush=True)
    if args.native:
        run([ROOT/'tools/bin/ti-cc', '-DRT_CYCLES', '-I'+str(out), '-o', out/'mongest', *common,
             ROOT/'lib/unpack68k.s', ROOT/'tools/extgraph/lib/tilemap.a'])
        command = [ROOT/'tools/bin/ti-cycles', '--arg', 161, '--frames', 0, '--max', 9000]
        for p in {p.stem: p for folder in (HERE.parent/'opening/data', HERE/'data') for p in folder.glob('*.89y')}.values():
            if not re.match(r'ffe\d|ffsurf|ffc[a-dpw]|ff[ol5]v', p.stem):  # not read here (effects, scenes, other maps), the heap is full with them
                command += ['--file', p]
        native = run([*command, out/'mongest.89z'])
        (out/'native.log').write_text(native)
        values = [int(v, 16) for v in re.findall(r'value: .*?\(0x([0-9a-f]+)\)', native)]
        assert values[-3:] == [int(match[1], 16), 0, int(match[2])], (values[-3:], match[0])
        print('\n'.join(l for l in native.splitlines() if re.match(r'(max )?2[0-3]\b', l)))


if __name__ == '__main__':
    main()
