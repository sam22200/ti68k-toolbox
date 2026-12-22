"""The decision ledger (studio/DECISION_LEDGER.md): every choice the user makes in the FFT
Studios (maps, scenes, sprites, effects), one JSON line each in manifest/ledger.jsonl, and
what Claude learns from it: per decision key, the user's revealed preferences, a confidence,
and for a new subject the predicted choice with its evidence.

Writing: every Studio's decision path calls `write()`; only the user's acts are lines
(Claude's proposals appear as the `offered` / `previous` of the act that answers them), a
no-op (same value and state) writes nothing. The file is append-only and merged with git's
union driver (.gitattributes): lines from two branches both stay; readers sort by `at`.

Reading: `acts()` folds live tuning (the same subject and key set again within FOLD seconds)
into one act, the last value, with the number of moves in `trail`.

The hard rule stays: the ledger only ever produces PROPOSED decisions (`propose_map`);
approving or locking is the user's."""
import contextvars
import datetime
import json
import os
import subprocess
import sys
import threading
from pathlib import Path

FFT = Path(__file__).resolve().parents[1]
ROOT = FFT.parents[1]
SCHEMA = 'FFT_LEDGER_1'
REAL = FFT / 'manifest/ledger.jsonl'
LEDGER = None                   # a path set by a caller (tests); None: where() decides at each call
FOLD = 600                      # seconds: slider moves on one subject and key closer than this are one choice
WEAK = .25                      # a default or a proposal left in force at a ship: a quarter of a choice
NOTE = "Proposé d'après tes choix précédents"   # the prefix the clients show on a ledger proposal
VIA = contextvars.ContextVar('ledger_via', default='cli')   # web | 3ds | cli, set by the server / the sync
BATCH = contextvars.ContextVar('ledger_batch', default=None)  # the batch a verdict was given in (batch.py)
_lock = threading.Lock()
_build = None


def where():
    """Where the ledger is, decided at each call so a sandbox can never write the committed
    file: LEDGER if set, $FFT_LEDGER, a Studio sandbox's ledger.jsonl ($FFT_STUDIO_SANDBOX,
    $FFT_SPRITE_SANDBOX, $FFT_EFFECT_SANDBOX), beside the map records when a test moved them, else REAL."""
    if LEDGER:
        return Path(LEDGER)
    if os.environ.get('FFT_LEDGER'):
        return Path(os.environ['FFT_LEDGER'])
    for v in ('FFT_STUDIO_SANDBOX', 'FFT_SPRITE_SANDBOX', 'FFT_EFFECT_SANDBOX'):
        if os.environ.get(v):
            return Path(os.environ[v]) / 'ledger.jsonl'
    ms = sys.modules.get('mapstudio')
    if ms is not None and Path(ms.RECORDS).resolve() != (FFT / 'manifest/maps').resolve():
        return Path(ms.RECORDS).parent / 'ledger.jsonl'
    return REAL


def now():
    return datetime.datetime.now().astimezone().isoformat(timespec='seconds')


def build():
    """The tree the decision was made on: `git describe --always --dirty`, once per process."""
    global _build
    if _build is None:
        try:
            _build = subprocess.run(['git', 'describe', '--always', '--dirty'], cwd=FFT, capture_output=True,
                                    text=True, timeout=10).stdout.strip() or '?'
        except (OSError, subprocess.SubprocessError):
            _build = '?'
    return _build


def _same(a, b):
    return json.dumps(a, sort_keys=True, default=str) == json.dumps(b, sort_keys=True, default=str)


def write(studio, subject, key, act, chosen, author='user', offered=None, rejected=None, previous=None,
          proposed_by=None, words=None, context=None, at=None, source='live', trail=None):
    """One user act. chosen / offered[i]: {value, features?, name?, source?}; rejected:
    indexes into offered; previous: {value, state, author} of the decision before. Returns the
    line, or None (not the user's, or a no-op)."""
    if author != 'user':
        return None
    if act in ('set', 'pick') and previous and previous.get('state') in ('approved', 'locked') \
            and _same(previous.get('value'), (chosen or {}).get('value')):
        return None                                   # the 3DS re-asserting a value: nothing chosen
    line = dict(schema=SCHEMA, at=at or now(), build=build() if source == 'live' else None, studio=studio,
                subject=str(subject), key=key, act=act, chosen=chosen)
    for k, v in (('offered', offered), ('rejected', rejected), ('previous', previous), ('proposed_by', proposed_by),
                 ('words', words), ('context', context), ('trail', trail)):
        if v not in (None, [], {}, ''):
            line[k] = v
    line['via'] = VIA.get() if source == 'live' else None
    if BATCH.get() and source == 'live':
        line['batch'] = BATCH.get()
    line['source'] = source
    p = where()
    p.parent.mkdir(parents=True, exist_ok=True)
    with _lock, open(p, 'a') as f:
        f.write(json.dumps(line, ensure_ascii=False, sort_keys=False, default=str) + '\n')
    return line


def safe(fn, *a, **k):
    """A Studio's hook: the ledger never breaks a decision (a failure is printed, not raised)."""
    try:
        return fn(*a, **k)
    except Exception as e:                            # noqa: BLE001 -- the decision itself already landed
        print('ledger: %s: %s' % (type(e).__name__, e))
        return None


