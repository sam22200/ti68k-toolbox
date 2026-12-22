"""Colour-blind likeness: two effects that draw the same shapes at the same moments,
whatever their colours (P5, 2026-12-22: "partage automatique des paires qui ne
diffèrent que par la couleur").

Four greys cannot tell green from pink, so a bank recoloured is the same bank. E2's
`likeness` weighs the hue, and `cover_score` weighs it 10 %; both still read the
SHAPE through a brightness threshold (`features`: a pixel counts above 0.12), so a
dim colour draws a smaller shape than a bright one. This reads the decoded frames
with the colour taken out:

    light    each pixel's brightest channel, divided by the effect's own 99th
             percentile: a dim green and a bright yellow of the same art read alike;
    mask     light over 0.25, cropped to the box it covers over the whole effect
             (scale-free) and to the frames where it shows (length-free);
    seq      16 time steps of a 12 x 12 grid, blurred a cell in space and a step
             in time so a dot one cell off still matches;
    score    0.70 x the mean cosine of the 16 steps + 0.15 x size (the box's area,
             square-rooted ratio) + 0.15 x length (the active frames' ratio).

Measured on the 345 effects the decoder draws (2026-12-22): 162 pairs at 0.95 or more,
in 26 groups over 86 effects. E2's colour-weighted likeness had 105 of those pairs under
its 0.80 group line; cover_score (shape first) only two: Frog / Zombie / Chicken (0.99
here, the same cloud in green, pink and yellow; cover 0.79-0.80). Potion / Hi-Potion
read 0.96. Cure 2 / Potion read 0.39 and Protect / Protect 2 0.43: not colour swaps,
their art differs (and Shell's decoded film is empty). Blood Suck / Please Eat read 0.91
and are not alike, which is why the proposal line is 0.95.
"""
import json

import numpy as np

import fxstudio as F

STEPS, GRID = 16, 12
LIGHT_AT = 0.25
PROPOSE_AT = 0.95              # a pair this close is proposed as one bank
WEIGHTS = dict(shape=0.70, size=0.15, length=0.15)


def seq(key, refresh=False):
    """{seq: STEPS x GRID x GRID float, h, w, n} or None, cached EID/shapeseq.npz."""
    from PIL import Image
    from scipy.ndimage import gaussian_filter
    cache = F.film_dir(key) / 'shapeseq.npz'
    if cache.exists() and not refresh:
        z = np.load(cache)
        return dict(seq=z['seq'], h=int(z['hwn'][0]), w=int(z['hwn'][1]), n=int(z['hwn'][2]))
    d = F.film_dir(key) / 'decoded'
    files = sorted(d.glob('f*.png')) if d.is_dir() else []
    if len(files) < 2:
        return None
    light = []
    for fn in files:
        im = Image.open(fn).convert('RGB')
        if im.width * im.height > F.FEATURE_PIXELS:
            im.thumbnail((1024, 1024))
        light.append(np.asarray(im, dtype=np.float32).max(-1) / 255.0)
    h = max(a.shape[0] for a in light)
    w = max(a.shape[1] for a in light)
    s = np.stack([np.pad(a, ((0, h - a.shape[0]), (0, w - a.shape[1]))) for a in light])
    lit = s > 0.02
    if not lit.any():
        return None
    mask = s / np.percentile(s[lit], 99) > LIGHT_AT
    on = np.nonzero(mask.reshape(len(mask), -1).any(1))[0]
    if not len(on):
        return None
    ys, xs = np.nonzero(mask.any(0))
    crop = mask[on[0]:on[-1] + 1, ys.min():ys.max() + 1, xs.min():xs.max() + 1].astype(np.float32)
    out = np.zeros((STEPS, GRID, GRID), np.float32)
    for i, k in enumerate(np.linspace(0, len(crop) - 1, STEPS).round().astype(int)):
        out[i] = np.asarray(Image.fromarray(crop[k], 'F').resize((GRID, GRID), Image.BILINEAR))
    out = gaussian_filter(out, (0.7, 1.2, 1.2)).astype(np.float32)
    hwn = np.array([ys.max() - ys.min() + 1, xs.max() - xs.min() + 1, len(crop)])
    np.savez_compressed(cache, seq=out, hwn=hwn)
    return dict(seq=out, h=int(hwn[0]), w=int(hwn[1]), n=int(hwn[2]))


def score(a, b):
    """(0..1, parts) for two seq() results."""
    x, y = a['seq'].reshape(STEPS, -1), b['seq'].reshape(STEPS, -1)
    nx, ny = np.linalg.norm(x, axis=1), np.linalg.norm(y, axis=1)
    cos = np.where((nx < 1e-6) & (ny < 1e-6), 1.0,
                   (x * y).sum(1) / np.maximum(nx * ny, 1e-12))
    ratio = lambda p, q: min(p, q) / max(p, q, 1e-6)
    parts = dict(shape=float(cos.mean()), size=ratio(a['h'] * a['w'], b['h'] * b['w']) ** 0.5,
                 length=ratio(a['n'], b['n']))
    return round(sum(WEIGHTS[k] * v for k, v in parts.items()), 3), {k: round(v, 2) for k, v in parts.items()}


def matrix(keys):
    """(keys kept, scores N x N) over every effect seq() can read: one einsum."""
    got = [(k, seq(k)) for k in keys]
    got = [(k, s) for k, s in got if s]
    if not got:
        return [], np.zeros((0, 0))
    x = np.stack([s['seq'].reshape(STEPS, -1) for _, s in got])
    n = np.linalg.norm(x, axis=2)
    xn = x / np.maximum(n, 1e-12)[..., None]
    cos = np.einsum('itk,jtk->ijt', xn, xn)
    empty = n < 1e-6
    cos[empty[:, None, :] & empty[None, :, :]] = 1.0
    area = np.array([s['h'] * s['w'] for _, s in got], float)
    length = np.array([s['n'] for _, s in got], float)
    size = np.sqrt(np.minimum.outer(area, area) / np.maximum.outer(area, area))
    ln = np.minimum.outer(length, length) / np.maximum.outer(length, length)
    tot = WEIGHTS['shape'] * cos.mean(2) + WEIGHTS['size'] * size + WEIGHTS['length'] * ln
    return [k for k, _ in got], tot


