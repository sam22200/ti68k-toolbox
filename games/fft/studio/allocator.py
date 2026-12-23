"""P1-M4: pack I's budget allocator for the scene poses (rip-tooling review P1, user 2026-12-22).

The decision is taken (user, 2026-12-22): about 3/4 of Chapter I's scene-only poses are cut
and the bytes they free stay in pack I's margin, nothing more for effects. This module ranks
those poses by value over cost and draws the cut line there; the user moves the line.

  rows(1)          every Chapter I scene-only pose (a scene plays it; no battle action, not
                   native30): person, group, measured bytes (the Sprite Studio's converter,
                   spritestudio.cost: LZSA1 + its offset), how often Chapter I's scenes play it
                   (appear) and in how many scenes. ~2.5 min, cached under WORK until a sprite
                   record or the converter changes.
  rank(rows)       value = appear x IMPORTANCE[group] x (1 + (scenes - 1) / 4): screen time,
                   who it is (the main cast first), how many scenes. Sorted by value / bytes.
  line()           the cut line: how many of the ranked poses are kept. Claude's is proposed
                   at KEEP_SHARE of them; the user's (set_line by 'user') is approved and goes
                   to the decision ledger (studio 'budget', subject 'pack1', key 'pose_line').
  plan()           the ranking with the line: kept, cut, bytes (mirrors and repeats pooled per
                   person, as common_actors stores them), what the cut frees for the margin.
  propose_verdicts each pose's verdict from the line, as Claude's PROPOSED verdicts (never over
                   one the user gave): kept above, dropped below; the poses within NEAR of the
                   line are low confidence, so a batch shows them one by one.

Records: manifest/allocator/pack1.json (FFT_STUDIO_SANDBOX/allocator: tests).
"""
import hashlib
import json
import os
import re
import threading
from pathlib import Path

import core

FFT = Path(__file__).resolve().parents[1]
RECORD = FFT / 'manifest/allocator/pack1.json'
if os.environ.get('FFT_STUDIO_SANDBOX'):
    RECORD = Path(os.environ['FFT_STUDIO_SANDBOX']) / 'allocator/pack1.json'
SCHEMA = 'FFT_STUDIO_ALLOCATOR_1'
KEEP_SHARE = .25                 # the user's decision: about 3/4 of the scene poses cut
IMPORTANCE = dict(M=3, B=2, S=1.5, J=1, C=1, X=1)   # spritestudio.GROUPS: main cast, secondary...
NEAR = .1                        # share of the ranked poses on each side of the line: doubts
NOTE = "Ligne de coupe du pack I"
# pack I's « Free », read from the generated ledger (tools/budget_ledger.py)
FREE_PACK1 = int(re.search(r'^\| I \|(?:[^|]*\|){5} ([-\d,]+) \|', (FFT / 'campaign/BUDGET_LEDGER.md').read_text(), re.M)[1].replace(',', ''))
_lock = threading.Lock()


def _ss():
    import spritestudio as ss
    return ss


def _signature():
    ss = _ss()
    h = hashlib.sha1(ss.converter_hash().encode())
    for f in sorted(ss.RECORDS.glob('*.json')):
        h.update(f.name.encode() + str(f.stat().st_mtime_ns).encode())
    return h.hexdigest()[:16]


def _cache_file():
    return _ss().WORK / 'allocator-rows.json'