# ---------------------------------------------------------------- the Studios' hooks

def _author_kind(d):
    a = (d or {}).get('author') or ''
    if a == 'user':
        return 'user'
    if a in ('claude', 'auto'):
        return 'ledger' if (d.get('note') or '').startswith(NOTE) else a
    return 'default'


_cat = {}


def _catalogue():
    """{map: (catalogue entry, hand tags)}, re-read when catalog.json or notes.json changes."""
    import catalog
    key = tuple(f.stat().st_mtime_ns if f.exists() else 0 for f in (catalog.CATALOG, catalog.NOTES))
    if _cat.get('key') != key:
        notes = catalog.notes()
        _cat.update(key=key, maps={str(x['map']): (x, notes.get(str(x['map']), {}).get('tags', []))
                                   for x in catalog.built().get('maps', [])})
    return _cat['maps']


def map_context(m):
    """What the learner compares maps by: the catalogue's surfaces, kind, chapter and tags,
    and the record's indoor / water / weather / night. No pixels."""
    import mapstudio as ms
    e, hand = _catalogue().get(str(int(m)), ({}, []))
    tags = sorted(set(hand) | set(e.get('auto_tags', [])))
    out = dict(surfaces=e.get('surfaces') or {}, kind=e.get('kind'), chapter=e.get('chapter'), tags=tags)
    for k in ('indoor', 'water', 'weather', 'night'):
        out[k] = ms.decision(int(m), k)
    return out


def _look_offers(rec):
    return [dict(name=x['name'], value=x['params'], source='looks', author=x.get('author')) for x in rec.get('looks') or []]


def map_decided(m, key, value, prev, rec, act=None, offered=None, chosen_name=None, words=None):
    """mapstudio.decide by the user: a pick among the proposed looks or effect sets, a duel's
    winner, or a value set directly (replacing a proposal rejects it)."""
    import look
    rejected = None
    if offered is None and key == 'look':
        offers = _look_offers(rec)
        hit = [i for i, x in enumerate(offers) if look.normal(x['value']) == look.normal(value)]
        if hit:
            act, offered = act or 'pick', offers
            rejected = [i for i in range(len(offers)) if i != hit[0]]
            chosen_name = chosen_name or offers[hit[0]]['name']
    if offered is not None and rejected is None and chosen_name is not None:
        rejected = [i for i, x in enumerate(offered) if x.get('name') != chosen_name]
    if offered is None and (prev or {}).get('state') == 'proposed':   # a proposal overridden
        offered = [dict(value=prev.get('value'), source='proposal', author=prev.get('author'),
                        note=(prev.get('note') or '')[:200])]
        rejected = [0]
    chosen = dict(value=value, **(dict(name=chosen_name) if chosen_name else {}))
    by = 'user'
    if act and act != 'set' and offered:                 # who put the chosen option on the table
        x = next((o for o in offered if o.get('name') == chosen_name), {})
        by = 'ledger' if chosen_name == LOOK_NAME else (x.get('author') or 'claude')
    return write('maps', int(m), key, act or 'set', chosen, offered=offered, rejected=rejected,
                 previous={k: (prev or {}).get(k) for k in ('value', 'state', 'author')} if prev else None,
                 proposed_by=by, words=words, context=map_context(m))


def map_state(m, key, state, before, after):
    """mapstudio.set_state by the user: approve / lock (the value in force, chosen), reject
    (the proposal rejected, the earlier value back)."""
    if state == 'rejected':
        chosen = dict(value=after.get('value'))
        offered, rejected = [dict(value=before.get('value'), source='proposal', author=before.get('author'),
                                  note=(before.get('note') or '')[:200])], [0]
        by = before.get('author')
    else:
        if before.get('state') == state:
            return None
        chosen, offered, rejected, by = dict(value=after.get('value')), None, None, _author_kind(before)
    return write('maps', int(m), key, {'approved': 'approve', 'locked': 'lock', 'rejected': 'reject'}.get(state, state),
                 chosen, offered=offered, rejected=rejected, proposed_by=by,
                 previous=dict(value=before.get('value'), state=before.get('state'), author=before.get('author')),
                 words=before.get('note') if state != 'rejected' and by == 'ledger' else None,
                 context=map_context(m))


def map_undo(m, key, restored, undone):
    return write('maps', int(m), key, 'undo', dict(value=restored), offered=[dict(value=undone, source='undone')],
                 rejected=[0], context=map_context(m))


