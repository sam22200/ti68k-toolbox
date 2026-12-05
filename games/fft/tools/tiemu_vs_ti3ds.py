#!/usr/bin/env python3
"""The same action played on TiEmu and on ti3ds-pc from the same test state, compared:
the battle as the game sees it (fftmem's decoded State), the State's raw bytes field by field,
and the screen once the action has settled. If they never differ, TiEmu can go.

    tiemu_vs_ti3ds.py [--states DIR] [--only NAME ...] [--out DIR] [--tiemu-cycles]

Scenarios start from the test states `make test-states` writes (x/ti3ds-check/states/*.t3s,
and TiEmu's test-NAME made from the same files): ti3ds-pc plays the keys frame-exact, TiEmu
gets them through ti-key on a private Xvfb (:99; the person's display and TiEmu session are
not used -- but a TiEmu already running is stopped). Each side runs until the scenario's
settle condition holds in RAM, then both are read.

TiEmu runs in real time, so the frame a key lands on differs: what must match is what the
game decided (positions, HP, CT, turn order, mode, cursor, camera), not the frame counters.
ti3ds-pc uses datasheet cycles by default (the real calculator), TiEmu its own: frames may be
dropped differently, the outcome must not change. --tiemu-cycles runs ti3ds-pc with TiEmu's.
Prints one verdict line per scenario and writes OUT/report.json plus side-by-side screens.
"""
import argparse
import json
import os
import struct
import subprocess
import sys
import time
from pathlib import Path

from PIL import Image

import ti3ds_fft as t3

os.environ.pop('TI_TARGET', None)          # ti-mem below reads TiEmu's own RAM
HERE = Path(__file__).resolve().parent
MAIN = t3.MAIN
DISPLAY = '127.0.0.1:99'                   # Xvfb -listen tcp: the container sees it over TCP
GREY = (217, 162, 107, 53)                 # TiEmu's four LCD levels (ti89t skin, gray)


def mode_is(*names):
    return lambda d: d['mode'] in names


# name: (test state, keys, settle condition on the decoded State, what it checks)
SCENARIOS = {
    'walk': ('ramza-move', None, lambda d: d['moved'] and d['mode'] == 'MENU',
             'Ramza walks to the farthest tile the Move offers'),
    'status': ('ramza-menu', 'DOWN DOWN DOWN ENTER', mode_is('STATUS'),
               "Ramza's Status sheet opens"),
    'turn': ('ramza-move', 'F5 UP', mode_is('TARGET'),
             'the reach turns with the camera (F5) then the cursor moves'),
    'ai-round': ('ramza-menu', 'DOWN DOWN ENTER ENTER', None,
                 "Ramza waits, every other unit plays its turn (AI), back to Ramza"),
}


class Tiemu:
    """The Docker TiEmu on Xvfb :99, driven by ti-key, read by ti-mem."""

    def __init__(self):
        self.env = dict(os.environ, DISPLAY=DISPLAY, TI_CALC='89t')
        xa = Path(os.environ.get('TMPDIR', '/tmp')) / 'tiemu-xvfb.xauth'
        xa.touch()
        self.env['XAUTHORITY'] = str(xa)
        self.tm = t3._fftmem().timem()
        self.battle = t3._fftmem().Battle()
        if subprocess.run(['xdpyinfo'], env=self.env, capture_output=True).returncode:
            sys.exit(f'tiemu_vs_ti3ds: no X server on {DISPLAY} (Xvfb :99 -listen tcp -ac)')

    def start(self, name):
        tool = MAIN / 'tools/bin/ti-emu'
        subprocess.run([str(tool), 'stop'], env=self.env, capture_output=True)
        time.sleep(1)
        r = subprocess.run([str(tool), 'start'], env=dict(self.env, TI_STATE=f'test-{name}'),
                           capture_output=True, text=True)
        if r.returncode:
            sys.exit(f'tiemu: {r.stderr.strip() or r.stdout.strip()}')
        self.mem = None

    def stop(self):
        subprocess.run([str(MAIN / 'tools/bin/ti-emu'), 'stop'], env=self.env, capture_output=True)

    def ram(self):
        if self.mem is None:
            self.mem, self.base = self.tm.locate(self.tm.tiemu_pid())
        self.mem.seek(self.base)
        return self.mem.read(self.tm.RAM)

    def keys(self, keys):
        subprocess.run([str(MAIN / 'tools/bin/ti-key'), '--hold', '0.12', '--gap', '0.5', *keys.split()],
                       env=self.env, check=True)

    def lcd(self):
        win = subprocess.run(['xdotool', 'search', '--name', r'^TiEmu \('], env=self.env,
                             capture_output=True, text=True).stdout.split()[0]
        png = subprocess.run(['import', '-window', win, 'png:-'], env=self.env, capture_output=True).stdout
        tmp = Path(os.environ.get('TMPDIR', '/tmp')) / 'tiemu-win.png'
        tmp.write_bytes(png)
        img = Image.open(tmp).convert('L')
        return img.crop((31, 47, 31 + 160, 47 + 100))       # TiEmu draws the LCD 1:1 there