def rows(chapter=1, fresh=False):
    """Chapter `chapter`'s scene-only poses, measured (see the module's docstring)."""
    ss = _ss()
    sig = '%d %s' % (chapter, _signature())
    f = _cache_file()
    if not fresh and f.exists():
        got = json.loads(f.read_text())
        if got.get('signature') == sig:
            return got['rows']
    out = []
    for p in ss.persons():
        if chapter not in p['chapters'] or not p['opens']:
            continue
        try:
            c = ss.character(p['key'])
        except Exception:               # noqa: BLE001  a body the converter cannot open today
            continue
        g = ss.group(p, chapter)[0]
        for q in c['poses']:
            here = [s for s in q['scenes'] if s['chapter'] == chapter]
            if not here or q['combat'] or q['native30'] or not q['bytes']:
                continue
            k = ss.cost(p['canonical'], q['pose'])
            out.append(dict(person=p['key'], name=p['name'], group=g, pose=q['pose'], bytes=q['bytes'],
                            scenes=len(here), appear=sum(s['count'] for s in here),
                            where=sorted({s['scenario'] for s in here}),
                            rec=hashlib.sha1(k['record']).hexdigest()[:12],
                            mir=hashlib.sha1(k['mirror']).hexdigest()[:12]))
    f.parent.mkdir(parents=True, exist_ok=True)
    core.write_json(f, dict(signature=sig, rows=out))
    return out


def value(r):
    return r['appear'] * IMPORTANCE.get(r['group'], 1) * (1 + (r['scenes'] - 1) / 4)


def rank(rs):
    """The poses best value per byte first (ties: the more valuable, then by name)."""
    return sorted(rs, key=lambda r: (-value(r) / r['bytes'], -value(r), r['person'], str(r['pose'])))


def record():
    return json.loads(RECORD.read_text()) if RECORD.exists() else dict(schema=SCHEMA, line=None)


def line(n=None):
    """The line in force (approved, else the proposal waiting, else Claude's default over n
    ranked poses): {value: poses kept, state, by, at, note}."""
    d = record().get('line')
    if d:
        return d
    keep = round((n or 0) * KEEP_SHARE)
    return dict(value=keep, state='proposed', by='claude', at=None,
                note='%s : %d %% des poses gardées, les meilleures valeur par octet (décision du 2026-12-22)'
                % (NOTE, KEEP_SHARE * 100))


def set_line(keep, by='user', note=None):
    """The user moves the line (approved, ledger line), or Claude proposes one."""
    import decision_rule
    import ledger
    keep = int(keep)
    if keep < 0:
        raise ValueError('pose_line: 0 or more poses kept')
    with _lock:
        rec = record()
        cur = rec.get('line') or {}
        prev = {k: cur.get(k) for k in ('value', 'state', 'by', 'at', 'note')}
        if cur.get('state') == 'approved' and by != 'user' and cur.get('by') == 'user':
            raise ValueError('the user set the line: Claude does not move it')
        state = 'approved' if by == 'user' else 'proposed'
        rec['line'] = dict(value=keep, state=state, by=by, at=core.now(), note=note,
                           previous=decision_rule.previous(cur, prev, state))
        RECORD.parent.mkdir(parents=True, exist_ok=True)
        core.write_json(RECORD, rec)
    ledger.safe(ledger.write, 'budget', 'pack1', 'pose_line', 'set', dict(value=keep), author=by,
                previous=dict(value=prev.get('value'), state=prev.get('state'), author=prev.get('by')) if cur else None,
                words=note)
    return rec['line']


def _pooled(rs):
    """Bytes as common_actors stores a person's poses: a record seen (or its mirror) is free."""
    seen, total = set(), 0
    for r in rs:
        k = (r['person'], r['rec'])
        if k in seen or (r['person'], r['mir']) in seen:
            continue
        seen.add(k)
        total += r['bytes']
    return total