def sprite_verdict(person, pid, verdict, prev, costume, note, substitute, act=None):
    """A pose's (or a costume sheet's) verdict by the user: kept / dropped; Claude's
    proposal it confirms or overrides, and why Claude proposed it (the learner's bucket)."""
    pn = (prev or {}).get('note') or ''
    reason = ('costume' if costume else 'native30' if 'native30' in pn else
              'cluster' if (prev or {}).get('substitute') else 'converter' if prev and prev.get('value') == 'dropped'
              else 'other')
    proposed = prev and prev.get('state') == 'proposed' and prev.get('by') != 'user'
    overridden = proposed and prev.get('value') != verdict
    return write('sprites', '%s/%s' % (person, pid), 'costume' if costume else 'verdict', act or ('approve' if proposed and not overridden else 'set'),
                 dict(value=verdict, **(dict(substitute=substitute) if substitute else {})),
                 offered=[dict(value=prev.get('value'), source='proposal', author=prev.get('by'), note=pn[:200])]
                 if overridden else None, rejected=[0] if overridden else None,
                 proposed_by=prev.get('by') if proposed and not overridden else 'user',
                 previous={k: (prev or {}).get(k) for k in ('value', 'state', 'by')} if prev else None,
                 words=note, context=dict(reason=reason, person=person))


def duel_round(m, d, choice):
    """One blind-duel round: the two looks shown, the side voted ('=' a tie: no winner)."""
    r = d['rounds'][len(d['votes']) - 1]
    left, right = r['left'], (r['b'] if r['left'] == r['a'] else r['a'])
    offered = [dict(name=d['cands'][i]['name'], value=d['cands'][i]['params'], source='duel') for i in (left, right)]
    if choice == '=':
        return write('maps', int(m), 'look', 'duel-round', None, offered=offered, words='égalité',
                     context=dict(view=r['rot'], duel=d.get('id')))
    w = 0 if choice == 'L' else 1
    return write('maps', int(m), 'look', 'duel-round', offered[w], offered=offered, rejected=[1 - w],
                 context=dict(view=r['rot'], duel=d.get('id')))


def map_ship(m, rec, ok, words=None, act='ship', author='user'):
    """A delivery (or a rip state set to approved / shipped): every decision in force, with
    who set it, is the user's validation of the whole map: the defaults and proposals left
    in force are its weak yeses."""
    import mapstudio as ms
    snap = {k: dict(value=ms.decision(int(m), k), author=_author_kind(d)) for k, d in rec['decisions'].items()}
    return write('maps', int(m), 'ship', act, dict(value='ok' if ok else 'failed'), author=author, words=words,
                 context=dict(map_context(m), decisions=snap))


# ---------------------------------------------------------------- reading

def lines(path=None):
    p = Path(path) if path else where()
    out = []
    try:
        for raw in p.read_text().splitlines():
            if raw.strip():
                try:
                    out.append(json.loads(raw))
                except json.JSONDecodeError:
                    continue
    except FileNotFoundError:
        return []
    out.sort(key=lambda x: x.get('at') or '')
    return out


def _t(at):
    return datetime.datetime.fromisoformat(at).timestamp()


def acts(path=None):
    """The ledger with live tuning folded: a 'set' following a 'set' or 'pick' on the same
    subject and key within FOLD seconds replaces it; `trail` counts the moves, `first` keeps
    the value the tuning started from."""
    out, last = [], {}
    for x in lines(path):
        k = (x['studio'], x['subject'], x['key'])
        prev = last.get(k)
        if x['act'] == 'set' and prev is not None and prev['act'] in ('set', 'pick') \
                and _t(x['at']) - _t(prev['at']) <= FOLD:
            prev.setdefault('first', prev['chosen'])
            prev.update(at=x['at'], chosen=x['chosen'], trail=prev.get('trail', 1) + x.get('trail', 1))
            continue
        x = dict(x)
        out.append(x)
        last[k] = x
    return out


# ---------------------------------------------------------------- learning

GLOBAL_KNOBS = ('style', 'contrast', 'brightness', 'colour', 'matter', 'crisp', 'light', 'shadow', 'relight',
                'volumes', 'fold', 'seams', 'under', 'outline', 'features', 'percentiles', 'rim')
PER_MAP = ('offsets', 'elements', 'views', 'relight_view')   # tied to one map's palettes and views
TOL = dict(contrast=.1, brightness=.5, colour=.5, matter=.25, crisp=.25, light=.25, shadow=.25,
           relight=.25)                          # agreement: within this of the median (other knobs: equal)
HALF = .5                                        # a look on a map the user has not validated yet: half a choice
# a categorical key's choice depends on one context field (water_tone on the water detected...)
BUCKET = {('maps', 'water_tone'): 'water', ('maps', 'fx_base'): 'water', ('maps', 'fx_water'): 'water',
          ('maps', 'fx_weather'): 'weather', ('sprites', 'verdict'): 'reason'}
FINAL = ('set', 'pick', 'duel', 'approve', 'lock', 'reject', 'undo')   # acts that leave a value in force


def _num(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool)


def _key(v):
    return json.dumps(v, sort_keys=True, default=str)


def _valid_now(studio, key, value):
    """A value the Studio still offers (water_tone 'scales-light' was retired 2026-12-18)."""
    if studio == 'maps':
        import mapstudio as ms
        allowed = ms.DECISIONS.get(key)
        return not allowed or value in allowed
    return True


