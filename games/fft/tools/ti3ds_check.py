#!/usr/bin/env python3
"""The SHIPPED FFT build checked on the real calculator's software, headless, in parallel.

The PC checks (make guard) run the battle's C on the PC; this runs the packages a player
installs -- modules, packed programs, the real AMS heap, VAT and archive -- on ti3ds-pc
(TiEmu's core, MC68000 datasheet cycles), several scenarios at once, one server each:

  orbonne   the user's report: Ramza drawn on Gafgarion's first turn (his blit composed),
            then on Ramza's turn the Move rings on screen within RING_MAX emulated frames
            of ENTER, the cursor's unit's plate whole within PLATE_MAX frames of the cursor
            landing on it, Ramza's Move reach after Gafgarion's action, then his longest walk
            on offer: its game updates per emulated second (real time, B17)
  auto      Orbonne played by the AI on both sides for SECONDS: frames per second, the
            longest frame, frames the calculator could not keep at 30 fps, the AMS heap's
            lowest free block, AMS errors, turns that never end. With --worst SPEC, under the
            catalogue's costliest draw on Orbonne that a fixed Design makes and that installs
            whole (campaign/fx_worst.py), forced from RAM: the baseline is keyed by
            that set, and another one makes it STALE (exit 3, no pace compared)

    ti3ds_check.py CORE.89g CHAPTER.89g [--seconds 120] [--keep DIR] [--worst SPEC]
                   [--baseline F [--save-baseline [--accept-drift R]]]

Exit status 1 when a rule fails: an AMS error or protection fault, Ramza not drawn, a
stalled turn, rings or a plate later than the first frames, a reach of fewer than
--min-reach tiles, a walk under --min-walk-rate updates a second, or -- against --baseline -- frames
per second 5 % lower, dropped frames 15 % more, the heap's largest free block under 256.
"""
import argparse
import hashlib
import json
import struct
import sys
import tempfile
import threading
from pathlib import Path

import ti3ds_fft as t3  # noqa: E402 (fftmem is imported lazily by Emu)

RAMZA_COVER = struct.pack('>hhBB', 176, 52, 8, 2)      # Ramza's cover at Orbonne's start, view 2
# "Dès les premières frames" (the user, 2026-12-04), in emulated 60 Hz frames:
RING_MAX = 16     # ENTER on Move to the rings on screen: 10-14 since the rings come with the
                  # menu's close, 26-36 before (the scene composed first, then the rings)
PLATE_MAX = 8     # the cursor on a unit to that unit's plate whole, portrait and all: 3-5
                  # since the plate is made whole in its frame, ~40 when it was a part a frame
FPS_LOWER = 0.95          # the AI battle's rate against the baseline's: 95 % at least, and its
DROPPED_MORE = (1.10, 10) # dropped frames 10 % + 10 over it at most (the user: no more than
                          # 5-10 % slower); the same against the anchor (campaign/baseline_history.py)


def prepare(core, chapter, cache):
    key = hashlib.sha1(Path(core).read_bytes() + Path(chapter).read_bytes()).hexdigest()[:12]
    installed, battle = cache / f'installed-{key}.t3s', cache / f'battle-{key}.t3s'
    if not installed.exists():
        t3.install(core, chapter, installed)
    if not battle.exists():
        t3.story_to_battle(installed, battle)
    return battle


def ramza_blit(emu):
    """(Ramza's blit composed, Work's address): Work is found by his cover, as fftwork.py does."""
    d = emu.mem(0, 0x40000)
    at = d.find(RAMZA_COVER)
    if at < 0 or 'Cover__bvalid' not in emu.L:
        return None, None
    return d[at + emu.L['Cover__bvalid']], at - emu.L['Work__cover']


def rings_shown(emu, work):
    """The Move rings on screen, read from Work: a pass sets ring_style only once its last ring
    is patched into the screen's copy (fft.c draw_rings), on rows ring_y0..ring_y1; a mode
    without rings sets it back to 0."""
    style = emu.mem(work + emu.L['Work__ring_style'], 1)[0]
    y0, y1 = struct.unpack('>hh', emu.mem(work + emu.L['Work__ring_y0'], 4))
    return style & 1 and y0 < y1


