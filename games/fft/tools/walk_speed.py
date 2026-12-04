#!/usr/bin/env python3
"""How long Ramza's walk takes, on ti3ds-pc AND in TiEmu, for one or several builds, with a
side-by-side GIF at real speed.

    walk_speed.py OUT.gif STATE=LABEL [STATE=LABEL ...] [--keys "UP UP"]

Each STATE is a battle state at Orbonne's start (real-check keeps one per build; ti-card keeps
one per card). On each build: Ramza's Move, the longest walk every build can take (the same
tile), timed from the frame the game enters WALK to the frame it leaves it:
- ti3ds-pc, datasheet cycles (the real calculator's speed): emulated frames / 60, a picture
  every 2 emulated frames;
- TiEmu (Docker, Xvfb :99, TiEmu's own cycle counts, real time): the Move state of the same
  build is opened in it (ti-push), the keys go through ti-key, the mode byte is read from its
  RAM every few milliseconds with the wall clock, and ffmpeg grabs its LCD at 30 fps (x11grab
  stamps the first frame with the wall clock, so the walk is placed in the film exactly).
The GIF: one row per build, ti3ds-pc left and TiEmu right, every pane starting 0.3 s before
its walk. Prints one JSON line with each build's two durations.
"""
import argparse
import json
import os
import re
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from PIL import Image, ImageDraw

import ti3ds_fft as t3
import ti3ds_film as film
from tiemu_vs_ti3ds import Tiemu, MAIN, DISPLAY

FPS = 30
PRE = 10                                   # frames shown before the walk starts
SCALE = 2


def hold_keys_ti3ds(emu, keys):
    for k in keys.split():                 # as ti-key: held 0.12 s, then 0.5 s
        emu.post('/script', f'0 {k}\n7\n'.encode()); emu.post('/wait'); emu.frames(30)


def ti3ds_walk(state, keys, frames_dir, target_out):
    """(walk seconds, [png], index of the walk's first picture); saves the Move state."""
    emu = t3.Emu.start(state)
    try:
        film.to_move(emu, state)                             # datasheet on, Move open, saved
        emu.frames(32)
        emu.save(target_out)
        hold_keys_ti3ds(emu, keys)
        walk = t3.mode('WALK')
        shots, start, end = [], None, None
        emu.post('/script', b'0 ENTER\n7\n')
        for i in range(600):
            emu.frames(2)
            p = frames_dir / f'{i:04d}.png'
            p.write_bytes(emu.get_raw('/screen.png?scale=1'))
            shots.append(p)
            m = emu.read('mode')
            if m == walk and start is None:
                start = i
            if start is not None and m != walk and end is None:
                end = i
            if end is not None and i >= end + 20:
                break
        if start is None or end is None:
            sys.exit(f'{state}: no walk on ti3ds-pc')
        return (end - start) * 2 / 60, shots, start
    finally:
        emu.stop()


def tiemu_walk(tiemu, label, target, keys, frames_dir):
    name = 'walk-' + re.sub(r'[^a-z0-9]+', '-', label.lower()).strip('-')
    subprocess.run([sys.executable, str(t3.ROOT / 'tools/bin/ti-push'), name, '--make', str(target),
                    '--desc', f'walk test, {label}'], check=True, capture_output=True)
    tiemu.start(name)
    time.sleep(1)
    ram = tiemu.ram()
    st = tiemu.battle.find(ram)
    mode_at = tiemu.base + st + tiemu.battle.lay['State__mode']
    win = subprocess.run(['xdotool', 'search', '--name', r'^TiEmu \('], env=tiemu.env,
                         capture_output=True, text=True).stdout.split()[0]
    geo = dict(l.split('=') for l in subprocess.run(['xdotool', 'getwindowgeometry', '--shell', win], env=tiemu.env,
                                                    capture_output=True, text=True).stdout.split())
    x, y = int(geo['X']) + 31, int(geo['Y']) + 47           # the LCD, 1:1 (ti89-emulator)
    rec = subprocess.Popen(['ffmpeg', '-y', '-f', 'x11grab', '-framerate', str(FPS), '-video_size', '160x100',
                            '-i', f'{DISPLAY}.0+{x},{y}', '-t', '20', str(frames_dir / '%04d.png')],
                           stdin=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=tiemu.env)
    time.sleep(1.0)
    tiemu.keys(keys)
    walk = t3.mode('WALK')
    key = subprocess.Popen([str(MAIN / 'tools/bin/ti-key'), '--hold', '0.12', 'ENTER'], env=tiemu.env)
    start = end = None
    t_limit = time.time() + 15
    while time.time() < t_limit:
        tiemu.mem.seek(mode_at)
        m = tiemu.mem.read(1)[0]
        now = time.time()
        if m == walk and start is None:
            start = now
        if start is not None and m != walk:
            end = now
            break
        time.sleep(0.003)
    key.wait()
    time.sleep(0.8)
    rec.send_signal(signal.SIGINT)
    err = rec.communicate()[1]
    if start is None or end is None:
        sys.exit(f'{label}: no walk in TiEmu')
    t0 = float(re.search(r'start: (\d+\.\d+)', err).group(1))  # x11grab: wall clock of frame 0
    shots = sorted(frames_dir.glob('*.png'))
    return end - start, shots, round((start - t0) * FPS)


