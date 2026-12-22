"""Batch approval, shared by the four Studios (P1 of the rip-tooling review, user
2026-12-22): the proposals Claude is sure of are approved in one gesture of the user, on a
PS1 | TI contact sheet, once a sample drawn at random among them has been judged one by one;
the doubts are judged one by one.

A batch is a record in manifest/batches/bNNN.json:

    items     the proposals: {item (items.py id), studio, subject, key, value, confidence,
              why, part: block|doubt, ps1, ti (picture URLs on the hub)}
    seed      the draw: random.Random(seed).sample over the block's indexes; `replay` draws it
              again from the record alone
    sample    the drawn indexes (min(len(block), max(MIN_SAMPLE, ceil(FRAC * len(block)))))
    verdicts  {index: {value: approve|reject, at, words, sample}}
    state     sampling (the sample is being judged) | open (the sample all approved: the block
              may go) | review (a sample item rejected: no block, every item one by one) |
              closed (the block approved, or every item judged)

Every verdict, one by one or in the block, goes through the Studio's own decision functions
(mapstudio.set_state, scenestudio.set_state, spritestudio.approve / decide / decide_anim /
set_look / reject_look, fxdecide.approve / reject), so through decision_rule, undo and the
decision ledger, whose lines carry the batch's id (ledger.BATCH). A verdict is the user's:
the functions below refuse any other author. A proposal that changed since the batch was made
(no longer proposed, another value) is skipped, never approved.
"""
import json
import math
import os
import random
import re
import threading
from pathlib import Path
from urllib.parse import quote

import core
import items

FFT = Path(__file__).resolve().parents[1]
SCHEMA = 'FFT_STUDIO_BATCH_1'
MIN_SAMPLE = 3
FRAC = .1
STUDIOS = ('maps', 'scenes', 'sprites', 'effects')
_lock = threading.Lock()


def records_dir():
    """manifest/batches/, or a sandbox's batches/ (tests and QA never touch the real one)."""
    for env in ('FFT_STUDIO_SANDBOX', 'FFT_SPRITE_SANDBOX', 'FFT_EFFECT_SANDBOX'):
        if os.environ.get(env):
            return Path(os.environ[env]) / 'batches'
    return FFT / 'manifest/batches'


def path(bid):
    return records_dir() / ('%s.json' % bid)


def load(bid):
    return json.loads(path(bid).read_text())


def all_batches():
    d = records_dir()
    return [json.loads(p.read_text()) for p in sorted(d.glob('b*.json'))] if d.exists() else []


def _event(kind, **f):
    core.event(records_dir() / 'events.jsonl', 'batch', kind, **f)


def stamp():
    return core.stamp(records_dir() / 'events.jsonl')


# ---------------------------------------------------------------- each Studio's side

def _q(v):
    return quote(json.dumps(v, separators=(',', ':'), ensure_ascii=False))


class Maps:
    """A map decision (look, water_tone, fx_…): subject = the map number, key = the decision."""
    @staticmethod
    def current(e):
        import mapstudio as ms
        return ms.record(int(e['subject']))['decisions'].get(e['key'])

    @staticmethod
    def item(e):
        return items.ident('map', int(e['subject']))

    @staticmethod
    def pics(e):
        m = int(e['subject'])
        ti = 'maps/api/maps/%d/img/ti/0.png?units=0' % m
        if e['key'] == 'look' and isinstance(e.get('value'), dict):
            ti += '&look=' + _q(e['value'])
        return 'maps/api/maps/%d/img/ps1/0.png?units=0' % m, ti

    @staticmethod
    def approve(e):
        import mapstudio as ms
        ms.set_state(int(e['subject']), e['key'], 'approved', 'user')

    @staticmethod
    def reject(e):
        import mapstudio as ms
        ms.set_state(int(e['subject']), e['key'], 'rejected', 'user')


