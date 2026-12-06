#!/usr/bin/env python3
"""Every battle of a chapter package starts and plays within the calculator's RAM.

Orbonne starts with ~290 bytes of AMS heap free and Gariland with ~900: what a battle can
allocate depends on the map, the chapter's banks and what the previous program left, so a
change that fits one map can stop another at "Not enough RAM" or fault in the middle of it.
This runs the SHIPPED packages on ti3ds-pc (the real AMS heap and VAT), RAM only -- no
screen, no log:

  walk     fftstory() from the installed pair, through the story as a player would (scenes
           skipped with [shift], the deployment confirmed), every battle the chapter's steps
           list; each one, at its first frame, is saved and its victory set in State, and the
           walk goes on to the next
  play     each battle in its own server, in parallel: the AI on both sides for SECONDS (20 emulated: the first turns),
           the heap's lowest free total and largest free block, AMS errors

    ti3ds_ram.py CORE.89g CHAPTER.89g SPEC.json [--seconds 20] [--keep DIR]
                 [--baseline F [--save-baseline]]

Exit status 1 when a battle the steps list is never reached, an AMS error or protection
fault, a largest free block under FLOOR bytes, or -- against --baseline -- a map that lost
more than DROP bytes of its free heap at the start or of its lowest block during play.
"""
import argparse
import hashlib
import json
import sys
import tempfile
import threading
import time
from pathlib import Path

import ti3ds_fft as t3
from ti3ds_check import scenario_auto

FLOOR = 128          # the largest free block a battle may reach: below, the next allocation
                     # (a band slot, an effect's bank) has nothing to take
DROP = 512           # bytes a map may lose against its baseline before it is a regression
KEYS = ('SHIFT', 'ENTER', 'DIAMOND', 'ENTER')   # skip a scene; place, confirm and start a
                     # deployment; advance a battle's results -- one cycle fits every step


def battles(spec):
    """[(band, prefix)] of the chapter's battle steps, in story order."""
    routes = {r['band']: r['prefix'] for r in spec['routes']}
    return [(s['argument'] // 100, routes.get(s['argument'] // 100, '?'))
            for s in spec['steps'] if s['program'] == 'battle']


def walk(installed, expected, cache, key):
    """Each battle's first frame as a state file, with the heap there: [(state, heap)]."""
    out, emu = [], t3.Emu.start(installed)
    try:
        emu.post('/run?prog=fftstory&args='); emu.post('/wait'); emu.frames(240)
        ended = True                                  # waiting for a battle to begin
        for i in range(400 * len(expected)):
            emu.state = None
            if emu.find_state() is not None:
                if ended and emu.read('open_stage') == 0 and emu.read('banner'):
                    state = cache / f'ram-{key}-{len(out)}.t3s'
                    emu.save(state)
                    out.append((state, emu.heap()))
                    if len(out) == len(expected):
                        break
                    emu.post(f'/mem?addr={emu.addr("end")}', bytes([1]))     # won: go on
                    ended = False
            elif not ended:
                ended = True                          # that battle's program has returned
            emu.keys(KEYS[i % len(KEYS)], gap=30)
        out_events = [e['text'] for e in emu.events()]
        last = emu.heap()
    finally:
        emu.stop()
    return out, out_events, last


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('core'); ap.add_argument('chapter'); ap.add_argument('spec', type=Path)
    ap.add_argument('--seconds', type=int, default=20)
    ap.add_argument('--keep', type=Path)
    ap.add_argument('--baseline', type=Path)
    ap.add_argument('--save-baseline', action='store_true')
    a = ap.parse_args()
    t0 = time.time()
    cache = a.keep or Path(tempfile.mkdtemp(prefix='ti3ds-ram-'))
    cache.mkdir(parents=True, exist_ok=True)
    key = hashlib.sha1(Path(a.core).read_bytes() + Path(a.chapter).read_bytes()).hexdigest()[:12]
    installed = cache / f'installed-{key}.t3s'
    if not installed.exists():
        t3.install(a.core, a.chapter, installed)
    expected = battles(json.loads(a.spec.read_text()))
    starts, events, last = walk(installed, expected, cache, key)
    res = [{'map': f'{p} (band {b})'} for b, p in expected]
    for r, (state, heap) in zip(res, starts):
        r['start'] = {'free': heap['free'], 'max_block': heap['max_block']}
    th = [threading.Thread(target=scenario_auto, args=(state, a.seconds, r.setdefault('play', {})))
          for r, (state, _) in zip(res, starts)]
    for t in th: t.start()
    for t in th: t.join()

    fails = [f'walk: {e}' for e in events if e.startswith(('AMS ', 'hardware protection'))]
    for r in res:
        m, p = r['map'], r.get('play', {})
        if 'start' not in r:
            fails.append(f'{m}: the battle never started ("Not enough RAM"?): the walk ended with '
                         f'{last["free"]} bytes free, largest block {last["max_block"]}'); continue
        if 'error' in p: fails.append(f'{m}: {p["error"]}')
        for e in p.get('events', []):
            if e.startswith(('AMS ', 'hardware protection')): fails.append(f'{m}: {e}')
        low = p.get('heap', {}).get('min_max_block')
        r['play_min'] = {'free': p.get('heap', {}).get('min_free'), 'max_block': low}
        if low is not None and low < FLOOR:
            fails.append(f'{m}: largest free heap block {low} bytes in play, under {FLOOR}')
    table = {r['map']: {'start_free': r.get('start', {}).get('free'),
                        'start_block': r.get('start', {}).get('max_block'),
                        'play_free': r.get('play_min', {}).get('free'),
                        'play_block': r.get('play_min', {}).get('max_block'),
                        'end': r.get('play', {}).get('end')} for r in res}
    for m, v in table.items():
        print(f'{m:14s} start {v["start_free"]} free / {v["start_block"]} block   '
              f'play min {v["play_free"]} / {v["play_block"]}   {v["end"] or ""}')
    if a.baseline and a.save_baseline:
        a.baseline.write_text(json.dumps({'seconds': a.seconds, 'maps': table}, indent=1) + '\n')
        print(f'baseline written: {a.baseline}')
    elif a.baseline and a.baseline.exists():
        b = json.loads(a.baseline.read_text())
        for m, v in table.items():
            was = b['maps'].get(m)
            if not was or b.get('seconds') != a.seconds:
                continue
            for f in ('start_free', 'play_block'):
                if v[f] is not None and was[f] is not None and v[f] < was[f] - DROP:
                    fails.append(f'{m}: {f} {v[f]} bytes, baseline {was[f]} (-{was[f] - v[f]})')
    print(f'ram-check: {len(starts)}/{len(expected)} battles in {time.time() - t0:.0f} s')
    for f in fails:
        print('FAIL', f)
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
