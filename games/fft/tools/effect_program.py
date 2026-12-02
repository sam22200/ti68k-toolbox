#!/usr/bin/env python3
"""Turn a recorded effect into a PROGRAM OF SHAPES the engine replays.

Why
---
The per-effect logic -- the phases, the ramps, the hashes, the constants --
is 7,997 bytes of the battle resident for Holy and Meteor alone, and the
resident is the one hard AMS limit (65,514). Thirty generator families are
waiting behind those two, so that number is the wall: a primitive apiece and
the layer never ships.

It does not have to be code. Everything the logic decides is a function of the
WASH TICK, so it can be decided once, here, and stored: per tick, the drawing
calls with their arguments already resolved. The engine then keeps only the
drawing routines -- which are shared and do not grow with the number of effects
-- and walks a list.

And the list is not a second implementation. It is RECORDED FROM THE FIRST ONE:
a PC build with `-DFFT_FX_RECORD` draws exactly as it always did and logs every
call it makes (`fx_play.inc`, `FXR`). What comes out replays bit for bit by
construction, and the checksums say so: Meteor 296A, Holy 1261.

    effect_program.py REC.txt OUT.bin

Format
------
    u16 ticks
    u16 offset[ticks]        from the start of the stream, 0xFFFF for "nothing"
    u8  camera[ticks]        the pan the frame is composed against, in rows
    stream: per tick, u8 count, then that many ops

    op: u8 code then its arguments, coordinates s16, the rest u8

    0 fill   light u8, dark u8                  (the two memsets)
    1 disc   x s16, y s16, r u8, level u8, edge u8
    2 dot    x s16, y s16, white u8
    3 half   x s16, y s16, rx u8, ry u8, level u8, lumpy u8, dir s8
    4 cone   x s16, y s16, rx u8, len u8, level u8, lumpy u8
    5 blob   x s16, y s16, rx u8, ry u8, lumpy u8
    6 column x0 s16, x1 s16, y1 s16, pat u8
    7 beam   cx s16, y0 s16, y1 s16, w u8, pat u8
    8 flare  cx s16, cy s16, r u8
    9 dots   n u8, x s16, y s16, white u8, then n-1 x (dx s8, dy s8, white u8)

`dots` is what makes a scatter affordable. Holy throws twenty-four of them a
tick -- its sparks, and the original's box is 125 wide against a column a fifth
of that, so most of that width IS the scatter -- and at six bytes a dot that
was nine kilobytes of the fourteen. Written as one run with the positions delta
coded it is three bytes a dot, and the whole effect drops under the pool block
it has to unpack into.

A GLOBAL effect (`*` in the index) is anchored to the SCREEN, so its
coordinates are stored as recorded. Any other is anchored to its victim, so
they are stored relative to the anchor the recording carries and the engine
adds its own back. Getting that backwards puts the effect on the wrong tile
for every victim but the one it was filmed on.
"""
import struct
import sys
from pathlib import Path

CODES = {'fill': 0, 'disc': 1, 'dot': 2, 'half': 3, 'cone': 4, 'blob': 5,
         'column': 6, 'beam': 7, 'flare': 8, 'dots': 9}


def pack_op(op, a, rel):
    """One call, as bytes. `rel` is (dx, dy) to subtract from coordinates."""
    def s16(v):
        v = max(-32768, min(32767, int(v)))
        return struct.pack('>h', v)

    def u8(v):
        return bytes((max(0, min(255, int(v))),))

    def s8(v):
        return struct.pack('>b', max(-128, min(127, int(v))))

    c = bytes((CODES[op],))
    rx, ry = rel
    if op == 'fill':
        return c + u8(a[0]) + u8(a[1])
    if op == 'disc':
        return c + s16(a[0] - rx) + s16(a[1] - ry) + u8(a[2]) + u8(a[3]) + u8(a[4])
    if op == 'dot':
        return c + s16(a[0] - rx) + s16(a[1] - ry) + u8(a[2])
    if op == 'half':
        return c + s16(a[0] - rx) + s16(a[1] - ry) + u8(a[2]) + u8(a[3]) \
                 + u8(a[4]) + u8(a[5]) + s8(a[6])
    if op == 'cone':
        return c + s16(a[0] - rx) + s16(a[1] - ry) + u8(a[2]) + u8(a[3]) + u8(a[4]) + u8(a[5])
    if op == 'blob':
        return c + s16(a[0] - rx) + s16(a[1] - ry) + u8(a[2]) + u8(a[3]) + u8(a[4])
    if op == 'column':
        return c + s16(a[0] - rx) + s16(a[1] - rx) + s16(a[2] - ry) + u8(a[3])
    if op == 'beam':
        return c + s16(a[0] - rx) + s16(a[1] - ry) + s16(a[2] - ry) + u8(a[3]) + u8(a[4])
    if op == 'flare':
        return c + s16(a[0] - rx) + s16(a[1] - ry) + u8(a[2])
    raise SystemExit('effect_program: op inconnu %s' % op)


