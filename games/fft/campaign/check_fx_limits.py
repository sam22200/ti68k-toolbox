#!/usr/bin/env python3
"""The surface effects at the limits, on the real AMS (user 2026-12-13: "il faut tester aux
limites tout ça"): the catalogue's heaviest map with water, Finath River (088: view 1 at
18,352 of 18,520 depth bytes, 52 water tiles, the scenario's storm), ripped as a Studio trial
route (studio/trial.py: its own SURF_FX block, Gariland's units six against six, no record
written) and played on ti3ds-pc against the shipped core, in two servers at once:

  storm    as the scenario has it: rain.inc's drops and the draw's storm candidates
  cloud    the Settings' Weather forced to cloud and a fixed Design: the heaviest set the
           core's MOD_SURF carries (cloud shadows, 57k a frame here, with a water bottom)

Each: the battle starts, MOD_SURF's image is in the heap (the layer installed, not refused
for want of RAM), SECONDS of AI on both sides with no stalled turn and no AMS error, the
largest free block never under FLOOR, the pace no slower than MIN_FPS. ~1 min after packages.

    check_fx_limits.py [--map N] [--seconds S] [--keep DIR]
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
CLOUD = 3                    # fx_opt: Weather = 1 + WEATHERS.index('cloud')
DESIGN = 2                   # st.scenery bits 5-7: "fixed 1"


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


def scenario(state, name, seconds, image, out):
    import ti3ds_fft as t3
    emu = t3.Emu.start(state)
    try:
        emu.datasheet(True)
        if emu.find_state() is None:
            out['error'] = 'no battle State'
            return
        if name == 'cloud':                  # the Settings' rows, by RAM (config.inc writes the same)
            emu.post('/mem?addr=%d' % emu.addr('fx_opt'), bytes([CLOUD]))
            sc = emu.read('scenery')
            emu.post('/mem?addr=%d' % emu.addr('scenery'), bytes([(sc & 0x1F) | DESIGN << 5]))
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
    ap.add_argument('--keep', type=Path, default=HERE / 'x/fx-limits')
    a = ap.parse_args()
    import trial
    import ti3ds_fft as t3
    import ti3ds_ram
    out = a.keep
    (out / 'data').mkdir(parents=True, exist_ok=True)
    for f in (out / 'data').iterdir():
        f.unlink()
    made = trial.route(a.map, out / 'data', 'check', record=False)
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
    res = {n: {} for n in ('storm', 'cloud')}
    th = [threading.Thread(target=scenario, args=(state, n, a.seconds, image, res[n])) for n in res]
    for t in th:
        t.start()
    for t in th:
        t.join()
    for n, r in res.items():
        if 'error' in r:
            fails.append('%s: %s' % (n, r['error']))
            continue
        h, ld = r['heap'], r['load']
        print('%-5s map %d  start %5d free  play min %5d / %5d  MOD_SURF %d B %s  %.1f fps  busy max %d  options %d/%d'
              % (n, a.map, heap['free'], h['min_free'], h['min_max_block'], image,
                 'installed' if r['surf_block'] and r['surf_block_end'] else 'MISSING', ld['fps'], ld['busy_max'],
                 r['fx_opt'], r['design']))
        if not (r['surf_block'] and r['surf_block_end']):
            fails.append('%s: MOD_SURF\'s image (%d bytes) not in the heap: the layer refused for want of RAM?' % (n, image))
        if h['min_max_block'] < FLOOR:
            fails.append('%s: largest free block %d bytes in play, under %d' % (n, h['min_max_block'], FLOOR))
        if ld['fps'] < MIN_FPS:
            fails.append('%s: %.1f fps, under %.0f' % (n, ld['fps'], MIN_FPS))
        if r['stalled_turns']:
            fails.append('%s: %d stalled turn(s)' % (n, r['stalled_turns']))
        fails += ['%s: %s' % (n, e) for e in r['events']]
    (out / 'result.json').write_text(json.dumps(dict(map=a.map, start=heap, image=image, scenarios=res), indent=1) + '\n')
    for f in fails:
        print('FAIL', f)
    print('fx-limits: map %d, %s' % (a.map, 'every rule holds' if not fails else '%d failure(s)' % len(fails)))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