class Scenes:
    """A scene decision (view, trim, frame, staging, …): subject = the scene id."""
    @staticmethod
    def current(e):
        import scenestudio as sc
        return sc.record(e['subject'])['decisions'].get(e['key'])

    @staticmethod
    def item(e):
        return items.ident('scene', e['subject'])

    @staticmethod
    def pics(e):
        import scenestudio as sc
        s = e['subject']
        v = e.get('value')
        rot = v if e['key'] == 'view' and isinstance(v, int) else (sc.value(s, 'view') or 0)
        ti = 'scenes/api/scenes/%s/view/ti/%d.png' % (s, rot)
        if e['key'] == 'trim' and isinstance(v, dict):
            ti += '?trim=' + _q(v)
        return 'scenes/api/scenes/%s/view/ps1/%d.png' % (s, rot), ti

    @staticmethod
    def approve(e):
        import scenestudio as sc
        sc.set_state(e['subject'], e['key'], 'approved', 'user')

    @staticmethod
    def reject(e):
        import scenestudio as sc
        sc.set_state(e['subject'], e['key'], 'rejected', 'user')


class Sprites:
    """A person's proposal: key 'pose:PID' / 'costume:PID' (a verdict, kept|dropped),
    'anim:AKEY' (an animation's verdict, value {verdict, poses, elsewhere}) or 'look' (value:
    the look's knobs). Rejecting a kept/dropped verdict is the user's other verdict; rejecting
    a look drops the proposal."""
    @staticmethod
    def _slot(rec, key):
        kind, _, k = key.partition(':')
        if kind == 'look':
            return rec.get('look_claude') or rec.get('look')
        part = dict(pose='poses', costume='costumes', anim='anims')[kind]
        return (rec.get(part) or {}).get(k, {}).get('verdict') if kind != 'anim' else (rec.get(part) or {}).get(k)

    @classmethod
    def current(cls, e):
        import spritestudio as ss
        d = cls._slot(ss.record(e['subject']), e['key'])
        if d is None:
            return None
        if e['key'] == 'look':
            looks = ss.record(e['subject'])
            return dict(d, state='proposed' if 'look_claude' in looks else d.get('state'))
        if e['key'].startswith('anim:'):
            return dict(d, value=d.get('value') or d.get('verdict'))
        return d

    @staticmethod
    def item(e):
        kind, _, k = e['key'].partition(':')
        return items.ident(dict(pose='pose', costume='pose', anim='anim', look='char')[kind],
                           *([e['subject'], k] if k else [e['subject']]))

    @staticmethod
    def pics(e):
        import spritestudio as ss
        s = e['subject']
        kind, _, k = e['key'].partition(':')
        if kind in ('pose', 'costume'):
            return ('sprites/api/characters/%s/ps1/%s.png' % (s, k), 'sprites/api/characters/%s/ti/%s.png' % (s, k))
        ps1 = 'sprites/api/thumbs/%s.png' % ss.person(s)['canonical']
        if kind == 'look':
            return ps1, 'sprites/api/characters/%s/look.png?look=%s' % (s, _q(e.get('value') or {}))
        p = (e.get('value') or {}).get('poses') or []
        return ps1, ('sprites/api/characters/%s/ti/%s.png' % (s, p[0][0] if isinstance(p[0], list) else p[0])) if p else ''

    @staticmethod
    def approve(e):
        import spritestudio as ss
        kind, _, k = e['key'].partition(':')
        if kind == 'look':
            ss.set_look(e['subject'], e['value'], by='user')
        elif kind == 'anim':
            v = e['value']
            ss.decide_anim(e['subject'], k, v['verdict'], v.get('poses') or [], v.get('elsewhere') or (), by='user')
        else:
            ss.approve(e['subject'], k, by='user', costume=kind == 'costume')

    @staticmethod
    def reject(e):
        import spritestudio as ss
        kind, _, k = e['key'].partition(':')
        if kind == 'look':
            ss.reject_look(e['subject'])
            return
        other = dict(kept='dropped', dropped='kept')
        if kind == 'anim':
            v = e['value']
            ss.decide_anim(e['subject'], k, other[v['verdict']], v.get('poses') or [], v.get('elsewhere') or (), by='user')
        else:
            ss.decide(e['subject'], k, other[e['value']], by='user', costume=kind == 'costume')


