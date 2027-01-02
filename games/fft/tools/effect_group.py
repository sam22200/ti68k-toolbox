#!/usr/bin/env python3
"""The effect banks in a few variables: `ffeb<h>` holds every `ffe<h>NN`.

    effect_group.py OUT_DIR ffe002.bin ffe017.bin ...

Each installed variable takes ~47 bytes of the RAM a battle has left (2026-12: 286 bytes free at
the lowest), and the plan is 48 effects. One variable a bank would take 2 KB; the index `ffex`
and every tool keep the bank's own name, the engine looks inside the group (fx_baked.inc).

  'FXG1' | count u16 | count x (number in the hundred u16, offset u16) | the banks, each even
"""
import struct, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import chapter_packages                                  # noqa: E402

LIMIT = 65000        # one variable, as the other banks of the package


def main(out, files):
    groups = {}
    for f in map(Path, files):
        groups.setdefault(f.stem[3], []).append((int(f.stem[4:]), f.read_bytes()))
    for h, banks in sorted(groups.items()):
        banks.sort()
        at, table, body = 6 + 4 * len(banks), b'', b''
        for n, data in banks:
            table += struct.pack('>HH', n, at + len(body))
            body += data + bytes(len(data) & 1)
        data = struct.pack('>4sH', b'FXG1', len(banks)) + table + body
        name = 'ffeb' + h
        if len(data) > LIMIT:
            sys.exit('effect_group: %s is %d bytes, above %d: split the hundred' % (name, len(data), LIMIT))
        (Path(out) / (name + '.bin')).write_bytes(data)
        var = chapter_packages.Variable(name, 0x1c, 3, data + b'\0dat\0\xf8')
        (Path(out) / (name + '.89y')).write_bytes(chapter_packages.group_bytes([var], single=True))
        print('%s : %d effets, %d octets' % (name, len(banks), len(data)))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2:])