def finals(studio, key, path=None):
    """Per subject, the last value the user left in force for this key, with its act and
    weight: 1 an explicit act on a validated map (ripped, approved, shipped), HALF one on a
    map still in progress, WEAK a value someone else set left in force at a validation.
    Values the Studio no longer offers are skipped."""
    out = {}
    done = set()
    for x in acts(path):
        if x['studio'] == studio and (x['act'] in ('ship', 'validate') or
                                      (x['act'] == 'progress' and (x.get('chosen') or {}).get('value')
                                       in ('ripped', 'approved', 'shipped'))):
            done.add(x['subject'])
    for x in acts(path):
        if x['studio'] != studio:
            continue
        if x['key'] == key and x['act'] in FINAL and x.get('chosen') is not None:
            if not _valid_now(studio, key, x['chosen'].get('value')):
                continue
            out[x['subject']] = dict(value=x['chosen'].get('value'), at=x['at'], act=x['act'],
                                     weight=1.0 if studio != 'maps' or x['subject'] in done else HALF,
                                     context=x.get('context') or {}, words=x.get('words'))
        elif x['act'] in ('ship', 'validate') and (x.get('chosen') or {}).get('value') == 'ok':
            d = ((x.get('context') or {}).get('decisions') or {}).get(key)
            if d and x['subject'] not in out and _valid_now(studio, key, d.get('value')):   # user's: a choice
                user = d.get('author') == 'user'
                out[x['subject']] = dict(value=d.get('value'), at=x['at'], act='kept', weight=1.0 if user else WEAK,
                                         context=x.get('context') or {}, words=None)
    return out


def _level(n_explicit, agree, recent_contrary):
    if n_explicit >= 4 and agree >= .75 and not recent_contrary:
        return 'high'
    if n_explicit >= 2 and agree >= .6:
        return 'medium'
    return 'low'


def _consensus(vals, tol=None):
    """vals: [(value, weight, subject, at)] -> the consensus value, the weighted share that
    agrees with it, whether one of the last 10 subjects disagrees."""
    tot = sum(w for _, w, _, _ in vals)
    if not tot:
        return None, 0, False
    if all(_num(v) for v, _, _, _ in vals):
        s = sorted(vals, key=lambda t: t[0])
        acc, med = 0, s[-1][0]
        for v, w, _, _ in s:
            acc += w
            if acc >= tot / 2:
                med = v
                break
        ok = lambda v: abs(v - med) <= (tol or 0) + 1e-9   # noqa: E731
    else:
        cnt = {}
        for v, w, _, _ in vals:
            cnt[_key(v)] = cnt.get(_key(v), 0) + w
        best = max(cnt, key=cnt.get)
        med = json.loads(best)
        ok = lambda v: _key(v) == best                     # noqa: E731
    agree = sum(w for v, w, _, _ in vals if ok(v)) / tot
    recent = sorted(vals, key=lambda t: t[3])[-10:]
    return med, agree, any(w == 1 and not ok(v) for v, w, _, _ in recent)


def look_taste(path=None):
    """Per global look knob: the consensus over the maps' final looks, its confidence and
    the pairwise evidence (duel rounds, picks, rejected proposals, undos: does the chosen
    look have the higher value?)."""
    import look
    fin = finals('maps', 'look', path)
    out = {}
    for k in GLOBAL_KNOBS:
        vals = []
        for s, f in fin.items():
            try:
                p = look.normal(f['value'])
            except (ValueError, TypeError):
                continue
            if p.get('style') == 'bank':
                continue
            vals.append((p[k], f['weight'], s, f['at']))
        med, agree, contrary = _consensus(vals, TOL.get(k))
        n = sum(1 for _, w, _, _ in vals if w == 1)
        d = look.normal({})[k]
        moved = [v for v, w, _, _ in vals if w == 1 and _key(v) != _key(d)]
        out[k] = dict(value=med, agree=round(agree, 2), n=n, weak=len(vals) - n,
                      confidence=_level(n, agree, contrary), default=d,
                      maps={s: v for v, _, s, _ in vals}, higher_wins=0, lower_wins=0, moved=len(moved),
                      up=sum(1 for v in moved if _num(v) and _num(d) and v > d),
                      down=sum(1 for v in moved if _num(v) and _num(d) and v < d))
    for x in acts(path):                              # pairwise: chosen against each rejected offer
        if x['studio'] != 'maps' or x['key'] != 'look' or not x.get('rejected') or not x.get('chosen'):
            continue
        try:
            c = look.normal(x['chosen']['value'])
            for i in x['rejected']:
                r = look.normal(x['offered'][i]['value'])
                for k in GLOBAL_KNOBS:
                    if _num(c[k]) and _num(r[k]) and c[k] != r[k]:
                        out[k]['higher_wins' if c[k] > r[k] else 'lower_wins'] += 1
        except (ValueError, TypeError, IndexError, KeyError):
            continue
    return out


