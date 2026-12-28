"""The fifteen looks the user chooses a character's from (skill fft-visual-design), under the PS1's own
drawing, on the same poses. Fifteen that differ: a light and a contrast often cancel out (the Malboro's
light -2 contrast 1 and light -1 contrast 2: 0.8 % of the pixels, seen by the user, 2026-12-28), so they are
picked among every candidate, each time the one furthest from those already taken."""
import numpy as np

import spritestudio as ss

POSES = '9', '12', '3', '1', '14', '21'     # both steps, facing us, the sides, crouched: 13 looked whiter in the poses the sheet left out (user 2026-12-28)
W, H = 26, 30                              # a pose's cell, TI pixels
COUNT = 15
LIGHT = {-3: 'le plus sombre', -2: 'très sombre', -1: 'sombre', 0: 'lumière normale', 1: 'clair', 2: 'très clair', 3: 'le plus clair'}
CONTRAST = {-1: 'doux', 0: 'contraste d\'origine', 1: 'contraste moyen', 2: 'contraste fort'}
HUMAN = [({}, ''), (dict(materials=1), 'matières marquées'), (dict(clothes=1), 'vêtements foncés'),
         (dict(hair=1), 'tête claire'), (dict(clothes=1, hair=1), 'tête claire, vêtements foncés')]
# Settled by the user: no sheet again (the Bomb's eyes on 2026-12-25, its greys, look 4, on 2026-12-28).
SETTLED = {'bom': "look 4, l'œil d'origine sans traitement (utilisateur, 2026-12-25 et 2026-12-28)"}
MONSTER = [({}, ''), (dict(vote='dark'), 'détails foncés gardés'), (dict(vote='mean'), 'gris fondus'),
           (dict(line=False), 'sans trait noir')]


def _frames(i, look, poses):
    return [ss.ti_frame(i, p, ss.look_norm(look))[0] for p in poses]


def _apart(a, b):
    """The share of the pixels two looks draw differently."""
    d = [((x != y).sum(), ((x >= 0) | (y >= 0)).sum()) for x, y in zip(a, b) if x is not None and y is not None and x.shape == y.shape]
    return sum(k for k, _ in d) / max(1, sum(n for _, n in d))


def _candidates(i, known):
    # the eyes follow the user's rules on every cell (fft-assets, faces-and-eyes.md): a human's are guarded
    # by default, a monster's are its family's own drawing
    eyes = dict(m_eyes=True) if 'm_eyes' in known else {}
    extra = [({**e, **eyes}, w) for e, w in (MONSTER if ss.fmb_of(i) else HUMAN) if set(e) <= known]
    return [(dict(light=l, contrast=c, **e), ', '.join(x for x in (LIGHT[l], CONTRAST[c], w) if x))
            for e, w in extra for c in (2, 1, 0, -1) for l in LIGHT]


def looks(key, poses=POSES):
    """[(look, its words, how far it is from the nearest other one)], dark to light: the strong contrast the user
    takes most often, then the candidates furthest from it and from each other."""
    i = ss.person(key)['canonical']
    cand = _candidates(i, {k['key'] for k in ss.knobs(key)})
    drawn = [_frames(i, look, poses) for look, _ in cand]
    first = next(k for k, (look, _) in enumerate(cand) if not look['light'] and look['contrast'] == 2)
    taken, near = [first], np.array([_apart(d, drawn[first]) for d in drawn])
    while len(taken) < COUNT:
        k = int(near.argmax())
        taken.append(k)
        near = np.minimum(near, [_apart(d, drawn[k]) for d in drawn])
    grey = lambda k: np.mean([x[x >= 0].mean() for x in drawn[k] if x is not None])
    taken.sort(key=grey, reverse=True)
    return [(*cand[k], min(_apart(drawn[k], drawn[o]) for o in taken if o != k)) for k in taken]


def other(key):
    """The other body of the same job (the male knight for the female one), None without a look the user approved."""
    p = ss.person(key)
    jobs = [i for i in p['sheets'] + p['twins'] if 96 <= i < 134]
    o = ss._owner(jobs[-1] ^ 1) if jobs else None
    return o if o and o != p['key'] and (ss.look_record(o) or {}).get('state') == 'approved' else None


