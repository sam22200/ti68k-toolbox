#!/usr/bin/env python3
"""Build `ffex`, the archived ability -> effect-bank index.

    effect_index.py OUT.bin  ABIL:NAME:HEAD[:FLIGHT]  [ABIL:NAME:HEAD ...]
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
                   | then, after the records, the native entries' shape tables

A native entry's `name[8]` is: ticks u16, table offset u16, row count u16, and
two spare. The offset is counted from the first byte AFTER the records, and the
table there is `N, PEAK, TAIL` then N rows of `dy, cx, cy+128, rx, ry` --
exactly the `FxKey` the engine reads, in place, out of the archive. That is
what keeps the promise below: adding an effect is a data change.

An entry whose NAME starts with `@` is a NATIVE one: the engine's own renderer
draws it, there is no bank and nothing is archived. `prim` is the renderer's id
(fx_play.inc's FXN_*) and the first two bytes of `name` carry the wash's length
in ticks, which a bank would otherwise have given. That is how FFT's thirty
routine families come across: `update_ring_stack_mesh_state` alone is
thirty-one of the 199 effect files.
"""
import struct, sys
from pathlib import Path


PRIM_PROGRAM = 127      # fx_play.inc FXN_PROGRAM: the payload is a program
PRIM_PROGRAM_Z = 126    # ...and the same, ZX0 packed: u16 raw size then the stream


def err(row, why):
    print('effect_index: %s : %s' % (row, why), file=sys.stderr)
    return 2

def main(argv):
    if len(argv) < 2:
        print(__doc__); return 2
    out, rows = Path(argv[1]), argv[2:]
    data = struct.pack('>4sH', b'FXIX', len(rows))
    # THE SHAPE TABLES RIDE IN THE SAME FILE, after the fixed records. Compiled
    # in they were ~350 bytes of battle resident per effect and a rebuilt core,
    # which is the one thing the header of `fx_bank.h` promises this index does
    # NOT cost. Each native entry keeps an offset and a row count into the
    # payload, in the four bytes of `name` its ticks do not use.
    tables, payload = [], b''
    for r in rows:
        f = r.split(':')
        if len(f) >= 4 and f[1].startswith('@'):      # ABIL:@PRIM:HEAD:TICKS[:TABLE.bin]
            abil, prim, head, ticks = f[0], int(f[1][1:], 0), f[2], int(f[3], 0)
            head, star = head.rstrip('*'), head.endswith('*')
            if prim & 0x80: return err(r, 'primitive id over 127')
            off = rowcount = 0
            if len(f) > 4 and f[4]:
                blob = Path(f[4]).read_bytes()
                if prim in (PRIM_PROGRAM, PRIM_PROGRAM_Z):
                    # A RECORDED PROGRAM, not a shape table: the per-effect
                    # logic resolved once offline (tools/effect_program.py).
                    # `rowcount` carries its SIZE, which the player bounds
                    # every read against.
                    off, rowcount = len(payload), len(blob)
                    if rowcount != len(blob):
                        return err(r, '%s : programme trop grand (%d octets)' % (f[4], len(blob)))
                elif len(blob) < 3 or len(blob) != 3 + 5 * blob[0]:
                    return err(r, '%s : table mal formee (%d octets)' % (f[4], len(blob)))
                else:
                    off, rowcount = len(payload), blob[0]
                payload += blob
                tables.append((f[4], len(blob)))
            # ...and the two spare bytes the record still owes: an entry is
            # FXI_ENTRY (12) bytes whatever it holds, and a short one slides
            # every record after it.
            data += struct.pack('>HBBHHH', int(abil, 0), int(head),
                                prim | (0x80 if star else 0), ticks, off, rowcount) + bytes(2)
            continue
        abil, name, head = f[:3]
        flight = int(f[3]) if len(f) > 3 else 0     # a bank that leaves the caster (FXI_FLIGHT)
        head, star = head.rstrip('*'), head.endswith('*')
        n = name.encode()
        if len(n) > 7: return err(r, 'bank name over 7 letters')
        data += struct.pack('>HBB', int(abil, 0), int(head), 0x80 if star else 0) \
                + n + bytes(7 - len(n)) + bytes((flight,))
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(data + payload)
    print('ffex : %d effets, %d octets (%d d index + %d de tables%s)'
          % (len(rows), len(data) + len(payload), len(data), len(payload),
             ''.join(', %s %d' % (Path(n).stem, b) for n, b in tables)))
    return 0

if __name__ == '__main__':
    sys.exit(main(sys.argv))
