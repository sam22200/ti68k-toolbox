#!/usr/bin/env python3
"""Build `ffex`, the archived ability -> effect-bank index.

    effect_index.py OUT.bin  ABIL:NAME:HEAD  [ABIL:NAME:HEAD ...]

Adding an effect to the game is a line here plus its bank; removing one is
deleting the line. The engine reads this and nothing else: no compiled table, no
rebuilt core. An ability absent from the index has no bank and plays its ordinary
action, which is also what CATALOG's switch and a missing `ffex` give.

  'FXIX' | count u16 | per entry: abil u16, head u8, 0 u8, name[8]
"""
import struct, sys
from pathlib import Path

def main(argv):
    if len(argv) < 2:
        print(__doc__); return 2
    out, rows = Path(argv[1]), argv[2:]
    data = struct.pack('>4sH', b'FXIX', len(rows))
    for r in rows:
        abil, name, head = r.split(':')
        n = name.encode()[:8]
        data += struct.pack('>HBB', int(abil, 0), int(head), 0) + n + bytes(8 - len(n))
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(data)
    print('ffex : %d effets, %d octets' % (len(rows), len(data)))
    return 0

if __name__ == '__main__':
    sys.exit(main(sys.argv))
