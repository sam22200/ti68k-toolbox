#!/usr/bin/env python3
"""Build `ffex`, the archived ability -> effect-bank index.

    effect_index.py OUT.bin  ABIL:NAME:HEAD  [ABIL:NAME:HEAD ...]
    effect_index.py OUT.bin  ABIL:@PRIM:HEAD:TICKS     (a native renderer)

The `*` below rides on the HEAD in both forms, native included --
`0x02c:@3:82*:64` and not `...:64*`.

A `*` after the HEAD -- `0x02c:ffe047:74*` -- marks an effect the original plays
ONCE OVER THE AREA, after which the victims are walked for their numbers alone;
without it the whole animation replays on each victim in turn. It is a property
of the effect FILE and is read off its cast records' origin by
`effect_anim.py --ti-plan`, which prints it as "played". Of the seventy-five of
the ripping plan, 53 are per victim and 12 carry the star. It rides in the top
bit of `prim` (fx_bank.h, FXI_GLOBAL).

Adding an effect to the game is a line here plus its bank; removing one is
deleting the line. The engine reads this and nothing else: no compiled table, no
rebuilt core. An ability absent from the index has no bank and plays its ordinary
action, which is also what CATALOG's switch and a missing `ffex` give.

  'FXIX' | count u16 | per entry: abil u16, head u8, prim u8, name[8]

An entry whose NAME starts with `@` is a NATIVE one: the engine's own renderer
draws it, there is no bank and nothing is archived. `prim` is the renderer's id
(fx_play.inc's FXN_*) and the first two bytes of `name` carry the wash's length
in ticks, which a bank would otherwise have given. That is how FFT's thirty
routine families come across: `update_ring_stack_mesh_state` alone is
thirty-one of the 199 effect files.
"""
import struct, sys
from pathlib import Path


def err(row, why):
    print('effect_index: %s : %s' % (row, why), file=sys.stderr)
    return 2

def main(argv):
    if len(argv) < 2:
        print(__doc__); return 2
    out, rows = Path(argv[1]), argv[2:]
    data = struct.pack('>4sH', b'FXIX', len(rows))
    for r in rows:
        f = r.split(':')
        if len(f) == 4 and f[1].startswith('@'):      # ABIL:@PRIM:HEAD:TICKS
            abil, prim, head, ticks = f[0], int(f[1][1:], 0), f[2], int(f[3], 0)
            head, star = head.rstrip('*'), head.endswith('*')
            if prim & 0x80: return err(r, 'primitive id over 127')
            data += struct.pack('>HBBH', int(abil, 0), int(head),
                                prim | (0x80 if star else 0), ticks) + bytes(6)
            continue
        abil, name, head = f
        head, star = head.rstrip('*'), head.endswith('*')
        n = name.encode()[:8]
        data += struct.pack('>HBB', int(abil, 0), int(head), 0x80 if star else 0) \
                + n + bytes(8 - len(n))
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(data)
    print('ffex : %d effets, %d octets' % (len(rows), len(data)))
    return 0

if __name__ == '__main__':
    sys.exit(main(sys.argv))