class Effects:
    """A combat effect's verdict: subject = the effect id (E025), key 'verdict'."""
    @staticmethod
    def current(e):
        import fxdecide
        return fxdecide.load(e['subject']).get('verdict')

    @staticmethod
    def item(e):
        return items.ident('fx', e['subject'])

    @staticmethod
    def pics(e):
        return 'effects/api/effects/%s/thumb.png' % e['subject'], ''

    @staticmethod
    def approve(e):
        import fxdecide
        fxdecide.approve(e['subject'], by='user')

    @staticmethod
    def reject(e):
        import fxdecide
        fxdecide.reject(e['subject'], by='user')


SIDE = dict(maps=Maps, scenes=Scenes, sprites=Sprites, effects=Effects)


def _value(d):
    return None if d is None else d.get('value')


def pending(e):
    """Why a batch item can no longer be judged ('' when it can): the proposal must still be
    there, still proposed, with the batch's value."""
    try:
        d = SIDE[e['studio']].current(e)
    except (KeyError, OSError, ValueError) as x:
        return 'introuvable (%s)' % x
    if not d or d.get('state') != 'proposed':
        return 'plus proposée (%s)' % ((d or {}).get('state') or 'aucune')
    v = _value(d)
    if e['key'].startswith('anim:'):
        v = d.get('value') or d.get('verdict')
        if isinstance(e['value'], dict):
            return '' if v == e['value'].get('verdict') else 'autre valeur'
    if e['key'] == 'look' and e['studio'] == 'sprites':
        return ''                       # the look is compared on its knobs below
    return '' if v == e['value'] else 'autre valeur'


# ---------------------------------------------------------------- making a batch

def entry(studio, subject, key, value, confidence='low', why='', **extra):
    """One proposal for a batch, with its id and its PS1 | TI pictures."""
    if studio not in SIDE:
        raise ValueError('studio: %s' % ', '.join(STUDIOS))
    if confidence not in ('high', 'medium', 'low'):
        raise ValueError('confidence: high, medium or low')
    e = dict(studio=studio, subject=str(subject), key=key, value=value, confidence=confidence, why=why, **extra)
    e['item'] = SIDE[studio].item(e)
    if 'ps1' not in e or 'ti' not in e:
        try:
            p, t = SIDE[studio].pics(e)
        except Exception:               # noqa: BLE001 -- a missing picture never stops a batch
            p, t = '', ''
        e.setdefault('ps1', p)
        e.setdefault('ti', t)
    return e


def draw(n_block, seed, frac=FRAC, minimum=MIN_SAMPLE):
    """The sample's indexes into the block, from the seed alone."""
    k = min(n_block, max(minimum, math.ceil(frac * n_block)))
    return sorted(random.Random(seed).sample(range(n_block), k))


def create(entries, title, author='claude', seed=None, frac=FRAC, minimum=MIN_SAMPLE):
    """A batch from proposals (entry()): the high-confidence ones make the block, the others
    are doubts. The sample is drawn from `seed` (a new one when None) and kept in the record."""
    entries = [dict(e) for e in entries]
    block = [i for i, e in enumerate(entries) if e['confidence'] == 'high']
    for i, e in enumerate(entries):
        e['part'] = 'block' if i in block else 'doubt'
    seed = random.SystemRandom().randrange(1, 10 ** 9) if seed is None else int(seed)
    with _lock:
        d = records_dir()
        d.mkdir(parents=True, exist_ok=True)
        n = 1 + max([int(p.stem[1:]) for p in d.glob('b[0-9]*.json')] + [0])
        rec = dict(schema=SCHEMA, id='b%03d' % n, title=title, author=author, at=core.now(), seed=seed,
                   frac=frac, min=minimum, items=entries, sample=[block[i] for i in draw(len(block), seed, frac, minimum)],
                   verdicts={}, state='sampling' if block else 'review')
        core.write_json(path(rec['id']), rec)
    _event('created', batch=rec['id'], items=len(entries), block=len(block), seed=seed, author=author)
    return rec


