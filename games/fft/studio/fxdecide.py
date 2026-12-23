"""E3 of the Effects Studio (EFFECT_STUDIO.md): notes, verdicts and variants per effect, and
which planned bank could cover each effect the plan does not rip.

Records: manifest/effects/<EID>.json (schema FFT_EFFECT_1), CHOICES ONLY, no disc bytes, so
the ISO extractor rebuilds whatever they decide (the user's rule, 2026-12-19):
  verdict   {value keep|variant|share|drop, state proposed|approved, by, at, note,
             variant (keep / variant: the export it means), share_with (share: the EID whose
             bank plays this effect)}
  variants  {name: {args, pool, by, at}}: the `effect_export.py` arguments of an export;
             its films live under x/studio/effects/EID/variants/NAME/
  notes     [{id, by, text, at, replies: [{by, text, at}], closed}]
Claude proposes, the user decides: a verdict by anyone but 'user' is 'proposed', the user's is
'approved'; `approve` turns a proposal into the user's. E5 (fxship.py) builds from approved
records only. Every act of the user's is a line of the decision ledger (ledger.py).

coverage() ranks, for every effect the game's abilities use and the plan does not rip
(393 on the disc, 86 in the plan), the planned banks that could play it: the decoded
likeness with the SHAPE first (a colour swap costs nothing in four greys) and a family hint
(Ether / Hi-Ether, Fire / Fire 3)."""
import json
import os
import re
import sys
import time
from pathlib import Path

import core
import fxstudio as F

SCHEMA = 'FFT_EFFECT_1'
VERDICTS = ('keep', 'variant', 'share', 'drop')
LABELS = dict(keep='garder', variant='variante', share='partager', drop='abandonner')
COVER_WEIGHTS = dict(shape=0.45, size=0.15, length=0.15, rhythm=0.15, colour=0.10)
FAMILY_BONUS = 0.05
COVER_MIN = 0.70             # below it a bank is not said to "cover" another effect (suggestions still listed)
TWIN_AT = 0.80               # near-identical planned effects (shape first): proposed as one bank


def records_dir():
    """manifest/effects/, or $FFT_EFFECT_SANDBOX/records (tests never touch the real one)."""
    sb = os.environ.get('FFT_EFFECT_SANDBOX')
    return Path(sb) / 'records' if sb else F.FFT / 'manifest/effects'


def _now():
    return time.strftime('%Y-%m-%dT%H:%M:%S')


def load(eid):
    p = records_dir() / ('%s.json' % eid)
    if p.exists():
        return json.loads(p.read_text())
    return dict(schema=SCHEMA, id=eid, verdict=None, variants={}, notes=[])


def save(rec):
    d = records_dir()
    d.mkdir(parents=True, exist_ok=True)
    p = d / ('%s.json' % rec['id'])
    tmp = p.with_suffix('.tmp')
    tmp.write_text(json.dumps(rec, indent=1, ensure_ascii=False) + '\n')
    tmp.replace(p)
    return rec


def all_records():
    d = records_dir()
    return {p.stem: json.loads(p.read_text()) for p in sorted(d.glob('E*.json'))} if d.exists() else {}


def _ledger(eid, act, chosen, prev, note):
    import ledger
    return ledger.safe(ledger.write, 'effects', eid, 'verdict', act, chosen,
                       previous={k: (prev or {}).get(k) for k in ('value', 'state', 'by')} if prev else None,
                       proposed_by=(prev or {}).get('by') if act == 'approve' else 'user', words=note)


def decide(eid, value, by='user', variant=None, share_with=None, note=None, confidence=None):
    """A verdict: the user's is approved at once, anyone else's is a proposal (with the
    proposer's `confidence`, high|medium|low, which the batch approval reads)."""
    if value not in VERDICTS:
        raise ValueError('verdict %r: one of %s' % (value, ', '.join(VERDICTS)))
    if value == 'share' and not share_with:
        raise ValueError('partager : avec quel effet (share_with) ?')
    if value == 'variant' and not variant:
        raise ValueError('variante : laquelle (variant) ?')
    rec = load(eid)
    if variant and variant not in rec['variants'] and variant != 'normale':
        raise ValueError('%s : pas de variante %r' % (eid, variant))
    prev = rec['verdict']
    v = dict(value=value, state='approved' if by == 'user' else 'proposed', by=by, at=_now(), note=note or '')
    if variant:
        v['variant'] = variant
    if share_with:
        v['share_with'] = share_with
    if confidence and by != 'user':
        v['confidence'] = confidence
    rec['verdict'] = v
    save(rec)
    if by == 'user':
        _ledger(eid, 'set', {k: v[k] for k in ('value', 'variant', 'share_with') if k in v}, prev, note)
    return v


