#!/usr/bin/env python3
"""The user's Orbonne report replayed on a headless ti3ds-pc, by RAM, for any build:
from the battle state saved by ti3ds_story.py, through Gafgarion's first turn to Ramza's
Move. Prints what the user saw on the calculator, as numbers:

  ramza drawn   on Gafgarion's turn, Ramza's composed blit (QA.md B16: 'blit valid 0')
  gafgarion     the ability he used (0x0A5 Night Sword) and how many frames drew a picture
  ramza reach   tiles in Ramza's Move after that effect (B11: 2-7 instead of ~35)
  walk step     frames of Ramza's first walk step (WALK_FRAMES 7 / CLIMB_FRAMES 10)

    TI3DS_HOST=127.0.0.1:PORT ti3ds_diagnose.py --load orb [--decoder DIR]
"""
import argparse
import json
import os
import struct
import sys
import urllib.request

ap = argparse.ArgumentParser()
ap.add_argument('--load', required=True)
ap.add_argument('--decoder')
a = ap.parse_args()
os.environ.setdefault('TI_TARGET', '3ds')
if a.decoder:
    sys.path.insert(0, a.decoder)
import fftmem  # noqa: E402

HOST = os.environ.get('TI3DS_HOST', '127.0.0.1:8089')


def call(path, body=b'', method='POST'):
    req = urllib.request.Request(f'http://{HOST}{path}', data=body if method == 'POST' else None, method=method)
    return json.loads(urllib.request.urlopen(req, timeout=120).read().decode())


def ram(b):
    b.mem.seek(b.base)
    d = b.mem.read(b.tm.RAM)
    return d, b.find(d)


def main():
    b = fftmem.Battle()
    L = b.lay
    call(f'/state/load?name={a.load}')
    st = b.read()
    # Ramza on Gafgarion's turn, once the banner is gone: his cover and blit in Work
    for _ in range(600):
        st = b.read()
        if not st['banner']:
            break
        call('/frames?n=1')
    call('/frames?n=30')
    d, s = ram(b)
    blit = '?'
    if 'Work__cover' in L:
        sig = struct.pack('>hhBB', 176, 52, 8, 2)        # Ramza's cover at Orbonne's start, view 2
        at = d.find(sig)
        if at >= 0:
            blit = d[at + L['Cover__bvalid']]
    print(f'ramza drawn on gafgarion turn: blit valid {blit} (3 = composed, 0 = never drawn)')
    # Gafgarion's action: its ability, and the frames the effect drew (the pool lent = bank in use)
    abil, act_frames = None, 0
    for _ in range(4000):
        call('/frames?n=1')
        st = b.read()
        if st['mode'] == 'ACT' and st['act'] == 2:
            abil = st['abil']; act_frames += 1
        if st['act'] == 0 and st['mode'] == 'MENU':
            break
    print(f'gafgarion: ability 0x{abil or 0:03X}, {act_frames} frames of action')
    # Ramza's Move
    for _ in range(6):
        call('/keys', b'ENTER'); call('/wait'); call('/frames?n=30')
        st = b.read()
        if st['mode'] == 'TARGET':
            break
    d, s = ram(b)
    reach = sum(1 for v in d[s + L['State__reach']:s + L['State__reach'] + 256] if v != 255) if 'State__reach' in L else '?'
    print(f'ramza reach after it: {reach} tiles (mode {st["mode"]})')
    # one walk: the first reachable tile below him
    call('/keys', b'DOWN'); call('/wait'); call('/frames?n=12')
    call('/keys', b'ENTER'); call('/wait')
    step_at, pi, steps = None, None, []
    for f in range(400):
        call('/frames?n=1')
        d, s = ram(b)
        mode = d[s + L['State__mode']]
        if fftmem.MODES[mode] == 'WALK':
            cur = d[s + L['State__path_i']] if 'State__path_i' in L else None
            if step_at is None:
                step_at, pi = f, cur
            elif cur != pi:
                steps.append(f - step_at); step_at, pi = f, cur
        elif step_at is not None:
            steps.append(f - step_at); break
    print(f'walk steps (frames each): {steps or "no walk"}')


if __name__ == '__main__':
    main()
