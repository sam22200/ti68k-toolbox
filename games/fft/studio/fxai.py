"""Claude's look at every effect (user 2026-12-21: "un gros travail d'IA pour catégoriser les
effets magiques, genre pour les regroupements, et que tu pousses ça dans le rippeur").

Where the 5a categories come from rules (plan, family, a hand list, the name, the ability
set), this is Claude actually LOOKING at each effect's decoded frames and saying:

    ai: {shape, motion, element, scale,   the visual category (TAXONOMY's words)
         summary,                          one short sentence: what is seen
         family: {id, head, confidence},   which effects look alike enough to share a bank
                                           or stand for each other; the head plays for all
         by: 'claude', at, state}          state 'proposed' until the user decides:
                                           'approved', or 'overridden' (their `user` dict)

in each record (manifest/effects/EID.json). The Studio reads it: the Catégories view groups
by family (head first), « Partager… » lists the same family first.

    sheets(dest)   a contact sheet a effect (8 decoded frames, cropped, in colour) and
                   index.json (names, jobs, sets, the rule category, the measured
                   neighbours) -- what Claude's batches look at
    apply(items)   their answers into the records (an approved or overridden one kept)
"""
import json
from pathlib import Path

import numpy as np

import fxdecide as D
import fxstudio as F

TAXONOMY = dict(
    shape=['ball', 'pillar', 'beam', 'bolt', 'ring', 'burst', 'particles', 'cloud', 'slash',
           'projectile', 'glyph', 'creature', 'flash', 'aura', 'rain', 'shards', 'object', 'none'],
    motion=['expand', 'implode', 'rise', 'fall', 'orbit', 'travel', 'pulse', 'still', 'sweep',
            'scatter'],
    element=['fire', 'ice', 'lightning', 'water', 'earth', 'wind', 'holy', 'dark', 'poison',
             'time', 'physical', 'healing', 'status', 'neutral'],
    scale=['target', 'area', 'screen', 'caster'])
LABELS = dict(
    shape=dict(ball='boule', pillar='colonne', beam='rayon', bolt='éclair', ring='anneau, onde',
               burst='explosion', particles='particules', cloud='nuage, brume', slash='taille, lame',
               projectile='projectile', glyph='symbole', creature='créature', flash='éclat d\'écran',
               aura='aura', rain='pluie', shards='éclats', object='objet', none='rien de visible'),
    motion=dict(expand='s\'ouvre', implode='se referme', rise='monte', fall='tombe', orbit='tourne',
                travel='voyage', pulse='pulse', still='immobile', sweep='balaie', scatter='s\'éparpille'),
    element=dict(fire='feu', ice='glace', lightning='foudre', water='eau', earth='terre', wind='vent',
                 holy='sacré', dark='ténèbres', poison='poison', time='temps', physical='physique',
                 healing='soin', status='altération', neutral='neutre'),
    scale=dict(target='la cible', area='une zone', screen='le ciel, l\'écran', caster='le lanceur'))


def _features():
    out = {}
    for p in sorted(F.OUT.glob('E*/features.json')):
        try:
            out[p.parent.name] = json.loads(p.read_text())
        except ValueError:
            pass
    return out


def neighbours(feats, top=6):
    """{EID: [(id, score)]}: each effect's closest by the measured likeness (cover_score)."""
    ids = sorted(feats)
    out = {}
    for a in ids:
        sc = []
        for b in ids:
            if a != b:
                try:
                    sc.append((b, D.cover_score(feats[a], feats[b])[0]))
                except (Exception, SystemExit):
                    pass
        out[a] = sorted(sc, key=lambda x: -x[1])[:top]
    return out


def sheet(eid, n=8, maxw=180, maxh=150):
    """8 frames of the decoded PS1 render, where something is drawn, cropped to the effect."""
    from PIL import Image
    fs = sorted((F.OUT / eid / 'decoded').glob('f*.png'))
    if not fs:
        return None
    ims = [np.asarray(Image.open(f).convert('RGB')) for f in fs]
    lit = [im.max(-1) > 24 for im in ims]
    act = [i for i, m in enumerate(lit) if m.sum() > 6]
    if not act:
        return None
    pick = [act[int(round(k))] for k in np.linspace(0, len(act) - 1, min(n, len(act)))]
    u = np.zeros_like(lit[0])
    for i in pick:
        u |= lit[i]
    ys, xs = np.nonzero(u)
    y0, y1 = max(0, ys.min() - 4), min(u.shape[0], ys.max() + 5)
    x0, x1 = max(0, xs.min() - 4), min(u.shape[1], xs.max() + 5)
    k = min(2.0, maxw / (x1 - x0), maxh / (y1 - y0))
    w, h = max(8, int((x1 - x0) * k)), max(8, int((y1 - y0) * k))
    out = Image.new('RGB', (len(pick) * (w + 3), h), (60, 60, 60))
    for c, i in enumerate(pick):
        out.paste(Image.fromarray(ims[i][y0:y1, x0:x1]).resize((w, h), Image.NEAREST), (c * (w + 3), 0))
    return out, dict(frames=len(fs), active=len(act), shown=pick)


