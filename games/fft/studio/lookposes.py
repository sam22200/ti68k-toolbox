#!/usr/bin/env python3
"""A base look approved -> that character's poses, on their own (user 2026-12-23): Claude
proposes them all in one batch (/batch/), and only the ones the game draws: « y'a plein de
poses qui servent à rien ».

What the TI draws (manifest/useful_poses.json, made by --refresh from the PS1 traces):
- battle: native30 (units.native30), already shipped and already under the approved look. The
  engine plays no other battle pose, so none is ever proposed;
- scenes: the event poses left on screen once the chapter's budget (posebudget: the frame rule,
  a quarter kept, the nearest battle pose for the others) has replaced the rest.
A pose of a story battle's lines waits (`later`): no player draws those yet; so does a scene
not traced (chapters II to IV). Every other pose is useless: no verdict asked, no gate held.

The live Studio (hub.serve) calls approved() when the user approves a look, from the web, the
console or a batch. A look approved again proposes only what no open batch holds. Nothing ships
here: an approved pose is what a scene may draw at its next build (allowed).

  lookposes.py --refresh [CHAPTER]   the table again (~2 min): traces, budget or rules changed
  lookposes.py KEY... | --all        the chain by hand (--all: every look already approved)
  lookposes.py --list [KEY...]       what it would propose; writes nothing
"""
import json
import sys
import threading
from pathlib import Path

import spritestudio as ss

FFT = Path(__file__).resolve().parents[1]
TABLE = FFT / 'manifest/useful_poses.json'
SEEN = FFT / 'manifest/scene_poses.json'          # the event poses the user has seen in a film
LEVEL = dict(haute='high', moyenne='medium', basse='low')
_c = {}
_lock = threading.Lock()


def table():
    m = TABLE.stat().st_mtime_ns if TABLE.exists() else 0
    if _c.get('at') != m:
        _c.update(at=m, t=json.loads(TABLE.read_text()) if m else dict(chapters={}))
    return _c['t']


def drawn(key):
    """{pose: {t, scenes, why, confidence}} the traced scenes draw of a person."""
    out = {}
    for c in table()['chapters'].values():
        for pid, e in c['poses'].get(key, {}).items():
            o = out.setdefault(pid, dict(e, scenes=[], t=0.))
            o.update(t=round(o['t'] + e['t'], 2), scenes=o['scenes'] + e['scenes'])
    return out


def traced():
    return {s for c in table()['chapters'].values() for s in c['scenes']}


def drawn_in(key, pid, sid):
    """Whether scene sid draws that event pose; None when the scene is not in the table."""
    return sid in drawn(key).get(str(pid), dict(scenes=()))['scenes'] if sid in traced() else None


def use(key, q, mine=None):
    """A pose of spritestudio.character: 'useful', 'later' (a scene the table lacks) or 'useless'."""
    mine = drawn(key) if mine is None else mine
    if q['native30'] or q['pose'] in mine or (q.get('verdict') or {}).get('state') == 'approved':
        return 'useful'
    return 'later' if any(s['scenario'].lower() not in traced() for s in q['scenes']) else 'useless'


def allowed(sheet, rec=None):
    """The event poses a scene may draw on a sheet: the ones the user saw in a film (SEEN) and
    the ones they approved in the Sprite Studio (a batch of this module's). rec: its record."""
    if rec is None:
        key = ss._owner(sheet)
        rec = ss.record(key) if key else dict(poses={})
    mine = {p for p, q in rec['poses'].items() if p.startswith('E')
            and (q.get('verdict') or {}).get('state') == 'approved' and q['verdict']['value'] == 'kept'}
    return mine | set(json.loads(SEEN.read_text())['poses'].get(str(sheet), ()))


def swapped(sheet):
    """{event pose: the pose the user has drawn in its place} on a sheet: dropped, with a
    substitute, by them (01c: the stone's last ring is a broken circle at the TI's scale)."""
    key = ss._owner(sheet)
    v = {p: q.get('verdict') or {} for p, q in (ss.record(key)['poses'] if key else {}).items()}
    return {p: str(q['substitute']) for p, q in v.items()
            if q.get('state') == 'approved' and q['value'] == 'dropped' and q.get('substitute')}