def key_taste(studio, key, path=None):
    """A categorical key: the user's value per bucket (BUCKET's context field, or 'tout'),
    with its confidence, and how Claude's proposals of each value fared."""
    fin = finals(studio, key, path)
    field = BUCKET.get((studio, key))
    groups = {}
    for s, f in fin.items():
        b = _key(f['context'].get(field)) if field else '"tout"'
        groups.setdefault(b, []).append((f['value'], f['weight'], s, f['at']))
    out = {}
    for b, vals in groups.items():
        med, agree, contrary = _consensus(vals)
        n = sum(1 for _, w, _, _ in vals if w == 1)
        out[json.loads(b) if b != 'null' else None] = dict(value=med, agree=round(agree, 2), n=n, weak=len(vals) - n,
                                                           confidence=_level(n, agree, contrary),
                                                           subjects={s: v for v, _, s, _ in vals})
    accepted = rejected = 0
    for x in acts(path):
        if x['studio'] == studio and x['key'] == key:
            if x['act'] in ('approve', 'lock') and x.get('proposed_by') in ('claude', 'auto', 'ledger'):
                accepted += 1
            if x['act'] == 'reject' or (x['act'] == 'set' and x.get('rejected')):
                rejected += 1
    return dict(field=field, buckets=out, proposals_accepted=accepted, proposals_rejected=rejected)


def keys(path=None):
    """Every (studio, key) the ledger holds choices for, with its number of acts (0: only
    the weak yeses of a validation's snapshot)."""
    out = {}
    for x in acts(path):
        if x['act'] in FINAL or x['act'] == 'duel-round':
            out[(x['studio'], x['key'])] = out.get((x['studio'], x['key']), 0) + 1
        elif x['act'] in ('ship', 'validate'):
            for k in ((x.get('context') or {}).get('decisions') or {}):
                out.setdefault((x['studio'], k), 0)
    return out


# ---------------------------------------------------------------- prediction

def _cos(a, b):
    ks = set(a) | set(b)
    na = sum(v * v for v in a.values()) ** .5
    nb = sum(v * v for v in b.values()) ** .5
    if not na or not nb:
        return 0.0
    return sum(a.get(k, 0) * b.get(k, 0) for k in ks) / (na * nb)


def likeness(ca, cb):
    """Two maps' resemblance, 0..1: their surfaces' mix (cosine), then indoor and kind."""
    s = .7 * _cos(ca.get('surfaces') or {}, cb.get('surfaces') or {})
    s += .2 * (bool(ca.get('indoor')) == bool(cb.get('indoor')))
    s += .1 * len(set(ca.get('tags') or []) & set(cb.get('tags') or [])) / max(1, len(set(ca.get('tags') or []) | set(cb.get('tags') or [])))
    return round(s, 3)


def predict_look(m, path=None):
    """The look the ledger predicts for map m: each knob of medium or high confidence at the
    median of the maps' final looks weighted by their likeness to m (the others stay C2's
    default). Returns {params, knobs, near, confidence}."""
    import look
    taste = look_taste(path)
    ctx = map_context(m)
    fin = finals('maps', 'look', path)
    near = sorted(((likeness(ctx, f['context']), s) for s, f in fin.items() if s != str(int(m))), reverse=True)
    sim = {s: w for w, s in near}
    params, knobs = {}, {}
    for k, t in taste.items():
        if t['confidence'] == 'low' or t['value'] is None:
            continue
        vals = [(v, (.2 + sim.get(s, 0)) * (fin[s]['weight'] if s in fin else 1), s, '') for s, v in t['maps'].items()
                if s != str(int(m))]
        v, agree, _ = _consensus(vals, TOL.get(k))
        if v is None:
            continue
        if _num(v) and _num(look.DEFAULT[k]):
            v = round(v * 4) / 4 if k not in ('volumes', 'fold', 'seams', 'under', 'features') else int(round(v))
        params[k] = v
        knobs[k] = dict(value=v, confidence=t['confidence'], agree=t['agree'], n=t['n'],
                        higher_wins=t['higher_wins'], lower_wins=t['lower_wins'])
    lv = [t['confidence'] for t in knobs.values()]
    conf = 'high' if lv and lv.count('high') >= len(lv) / 2 else 'medium' if lv else 'low'
    return dict(params={k: v for k, v in look.normal(params).items() if v != look.DEFAULT[k]}, knobs=knobs,
                near=near[:3], confidence=conf)


def _order(s):
    return (0, int(s)) if str(s).isdigit() else (1, str(s))


def predict_key(studio, key, subject_context, path=None):
    t = key_taste(studio, key, path)
    b = subject_context.get(t['field']) if t['field'] else 'tout'
    got = t['buckets'].get(b)
    if not got:
        return dict(value=None, confidence='low', why='aucun choix enregistré pour %s = %r' % (t['field'], b))
    return dict(value=got['value'], confidence=got['confidence'], agree=got['agree'], n=got['n'], weak=got['weak'],
                why='%s : %d choix validés + %d en cours ou laissés, cartes %s (%d %% d\'accord)' % (
                    _key(got['value']), got['n'], got['weak'], ', '.join(sorted(got['subjects'], key=_order)),
                    got['agree'] * 100))