def approve(eid, by='user'):
    """The user takes Claude's proposal as it is."""
    rec = load(eid)
    v = rec['verdict']
    if not v:
        raise ValueError('%s : aucune proposition à valider' % eid)
    if v['state'] == 'approved':
        return v
    prev = dict(v)
    v.update(state='approved', by=by, at=_now())
    save(rec)
    _ledger(eid, 'approve', {k: v[k] for k in ('value', 'variant', 'share_with') if k in v}, prev, None)
    return v


def reject(eid, by='user'):
    """The user turns down Claude's proposal: no verdict again (the batch's reject)."""
    rec = load(eid)
    v = rec['verdict']
    if not v or v['state'] != 'proposed':
        raise ValueError('%s : aucune proposition à refuser' % eid)
    rec['verdict'] = None
    save(rec)
    _ledger(eid, 'reject', None, v, None)
    return None


def annotate(eid, text, by='user', extra=None):
    """A note; `extra` is the shared Studio reporter's dict (kind, side, x, y, region,
    context: studio/reports.py), kept as it is."""
    rec = load(eid)
    nid = max([n['id'] for n in rec['notes']] or [0]) + 1
    note = dict(id=nid, by=by, text=text.strip(), at=_now(), replies=[], closed=False)
    if extra:
        note['report'] = extra
    rec['notes'].append(note)
    save(rec)
    return nid


def reply(eid, nid, text, by='claude', close=False):
    rec = load(eid)
    n = next((x for x in rec['notes'] if x['id'] == int(nid)), None)
    if n is None:
        raise ValueError('%s : pas de note #%s' % (eid, nid))
    n['replies'].append(dict(by=by, text=text.strip(), at=_now()))
    n['closed'] = bool(close)
    save(rec)
    return n


def waiting():
    """The notes whose last word is the user's: what Claude has to answer."""
    out = []
    for eid, rec in all_records().items():
        for n in rec['notes']:
            last = (n['replies'][-1]['by'] if n['replies'] else n['by'])
            if not n.get('closed') and last == 'user':
                out.append(dict(id=eid, note=n))
    return out


# --------------------------------------------------------------------------- variants

def variant_dir(eid, name):
    return F.film_dir(eid) / 'variants' / re.sub(r'[^\w.-]+', '_', name)


def add_variant(eid, name, args, pool='fx', by='claude'):
    """Record an export to try (`effect_export.py` arguments); `film_variant` films it."""
    if not re.fullmatch(r'[\w.-]{1,24}', name) or name in ('normale', 'livré'):
        raise ValueError('nom de variante %r : lettres, chiffres, . - _ (24 au plus)' % name)
    rec = load(eid)
    rec['variants'][name] = dict(args=list(args), pool=pool, by=by, at=_now())
    save(rec)
    return rec['variants'][name]


def settings_hash(eid, args, pool):
    """A variant's key: the effect, its export arguments, its pool's numbers and the
    exporter's version (effect_export.py and effect_review.py): equal keys film equal frames."""
    import hashlib
    tools = F.FFT / 'tools'
    ver = hashlib.sha1(b''.join((tools / n).read_bytes() for n in ('effect_export.py', 'effect_review.py'))).hexdigest()
    pool = json.loads(F.SHIPPED.read_text())['pools'].get(pool, pool)
    return hashlib.sha1(json.dumps([eid, list(args), pool, ver]).encode()).hexdigest()[:16]


def _filmed_with(eid, h):
    """A variant of eid already filmed with these settings (its dir), or None."""
    for root in (F.film_dir(eid) / 'variants', F.film_dir(eid) / 'combos'):   # combos: fxlayers.combos
        for mp in sorted(root.glob('*/meta.json')) if root.exists() else ():
            try:
                m = json.loads(mp.read_text())
            except ValueError:                           # another variant being filmed this instant
                continue
            if m.get('hash') == h and (mp.parent / 'ti.fxa').exists():
                return mp.parent
    return None