def _greys(frames):
    """How dark a drawing is and where: the share of each grey in six bands from head to feet, the
    outline left out, so two bodies of different shapes compare."""
    v = []
    for t in frames:
        ys, xs = np.nonzero(t >= 0)
        band = (ys - ys.min()) * 6 // (ys.max() - ys.min() + 1)
        v.append([[np.mean(t[ys, xs][band == b] == g) for g in range(4)] for b in range(6)])
    return np.array(v)


def match(key, o, poses=POSES):
    """The look that brings this body closest to the other one's approved picture: (look, its words)."""
    i, theirs = ss.person(key)['canonical'], ss.look_of(o)
    want = _greys(_frames(ss.person(o)['canonical'], theirs, poses)).cumsum(2)      # (light grey is nearer to white than black is)
    cand = [(theirs, 'même réglage')] + _candidates(i, {k['key'] for k in ss.knobs(key)})
    return min(cand, key=lambda c: np.abs(_greys(_frames(i, c[0], poses)).cumsum(2) - want).sum())


def sheet(key, out, poses=POSES, zoom=4):
    """Writes the sheet, looks numbered 1 to 15, and above them the other body's approved look and, on its
    right, this one's closest to it (« M »: the user, 2026-12-28); returns the fifteen, then M."""
    from PIL import Image, ImageDraw, ImageFont
    i = ss.person(key)['canonical']
    if key in SETTLED or (ss.look_record(key) or {}).get('state') == 'approved':
        raise ValueError('%s: already chosen by the user, %s' % (key, SETTLED.get(key, 'approved in the record')))
    found = looks(key, poses)
    font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 15)
    cw, ch, left, top = len(poses) * W * zoom + 14, H * zoom + 28, 12, 34
    im = Image.new('RGB', (left + 3 * cw, top + 6 * ch), (245, 245, 240))
    d = ImageDraw.Draw(im)

    def cell(n, words, i, look):
        x, y = left + n % 3 * cw, top + n // 3 * ch
        d.text((x, y), words, fill=0, font=font)
        g = np.ones((H, W * len(poses)), int)           # on the light grey of a floor
        for k, t in enumerate(_frames(i, look, poses)):
            if t is None:
                continue
            ys, xs = np.nonzero(t >= 0)
            t = t[ys.min():ys.max() + 1, xs.min():xs.max() + 1][-H:, :W]
            x0 = k * W + (W - t.shape[1]) // 2
            at = np.s_[H - 2 - t.shape[0]:H - 2, x0:x0 + t.shape[1]]
            g[at] = np.where(t >= 0, t, g[at])
        im.paste(Image.fromarray(np.array([255, 170, 85, 0], np.uint8)[g]).convert('RGB').resize((g.shape[1] * zoom, H * zoom), 0), (x, y + 20))

    d.text((left, 8), '%s : 15 looks, du plus sombre (1) au plus clair (15). Deux looks diffèrent d\'au moins %d %% des pixels.' % (
        ss.person(key)['name'], 100 * min(f[2] for f in found)), fill=0, font=font)
    d.text((left, top), 'PS1', fill=0, font=font)
    im.paste((170, 170, 170), (left, top + 20, left + cw - 14, top + 20 + H * zoom))
    for k, p in enumerate(poses):
        a = Image.fromarray(ss.ps1_rgba(i, p))
        a = a.crop(a.getbbox())
        a = a.resize((a.width * zoom * 3 // 5, a.height * zoom * 3 // 5), 0)
        im.paste(a, (left + k * W * zoom + (W * zoom - a.width) // 2, top + 20 + (H - 3) * zoom - a.height), a)
    o = other(key)
    if o:
        jobs = [j for j in ss.person(key)['sheets'] + ss.person(key)['twins'] if 96 <= j < 134]
        cell(1, 'Version %s déjà validée' % ('homme' if jobs[-1] % 2 else 'femme'), ss.person(o)['canonical'], ss.look_of(o))
        best = match(key, o, poses)                                     # (BATTLE/*.SPR: male even, female odd)
        cell(2, 'M. la plus proche : ' + best[1], i, best[0])
    for n, (look, words, _) in enumerate(found):
        cell(n + 3, '%d. %s' % (n + 1, words), i, look)
    im.save(out)
    return found + ([(*best, 0)] if o else [])
