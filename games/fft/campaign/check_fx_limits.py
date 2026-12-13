#!/usr/bin/env python3
"""The battle at the limits, on the real AMS (user 2026-12-13: "il faut tester aux limites
tout ça", then "sélectionne une map qui va pousser le truc aux limites ... la RAM, les combats,
les effets"): the catalogue's heaviest map with water, Finath River (088: view 1 at 18,464 of
18,520 depth bytes, the most water tiles of all, 52, the scenario's storm), ripped as a Studio
trial route (studio/trial.py: its own SURF_FX block, no record written) with the engine's
whole unit table, FFT_CORE_UNIT_MAX 13 (Gariland's units, six players against seven), played
by the AI on both sides on ti3ds-pc against the shipped core, every scenario in its own server:

  storm    the scenario's storm and a fixed Design: rain.inc's drops over a drawn water bottom
  cloud    Weather forced to cloud, Design "fixed 2": the heaviest set the core's MOD_SURF
           carries on this map (water bottom 8 + cloud shadows 63, 57k a frame)

--bench adds the rest of the options (no layer at all, the original rain alone, a baked
bottom, the two lighter Scroll settings, a new draw) and writes a table, x/fx-limits/bench.md.

Each: the battle starts, MOD_SURF's image is in the heap exactly when the draw keeps a set
(installed, not refused for want of RAM), SECONDS of AI with no stalled turn and no AMS
error, the largest free block never under FLOOR, the pace no slower than MIN_FPS.
~1 min after packages.

    check_fx_limits.py [--map N] [--seconds S] [--bench] [--keep DIR]
"""
import argparse
import hashlib
import json
import os
import re
import struct
import subprocess
import sys
import threading
from pathlib import Path

HERE = Path(__file__).resolve().parent
FFT = HERE.parent
ROOT = FFT.parents[1]
sys.path[:0] = [str(FFT / 'studio'), str(FFT / 'tools')]

MAP = 88
SECONDS = 20
FLOOR = 128                  # ti3ds_ram.FLOOR
MIN_FPS = 18.0               # the trial ran 25.1 on Finath (2026-12-13); Orbonne's AI battle 22.8
UNITS = int(re.search(r'^#define FFT_CORE_UNIT_MAX (\d+)', (FFT / 'core_limits.h').read_text(), re.M)[1])   # 13
# name: (fx_opt = Weather | Scroll << 4, Design = st.scenery bits 5-7, what it shows)
# Weather 0 auto, else 1 + WEATHERS.index; Design 0 a new draw, 1 the map's own set, 2.. fixed 1..
GUARD = {
    'storm': (0, 3, 'the scenario\'s storm, fixed 2'),
    'cloud': (3, 3, 'Weather cloud, fixed 2'),
}
BENCH = {
    'bare': (1, 1, 'Weather clear, the map\'s own (none): no layer'),
    'rain': (0, 1, 'the scenario\'s storm, the map\'s own (none): rain.inc alone'),
    'storm': GUARD['storm'],
    'clear': (1, 3, 'Weather clear, fixed 2'),
    'cloud': GUARD['cloud'],
    'smooth': (3 | 1 << 4, 3, 'cloud, Scroll "smooth only"'),
    'light': (3 | 2 << 4, 3, 'cloud, Scroll "smooth, light"'),
    'new': (0, 0, 'auto, a new draw (rt_seed)'),
}


def surf_image_bytes():
    """MOD_SURF's image size, read from the module bank that carries it (tools/module.py)."""
    text = (FFT / 'fft.h').read_text()
    k = int(re.search(r'#define MOD_SURF (\d+)', text)[1])
    for name in ('ffbm', 'ffbn', 'ffbo', 'ffbp'):
        b = (HERE / 'data' / (name + '.bin')).read_bytes()
        first, count = struct.unpack_from('>2H', b, 4)
        if first <= k < first + count:
            at = struct.unpack_from('>H', b, 14 + 2 * (k - first))[0]
            assert b[at:at + 4] == b'FMD2', name
            return struct.unpack_from('>H', b, at + 6)[0]
    raise SystemExit('MOD_SURF %d in no module bank' % k)


def heap_blocks(host):
    """[(size, locked)] of every AMS heap block (ti-mem heap over ti3ds-pc's API)."""
    env = dict(os.environ, TI_TARGET='3ds', TI3DS_HOST=host, PATH='%s:%s' % (ROOT / 'tools/bin', os.environ['PATH']))
    out = subprocess.run(['ti-mem', 'heap'], capture_output=True, text=True, env=env, check=True).stdout
    return [(int(m[1]), m[2] == 'L') for m in re.finditer(r'^\s*\d+\s+[0-9A-F]{6}\s+(\d+)\s*(L?)', out, re.M)]