_web = []                                              # [queue]: the web's files, written behind


def web_later(fn):
    """fn() in the one writer thread (the web's PNGs and GIF of a variant)."""
    import queue
    import threading
    if not _web:
        q = queue.Queue()

        def work():
            while True:
                f = q.get()
                try:
                    f()
                except Exception as x:                 # noqa: BLE001
                    print('web: %s' % x, file=sys.stderr)
                finally:
                    q.task_done()
        threading.Thread(target=work, daemon=True).start()
        _web.append(q)
        import atexit
        atexit.register(web_wait)                      # a CLI run ends with its files written
    _web[0].put(fn)


def web_wait():
    """Until every web file queued is written."""
    if _web:
        _web[0].join()


def film_variant(eid, name, rows=None, log=print):
    """The TI side of one variant on the same battle carrier as the effect's film: its frames,
    meta.json, the console's ti.fxa and a GIF for the web. The PS1 side is the effect's own.
    Settings already filmed (settings_hash, any variant of the effect) are served again. The
    web's frames and GIF are written behind (web_later: 1.6 s of Fire 2's Ton), after the
    console's ti.fxa is pushed."""
    import fxtiles
    import shutil
    rec = load(eid)
    v = rec['variants'][name]
    d = variant_dir(eid, name)
    h = settings_hash(eid, v['args'], v['pool'])
    same = _filmed_with(eid, h)
    if same:
        if same != d:
            web_wait()                                   # a variant's frames still being written
            shutil.rmtree(d, ignore_errors=True)
            shutil.copytree(same, d)
            m = json.loads((d / 'meta.json').read_text())
            m['name'] = name
            (d / 'meta.json').write_text(json.dumps(m, indent=1))
        log('%s variante %s : déjà filmée (%s), servie sans refilmer' % (eid, name, same.name))
        return json.loads((d / 'meta.json').read_text())
    rows = rows or F.catalogue()
    r = next(x for x in rows if x['id'] == eid)
    ti, meta = F._ti(r, log, args=v['args'], pool=v['pool'], variant=name)
    meta.pop('kept', None)
    shutil.rmtree(d, ignore_errors=True)
    (d / 'ti').mkdir(parents=True)
    ticks, images = meta['ticks'], meta['images']
    meta.update(name=name, pool=v['pool'], hash=h, ti_frames=len(ti), ti_s=round(len(ti) / F.TI_FPS, 2),
                fps_ti=round(30.0 * images / ticks, 1) if ticks else 0)
    core.write_json(d / 'meta.json', meta)              # atomic: the other workers read it (_filmed_with)
    if ti:
        (d / 'ti.fxa').write_bytes(fxtiles.encode([F.ti_levels(im) for im in ti], 33, at=(28, 21)))

    def web(d=d, ti=ti):
        for i, im in enumerate(ti):
            im.save(d / 'ti' / ('t%03d.png' % i))
        if ti:
            big = [im.resize((im.width * 2, im.height * 2)) for im in ti]
            for k, im in enumerate(big):
                im.putpixel((0, 0), (k & 1, 0, 0))               # PIL drops equal frames
            big[0].save(d / 'ti.gif', save_all=True, append_images=big[1:], duration=33, loop=0)
    web_later(web)
    log('%s variante %s : %d o, %d images, %.1f fps' % (eid, name, meta['bytes'], images, meta['fps_ti']))
    return meta


def variants(eid):
    """The effect's own export ('normale' or 'livré', its film) and every recorded variant
    with its film's figures when it has been filmed."""
    out = []
    f = F.film_state(eid)
    if f:
        out.append(dict(name='normale' if f.get('variant', '').startswith('candidat') else f.get('variant', 'normale'),
                        args=f.get('args', []), bytes=f.get('bytes'), images=f.get('images'),
                        fps_ti=f.get('fps_ti'), ti_s=f.get('ti_s'), filmed=True, own=True, light=F.light(f)))
    for name, v in load(eid)['variants'].items():
        mp = variant_dir(eid, name) / 'meta.json'
        m = json.loads(mp.read_text()) if mp.exists() else {}
        out.append(dict(name=name, args=v['args'], pool=v['pool'], by=v['by'], bytes=m.get('bytes'),
                        images=m.get('images'), fps_ti=m.get('fps_ti'), ti_s=m.get('ti_s'),
                        filmed=bool(m), own=False, cycles=m.get('cycles'), light=F.light(m) if m else None))
    return out


