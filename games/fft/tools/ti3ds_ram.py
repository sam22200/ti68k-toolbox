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
           the heap's lowest free total and largest free block, AMS errors. The heap is walked on
           every emulated frame (ti3ds monitor.c): FLOOR holds between two game frames (State.tick
           moved) once the surface layer is installed; the battle-start draw's own frame, the
           walks that find its part, holds DRAW_FLOOR and must be seen

  install  every set the engine can draw on each battle (campaign/fx_worst.py: every weather,
           scroll and moment option, every seed, Design "the map's own") against the heap hole
           at that battle's first frame, before the layer: each part must leave KEEP bytes
           (surface_door.inc), the RAM as the engine's draw counts it (studio/fxpick.py
           ram_bytes = surface_pick.inc surf_ram_fits; 8,496 bytes predicted = measured for
           Gariland's 11+65b+68b): the draw keeps to what fits, so a set over it is a model
           the engine and the Studio no longer share
  worst    each battle plays under the biggest set in RAM that a fixed Design draws and that
           installs whole, forced from RAM; its layer must keep that set

    ti3ds_ram.py CORE.89g CHAPTER.89g SPEC.json [--seconds 20] [--keep DIR]
                 [--baseline F [--save-baseline [--accept-drift R]]] [--incomplete fail|report]

Exit status 1 when a battle the steps list is never reached, an AMS error or protection
fault, a largest free block under FLOOR bytes, a forced set the layer did not keep whole, a
draw that does not install whole (--incomplete report: listed only), or -- against --baseline -- a map that lost more than DROP bytes of its free
heap at the start or of its lowest block during play. When the
baseline was saved on another forced set, the lowest block in play is not compared (FLOOR and
the set kept whole still hold), the heap at the start is: it is read before the set is forced.
Each run and each --save-baseline is logged in campaign/baseline_history.jsonl; a new baseline
more than DROP bytes under the anchor's is refused without --accept-drift "the user's reason".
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
from ti3ds_check import fx_worst, history, scenario_auto

# THE DRAW'S FRAME (the user's choice, 2026-12-20: "Plancher dédié au tirage"). surf_load
# (surface_door.inc) copies the battle-start draw's part with no air kept, runs it (op 6) and
# frees it before the game frame ends; a walk every 30 emulated frames saw that dip by phase
# (Gariland 34-46 bytes, HEAD as well). Nothing allocates in that window: between the malloc in
# surf_part_in and surf_give, the code is fcopy, memset, surf_needs, rt_file twice
# (SymFindPtr and HeapDeref; HLock only for a RAM variable, the ffsurf banks are archived) and
# surf_pick, all in one surf_load; the battle's interrupts are the grayscale auto-int 1
# (tick_handler: ticks++) and AMS's own, which do not call the heap manager. Measured too:
# every walk of the window holds the same number of blocks (draw_blocks). So that frame only
# needs the part itself to fit: pick_room's model, and a block left (DRAW_FLOOR, > 0); KEEP
# (256) would fail there by design. The frame must be walked when the battle plays a forced
# set and the part fits (pick_room): every battle of Chapter I today; one without a layer, or
# whose part does not fit (no draw at all, listed below), is walked every 30 frames as before.
# The window is found by its block's size, the part's RAM bytes in the shipped bank (the same
# record surf_part_in reads; up to 8 bytes more: AMS splits a free block only when the rest is
# 10 bytes or more, else gives it whole -- measured, ti3ds monitor.c), so a size change shows as
# "never walked". The draw runs once a
# pass of surface_door.inc's install loop -- the second pass, tiles lent, when the first left
# effects out (both Chapter I battles today) -- so its frame shows as one or two windows, in
# one game frame: another block of that size elsewhere shows as a third window or a second
# game frame. DRAW_ALLOC pins the engine's no-air malloc this models.
DRAW_FLOOR = 1
DRAW_ALLOC = 'malloc(size + (k == SURF_DOOR_PICK ? 0 : SURF_DOOR_KEEP))'

FLOOR = 128          # the largest free block a battle may reach: below, the next allocation
                     # (a band slot, an effect's bank) has nothing to take
DROP = 512           # bytes a map may lose against its baseline before it is a regression
KEYS = ('SHIFT', 'UP', 'ENTER', 'ALPHA', 'ENTER')   # skip a scene (Yes); place, confirm and start a
                     # deployment; advance a battle's results -- one cycle fits every step


