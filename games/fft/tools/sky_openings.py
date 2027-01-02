#!/usr/bin/env python3
"""The battles that open on the sky: the camera comes down onto the field before the first line.

Read from the disc, never written by hand (the user, 2026-12-31). OBSERVED: the event right after a
battle's deployment stub plays CAMERA (0x19, studio/scenecam.py's reading) from a cut to a far point,
then a long move, then its first message. The rows that move travels down the screen: the point's
height by cos(tilt), its place on the ground towards the viewer by sin(tilt) (one world unit is one
pixel of the original's 240 rows at zoom 4096).
TARGET: half the original's screen or more (SKY_ROWS) = the battle comes down from the sky on the TI
(MS_SKY, mapbeats.inc map_fall), from above the whole map even where the original starts on its top
(the user, 2026-12-28: vertical moves go further on the TI). An opening that turns around the field
instead (TURN or more, 0x1000 a whole turn) comes down from the sky too: the TI cannot turn the
camera around a place, and the scene starts where that turn ends (the user, 2027-01-01).

usage: sky_openings.py [EVENT...]    # hex; none: every event the disc's battles play before a line
"""
import math
import struct
import sys

import chapter_census
import core_audit

CAMERA, FOCUS, KEEP, CUT = 0x19, 0x1f, 10000, 4     # CUT: a CAMERA this short is a cut, not a move
SKY_ROWS = 120
TURN = 0x200                                        # an eighth of a turn
_census = {}


def census(disc_path=core_audit.DEFAULT_DISC):
    disc_path = str(disc_path)
    if disc_path not in _census:
        _census[disc_path] = chapter_census.Census(disc_path)
    return _census[disc_path]


def moves(ops):
    """(rows down, frames) of each camera move before the first message."""
    out, cur, last, focus = [], [None] * 7, None, False
    for op, b in ops:
        if op == chapter_census.MESSAGE:
            break
        focus |= op == FOCUS
        if op != CAMERA:
            continue
        v = struct.unpack('<8h', b[:16])
        cur = [c if t == KEEP else t for c, t in zip(cur, v)]
        if not focus and None not in cur:               # (after a FOCUS its numbers are placeholders)
            if last and v[7] > CUT:
                dx, dz, dy = ((last[k] - cur[k]) / 4 for k in range(3))
                tilt, side = cur[3] * math.pi / 2048, math.pi / 4 - (1536 - cur[4]) * math.pi / 2048
                near = dx * math.cos(side) + dy * math.sin(side)        # scenepilot.ps1_rot's axes
                out.append((-round(near * math.sin(tilt) + dz * math.cos(tilt)), v[7]))
            last = list(cur)
        focus = False
    return out


def descent(ops):
    """The most rows the camera comes down in a row of moves before the first message."""
    best = run = 0
    for rows, _ in moves(ops):
        run = max(run + rows, 0)
        best = max(best, run)
    return best


def turn(ops):
    """The widest turn of the camera in one move before the first message, 0x1000 a whole one."""
    best, last = 0, None
    for op, b in ops:
        if op == chapter_census.MESSAGE:
            break
        if op == CAMERA:
            yaw, frames = struct.unpack('<h4xh', b[8:16])
            if last is not None and yaw != KEEP and frames > CUT:
                best = max(best, abs(yaw - last))
            last = last if yaw == KEEP else yaw
    return best


def sky_events(disc_path=core_audit.DEFAULT_DISC):
    return {e for e, s in census(disc_path).scripts.items() if descent(s['ops']) >= SKY_ROWS or turn(s['ops']) >= TURN}


def main():
    wanted = {int(v, 16) for v in sys.argv[1:]}
    c = census()
    s = c.scripts
    if not wanted:
        import story_encounter
        wanted = {r[0] + 1 for r in story_encounter.scenarios(c.attack)
                  if r[0] in s and len(s[r[0]]['ops']) == 3 and r[0] + 1 in s}
    for e in sorted(wanted):
        n, t = descent(s[e]['ops']), turn(s[e]['ops'])
        print(f"{e:03X} {'SKY ' if n >= SKY_ROWS or t >= TURN else '    '}{n:4d} rows down, {t * 360 // 4096:3d} degrees   " +
              ' '.join(f'{r:+d}/{f}f' for r, f in moves(s[e]['ops'])))


if __name__ == '__main__':
    main()
