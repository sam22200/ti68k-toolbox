#!/usr/bin/env python3
"""Every shipped effect bank must fit the pool the SMALLEST map can offer.

An effect's parts are unpacked into blocks the battle already owns (fx_baked.inc):

    block 0  the companion's block   FFT_CORE_COMPANION_MAX   (core_limits.h)
    block 1  the pathfinding buffer  NAV_FLOOR                (fft.c)

Block 1 is the trap this check exists for. `nav_reserve` sizes that buffer from
the loaded map -- `MAP_N * 20` bytes -- so a map smaller than the one the banks
were exported against offers LESS than the exporter was promised, the borrow
takes its `raw > cap` exit and the bank stands down: the wash runs, the map
dims, no picture is ever drawn, and the damage still lands (campaign/QA.md B10,
Orbonne 2,800 against Stasis Sword's 2,841). `NAV_FLOOR` makes the promise real;
this check makes sure nobody quietly breaks it again -- by raising a bank, by
lowering the floor, or by letting `FX_POOL` drift from either.

    effect_pool_check.py [DATA_DIR]     default games/fft/campaign/data
"""
import re
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
FFT = HERE.parent


def constant(path, name):
    m = re.search(r'^#define\s+%s\s+(\d+)U?' % name, path.read_text(), re.M)
    if not m:
        sys.exit('effect_pool_check: %s not found in %s' % (name, path))
    return int(m.group(1))


def fx_pool(makefile):
    m = re.search(r'^FX_POOL\s*:?=\s*([0-9,]+)', makefile.read_text(), re.M)
    if not m:
        sys.exit('effect_pool_check: FX_POOL not found in %s' % makefile)
    return [int(v) for v in m.group(1).split(',')]


def parts(blob):
    """(raw, packed) per part of an FFZ5 bank, or None for anything else."""
    if blob[:4] != b'FFZ5':
        return None
    n = blob[4]
    return [(int.from_bytes(blob[10 + 6 * i + 2:10 + 6 * i + 4], 'big'),
             int.from_bytes(blob[10 + 6 * i + 4:10 + 6 * i + 6], 'big')) for i in range(n)]


def main():
    data = Path(sys.argv[1]) if len(sys.argv) > 1 else FFT / 'campaign/data'
    pool = [constant(FFT / 'core_limits.h', 'FFT_CORE_COMPANION_MAX'),
            constant(FFT / 'fft.c', 'NAV_FLOOR')]
    quoted = fx_pool(FFT / 'campaign/Makefile')
    bad = 0
    # ONE DEFINITION, UNDER NO FLAG. nav_reserve() is compiled in MOD_SCENARIO, an
    # image built without the effect flags: a floor defined under FFT_FX_BANKS was
    # 0 there, Orbonne reserved 2,800 and Stasis Sword stood down (QA.md B10b).
    floors = re.findall(r'^\s*#\s*define\s+NAV_FLOOR\b', (FFT / 'fft.c').read_text(), re.M)
    if len(floors) != 1:
        print('FAIL fft.c defines NAV_FLOOR %u times: one definition, under no flag' % len(floors))
        bad += 1
    if quoted != pool:
        print('FAIL FX_POOL %s but the battle guarantees %s' % (quoted, pool))
        bad += 1
    banks = sorted(data.glob('ffe[0-9]*.bin'))
    if not banks:
        sys.exit('effect_pool_check: no bank in %s' % data)
    for b in banks:
        p = parts(b.read_bytes())
        if p is None:
            continue
        if len(p) > len(pool):
            print('FAIL %s wants %u blocks, the pool has %u' % (b.name, len(p), len(pool)))
            bad += 1
            continue
        for i, (raw, _) in enumerate(p):
            if raw > pool[i]:
                print('FAIL %s part %u is %u bytes, block %u offers %u'
                      % (b.name, i, raw, i, pool[i]))
                bad += 1
    # the groups the package ships (effect_group.py) hold these very banks
    held = {}
    for g in data.glob('ffeb[0-9].bin'):
        b = g.read_bytes()
        for i in range(struct.unpack_from('>H', b, 4)[0]):
            n, at = struct.unpack_from('>HH', b, 6 + 4 * i)
            held['ffe%s%02d' % (g.stem[4], n)] = b[at:]
    for b in banks if held else ():
        if not held.get(b.stem, b'').startswith(b.read_bytes()):
            print('FAIL %s is not in its group as it stands' % b.stem); bad += 1
    print('effect pool: %u banks, blocks %s, failures %u' % (len(banks), pool, bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