def sheets(dest, log=print):
    """Every game effect's sheet into dest/EID.png and dest/index.json (the batches' input)."""
    import fxcatalog
    dest = Path(dest)
    dest.mkdir(parents=True, exist_ok=True)
    effects = fxcatalog.game_effects()
    near = neighbours(_features())
    names = {x['id']: x['abilities'][0] for x in effects}
    rows = {r['id']: r for r in F.catalogue()}
    index = []
    for x in effects:
        s = sheet(x['id'])
        if s:
            s[0].save(dest / ('%s.png' % x['id']))
        r = rows.get(x['id']) or {}
        index.append(dict(id=x['id'], abilities=x['abilities'][:6], jobs=x['jobs'][:6], sets=x['sets'],
                          rule_category=x['category'], planned=x['planned'],
                          shipped=bool(r.get('shipped')), sheet=bool(s),
                          frames=s[1]['frames'] if s else 0, active=s[1]['active'] if s else 0,
                          neighbours=[dict(id=b, name=names.get(b, '?'), score=v) for b, v in near.get(x['id'], [])]))
    (dest / 'index.json').write_text(json.dumps(index, indent=1, ensure_ascii=False))
    log('%d effets, %d planches -> %s' % (len(index), sum(i['sheet'] for i in index), dest))
    return index


def check(item):
    """An answer's words against TAXONOMY; raises on a stranger."""
    for k, words in TAXONOMY.items():
        if item.get(k) not in words:
            raise ValueError('%s : %s=%r hors taxonomie' % (item.get('id'), k, item.get(k)))
    fam = item.get('family') or {}
    if not fam.get('id') or not fam.get('head') or not 0 <= float(fam.get('confidence', -1)) <= 1:
        raise ValueError('%s : famille incomplète %r' % (item.get('id'), fam))


def apply(items, log=print):
    """Claude's answers into the records: ai {...} proposed. An answer the user already
    approved or overrode is kept as it is (the new proposal beside it as `next`)."""
    n = 0
    for it in items:
        check(it)
        rec = D.load(it['id'])
        new = dict(shape=it['shape'], motion=it['motion'], element=it['element'], scale=it['scale'],
                   summary=str(it.get('summary', '')).strip()[:160],
                   family=dict(id=it['family']['id'], head=it['family']['head'],
                               confidence=round(float(it['family']['confidence']), 2)),
                   by='claude', at=D._now(), state='proposed')
        old = rec.get('ai')
        if old and old.get('state') in ('approved', 'overridden'):
            old['next'] = new
        else:
            rec['ai'] = new
        D.save(rec)
        n += 1
    log('%d propositions écrites' % n)
    return n


def decide(eid, state, by='user', **override):
    """The user's word on Claude's look: 'approved', or 'overridden' with the fields they
    change (shape, motion, element, scale, summary, family id/head), or 'proposed' back."""
    rec = D.load(eid)
    ai = rec.get('ai')
    if not ai:
        raise ValueError('%s : aucune proposition de Claude' % eid)
    if state not in ('approved', 'overridden', 'proposed'):
        raise ValueError('état %r' % state)
    ai['state'] = state
    if state == 'overridden':
        ai['user'] = {k: v for k, v in override.items() if v not in (None, '')}
    else:
        ai.pop('user', None)
    ai['decided_by'], ai['decided_at'] = by, D._now()
    D.save(rec)
    import ledger
    ledger.safe(ledger.write, 'effects', eid, 'ai', 'decide', dict(state=state, **ai.get('user', {})))
    return ai


def view(rec):
    """The record's look as it stands: Claude's, with the user's overrides on top."""
    ai = dict((rec or {}).get('ai') or {})
    if not ai:
        return None
    user = ai.get('user') or {}
    for k, v in user.items():
        if k in ('family', 'head'):
            fam = dict(ai['family'])
            fam['id' if k == 'family' else 'head'] = v
            ai['family'] = fam
        else:
            ai[k] = v
    return ai


def console_line(eid, recs=None, fams=None):
    """ID.txt's line 18: "state|summary|family words" ('' without a look). state: p proposed,
    a approved, o overridden."""
    recs = recs if recs is not None else D.all_records()
    ai = view(recs.get(eid))
    if not ai:
        return ''
    fams = fams if fams is not None else families(recs)
    f = fams.get(ai['family']['id']) or dict(head=eid, members=[eid])
    words = '%s, %s, %s · famille %s (%d, chef %s, %.0f %%)' % (
        LABELS['shape'][ai['shape']], LABELS['motion'][ai['motion']], LABELS['element'][ai['element']],
        ai['family']['id'], len(f['members']), f['head'], 100 * ai['family']['confidence'])
    return '%s|%s|%s' % (ai.get('state', 'proposed')[0], ai['summary'].replace('|', '/'), words.replace('|', '/'))


def families(recs=None):
    """{family id: {head, members [ids, head first], confidence (mean), element, shape}}."""
    recs = recs if recs is not None else D.all_records()
    out = {}
    for eid, rec in sorted(recs.items()):
        ai = view(rec)
        if not ai:
            continue
        f = out.setdefault(ai['family']['id'], dict(heads={}, members=[], conf=[], element=ai['element'],
                                                    shape=ai['shape']))
        f['members'].append(eid)
        f['conf'].append(ai['family']['confidence'])
        h = ai['family']['head']
        f['heads'][h] = f['heads'].get(h, 0) + 1
    for f in out.values():               # the head most members name, if it is one of them
        heads = sorted(f.pop('heads').items(), key=lambda kv: (-kv[1], kv[0]))
        f['head'] = next((h for h, _ in heads if h in f['members']), f['members'][0])
        f['members'] = [f['head']] + [m for m in f['members'] if m != f['head']]
        f['confidence'] = round(sum(f.pop('conf')) / len(f['members']), 2)
    return out
