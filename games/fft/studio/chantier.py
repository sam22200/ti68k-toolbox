"""The chapter's worksite (rip-tooling review P1-M3, user 2026-12-22): every scene and
battle of a chapter with what it depends on -- the map view, the characters, their poses,
their portraits, the combat effects -- each element with its state, and one queue of the
missing elements sorted by what unblocks the most. The hub's front page (/) and the
console's « À faire » (todo.py) open here; the four Studios' lists stay one click away.

    element states   ok        approved by the user
                     proposed  Claude proposed it: the user's turn
                     todo      nothing yet: Claude's turn (propose)
                     unknown   a tool cannot open it yet (a sheet the Sprite Studio lacks)
                     frozen    combat effects, frozen until the end of Chapter I (user
                               2026-12-22): listed, never counted as blocking

Pure reads of the Studios' records (scenestudio.gates, the Sprite Studio's records, the
map catalogue's rip progress): nothing here writes.
"""
from pathlib import Path

import items

FROZEN_FX = 'effets de combat gelés jusqu\'à la fin du chapitre I'
STATE_FR = dict(ok='validé', proposed='à valider', todo='à proposer', unknown='outil manquant', frozen='gelé')
WHO = dict(proposed='user', todo='claude', unknown='claude')


def _el(eid, kind, label, state, why=None, link=True):
    e = dict(id=eid, kind=kind, label=label, state=state, why=why)
    if link:
        try:
            e.update(port=items.link(eid)[0], path=items.link(eid)[1])
        except ValueError:
            pass
    return e


def _decision_state(d):
    """ok / proposed / todo of a decision dict ({state, author|by})."""
    if not d:
        return 'todo'
    if d.get('state') in ('approved', 'locked') and (d.get('author') or d.get('by')) != 'default':
        return 'ok'
    return 'proposed' if d.get('state') == 'proposed' else 'todo'


_cache = {}


def _native(ss, key):
    """The frames the game already ships for a person (native30, kept whatever the verdict)."""
    if key not in _cache:
        _cache[key] = set(ss.native_frames(ss.person(key)['canonical']))
    return _cache[key]


def _shipped_portraits():
    """The names whose dialogue portrait the core already ships (tools/common_portraits.py)."""
    if 'portraits' not in _cache:
        import sys
        sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
        import common_portraits
        _cache['portraits'] = {n for n, _ in common_portraits.PORTRAITS}
    return _cache['portraits']


def needs(sid):
    """What one scene or battle depends on: [element]."""
    import scenestudio as sc
    s = sc.scene(sid)
    g = sc.gates(sid)
    out = []
    v = g['view']
    if s['kind'] == 'battle':
        st = v.get('battle_map', 'todo')
        out.append(_el(items.ident('map', s['map']), 'map', 'carte %d (%s)' % (s['map'], s['name']),
                       'ok' if v['ok'] else 'proposed' if st == 'ripped' else 'todo',
                       None if v['ok'] else 'Studio cartes : %s' % st))
    else:
        ds = sc.record(sid)['decisions']
        for k in ('view', 'trim', 'frame'):
            out.append(dict(_el(items.ident('scene', sid), 'view', '%s de la scène %s' % (sc.VIEW_KEYS[k], sid),
                                _decision_state(ds.get(k))), key=k, id='%s#%s' % (items.ident('scene', sid), k)))
    import spritestudio as ss
    for c in g['characters'].get('items', []):
        if not c.get('person'):
            out.append(_el('sheet:%s' % c.get('sheet'), 'char', 'feuille %s' % c['sheet'] if c.get('sheet') is not None
                           else 'personnage sans feuille', 'unknown', c.get('why'), link=False))
            continue
        key = c['person']
        if (c.get('why') or '').startswith('corps'):
            out.append(_el(items.ident('char', key), 'char', c['name'], 'unknown', c['why']))
            continue
        rec = ss.record(key)
        look = ss.look_record(key, rec) or {}
        out.append(_el(items.ident('char', key), 'char', 'look de %s' % c['name'],
                       'ok' if c['ok'] else 'proposed' if look.get('state') == 'proposed' or rec.get('look_claude') else 'todo'))
        if ss.person(key).get('named'):
            st = _decision_state(rec.get('portrait'))
            shipped = st == 'todo' and c['name'] in _shipped_portraits()
            out.append(dict(_el(items.ident('char', key), 'portrait', 'portrait de %s' % c['name'],
                                'ok' if shipped else st, 'livré (conversion neutre, sans décision)' if shipped else None),
                            id='%s#portrait' % items.ident('char', key)))
    for p in g['poses'].get('items', []):
        if p.get('pose') is None:
            out.append(_el('anim:%s/%s' % (p['person'], p.get('anim')), 'pose', 'geste %s de %s' % (p.get('anim'), p['person']),
                           'unknown', p.get('why'), link=False))
            continue
        st = 'ok' if p['ok'] else 'proposed' if p.get('state') == 'proposed' else 'todo'
        native = st == 'todo' and ss._split(p['pose'])[0] is None and int(p['pose']) in _native(ss, p['person'])
        out.append(_el(items.ident('pose', p['person'], p['pose']), 'pose', 'pose %s de %s' % (p['pose'], p['person']),
                       'ok' if native else st, 'pose de combat livrée (native30)' if native else None))
    if s['kind'] == 'battle':
        out.append(_el('fx:%s' % sid, 'fx', 'effets de combat du combat %s' % sid, 'frozen', FROZEN_FX, link=False))
    return out


