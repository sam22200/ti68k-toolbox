#!/usr/bin/env python3
"""The battle renderer's per-unit state (Work's covers, blit cache, poses) read from TiEmu's RAM.

fftmem.py reads State, which it finds by signature. Work sits at a variable offset in the
scene block, so it is found the same way: by a unit's cover, whose first bytes are the
unit's world feet position, depth and view -- give them for one unit (as the PC prints
them, e.g. `W->cover[0]` in a probe) and the rest follows from the layout.

    fftwork.py X Y DEPTH ROT [UNIT]      e.g. 176 52 8 2 0  (Ramza at Orbonne's start, view 2)
"""
import struct
import sys

import fftmem


def main():
    x, y, depth, rot = (int(a) for a in sys.argv[1:5])
    unit = int(sys.argv[5]) if len(sys.argv) > 5 else 0
    L = fftmem.layout()
    tm = fftmem.timem()
    mem, base = tm.locate(tm.tiemu_pid())
    mem.seek(base)
    d = mem.read(tm.RAM)
    sig = struct.pack('>hhBB', x, y, depth, rot)
    hits = []
    at = d.find(sig)
    while at >= 0:
        hits.append(at)
        at = d.find(sig, at + 1)
    if not hits:
        sys.exit('fftwork: no cover with that signature in RAM')
    for h in hits:
        w = h - L['Work__cover'] - unit * L['Cover']
        print(f'Work candidate at 0x{w:05X} (cover[{unit}] at 0x{h:05X})')
        for i in range(fftmem.Battle().lay['UNITS']):
            c = w + L['Work__cover'] + i * L['Cover']
            cx, cy = struct.unpack_from('>hh', d, c)
            r0, r1 = d[c + L['Cover__r0']], d[c + L['Cover__r1']]
            bv, b0, b1 = d[c + L['Cover__bvalid']], d[c + L['Cover__b0']], d[c + L['Cover__b1']]
            bkey = struct.unpack_from('>H', d, c + L['Cover__bd'])[0]
            akey = struct.unpack_from('>H', d, w + L['Work__actor_key'] + 2 * i)[0]
            rows = d[c + L['Cover__bc'] + 1:c + L['Cover__bc'] + 1 + 10 * max(0, b1 - b0)]
            # a composed row: light long, dark long, opaque mask word (0 bits are drawn)
            opaque = sum(16 - bin(struct.unpack_from('>H', rows, 10 * k + 8)[0]).count('1')
                         for k in range(len(rows) // 10))
            print(f'  u{i:<2} cover ({cx},{cy}) d{d[c + 4]} rot{d[c + 5]} rows {r0}-{r1}'
                  f' | blit valid {bv} rows {b0}-{b1} key {bkey:04X} opaque px {opaque}'
                  f' | pose key {akey:04X}')


if __name__ == '__main__':
    main()
