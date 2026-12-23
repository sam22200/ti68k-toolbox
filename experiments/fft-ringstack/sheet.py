#!/usr/bin/env python3
"""A review sheet: the decoded PS1 frame above, the prototype's TI frame below.
sheet.py FRAMES.bin OUT.png -- FRAMES.bin from frames.c (`make sheet`)."""
import re
import sys
from pathlib import Path
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
D = HERE.parent.parent / 'games/fft/x/studio/effects/%s/decoded/f%03d.png'
NAMES = {'E167': 'Holy Explosion', 'E041': 'Reflect', 'E005': 'Raise', 'E248': 'Blade Beam',
         'E229': 'Tornado', 'E257': 'Finish Touch'}
PICKS = {'E167': [30, 36, 44, 56], 'E041': [26, 30, 36, 44], 'E005': [12, 24, 40, 60],
         'E248': [16, 30, 91, 131], 'E229': [40, 70, 100, 130], 'E257': [30, 100, 118, 150]}


def main():
    data = open(sys.argv[1], 'rb').read()
    head = (HERE / 'x/rs_data.h').read_text()
    eff = [(int(i), int(f)) for i, _, f in re.findall(r'\{(\d+),(\d+),(\d+),rs_e', head)]
    first, at = {}, 0
    for i, f in eff:
        first['E%03d' % i] = (at, f)
        at += f

    def ti(i):
        fr = data[i * 7680:(i + 1) * 7680]
        im = Image.new('L', (160, 100))
        px = im.load()
        for y in range(100):
            for x in range(160):
                o, b = y * 30 + (x >> 3), 7 - (x & 7)
                px[x, y] = 255 - ((fr[o] >> b & 1) * 85 + (fr[0xF00 + o] >> b & 1) * 170)
        return im.convert('RGB').resize((320, 200), Image.NEAREST)
    rows = []
    for e, fs in PICKS.items():
        if e not in first:
            continue
        base, n = first[e]
        row = Image.new('RGB', (4 * 330 + 10, 2 * 210 + 20), (40, 40, 40))
        dr = ImageDraw.Draw(row)
        dr.text((4, 2), '%s %s -- haut : PS1 decode, bas : prototype TI (ring stack seul)' % (e, NAMES[e]),
                fill=(255, 255, 255))
        for j, f in enumerate(fs):
            p = Path(str(D) % (e, f))
            if p.exists():
                im = Image.open(p).convert('RGB')
                im.thumbnail((320, 200))
                row.paste(im, (j * 330 + 5 + (320 - im.width) // 2, 14))
            if f < n:
                row.paste(ti(base + f), (j * 330 + 5, 14 + 210))
            dr.text((j * 330 + 8, 14 + 210), 'f%d' % f, fill=(255, 0, 0))
        rows.append(row)
    sheet = Image.new('RGB', (rows[0].width, sum(r.height for r in rows)))
    y = 0
    for r in rows:
        sheet.paste(r, (0, y))
        y += r.height
    sheet.save(sys.argv[2])


if __name__ == '__main__':
    main()
