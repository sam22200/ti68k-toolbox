#!/usr/bin/env python3
"""The Move camera's turn costs no more than an [F1] quarter turn (3DS 6e0c6cf3, the user's
"Oui, dans la gate", 2026-12-20). The shipped packages on ti3ds-pc (datasheet cycles), at
Orbonne on Ramza's first turn menu, three runs from the same state:

  F1    an [F1] quarter turn, the reference;
  MOVE  Move opened: the Move camera turns the view itself (Orbonne: a quarter turn);
  HALF  a half turn started exactly as ai_camera.inc move_step starts one (st.turn 2,
        turn_t 0xFF): ONE animated pass, where the old Move camera played two quarter turns.

A turn's cost is the sum of its animation frames' cycles (frames that end with st.turn set
and turn_t not move_step's 0xFF: the frame that opens Move and the first frame after the turn
are the same with or without a turn). Fails when MOVE or HALF costs more than 10 % above F1
(TOLERANCE), takes more animation frames than F1, or does not end in the view it should.

    check_move_turn.py CORE.89g CHAPTER.89g [--keep DIR]     (make move-turn-check, ~1 min)
"""
import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import ti3ds_fft as t3
import ti3ds_check

TOLERANCE = 1.10
BUDGET = 360000
TURN_FRAMES = 3                         # fft.h, the TI turn path


def turn(battle, case):
    emu = t3.Emu.start(battle)
    try:
        emu.datasheet(True)
        emu.find_state(); emu.watch_fft()
        emu.post(f'/watch?name=tick&addr={emu.addr("tick"):x}&len=1')
        emu.until('banner', 'eq', 0, max=900)
        emu.until('act', 'eq', 0, max=8000)
        emu.until('mode', 'eq', t3.mode('MENU'), max=900)
        emu.frames(30)
        dbg = emu.addr('dbg')
        emu.post(f'/mem?addr={dbg}', bytes([emu.read('dbg') & 0x7F]))   # Camera: dynamic
        rot0 = emu.read('rot')
        # The input lands right after a tick, the same point of a frame for all three runs:
        # posted at an arbitrary instant, it fell before or after the frame's own read, and
        # the frame that starts the turn was counted or not (a build whose battle start
        # moved by a few cycles saw [F1] at 2 frames, Move at 3, 2026-12-20).
        t0 = emu.read('tick')
        emu.until('tick', 'ne', t0, max=120)
        emu.post(f'/load?addr={emu.addr("tick"):x}')
        key = None
        if case == 'HALF':
            emu.post(f'/mem?addr={emu.addr("turn")}', bytes([2]))
            emu.post(f'/mem?addr={emu.addr("turn") + 1}', bytes([0xFF]))   # (fft.h: turn_t follows turn)
        else:
            # Held until the frame that reads it has run (released below): a tap posted right
            # after a tick ended before the next keyboard read when a build's frame phase moved by
            # a few cycles, and [F1] was never seen (2026-12-21) -- a player's press always spans one.
            key = 'F1' if case == 'F1' else 'ENTER'
            emu.post(f'/hold?key={key}&down=1')
        # A new tick: the frame before it is measured (its busy cycles), and the frame it
        # starts has already run its update -- so the turn read now belongs to the NEXT
        # measurement: a frame is an animation frame when its own update left st.turn set.
        # A read can fall INSIDE the turn's last update, after ++turn_t and before turn = 0:
        # turn_t is then TURN_FRAMES, which no finished update leaves, and the turn is over
        # (one start phase in 76 counted the frame after a half turn as its fourth, 2026-12-25).
        anim, prev_sum, prev_n, seen, quiet, state = [], 0, 0, False, 0, None
        for _ in range(120):
            t = emu.read('tick')
            emu.until('tick', 'ne', t, max=120)
            if key:
                emu.post(f'/hold?key={key}&down=0'); key = None
            ld = emu.load()
            s = round(ld['busy_mean'] * ld['frames'])
            busy, prev_sum, n, prev_n = s - prev_sum, s, ld['frames'] - prev_n, ld['frames']
            if state and state[0] and state[1] < TURN_FRAMES and n:
                anim.append(busy); seen = True
            state = (emu.read('turn'), emu.read('turn', 2) & 0xFF)   # (turn_t follows turn)
            quiet = quiet + 1 if seen and not state[0] else 0
            if quiet >= 3:
                break
        return rot0, emu.read('rot'), anim
    finally:
        emu.stop()


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('core'); ap.add_argument('chapter')
    ap.add_argument('--keep', type=Path, default=Path('x/move-turn'))
    a = ap.parse_args()
    a.keep.mkdir(parents=True, exist_ok=True)
    battle = ti3ds_check.prepare(a.core, a.chapter, a.keep)
    res = {c: turn(battle, c) for c in ('F1', 'MOVE', 'HALF')}
    fails = []
    for c, (r0, r1, anim) in res.items():
        print(f'{c:4}: view {r0} -> {r1}, {len(anim)} animation frames '
              f'{[round(x / 1000) for x in anim]}k = {sum(anim) / 1e6:.2f} M, '
              f'{sum(x > BUDGET for x in anim)} over {BUDGET // 1000}k')
    f1 = sum(res['F1'][2])
    if not res['F1'][2]:
        fails.append('[F1] did not turn')
    if res['MOVE'][0] == res['MOVE'][1]:
        fails.append("MOVE: Orbonne's first Move did not turn the view")
    if res['HALF'][1] != (res['HALF'][0] + 2) & 3:
        fails.append('HALF: not a half turn')
    for c in ('MOVE', 'HALF'):
        anim = res[c][2]
        if len(anim) > len(res['F1'][2]):
            fails.append(f'{c}: {len(anim)} animation frames, [F1] {len(res["F1"][2])}')
        if f1 and sum(anim) > f1 * TOLERANCE:
            fails.append(f'{c}: {sum(anim) / 1e6:.2f} M, over [F1] {f1 / 1e6:.2f} M + {round((TOLERANCE - 1) * 100)} %')
    for f in fails:
        print('FAIL', f)
    print('move-turn: the Move camera\'s turns cost no more than an [F1] quarter turn' if not fails
          else f'move-turn: {len(fails)} failure(s)')
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
