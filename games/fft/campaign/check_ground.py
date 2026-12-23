#!/usr/bin/env python3
"""The traps and hidden items of every shipped map fire where the disc puts them.

Each map of packages/shipped.json is loaded in the PC battle with the files it ships
(descriptor, terrain, views) and the core's own ffcj; Ramza walks onto each of the map's four
Move-Find records (BATTLE.BIN 0x800F5E74, position / flags / rare / common), without
Move-Find Item (the trap, or nothing) and with it (rare at Brave 0, common at Brave 100), then
wins, saves and comes back: found once, for good, the trap still armed (check_ground.c). A
map shipped later is covered with no line to add.
"""
import json
import subprocess
import sys
import tempfile
from pathlib import Path

from check import shared_contour_banks
from check_flow import HERE, ROOT, data_links, run

sys.path.insert(0, str(HERE.parent / 'tools'))
import battle
import core_audit

TABLE = 0x800F5E74 - battle.BAT


def entries(bat, m):
    """The map's four records as x, z, layer, flags, rare, common."""
    rows = [bat[TABLE + 16 * m + 4 * i:TABLE + 16 * m + 4 * i + 4] for i in range(4)]
    return [v for p, f, rare, common in rows for v in (p >> 4, p & 15, f >> 7, f, rare, common)]


def main():
    bat = battle.Disc(str(core_audit.DEFAULT_DISC)).bat
    out = HERE / 'x/ground'
    out.mkdir(parents=True, exist_ok=True)
    run(['cc', '-std=gnu99', '-O1', '-g', '-w', '-o', out / 'pc', HERE / 'check_ground.c',
         ROOT / 'runtime/core/rt_core.c', ROOT / 'runtime/platform-sw/rt_sw.c'])
    banks = shared_contour_banks(out / 'banks')      # ffcu with the contours, as a package has it
    bad = 0
    for e in json.loads((HERE / 'packages/shipped.json').read_text())['maps']:
        with tempfile.TemporaryDirectory(prefix='fft-ground-') as name:
            data = Path(name)
            data_links(data)
            data_links(data, banks)
            for part in ('d', 'a', 'i') + tuple('v%d' % r for r in range(4)):
                src = part if part[0] != 'v' or int(part[1]) in e['keep'] else 'v%d' % e['keep'][0]
                link = data / ('ffg%s.bin' % part)
                link.unlink(missing_ok=True)
                link.symlink_to(HERE / ('data/ff%s%s.bin' % (e['prefix'], src)))
            r = subprocess.run([str(out / 'pc'), str(e['map']), *map(str, entries(bat, e['map']))],
                               cwd=data, text=True, capture_output=True)
        print(e['name'] + ', ' + r.stdout.strip() + (' exit %d %s' % (r.returncode, r.stderr[-300:]) if r.returncode else ''))
        bad += r.returncode != 0
    sys.exit('check_ground: %d map(s) wrong' % bad if bad else 0)


if __name__ == '__main__':
    main()