# --------------------------------------------------------------------------- requests to Claude

def ask(eid, what='variants', by='user'):
    """A client's request to the open Claude session (point 7: « Rendus par Claude »), in the
    record's `asks` (core.ask_add: the same one twice while it waits is one). No API call:
    `fft-studio asks --watch` shows it, Claude answers with `fft-effects claude-variants`."""
    import core
    rec = load(eid)
    x, added = core.ask_add(rec.setdefault('asks', []), what, None, by)
    if added:
        save(rec)
    return x


def ask_start(eid, what='variants'):
    """Claude has taken the request: the console says « Claude y travaille »."""
    rec = load(eid)
    n = 0
    for x in rec.get('asks', []):
        if x['state'] == 'pending' and x['what'] == what:
            x['state'] = 'working'
            n += 1
    if n:
        save(rec)
    return n


def ask_state(eid, what='variants'):
    """The last such request's state (pending, working, done), '' none: ID.txt's line 19."""
    xs = [x for x in load(eid).get('asks', []) if x['what'] == what]
    return xs[-1]['state'] if xs else ''


def ask_done(eid, what=None, ident=None, by='claude'):
    import core
    rec = load(eid)
    n = core.ask_close(rec.get('asks', []), what, None, ident, by)
    if n:
        save(rec)
    return n


def asks(pending=True):
    """[(eid, ask)] over the effect records, oldest first."""
    out = [(rec['id'], x) for rec in all_records().values() for x in rec.get('asks', [])
           if not pending or x['state'] == 'pending']
    return sorted(out, key=lambda r: r[1]['at'])


def kept_variant(eid, frames, by='user', log=print):
    """The console's « Images gardées »: a variant of the effect's own export (its arguments
    and pool, from images.json) with `--frames` (the source images kept), recorded and filmed.
    Returns its name."""
    k = json.loads((F.film_dir(eid) / 'images.json').read_text())
    keep = [int(v) for v in str(frames).split(',') if v.strip().isdigit()]
    if not keep:
        raise ValueError('%s : aucune image gardée' % eid)
    name = 'images-%d' % len(keep)
    add_variant(eid, name, list(k['args']) + ['--frames', ','.join(map(str, keep))], k['pool'], by=by)
    film_variant(eid, name, log=log)
    return name


def claude_variants(eid, sets, workers=3, log=print):
    """Claude's answer to a « Rendus par Claude »: sets [(name, args, pool)], recorded by
    Claude and filmed at most `workers` at once (settings already filmed are served again),
    then the request closed. Returns {name: meta or the error}."""
    from concurrent.futures import ThreadPoolExecutor
    ask_start(eid)
    for name, args, pool in sets:
        add_variant(eid, name, args, pool, by='claude')
    rows = F.catalogue()

    def one(name):
        try:
            return name, film_variant(eid, name, rows, log)
        except (Exception, SystemExit) as e:
            return name, dict(error=str(e).strip().splitlines()[-1][:200] if str(e).strip() else type(e).__name__)
    with ThreadPoolExecutor(max(1, min(workers, len(sets)))) as ex:
        out = dict(ex.map(one, [s[0] for s in sets]))
    ask_done(eid, 'variants')
    return out


# --------------------------------------------------------------------------- coverage

def family(name):
    """Ether / Hi-Ether, Fire / Fire 3, Potion / X-Potion: the same line of abilities."""
    n = re.sub(r'^(Hi-|X-|Mega )', '', name or '')
    return re.sub(r'\s*\d+$', '', n).strip().lower()


def cover_score(fa, fb):
    """The likeness of E2 re-weighted for a bank that PLAYS another effect: the silhouette
    first, the colours last (a palette swap is free in four greys)."""
    _, parts = F.likeness(fa, fb)
    return round(sum(COVER_WEIGHTS[k] * v for k, v in parts.items()), 3), parts


def _why(parts, same_family):
    w = []
    if same_family:
        w.append('même famille')
    w.append('même silhouette' if parts['shape'] >= 0.85 else 'silhouette proche' if parts['shape'] >= 0.7
             else 'silhouette différente')
    if parts['colour'] < 0.6:
        w.append('autre couleur (recoloriable)')
    if parts['size'] < 0.6:
        w.append('taille différente')
    if parts['length'] < 0.6:
        w.append('durée différente')
    return ', '.join(w)