def replay(rec):
    """The sample drawn again from the record's seed: equal to rec['sample'] for a sound record."""
    block = [i for i, e in enumerate(rec['items']) if e['part'] == 'block']
    return [block[i] for i in draw(len(block), rec['seed'], rec['frac'], rec['min'])]


# fxfamily.propose's note on a member's inherited verdict: « famille F : hérite du verdict de EID »
FAMILY = re.compile(r'famille (\S+) : hérite du verdict de (\S+)')


def collect(studio, subject=None, confidence=None):
    """Every decision of a Studio still proposed, as batch entries. Their confidence: the
    `confidence` the proposer wrote in the decision, else `confidence(entry)` if given, else
    low (a doubt)."""
    out = []

    def add(s, key, d, **extra):
        e = entry(studio, s, key, d.get('value'), d.get('confidence') or 'low', d.get('note') or '', **extra)
        if confidence and not d.get('confidence'):
            e['confidence'] = confidence(e) or 'low'
        out.append(e)
    if studio in ('maps', 'scenes'):
        import mapstudio as ms
        import scenestudio as sc
        root = ms.RECORDS if studio == 'maps' else sc.RECORDS
        for p in sorted(root.glob('*.json')):
            if studio == 'maps' and not p.stem.isdigit() or subject is not None and p.stem.lstrip('0') != str(subject).lstrip('0'):
                continue
            rec = json.loads(p.read_text())
            for k, d in sorted((rec.get('decisions') or {}).items()):
                if d.get('state') == 'proposed':
                    add(int(p.stem) if studio == 'maps' else p.stem, k, d)
    elif studio == 'sprites':
        import spritestudio as ss
        for p in sorted(ss.RECORDS.glob('*.json')):
            if subject is not None and p.stem != subject:
                continue
            rec = json.loads(p.read_text())
            for part, kind in (('poses', 'pose'), ('costumes', 'costume')):
                for pid, slot in sorted((rec.get(part) or {}).items()):
                    v = slot.get('verdict')
                    if v and v.get('state') == 'proposed':
                        add(p.stem, '%s:%s' % (kind, pid), v)
            lk = rec.get('look_claude') or (rec.get('look') if (rec.get('look') or {}).get('state') == 'proposed' else None)
            if lk:
                add(p.stem, 'look', dict(lk, state='proposed'))
    elif studio == 'effects':
        import fxdecide
        for eid, rec in sorted(fxdecide.all_records().items()):
            v = rec.get('verdict')
            if v and v.get('state') == 'proposed' and (subject is None or eid == subject):
                fam = FAMILY.match(v.get('note') or '')
                add(eid, 'verdict', v, **(dict(family=fam[1], rep=fam[2]) if fam else {}))
    return out


def from_ledger(e):
    """A proposal's confidence when the decision ledger made it (its note starts with
    ledger.NOTE, DECISION_LEDGER.md): a map's look or key, a person's look, a scene's crop;
    a pose verdict the pack I allocator proposed (allocator.NOTE): high, low near the line;
    the prediction's confidence today, provided it still predicts the proposed value, else
    None (the decision's own, or low)."""
    import ledger
    import allocator
    if e['studio'] == 'sprites' and e['key'].startswith('pose:') and (e.get('why') or '').startswith(allocator.NOTE):
        try:
            return allocator.confidence(e['subject'], e['key'][5:])
        except Exception:               # noqa: BLE001  the poses not measured: low (a doubt)
            return None
    if not (e.get('why') or '').startswith(ledger.NOTE):
        return None
    try:
        if e['studio'] == 'sprites' and e['key'] == 'look':
            q = ledger.predict_sprite(e['subject'])
            return q['confidence'] if ledger._same(q['params'], e.get('value') or {}) else None
        if e['studio'] == 'scenes' and e['key'] in ('view', 'trim', 'frame'):
            q = ledger.predict_scene(e['subject'])
            return q['confidence'][e['key']] if ledger._same(q[e['key']], e.get('value')) else None
    except KeyError:                    # a person or a scene the Studios no longer know
        return None
    if e['studio'] != 'maps':
        return None
    m = int(e['subject'])
    if e['key'] == 'look':
        return ledger.predict_look(m)['confidence']
    if e['key'] in ledger.MAP_KEYS:
        q = ledger.predict_key('maps', e['key'], ledger.map_context(m))
        return q['confidence'] if ledger._same(q['value'], e.get('value')) else None
    return None