def levels(img):
    """a 160x100 picture as LCD levels 0 (white) .. 3 (black)"""
    g = img.convert('L').tobytes()
    lo, hi = min(g), max(g)
    span = max(hi - lo, 1)
    return [min(3, max(0, round((hi - v) * 3 / span))) for v in g]


def field_map(L):
    """[(offset, name)] of the State and its units, sorted, for naming a raw byte"""
    out = [(v, k[7:]) for k, v in L.items() if k.startswith('State__')]
    unit = sorted((v, k[6:]) for k, v in L.items() if k.startswith('Unit__'))
    for i in range(L['UNITS']):
        for v, k in unit:
            out.append((L['State__unit'] + i * L['Unit'] + v, f'unit[{i}].{k}'))
    return sorted(out)


def name_of(fields, off):
    best = '?'
    for v, k in fields:
        if v > off:
            break
        best = k if v == off else f'{k}+{off - v}'
    return best


def flat(d, prefix=''):
    if isinstance(d, dict):
        out = {}
        for k, v in d.items():
            out.update(flat(v, f'{prefix}{k}.'))
        return out
    if isinstance(d, (list, tuple)) and d and isinstance(d[0], dict):
        out = {}
        for i, v in enumerate(d):
            out.update(flat(v, f'{prefix}{i}.'))
        return out
    return {prefix[:-1]: list(d) if isinstance(d, tuple) else d}


def still_view(d):
    """what moves while the game settles: the camera, the cursor, the mode and the page"""
    return (d['cam'], d['cursor'], d['mode'], d['config'], d['rot'])


def ai_round_done(seen):
    """back to Ramza's menu after someone else acted"""
    def cond(d):
        if d['act'] != 0:
            seen['other'] = True
        return seen.get('other') and d['act'] == 0 and d['mode'] == 'MENU'
    return cond


def press(emu, keys):
    """Each key held 7 frames (0.12 s) then 0.5 s, as ti-key: a 3-frame tap can fall
    between two game updates when a frame is slow, and is lost."""
    for k in keys.split():
        emu.post('/script', f'0 {k}\n7\n'.encode())
        emu.post('/wait'); emu.frames(30)


def walk_keys(state, tiemu_cycles):
    """The longest walk Move offers, found with the keys pressed exactly as the replay
    presses them. `t3.longest_walk` taps them instead, and a tap it loses changes the
    tile: its 'LEFT LEFT UP UP' walked from (8,9), while the replay of those keys
    reached (8,10), outside the reach, and ENTER was refused (2026-12-04)."""
    emu = t3.Emu.start(state)
    try:
        emu.datasheet(not tiemu_cycles)
        emu.find_state(); emu.watch_fft()
        emu.post('/state/save?name=target')
        walk, best = t3.mode('WALK'), None
        for cand in t3.WALK_CANDIDATES:
            emu.post('/state/load?name=target'); emu.frames(32)
            press(emu, cand + ' ENTER')
            if emu.read('mode') != walk and not emu.until('mode', 'eq', walk, max=60).get('met'):
                continue
            n = emu.until('mode', 'ne', walk, max=2000)['frames']
            if not best or n > best[0]:
                best = (n, cand)
        return (best[1] + ' ENTER') if best else None
    finally:
        emu.stop()


def run_ti3ds(state, keys, cond, tiemu_cycles):
    emu = t3.Emu.start(state)
    try:
        emu.datasheet(not tiemu_cycles)
        emu.find_state(); emu.watch_fft()
        emu.frames(32)                                    # TiEmu gets its keys ~1 s after the load
        press(emu, keys)
        for _ in range(4000):                             # 4000 x 6 frames: 400 s of game at most
            d = emu.snapshot()
            if cond(d):
                break
            emu.frames(6)
        else:
            return None, None, None
        last, still = None, 0                             # then the game at rest for 1 s (camera
        while still < 4:                                  # glide, menu drawn after it)
            emu.frames(15)
            d = still_view(emu.snapshot())
            still = still + 1 if d == last else 0
            last = d
        ram = emu.mem(0, 0x40000)
        png = emu.get_raw('/screen.png?scale=1')
        tmp = Path(emu.root) / 'lcd.png'; tmp.write_bytes(png)
        return ram, emu.state, Image.open(tmp).convert('L')
    finally:
        emu.stop()


