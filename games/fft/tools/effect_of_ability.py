#!/usr/bin/env python3
"""Which EFFECT/E###.BIN an ability loads, read off the original's RAM.

There is no ability-to-effect table on the disc (fft-assets, disc-map.md), so the
mapping can only be observed. The effect file is copied into RAM whole when the
ability plays, and its first 44 bytes -- the little-endian 0x40 and the ten-entry
section offset table -- are distinctive per file. Stage the ability, drive the
menu to it, and scan RAM for every candidate's header.

    effect_of_ability.py SET INDEX        e.g. 0x1d 0 -> Stasis Sword
"""
import os, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '../../../.claude/skills/ti-port-ps1/scripts'))
sys.path.insert(0, HERE)
import core_audit, extract, oracle                       # noqa: E402
from psxrun import PSX                                   # noqa: E402
STATE = os.path.join(HERE, '../../../sources/fft_ps1/gariland_t1.state')


def stage(psx, skill_set, mp=99):
    """Ramza with that set as his own, all of it learned, and MP to spend
    (capture_ability.py, which cannot be imported: it runs on import)."""
    a = oracle.UNITS + oracle.UNIT_SIZE * oracle.ATTACKER
    psx.write(a + 0x12, skill_set)
    for k in range(0x90, 0xb0):
        psx.write(a + k, 0xFF)
    psx.write(a + 0x91, psx.read(a + 0x91) | 0x08)
    for off in (0x2c, 0x2e):
        psx.write(a + off, mp, 2)

SIG = 44


def signatures():
    disc, files = extract.disc_files(str(core_audit.DEFAULT_DISC))
    out = {}
    for name, where in files.items():
        if not name.startswith('EFFECT/E') or where[1] < SIG:
            continue
        head = disc.read(where[0], SIG)
        # Data files open with the little-endian 0x28 and a ten-entry offset
        # table; the other 110 are MIPS routines. Both are distinctive, and
        # EFFECT_ALL=1 scans for both -- Holy Explosion is not a data file.
        if head[:4] != b'\x28\x00\x00\x00' and not os.environ.get('EFFECT_ALL'):
            continue
        out.setdefault(bytes(head), []).append(int(name[8:11]))
    return out


def main():
    skill_set, index = int(sys.argv[1], 0), int(sys.argv[2], 0)
    sigs = signatures()
    print('%d signatures d\'effets distinctes' % len(sigs), flush=True)
    psx = PSX(str(core_audit.DEFAULT_DISC))
    psx.load(STATE)
    stage(psx, skill_set)
    a = oracle.UNITS + oracle.UNIT_SIZE * oracle.ATTACKER
    script = ('DOWN:30 CIRCLE:40 DOWN:20 CIRCLE:80 ' + 'DOWN:20 ' * index
              + 'CIRCLE:80 CIRCLE:80 LEFT:40 CIRCLE:80 CIRCLE:80 CIRCLE:600 ')
    keys = oracle.taps(script)
    seen = {}
    for f in range(len(keys) + 420):
        psx.write(a + 0x2c, 99, 2); psx.write(a + 0x2e, 99, 2)
        psx.pressed = keys[f] if f < len(keys) else 0
        psx.run()
        if os.environ.get('EFFECT_SHOTS') and f % 20 == 0:
            os.makedirs(os.environ['EFFECT_SHOTS'], exist_ok=True)
            psx.image().save('%s/%04d.png' % (os.environ['EFFECT_SHOTS'], f))
        if f % 20 or f < 200:
            continue
        ram = bytes(psx.ram)
        for head, ids in sigs.items():
            at = ram.find(head)
            if at >= 0:
                for i in ids:
                    seen.setdefault(i, []).append((f, at))
    if not seen:
        print('aucun effet reconnu en RAM'); return 1
    for i in sorted(seen, key=lambda k: -len(seen[k])):
        f0 = seen[i][0]
        print('  E%03d  vu sur %d releves, d\'abord frame %d a 0x%06x'
              % (i, len(seen[i]), f0[0], f0[1]))
    return 0


sys.exit(main())
