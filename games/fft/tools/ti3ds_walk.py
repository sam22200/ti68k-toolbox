#!/usr/bin/env python3
"""A walk's real duration on a headless ti3ds-pc, by RAM: how long the battle stays in
WALK, in emulated seconds, and the game's frame rate while it walks (State.tick per second).

    TI3DS_HOST=127.0.0.1:8091 ti3ds_walk.py --load STATE --keys "DOWN DOWN ENTER" [--decoder DIR]

--decoder points at another checkout's games/fft/tools so that an OLDER build's State
layout is used (fftmem.py compiles state_layout.c from that tree).
"""
import argparse
import json
import os
import sys
import urllib.request

ap = argparse.ArgumentParser()
ap.add_argument('--load', required=True)
ap.add_argument('--keys', default='DOWN DOWN ENTER')
ap.add_argument('--decoder')
ap.add_argument('--frames', type=int, default=1500)
a = ap.parse_args()
os.environ.setdefault('TI_TARGET', '3ds')
if a.decoder:
    sys.path.insert(0, a.decoder)
import fftmem  # noqa: E402

HOST = os.environ.get('TI3DS_HOST', '127.0.0.1:8089')


def call(path, body=b'', method='POST'):
    req = urllib.request.Request(f'http://{HOST}{path}', data=body if method == 'POST' else None, method=method)
    return json.loads(urllib.request.urlopen(req, timeout=120).read().decode())


def main():
    b = fftmem.Battle()
    L = b.lay
    call(f'/state/load?name={a.load}')
    for k in a.keys.split():
        call('/keys', k.encode()); call('/wait'); call('/frames?n=12')
    start = ticks = last_tick = None
    for _ in range(a.frames):
        call('/frames?n=1')
        t = call('/status', method='GET')['emulated_s']
        mem, base = b.tm.locate(None) if False else (None, None)
        st = b.read()
        mode = st['mode']
        b.mem.seek(b.base); d = b.mem.read(b.tm.RAM); s = b.find(d)
        tick = d[s + L['State__tick']]
        if mode == 'WALK' and start is None:
            start, ticks, last_tick = t, 0, tick
        elif start is not None:
            ticks += (tick - last_tick) & 0xFF; last_tick = tick
            if mode != 'WALK':
                dur = t - start
                print(f'walk {dur:.2f} emulated s, {ticks} game frames, {ticks / dur:.1f} frames/s')
                return
    print('no walk seen' if start is None else 'walk did not end')


if __name__ == '__main__':
    main()