def label(img, text):
    d = ImageDraw.Draw(img)
    d.rectangle((0, 0, img.width, 13), fill=(40, 40, 40))
    d.text((4, 0), text, fill=(255, 255, 255), font=film.FONT)
    return img


def lcd_levels(path):
    """any LCD picture (ti3ds-pc greys, TiEmu's tinted ones) as the four plain greys"""
    g = Image.open(path).convert('L')
    lo, hi = g.getextrema()
    span = max(hi - lo, 1)
    return g.point(lambda v: (255, 170, 85, 0)[min(3, max(0, round((hi - v) * 3 / span)))])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('out', type=Path)
    ap.add_argument('states', nargs='+')
    ap.add_argument('--keys', default='')
    a = ap.parse_args()
    specs = [s.partition('=')[::2] for s in a.states]
    keys = a.keys
    if not keys:
        sets = [film.reachable(st) for st, _ in specs]
        common = [k for k in t3.WALK_CANDIDATES if all(k in s for s in sets)]
        if not common:
            sys.exit('no tile reachable in every build')
        keys = max(common, key=lambda k: sets[0][k])
    tmp = Path(tempfile.mkdtemp(prefix='walk-speed-'))
    tiemu = Tiemu()
    rows, info = [], []
    try:
        for i, (state, name) in enumerate(specs):
            name = name or Path(state).stem
            d1, d2 = tmp / f'{i}-ti3ds', tmp / f'{i}-tiemu'
            d1.mkdir(); d2.mkdir()
            target = tmp / f'{i}-move.t3s'
            s1, shots1, k1 = ti3ds_walk(state, keys, d1, target)
            s2, shots2, k2 = tiemu_walk(tiemu, name, target, keys, d2)
            rows.append(((name, 'ti3ds-pc', s1, shots1, k1), (name, 'TiEmu', s2, shots2, k2)))
            info.append({'label': name, 'ti3ds_pc_s': round(s1, 3), 'tiemu_s': round(s2, 3)})
            print(f'{name}: ti3ds-pc {s1:.2f} s, TiEmu {s2:.2f} s', file=sys.stderr, flush=True)
    finally:
        tiemu.stop()
    w, h = 160 * SCALE, 100 * SCALE + 14
    longest = max(len(p[3]) - p[4] for r in rows for p in r) + PRE
    out_dir = tmp / 'out'; out_dir.mkdir()
    for k in range(longest):
        canvas = Image.new('RGB', (2 * w + 4, len(rows) * (h + 4) - 4), (40, 40, 40))
        for r, row in enumerate(rows):
            for c, (name, emu, secs, shots, start) in enumerate(row):
                j = min(max(start - PRE + k, 0), len(shots) - 1)
                pane = Image.new('RGB', (w, h), (40, 40, 40))
                pane.paste(lcd_levels(shots[j]).convert('RGB').resize((160 * SCALE, 100 * SCALE), Image.NEAREST), (0, 14))
                label(pane, f'{name} · {emu} · marche {secs:.2f} s')
                canvas.paste(pane, (c * (w + 4), r * (h + 4)))
        canvas.save(out_dir / f'{k:04d}.png')
    pal = tmp / 'pal.png'
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-framerate', str(FPS), '-i', str(out_dir / '%04d.png'),
                    '-vf', 'palettegen=max_colors=16', str(pal)], check=True)
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-framerate', str(FPS), '-i', str(out_dir / '%04d.png'),
                    '-i', str(pal), '-lavfi', 'paletteuse=dither=none', '-loop', '0', str(a.out)], check=True)
    print(json.dumps({'gif': str(a.out), 'keys': keys, 'walks': info}, ensure_ascii=False))
    return 0


if __name__ == '__main__':
    sys.exit(main())