def why_look(pred):
    """The evidence in one French line, for the decision note the clients show: the knobs
    the prediction moves off C2's default, then how many it keeps there."""
    import look
    base = look.normal({})
    parts, kept = [], 0
    for k, d in pred['knobs'].items():
        if _key(d['value']) == _key(base[k]):
            kept += 1
            continue
        s = '%s %s (%s, %d cartes, %d %%' % (k, _key(d['value']), {'high': 'sûr', 'medium': 'probable'}[d['confidence']],
                                             d['n'], d['agree'] * 100)
        if d['higher_wins'] + d['lower_wins']:
            s += ', plus %s gagne %d/%d' % ('haut' if d['higher_wins'] >= d['lower_wins'] else 'bas',
                                            max(d['higher_wins'], d['lower_wins']), d['higher_wins'] + d['lower_wins'])
        parts.append(s + ')')
    near = ', '.join('%s (%.2f)' % (s, w) for w, s in pred['near'])
    return '%s : %s ; %d autres réglages au C2 par défaut comme sur tes cartes ; cartes voisines %s' % (
        NOTE, '; '.join(parts) or 'le C2 par défaut', kept, near or 'aucune')


# ---------------------------------------------------------------- use: proposals

MAP_KEYS = ('water_tone', 'fx_base')
LOOK_NAME = 'Tes choix précédents'       # the ledger's look among the proposed looks     # the categorical map keys the ledger may propose today


def propose_map(m, author='claude', path=None, dry=False):
    """Map m's choices the ledger is confident about, as PROPOSED decisions (never approved):
    the look when its prediction is high or medium and differs from the look in force (also
    added first to the proposed looks), each MAP_KEYS key when high. A locked decision or one
    the user set is left alone. Returns what it proposed (dry: what it would)."""
    import look
    import mapstudio as ms
    rec = ms.record(int(m))
    out = []
    pred = predict_look(m, path)
    cur = rec['decisions'].get('look', {})
    now_look = look.normal(ms.decision(int(m), 'look'))
    params = look.normal(dict(pred['params'], **{k: now_look[k] for k in PER_MAP}))   # this map's own lighting kept
    params = {k: v for k, v in params.items() if v != look.DEFAULT[k]}
    if pred['confidence'] != 'low' and cur.get('state') != 'locked' and cur.get('author') != 'user' \
            and now_look.get('style') != 'bank' and look.normal(params) != now_look:
        note = why_look(pred)
        out.append(dict(key='look', value=params, confidence=pred['confidence'], note=note))
        if not dry:
            ms.decide(int(m), 'look', params, author, note=note)
            others = [dict(name=x['name'], params=x['params'], note=x.get('note', '')) for x in rec.get('looks') or []
                      if x['name'] != LOOK_NAME]
            look.propose(int(m), [dict(name=LOOK_NAME, params=params, note=note[:110])] + others, author)
    ctx = map_context(m)
    for k in MAP_KEYS:
        p = predict_key('maps', k, ctx, path)
        d = rec['decisions'].get(k, {})
        if p['confidence'] != 'high' or d.get('state') == 'locked' or d.get('author') == 'user' \
                or _same(p['value'], ms.decision(int(m), k)):
            continue
        note = '%s : %s' % (NOTE, p['why'])
        out.append(dict(key=k, value=p['value'], confidence=p['confidence'], note=note))
        if not dry:
            ms.decide(int(m), k, p['value'], author, note=note)
    return out


def rank_auto(m, ranked, path=None):
    """look.auto's grid: among the variants scored within AUTO_TIE of the best, the nearest
    to the predicted look first (the scores find candidates, the user's taste breaks ties)."""
    if not ranked:
        return ranked
    best = ranked[0]['scores']['score']
    near = [r for r in ranked if best - r['scores']['score'] <= AUTO_TIE]
    return rank_looks(m, near, path) + [r for r in ranked if r not in near]


AUTO_TIE = .01


def rank_looks(m, cands, path=None):
    """cands ([{params, ...}]) ordered by their distance to the predicted look, nearest
    first (stable: equal distances keep their order). No prediction: unchanged."""
    import look
    pred = predict_look(m, path)
    if not pred['knobs']:
        return list(cands)

    def dist(c):
        p = look.normal(c['params'])
        d = 0.0
        for k, kd in pred['knobs'].items():
            if _num(p[k]) and _num(kd['value']):
                d += abs(p[k] - kd['value']) / (TOL.get(k) or 1)
            else:
                d += _key(p[k]) != _key(kd['value'])
        return d
    return sorted(cands, key=dist)


def prepare(m, author='claude', run=True):
    """'Proposer + préparer' (user 2026-12-20): build and try map m with its PROPOSED
    decisions in force, apart from the approved build (x/studio/build-proposed,
    x/studio/trial-proposed), without touching the record's `built` / `trial` / rip state.
    The result goes to the record's `prepared` and to the proposals' notes."""
    import build
    import mapstudio as ms
    import trial
    rec = ms.record(int(m))
    props = {k: d['value'] for k, d in rec['decisions'].items() if d.get('state') == 'proposed'}
    if not props:
        raise ValueError('map %d: no proposed decision to prepare' % int(m))
    saved = build.OUT, trial.OUT
    token = ms.PROPOSED.set(True)
    try:
        build.OUT, trial.OUT = ms.WORK / 'build-proposed', ms.WORK / 'trial-proposed'
        res = trial.trial(int(m), author, run=run, record=False)
    finally:
        build.OUT, trial.OUT = saved
        ms.PROPOSED.reset(token)
    prep = dict(at=ms.now(), decisions=props, passed=res['passed'], headline=res.get('headline'),
                lines=res.get('lines'), depth=res.get('depth'), dir=res.get('dir'))
    with ms._lock:
        rec = ms.record(int(m))
        rec['prepared'] = prep
        for k in props:
            d = rec['decisions'][k]
            if d.get('state') == 'proposed':
                d['note'] = ((d.get('note') or '').split(' · préparé : ')[0] + ' · préparé : ' + (res.get('headline') or ''))
        ms.save(rec)
    ms.event('prepared', map=int(m), author=author, passed=res['passed'], keys=sorted(props))
    return prep


