"""The Effects Studio's layers (user 2026-12-21, point a): "le moteur d'effet PS1 a genre 20
layers d'effets, on en rend quelques-uns sur la TI, le but est de conserver le cœur de
l'effet ; on pourrait avoir l'effet que toi tu proposes, et cocher ou décocher les layers ;
si possible un titre pour expliquer les layers".

A layer is one emitter of the effect file (`effect_export --keep`'s numbers, plus `mesh`).
`effect_export --layers` renders each alone, framed like the whole cast and quantised with the
export's own thresholds; this module turns that into the console's files and the record's
titles:

    EID/layers/layers.npz, layers.json, sheet.png, sizes.json   (x/, never committed)
    console: ID.lay   line 1 "n frames ticks archive raw parts cap x y calib" (x, y: where
                      the layers' crop sits in the TI's 160x100; calib: the bank's real raw
                      over the console's count, x1000, for the export's own layers), then
                      a layer a line:
                      "inst|ticked|title"
             ID_L<inst>.fxa  the layer's frames (FXA1, values 0 none, 1 light, 2 white),
                      cropped to the whole effect
    record:  manifest/effects/EID.json "layers": {inst: {title, by, core}}: the titles
             (Claude's, the user's corrections) and the core Claude proposes (ticked first)

The console composites the ticked layers (the highest level, a black rim), plays them at the
bank's pace and estimates the bank from that picture; « Retenir » records the variant
`couches-…` (the effect's own arguments, `--keep` replaced) and the PC films it exactly.
"""
import hashlib
import json
import subprocess
import sys

import numpy as np

import fxdecide as D
import fxstudio as F
import fxtiles


def base(r):
    """(args, pool name or numbers) the effect's own TI film is exported with."""
    s = r.get('shipped')
    if s and s.get('kind') == 'bank':
        return list(s['args']), s['pool']
    return [], 'fx'


def keep_of(args):
    """The `--keep` of an argument list as a list of layer names, or None (every emitter)."""
    for i, v in enumerate(args):
        if v == '--keep' and i + 1 < len(args):
            return [p.strip() for p in args[i + 1].split(',') if p.strip()]
    return None


def with_keep(args, keep):
    """`args` with `--keep` replaced by `keep` (a list of layer names)."""
    out, i = [], 0
    while i < len(args):
        if args[i] == '--keep':
            i += 2
            continue
        out.append(args[i])
        i += 1
    return ['--keep', ','.join(keep)] + out


def layers_dir(key):
    return F.film_dir(key) / 'layers'


def build(key, rows=None, log=print):
    """Renders the layers of `key` (its own export's arguments) into EID/layers/."""
    rows = rows or F.catalogue()
    r = next(x for x in rows if x['id'] == key)
    if (r.get('shipped') or {}).get('kind') == 'native':
        raise ValueError('%s : programme natif, pas de couches' % key)
    args, pool = base(r)
    pool = json.loads(F.SHIPPED.read_text())['pools'].get(pool, pool)
    d = layers_dir(key)
    d.mkdir(parents=True, exist_ok=True)
    cmd = [sys.executable, str(F.FFT / 'tools/effect_export.py'), str(r['effect']), '--pool', pool,
           '--out', str(d / 'bank.bin'), '--sizes', str(d / 'sizes.json'), '--layers', str(d)] + args
    p = subprocess.run(cmd, capture_output=True, text=True, timeout=240)
    if p.returncode:
        raise RuntimeError((p.stderr or p.stdout).strip().splitlines()[-1][:200])
    for f in ('bank.bin', 'bank.89y'):
        (d / f).unlink(missing_ok=True)
    meta = json.loads((d / 'layers.json').read_text())
    log('%s : %d couches' % (key, len(meta['layers'])))
    return meta


def ticked(key, meta, args):
    """The layers ticked first: Claude's core (the record), else the export's `--keep`, else all."""
    rec = D.load(key).get('layers') or {}
    names = [l['inst'] for l in meta['layers']]
    core = [n for n in names if (rec.get(n) or {}).get('core')]
    if core:
        return core
    keep = keep_of(args)
    return [n for n in names if keep is None or n in keep]


def estimate_raw(arrays, keep):
    """The raw bank of the layers `keep` composited, counted as the console counts it (and as
    effect_export.rows_of lays an image out): 8 bytes a header, then each row of the box 2
    bytes plus 3 a byte of its drawn span (the rim included)."""
    names = [k for k in keep if k in arrays] or list(arrays)
    comp = arrays[names[0]].copy()
    for k in names[1:]:
        comp = np.maximum(comp, arrays[k])
    raw = 0
    for f in comp:
        lit = f > 0
        dr = lit.copy()
        dr[1:] |= lit[:-1]; dr[:-1] |= lit[1:]; dr[:, 1:] |= lit[:, :-1]; dr[:, :-1] |= lit[:, 1:]
        ys = np.nonzero(dr.any(1))[0]
        if not len(ys):
            continue
        raw += 8
        for y in range(ys[0], ys[-1] + 1):
            xs = np.nonzero(dr[y])[0]
            raw += 2 + (3 * (int(xs[-1] >> 3) - int(xs[0] >> 3) + 1) if len(xs) else 0)
    return raw