def ring_frames(emu, work):
    """From the turn menu (Move first): emulated frames from ENTER to the rings on screen (RAM,
    not the LCD: Work's ring fields). A press the menu never saw (the emulated keyboard drops
    one at times: mode still MENU 20 frames on) is pressed again and the count starts over."""
    if work is None or 'Work__ring_style' not in emu.L:
        return None
    menu = emu.read('mode')
    for _ in range(4):
        emu.post('/script', b'0 ENTER\n7\n')
        for f in range(1, 61):
            emu.frames(1)
            if rings_shown(emu, work):
                return f
            if f == 20 and emu.read('mode') == menu:
                break                                        # not seen: again
        else:
            return None
    return None


def plate_frames(emu, work):
    """Move open: the cursor set on the nearest other unit (State cx/cz, between two frames: the
    emulated keyboard drops a first arrow at times, and this times the drawing, not the keys),
    then (that unit, emulated frames until its plate is whole, portrait and all)."""
    fk, ok = work + emu.L['Work__pan_fk'] + 12, work + emu.L['Work__pan_ok'] + 1   # the right side
    cx, cz = emu.read('cx'), emu.read('cz')
    shown = int.from_bytes(emu.mem(fk, 2), 'big')
    near = sorted((abs(u['x'] - cx) + abs(u['z'] - cz), u['i'] + 1, u['x'], u['z'])
                  for u in emu.snapshot()['units'] if u['hp'] and u['i'] + 1 != shown and (u['x'], u['z']) != (cx, cz))
    if not near:
        return None, None
    _, who, x, z = near[0]
    emu.post(f'/mem?addr={emu.addr("cx")}', bytes([x, z]))
    if 'State__cursor_cell' in emu.L:                        # the chapter build's cursor: a node
        cell = emu.state + emu.L['State__unit'] + (who - 1) * emu.L['Unit'] + emu.L['Unit__cell']
        emu.post(f'/mem?addr={emu.addr("cursor_cell")}', emu.mem(cell, 1))
    for f in range(1, 61):
        emu.frames(1)
        if emu.mem(ok, 1)[0] and int.from_bytes(emu.mem(fk, 2), 'big') == who:
            return who - 1, f
    return who - 1, None


def scenario_orbonne(battle, out):
    emu = t3.Emu.start(battle)
    try:
        emu.datasheet(True)
        if emu.find_state() is None:
            out['error'] = 'no battle State'; return
        emu.watch_fft()
        emu.until('banner', 'eq', 0, max=900)                # BATTLE START gone, Gafgarion's turn
        emu.frames(40)                                       # the camera on him
        # over a few emulated frames: `bvalid` is 0 for an instant whenever his new pose is being
        # composed (unit_blit.inc), and one read fell in it with Ramza on screen (2026-12-27)
        for _ in range(6):
            out['ramza_blit_on_gafgarion_turn'], work = ramza_blit(emu)
            if out['ramza_blit_on_gafgarion_turn'] != 0:
                break
            emu.frames(1)
        emu.until('act', 'eq', 0, max=8000)                  # Ramza's turn
        emu.until('mode', 'eq', t3.mode('MENU'), max=900)
        out['gafgarion_ability'] = '0x%03X' % emu.read('abil', 2)
        emu.frames(30)                                       # the menu whole
        out['ring_frames'] = ring_frames(emu, work)
        for _ in range(6):                                   # Move
            if emu.read('mode') == t3.mode('TARGET'):
                break
            emu.keys('ENTER', gap=30)
        if work is not None and 'Work__pan_fk' in emu.L and emu.read('mode') == t3.mode('TARGET'):
            emu.frames(60)
            emu.post('/state/save?name=move')
            out['plate_unit'], out['plate_frames'] = plate_frames(emu, work)
            emu.post('/state/load?name=move')
        if 'State__reach' in emu.L:                          # an older build's layout may lack it
            out['ramza_reach'] = sum(1 for v in emu.mem(emu.addr('reach'), 256) if v != 255)
        if emu.read('mode') == t3.mode('TARGET'):          # a walk keeps real time (B17)
            best = t3.longest_walk(emu)
            if best and t3.start_walk(emu, best[1]):
                t0, f0 = emu.read('tick'), emu.get('/status')['frames']
                emu.until('mode', 'ne', t3.mode('WALK'), max=2000)
                t1, f1 = emu.read('tick'), emu.get('/status')['frames']
                out['walk'] = {'keys': best[1], 'updates': (t1 - t0) & 0xFF, 'seconds': round((f1 - f0) / 60, 3)}
                out['walk']['updates_per_s'] = round(out['walk']['updates'] / max(out['walk']['seconds'], 1 / 60), 1)
        out['events'] = [e['text'] for e in emu.events()]
    finally:
        emu.stop()