# ---------------------------------------------------------------- report

def report(path=None):
    """The CLI's preferences page, in French: per key, the value, the confidence, the evidence."""
    out = []
    ks = keys(path)
    n = len(lines(path))
    out.append('Ledger : %d lignes, %d choix après pliage (%s)' % (n, len(acts(path)), path or where()))
    if ('maps', 'look') in ks:
        out.append('\nCartes · look (%d actes)' % ks[('maps', 'look')])
        for k, t in look_taste(path).items():
            if t['n'] + t['weak'] == 0:
                continue
            pw = ''
            if t['higher_wins'] + t['lower_wins']:
                pw = '  duels/rejets : plus haut gagne %d, plus bas %d' % (t['higher_wins'], t['lower_wins'])
            mv = ''
            if t['moved']:
                mv = '  changé sur %d/%d validées' % (t['moved'], t['n'])
                if t['up'] + t['down']:
                    mv += ' (%d plus haut, %d plus bas)' % (t['up'], t['down'])
            out.append('  %-11s %-14s %-7s %d validées (+%d en cours/faibles), %3d %% d\'accord (défaut %s)%s%s'
                       % (k, _key(t['value'])[:14], t['confidence'], t['n'], t['weak'], t['agree'] * 100,
                          _key(t['default'])[:10], mv, pw))
    for (studio, key), cnt in sorted(ks.items()):
        if (studio, key) == ('maps', 'look'):
            continue
        t = key_taste(studio, key, path)
        out.append('\n%s · %s (%d actes ; propositions de Claude : %d acceptées, %d rejetées)'
                   % (studio, key, cnt, t['proposals_accepted'], t['proposals_rejected']))
        for b, g in t['buckets'].items():
            out.append('  %s%-16s -> %-18s %-7s %d (+%d faibles), %d %%'
                       % ('%s = ' % t['field'] if t['field'] else '', _key(b)[:16], _key(g['value'])[:18],
                          g['confidence'], g['n'], g['weak'], g['agree'] * 100))
    return '\n'.join(out)



# ---------------------------------------------------------------- backfill

def _ident(x):
    act = 'set' if x['act'] in ('duel', 'pick') else x['act']     # a backfilled set becomes a duel afterwards
    return (x['studio'], str(x['subject']), x['key'], act, x['at'], _key((x.get('chosen') or {}).get('value')))