def run_tiemu(tiemu, name, keys, cond, timeout):
    tiemu.start(name)
    time.sleep(1)
    tiemu.keys(keys)
    t0 = time.time()
    while time.time() - t0 < timeout:
        ram = tiemu.ram()
        at = tiemu.battle.find(ram)
        if at is not None and cond(tiemu.battle.decode(ram, at)):
            break
        time.sleep(0.2)
    else:
        return None, None, None
    last, still = None, 0
    while still < 4:                                       # at rest for 1 s, as on ti3ds-pc
        time.sleep(0.25)
        ram = tiemu.ram()
        d = still_view(tiemu.battle.decode(ram, tiemu.battle.find(ram)))
        still = still + 1 if d == last else 0
        last = d
    ram = tiemu.ram()
    return ram, tiemu.battle.find(ram), tiemu.lcd()


def compare(name, spec, a, out_dir, tiemu, timeout):
    state_name, keys, cond, what = spec
    t3s = a.states / f'{state_name}.t3s'
    if not t3s.exists():
        return {'name': name, 'verdict': 'SKIP', 'why': f'no {t3s} (make test-states)'}
    if keys is None:
        keys = walk_keys(t3s, a.tiemu_cycles)
    seen_a, seen_b = {}, {}
    ca = cond or ai_round_done(seen_a)
    cb = cond or ai_round_done(seen_b)
    r1, s1, img1 = run_ti3ds(t3s, keys, ca, a.tiemu_cycles)
    r2, s2, img2 = run_tiemu(tiemu, state_name, keys, cb, timeout)
    res = {'name': name, 'state': state_name, 'keys': keys, 'what': what}
    if r1 is None or r2 is None:
        res.update(verdict='FAIL', why=f"never settled on {'ti3ds-pc' if r1 is None else 'TiEmu'}")
        return res
    bat = tiemu.battle
    d1, d2 = flat(bat.decode(r1, s1)), flat(bat.decode(r2, s2))
    game = {k: [d1.get(k), d2.get(k)] for k in sorted(set(d1) | set(d2)) if d1.get(k) != d2.get(k)}
    fields = field_map(bat.lay)
    n = bat.lay['State']
    raw = {}
    for i in range(n):
        if r1[s1 + i] != r2[s2 + i]:
            raw.setdefault(name_of(fields, i).split('+')[0], 0)
            raw[name_of(fields, i).split('+')[0]] += 1
    l1, l2 = levels(img1), levels(img2)
    px = sum(x != y for x, y in zip(l1, l2))
    side = Image.new('L', (160 * 2 + 4, 100), 128)           # both as the four LCD levels
    for x0, lv in ((0, l1), (164, l2)):
        im = Image.new('L', (160, 100)); im.putdata([(255, 170, 85, 0)[v] for v in lv])
        side.paste(im, (x0, 0))
    side = side.resize((side.width * 3, side.height * 3), Image.NEAREST)
    side.save(out_dir / f'{name}.png')
    ram_diff = sum(x != y for x, y in zip(r1, r2))
    res.update(game=game, raw_fields=raw, screen_pixels=px, ram_bytes=ram_diff, png=str(out_dir / f'{name}.png'),
               verdict='SAME' if not game else 'DIFF')
    return res


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--states', type=Path, default=HERE.parent / 'campaign/x/ti3ds-check/states')
    ap.add_argument('--only', nargs='*')
    ap.add_argument('--out', type=Path, default=HERE.parent / 'campaign/x/tiemu-vs-ti3ds')
    ap.add_argument('--tiemu-cycles', action='store_true')
    ap.add_argument('--timeout', type=float, default=240)
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=True)
    tiemu = Tiemu()
    results = []
    try:
        for name, spec in SCENARIOS.items():
            if a.only and name not in a.only:
                continue
            r = compare(name, spec, a, a.out, tiemu, a.timeout)
            results.append(r)
            print(f"{r['verdict']:<4} {name:<9} {r.get('what', r.get('why', ''))}"
                  + (f" | game differs: {list(r['game'])[:6]}" if r.get('game') else '')
                  + (f" | screen {r['screen_pixels']} px, State bytes {sum(r['raw_fields'].values())}, RAM {r['ram_bytes']} B"
                     if 'screen_pixels' in r else ''), flush=True)
    finally:
        tiemu.stop()
    (a.out / 'report.json').write_text(json.dumps(results, indent=1, ensure_ascii=False, default=str) + '\n')
    return 1 if any(r['verdict'] in ('DIFF', 'FAIL') for r in results) else 0


if __name__ == '__main__':
    sys.exit(main())