# ---------------------------------------------------------------- the user's verdicts

def _apply(rec, i, value, words, sample):
    import ledger
    e = rec['items'][i]
    why = pending(e)
    if why:
        return dict(value='skipped', why=why, at=core.now())
    tok = ledger.BATCH.set(rec['id'])
    try:
        getattr(SIDE[e['studio']], 'approve' if value == 'approve' else 'reject')(e)
    finally:
        ledger.BATCH.reset(tok)
    return dict(value=value, at=core.now(), words=words or '', sample=sample)


def _state(rec):
    block = [i for i, e in enumerate(rec['items']) if e['part'] == 'block']
    v = rec['verdicts']
    if any(v.get(str(i), {}).get('value') == 'reject' for i in rec['sample']):
        rec['state'] = 'review'
    elif rec.get('block'):
        rec['state'] = 'doubts'
    elif rec['sample'] and all(v.get(str(i), {}).get('value') in ('approve', 'skipped') for i in rec['sample']) \
            and any(v.get(str(i), {}).get('value') == 'approve' for i in rec['sample']):
        rec['state'] = 'open'
    elif not block:
        rec['state'] = 'review'
    if rec['state'] in ('review', 'doubts') and all(str(i) in v for i in range(len(rec['items']))):
        rec['state'] = 'closed'


def judge(bid, i, value, author='user', words=None):
    """One item judged by the user (a sample item, a doubt, or any item once the batch is in
    review): the Studio's own approve / reject, at once. Before the block goes, a block item
    may also be rejected alone (the user's exception): the block then goes without it."""
    if author != 'user':
        raise PermissionError('a batch verdict is the user\'s gesture')
    if value not in ('approve', 'reject'):
        raise ValueError('approve or reject')
    with _lock:
        rec = load(bid)
        i = int(i)
        e = rec['items'][i]
        if str(i) in rec['verdicts'] and rec['verdicts'][str(i)]['value'] != 'skipped':
            raise ValueError('%s #%d: already judged' % (bid, i))
        if e['part'] == 'block' and i not in rec['sample'] and rec['state'] not in ('review', 'doubts', 'closed') \
                and value != 'reject':
            raise ValueError('%s #%d: in the block, approved with it (rejected alone, or one by one once the '
                             'batch is in review)' % (bid, i))
        rec['verdicts'][str(i)] = _apply(rec, i, value, words, i in rec['sample'])
        _state(rec)
        core.write_json(path(bid), rec)
    _event('judged', batch=bid, index=i, item=e['item'], value=rec['verdicts'][str(i)]['value'], author=author)
    return rec


def approve_block(bid, author='user', words=None):
    """The rest of the block approved in one gesture of the user: only once every sample item
    is approved. Returns the record; rec['block'] says what was applied and what skipped."""
    if author != 'user':
        raise PermissionError('a batch approval is the user\'s gesture')
    with _lock:
        rec = load(bid)
        _state(rec)
        if rec['state'] != 'open':
            raise ValueError('%s: the block can go once its whole sample is approved (state %s)' % (bid, rec['state']))
        applied, skipped = [], []
        excepted = [i for i, e in enumerate(rec['items']) if e['part'] == 'block' and i not in rec['sample']
                    and rec['verdicts'].get(str(i), {}).get('value') == 'reject']
        for i, e in enumerate(rec['items']):
            if e['part'] != 'block' or str(i) in rec['verdicts']:
                continue
            r = rec['verdicts'][str(i)] = _apply(rec, i, 'approve', words, False)
            (skipped if r['value'] == 'skipped' else applied).append(i)
        rec['block'] = dict(at=core.now(), author=author, words=words or '', applied=applied, skipped=skipped,
                            excepted=excepted)
        _state(rec)
        core.write_json(path(bid), rec)
    _event('block', batch=bid, applied=len(applied), skipped=len(skipped), author=author)
    return rec


