#!/usr/bin/env python3
"""FFT's test states: moments of the shipped packages prepared on ti3ds-pc, ready to open in
TiEmu with `ti-push NAME` so the person tests right where it matters.

    ti3ds_states.py CORE.89g CHAPTER.89g [--keep DIR] [--only NAME ...]

Each moment is reached by RAM (fftmem's State fields), not by timing, saved as a .t3s and
turned into TiEmu's named state test-NAME (tools/bin/ti-push). The cache is real-check's
(installed and battle states per package pair), so after a guard this takes seconds.
"""
import argparse
import subprocess
import sys
from pathlib import Path

import ti3ds_fft as t3
import ti3ds_check


def build_label():
    """the commit, "+changes" when what is BUILT differs from it (tools and docs do not count)"""
    git = ['git', '-C', str(t3.ROOT)]
    head = subprocess.run(git + ['rev-parse', '--short', 'HEAD'], capture_output=True, text=True).stdout.strip()
    built = subprocess.run(git + ['diff', '--quiet', 'HEAD', '--', 'runtime', 'lib', 'games/fft',
                                  ':!games/fft/tools', ':!*.md', ':!games/fft/campaign/Makefile']).returncode
    return (head or '?') + (' +changes' if built else '')


def to_ramza_menu(emu):
    emu.datasheet(True)
    if emu.find_state() is None:
        sys.exit('no battle State')
    emu.watch_fft()
    emu.until('banner', 'eq', 0, max=900)
    emu.until('act', 'eq', 0, max=8000)
    emu.until('mode', 'eq', t3.mode('MENU'), max=900)
    emu.frames(30)


def moments(installed, battle, tmp):
    """{name: (description, .t3s)} for every moment, each reached on its own run."""
    out = {'home': ("HOME, cœur et chapitre 1 installés : tape fftstory()", installed)}

    emu = t3.Emu.start(installed)                            # the title screen
    try:
        emu.post('/run?prog=fftstory&args='); emu.post('/wait'); emu.frames(240)
        emu.save(tmp / 'title.t3s')
        out['title'] = ("Écran titre de fftstory() : New Game / Continue", tmp / 'title.t3s')
    finally:
        emu.stop()

    out['orbonne'] = ("Orbonne, la bataille commence (bannière BATTLE START)", battle)

    emu = t3.Emu.start(battle)
    try:
        to_ramza_menu(emu)
        emu.save(tmp / 'ramza-menu.t3s')
        out['ramza-menu'] = ("Orbonne, premier tour de Ramza : menu ouvert", tmp / 'ramza-menu.t3s')
        emu.post('/state/save?name=menu')
        for _ in range(6):                                   # Move
            emu.keys('ENTER', gap=30)
            if emu.read('mode') == t3.mode('TARGET'):
                break
        if emu.read('mode') != t3.mode('TARGET'):
            sys.exit('ramza-move: Move never opened')
        emu.save(tmp / 'ramza-move.t3s')
        out['ramza-move'] = ("Orbonne, Move de Ramza : portée affichée, choisis une case", tmp / 'ramza-move.t3s')
        emu.post('/state/load?name=menu')
        # Settings ([CATALOG]: on the turn menu [MODE] describes the entry since 2026-12-06,
        # CHOICE_MENU.md rule 10), then [alpha]: DEBUG. Held 8 frames as a hand does: the
        # 3-frame tap of emu.keys() was missed by the settings module depending on the frame's
        # phase (2026-12-04, LZSA1 poses moved the phase; the old build missed taps too).
        for k in ('CATALOG', 'ALPHA'):
            emu.post('/script', f'0 {k}\n8\n'.encode()); emu.frames(20)
        if emu.read('config') != 2:
            sys.exit(f"debug: the DEBUG page did not open (page {emu.read('config')})")
        emu.save(tmp / 'debug.t3s')
        out['debug'] = ("Orbonne, page DEBUG ouverte : God mode, Fast AI, Cast action, Skip fight",
                        tmp / 'debug.t3s')
    finally:
        emu.stop()
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('core', type=Path)
    ap.add_argument('chapter', type=Path)
    ap.add_argument('--keep', type=Path, default=Path('x/ti3ds-check'))
    ap.add_argument('--only', nargs='*')
    a = ap.parse_args()
    a.keep.mkdir(parents=True, exist_ok=True)
    battle = ti3ds_check.prepare(a.core, a.chapter, a.keep)
    installed = battle.with_name(battle.name.replace('battle-', 'installed-'))
    tmp = a.keep / 'states'                                  # kept: tiemu_vs_ti3ds.py replays them
    tmp.mkdir(exist_ok=True)
    build = build_label()
    push = t3.ROOT / 'tools/bin/ti-push'
    for name, (desc, state) in moments(installed, battle, tmp).items():
        if a.only and name not in a.only:
            continue
        subprocess.run([sys.executable, str(push), name, '--make', str(state), '--desc', desc, '--build', build],
                       check=True)
    return 0


if __name__ == '__main__':
    sys.exit(main())
