#!/usr/bin/env python3
"""A scene of the package as the calculator's own player plays it, beside the PS1's film, line by line.

usage: scene_film.py SET SID OUT_DIR      scene_film.py 19 01c x/film-01c

Builds campaign/fftscn_pc from today's sources (a stale one showed the old fade, 2026-12-26), plays
the set headless with [ENTER] pressed a little after each line, and writes in OUT_DIR film.npy
(frames x 100 x 160 greys, 32 a second), film.gif and sheet-N.png (one TI and PS1 pair a line).
Needs the PS1's film of the scene (fft-scenes record SID). Local output: never commit it."""
import json
import os
import re
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parents[1]
GREY = np.array([255, 170, 85, 0], np.uint8)
DLG = re.compile(r'tilog: dlg (\d+) (\d+) ([^|]*)\|(.*)')


def play(number, out):
    subprocess.run(['make', '-s', '-B', '-C', str(HERE / 'campaign'), 'fftscn_pc'], check=True, capture_output=True)
    data = out / 'data'
    data.mkdir(parents=True, exist_ok=True)
    for bank in (HERE / 'opening/data', HERE / 'campaign/data'):
        for f in bank.glob('*.bin'):
            if not (data / f.name).exists():
                (data / f.name).symlink_to(f)

    def run(keys, film=None):
        (data / 'keys').write_text(''.join('%d ENTER\n%d\n' % (k, k + 2) for k in keys) or '0\n')
        cmd = [str(HERE / 'campaign/fftscn_pc'), '--scenario', str(number), '--headless', '--keys', 'keys', '--frames', '9000']
        return subprocess.run(cmd + (['--film', str(film)] if film else []), cwd=data, env=dict(os.environ, TILOG='1'),
                              capture_output=True, text=True).stderr
    keys = []
    while len(keys) < 300:
        log = run(keys)
        said = DLG.findall(log)
        if 'scene done' in log or not said:
            break
        at, text = int(said[-1][0]), said[-1][2] + said[-1][3]
        after = [k for k in keys if k > at]
        if len(after) > 7:
            break
        keys.append(after[-1] + 16 if after else at + (max(24, len(text) // 2 + 20) if said[-1][2].strip() else len(text) + 96))
    raw = (out / 'film.raw').resolve()
    log = run(keys, raw)
    px = np.fromfile(raw, np.uint8).reshape(-1, 100, 40)
    raw.unlink()
    print('%d frames, %d presses, %s' % (len(px), len(keys), 'played to its end' if 'scene done' in log else 'NOT FINISHED'))
    return np.stack([(px >> s) & 3 for s in (6, 4, 2, 0)], -1).reshape(-1, 100, 160), log


def pairs(log, lines):
    """[(TI frame, PS1 line)]: each PS1 line and the first box, in order, that opens with its words."""
    plain = lambda t: re.sub('[^a-z0-9]', '', t.lower())                                 # noqa: E731
    said, last, out = [(int(m[0]), plain(m[3])) for m in DLG.findall(log)], -1, []
    for x in lines:
        at = next((f for f, t in said if f > last and t and plain(x['text']).startswith(t[:14])), None)
        if at is not None:
            out.append((at, x))
            last = at
    return out


def main():
    number, sid, out = int(sys.argv[1]), sys.argv[2], Path(sys.argv[3])
    px, log = play(number, out)
    np.save(out / 'film.npy', px)
    frames = [Image.fromarray(GREY[p]).resize((480, 300), 0).quantize(4) for p in px[::3]]
    frames[0].save(out / 'film.gif', save_all=True, append_images=frames[1:], duration=90, loop=0)
    ps1 = HERE / 'x/studio/scenes' / sid / 'ps1'
    lines = json.loads((ps1 / 'track.json').read_text())['lines']
    found = pairs(log, lines)
    print('%d of %d lines matched' % (len(found), len(lines)))
    last = len(list((ps1 / 'frames').glob('*.jpg'))) - 1
    for n in range(0, len(found), 12):
        sheet = Image.new('RGB', (1280, 6 * 226), (40, 40, 40))
        for k, (at, x) in enumerate(found[n:n + 12]):
            cx, cy = k % 2 * 640, k // 2 * 226
            ImageDraw.Draw(sheet).text((cx + 4, cy + 4), '%s  TI %d  PS1 %d' % (x['speaker'], at, x['i']), fill='white')
            sheet.paste(Image.fromarray(GREY[px[min(at + 20, len(px) - 1)]]).resize((320, 200), 0), (cx, cy + 20))
            sheet.paste(Image.open(ps1 / 'frames' / ('%05d.jpg' % min(last, x['i'] + 30))).resize((213, 200)), (cx + 330, cy + 20))
        sheet.save(out / ('sheet-%d.png' % (n // 12)))


if __name__ == '__main__':
    main()