def chapter(n=1):
    """Every scene and battle of chapter n with its elements, and the queue:
    {chapter, entries: [{scene, kind, name, map, needs, missing, ready}], queue: [element +
    {users, unblocks, score, who}], counts}."""
    import scenestudio as sc
    entries = []
    for s in sc.catalogue():
        if s.get('chapter') != n:
            continue
        el = needs(s['scene'])
        miss = [e for e in el if e['state'] not in ('ok', 'frozen')]
        entries.append(dict(scene=s['scene'], kind=s['kind'], name=s['name'], map=s.get('map'),
                            needs=el, missing=len(miss), ready=not miss,
                            **items.ref(items.ident('scene', s['scene']))))
    q = {}
    for en in entries:
        for e in en['needs']:
            if e['state'] in ('ok', 'frozen'):
                continue
            r = q.setdefault(e['id'], dict(e, users=[], unblocks=0, score=0.0, who=WHO.get(e['state'])))
            r['users'].append(en['scene'])
            r['score'] += 1.0 / en['missing']            # a scene closer to ready weighs more
            if en['missing'] == 1:
                r['unblocks'] += 1                        # its last missing element
    queue = sorted(q.values(), key=lambda r: (-r['unblocks'], -r['score'], -len(r['users']), r['state'] != 'proposed', r['id']))
    for r in queue:
        r['score'] = round(r['score'], 3)
    counts = dict(entries=len(entries), ready=sum(e['ready'] for e in entries), queue=len(queue),
                  user=sum(r['who'] == 'user' for r in queue), claude=sum(r['who'] == 'claude' for r in queue))
    return dict(chapter=n, entries=entries, queue=queue, counts=counts)


def _signature():
    """What the worksite reads changed: the newest record of the sprite, scene and map
    Studios (the maps' folder holds the rip progress too)."""
    import mapstudio as ms
    import scenestudio as sc
    import spritestudio as ss
    return max([f.stat().st_mtime_ns for d in (ss.RECORDS, sc.RECORDS, ms.RECORDS) if d.exists()
                for f in d.glob('*.json')] + [0])


def cached(n=1):
    """chapter(n), computed again only when a record changed (~5 s a computation)."""
    sig = (n, _signature())
    c = _cache.get('chapter')
    if not c or c[0] != sig:
        c = _cache['chapter'] = (sig, chapter(n))
    return c[1]


def studio_of(e):
    """(studio, key) a queue element opens in on the console hub (todo.txt), or None."""
    kind, _, rest = e['id'].partition(':')
    if kind == 'map':
        return 'maps', rest
    if kind in ('char', 'pose'):
        return 'sprites', rest.split('/')[0].split('#')[0]
    if kind == 'scene':
        return 'scenes', rest.split('#')[0]
    return None


def todo_rows(n=1, limit=8):
    """The queue's head for the console « À faire »: [dict(studio, key, label)]."""
    out = []
    for r in cached(n)['queue']:
        s = studio_of(r)
        if not s:
            continue
        verb = 'à valider' if r['state'] == 'proposed' else 'à proposer (Claude)' if r['state'] == 'todo' else STATE_FR[r['state']]
        gain = 'débloque %d' % r['unblocks'] if r['unblocks'] else '%d scène%s' % (len(r['users']), 's' if len(r['users']) > 1 else '')
        out.append(dict(studio=s[0], key=s[1], label='Ch. %d, %s : %s %s' % (n, gain, r['label'], verb)))
        if len(out) == limit:
            break
    return out


def report(n=1, top=15):
    """The worksite in a few French lines (fft-studio chantier)."""
    c = chapter(n)
    k = c['counts']
    lines = ['Chapitre %d : %d scènes et combats, %d prêts ; %d éléments manquent (%d à valider par toi, %d à proposer par Claude).'
             % (n, k['entries'], k['ready'], k['queue'], k['user'], k['claude'])]
    for r in c['queue'][:top]:
        lines.append('  %-28s %-14s débloque %d, utilisé par %d (%s)%s' % (
            r['label'][:28], STATE_FR[r['state']], r['unblocks'], len(r['users']), ' '.join(r['users'][:6]),
            ' : %s' % r['why'] if r.get('why') else ''))
    for en in c['entries']:
        lines.append('%s %-6s %-36s %s' % (en['scene'], en['kind'], en['name'][:36],
                                           'prêt' if en['ready'] else '%d manquant%s' % (en['missing'], 's' if en['missing'] > 1 else '')))
    return '\n'.join(lines)