def battles(spec):
    """[(band, prefix)] of the chapter's battle steps, in story order."""
    routes = {r['band']: r['prefix'] for r in spec['routes']}
    return [(s['argument'] // 100, routes.get(s['argument'] // 100, '?'))
            for s in spec['steps'] if s['program'] == 'battle']


# THE BATTLES' DRAW (2026-12-21): a campaign battle seeds its rolls from the clock when it loads
# (scenario_load.inc), and how long the walk takes to get there follows the packages' sizes: a
# Formation sprite more (34c7d568) rolled other HP at Gariland and another plan for its first AI
# unit, and fluidity-check read that as 100 frames slower. With the archived variable fftseed
# sent first, every battle of the walk seeds from SEED: ram-check and fluidity-check compare
# builds on the same rolls. Its states are named KEY-s (SEED_TAG) apart from an unseeded walk's.
SEED = 0x2B5
SEED_TAG = '-s'


def seed_file(cache):
    """fftseed.89y in cache: SEED as a two-byte data variable."""
    import subprocess
    f = Path(cache) / 'fftseed.89y'
    if not f.exists():
        (Path(cache) / 'fftseed.bin').write_bytes(SEED.to_bytes(2, 'big'))
        subprocess.run([str(t3.ROOT / 'tools/gcc4ti-bin/bin/ttbin2oth'), '-89', 'dat', 'fftseed.bin', 'fftseed'],
                       cwd=cache, check=True, capture_output=True)
    return f


# The story battles the player travels to (their deployment step is `from_map`): from the world map
# the walk moves the hand onto each place, enters it, and the cycle of KEYS goes on from there.
GARILAND, MANDALIA, IGROS, SWEEGY, DORTER, FOVOHAM, ZEKLAUS, FORT, LENALIA, ZEAKDEN = 7, 25, 3, 27, 10, 26, 29, 18, 30, 16          # the save's location: the map's place + 1
HAND = {(GARILAND, MANDALIA): (('LEFT', 24), ('UP', 6)), (MANDALIA, IGROS): (('UP', 26), ('LEFT', 12)),
        (IGROS, SWEEGY): (('RIGHT', 58), ('DOWN', 20)), (MANDALIA, SWEEGY): (('RIGHT', 50), ('UP', 2)),
        (SWEEGY, DORTER): (('RIGHT', 20), ('DOWN', 13)), (DORTER, ZEKLAUS): (('RIGHT', 3), ('UP', 19)),
        (ZEKLAUS, IGROS): (('LEFT', 97), ('UP', 22)), (IGROS, FORT): (('RIGHT', 12), ('DOWN', 46)),
        (FORT, IGROS): (('LEFT', 12), ('UP', 56)), (IGROS, FOVOHAM): (('UP', 29), ('RIGHT', 36)),   # (up first: Lenalia Plateau catches the hand)
        # stopped on the way by a random battle
        (SWEEGY, IGROS): (('UP', 32), ('LEFT', 54)), (MANDALIA, FORT): (('RIGHT', 4), ('DOWN', 22)), (MANDALIA, LENALIA): (('UP', 20), ('RIGHT', 36)),
        (LENALIA, FOVOHAM): (('UP', 24), ('LEFT', 4)), (FOVOHAM, ZEAKDEN): (('LEFT', 26), ('DOWN', 14)),
        (IGROS, MANDALIA): (('RIGHT', 12), ('DOWN', 26)), (FORT, MANDALIA): (('UP', 22), ('LEFT', 4))}
# band: where the party stands when it may leave and the story flag set by then, then its trips: the
# place, the flag its scenes set (on leaving or on arriving; 0: the battle waits there)
TRAVEL = {10: (GARILAND, 2, ((MANDALIA, 8), (MANDALIA, 0))),       # (Ramza's father's scene keeps it at Gariland)
          12: (MANDALIA, 16, ((IGROS, 64), (SWEEGY, 0))),
          14: (SWEEGY, 128, ((DORTER, 0),)),
          17: (DORTER, 512, ((ZEKLAUS, 0),)),
          18: (ZEKLAUS, 8192, ((IGROS, 16384), (FORT, 0))),        # (8192: Wiegraf's scene after the cellar has played; 16384: Larg's at Igros)
          20: (FORT, 131072, ((IGROS, 524288), (MANDALIA, 1048576), (LENALIA, 0))),
          16: (LENALIA, 2097152, ((FOVOHAM, 0),)),
          22: (FOVOHAM, 2048, ((ZEAKDEN, 0),))}         # (131072: the Beoulve residence's scene after the fort's; 524288: Dycedarg's room, then the residence at dusk; 1048576: the reed flute)


def flags(save):
    """A save's first 24 story flags."""
    return save[4] | save[5] << 8 | save[6] << 16


def travel(emu, band):
    """From the world map to a story place, once: whether the map was there. The scenes on the way
    are skipped, a random battle met on it is won and the way taken again."""
    from ti3ds_story import variable, LOC
    start, ready, trips = TRAVEL[band]
    live = variable(emu, 'ffsave')
    if not live or live[LOC] != start or not flags(live) & ready:
        return False
    for place, flag in trips:
        for _ in range(8):
            if flags(live) & flag if flag else live[LOC] == place:
                break
            emu.frames(400)                             # the results' fade, Now Loading, the map
            emu.keys('SHIFT', gap=30)                   # (the roads it unveils, all at once)
            for key, n in HAND[live[LOC], place]:
                emu.post(f'/hold?key={key}&down=1'); emu.frames(n); emu.post(f'/hold?key={key}&down=0'); emu.frames(4)
            emu.frames(60); emu.keys('ENTER', gap=30); emu.frames(900)
            fought = False
            for i in range(300):
                live = variable(emu, 'ffsave') or live
                if flags(live) & flag if flag else live[LOC] == place:
                    break
                emu.state = None
                if emu.find_state() is None:
                    if fought:
                        emu.frames(900); break
                elif not fought and emu.read('open_stage') == 0 and emu.read('banner'):
                    emu.post(f'/mem?addr={emu.addr("end")}', bytes([1])); fought = True
                emu.keys(KEYS[i % len(KEYS)], gap=30)
        else:
            raise SystemExit(f'ti3ds_ram: band {band}, place {place} never reached')
    return True


def walk(installed, expected, cache, key, seed=False):
    """Each battle's first frame as a state file, with the heap there: [(state, heap)]. seed:
    fftseed sent first (SEED above; key then ends with SEED_TAG)."""
    out, emu = [], t3.Emu.start(installed)
    try:
        if seed:
            emu.post('/send?archive=yes', seed_file(cache).read_bytes()); emu.post('/wait')
        emu.post('/run?prog=fftstory&args='); emu.post('/wait'); emu.frames(240)
        ended, away = True, False                     # waiting for a battle to begin; to travel to
        for i in range(400 * len(expected)):
            emu.state = None
            if emu.find_state() is not None:
                if ended and emu.read('open_stage') == 0 and emu.read('banner'):
                    state = cache / f'ram-{key}-{len(out)}.t3s'
                    emu.save(state)
                    heap = emu.heap()
                    heap['hole'] = fx_worst().hole(emu, False)   # (no layer yet: its free block; None if in)
                    out.append((state, heap))
                    if len(out) == len(expected):
                        break
                    emu.post(f'/mem?addr={emu.addr("end")}', bytes([1]))     # won: go on
                    ended = False
            elif not ended:
                ended = True                          # that battle's program has returned
                away = expected[len(out)][0] in TRAVEL
            if ended and away and emu.state is None and travel(emu, expected[len(out)][0]):
                away = False; continue
            if emu.state is None or not emu.read('open_stage'):
                emu.keys(KEYS[i % len(KEYS)], gap=30); continue
            emu.keys(KEYS[i % len(KEYS)], gap=2)          # a dialogue: its battle may follow at once (no fade between)
            for _ in range(14):
                if emu.find_state() is None or not emu.read('open_stage'):
                    break
                emu.frames(2)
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
    ap.add_argument('--accept-drift', metavar='REASON', help='with --save-baseline: the user accepts heap that '
                    'drifts from the anchor (campaign/baseline_history.py), in their words')
    ap.add_argument('--incomplete', choices=('report', 'fail'), default='fail',
                    help='a draw that does not install whole: fails (the user, 2026-12-15), or is only listed (report)')
    a = ap.parse_args()
    t0 = time.time()
    if DRAW_ALLOC not in (Path(__file__).resolve().parents[1] / 'surface_door.inc').read_text():
        raise SystemExit(f'ti3ds_ram: surface_door.inc no longer allocates the draw\'s part as {DRAW_ALLOC}: '
                         'the draw\'s frame is told apart by that block (DRAW_FLOOR above)')
    cache = a.keep or Path(tempfile.mkdtemp(prefix='ti3ds-ram-'))
    cache.mkdir(parents=True, exist_ok=True)
    key = hashlib.sha1(Path(a.core).read_bytes() + Path(a.chapter).read_bytes()).hexdigest()[:12]
    installed = cache / f'installed-{key}.t3s'
    if not installed.exists():
        t3.install(a.core, a.chapter, installed)
    expected = battles(json.loads(a.spec.read_text()))
    starts, events, last = walk(installed, expected, cache, key + SEED_TAG, seed=True)
    res = [{'map': f'{p} (band {b})', 'prefix': p} for b, p in expected]
    W = fx_worst()
    for r, (state, heap) in zip(res, starts):
        r['start'] = {'free': heap['free'], 'max_block': heap['max_block']}
        if heap['hole'] is None:
            raise SystemExit(f"ti3ds_ram: {r['map']}: the surface layer is in the heap at the first frame, no hole to read")
        b = W.of(a.spec, r['prefix'], heap['hole'])
        r['incomplete'] = [d for d in b['draws'] if not W.fits(d, heap['hole'])]
        r['draws'] = len(b['draws'])
        r['force'] = W.forced(a.spec, r['prefix'], 'ram', heap['hole'])
        r['hole'] = heap['hole']
        r['pick'] = W.pick_room(heap['hole'])
    res, never = [r for r in res if 'force' in r], [r for r in res if 'force' not in r]
    for r in res:                        # (a draw part the heap cannot take goes into the pose cache:
        # no heap block of its size to walk)
        r['draw'] = r['pick'][0] if r['force']['ids'] and r['pick'][0] <= r['pick'][1] and r['draws'] > 1 else 0
        # (one draw: the map's own set alone, no part to draw it)
    th = [threading.Thread(target=scenario_auto, args=(state, a.seconds, r.setdefault('play', {}), r['force'], r['draw']))
          for r, (state, _) in zip(res, starts)]
    for t in th: t.start()
    for t in th: t.join()

    res += never
    fails = [f'walk: {e}' for e in events if e.startswith(('AMS ', 'hardware protection'))]
    for r in res:
        m, p = r['map'], r.get('play', {})
        if 'start' not in r:
            fails.append(f'{m}: the battle never started ("Not enough RAM"?): the walk ended with '
                         f'{last["free"]} bytes free, largest block {last["max_block"]}'); continue
        if 'error' in p: fails.append(f'{m}: {p["error"]}')
        if p.get('frozen'): fails.append(f'{m}: the battle froze after {p["frozen"]} s (no game frame for 5 s)')
        for e in p.get('events', []):
            if e.startswith(('AMS ', 'hardware protection')): fails.append(f'{m}: {e}')
        low = p.get('heap', {}).get('min_max_block')
        r['play_min'] = {'free': p.get('heap', {}).get('min_free'), 'max_block': low}
        if low is not None and low < FLOOR:
            fails.append(f'{m}: largest free heap block {low} bytes in play, under {FLOOR}')
        h = p.get('heap', {})
        d = r['draw_min'] = {'walks': h.get('draw_walks', 0), 'free': h.get('draw_min_free'),
                             'max_block': h.get('draw_min_max_block'), 'blocks': h.get('draw_blocks'),
                             'windows': h.get('draw_windows', 0)}
        if 'error' not in p and r['draw'] and not d['walks']:
            fails.append(f'{m}: the battle-start draw\'s frame ({r["pick"][0]}-byte part) was never walked')
        if d['walks'] and d['max_block'] < DRAW_FLOOR:
            fails.append(f'{m}: largest free heap block {d["max_block"]} bytes during the battle-start draw, '
                         f'under {DRAW_FLOOR}')
        if h.get('draw_windows', 0) > 2 or h.get('draw_game_frames', 0) > 1:
            fails.append(f'{m}: a {r["draw"]}-byte block in {h["draw_windows"]} windows over {h["draw_game_frames"]} '
                         f'game frames (the draw: one a pass, two passes at most, one frame): another block of '
                         f'the draw\'s size, the draw\'s frame no longer told apart')
        if d['walks'] and d['blocks'][0] != d['blocks'][1]:
            fails.append(f'{m}: the heap held {d["blocks"][0]} to {d["blocks"][1]} blocks during the battle-start '
                         f'draw: something else allocated in its frame')
        if r['pick'][0] > max(r['pick'][1], W.PICK_CACHE):
            fails.append(f'{m}: the draw\'s part ({r["pick"][0]} bytes) does not fit what the base leaves '
                         f'({r["pick"][1]}): the battle draws no effect at all'); continue
        kept, want = (p.get('layer') or {}).get('kept', []), r['force']['ids']
        if not r['force']['ram']['parts']:
            want = []                     # baked bottoms alone (already in the view): the base gives
                                          # it all back (surf_link; check_fx_limits.py's same rule)
        if 'error' not in p and kept != want:
            fails.append(f'{m}: the layer keeps {"+".join(kept) or "nothing"}, the forced draw is '
                         f'{"+".join(want) or "no layer"} ({r["force"]["ram"]["need"]} bytes): the model said it fits')
    table = {r['map']: {'start_free': r.get('start', {}).get('free'),
                        'start_block': r.get('start', {}).get('max_block'),
                        'play_free': r.get('play_min', {}).get('free'),
                        'play_block': r.get('play_min', {}).get('max_block'),
                        'end': r.get('play', {}).get('end'),
                        'catalogue': r['force']['key'] if 'force' in r else None,
                        'effects': r['force']['ids'] if 'force' in r else None,
                        'need': r['force']['ram']['need'] if 'force' in r else None,
                        'hole': r.get('hole'),
                        'incomplete': len(r['incomplete']) if 'incomplete' in r else None} for r in res}
    for r in res:
        m, v = r['map'], table[r['map']]
        print(f'{m:14s} start {v["start_free"]} free / {v["start_block"]} block   '
              f'play min {v["play_free"]} / {v["play_block"]}   {v["end"] or ""}')
        d = r.get('draw_min') or {}
        if 'pick' in r and r['pick'][0] > r['pick'][1]:
            print(f'{"":14s} the draw\'s {r["pick"][0]}-byte part in the pose cache (the heap leaves {r["pick"][1]})')
        if d.get('walks'):
            print(f'{"":14s} the draw\'s frame ({r["pick"][0]}-byte part): min {d["free"]} free / {d["max_block"]} block, '
                  f'{d["walks"]} walks, {d["blocks"][0]} blocks, {d["windows"]} pass(es)')
        if 'force' in r:
            f = r['force']
            print(f'{"":14s} under {"+".join(f["ids"]) or "no layer"} ({f["ram"]["need"]} bytes, the biggest a fixed '
                  f'Design draws that fits; every draw\'s biggest {"+".join(f["worst"]["ids"])}, {f["worst"]["ram"]["need"]}); '
                  f'hole {r["hole"]}: {len(r["incomplete"])} of {r["draws"]} draws do not install whole')
            for d in sorted(r['incomplete'], key=lambda d: -d['ram']['need'])[:5]:
                print(f'{"":16s}{W.name(d)}: {d["ram"]["need"]} bytes + {W.KEEP} > {r["hole"]}  {"Design %d weather %d scroll %d moment %d" % tuple(d["settable"]) if d["settable"] else "a new draw"}')
    new, tol = {'seconds': a.seconds, 'maps': table}, dict(bytes=DROP)
    if a.baseline and a.save_baseline:
        was = json.loads(a.baseline.read_text()) if a.baseline.exists() else None
        if history().record('ram', new, was, key, tol, a.accept_drift):
            a.baseline.write_text(json.dumps(new, indent=1) + '\n')
            print(f'baseline written: {a.baseline}')
        else:
            fails.append('the new baseline drifts from the anchor (refused, above)')
    if a.baseline and not a.save_baseline and a.baseline.exists():
        b = json.loads(a.baseline.read_text())
        for r in res:
            m, v = r['map'], table[r['map']]
            was = b['maps'].get(m)
            if not was or b.get('seconds') != a.seconds or 'force' not in r:
                continue
            other = W.stale(was, r['force'])
            if other:
                print(f'{m}: the forced set is {"+".join(r["force"]["ids"]) or "no layer"}, the baseline\'s '
                      f'{"+".join(was.get("effects") or []) or "no layer"}: play_block not compared')
            for f in ('start_free',) if other else ('start_free', 'play_block'):
                if v[f] is not None and was[f] is not None and v[f] < was[f] - DROP:
                    fails.append(f'{m}: {f} {v[f]} bytes, baseline {was[f]} (-{was[f] - v[f]})')
    if a.incomplete == 'fail':
        for r in res:
            if r.get('incomplete'):
                fails.append(f'{r["map"]}: {len(r["incomplete"])} of {r["draws"]} draws do not install whole in '
                             f'{r["hole"]} bytes (the biggest {W.name(max(r["incomplete"], key=lambda d: d["ram"]["need"]))})')
    if a.baseline and not a.save_baseline:
        history().log_check('ram', new, key, 'fail' if fails else 'ok', tol)
    print(f'ram-check: {len(starts)}/{len(expected)} battles in {time.time() - t0:.0f} s')
    for f in fails:
        print('FAIL', f)
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
