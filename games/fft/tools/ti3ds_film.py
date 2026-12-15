#!/usr/bin/env python3
"""The same Orbonne moment filmed on one or several shipped builds, side by side, as a GIF.

    ti3ds_film.py OUT.gif STATE[=LABEL] [STATE[=LABEL] ...] [--keys "UP UP"] [--no-turn]
    ti3ds_film.py OUT.gif STATE[=LABEL] ... --scroll "DOWN:40 RIGHT:40 WAIT:120"

Each STATE is a battle state at Orbonne's start (real-check caches one per build under
x/ti3ds-check, `result.json` names it). On each: Ramza's first turn, Move, the longest walk
every build can take (the same tile on all), then a quarter turn
(F5). ti3ds-pc with datasheet cycles and a fixed clock, a picture every 2 emulated frames:
the GIF plays at the calculator's real pace, and the slower build ends later. Prints one
JSON line: each film's walk duration in seconds and its frame count.
With --scroll, no walk: [ESC] out of Ramza's first menu, then each KEY:FRAMES held in turn
(WAIT: nothing held), the camera travelling over the army (ti3ds_prof.py --scroll's keys).
"""
import argparse
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

import ti3ds_fft as t3

SCALE = 3


def to_move(emu, state):
    emu.datasheet(True)
    if emu.find_state() is None:
        sys.exit(f'{state}: no battle State')
    emu.watch_fft()
    emu.until('banner', 'eq', 0, max=900)
    emu.until('act', 'eq', 0, max=8000)
    emu.until('mode', 'eq', t3.mode('MENU'), max=900)
    for _ in range(6):
        emu.keys('ENTER', gap=30)
        if emu.read('mode') == t3.mode('TARGET'):
            break
    emu.post('/state/save?name=target')


def reachable(state):
    """{keys: emulated frames of walk} for every candidate tile this build can walk to."""
    emu = t3.Emu.start(state)
    try:
        to_move(emu, state)
        out = {}
        for cand in t3.WALK_CANDIDATES:
            if t3.start_walk(emu, cand):
                out[cand] = emu.until('mode', 'ne', t3.mode('WALK'), max=2000)['frames']
        return out
    finally:
        emu.stop()


def film(state, keys, turn, out_dir):
    emu = t3.Emu.start(state)
    shots, walk_s = [], None
    try:
        to_move(emu, state)
        best = (0, keys)
        emu.post('/state/load?name=target')
        for k in best[1].split():
            emu.keys(k, gap=12)

        def shot(n):
            for _ in range(n):
                emu.frames(2)
                png = emu.get_raw('/screen.png?scale=1')
                p = out_dir / f'{len(shots):04d}.png'
                p.write_bytes(png)
                shots.append(p)

        f0 = emu.get('/status')['frames']
        emu.post('/keys', b'ENTER'); emu.post('/wait')       # the key's own frames are not filmed
        walk = t3.mode('WALK')
        seen = False
        for _ in range(400):
            shot(1)
            m = emu.read('mode')
            seen = seen or m == walk
            if seen and m != walk:
                break
        walk_s = (emu.get('/status')['frames'] - f0) / 60
        shot(15)
        if turn:
            emu.post('/keys', b'F5'); emu.post('/wait')
            shot(70)
        return shots, walk_s, best[1]
    finally:
        emu.stop()