def coverage(refresh=False, workers=None, log=print):
    """For every effect the abilities use and the plan does not rip, the three planned banks
    that come closest (cover_score + FAMILY_BONUS), written to x/studio/effects/coverage.json.
    The decoded renders are cached per effect (3-40 s each, the first run ~1 h at 8 workers)."""
    from concurrent.futures import ThreadPoolExecutor
    out = F.OUT / 'coverage.json'
    if out.exists() and not refresh:
        return json.loads(out.read_text())
    t = F.disc_tables()
    rows = F.catalogue(t)
    planned = {r['effect']: r for r in rows if r['effect'] is not None and r['duplicate_of'] is None}
    users = {}
    for a, e in enumerate(t['effect']):
        if e >= 0 and t['names'][a]:
            users.setdefault(e, []).append(t['names'][a])
    todo = sorted(set(users) - set(planned))

    def feat(e):
        try:
            return e, F.features('E%03d' % e, e)
        except (Exception, SystemExit):
            return e, None
    # Only the small summaries stay here (features.json, a few hundred numbers each); the
    # renders are subprocesses under their own memory ceiling (F.decoded).
    with ThreadPoolExecutor(min(workers or F.HEAVY_WORKERS, F.HEAVY_WORKERS)) as ex:
        feats = dict(ex.map(feat, sorted(set(planned) | set(todo))))
    fam = {e: {family(n) for n in [r['name']] + r.get('plays', [])} for e, r in planned.items()}
    effects = []
    for e in todo:
        fe = feats.get(e)
        entry = dict(effect=e, id='E%03d' % e, abilities=users[e], suggest=[], decoded=fe is not None)
        if fe:
            mine = {family(n) for n in users[e]}
            cands = []
            for pe, r in planned.items():
                fp = feats.get(pe)
                if not fp:
                    continue
                sc, parts = cover_score(fe, fp)
                same = bool(mine & fam[pe])
                cands.append(dict(id=r['id'], name=r['name'], score=round(min(1.0, sc + FAMILY_BONUS * same), 3),
                                  parts={k: round(v, 2) for k, v in parts.items()}, why=_why(parts, same),
                                  shipped=bool(r['shipped'])))
            entry['suggest'] = sorted(cands, key=lambda c: -c['score'])[:3]
        effects.append(entry)
    effects.sort(key=lambda x: -(x['suggest'][0]['score'] if x['suggest'] else 0))
    res = dict(weights=COVER_WEIGHTS, family_bonus=FAMILY_BONUS, planned=len(planned), effects=effects,
               at=_now())
    out.write_text(json.dumps(res, indent=1, ensure_ascii=False))
    log('couverture : %d effets hors plan, %d décodés' % (len(effects), sum(x['decoded'] for x in effects)))
    return res


def covers(rows=None):
    """{planned EID: [(uncovered EID, its first ability, score)]}: what each bank could also
    play, for the detail page and the console."""
    p = F.OUT / 'coverage.json'
    if not p.exists():
        return {}
    out = {}
    for x in json.loads(p.read_text())['effects']:
        if x['suggest'] and x['suggest'][0]['score'] >= COVER_MIN:
            s = x['suggest'][0]
            out.setdefault(s['id'], []).append((x['id'], x['abilities'][0], s['score']))
    for v in out.values():
        v.sort(key=lambda y: -y[2])
    return out


def enrich(rows):
    """The catalogue's rows with what E3-E5 add: the verdict, the open notes, the variants,
    the 68000 figures and the uncovered effects this bank could play."""
    import fxcycles
    recs = all_records()
    cov = covers()
    for r in rows:
        rec = recs.get(r['id']) or {}
        r['verdict'] = rec.get('verdict')
        notes = rec.get('notes', [])
        r['notes_n'] = len(notes)
        r['notes_open'] = sum(1 for n in notes if not n.get('closed')
                              and (n['replies'][-1]['by'] if n['replies'] else n['by']) == 'user')
        r['variants_n'] = len(rec.get('variants', {}))
        r['cycles'] = fxcycles.state(r['id'])
        r['covers'] = [dict(id=i, name=n, score=s) for i, n, s in cov.get(r['id'], [])]
        if rec.get('category'):                        # the user's category wins over the plan's
            import fxcatalog
            r['category'] = rec['category']['value']
            r['category_label'] = fxcatalog.labels()[r['category']]
    return rows