def pack_dots(dots, rel):
    """A run of dots: the first in full, the rest as steps from the one before.

    Out of range for a step byte, the run is cut and a fresh one started by the
    caller's loop -- except that it never happens in practice: a scatter is
    hashed into a box a few dozen pixels wide.
    """
    rx, ry = rel
    out = bytearray([CODES['dots'], len(dots)])
    px = py = None
    for x, y, w in ((d[0] - rx, d[1] - ry, d[2]) for d in dots):
        if px is None:
            out += struct.pack('>hhB', max(-32768, min(32767, x)),
                               max(-32768, min(32767, y)), w & 255)
        else:
            out += struct.pack('>bbB', max(-128, min(127, x - px)),
                               max(-128, min(127, y - py)), w & 255)
        px, py = x, y
    return bytes(out)


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    rec, out = Path(argv[1]), Path(argv[2])
    per_tick, anchors, glob, cam = {}, {}, 0, {}
    for line in rec.read_text().splitlines():
        f = line.split()
        if len(f) < 3:
            continue
        tick, op, args = int(f[0]), f[1], [int(v) for v in f[2:]]
        if op == 'tick':
            # ONE `tick` LINE IS ONE PASS, AND THE LAST PASS WINS.
            # An effect anchored to its victim is replayed on each of them, so
            # the carrier's action logs the whole wash once per victim: Stasis
            # Sword came back 56 calls a tick where the primitive makes 14, the
            # same four drawings stacked. Accumulating them costs four times the
            # archive AND four times the cycles for a picture identical to one
            # pass, since the engine replays the program per victim anyway.
            anchors[tick] = (args[0], args[1])
            glob = args[4]
            per_tick[tick] = []
            continue
        if op == 'cam':
            cam[tick] = args[0]
            continue
        per_tick.setdefault(tick, []).append((op, args))
    if not per_tick:
        raise SystemExit('%s : rien d enregistre' % rec)

    ticks = max(per_tick) + 1
    stream, offsets = b'', []
    for t in range(ticks):
        ops = per_tick.get(t, [])
        if not ops:
            offsets.append(0xFFFF)
            continue
        # The anchor the engine will add back. A global effect is on the
        # screen, so nothing is subtracted and nothing is added.
        rel = (0, 0) if glob else anchors.get(t, (0, 0))
        offsets.append(len(stream))
        body, n_ops, i = b'', 0, 0
        while i < len(ops):
            op, a = ops[i]
            if op == 'dot':
                j = i
                while j < len(ops) and ops[j][0] == 'dot' and j - i < 255:
                    j += 1
                if j - i > 1:
                    body += pack_dots([v for _, v in ops[i:j]], rel)
                    n_ops += 1
                    i = j
                    continue
            body += pack_op(op, a, rel)
            n_ops += 1
            i += 1
        stream += bytes((min(255, n_ops),)) + body

    cams = bytes(max(0, min(255, cam.get(t, 0))) for t in range(ticks))
    data = struct.pack('>H', ticks) \
         + b''.join(struct.pack('>H', o) for o in offsets) + cams + stream
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(data)
    drawn = sum(len(v) for v in per_tick.values())
    print('%s : %d ticks, %d appels, %d octets (%d d index + %d de flux)%s'
          % (out, ticks, drawn, len(data), 2 + 3 * ticks, len(stream),
             ', ancre ecran' if glob else ', ancre victime'))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