def plan(chapter=1, rs=None):
    """The ranking with the line in force: each pose's rank, value, kept, near the line, the
    user's verdict when there is one (it overrides the line); the totals."""
    ss = _ss()
    ranked = rank(rs if rs is not None else rows(chapter))
    n = len(ranked)
    ln = line(n)
    keep = min(int(ln['value']), n)
    band = max(1, round(n * NEAR))
    cum, out = 0, []
    verdicts = {}
    for r in ranked:
        if r['person'] not in verdicts:
            recs = ss.record(r['person']).get('poses', {}) if ss.path(r['person']).exists() else {}
            verdicts[r['person']] = {pid: s.get('verdict') for pid, s in recs.items()}
        v = verdicts[r['person']].get(str(r['pose'])) or {}
        i = len(out)
        kept = i < keep
        user = v.get('value') if v.get('state') == 'approved' else None
        cum += r['bytes']
        out.append(dict(r, rank=i + 1, value=round(value(r), 2), per_kb=round(1024 * value(r) / r['bytes'], 1),
                        kept=kept if user is None else user == 'kept', line_kept=kept, near=abs(i - keep) < band,
                        user=user, cum=cum))
    allb = _pooled(out)
    kb = _pooled([r for r in out if r['kept']])
    return dict(chapter=chapter, n=n, line=dict(ln, value=keep), band=band, rows=out, bytes_all=allb, bytes_kept=kb,
                freed=allb - kb, free_before=FREE_PACK1, free_after=FREE_PACK1 + allb - kb,
                kept_n=sum(r['kept'] for r in out), user_n=sum(r['user'] is not None for r in out),
                importance=IMPORTANCE, keep_share=KEEP_SHARE)


def propose_verdicts(chapter=1, dry=False, rs=None):
    """The line as Claude's PROPOSED verdicts (see the module's docstring). Returns
    [{person, pose, verdict, confidence}]."""
    ss = _ss()
    p = plan(chapter, rs)
    out = []
    for r in p['rows']:
        if r['user'] is not None:
            continue
        cur = (ss.record(r['person']).get('poses', {}).get(str(r['pose'])) or {}).get('verdict') or {}
        want = 'kept' if r['line_kept'] else 'dropped'
        if cur.get('state') == 'proposed' and cur.get('value') == want and (cur.get('note') or '').startswith(NOTE):
            continue
        conf = 'low' if r['near'] else 'high'
        note = '%s (%d poses gardées) : rang %d, %s par Ko%s' % (NOTE, p['line']['value'], r['rank'], r['per_kb'],
                                                              ', près de la ligne' if r['near'] else '')
        out.append(dict(person=r['person'], pose=r['pose'], verdict=want, confidence=conf))
        if not dry:
            ss.decide(r['person'], str(r['pose']), want, by='claude', note=note)
    return out


def confidence(person, pid):
    """A pose verdict's confidence when this allocator proposed it (batch.from_ledger)."""
    p = plan()
    r = next((x for x in p['rows'] if x['person'] == person and str(x['pose']) == str(pid)), None)
    return None if r is None else ('low' if r['near'] else 'high')


def report(chapter=1, top=12):
    p = plan(chapter)
    ln = p['line']
    head = ['Pack I, poses de scène seules du chapitre %d : %d poses, %s octets (miroirs et répétitions mis en commun)'
            % (chapter, p['n'], '{:,}'.format(p['bytes_all']).replace(',', ' ')),
            'ligne %s par %s : %d gardées (%d %%), %s octets ; libérés %s pour la marge (libre du pack I %s -> %s)' % (
                'validée' if ln['state'] == 'approved' else 'proposée', ln['by'], ln['value'],
                round(100 * ln['value'] / max(1, p['n'])), '{:,}'.format(p['bytes_kept']).replace(',', ' '),
                '{:,}'.format(p['freed']).replace(',', ' '), '{:,}'.format(p['free_before']).replace(',', ' '),
                '{:,}'.format(p['free_after']).replace(',', ' ')),
            '%d verdicts déjà donnés par toi (ils priment sur la ligne)' % p['user_n'], '']
    rows = p['rows']
    k = ln['value']
    pick = rows[:top] + [dict(sep=True)] + rows[max(0, k - top // 2):k + top // 2]
    for r in pick:
        if r.get('sep'):
            head.append('… autour de la ligne :')
            continue
        head.append('%s %4d %-22s %-8s %-3s val %6.1f  %4d o  %5.1f/Ko  %d scènes x%d' % (
            '+' if r['kept'] else '-', r['rank'], r['name'][:22], str(r['pose'])[:8], r['group'], r['value'],
            r['bytes'], r['per_kb'], r['scenes'], r['appear']))
    return '\n'.join(head)