def console_files(key, r):
    """{file name: bytes} for the console, or {} when the layers were never rendered."""
    d = layers_dir(key)
    if not (d / 'layers.npz').exists():
        return {}
    meta = json.loads((d / 'layers.json').read_text())
    sizes = json.loads((d / 'sizes.json').read_text())
    z = np.load(d / 'layers.npz')
    arrays = {l['inst']: z['L' + l['inst']] for l in meta['layers']}
    allv = np.zeros_like(next(iter(arrays.values()))) if arrays else None
    if allv is None or not allv.size:
        return {}
    for a in arrays.values():
        allv = np.maximum(allv, a)
    ys, xs = np.nonzero(allv.any(0))
    if not len(xs):
        return {}
    x0 = max(0, (int(xs.min()) - 1) & ~3)
    x1 = min(160, (int(xs.max()) + 2 + 3) & ~3)
    y0, y1 = max(0, int(ys.min()) - 1), min(100, int(ys.max()) + 2)
    args, pool = base(r)
    tick = set(ticked(key, meta, args))
    titles = D.load(key).get('layers') or {}
    pool = json.loads(F.SHIPPED.read_text())['pools'].get(pool, pool)
    cap = sum(int(v) for v in str(pool).split(',') if v.strip())
    raw = sum(i['raw'] for i in sizes['images'])
    # the console's estimate, calibrated: the export's own layers' real raw (all its source
    # images, from the kept ones' mean) over what the console's count gives for them
    full = raw * sizes['source'] / max(1, len(sizes['images']))
    calib = int(round(1000 * full / max(1, estimate_raw(arrays, keep_of(args) or list(arrays)))))
    lines = ['%d %d %d %d %d %d %d %d %d %d' % (len(arrays), meta['frames'], sizes['ticks'], sizes['archive'],
                                                raw, len(sizes['parts']), cap, x0, y0, calib)]
    files = {}
    for l in meta['layers']:
        n = l['inst']
        t = (titles.get(n) or {}).get('title') or ('couche %s' % n)
        lines.append('%s|%d|%s' % (n, n in tick, t.replace('|', '/').replace('\n', ' ')))
        crop = [a[y0:y1, x0:x1] for a in arrays[n]]
        files['%s_L%s.fxa' % (key, n)] = fxtiles.encode(crop, 33, at=(0, 0))
    files[key + '.lay'] = ('\n'.join(lines) + '\n').encode()
    return files


def web_rows(eid):
    """The web page's layer list: each rendered layer with its record (title, by, core)."""
    p = layers_dir(eid) / 'layers.json'
    if not p.exists():
        return []
    rec = D.load(eid).get('layers') or {}
    meta = json.loads(p.read_text())
    return [dict(l, **(rec.get(l['inst']) or {}), keep=meta.get('keep')) for l in meta['layers']]


def set_title(eid, inst, title, by='claude', core=None):
    """A layer's title (and, from Claude, whether it is the effect's core) in the record."""
    rec = D.load(eid)
    lay = rec.setdefault('layers', {}).setdefault(str(inst), {})
    lay.update(title=str(title).strip()[:60], by=by, at=D._now())
    if core is not None:
        lay['core'] = bool(core)
    D.save(rec)
    return lay


def tone_variant(eid, value, by='user', log=print):
    """The console's « Ton » (point b): the effect's own export with `--tone L,C` (L, C
    whole steps, -3..3), recorded as `ton-lLcC` and filmed. Returns its name."""
    r = next(x for x in F.catalogue() if x['id'] == eid)
    lt, ct = ([max(-3, min(3, int(v))) for v in str(value).split(',')] + [0])[:2]
    args, pool = base(r)
    out, i = [], 0
    while i < len(args):                        # a tone already in the base is replaced
        if args[i] == '--tone':
            i += 2
            continue
        out.append(args[i])
        i += 1
    name = 'ton-l%dc%d' % (lt, ct)
    D.add_variant(eid, name, out + (['--tone', '%d,%d' % (lt, ct)] if lt or ct else []), pool, by=by)
    D.film_variant(eid, name, log=log)
    return name


def kept_variant(eid, layers, by='user', log=print):
    """The console's « Couches » retained: the effect's own export with `--keep` = the ticked
    layers, recorded as a variant and filmed. Returns its name."""
    r = next(x for x in F.catalogue() if x['id'] == eid)
    keep = [v.strip() for v in str(layers).split(',') if v.strip() and (v.strip().isdigit() or v.strip() == 'mesh')]
    if not keep:
        raise ValueError('%s : aucune couche cochée' % eid)
    args, pool = base(r)
    name = 'couches-' + '.'.join(keep)
    if len(name) > 24:
        name = 'couches-%d-%s' % (len(keep), hashlib.sha1(','.join(keep).encode()).hexdigest()[:6])
    D.add_variant(eid, name, with_keep(args, keep), pool, by=by)
    D.film_variant(eid, name, log=log)
    return name
