#!/usr/bin/env python3
"""The battle at the limits, on the real AMS (user 2026-12-13: "il faut tester aux limites
tout ça", then "sélectionne une map qui va pousser le truc aux limites ... la RAM, les combats,
les effets"): the catalogue's heaviest map with water, Finath River (088: view 1 at 18,464 of
18,520 depth bytes, the most water tiles of all, 52, the scenario's storm), ripped as a Studio
trial route (studio/trial.py: its own SURF_FX block, no record written) with the engine's
whole unit table, FFT_CORE_UNIT_MAX 13 (Gariland's units, six players against seven), played
by the AI on both sides on ti3ds-pc against the shipped core, every scenario in its own server:

  storm    the scenario's storm and a fixed Design: rain.inc's drops over a drawn water bottom
  cloud    Weather forced to cloud, Design "fixed 2": a heavy set the core's MOD_SURF
           carries on this map (24d+58+68b under the RAM rule, 2026-12-15)

The draw keeps to the RAM (surface_pick.inc SurfPickRam): the expected set is fxpick.pick's
with the free block the engine read (surf_job.avail, data/surface_layout.json), the battle's
water tiles and its block's zones -- the engine's draw held to the model's.

--bench adds the rest of the options (no layer at all, the original rain alone, a baked
bottom, the two lighter Scroll settings, a new draw) and writes a table, x/fx-limits/bench.md.

Each: the battle starts, MOD_SURF's image is in the heap exactly when the draw keeps a set
(installed, not refused for want of RAM) with each drawn effect's part beside it, SECONDS of AI with no stalled turn and no AMS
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
    # the draws above keep only baked bottoms at 13 units (no RAM for a plane): the DEBUG page
    # forces the cloud shadows, which read no mask, so a part is copied in on the real AMS
    'part': (0, 1, 'DEBUG forced 63: a part copied in', '63'),
}
BENCH = {
    'bare': (1, 1, 'Weather clear, the map\'s own (none): no layer'),
    'rain': (0, 1, 'the scenario\'s storm, the map\'s own (none): rain.inc alone'),
    'storm': GUARD['storm'],
    'clear': (1, 3, 'Weather clear, fixed 2'),
    'cloud': GUARD['cloud'],
    'part': GUARD['part'],
    'smooth': (3 | 1 << 4, 3, 'cloud, Scroll "smooth only"'),
    'light': (3 | 2 << 4, 3, 'cloud, Scroll "smooth, light"'),
    'new': (0, 0, 'auto, a new draw (rt_seed)'),
}


def surf_image_bytes():
    """MOD_SURF's heap block: its image up to surf_cold, the setup code left in the zone
    (data/surface_layout.json 'heap', tools/module.py; surface_door.inc)."""
    import json
    return json.loads((HERE / 'data/surface_layout.json').read_text())['heap']


def part_bytes():
    """({effect id: its own part's RAM bytes}, the ids that also need the sprite part, its bytes)
    (studio/fxpick.parts: the last build's banks); a baked effect has none."""
    import fxpick
    p = fxpick.parts()
    return p['own'], p['spr'], p['spr_ram']


def heap_blocks(host, where=False):
    """[(size, locked)] of every AMS heap block (ti-mem heap over ti3ds-pc's API); where: (size,
    address of its data) instead (a malloc'd block starts 2 bytes in: its handle)."""
    env = dict(os.environ, TI_TARGET='3ds', TI3DS_HOST=host, PATH='%s:%s' % (ROOT / 'tools/bin', os.environ['PATH']))
    out = subprocess.run(['ti-mem', 'heap'], capture_output=True, text=True, env=env, check=True).stdout
    rows = re.finditer(r'^\s*\d+\s+([0-9A-F]{6})\s+(\d+)\s*(L?)', out, re.M)
    return [(int(m[2]), int(m[1], 16) + 2) if where else (int(m[2]), m[3] == 'L') for m in rows]


def layer_state(emu, image):
    """What MOD_SURF's base holds, read in RAM (data/surface_layout.json, tools/module.py): the
    effects it kept (catalogue numbers), linked, the parts it wanted and those copied in."""
    import surface_fx
    lay = json.loads((HERE / 'data/surface_layout.json').read_text())
    at = [a for s, a in heap_blocks(emu.host, True) if image <= s <= image + 4]
    if not at:
        return None
    rd = lambda a, n: emu.mem(a, n)
    surf = struct.unpack('>I', rd(at[0] + lay['surf'], 4))[0]
    box = struct.unpack('>%dI' % (2 * lay['slots']), rd(at[0] + lay['surf_box'], 8 * lay['slots']))
    starts = {a for _, a in heap_blocks(emu.host, True)}
    lent = sum(1 for x in box[:lay['slots']] if x and x not in starts)   # a part in the pose cache's tail
    # the free block the draw's RAM rule saw (surface.inc surf_job.avail, HeapMax once the base is in)
    avail = struct.unpack('>H', rd(at[0] + lay['surf_job'] + lay['job_avail'], 2))[0] if 'job_avail' in lay else None
    if not surf:
        return dict(kept=[], linked=0, nwant=0, blocks=0, entries=0, lent=lent, avail=avail)
    s = rd(surf, lay['want'] + lay['slots'])
    cat = surface_fx.catalogue()
    return dict(kept=[cat[i] for i in s[lay['fx']:lay['fx'] + s[lay['n']]]], linked=s[lay['linked']],
                nwant=s[lay['nwant']], blocks=sum(1 for x in box[:lay['slots']] if x),
                entries=sum(1 for x in box[lay['slots']:] if x), lent=lent, avail=avail)


def expected(m, opt, design, force=None, ram=None, zbits=(True, True, True)):
    """What the battle-start draw keeps (studio/fxpick.py = surface_pick.inc, fxpick-test):
    (weather, [effects], rain.inc on), or None for a new draw (rt_seed is the calculator's).
    ram: the draw's RAM rule (fxpick.ram_model on the battle's hole, fx_worst.avail)."""
    if force:
        return None, [force], False
    if design == 0:
        return None
    import fxpick as P
    import mapstudio as ms
    cat = P.catalogue()
    orig = {'rain': 2, 'storm': 3}.get(ms.decision(m, 'weather') or 'none', 0)
    if design == 1:                      # the map's own Studio set
        own = (ms.decision(m, 'fx_water') or []) + (ms.decision(m, 'fx_weather') or [])
        w = (opt & 15) - 1 if opt & 15 else None
        rain = orig >= 2 and not opt & 15 or w in (P.RAIN, P.STORM)
        return (P.fx.WEATHERS[w] if w is not None else None), [str(i) for i in own], rain
    w, picks, rain, _ = P.pick(P.pool(m), P.table(), set(P.forbidden()), opt & 15, opt >> 4 & 3, P.seed_of(design, m),
                               orig, {cat.index(i) for i in P.OWN_RAIN}, None, opt >> 6, P.night_map(m),
                               None, ram, zbits, cores=P.fx.cores(m))
    return (None if w is None else P.fx.WEATHERS[w]), [cat[e['fx']] for e in picks], rain


def scenario(state, opt, design, seconds, image, out, force=None):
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
        if force:                        # the DEBUG page's forcing (catalogue number + 1)
            import surface_fx
            emu.post('/mem?addr=%d' % emu.addr('dbg_surf'), bytes([surface_fx.catalogue().index(force) + 1]))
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
        blocks = heap_blocks(emu.host)
        out['surf_block_end'] = any(image <= s <= image + 4 for s, _ in blocks)
        out['blocks'] = [s for s, _ in blocks]
        out['layer'] = layer_state(emu, image)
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
    ap.add_argument('--each', action='store_true', help='every catalogue effect forced alone (DEBUG), '
                    'a table in KEEP/each.md: does its part come in at the limits, at what pace')
    ap.add_argument('--jobs', type=int, default=8, help='emulators at once')
    ap.add_argument('--units', type=int, default=UNITS, help='units in the battle (default the whole table)')
    ap.add_argument('--state', type=Path, help='a battle state of the shipped packages instead of the trial '
                    '(ram-check\'s x/ram-check/ram-KEY-1.t3s: Gariland, --map 22, --units 11)')
    ap.add_argument('--keep', type=Path, default=HERE / 'x/fx-limits')
    a = ap.parse_args()
    import trial
    import ti3ds_fft as t3
    import ti3ds_ram
    out = a.keep
    (out / 'data').mkdir(parents=True, exist_ok=True)
    for f in (out / 'data').iterdir():
        f.unlink()
    if a.state:                          # a shipped battle: its own descriptor, units and heap
        fails, state, heap = [], str(a.state), dict(free=0, max_block=0)
    else:
        made = trial.route(a.map, out / 'data', 'check', record=False, units=a.units)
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
    parts, spr_fx, spr_ram = part_bytes()
    if a.each:
        import surface_fx
        plan = {i: (0, 1, 'DEBUG forced %s' % i, i) for i in surface_fx.catalogue()}
    else:
        plan = BENCH if a.bench else GUARD
    res = {n: {} for n in plan}
    gate = threading.Semaphore(a.jobs)

    def run(n):
        with gate:
            scenario(state, plan[n][0], plan[n][1], a.seconds, image, res[n], (plan[n] + (None,))[3])
    th = [threading.Thread(target=run, args=(n,)) for n in res]
    for t in th:
        t.start()
    for t in th:
        t.join()
    rows = []
    import fx_worst
    b = None if a.state else fx_worst.battle(out / 'data' / ('ff%sd.bin' % trial.PREFIX))
    for n, r in res.items():
        opt, design, what, force = (plan[n] + (None,))[:4]
        ram, zb = None, (True, True, True)
        if b is not None and (r.get('layer') or {}).get('avail'):   # the draw keeps to what fits
            import fxpick as P                                       # the RAM it read
            ram = P.ram_model(a.map, r['layer']['avail'], nw=b['nw'])
            zb = (True, bool(b['block'][2] | b['block'][3]), bool(b['block'][4] | b['block'][5]))
        want = expected(a.map, opt, design, force, ram, zb)
        r['expected'] = want
        if 'error' in r:
            fails.append('%s: %s' % (n, r['error']))
            continue
        h, ld = r['heap'], r['load']
        layer = r['surf_block'] and r['surf_block_end']
        drawn = '?' if want is None else ('+'.join(want[1]) or '-') + (' +rain' if want[2] else '')
        if r.get('layer') is not None:
            drawn += ' kept %s (%d parts)' % ('+'.join(r['layer']['kept']) or '-', r['layer']['blocks'])
        print('%-6s map %d  %2d units  free at end %5d / %5d  min block %5d  MOD_SURF %-3s  %.1f fps  %4d dropped  %4dk max  set %s'
              % (n, a.map, r['units'], h['free'], h['max_block'], h['min_max_block'],
                 'in' if layer else 'out', ld['fps'], ld['dropped'], ld['busy_max'] // 1000, drawn))
        rows.append((n, what, drawn, layer, r['units'], ld['fps'], ld['dropped'], ld['busy_max'] // 1000,
                     h['free'], h['max_block'], h['min_max_block']))
        if r['units'] != a.units:
            fails.append('%s: %d units in State, %d expected' % (n, r['units'], a.units))
        # A set of baked effects alone draws nothing: the base gives it all back (surf_link,
        # 2026-12-13). So the image stands only for a set with code, and a draw whose effects
        # with code all stay out for want of RAM leaves none (at 13 units on Finath the storm
        # and cloud draws keep no part: a finding, printed above); a forced effect must come in.
        drawn_code = any(e in parts for e in want[1]) if want is not None else None
        if want is not None and (layer and not drawn_code or not layer and drawn_code and force):
            fails.append('%s: MOD_SURF\'s image (%d bytes) %s the heap, the draw keeps %s%s' % (
                n, image, 'in' if layer else 'not in', drawn,
                '' if layer else ': the layer refused for want of RAM?'))
        # the base kept the draw, or its first effects when the RAM is short (surf_begin drops
        # the last), linked them, and every kept effect's part was copied in (surface_door.inc)
        ls = r.get('layer')
        if want is not None and layer and ls is not None:
            kept = ls['kept']
            if kept != want[1][:len(kept)]:
                fails.append('%s: the base kept %s, the draw is %s' % (n, '+'.join(kept) or '-', drawn))
            if kept and not ls['linked']:
                fails.append('%s: the base never linked its parts' % n)
            if ls['blocks'] != ls['entries'] or ls['blocks'] > ls['nwant'] or (ls['blocks'] and not kept):
                fails.append('%s: %d parts wanted, %d held, %d entries, kept %s' % (n, ls['nwant'], ls['blocks'], ls['entries'], kept))
            if ls.get('lent', 0) > 1:
                fails.append('%s: %d parts in the pose cache, one at most' % (n, ls['lent']))
            for e in kept:
                if e in parts and not any(parts[e] <= s <= parts[e] + 4 for s in r['blocks']) and not ls.get('lent'):
                    fails.append('%s: effect %s kept, its part (%d bytes) not in the heap' % (n, e, parts[e]))
            if any(e in spr_fx for e in kept) and not ls.get('lent') \
                    and not any(spr_ram <= s <= spr_ram + 4 for s in r['blocks']):
                fails.append('%s: the sprite part (%d bytes) not in the heap for %s' % (n, spr_ram, '+'.join(kept)))
        if want is None and not (r['surf_block'] == r['surf_block_end']):
            fails.append('%s: MOD_SURF\'s image came or went during the battle' % n)
        if h['min_max_block'] < FLOOR:
            fails.append('%s: largest free block %d bytes in play, under %d' % (n, h['min_max_block'], FLOOR))
        if ld['fps'] < MIN_FPS:
            fails.append('%s: %.1f fps, under %.0f' % (n, ld['fps'], MIN_FPS))
        if r['stalled_turns']:
            fails.append('%s: %d stalled turn(s)' % (n, r['stalled_turns']))
        fails += ['%s: %s' % (n, e) for e in r['events']]
    (out / 'result.json').write_text(json.dumps(dict(map=a.map, units=a.units, start=heap, image=image, scenarios=res), indent=1) + '\n')
    if a.each:
        md = ['# Every surface effect forced alone: map %03d, %d units, %d s of AI each (ti3ds-pc, datasheet cycles)' % (a.map, a.units, a.seconds),
              '', 'Battle start: %d bytes free, largest block %d. MOD_SURF base %d bytes. "kept": the effect '
              'and its part came in (out: no RAM for its masks or part, the layer refused).' % (heap['free'], heap['max_block'], image), '',
              '| effect | part RAM | kept | parts | fps | dropped | longest frame (k cycles) | free at end | min block |',
              '|---|---|---|---|---|---|---|---|---|']
        for n, r in res.items():
            if 'error' in r:
                md.append('| %s | | error: %s | | | | | | |' % (n, r['error']))
                continue
            ls = r.get('layer') or {}
            md.append('| %s | %s | %s | %s | %.1f | %d | %d | %d | %d |' % (
                n, parts.get(n, 'baked'), 'yes' if n in ls.get('kept', []) else 'out', ls.get('blocks', 0),
                r['load']['fps'], r['load']['dropped'], r['load']['busy_max'] // 1000, r['heap']['free'], r['heap']['min_max_block']))
        (out / 'each.md').write_text('\n'.join(md) + '\n')
        print('each: %s' % (out / 'each.md'))
        fails = [f for f in fails if 'MOD_SURF' not in f and 'kept' not in f and 'fps' not in f]   # a refusal, a pace: findings here
    if a.bench:
        md = ['# Battle at the limits: map %03d, %d units, %d s of AI each (ti3ds-pc, datasheet cycles)' % (a.map, a.units, a.seconds),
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
    print('fx-limits: map %d, %d units, %s' % (a.map, a.units, 'every rule holds' if not fails else '%d failure(s)' % len(fails)))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