def expected(m, opt, design):
    """What the battle-start draw keeps (studio/fxpick.py = surface_pick.inc, fxpick-test):
    (weather, [effects], rain.inc on), or None for a new draw (rt_seed is the calculator's)."""
    if design == 0:
        return None
    import fxpick as P
    import mapstudio as ms
    import surface_fx
    cat = P.catalogue()
    orig = {'rain': 2, 'storm': 3}.get(ms.decision(m, 'weather') or 'none', 0)
    if design == 1:                      # the map's own Studio set
        own = (ms.decision(m, 'fx_water') or []) + (ms.decision(m, 'fx_weather') or [])
        w = (opt & 15) - 1 if opt & 15 else None
        rain = orig >= 2 and not opt & 15 or w in (P.RAIN, P.STORM)
        return (P.fx.WEATHERS[w] if w is not None else None), [str(i) for i in own], rain
    w, picks, rain = P.pick(P.pool(m), P.table(), set(P.forbidden()), opt & 15, opt >> 4, P.seed_of(design, m),
                            orig, {cat.index(i) for i in P.OWN_RAIN}, {cat.index(i) for i in surface_fx.CARRIED})
    return (None if w is None else P.fx.WEATHERS[w]), [cat[e['fx']] for e in picks], rain


def scenario(state, opt, design, seconds, image, out):
    import ti3ds_fft as t3
    emu = t3.Emu.start(state)
    try:
        emu.datasheet(True)
        if emu.find_state() is None:
            out['error'] = 'no battle State'
            return
        # the Settings' rows, by RAM (config.inc writes the same), before the battle's draw
        emu.post('/mem?addr=%d' % emu.addr('fx_opt'), bytes([opt]))
        sc = emu.read('scenery')
        emu.post('/mem?addr=%d' % emu.addr('scenery'), bytes([(sc & 0x1F) | design << 5]))
        emu.watch_fft()
        emu.post('/heap?every=30&low=1024&reset=1')
        st = emu.snapshot()
        bits = sum(1 << u['i'] for u in st['units'] if u['team'] == 'P')
        emu.post('/mem?addr=%d' % emu.addr('auto_units'), struct.pack('>H', bits))
        emu.frames(120)
        out['surf_block'] = any(image <= s <= image + 4 for s, _ in heap_blocks(emu.host))
        frames, stall, last, since, done = 60 * seconds, 0, None, 0, 0
        while done < frames:
            if emu.read('mode') == t3.mode('MENU') and emu.read('ai') == t3.ai('OFF'):
                emu.post('/mem?addr=%d' % emu.addr('ai'), bytes([t3.ai('THINK')]))
                emu.post('/mem?addr=%d' % emu.addr('mode'), bytes([t3.mode('BROWSE')]))
            emu.frames(300)
            done += 300
            act = emu.read('act')
            since = since + 300 if act == last else 0
            last = act
            if since > 60 * 60:
                stall, since = stall + 1, 0
            if emu.read('end'):
                break
        out['surf_block_end'] = any(image <= s <= image + 4 for s, _ in heap_blocks(emu.host))
        out['fx_opt'], out['design'] = emu.read('fx_opt'), emu.read('scenery') >> 5
        out['units'] = len(emu.snapshot()['units'])
        out['load'] = {k: emu.load()[k] for k in ('frames', 'fps', 'busy_max', 'dropped')}
        out['heap'] = emu.heap()
        out['stalled_turns'] = stall
        out['events'] = [e['text'] for e in emu.events() if e['text'].startswith(('AMS ', 'hardware protection'))]
    finally:
        emu.stop()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--map', type=int, default=MAP)
    ap.add_argument('--seconds', type=int, default=SECONDS)
    ap.add_argument('--bench', action='store_true', help='every option, a table in KEEP/bench.md')
    ap.add_argument('--keep', type=Path, default=HERE / 'x/fx-limits')
    a = ap.parse_args()
    import trial
    import ti3ds_fft as t3
    import ti3ds_ram
    out = a.keep
    (out / 'data').mkdir(parents=True, exist_ok=True)
    for f in (out / 'data').iterdir():
        f.unlink()
    made = trial.route(a.map, out / 'data', 'check', record=False, units=UNITS)
    chapter, _ = trial.package(a.map, out, made['keep'])
    key = hashlib.sha1(trial.CORE.read_bytes() + chapter.read_bytes()).hexdigest()[:12]
    installed = out / ('installed-%s.t3s' % key)
    if not installed.exists():
        t3.install(str(trial.CORE), str(chapter), installed)
    starts, events, last = ti3ds_ram.walk(installed, ti3ds_ram.battles(json.loads((out / 'trial.json').read_text())), out, key)
    fails = ['walk: ' + e for e in events if e.startswith(('AMS ', 'hardware protection'))]
    if not starts:
        print('FAIL map %d: the battle never started (%d bytes free, largest block %d)' % (a.map, last['free'], last['max_block']))
        return 1
    state, heap = starts[0]
    image = surf_image_bytes()
    plan = BENCH if a.bench else GUARD
    res = {n: {} for n in plan}
    th = [threading.Thread(target=scenario, args=(state, plan[n][0], plan[n][1], a.seconds, image, res[n])) for n in res]
    for t in th:
        t.start()
    for t in th:
        t.join()
    rows = []
    for n, r in res.items():
        opt, design, what = plan[n]
        want = expected(a.map, opt, design)
        r['expected'] = want
        if 'error' in r:
            fails.append('%s: %s' % (n, r['error']))
            continue
        h, ld = r['heap'], r['load']
        layer = r['surf_block'] and r['surf_block_end']
        drawn = '?' if want is None else ('+'.join(want[1]) or '-') + (' +rain' if want[2] else '')
        print('%-6s map %d  %2d units  free at end %5d / %5d  min block %5d  MOD_SURF %-3s  %.1f fps  %4d dropped  %4dk max  set %s'
              % (n, a.map, r['units'], h['free'], h['max_block'], h['min_max_block'],
                 'in' if layer else 'out', ld['fps'], ld['dropped'], ld['busy_max'] // 1000, drawn))
        rows.append((n, what, drawn, layer, r['units'], ld['fps'], ld['dropped'], ld['busy_max'] // 1000,
                     h['free'], h['max_block'], h['min_max_block']))
        if r['units'] != UNITS:
            fails.append('%s: %d units in State, %d expected' % (n, r['units'], UNITS))
        if want is not None and layer != bool(want[1]):
            fails.append('%s: MOD_SURF\'s image (%d bytes) %s the heap, the draw keeps %s%s' % (
                n, image, 'in' if layer else 'not in', drawn,
                '' if layer else ': the layer refused for want of RAM?'))
        if want is None and not (r['surf_block'] == r['surf_block_end']):
            fails.append('%s: MOD_SURF\'s image came or went during the battle' % n)
        if h['min_max_block'] < FLOOR:
            fails.append('%s: largest free block %d bytes in play, under %d' % (n, h['min_max_block'], FLOOR))
        if ld['fps'] < MIN_FPS:
            fails.append('%s: %.1f fps, under %.0f' % (n, ld['fps'], MIN_FPS))
        if r['stalled_turns']:
            fails.append('%s: %d stalled turn(s)' % (n, r['stalled_turns']))
        fails += ['%s: %s' % (n, e) for e in r['events']]
    (out / 'result.json').write_text(json.dumps(dict(map=a.map, units=UNITS, start=heap, image=image, scenarios=res), indent=1) + '\n')
    if a.bench:
        md = ['# Battle at the limits: map %03d, %d units, %d s of AI each (ti3ds-pc, datasheet cycles)' % (a.map, UNITS, a.seconds),
              '', 'Battle start: %d bytes free, largest block %d. MOD_SURF image %d bytes.' % (heap['free'], heap['max_block'], image), '',
              'The start state carries a draw (the scenario\'s Design), so a scenario that drops the layer',
              'frees it after a frame: read its RAM in the "end" columns; "min block" covers the whole run.', '',
              '| scenario | options | set drawn | MOD_SURF | units | fps | dropped | longest frame (k cycles) '
              '| free at end | largest block at end | min block |',
              '|---|---|---|---|---|---|---|---|---|---|---|']
        md += ['| %s | %s | %s | %s | %d | %.1f | %d | %d | %d | %d | %d |' % (n, w, d, 'in' if l else 'out', u, f, dr, lk, fe, be, mb)
               for n, w, d, l, u, f, dr, lk, fe, be, mb in rows]
        (out / 'bench.md').write_text('\n'.join(md) + '\n')
        print('bench: %s' % (out / 'bench.md'))
    for f in fails:
        print('FAIL', f)
    print('fx-limits: map %d, %d units, %s' % (a.map, UNITS, 'every rule holds' if not fails else '%d failure(s)' % len(fails)))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
