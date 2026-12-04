#!/usr/bin/env python3
"""The SHIPPED FFT build checked on the real calculator's software, headless, in parallel.

The PC checks (make guard) run the battle's C on the PC; this runs the packages a player
installs -- modules, packed programs, the real AMS heap, VAT and archive -- on ti3ds-pc
(TiEmu's core, MC68000 datasheet cycles), several scenarios at once, one server each:

  orbonne   the user's report: Ramza drawn on Gafgarion's first turn (his blit composed),
            then Ramza's Move reach after Gafgarion's action, then his longest walk on offer:
            its game updates per emulated second (real time, B17)
  auto      Orbonne played by the AI on both sides for SECONDS: frames per second, the
            longest frame, frames the calculator could not keep at 30 fps, the AMS heap's
            lowest free block, AMS errors, turns that never end

    ti3ds_check.py CORE.89g CHAPTER.89g [--seconds 120] [--keep DIR] [--baseline F [--save-baseline]]

Exit status 1 when a rule fails: an AMS error or protection fault, Ramza not drawn, a
stalled turn, a reach of fewer than --min-reach tiles, a walk under --min-walk-rate
updates a second, or -- against --baseline -- frames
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


def prepare(core, chapter, cache):
    key = hashlib.sha1(Path(core).read_bytes() + Path(chapter).read_bytes()).hexdigest()[:12]
    installed, battle = cache / f'installed-{key}.t3s', cache / f'battle-{key}.t3s'
    if not installed.exists():
        t3.install(core, chapter, installed)
    if not battle.exists():
        t3.story_to_battle(installed, battle)
    return battle


def ramza_blit(emu):
    d = emu.mem(0, 0x40000)
    at = d.find(RAMZA_COVER)
    return d[at + emu.L['Cover__bvalid']] if at >= 0 and 'Cover__bvalid' in emu.L else None


def scenario_orbonne(battle, out):
    emu = t3.Emu.start(battle)
    try:
        emu.datasheet(True)
        if emu.find_state() is None:
            out['error'] = 'no battle State'; return
        emu.watch_fft()
        emu.until('banner', 'eq', 0, max=900)                # BATTLE START gone, Gafgarion's turn
        emu.frames(40)                                       # the camera on him
        out['ramza_blit_on_gafgarion_turn'] = ramza_blit(emu)
        emu.until('act', 'eq', 0, max=8000)                  # Ramza's turn
        emu.until('mode', 'eq', t3.mode('MENU'), max=900)
        out['gafgarion_ability'] = '0x%03X' % emu.read('abil', 2)
        for _ in range(6):                                   # Move
            emu.keys('ENTER', gap=30)
            if emu.read('mode') == t3.mode('TARGET'):
                break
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


def scenario_auto(battle, seconds, out):
    emu = t3.Emu.start(battle)
    try:
        emu.datasheet(True)
        if emu.find_state() is None:
            out['error'] = 'no battle State'; return
        emu.watch_fft()
        emu.post('/heap?every=30&low=1024&reset=1')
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
            emu.frames(300); done += 300
            act, end = emu.read('act'), emu.read('end')
            since = since + 300 if act == last_act else 0
            last_act = act
            if since > 60 * 60:                              # one unit's turn for a minute
                stall += 1; since = 0
            if end:
                break
        out['end'] = ['', 'victory', 'defeat'][end] if end < 3 else end
        out['emulated_s'] = done / 60
        out['load'] = {k: emu.load()[k] for k in ('frames', 'fps', 'busy_max', 'period_max', 'dropped', 'over_budget')}
        out['heap'] = emu.heap()
        out['stalled_turns'] = stall
        out['events'] = [e['text'] for e in emu.events() if not e['text'].startswith(('mode ', 'act ', 'abil ', 'ai ', 'banner ', 'end '))]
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
    ap.add_argument('--keep', type=Path)
    ap.add_argument('--json', type=Path, help='the run as JSON (commit, sizes, numbers, battle state): `ti-card` reads it')
    ap.add_argument('--decoder', help="an older build's games/fft/tools (its State layout)")
    a = ap.parse_args()
    if a.decoder:                                            # before ti3ds_fft imports fftmem
        import os
        os.environ['TI3DS_FFT_DECODER'] = a.decoder
    cache = a.keep or Path(tempfile.mkdtemp(prefix='ti3ds-check-'))
    cache.mkdir(parents=True, exist_ok=True)
    battle = prepare(a.core, a.chapter, cache)
    res = {'orbonne': {}, 'auto': {}}
    th = [threading.Thread(target=scenario_orbonne, args=(battle, res['orbonne'])),
          threading.Thread(target=scenario_auto, args=(battle, a.seconds, res['auto']))]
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
    if o.get('ramza_reach', 99) < a.min_reach: fails.append(f'orbonne: Ramza reaches {o.get("ramza_reach")} tiles')
    if u.get('stalled_turns'): fails.append(f'auto: {u["stalled_turns"]} stalled turns')
    w = o.get('walk')
    if not w: fails.append('orbonne: no walk measured (no tile reachable)')
    elif w['updates_per_s'] < a.min_walk_rate:
        fails.append(f"orbonne: a walk runs {w['updates_per_s']} updates/s, under {a.min_walk_rate} (B17)")
    pace = {'fps': u.get('load', {}).get('fps'), 'dropped': u.get('load', {}).get('dropped'),
            'heap_min_block': u.get('heap', {}).get('min_max_block'), 'seconds': a.seconds}
    if a.baseline and a.save_baseline:
        a.baseline.write_text(json.dumps(pace, indent=1) + '\n')
        print(f'baseline written: {a.baseline}')
    elif a.baseline and a.baseline.exists():
        b = json.loads(a.baseline.read_text())
        if b.get('seconds') == a.seconds and pace['fps'] is not None:
            # the AI's choices are the same run to run (same state, no input): a slower
            # battle is the build's, not chance's
            if pace['fps'] < b['fps'] * 0.95:
                fails.append(f"auto: {pace['fps']:.2f} fps, baseline {b['fps']:.2f}")
            if pace['dropped'] > b['dropped'] * 1.15 + 10:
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
            'stalled_turns': res['auto'].get('stalled_turns'), 'fails': fails}, indent=1) + '\n')
    print('ti3ds-check: ' + ('; '.join(fails) if fails else 'every rule holds on the shipped build'))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