def colour_twins(at=PROPOSE_AT, effects=None):
    """Pairs at `at` or closer among the effects the abilities play, with what the
    colour-weighted measures said: [{a, b, names, score, likeness, cover, new}],
    `new` when cover_score had them under fxdecide.TWIN_AT (its twins would not group them). Written to
    x/studio/effects/colour_twins.json."""
    import fxcatalog
    import fxdecide as D
    effects = effects if effects is not None else fxcatalog.game_effects()
    name = {x['id']: x['abilities'][0] for x in effects}
    keys, tot = matrix(sorted(name))
    out = []
    for i, a in enumerate(keys):
        for j in range(i + 1, len(keys)):
            if tot[i, j] < at:
                continue
            b = keys[j]
            fa, fb = F.features(a), F.features(b)
            like = F.likeness(fa, fb)[0] if fa and fb else None
            cov = D.cover_score(fa, fb)[0] if fa and fb else None
            out.append(dict(a=a, b=b, names=[name[a], name[b]], score=round(float(tot[i, j]), 3),
                            likeness=like, cover=cov, new=cov is None or cov < D.TWIN_AT))
    out.sort(key=lambda p: (-p['score'], p['a'], p['b']))
    (F.OUT / 'colour_twins.json').write_text(json.dumps(dict(at=at, weights=WEIGHTS, pairs=out),
                                                        indent=1, ensure_ascii=False))
    return out


def groups(pairs, planned=(), shipped=(), at=PROPOSE_AT):
    """The pairs joined into groups, each with its representative (shipped, else planned,
    else the lowest id) and the members close enough to IT (not only to a neighbour):
    [{rep, members: [{id, score}], far: [ids]}], the biggest first."""
    par, score = {}, {}

    def root(a):
        while par.setdefault(a, a) != a:
            a = par[a]
        return a
    for p in pairs:
        par[root(p['a'])] = root(p['b'])
        score[p['a'], p['b']] = score[p['b'], p['a']] = p['score']
    by = {}
    for k in list(par):
        by.setdefault(root(k), []).append(k)
    out = []
    for g in by.values():
        rep = min(g, key=lambda k: (k not in shipped, k not in planned, k))
        near = [dict(id=k, score=score[k, rep]) for k in sorted(g) if k != rep and score.get((k, rep), 0) >= at]
        out.append(dict(rep=rep, members=near, far=sorted(k for k in g if k != rep and score.get((k, rep), 0) < at)))
    out.sort(key=lambda g: (-len(g['members']) - len(g['far']), g['rep']))
    return out


def propose(groups_, planned=(), shipped=(), log=print):
    """Claude's 'share' proposals: in a group whose representative is planned or shipped,
    every member close to it plays its bank. Never over the user's verdict, never for a
    shipped effect; confidence high at 0.97 or more, medium else. Returns [(id, rep, score)]."""
    import fxdecide as D
    made = []
    for g in groups_:
        if g['rep'] not in planned and g['rep'] not in shipped:
            continue
        for m in g['members']:
            v = D.load(m['id'])['verdict']
            if m['id'] in shipped or v and v['by'] == 'user':
                continue
            D.decide(m['id'], 'share', by='claude', share_with=g['rep'],
                     confidence='high' if m['score'] >= 0.97 else 'medium',
                     note='même dessin que %s, couleur mise à part (%.2f)' % (g['rep'], m['score']))
            made.append((m['id'], g['rep'], m['score']))
            log('%s -> %s %.2f' % (m['id'], g['rep'], m['score']))
    return made


def proof(pairs, dest, frames=6):
    """One PNG: each pair's two effects, `frames` active decoded frames each, cropped
    to what they draw, with the score -- what the user looks at before saying yes."""
    from PIL import Image, ImageDraw
    rows = []
    for p in pairs:
        for k, label in ((p['a'], '%s %s' % (p['a'], p['names'][0])),
                         (p['b'], '%s %s  %.2f' % (p['b'], p['names'][1], p['score']))):
            files = sorted((F.film_dir(k) / 'decoded').glob('f*.png'))
            lit = [f for f in files if (np.asarray(Image.open(f).convert('L')) > 30).any()] or files
            pick = [lit[int(i * (len(lit) - 1) / max(1, frames - 1))] for i in range(frames)] if lit else []
            row = Image.new('RGB', (frames * 130 + 170, 130), (30, 30, 30))
            ImageDraw.Draw(row).text((3, 3), label[:28], fill=(255, 255, 0))
            for i, fn in enumerate(pick):
                im = Image.open(fn).convert('RGB')
                lum = np.asarray(im).max(-1)
                ys, xs = np.nonzero(lum > 20)
                if len(ys):
                    im = im.crop((max(0, xs.min() - 8), max(0, ys.min() - 8), xs.max() + 8, ys.max() + 8))
                im.thumbnail((125, 125))
                row.paste(im, (170 + i * 130 + (125 - im.width) // 2, (130 - im.height) // 2))
            rows.append(row)
    if not rows:
        return None
    sheet = Image.new('RGB', (rows[0].width, sum(r.height for r in rows)))
    y = 0
    for r in rows:
        sheet.paste(r, (0, y))
        y += r.height
    sheet.save(dest)
    return dest