def refresh(chapter=1, log=print):
    import scenebatch as sb
    import scenepilot as sp
    import scenestudio as sc
    sb.records()
    csub, props, _ = sb.chapter_sub(chapter)
    why = {(p['person'], p['pose']): p for p in props if p['value'] == 'kept'}
    kind = {x['scene']: x['kind'] for x in sc.catalogue()}
    out, scenes = {}, []
    for sid in sb.spt_chapter_scenes(chapter):
        if kind[sid] == 'battle' or not sc.cast(sid)['cast']:
            continue
        st = sp.Stage(sid)
        sub = sb.scene_bud(st, csub)['sub']
        for (cid, pid), t in sp.screen_time(sid, st.who, st.tr)[0].items():
            w = st.who[cid]
            pid = str(sub.get((w['sheet'], pid), pid))
            if not w['key'] or not pid.startswith('E'):
                continue
            p = why.get((w['key'], pid), dict(why='sans autre pose qui la remplace', confidence='basse'))
            e = out.setdefault(w['key'], {}).setdefault(pid, dict(t=0., scenes=[], why=p['why'], confidence=p['confidence']))
            e['t'] = round(e['t'] + t, 2)
            if sid not in e['scenes']:
                e['scenes'].append(sid)
        scenes.append(sid)
    t = table()
    t['about'] = 'Event poses the TI scene player draws, per character (studio/lookposes.py --refresh).'
    t['chapters'][str(chapter)] = dict(scenes=scenes, poses={k: dict(sorted(v.items(), key=lambda x: ss._order(x[0])))
                                                             for k, v in sorted(out.items())})
    TABLE.write_text(json.dumps(t, indent=1, ensure_ascii=False) + '\n')
    log('chapitre %d : %d scènes, %d personnages, %d poses dessinées' % (
        chapter, len(scenes), len(out), sum(len(v) for v in out.values())))


def todo(key):
    """The drawn poses of a person the user has neither seen in a film nor judged."""
    p = ss.person(key)
    ok = set().union(*(allowed(s) for s in p['sheets'] + p['twins']))
    rec = ss.record(p['key'])['poses']
    return {pid: e for pid, e in drawn(p['key']).items()
            if pid not in ok and (rec.get(pid, {}).get('verdict') or {}).get('state') != 'approved'
            and ss.ti_frame(p['canonical'], pid)[0] is not None}        # no TI picture: the idle pose is drawn


def chain(keys, log=print):
    """Claude's proposals for these characters and one batch of them all; None: nothing to ask."""
    import batch
    with _lock:
        held = {(e['subject'], e['key']) for b in batch.all_batches() for e in b['items'] if not batch.pending(e)}
        entries = []
        for key in keys:
            key = ss.person(key)['key']
            for pid, e in todo(key).items():
                if (key, 'pose:' + pid) in held:
                    continue
                why = 'scène %s, %.1f s à l\'écran ; %s' % (', '.join(e['scenes']), e['t'], e['why'])
                ss.decide(key, pid, 'kept', by='claude', note=why, confidence=e['confidence'])
                entries.append(batch.entry('sprites', key, 'pose:' + pid, 'kept', LEVEL[e['confidence']], why))
        if not entries:
            log('%s : aucune pose à te montrer' % ', '.join(keys))
            return None
        who = list(dict.fromkeys(e['subject'] for e in entries))
        b = batch.create(entries, 'Poses de scène : %s' % (', '.join(ss.person(k)['name'] for k in who)
                                                           if len(who) < 4 else '%d personnages' % len(who)))
    log('%s : %d poses, /batch/?batch=%s' % (', '.join(who), len(entries), b['id']))
    return b


def approved(key):
    """The Studio's hook, off the request's thread (a batch's own lock is held when the look
    came from one). A failure is said and leaves the look approved."""
    def run():
        try:
            chain([key], log=lambda t: print('look validé, ' + t, flush=True))
        except Exception as e:                    # noqa: BLE001
            print('look validé, poses de %s : %s: %s' % (key, type(e).__name__, e), flush=True)
    t = threading.Thread(target=run)
    t.start()
    return t


def looks():
    return [p['key'] for p in ss.persons() if (ss.record(p['key']).get('look') or {}).get('state') == 'approved']


if __name__ == '__main__':
    a = sys.argv[1:]
    names = [x for x in a if not x.startswith('--')]
    if '--refresh' in a:
        refresh(int(names[0]) if names else 1)
    elif '--list' in a:
        for k in names or looks():
            print(k, {p: (e['t'], e['confidence'], e['scenes']) for p, e in todo(k).items()})
    elif '--all' in a or names:
        chain(looks() if '--all' in a else names)
    else:
        sys.exit(__doc__)
