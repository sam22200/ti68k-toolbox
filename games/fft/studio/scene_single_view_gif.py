"""PS1 reconstruction | shipping (tile) | rotate | mix | two, at the same scene time: sheet.png and side.gif.
  scene_single_view_gif.py BENCHDIR T0 T1"""
import json
import re
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

import scenepilot as sp
import scenestudio as sc

SID = '001'
B, T0, T1 = Path(sys.argv[1]), float(sys.argv[2]), float(sys.argv[3])
MODES = [('tile', 'vue 2, places reelles (actuel)'), ('rotate', 'vue 2, tourne'), ('mix', 'vue 2, miroir + poses PS1'), ('two', 'deux vues')]
frames = sorted((sc.WORK / SID / 'ps1/frames').glob('*.jpg'))
clk = sp.clock(SID)
sn = [(clk(s['f'] / 60), s['i']) for s in sc.cast(SID)['cast']]
sn = [x for x in sn if x[0] is not None]


class Film:
    def __init__(self, mode):
        d = B / mode / SID / 'ti-real'
        self.px = np.load(d / 'frames.npy', mmap_mode='r')
        self.b = json.load(open(d / 'build.json'))['trace']
        n0 = sum(b['t'] < 41 for b in self.b) if mode == 'two' else 0
        self.at, add, last = {}, 0, -1
        for m in re.finditer(r'tilog: act (\d+) (\d+) ', (d / 'player.log').read_text()):
            f, k = int(m[1]), int(m[2])
            if n0 and k < last - 1:
                add = n0
            last = k
            self.at.setdefault(k + add, f)

    def at_time(self, t):
        ks = sorted(self.at)
        i = max([j for j, k in enumerate(ks) if self.b[k]['t'] <= t + 1e-6], default=0)
        f = self.at[ks[i]] + int(round((t - self.b[ks[i]]['t']) * 32))
        end = self.at[ks[i + 1]] - 1 if i + 1 < len(ks) else len(self.px) - 1
        return sp.ti_rgb(self.px[max(0, min(f, end, len(self.px) - 1))])


films = [Film(m) for m, _ in MODES]


def row(t):
    im = Image.new('RGB', (190 + 4 * 244, 178), (20, 20, 20))
    d = ImageDraw.Draw(im)
    j = min(len(frames) - 1, int(np.interp(t, [a for a, _ in sn], [i for _, i in sn])))
    im.paste(Image.open(frames[j]).convert('RGB').resize((188, 176)), (0, 1))
    d.text((3, 2), 'PS1 (reconstruction) %.1f s' % t, fill=(255, 255, 0))
    for k, (f, (_, name)) in enumerate(zip(films, MODES)):
        im.paste(Image.fromarray(f.at_time(t)).resize((240, 150), 0), (192 + 244 * k, 20))
        d.text((194 + 244 * k, 4), name, fill=(255, 255, 0))
    return im


pick = [36, 41.5, 48, 58, 65, 68.6, 72.5, 75.5, 80.7]
sheet = Image.new('RGB', (190 + 4 * 244, 180 * len(pick)))
for k, t in enumerate(pick):
    sheet.paste(row(t), (0, 180 * k))
sheet.save(B / 'sheet.png')
ims = [row(t).convert('P', palette=Image.ADAPTIVE, colors=48) for t in np.arange(T0, T1, .25)]
ims[0].save(B / 'side.gif', save_all=True, append_images=ims[1:], duration=250, loop=0)
print(len(ims), (B / 'side.gif').stat().st_size)