def studio_href(e):
    """The Studio page that opens a batch item, on the tab where it is corrected (a path on
    the hub). A correction made there leaves the batch's proposal no longer proposed or with
    another value: `pending` then says so and the block goes without it."""
    _, path = items.link(e['item'])
    k = e['key']
    tab = {'maps': 'look' if k == 'look' else 'fx' if k.startswith('fx') else 'dec',
           'scenes': 'map' if k in ('view', 'trim', 'frame') else None}.get(e['studio'])
    return path + ('&tab=' + tab if tab else '')


def views(e):
    """The detail's pictures: [{rot, ps1, ti, kept}]. A map's look or kept views: its four
    orientations; anything else: the card's own pair."""
    if e['studio'] == 'maps' and e['key'] in ('look', 'orientations', 'underside'):
        m = int(e['subject'])
        look = '&look=' + _q(e['value']) if e['key'] == 'look' and isinstance(e.get('value'), dict) else ''
        kept = e['value'] if e['key'] == 'orientations' and isinstance(e.get('value'), list) else [0, 1, 2, 3]
        return [dict(rot=r, ps1='maps/api/maps/%d/img/ps1/%d.png?units=0' % (m, r),
                     ti='maps/api/maps/%d/img/ti/%d.png?units=0%s' % (m, r, look), kept=r in kept) for r in range(4)]
    return [dict(rot=None, ps1=e.get('ps1') or '', ti=e.get('ti') or '', kept=True)]


_names = {}


def names(studio):
    """{subject: the name a person reads} of a Studio's catalogue, read once: a map's
    (catalog.json), a scene's place, a person's, an effect's (its plan name, else the first
    ability that plays it)."""
    if studio not in _names:
        if studio == 'maps':
            import catalog
            n = {'%03d' % r['map']: r['name'] for r in json.loads(catalog.CATALOG.read_text())['maps']}
        elif studio == 'scenes':
            import scenestudio as sc
            n = {r['scene']: r['name'] for r in sc.catalogue()}
        elif studio == 'sprites':
            import spritestudio as ss
            n = {p['key']: p['name'] for p in ss.persons()}
        else:
            import fxstudio as F
            t = F.disc_tables()
            n = {'E%03d' % e: t['names'][a] for a, e in reversed(list(enumerate(t['effect'][:len(t['names'])]))) if e >= 0}
            n.update({r['id']: r['name'] for r in F.catalogue(t)})
        _names[studio] = n
    return _names[studio]


def name(e):
    """The human name of an entry's subject ('Zirekile Falls' for map:083), '' if unknown."""
    s = e['subject']
    try:
        return names(e['studio']).get('%03d' % int(s) if e['studio'] == 'maps' else str(s), '')
    except Exception:                   # noqa: BLE001  a catalogue this tree has not built: no name
        return ''


def view(bid):
    """The record with each item's live state (`pending`: why it can no longer be judged),
    its Studio page (`href`), its detail's pictures (`views`) and its subject's name."""
    rec = load(bid)
    _state(rec)
    for e in rec['items']:
        e['now'] = pending(e)
        e['href'] = studio_href(e)
        e['views'] = views(e)
        e['name'] = name(e)
    rec['replay_ok'] = replay(rec) == rec['sample']
    return rec


def summary(rec):
    v = rec['verdicts']
    n = dict(block=sum(e['part'] == 'block' for e in rec['items']), doubt=sum(e['part'] == 'doubt' for e in rec['items']))
    return dict(id=rec['id'], title=rec['title'], at=rec['at'], state=rec['state'], seed=rec['seed'],
                items=len(rec['items']), judged=len(v), sample=len(rec['sample']), **n)