def backfill(map_logs=(), scene_logs=(), records=True, dry=False, since=None):
    """The ledger filled from history: the map and scene Studios' event logs (decision,
    decision-state, undo, duel-won, progress, ship, notes, asks: the user's acts, the 3DS
    repeats dropped), then each map record's user decisions and validated maps that no log
    line covers. Idempotent: a line already in the ledger is not written twice. Contexts are
    today's (the catalogue and the record now). Not the user's, though signed 'user': what a
    pull from a console on this PC applied (127.0.0.1: Claude's QA in Azahar) and anything
    before `since` (ISO time: a smoke test). Returns the count per source."""
    import catalog
    import mapstudio as ms
    have = {_ident(x) for x in lines()}
    count = {}
    ctx = {}
    pending = []                                  # written at the end: a duel-won rewrites its decision first

    def put(src, studio, subject, key, act, chosen, **kw):
        if studio == 'maps' and 'context' not in kw:
            if subject not in ctx:
                try:
                    ctx[subject] = map_context(int(subject))
                except Exception:                 # noqa: BLE001 -- a map the catalogue does not know
                    ctx[subject] = {}
            kw['context'] = ctx[subject]
        x = dict(studio=studio, subject=str(subject), key=key, act=act, at=kw.pop('at'), chosen=chosen)
        if _ident(x) in have:
            return None
        have.add(_ident(x))
        count[src] = count.get(src, 0) + 1
        row = dict(kw, studio=studio, subject=str(subject), key=key, act=act, chosen=chosen, at=x['at'],
                   source='backfill:' + src)
        pending.append(row)
        return row

    for studio, logs, field in (('maps', map_logs, 'map'), ('scenes', scene_logs, 'scene')):
        for path in logs:
            parts = Path(path).resolve().parts
            src = '%s:%s' % (parts[parts.index('worktrees') + 1] if 'worktrees' in parts else 'main',
                             '/'.join(parts[-3:]))
            cur = {}                              # (subject, key) -> the stack of decision snapshots
            last = {}                             # (subject, key) -> the last line written
            evs = []
            for raw in Path(path).read_text().splitlines():
                try:
                    evs.append(json.loads(raw))
                except json.JSONDecodeError:
                    continue
            qa = {e.get('at') for e in evs if e.get('kind') == 'pull-3ds'
                  and str(e.get('host', '')).startswith(('127.', 'localhost'))}
            for e in evs:
                kind, s, k, at = e.get('kind'), e.get(field), e.get('key'), e.get('at')
                user = e.get('author') == 'user' and at not in qa and (since is None or at >= since)
                st = cur.setdefault((s, k), [])
                if kind == 'decision':
                    prev = st[-1] if st else None
                    snap = dict(value=e.get('value'), state=e.get('state') or ('approved' if user else 'proposed'),
                                author=e.get('author'))
                    if prev and prev['state'] == 'proposed':
                        st.pop()                  # a proposal replaced: its earlier value stays below
                    st.append(snap)
                    if not user or (prev and prev['state'] in ('approved', 'locked') and _same(prev['value'], snap['value'])):
                        continue
                    proposal = prev and prev['state'] == 'proposed'
                    last[(s, k)] = put(src, studio, s, k, 'set', dict(value=snap['value']), at=at,
                                       previous=prev, offered=[dict(value=prev['value'], source='proposal',
                                                                    author=prev['author'])] if proposal else None,
                                       rejected=[0] if proposal else None)
                elif kind == 'decision-state' and user and st:
                    state = e.get('state')
                    before = dict(st[-1])
                    if state == 'rejected':
                        st.pop()
                        after = st[-1] if st else dict(value=None)
                        put(src, studio, s, k, 'reject', dict(value=after.get('value')), at=at, previous=before,
                            offered=[dict(value=before['value'], source='proposal', author=before.get('author'))],
                            rejected=[0], proposed_by=before.get('author'))
                    elif before['state'] != state:
                        st[-1]['state'] = state
                        put(src, studio, s, k, 'approve' if state == 'approved' else 'lock', dict(value=before['value']),
                            at=at, previous=before, proposed_by=before.get('author') if before.get('author') != 'user' else 'user')
                elif kind == 'undo' and user:
                    undone = st[-1]['value'] if st else None
                    st.append(dict(value=e.get('value'), state='approved', author='user'))
                    put(src, studio, s, k, 'undo', dict(value=e.get('value')), at=at,
                        offered=[dict(value=undone, source='undone')], rejected=[0])
                elif kind == 'duel-won' and user:
                    x = last.get((s, 'look'))
                    if x is not None:              # the decision adopt() made just before: the duel's
                        x['act'], x['chosen']['name'] = 'duel', e.get('name')
                        x['words'] = 'duel à l\'aveugle, %g pts' % e.get('points', 0)
                elif kind == 'progress' and user and e.get('state') != e.get('before'):
                    put(src, studio, s, 'progress', 'progress', dict(value=e.get('state')), at=at,
                        previous=dict(value=e.get('before')), words=e.get('note') or None)
                elif kind == 'ship' and user and not e.get('failed'):
                    snap = {}                     # the record's decisions now, then what the log says then
                    if studio == 'maps' and ms.record_path(int(s)).exists():
                        snap = {kk: dict(value=d.get('value'), author=_author_kind(d))
                                for kk, d in json.loads(ms.record_path(int(s)).read_text())['decisions'].items()}
                    snap.update({kk: dict(value=v[-1]['value'], author=_author_kind(v[-1])) for (ss, kk), v in cur.items()
                                 if ss == s and v and kk})
                    put(src, studio, s, 'ship', 'ship', dict(value='ok'), at=at,
                        context=dict(map_context(int(s)), decisions=snap) if studio == 'maps' else dict(decisions=snap))
                elif kind in ('annotation', 'reply', 'note') and user and e.get('text'):
                    put(src, studio, s, 'note', 'note' if kind != 'reply' else 'reply', None, at=at, words=e['text'],
                        context=dict(id=e.get('id'), kind=e.get('note')))
                elif kind == 'ask' and user:
                    put(src, studio, s, 'ask', e.get('what') or 'ask', None, at=at, words=e.get('note'))
    if records:
        covered = {(x['subject'], x['key']) for x in lines() + pending if x['studio'] == 'maps'}
        prog = catalog.progress()
        for f in sorted(ms.RECORDS.glob('[0-9][0-9][0-9].json')):
            rec = json.loads(f.read_text())
            m = str(rec['map'])
            for k, d in rec['decisions'].items():
                if d.get('author') == 'user' and (m, k) not in covered and d.get('at'):
                    put('record', 'maps', m, k, 'set', dict(value=d.get('value')), at=d['at'], words=d.get('note') or None)
            p = prog.get(m, {})
            if p.get('state') in ('approved', 'shipped') and p.get('by') != 'seed' and (m, 'ship') not in covered:
                snap = {k: dict(value=d.get('value'), author=_author_kind(d)) for k, d in rec['decisions'].items()}
                put('record', 'maps', m, 'ship', 'ship' if p['state'] == 'shipped' else 'validate', dict(value='ok'),
                    at=p.get('at') or rec.get('created'), context=dict(map_context(int(m)), decisions=snap),
                    words=p.get('note') or None)
    if not dry:
        for row in sorted(pending, key=lambda r: r['at']):
            write(row.pop('studio'), row.pop('subject'), row.pop('key'), row.pop('act'), row.pop('chosen'), **row)
    return count
