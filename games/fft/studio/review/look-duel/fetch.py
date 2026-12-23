"""A Studio batch's looks for the duel: per map and view, the PS1 reconstruction, the proposed
look (batch view) and the look in force (map Studio), all at 1 px = 1 TI px, cropped together to
the map's non-white box (pixels untouched), into DATA/img/ and DATA/duel.json.

    tools/pyenv/bin/python games/fft/studio/review/look-duel/fetch.py BATCH [DATA] [--hub URL]
"""
import argparse, io, json, sys, urllib.request
from pathlib import Path
from PIL import Image
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import reviewkit as rk

ap = argparse.ArgumentParser()
ap.add_argument('batch')
ap.add_argument('data', nargs='?', type=Path, default=rk.default_data('look-duel'))
ap.add_argument('--hub', default='http://127.0.0.1:8091/')
a = ap.parse_args()
(a.data / 'img').mkdir(parents=True, exist_ok=True)
get = lambda u: Image.open(io.BytesIO(urllib.request.urlopen(a.hub + u.lstrip('/'), timeout=180).read()))
batch = json.load(urllib.request.urlopen(a.hub + 'batch/api/batches/' + a.batch, timeout=120))
maps = []
for i, e in enumerate(batch['items']):
    m = int(e['subject'])
    pics = {}
    for vw in e['views']:
        r = vw['rot']
        pics[r] = dict(ps1=get(vw['ps1']), new=get(vw['ti']), old=get('maps/api/maps/%d/img/ti/%d.png?units=0' % (m, r)))
    box = None                                        # the union of every picture's non-white box
    for p in pics.values():
        for im in p.values():
            b = Image.eval(im.convert('L'), lambda v: 255 - v).getbbox()
            if b:
                box = b if box is None else (min(box[0], b[0]), min(box[1], b[1]), max(box[2], b[2]), max(box[3], b[3]))
    views = []
    for r, p in sorted(pics.items()):
        v = dict(rot=r)
        for k, im in p.items():
            f = 'img/c-%03d-%d-%s.png' % (m, r, k)
            (im.crop(box) if box else im).save(a.data / f)
            v[k] = f
        views.append(v)
    maps.append(dict(index=i, map=m, item=e['item'], name=e.get('label') or e.get('name') or e['item'],
                     confidence=e.get('confidence'), part=e.get('part'), views=views, crop=list(box or ())))
json.dump(dict(batch=a.batch, maps=maps), open(a.data / 'duel.json', 'w'), ensure_ascii=False, indent=1)
print(len(maps), 'cartes', sum(len(m['views']) for m in maps), 'vues ->', a.data)