def detail(eid):
    """One effect's E3-E5 page: its record, its variants, its 68000 figures, what it covers
    and what E5 would write (a plan, nothing written)."""
    import fxcycles
    import fxship
    p = F.OUT / 'coverage.json'
    cov = json.loads(p.read_text()) if p.exists() else dict(effects=[])
    me = next((x for x in cov['effects'] if x['id'] == eid), None)
    try:
        ship = fxship.plan(eid)
    except Exception as e:                                 # noqa: BLE001 -- shown, not raised
        ship = dict(refused='%s: %s' % (type(e).__name__, e))
    import fxlayers
    return dict(record=load(eid), variants=variants(eid), cycles=fxcycles.state(eid), layers=fxlayers.web_rows(eid),
                covers=[dict(id=i, name=n, score=s) for i, n, s in covers().get(eid, [])],
                covered_by=me['suggest'] if me else None, ship=ship)


def console_variants(eid, top=4):
    """The console's view of the variants: ID.txt's line 17 "name|light|bytes|fps|peak;..." (the
    filmed ones, at most `top`, the last made first; peak: the 68000's cycles, '' until
    fxcycles has measured it) and their films {name: ti.fxa bytes}."""
    vs = [v for v in variants(eid) if not v['own'] and v['filmed']][::-1][:top]
    line = ';'.join('%s|%s|%d|%.1f|%s' % (re.sub(r'[^\w.-]+', '_', v['name']), (v['light'] or {}).get('color', '-')[0],
                                          v['bytes'] or 0, v['fps_ti'] or 0, (v['cycles'] or {}).get('peak') or '')
                    for v in vs)
    films = {}
    for v in vs:
        f = variant_dir(eid, v['name']) / 'ti.fxa'
        if f.exists():
            films[re.sub(r'[^\w.-]+', '_', v['name'])] = f.read_bytes()
    return line, films


