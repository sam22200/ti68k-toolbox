#!/usr/bin/env python3
"""The battle's real pace in a live TiEmu: State.tick (the animation clock, one byte: sample faster than 256 frames) per second.

    fftpace.py [SECONDS]      prints ticks/s per second, with the mode, then the mean

The engine ticks once per game frame; a frame that runs over its budget slows the clock,
and everything timed in frames -- walks, swings, numbers -- slows with it. Compare two
builds on the same moment of the same battle (tiemu-orbonne.sh gets there by script).
"""
import struct
import sys
import time

import fftmem


def main():
    seconds = float(sys.argv[1]) if len(sys.argv) > 1 else 10
    b = fftmem.Battle()
    L = b.lay
    tm = b.tm
    mem, base = tm.locate(tm.tiemu_pid())

    def sample():
        mem.seek(base)
        d = mem.read(tm.RAM)
        s = b.find(d)
        if s is None:
            return None
        return (d[s + L['State__tick']], d[s + L['State__mode']])

    t0, first = time.time(), sample()
    if first is None:
        sys.exit('fftpace: no battle State in RAM')
    prev, tprev, rates = first, t0, []
    while time.time() - t0 < seconds:
        time.sleep(1.0)
        cur, now = sample(), time.time()
        if cur is None:
            break
        rate = ((cur[0] - prev[0]) & 0xFF) / (now - tprev)
        rates.append(rate)
        print(f'{rate:5.1f} ticks/s  mode {fftmem.MODES[cur[1]] if cur[1] < len(fftmem.MODES) else cur[1]}')
        prev, tprev = cur, now
    if rates:
        print(f'mean {sum(rates) / len(rates):.1f} ticks/s over {len(rates)} s')


if __name__ == '__main__':
    main()