def fx_worst():
    """campaign/fx_worst.py (the surface effects' worst case per battle)."""
    here = Path(__file__).resolve().parent
    for d in (here.parent / 'campaign', here.parent / 'studio'):
        if str(d) not in sys.path:
            sys.path.insert(0, str(d))
    import fx_worst as w
    return w


def history():
    """campaign/baseline_history.py (the targets' history and the drift from the anchor)."""
    fx_worst()
    import baseline_history as h
    return h


# The packed program's launcher (GCC4TI's pstarter: jsr (a4) and its return) lies in the heap
# behind the battle's planes and is only run again when the battle ends: a draw past the last
# row spoilt it, and the calculator crashed after the victory (2026-12-26, RT_DRAW_ROWS of the
# module images).
LAUNCHER = bytes.fromhex('60084e9450c06002')


def scenario_auto(battle, seconds, out, force=None, draw=0):
    """force: a draw (fx_worst.forced) set up in place of the Settings' (None: the battle's).
    draw: the battle-start draw's part (bytes, fx_worst.pick_room): the heap is then walked on
    every emulated frame; a walk that finds that block counts in out['heap'] draw_*, the others
    only between two game frames once the layer is installed (ti3ds monitor.c, ram-check)."""
    emu = t3.Emu.start(battle)
    try:
        emu.datasheet(True)
        if emu.find_state() is None:
            out['error'] = 'no battle State'; return
        launchers = emu.mem(0, 0x40000).count(LAUNCHER)
        if force:
            fx_worst().force(emu, force)
        emu.watch_fft()
        emu.post(f'/heap?every=1&low=1024&reset=1&transient={draw}&tick={emu.addr("tick"):x}' if draw
                 else '/heap?every=30&low=1024&reset=1')
        st = emu.snapshot()
        bits = sum(1 << u['i'] for u in st['units'] if u['team'] == 'P')
        emu.post(f'/mem?addr={emu.addr("auto_units")}', struct.pack('>H', bits))
        frames, stall, last_act, since = 60 * seconds, 0, None, 0
        done = 0
        while done < frames:
            if emu.read('mode') == t3.mode('MENU') and emu.read('ai') == t3.ai('OFF'):
                # a player's turn menu already open: hand it to the AI as Auto-battle does
                emu.post(f'/mem?addr={emu.addr("ai")}', bytes([t3.ai('THINK')]))
                emu.post(f'/mem?addr={emu.addr("mode")}', bytes([t3.mode('BROWSE')]))
            if emu.read('open_stage') >= 16:             # (story_encounter.py FIRST_STAGE)
                emu.keys('ENTER', gap=60)            # a staged battle's line: read, the battle goes on
            tick = emu.read('tick')
            emu.frames(300); done += 300
            if emu.read('tick') == tick:                     # no game frame in 5 s: the program
                out['frozen'] = round(done / 60)             # stopped (an Address Error at Gariland
                break                                        # passed as a quiet battle, 2026-12-16)
            act, end = emu.read('act'), emu.read('end')
            since = since + 300 if act == last_act else 0
            last_act = act
            if since > 60 * 60:                              # one unit's turn for a minute
                stall += 1; since = 0
            if end:
                break
        end = emu.read('end')
        if not launchers or emu.mem(0, 0x40000).count(LAUNCHER) != launchers:
            out['error'] = "the program's launcher is overwritten: the exit of this battle crashes"
        out['end'] = ['', 'victory', 'defeat'][end] if end < 3 else end
        out['emulated_s'] = done / 60
        out['load'] = {k: emu.load()[k] for k in ('frames', 'fps', 'busy_max', 'period_max', 'dropped', 'over_budget')}
        out['heap'] = emu.heap()
        if force:                                            # the set really drawn and kept
            import check_fx_limits as L
            out['layer'] = L.layer_state(emu, L.surf_image_bytes())
        out['stalled_turns'] = stall
        out['events'] = [e['text'] for e in emu.events() if not e['text'].startswith(('mode ', 'act ', 'abil ', 'ai ', 'banner ', 'end '))]
        if force and 'error' not in out and 'frozen' not in out:
            # won and left with the layer in: its exit gives every block back (Dorter's layer had a
            # part in the pose cache, freed before it: an Address Error past the rewards, 2026-12-27)
            for _ in range(120):                             # (the opening's cues first: a battle is won
                if end or emu.read('open_stage') < 16:       # after them, and their drawing puts `end`
                    break                                    # back: mapbeats.inc map_unit)
                emu.keys('ENTER', gap=60)
            for _ in range(10):
                if emu.read('end'):
                    break
                emu.post(f'/mem?addr={emu.addr("end")}', bytes([1]))
                emu.frames(2)
            for i in range(60):
                emu.keys(('ENTER', 'ENTER', 'ESC', 'ENTER')[i % 4], gap=60)
                emu.state = None
                if emu.find_state() is None:
                    break
            else:
                out['error'] = 'the battle never returns after its end: its exit crashed or hangs'
    finally:
        emu.stop()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('core'); ap.add_argument('chapter')
    ap.add_argument('--seconds', type=int, default=120)
    ap.add_argument('--min-reach', type=int, default=20)
    ap.add_argument('--min-walk-rate', type=float, default=29.0,
                    help="a walk's game updates per emulated second (32 asked; 25 before rt_catch_up)")
    ap.add_argument('--baseline', type=Path, help='the pace to hold (fps, dropped frames, heap); --save-baseline writes it')
    ap.add_argument('--save-baseline', action='store_true')
    ap.add_argument('--accept-drift', metavar='REASON', help='with --save-baseline: the user accepts a pace that '
                    'drifts from the anchor (campaign/baseline_history.py), in their words')
    ap.add_argument('--keep', type=Path)
    ap.add_argument('--json', type=Path, help='the run as JSON (commit, sizes, numbers, battle state): `ti-card` reads it')
    ap.add_argument('--worst', type=Path, help='the chapter spec: auto under its costliest settable draw (fx_worst.py)')
    ap.add_argument('--decoder', help="an older build's games/fft/tools (its State layout)")
    a = ap.parse_args()
    if a.decoder:                                            # before ti3ds_fft imports fftmem
        import os
        os.environ['TI3DS_FFT_DECODER'] = a.decoder
    cache = a.keep or Path(tempfile.mkdtemp(prefix='ti3ds-check-'))
    cache.mkdir(parents=True, exist_ok=True)
    battle = prepare(a.core, a.chapter, cache)
    force = None
    if a.worst:                                              # the heap hole, then the draw
        probe = t3.Emu.start(battle)
        try:
            probe.find_state()
            hole = fx_worst().hole(probe)
        finally:
            probe.stop()
        force = fx_worst().forced(a.worst, 'o', 'cost', hole)
        force['hole'] = hole
    res = {'orbonne': {}, 'auto': {}}
    th = [threading.Thread(target=scenario_orbonne, args=(battle, res['orbonne'])),
          threading.Thread(target=scenario_auto, args=(battle, a.seconds, res['auto'], force))]
    for t in th: t.start()
    for t in th: t.join()
    print(json.dumps(res, indent=1))
    fails = []
    for name, r in res.items():
        if 'error' in r: fails.append(f'{name}: {r["error"]}')
        for e in r.get('events', []):
            if e.startswith(('AMS ', 'hardware protection')): fails.append(f'{name}: {e}')
    o, u = res['orbonne'], res['auto']
    if o.get('ramza_blit_on_gafgarion_turn') == 0: fails.append('orbonne: Ramza not drawn on Gafgarion\'s turn')
    if o.get('ring_frames') is None or o['ring_frames'] > RING_MAX:
        fails.append(f"orbonne: the Move rings {o.get('ring_frames')} frames after ENTER, over {RING_MAX}")
    if o.get('plate_frames') is None or o['plate_frames'] > PLATE_MAX:
        fails.append(f"orbonne: unit {o.get('plate_unit')}'s plate whole {o.get('plate_frames')} frames "
                     f"after the cursor landed on it, over {PLATE_MAX}")
    if o.get('ramza_reach', 99) < a.min_reach: fails.append(f'orbonne: Ramza reaches {o.get("ramza_reach")} tiles')
    if u.get('stalled_turns'): fails.append(f'auto: {u["stalled_turns"]} stalled turns')
    if u.get('frozen'): fails.append(f'auto: the battle froze after {u["frozen"]} s (no game frame for 5 s)')
    w = o.get('walk')
    if not w: fails.append('orbonne: no walk measured (no tile reachable)')
    elif w['updates_per_s'] < a.min_walk_rate:
        fails.append(f"orbonne: a walk runs {w['updates_per_s']} updates/s, under {a.min_walk_rate} (B17)")
    pace = {'fps': u.get('load', {}).get('fps'), 'dropped': u.get('load', {}).get('dropped'),
            'heap_min_block': u.get('heap', {}).get('min_max_block'), 'seconds': a.seconds}
    old = None
    if force:
        kept = (u.get('layer') or {}).get('kept', [])
        if kept != force['ids']:
            fails.append('auto: the layer keeps %s, the forced draw is %s: the pace is another set\'s'
                         % ('+'.join(kept) or 'nothing', '+'.join(force['ids']) or 'no layer'))
        pace.update(catalogue=force['key'], effects=force['ids'], cost_k=force['cost_k'],
                    settable=force['settable'], hole=force['hole'])
        print('auto: Orbonne under %s (%dk; every draw\'s costliest %s, %dk), hole %d bytes'
              % ('+'.join(force['ids']) or 'no layer', force['cost_k'], '+'.join(force['worst']['ids']),
                 force['worst']['cost_k'], force['hole']))
    tol = dict(fps=FPS_LOWER, dropped=DROPPED_MORE)
    if a.baseline and a.save_baseline:
        was = json.loads(a.baseline.read_text()) if a.baseline.exists() else None
        if history().record('real', pace, was, history().package_key(a.core, a.chapter), tol, a.accept_drift):
            a.baseline.write_text(json.dumps(pace, indent=1) + '\n')
            print(f'baseline written: {a.baseline}')
        else:
            fails.append('auto: the new baseline drifts from the anchor (refused, above)')
    elif a.baseline and a.baseline.exists():
        b = json.loads(a.baseline.read_text())
        old = fx_worst().stale(b, force, 'real-check baseline') if force else None
        if old:
            pass                                             # another draw: no pace to compare
        elif b.get('seconds') == a.seconds and pace['fps'] is not None:
            # the AI's choices are the same run to run (same state, no input): a slower
            # battle is the build's, not chance's
            if pace['fps'] < b['fps'] * FPS_LOWER:
                fails.append(f"auto: {pace['fps']:.2f} fps, baseline {b['fps']:.2f}")
            if pace['dropped'] > b['dropped'] * DROPPED_MORE[0] + DROPPED_MORE[1]:
                fails.append(f"auto: {pace['dropped']} frames dropped, baseline {b['dropped']}")
            if pace['heap_min_block'] is not None and pace['heap_min_block'] < min(256, b['heap_min_block']):
                fails.append(f"auto: largest free heap block {pace['heap_min_block']} bytes")
    if a.json:
        import subprocess
        git = lambda *c: subprocess.run(['git', *c], capture_output=True, text=True).stdout.strip()
        sizes = {n: Path(f).stat().st_size for n, f in (('core', a.core), ('chapter', a.chapter),
                 ('battle_program', 'fftbat.89z'), ('battle_code', 'ffbcore.89y')) if Path(f).exists()}
        a.json.write_text(json.dumps({
            'head': git('rev-parse', 'HEAD'), 'tree': git('rev-parse', 'HEAD^{tree}'),
            # changes to what is built (the tools and docs do not count)
            'dirty': bool(git('status', '--porcelain', '--untracked-files=no', '--', 'runtime', 'lib',
                              '../../../runtime', '../../../lib', '..', ':!../tools', ':!*.md')),
            'when': __import__('time').strftime('%Y-%m-%d %H:%M'),
            'battle_state': str(battle.resolve()), 'sizes': sizes, 'pace': pace,
            'walk': res['orbonne'].get('walk'), 'reach': res['orbonne'].get('ramza_reach'),
            'ring_frames': res['orbonne'].get('ring_frames'), 'plate_frames': res['orbonne'].get('plate_frames'),
            'stalled_turns': res['auto'].get('stalled_turns'), 'fails': fails}, indent=1) + '\n')
    if a.baseline and not a.save_baseline and pace['fps'] is not None:
        history().log_check('real', pace, history().package_key(a.core, a.chapter),
                            'fail' if fails else 'stale' if old else 'ok', tol)
    print('ti3ds-check: ' + ('; '.join(fails) if fails else 'every rule holds on the shipped build'))
    if old:
        print('STALE', old)
        return 1 if fails else 3
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