def console_lines(r):
    """ID.txt's lines 11-15 for the console (E3-E4): the verdict, the last note and its
    answer, what this bank could also play, the 68000's peak, and the effect to share with
    (id|name: the measured group's representative, else the nearest)."""
    v = r.get('verdict')
    vt = '' if not v else '%s%s · %s' % (LABELS[v['value']].capitalize(),
                                         ' ' + v.get('share_with', v.get('variant', '')) if v['value'] in
                                         ('share', 'variant') else '',
                                         'validé' if v['state'] == 'approved' else 'proposé par Claude')
    rec = load(r['id'])
    nt = ''
    if rec['notes']:
        n = rec['notes'][-1]
        nt = '%s : %s' % ('Toi' if n['by'] == 'user' else 'Claude', n['text'])
        if n['replies']:
            nt += ' -> %s' % n['replies'][-1]['text']
    cv = ', '.join('%s %.2f' % (c['name'], c['score']) for c in r.get('covers', [])[:4])
    c = r.get('cycles')
    ct = '' if not c else '68000 : pic %dk / %dk (%s)' % (c['peak'] // 1000, 310, c['variant'])
    g = r.get('group')
    share = ''
    if g and g['rep'] != r['id']:
        share = '%s\t%s' % (g['rep'], g['label'].split(' : ', 1)[-1])
    elif r.get('near'):
        share = '%s\t%s' % (r['near'][0]['id'], r['near'][0]['name'])
    return ''.join(' '.join(str(x).split())[:95] + '\n' for x in (vt, nt, cv, ct, share.replace('\t', '|')))


def twins(at=TWIN_AT, rows=None):
    """Near-identical effects INSIDE the plan, measured shape first (cover_score: a colour
    swap is free in four greys), grouped by average link at `at`. Each group of two or
    more gets a representative: the shipped one, else the smallest TI bank (filmed), else
    the lowest id. Goblin Punch / Poison Nail is the kind of pair this finds, which the
    colour-heavy E2 groups split."""
    rows = rows or F.catalogue()
    planned = {r['id']: r for r in rows if r['effect'] is not None and r['duplicate_of'] is None}
    feats = {}
    for k, r in planned.items():
        try:
            f = F.features(k, r['effect'])
        except (Exception, SystemExit):
            f = None
        if f:
            feats[k] = f
    ids = sorted(feats)
    score = {}
    for i, a in enumerate(ids):
        for b in ids[i + 1:]:
            sc, _ = cover_score(feats[a], feats[b])
            same = bool({family(n) for n in planned[a]['plays'] + [planned[a]['name']]} &
                        {family(n) for n in planned[b]['plays'] + [planned[b]['name']]})
            score[a, b] = score[b, a] = min(1.0, sc + FAMILY_BONUS * same)
    out = []
    for g in F.cluster(ids, score, at):
        if len(g) < 2:
            continue
        def rank(k):
            r = planned[k]
            return (0 if r['shipped'] else 1, (r['film'] or {}).get('bytes') or 10 ** 6, k)
        rep_ = min(g, key=rank)
        out.append(dict(rep=rep_, members=[dict(id=k, name=planned[k]['name'],
                                                score=1.0 if k == rep_ else round(score[k, rep_], 3),
                                                why='' if k == rep_ else _why(cover_score(feats[k], feats[rep_])[1], False))
                                           for k in sorted(g, key=rank)]))
    out.sort(key=lambda x: -len(x['members']))
    return out


def propose_twins(at=TWIN_AT, log=print):
    """Claude's proposals from twins(): every non-representative member 'share' with its
    representative, as a PROPOSAL (the user approves or not). A verdict the user already
    gave is never touched, nor an effect already shipped."""
    rows = F.catalogue()
    shipped = {r['id'] for r in rows if r['shipped']}
    native = {r['id'] for r in rows if r['shipped'] and r['shipped']['kind'] != 'bank'}
    made = []
    for g in twins(at, rows):
        if g['rep'] in native:                  # a recorded program plays one ability only
            continue
        for m in g['members']:
            k = m['id']
            if k == g['rep'] or k in shipped:
                continue
            v = load(k)['verdict']
            if v and v['by'] == 'user':
                continue
            decide(k, 'share', by='claude', share_with=g['rep'],
                   note='quasi identique à %s (%.2f, %s)' % (g['members'][0]['name'], m['score'], m['why']))
            made.append((k, g['rep'], m['score']))
            log('%s %-16s -> %s %s %.2f' % (k, m['name'], g['rep'], g['members'][0]['name'], m['score']))
    return made


def forgotten(top=15, t=None):
    """Effects the plan forgot that would be worth having: abilities of the disc whose effect
    is not planned and that no planned bank covers well (best below COVER_MIN), ranked by
    how many abilities play it and how many jobs hold them. A suggestion to the user, never
    a rip."""
    p = F.OUT / 'coverage.json'
    if not p.exists():
        return []
    t = t or F.disc_tables()
    ids = {n: a for a, n in enumerate(t['names']) if n}
    out = []
    for x in json.loads(p.read_text())['effects']:
        best = x['suggest'][0] if x['suggest'] else None
        if best and best['score'] >= COVER_MIN:
            continue
        jobs = sorted({j for n in x['abilities'] for j in t['jobs'].get(str(ids.get(n)), [])})
        out.append(dict(id=x['id'], abilities=x['abilities'], jobs=jobs, best=best,
                        weight=len(x['abilities']) + 2 * len(jobs),
                        why='%d aptitude(s)%s ; %s' % (len(x['abilities']),
                                                       ', métiers ' + ', '.join(jobs[:4]) if jobs else '',
                                                       'meilleure banque prévue %s %.2f : trop loin' % (best['name'], best['score'])
                                                       if best else 'non décodé')))
    out.sort(key=lambda y: -y['weight'])
    return out[:top]


def forgotten_rows(top=15):
    """forgotten() as catalogue-like rows for the console's list (tier 4, "Oublié"): a
    suggestion to read, nothing to film or play."""
    out = []
    for x in forgotten(top):
        out.append(dict(id=x['id'], tier=4, category_label='Oublié', name=x['abilities'][0], size=None,
                        film=None, kind=None, plays=x['abilities'], reuse=[], note=x['why'], group=None,
                        verdict=load(x['id'])['verdict'], notes_open=0, jobs=x['jobs'], monster=False, covers=[]))
    return out
