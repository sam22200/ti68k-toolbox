#!/usr/bin/env python3
"""Bring a tree's generated actor and blade banks to LZSA1, in place; nothing to do once done.

The engine decodes actor frames and blades with LZSA1 since 2026-12-04 (twice and 1.4 times
ZX0's speed). These banks are generated locally and never committed, and no make rule
regenerates them from their scripts, so a tree built before still holds ZX0 streams the
engine would misread. Run by `make packed` (and the PC builds) in campaign and opening:
- root weapons.h without BLADE_MARK: tools/weapons.py from the disc (fftw.bin with it);
- opening/data/units.h without common_actors.LZSA1_MARK, or a ffcw that is not fftw's
  blades: tools/common_actors.py, which decodes the old ZX0 frames itself;
then the rewritten banks' .89y. The views are tools/view_split.py's (R6-R9 -> RA/RB).
usage: lzsa1_data.py DISC
"""
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE / 'tools'))
import common_actors  # noqa: E402

BLADE_MARK = '// Blades are LZSA1 streams.'      # written by tools/weapons.py
FOLDERS = {'opening': ('ffoa',), 'campaign': ('ffga',)}


def wrap(path):
    subprocess.run([HERE / '../../tools/gcc4ti-bin/bin/ttbin2oth', '-89', 'dat', path.name, path.stem],
                   cwd=path.parent, check=True, capture_output=True)
    variable = path.with_suffix('.89y')
    data = bytearray(variable.read_bytes()); data[0x49] = 3; variable.write_bytes(data)


def main():
    if not all((HERE / f).exists() for f in ('weapons.h', 'fftw.bin', 'opening/data/units.h')):
        return                    # nothing generated yet: `make assets` writes LZSA1 from the start
    if BLADE_MARK not in (HERE / 'weapons.h').read_text():
        if not Path(sys.argv[1]).exists():
            sys.exit('lzsa1_data: weapons.h holds ZX0 blades and the local disc is missing (%s)' % sys.argv[1])
        print('lzsa1_data: blades to LZSA1 (tools/weapons.py)')
        subprocess.run([sys.executable, HERE / 'tools/weapons.py', sys.argv[1], HERE / 'weapons.h'], check=True)
    blades = (HERE / 'fftw.bin').read_bytes()[common_actors.BODY:]
    stale = [str(f.relative_to(HERE)) for f in
             [HERE / chapter / 'data/ffcw.bin' for chapter in FOLDERS] + [HERE / chapter / 'data/weapons.h' for chapter in FOLDERS]
             if not f.exists() or (f.suffix == '.bin' and f.read_bytes() != blades)
             or (f.suffix == '.h' and BLADE_MARK not in f.read_text())]
    if common_actors.LZSA1_MARK not in (HERE / 'opening/data/units.h').read_text():
        stale.append('ffca (ZX0 frames)')
    if not stale:
        return
    print('lzsa1_data: actors and blades to LZSA1 (tools/common_actors.py):', ', '.join(stale))
    subprocess.run([sys.executable, HERE / 'tools/common_actors.py'], check=True)
    for chapter, own in FOLDERS.items():
        for name in common_actors.BANKS + ('ffcw',) + own:
            path = HERE / chapter / 'data' / (name + '.bin')
            if path.exists(): wrap(path)


if __name__ == '__main__':
    main()