def film_scroll(state, keys, out_dir):
    emu = t3.Emu.start(state)
    shots = []
    try:
        emu.datasheet(True)
        if emu.find_state() is None:
            sys.exit(f'{state}: no battle State')
        emu.watch_fft()
        emu.until('banner', 'eq', 0, max=900)
        emu.until('act', 'eq', 0, max=8000)
        emu.until('mode', 'eq', t3.mode('MENU'), max=900)
        emu.frames(30)
        emu.post('/hold?key=ESC&down=1'); emu.frames(4); emu.post('/hold?key=ESC&down=0'); emu.frames(20)
        for item in keys.split():
            key, hold = item.split(':')
            if key != 'WAIT':
                emu.post(f'/hold?key={key}&down=1')
            for _ in range(int(hold) // 2):
                emu.frames(2)
                p = out_dir / f'{len(shots):04d}.png'
                p.write_bytes(emu.get_raw('/screen.png?scale=1'))
                shots.append(p)
            if key != 'WAIT':
                emu.post(f'/hold?key={key}&down=0')
        return shots
    finally:
        emu.stop()


def _font():
    for f in ('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', '/System/Library/Fonts/Helvetica.ttc'):
        if os.path.exists(f):
            return ImageFont.truetype(f, 11)
    return ImageFont.load_default()                       # no accents, but readable


FONT = _font()


def label(img, text):
    d = ImageDraw.Draw(img)
    d.rectangle((0, 0, img.width, 13), fill=(40, 40, 40))
    d.text((4, 0), text, fill=(255, 255, 255), font=FONT)
    return img


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('out', type=Path)
    ap.add_argument('states', nargs='+', help='STATE.t3s[=LABEL]')
    ap.add_argument('--keys', default='', help='cursor keys to the tile (default: the longest walk every build can take)')
    ap.add_argument('--no-turn', action='store_true')
    ap.add_argument('--scroll', default='', help="no walk: keys held in turn after [ESC], e.g. 'DOWN:40 RIGHT:40 WAIT:120'")
    a = ap.parse_args()
    tmp = Path(tempfile.mkdtemp(prefix='ti3ds-film-'))
    films, info, keys = [], [], a.keys
    specs = [s.partition('=')[::2] for s in a.states]
    if a.scroll:
        keys = a.scroll
    elif not keys:                                            # the longest walk EVERY build can take
        sets = [reachable(st) for st, _ in specs]
        common = [k for k in t3.WALK_CANDIDATES if all(k in s for s in sets)]
        if not common:
            sys.exit('no tile reachable in every build')
        keys = max(common, key=lambda k: sets[0][k])
    for i, (state, name) in enumerate(specs):
        d = tmp / str(i); d.mkdir()
        if a.scroll:
            shots, walk_s, used = film_scroll(state, keys, d), None, keys
        else:
            shots, walk_s, used = film(state, keys, not a.no_turn, d)
        films.append((name or Path(state).stem, shots, walk_s))
        info.append({'label': name, 'walk_s': round(walk_s, 2) if walk_s else None, 'frames': len(shots), 'keys': used})
    n = max(len(s) for _, s, _ in films)
    w, h = 160 * SCALE, 100 * SCALE + 14
    frames_dir = tmp / 'out'; frames_dir.mkdir()
    for k in range(n):
        canvas = Image.new('RGB', (w * len(films) + 4 * (len(films) - 1), h), (40, 40, 40))
        for j, (name, shots, walk_s) in enumerate(films):
            src = shots[min(k, len(shots) - 1)] if shots else None
            tile = Image.new('RGB', (w, h), (40, 40, 40))
            if src:
                tile.paste(Image.open(src).convert('RGB').resize((160 * SCALE, 100 * SCALE), Image.NEAREST), (0, 14))
            done = k >= len(shots) - 1
            label(tile, f'{name} · marche {walk_s:.2f} s' + ('  (fin)' if done else '') if walk_s else name)
            canvas.paste(tile, (j * (w + 4), 0))
        canvas.save(frames_dir / f'{k:04d}.png')
    pal = tmp / 'pal.png'
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-framerate', '30', '-i', str(frames_dir / '%04d.png'),
                    '-vf', 'palettegen=max_colors=16', str(pal)], check=True)
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-framerate', '30', '-i', str(frames_dir / '%04d.png'),
                    '-i', str(pal), '-lavfi', 'paletteuse=dither=none', '-loop', '0', str(a.out)], check=True)
    print(json.dumps({'gif': str(a.out), 'films': info}))
    return 0


if __name__ == '__main__':
    sys.exit(main())
