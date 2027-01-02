#!/usr/bin/env python3
"""Push an FFT build to the 3DS without losing the player's saves (skill ti-3ds, "An FFT build on the player's console").

  keep_saves.py take STATE.t3s DIR            the saves of a state pulled from the console -> DIR/NAME.raw and .89y
  keep_saves.py base CORE.89g CHAPTER.89g DIR  a base state holding them (DIR/saves-base.t3s), the build tried on it
  keep_saves.py same STATE.t3s DIR            are the saves of STATE those of DIR? exit 1 if one differs

Run with tools/pyenv/bin/python from the worktree the build comes from. Nothing here talks to the console.
"""
import importlib.machinery
import importlib.util
import os
import shutil
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../..'))
NAMES = ('ffsave', 'ffsave1', 'ffsave2', 'ffsave3', 'ffsave4', 'ffslot')    # the game in progress, the slots, the last one used
TAIL = 6                                        # a data file's type tag, which ttbin2oth writes again


def emulator():
    sys.path.insert(0, ROOT + '/games/fft/tools')
    os.chdir(ROOT + '/games/fft')
    import ti3ds_fft
    import ti3ds_story
    return ti3ds_fft, ti3ds_story


def saves(state):
    fft, story = emulator()
    e = fft.Emu.start(state)
    try:
        return {n: story.variable(e, n) for n in NAMES}
    finally:
        e.stop()


def kept(d):
    return {n: open(f'{d}/{n}.raw', 'rb').read() for n in NAMES if os.path.exists(f'{d}/{n}.raw')}


def take(state, d):
    os.makedirs(d, exist_ok=True)
    if kept(d):
        sys.exit(f'{d} already holds saves: take them in an empty directory')
    for n, v in saves(state).items():
        if v is None:
            print(n, 'absent')
            continue
        open(f'{d}/{n}.raw', 'wb').write(v)
        open(f'{d}/{n}.bin', 'wb').write(v[:-TAIL])
        subprocess.run([ROOT + '/tools/gcc4ti-bin/bin/ttbin2oth', '-89', 'sav', n + '.bin', n], cwd=d, check=True,
                       stdout=subprocess.DEVNULL)
        print(n, len(v), 'bytes', f'place {v[37]}, {v[36]} people' if len(v) > 40 else '')


def differ(got, want):
    bad = [n for n in want if got.get(n) != want[n]]
    print('saves:', 'identical: ' + ' '.join(want) if not bad else 'DIFFERENT: ' + ' '.join(bad))
    return bool(bad)


def base(core, chapter, d):
    argv, sys.argv = sys.argv, ['ti-3ds']
    loader = importlib.machinery.SourceFileLoader('ti3ds_cli', ROOT + '/tools/bin/ti-3ds')
    cli = importlib.util.module_from_spec(importlib.util.spec_from_loader('ti3ds_cli', loader))
    loader.exec_module(cli)
    sys.argv = argv
    want = kept(d)
    out = d + '/saves-base.t3s'
    shutil.copy(cli.prepare([f'{d}/{n}.89y' for n in want], 'hw3', 'yes'), out)     # archived: in RAM a battle would not start
    state = cli.prepare([core, chapter], out, None)
    fft, story = emulator()
    e = fft.Emu.start(state)
    try:
        e.post('/run?prog=fftstory&args=')
        e.post('/wait')
        e.frames(900)
        open(d + '/title.png', 'wb').write(e.get_raw('/screen'))
        bad = differ({n: story.variable(e, n) for n in want}, want)
    finally:
        e.stop()
    print('base', out, '- read', d + '/title.png')
    return bad


if __name__ == '__main__':
    a = [os.path.abspath(x) if i else x for i, x in enumerate(sys.argv[1:])]
    if len(a) == 3 and a[0] == 'take':
        take(a[1], a[2])
    elif len(a) == 4 and a[0] == 'base':
        sys.exit(base(a[1], a[2], a[3]))
    elif len(a) == 3 and a[0] == 'same':
        sys.exit(differ(saves(a[1]), kept(a[2])))
    else:
        sys.exit(__doc__)
