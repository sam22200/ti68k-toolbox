"""The Scene Studio (studio/SCENE_STUDIO.md): story scenes reviewed the way the map Studio
reviews battle maps. One scene = one scenario of the original (census `scenes`: its events and
its map). Three things per scene:

1. The map step: the scene map's four views, PS1 reconstruction beside the TI C2 look, the
   one view to rip chosen (decision `view`), the source's useless surroundings trimmed
   (`trim`: the camera-side walls, everything above a height; extract.trimmed) and the TI
   window placed on it (`frame`); `rip` builds that one view's picture and measures it.
   Beside them, `staging`: how the scene's dialogues are presented on the TI, the ordinary
   way or face to face (campaign/FACE_TO_FACE.md: the screen split along an oblique line, each
   half on its camp, framed on the speaker when the camp is wide); a choice of presentation,
   not a rip precondition. Never the default: tools/scene_staging.py turns it on in the
   map beats (MS_FACE) only where the committed record's decision in force is `face`.
2. The two films: the PS1 original run headless from cold boot straight into the scenario
   (psxrun's pinned core, the oracle's jump: CURRENT_EVENT = scenario - 1, NEXT_SCENARIO = 1),
   CIRCLE pressed every 0.5 s while a message box is open; the TI scene player (fftscn_pc,
   the shipped scene set) run headless with ENTER every 0.5 s while a line is open. Each
   side records its frames and when each dialogue line opens.
3. The timeline: the lines matched by (event, message) are the anchors; between anchors the
   TI time follows the PS1 time linearly. Notes are pinned to a moment and a side.

Records: games/fft/manifest/scenes/SSS.json (FFT_STUDIO_SCENE_1; decisions as the map
Studio's: the user's approved, Claude's proposed), films and rips under x/studio/scenes/SSS/
(local: disc-derived, never committed), every change in x/studio/scenes/events.jsonl.
"""
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import threading
import time
from pathlib import Path

import numpy as np

FFT = Path(__file__).resolve().parents[1]
ROOT = FFT.parents[1]
sys.path.insert(0, str(FFT / 'tools'))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import core  # noqa: E402
import decision_rule  # noqa: E402
import items  # noqa: E402

RECORDS = FFT / 'manifest/scenes'
WORK = FFT / 'x/studio/scenes'
if os.environ.get('FFT_STUDIO_SANDBOX'):           # QA: never the real records
    RECORDS = Path(os.environ['FFT_STUDIO_SANDBOX']) / 'scenes'
    WORK = Path(os.environ['FFT_STUDIO_SANDBOX']) / 'scene-work'
EVENTS = WORK / 'events.jsonl'
SCHEMA = 'FFT_STUDIO_SCENE_1'
PORT = 8093                       # the map Studio is 8091
GREYS = np.array([255, 170, 85, 0], np.uint8)

PS1_STEP = 2                      # a PS1 picture kept every 2 frames: 30 a second
PS1_MOVE = 6                      # 0.1 s: a snapshot between two when an actor appears, leaves
                                  # or crosses a tile (035: a chocobo ran off between 32.0 and 32.5 s)
PS1_HOLD = 30                     # 0.5 s at 60 Hz between two CIRCLE presses
PS1_LAPSE = 30                    # a story battle between its dialogues: a picture every 30 frames
PS1_QUIET = 120                   # (15x faster), once no box has been open for 2 s
TI_HZ = 32                        # rt.h: 256 / RT_FRAME_TICKS (8)
TI_HOLD = 16                      # 0.5 s on the TI
WINDOWS, WINDOW_SIZE = 0x8016e43c, 0x118     # g_battle_menu_window_buffers[6] (fft_decomp menu.h)

# The scenes the TI already plays: the scene set and how the PC player is started. A scene
# not listed has no TI side yet (its beats come from the scene extractor, SCENE_STUDIO.md M2).
TI_SCENES = {
    '001': dict(program='fftscn_pc', scenario=0, beats='opening/data/story.json',
                note='ffs0: the chapel, opening_assets.py (shipped)',
                picture='opening/data/ffoch.bin'),     # the rip must give it back byte for byte
}
# What is already decided for a scene the TI ships: its map step as the hand-made version did it
SEEDS = {
    '001': dict(view=2, trim=dict(view=2, walls=2, hmax=9), frame=dict(x=-24, y=48, w=224),
                note='the shipped chapel (opening_assets.map_assets): view 2, the camera-side '
                     'walls cut on two tiles, nothing above height 9, 224 x 100 at (-24, 48)'),
}

STAGINGS = ('normal', 'face')

_lock = threading.RLock()
_render = threading.Lock()


now = core.now


def event(kind, **fields):
    with _lock:
        core.event(EVENTS, 'scenes', kind, **fields)


def stamp():
    return core.stamp(EVENTS)


# ---------------------------------------------------------------- the catalogue

def catalogue():
    """Every scene of the census (chapters I-IV), its story scenes and its story battles,
    whose events carry the battle's dialogues (the user, 2026-12-19: they are ripped here
    too): scenario, kind, events, map, what exists."""
    out = []
    for n in range(1, 5):
        p = FFT / ('campaign/census/chapter-%02d.json' % n)
        if not p.exists():
            continue
        c = json.loads(p.read_text())
        rows = [('scene', s) for s in c['scenes']] + [('battle', s) for s in c['story_battles']]
        for kind, s in sorted(rows, key=lambda r: int(r[1]['scenario'], 16)):
            sid = s['scenario'].lower()
            out.append(dict(scene=sid, chapter=n, scenario=int(sid, 16), kind=kind,
                            events=[int(e, 16) for e in s['events']], map=s['map'], name=s['map_name'],
                            trigger=s.get('trigger', {}).get('kind'), ti=sid in TI_SCENES,
                            weather=s.get('weather'), badge=weather_badge(scene_weather(s), console=False),
                            roster=s.get('roster', []),
                            ps1=(WORK / sid / 'ps1/track.json').exists(),
                            film=(WORK / sid / 'ti/track.json').exists(),
                            record=(RECORDS / ('%s.json' % sid)).exists()))
    return out


def scene(sid):
    sid = sid.lower().zfill(3)
    for s in catalogue():
        if s['scene'] == sid:
            return s
    raise KeyError('no scene %s in the census' % sid)


# ---------------------------------------------------------------- the record

def record_path(sid):
    return RECORDS / ('%s.json' % sid)


def seed(sid):
    s = scene(sid)
    known = SEEDS.get(sid, {})
    art = dict(state='approved', author='shipped' if known else 'default', at=now(),
               note=known.get('note', 'default: a first guess, to choose in the map step'))
    view = known.get('view', 2)
    return dict(schema=SCHEMA, scene=sid, scenario=s['scenario'], events=s['events'], map=s['map'],
                name=s['name'], created=now(), notes=[],
                decisions=dict(view=dict(value=view, **art),
                               trim=dict(value=known.get('trim'), **art),
                               frame=dict(value=known.get('frame'), **art),
                               staging=dict(value=known.get('staging', 'normal'), **art),
                               weather=weather_seed(s),
                               outline=dict(value=None, **art)))


def _ms():
    import mapstudio
    return mapstudio


def scene_weather(s):
    """The weather the disc forces on a census scene, in the map Studio's words (mapstudio
    WEATHERS: none, rain, storm, strong-storm, snow): the census strength (tools/forced_weather.py)
    through mapstudio.weather_of, snow when the scene map's GNS sets SNOW. One rule, both Studios."""
    w = s.get('weather')
    if not w:
        return 'none'
    ms = _ms()
    return ms.weather_of(w['strength'], lambda: ms.gns_snow(s['map']))


def weather_badge(w, console=True):
    """The badge of a forced weather (mapstudio FORCED_BADGE; the console's font for the 3DS)."""
    ms = _ms()
    b = ms.FORCED_BADGE.get(w or 'none', '')
    return ms.FORCED_BADGE_3DS.get(b, b) if console else b


def weather_text(w):
    """'pluie, effet 77' and the like; 'aucune' when clear."""
    ms = _ms()
    if not w or w == 'none':
        return 'aucune'
    return '%s, effet %s' % (ms.FORCED_FR[w], ms.FORCED_FX[w])


def roster_text(changes):
    """The census's party changes of a scene (tools/roster_changes.py) in French, one phrase:
    '+ Delita (invité) · + 6 recrues · − Algus (invité) · Mustadio : invité → membre'; '' when none."""
    out, count = [], {}
    for r in changes:
        name = r['who'].replace('_', ' ').title()
        if r['change'] in ('member', 'guest') and r['identity'] >= 0x80:      # generics and monsters
            k = ('monstre' if r['identity'] == 0x82 else 'recrue', r['change'])
            if k not in count:
                out.append(k)
            count[k] = count.get(k, 0) + 1
        elif r['change'] == 'guest':
            out.append('+ %s (invité)' % name)
        elif r['change'] == 'member':
            out.append('+ %s' % name)
        elif r['change'] == 'guest-to-member':
            out.append('%s : invité → membre' % name)
        else:
            frm = r.get('from')
            out.append('− %s%s' % (name, ' (invité)' if frm == 'guest' else ''))
    def word(k):
        n = count[k]
        w = k[0] + ('s' if n > 1 else '')
        return '+ %d %s%s' % (n, w, ' invités' if k[1] == 'guest' else '')
    return ' · '.join(word(x) if isinstance(x, tuple) else x for x in out)


def weather_seed(s):
    """The weather decision a scene starts with: the one the disc forces, else none; chosen by
    the disc, not by a guess. Its value is the map Studio's (none, rain, storm, strong-storm,
    snow) and its TI effect FORCED_FX's."""
    w = s.get('weather')
    k = scene_weather(s)
    if k == 'none':
        return dict(value='none', state='approved', author='default', at=now(), note='no weather on the disc')
    ch = ', '.join('%s: %d' % (e, n) for e, n in w['changes'])
    return dict(value=k, state='approved', author='disc', at=now(),
                note='forced by the disc: %s, effect %s (strength %d, ATTACK.OUT byte 3 = %d%s)'
                % (k, _ms().FORCED_FX[k], w['strength'], w['start'], '; WEATHER ' + ch if ch else ''))


def record(sid):
    p = record_path(sid)
    if not p.exists():
        return seed(sid)
    rec = json.loads(p.read_text())
    if 'staging' not in rec['decisions']:       # a record made before the staging decision
        rec['decisions']['staging'] = seed(sid)['decisions']['staging']
    if 'weather' not in rec['decisions']:       # a record made before the weather decision
        rec['decisions']['weather'] = weather_seed(scene(sid))
    if 'outline' not in rec['decisions']:       # a record made before the outline decision
        rec['decisions']['outline'] = seed(sid)['decisions']['outline']
    return rec


def save(rec):
    core.write_json(record_path(rec['scene']), rec)


def value(sid, key):
    """The decision in force: a proposal leaves the previous value in force. A scene on a battle
    map has no trim and no outline (battle_map)."""
    import scene_picture
    if key in MAP_OWNS and battle_map(sid):
        return None
    return scene_picture.in_force(record(sid)['decisions'][key])


MAP_OWNS = ('trim', 'outline')     # what a scene on a battle map leaves to the map's rip
RIPPED = ('ripped', 'approved', 'shipped')


_fought = None                     # the maps fought on (the census never changes in a run)


def battle_map(sid):
    """The scene's map when it is also fought on (a story battle or random encounters), else
    None: the scene then shows that map's rip, not a picture of its own (the user, 2026-12-21)."""
    global _fought
    if _fought is None:
        import catalog
        _fought = {e['map'] for e in catalog.built()['maps'] if e['battles'] or e['fields']}
    m = scene(sid)['map']
    return m if m in _fought else None


def map_state(sid):
    """(map, its rip state in the map Studio) for a scene on a battle map, else (None, None)."""
    import catalog
    m = battle_map(sid)
    return (None, None) if m is None else (m, catalog.progress().get(str(m), {}).get('state', 'todo'))


def map_key(sid):
    """What a picture of the scene's battle map depends on (its rip state and decisions there),
    for the caches: a look changed in the map Studio shows in the scene. None for a scene map
    without a look of its own."""
    m, st = map_state(sid)
    if m is None:
        if map_look(sid) is None:
            return None
        m, st = scene(sid)['map'], RIPPED[0]
    ms = _ms()
    return m, st in RIPPED, json.dumps({k: ms.decision(m, k) for k in ms.DECISIONS}, sort_keys=True)


_on, _crops = None, {}


def map_scenes(m):
    """(views, trim) scene-only map m opens with in the map Studio: every view its story scenes
    are seen from, and {views: {view: [each scene's cut, or None]}} (extract.trimmed), with the
    objects it takes out ('remove') and the part of the picture it shows ('frame': x, y, w, h).
    A proposal waiting counts: it is what the user is judging. ([], None) on a map fought on."""
    global _on
    if _on is None:                    # built aside: the views' threads ask at once
        on = {}
        for s in catalogue():
            if s['kind'] != 'battle' and not battle_map(s['scene']):
                on.setdefault(s['map'], []).append(s['scene'])
        _on = on
    key = tuple((s, record_path(s).stat().st_mtime_ns if record_path(s).exists() else 0) for s in _on.get(m, ()))
    if not key:
        return [], None
    if _crops.get(m, (None,))[0] != key:
        def pick(s, k):
            d = record(s)['decisions'].get(k) or {}
            return d.get('value') if d.get('state') == 'proposed' else value(s, k)
        cuts = {}
        for s, _ in key:
            view, cut, f = pick(s, 'view'), pick(s, 'trim'), pick(s, 'frame')
            gone = sorted(k for k, st in ((pick(s, 'outline') or {}).get('objects') or {}).items() if st == 'remove')
            cut = dict(cut or {}, view=view, **({'remove': gone} if gone else {}),
                       **({'frame': f.get('span') or [f['x'], f['y'], f['w'], 100]} if f else {}))
            cuts.setdefault(view, []).append(cut)
        _crops[m] = key, (sorted(cuts), dict(views=dict(sorted(cuts.items()))))
    return _crops[m][1]


def map_look(sid):
    """The look the user gave the scene's own map in the map Studio (a map no battle uses), None
    until then: the scene keeps the scene recipe's picture."""
    import scene_picture
    m = scene(sid)['map']
    return None if battle_map(sid) else scene_picture.map_look(m, _ms().record_path(m))


_rips = {}


def map_rip(sid, rot, trim=None):
    """(greys on the map's whole canvas, its tile (0, 0) row) of the rip scene sid shows in view
    rot: the battle map's once ripped, or a scene map's under the look the user gave it, cut
    by trim; None before either."""
    if map_look(sid) is not None:
        import scene_picture
        m = scene(sid)['map']
        key = (rot, map_key(sid), json.dumps(trim, sort_keys=True))
        if key not in _rips:
            while len(_rips) >= 8:
                _rips.pop(next(iter(_rips)), None)
            _rips[key] = scene_picture.look_greys(m, rot, trim)
        return _rips[key]
    m, st = map_state(sid)
    if st not in RIPPED:
        return None
    import build
    key = (rot, map_key(sid))
    if key not in _rips:
        while len(_rips) >= 8:
            _rips.pop(next(iter(_rips)), None)
        _rips[key] = build.canvas_picture(m, rot)
    return _rips[key], _ms().geometry(m)['oy']


def map_text(sid):
    """What the pages say of the picture of a scene on a battle map or on a map with its own
    look, '' for the others."""
    if map_look(sid) is not None:
        return 'Image : le look réglé sur la carte %d dans le ripper de cartes' % scene(sid)['map']
    m, st = map_state(sid)
    return '' if m is None else 'Image : le rip de la carte de combat %d' % m if st in RIPPED else \
        'Image : provisoire, la carte de combat %d n\'est pas encore rippée' % m


def rip_report(sid):
    """The last rip's measures (x/studio/scenes/S/rip/report.json), None before any."""
    f = WORK / sid / 'rip' / 'report.json'
    return json.loads(f.read_text()) if f.exists() else None


def _valid(key, v):
    if key == 'view':
        if v not in (0, 1, 2, 3):
            raise ValueError('view: 0..3')
    elif key == 'trim':
        if v is not None:
            w = v.get('walls', 0)
            w = [int(k) for k in w] if isinstance(w, (list, tuple)) else int(w)
            v = dict(view=int(v.get('view', 0)), walls=w,
                     hmax=None if v.get('hmax') in (None, '') else int(-(-float(v['hmax']) // 1)),
                     **({'caps': True} if v.get('caps') else {}))   # the cut walls' floating remnants too (extract.trimmed)
            if not all(0 <= k <= 8 for k in (w if isinstance(w, list) else [w])) or isinstance(w, list) and len(w) != 2:
                raise ValueError('trim.walls: 0..8 tiles, or [left, right]')
    elif key == 'frame':
        if v is not None:
            span = v.get('span')
            v = dict(x=int(v['x']) // 8 * 8, y=int(v['y']), w=int(v.get('w', 160)))   # x on a byte column
            if v['w'] not in (160, 224):
                raise ValueError('frame.w: 160 (fixed) or 224 (64 px of pan, as the chapel)')
            if span:                             # all the scene shows, its camera's moves included
                v['span'] = [int(k) for k in span]
                if len(span) != 4 or not (160 <= v['span'][2] <= 320 and v['span'][3] >= 100):
                    raise ValueError('frame.span: [x, y, w, h], 160 x 100 at least')
    elif key == 'staging':
        if v not in STAGINGS:
            raise ValueError('staging: ' + ' | '.join(STAGINGS))
    elif key == 'weather':
        v = v or 'none'
        if v not in _ms().WEATHERS:
            raise ValueError('weather: ' + ' | '.join(_ms().WEATHERS))
    elif key == 'outline':                       # the furniture's rings (tools/scene_picture.py)
        if v is not None:
            import scene_picture as sp
            objs = {str(k): st for k, st in (v.get('objects') or {}).items() if st}
            if any(st not in sp.STYLES for st in objs.values()):
                raise ValueError('outline.objects: key -> ' + ' | '.join(sp.STYLES))
            lines = dict(edges=int(v['edges']), **({'own': True} if v.get('own') else {})) if v.get('edges') else {}
            shade = {str(k): int(n) for k, n in (v.get('shade') or {}).items() if n}
            if any(n not in (1, 2, 3) for n in shade.values()):
                raise ValueError('outline.shade: key -> 1 light grey | 2 dark grey | 3 black')
            rug = v.get('rug') if lines else None
            if rug:
                rug = dict(tiles=[int(k) for k in rug['tiles']], level=float(rug['level']), light=bool(rug.get('light')))
                if len(rug['tiles']) != 4:
                    raise ValueError('outline.rug: {tiles: [x0, z0, x1, z1], level, light}')
            tone = v.get('tone')
            if tone and tone not in sp.TONES:
                raise ValueError('outline.tone: ' + ' | '.join(sp.TONES))
            v = dict(lines, objects=dict(sorted(objs.items())), **({'shade': shade} if shade else {}),
                     **({'rug': rug} if rug else {}), **({'tone': tone} if tone else {})) \
                if objs or lines or shade or tone else None
    else:
        raise ValueError('unknown decision %r (view, trim, frame, staging, weather, outline)' % key)
    return v


def decide(sid, key, v, author='user', note='', state=None):
    """The user's decisions land approved, Claude's proposed (the map Studio's rule)."""
    v = _valid(key, v)
    if v is not None and key in MAP_OWNS and battle_map(sid):
        raise ValueError('scene %s is played on battle map %d: its picture is that map\'s rip, no %s here'
                         % (sid, battle_map(sid), key))
    with _lock:
        rec = record(sid)
        before = core.parts(rec, UNDO_ROOTS)
        cur = rec['decisions'].get(key, {})
        if cur.get('state') == 'locked' and author != 'user':
            raise ValueError('%s is locked by the user' % key)
        prev = {k: cur.get(k) for k in ('value', 'state', 'author', 'at', 'note')}
        state = state or ('approved' if author == 'user' else 'proposed')
        rec['decisions'][key] = dict(value=v, state=state, author=author, at=now(), note=note,
                                     previous=decision_rule.previous(cur, prev, state))
        if key == 'view':                 # the trim follows the view it is measured on
            t = rec['decisions'].get('trim', {}).get('value')
            if t:
                rec['decisions']['trim']['value'] = dict(t, view=v)
        core.push_change(rec, before, UNDO_ROOTS, key)
        save(rec)
    event('decision', scene=sid, key=key, value=v, author=author)
    if author == 'user':
        import ledger as lg
        lg.safe(lg.write, 'scenes', sid, key, 'set', dict(value=v), previous={k: prev.get(k) for k in ('value', 'state', 'author')},
                offered=[dict(value=prev.get('value'), source='proposal', author=prev.get('author'))]
                if prev.get('state') == 'proposed' else None, rejected=[0] if prev.get('state') == 'proposed' else None,
                words=note or None)
    return rec['decisions'][key]


UNDO_ROOTS = [('decisions', True)]           # what undo restores: each decision


def undo(sid, which='undo', author='user'):
    """The scene's last decision change undone ('undo') or done again ('redo'): every
    decision it touched (a view change moves the trim's view too)."""
    with _lock:
        rec = record(sid)
        s = core.step(rec, which)
        if s is None:
            raise ValueError('nothing to %s on scene %s' % (which, sid))
        save(rec)
    event(which, scene=sid, what=s['what'], author=author)
    return s


def set_state(sid, key, state, author='user'):
    with _lock:
        rec = record(sid)
        before = core.parts(rec, UNDO_ROOTS)
        d = rec['decisions'][key]
        if state == 'rejected':
            prev = d.get('previous') or {}
            rec['decisions'][key] = dict(value=prev.get('value'), state=prev.get('state') or 'approved',
                                         author=prev.get('author'), at=now(), note=prev.get('note') or '')
        else:
            d.update(state=state, at=now())
        core.push_change(rec, before, UNDO_ROOTS, '%s %s' % (key, state))
        save(rec)
    event('decision-state', scene=sid, key=key, state=state, author=author)
    if author == 'user':
        import ledger as lg
        after = rec['decisions'][key]
        lg.safe(lg.write, 'scenes', sid, key, {'approved': 'approve', 'locked': 'lock', 'rejected': 'reject'}.get(state, state),
                dict(value=after.get('value')), proposed_by=lg._author_kind(d) if state != 'rejected' else d.get('author'),
                offered=[dict(value=d.get('value'), source='proposal', author=d.get('author'))] if state == 'rejected' else None,
                rejected=[0] if state == 'rejected' else None)


# ---------------------------------------------------------------- notes on the timeline

SIDES = ('ps1', 'ti', 'both', 'map')


def annotate(sid, text, t=None, side='both', author='user', x=None, y=None, line=None, report=None):
    """A note at moment t (a PS1 picture index of the timeline) on one side, or on the map
    step (side 'map', x y on the chosen view). report: the 3DS reporter's kind, point and
    zone on the picture (studio/reports.py), kept whole."""
    if side not in SIDES:
        raise ValueError('side: one of %s' % (SIDES,))
    with _lock:
        rec = record(sid)
        n = 1 + max([a['id'] for a in rec['notes']] or [0])
        note = dict(id=n, t=t, side=side, x=x, y=y, line=line, text=text, author=author, at=now(),
                    state='open' if author == 'user' else 'answered', replies=[])
        if report:
            note['report'] = report
        rec['notes'].append(note)
        save(rec)
    event('note', scene=sid, id=n, side=side, t=t, author=author)
    if author == 'user':
        import ledger as lg
        lg.safe(lg.write, 'scenes', sid, 'note', 'note', None, words=text, context=dict(side=side, t=t, id=n))
    return note


def reply(sid, n, text, author='claude', state=None):
    """Claude's reply closes the requests about the note, and 'notes' once none is open."""
    with _lock:
        rec = record(sid)
        note = next(a for a in rec['notes'] if a['id'] == n)
        if text:
            note['replies'].append(dict(author=author, text=text, at=now()))
        note['state'] = core.next_state(author, state)
        save(rec)
    event('reply', scene=sid, id=n, author=author, state=note['state'])
    if author != 'user' or note['state'] == 'done':
        ask_done(sid, 'note', n, author=author)
        if not any(a['state'] == 'open' for a in record(sid)['notes']):
            ask_done(sid, 'notes', author=author)
    return note


ASKS = ('note', 'notes')


def ask(sid, what, note=None, author='user'):
    """A button's request to Claude (as the map Studio's, mapstudio.ask): 'note' (one note,
    its id) or 'notes' (every open note of the scene). It waits in the record's `asks` until
    Claude answers (reply) or `ask_done`; `fft-studio asks --watch` lists it."""
    if what not in ASKS:
        raise ValueError('ask %r: one of %s' % (what, ', '.join(ASKS)))
    note = int(note) if what == 'note' else None
    with _lock:
        rec = record(sid)
        if note is not None and not any(a['id'] == note for a in rec['notes']):
            raise ValueError('no note #%d on scene %s' % (note, sid))
        x, added = core.ask_add(rec.setdefault('asks', []), what, note, author)
        if added:
            save(rec)
    if added:
        event('ask', scene=sid, id=x['id'], what=what, note=note, author=author)
    return x


def ask_done(sid, what=None, note=None, ident=None, author='claude'):
    with _lock:
        rec = record(sid)
        n = core.ask_close(rec.get('asks', []), what, note, ident, author)
        if n:
            save(rec)
    if n:
        event('ask-done', scene=sid, what=what, note=note, id=ident, author=author)
    return n


def asks(pending=True):
    """Every request to Claude over the scene records: [(scene, ask)], oldest first."""
    out = []
    for p in sorted(RECORDS.glob('*.json')) if RECORDS.exists() else ():
        rec = json.loads(p.read_text())
        out += [(rec['scene'], x) for x in rec.get('asks', []) if not pending or x['state'] == 'pending']
    return sorted(out, key=lambda r: r[1]['at'])


def open_notes(sid=None):
    out = []
    for s in catalogue():
        if (sid and s['scene'] != sid) or not s['record']:
            continue
        out += [dict(n, scene=s['scene']) for n in record(s['scene'])['notes'] if n['state'] == 'open']
    return out


# ---------------------------------------------------------------- the PS1 film

def disc_path():
    import mapstudio as ms
    return ms.DISC


_evt = None


NOT_A_LINE = '(texte illisible : list index out of range)'   # a message id past the event's own


def line_text(event_id, mid):
    """(speaker, text) of message mid of event event_id, read from the disc's event text."""
    global _evt
    import extract
    import story_text
    if _evt is None:
        d, files = extract.disc_files(disc_path())
        _evt = d.read(*files['EVENT/TEST.EVT'])
    try:
        who, text = story_text.message(_evt, event_id, mid)
        # a speaker's name is written in its colour (e3 08); a first line without it is the text's
        # own: a narration card in one box (035: « Meanwhile, at Igros, »), but event 2's prayer,
        # which story_text gives to Ovelia
        b = _evt[event_id * 8192:(event_id + 1) * 8192]
        at = int.from_bytes(b[:4], 'little')
        first = ([at] + [i + 1 for i in range(at, 8192) if b[i] >= 254])[mid]
        if who and b[first:first + 2] != b'\xe3\x08' and (event_id, mid) != (2, 0):
            who, text = '', who + ' ' + text
        return who, text
    except Exception as e:                       # a glyph the decoder does not know yet
        return '', '(texte illisible : %s)' % e


def moved(was, now):
    """An actor appeared or left, or one stands a tile (28 units) or more from its last snapshot."""
    w = {u['id']: u for u in was if u['facing'] < 4096}       # past a turn: a unit being rewritten
    n = {u['id']: u for u in now if u['facing'] < 4096}
    return w.keys() != n.keys() or any(abs(u['x'] - w[k]['x']) + abs(u['z'] - w[k]['z']) >= 28
                                       for k, u in n.items())


def gestured(was, now):
    """An event gesture (500 and over) shows another frame, a rider gets on or off, a weapon
    or its trail changes: the snapshots glued bodies are composed from (scenegroups.py)."""
    w = {u['id']: u for u in was}
    return any(u['id'] in w and (u['mount'] != w[u['id']]['mount'] or u.get('arms') != w[u['id']].get('arms') or
                                 u['anim'] >= 500 and u['frame'] != w[u['id']]['frame']) for u in now)


ACTORS = 16                       # g_battle_unit_misc_data's records (fft_decomp battle.h)
LAYERS = 0x80094548               # g_battle_gfx_animation_layer_priorities: [row][4], 0 the body, n its block n - 1


def ps1_arms(p, t, b):
    """What actor record b draws besides its body: its weapon, the blow's trail (fft_decomp
    battle_unit_sprite_block_t, three at 0x208; battle_gfx_draw_unit_sprite_layers.c), the
    nearest first. page the VRAM page (9 the weapons, 8 the trails: WEP.SPR), over whether it
    is drawn over the body, rot its turn in 1/4096, parts as the game holds them, clut its 16
    colours. t the actor table's copy (ps1_actors)."""
    out, over = [], True
    if not any(t.read(b + 0x208 + 0x30 * n, 2) for n in range(3)):
        return out
    row = t.read(b + 0x14, 2)
    for i in range(4):
        n = p.read(LAYERS + 16 * row + 4 * i, 4)
        if n == 0:
            over = False
        if not 1 <= n <= 3 or not t.read(b + 0x208 + 0x30 * (n - 1), 2):
            continue
        d = t.read(b + 0x208 + 0x30 * (n - 1) + 0x24, 4)
        count, page, clut = p.read(d + 3), p.read(d + 4, 2) & 31, p.read(d + 6, 2)
        if not 1 <= count <= 3 or page not in (8, 9):
            continue
        parts = [[p.read(d + 0x0e + 7 * j + k, 1, k < 2) for k in range(7)] for j in range(count)]
        at = 2 * ((clut >> 6) * 1024 + (clut & 63) * 16)
        out.append(dict(page=page, over=over, rot=p.read(d + 0x0c, 2, True), parts=parts,
                        clut=np.frombuffer(bytes(p.vram[at:at + 32]), '<u2').tolist()))
    return out


def ps1_actors(p):
    """The actors on stage, compact: the chapel's reader (opening_scene_oracle.actors, the PS1
    actor table) without its sprite copies. x, z in source units (28 a tile), y the height
    (negative up), facing in 1/4096 turns, frame the sheet's frame, pal its body palette.
    The position is the one the game draws (battle_unit_copy_misc_data_xyz_values): the
    actor's own (+0x40) plus what its animation's script moved it by (+0x50, SEQ MoveUnit:
    Simon's step, Zalbag's run in 035) and the event's SpriteMove (+0x60: Agrias's run out).
    The table has 16 records; past them the reader saw other data as actors.
    What the game draws it with, read, not guessed (fft_decomp battle_unit_misc_data_t,
    battle_gfx_draw_unit_sprite_layers.c): sx, sy its place on the PS1's screen, ot its depth
    in the ordering table (the smaller, the nearer; 1 to 383, else not drawn), flip whether
    its body is mirrored, own the part of that mirror its facing does not explain (the event's
    MirrorSprite, its animation's), mount 1 a rider / 2 a mount and mate the other's id."""
    import opening_scene_oracle

    class Table:                    # the actor table copied once: per-byte reads of the live RAM
        base = 0x800b7308           # cost ~0.08 s a snapshot (a 15 s film took 41 s)
        o = p.addr(base)
        raw = bytes(p.ram[o:o + 24 * 0x440])

        def read(self, a, size=1, signed=False):
            return int.from_bytes(self.raw[a - self.base:a - self.base + size], 'little', signed=signed)
    out, t = [], Table()
    for u in opening_scene_oracle.actors(t, sprites=False):
        if u['slot'] >= ACTORS:
            continue
        b = t.base + 0x440 * u['slot']
        x, y, z = (u['xyz'][k] + t.read(b + 0x50 + 2 * k, 2, True) + t.read(b + 0x60 + 2 * k, 2, True) for k in range(3))
        mount = t.read(b + 0x130)
        own = t.read(b + 0x13f) ^ (0 if mount else t.read(b + 0x1f0, 2))     # a mounted pair skips the animation's
        if mount == 1:
            own = 0                                # a rider: its display flags alone
        out.append(dict(slot=u['slot'], id=u['id'], sheet=u['sheet'], x=x, y=y, z=z, tile=[x // 28, z // 28],
                        facing=u['facing'], frame=u['frame'], anim=u['animation'], pal=t.read(b + 7),
                        sx=t.read(b + 0x120, 2, True), sy=t.read(b + 0x122, 2, True), ot=t.read(b + 0x128, 4),
                        flip=(t.read(b + 0x12, 2) ^ own) >> 1 & 1, own=own >> 1 & 1, mount=mount,
                        **(dict(mate=t.read(b + 0x131)) if mount else {}),
                        **(dict(arms=arms) if (arms := ps1_arms(p, t, b)) else {})))
    return out


# the point the PS1 camera centres, g_battle_camera_integer_coords (fft_decomp battle.yaml):
# an SVECTOR x, y, z, recorded in each cast snapshot (the TI windows follow it)
PS1_CAMERA = 0x800f5b9c
PS1_YAW, PS1_ZOOM = 0x800a7786, 0x800c7ca0     # g_battle_camera_render_state.vy, g_battle_camera_zoom.vx
PARTY, PARTY_SIZE, PARTY_SLOTS = 0x80057f74, 0x100, 20    # g_main_party_data (fft_decomp unit.h)
LOAD_FORMATION = 0x08                                       # entd unit_flags: taken from the roster


def party_guests(scenario):
    """The named units the scenario's ENTD loads from the roster (unit flag LOAD_FORMATION
    0x08, a story sprite set), Ramza aside: the jump from cold boot brings Ramza alone, and a
    unit the roster lacks shows another sheet's frames (Dorter's Delita and Algus drew
    Wiegraf's). Team flags 0xc0 alone are not it: Orbonne's Agrias and Gafgarion carry them
    and come from the ENTD itself."""
    import chapter_census as cc
    c = cc.Census(disc_path())
    entd = c.rows[scenario]['entd']
    out = []
    for slot in range(16):
        b = c.d.entd(entd, slot)
        if b[0] and b[0] not in (1, 2, 3) and b[0] < 0x80 and b[1] & LOAD_FORMATION:
            out.append(dict(sprite=b[0], job=b[10], name_id=b[2]))
    return out


def join_party(p, guests):
    """Each guest written into a free party slot (party_id 0xff), copied from Ramza's record
    (slot 0) with its own sprite set, job and name: a reconstruction, not the real party."""
    have = {p.read(PARTY + PARTY_SIZE * k) for k in range(PARTY_SLOTS) if p.read(PARTY + PARTY_SIZE * k + 1) != 0xff}
    ramza = [p.read(PARTY + i) for i in range(PARTY_SIZE)]
    for g in guests:
        if g['sprite'] in have:
            continue
        k = next((k for k in range(PARTY_SLOTS) if p.read(PARTY + PARTY_SIZE * k + 1) == 0xff), None)
        if k is None:
            return
        rec = list(ramza)
        rec[0], rec[1], rec[2] = g['sprite'], k, g['job']
        rec[0xbe:0xce] = [0] * 16
        rec[0xce], rec[0xcf] = g['name_id'], 0
        for i, v in enumerate(rec):
            p.write(PARTY + PARTY_SIZE * k + i, v)
        have.add(g['sprite'])


def record_ps1(sid, limit=None, log=print):
    """The original, headless: cold boot, straight into the scenario, CIRCLE every 0.5 s while
    a message box is open, until the game leaves the scene's events. Pictures every PS1_STEP
    frames (JPEG) and track.json: the lines with the picture where each opens, the presses.
    A story battle is played to its end with every unit handed to the AI (oracle.ai_plays,
    CIRCLE every 1.5 s outside the boxes, START on the deployment screen), the player's side
    kept at full HP (the jump from cold boot brings Ramza alone): its dialogues before, inside and after the fight are
    filmed at full rate, the fight between them as a time-lapse (PS1_LAPSE, `lapses` in the
    track); the battle's own windows (ability names, rewards) are not lines."""
    import oracle
    s = scene(sid)
    out = WORK / sid / 'ps1'
    shutil.rmtree(out, ignore_errors=True)
    (out / 'frames').mkdir(parents=True)
    p = oracle.PSX(disc_path())
    t0 = time.time()
    target = s['scenario']
    battle = s['kind'] == 'battle'
    limit = limit or (90000 if battle else 40000)

    class Loaded(Exception):
        pass
    guests = party_guests(target)

    def press(f):
        if f > 300 and f % 60 < 4:
            return oracle.key('START') if (f // 60) % 3 == 0 else oracle.key('CIRCLE')
        return 0

    def hook(q, f):
        if f > 2000:
            if f == 2001:
                join_party(q, guests)
            if oracle.var(q, oracle.EVENT) in (0, target - 1):
                q.write(oracle.VARS + 4 * oracle.EVENT, target - 1, 4)
                q.write(oracle.VARS + 4 * oracle.NEXT, 1, 4)
            else:
                raise Loaded()
    try:
        oracle.run(p, 20000, press, hook)
        raise RuntimeError('scenario %s never loaded' % sid)
    except Loaded:
        pass
    log('ps1 %s: scenario loaded in %.1f s' % (sid, time.time() - t0))
    p.save(str(out / 'start.state'))
    lines, presses, active, since, n, cast = [], [], set(), 0, 0, []
    events = set(s['events'])
    # The place card a scene opens on, shown while its first event (a stub: map jump-in,
    # wait, end) runs, is loaded on the way from the world map, which the jump from cold boot
    # never runs: it still holds the new game's "Orbonne Monastery". Cut, not shown wrong;
    # scenario 1 is the new game's own, so its card is right.
    card = None if battle or target == 1 else target
    entered = False
    texts, quiet, lapses, last = {}, 0, [], False
    for f in range(limit):
        now_ = set()
        for w in range(6):
            b = WINDOWS + w * WINDOW_SIZE
            if p.read(b, 4, True) == 1:
                mid = p.read(b + 8, 4, True)
                if mid >= 0:
                    key = (oracle.var(p, oracle.EVENT), mid)
                    if key not in texts:
                        texts[key] = line_text(*key)
                    if not texts[key][1].startswith(NOT_A_LINE):    # a battle window, not the event's
                        now_.add(key)
        opened = sorted(now_ - active)
        for key in opened:
            speaker, text = texts[key]
            lines.append(dict(i=n, f=f, event=key[0], message=key[1], speaker=speaker, text=text))
        was = cast[-1]['units'] if cast else []
        blow = f % 2 == 0 and any(u.get('arms') for u in was)       # a blade's frames last 2 or 4
        units = ps1_actors(p) if opened or f % PS1_HOLD == 0 or f % PS1_MOVE == 0 or blow else None
        full = opened or f % PS1_HOLD == 0 or units is not None and moved(was, units)
        if units is not None and (full or gestured(was, units)):
            cast.append(dict(i=n, f=f, line=len(lines) - 1 if opened else None, units=units,
                             cam=[p.read(PS1_CAMERA + 2 * k, 2, True) for k in range(3)],
                             yaw=p.read(PS1_YAW, 2, True), zoom=p.read(PS1_ZOOM, 2, True)))
            if not full:
                cast[-1]['between'] = True         # only a gesture's frame changed
        since = 0 if now_ != active else since + 1
        active = now_
        down = bool(active) and since >= PS1_HOLD and (since - PS1_HOLD) % PS1_HOLD < 4
        if down and (since - PS1_HOLD) % PS1_HOLD == 0:
            presses.append(n)
        quiet = 0 if active else quiet + 1
        if battle:
            live = oracle.battle_live(p) >= 2
            if f % 30 == 0 and live:
                oracle.ai_plays(p)                # the player's units too, guests and joiners
            for u in range(21) if live else ():   # the player's side never falls: the jump brings
                a = oracle.UNITS + oracle.UNIT_SIZE * u   # Ramza alone. Byte 5: team (0x30, red
                t = p.read(a + 5)                 # 0x10 the enemy), 0x04 immortal (fft_decomp unit.h)
                hp, mx = p.read(a + 0x28, 2), p.read(a + 0x2a, 2)
                if t & 0x30 != 0x10 and 0 < hp <= mx <= 999:
                    p.write(a + 5, t | 0x04)
                    if hp < mx:
                        p.write(a + 0x28, mx, 2)
            down |= not active and f % 90 < 4     # victory and reward screens
            deploying = (not active and live and oracle.var(p, oracle.EVENT) == target
                         and p.read(oracle.TURN_UNIT) == 255)     # the scenario's setup, no turn yet
            if deploying and f % 180 < 4:
                p.pressed = oracle.key('START')   # the deployment screen: START, then CIRCLE (yes)
        if not (battle and deploying and f % 180 < 4):
            p.pressed = oracle.key('CIRCLE') if down else 0
        p.run()
        lapse = battle and quiet > PS1_QUIET and oracle.battle_live(p) >= 2
        if card is not None and oracle.var(p, oracle.EVENT) != card and (
                active or f % PS1_STEP == 0 and np.asarray(p.image().convert('L')).mean() > 12):
            card = None                   # past the stub, and the map is up (the card is on black)
        if card is None and f % (PS1_LAPSE if lapse else PS1_STEP) == 0:
            if lapse and (not lapses or lapses[-1][1] != n - 1):
                lapses.append([n, n])
            elif lapse:
                lapses[-1][1] = n
            p.image().save(out / 'frames' / ('%05d.jpg' % n), quality=88)
            n += 1
        ev = oracle.var(p, oracle.EVENT)
        entered |= ev in events
        # a battle's fight runs its own condition checks as events 0x190 and up: the next
        # scenario's events end it, or leaving its last event (then the town or the world map)
        last |= ev == max(events)
        over = (max(events) < ev < 0x100 or last and ev != max(events)) if battle else ev not in events
        if entered and over:
            log('ps1 %s: event %d at frame %d, the scene is over' % (sid, ev, f))
            break
    import extract
    import units
    seen = sorted({u['sheet'] for c in cast for u in c['units']})
    sheets = {str(k): list(v) for k, v in units.sheet_table(*extract.disc_files(disc_path()), seen).items()}
    track = dict(side='ps1', fps=60 / PS1_STEP, n=n, frames=f + 1, width=256, height=240, lines=lines,
                 presses=presses, hold_s=PS1_HOLD / 60, made=now(), seconds=round(time.time() - t0, 1),
                 sheets=sheets, cast=len(cast), lapses=lapses, lapse=PS1_LAPSE // PS1_STEP)
    (out / 'track.json').write_text(json.dumps(track, indent=1, ensure_ascii=False) + '\n')
    (out / 'cast.json').write_text(json.dumps(cast, separators=(',', ':')) + '\n')
    event('ps1-recorded', scene=sid, pictures=n, lines=len(lines))
    log('ps1 %s: %d frames, %d lines, %.1f s' % (sid, f + 1, len(lines), time.time() - t0))
    return track


# ---------------------------------------------------------------- the TI film

def _ti_run(prog, data, scenario, keys, frames, film=None):
    kf = data.parent / 'keys.txt'
    kf.write_text(''.join('%d ENTER\n%d\n' % (k, k + 2) for k in keys) or '0\n')
    cmd = [str(prog), '--scenario', str(scenario), '--headless', '--keys', str(kf), '--frames', str(frames)]
    if film:
        cmd += ['--film', str(film)]
    r = subprocess.run(cmd, cwd=data, env=dict(os.environ, TILOG='1'), capture_output=True, text=True, timeout=120)
    opens, done = [], False
    for ln in r.stderr.splitlines():
        m = re.match(r'tilog: dlg (\d+) (\d+) ([^|]*)\|(.*)', ln)
        if m:
            opens.append(dict(f=int(m[1]), beat=int(m[2]), speaker=m[3], text=m[4]))
        done |= 'scene done' in ln or 'scene skipped' in ln
    return opens, done


def film_ti(sid, limit=20000, log=print):
    """The TI scene player on the PC (the shipped scene set, the same code as the calculator's
    fftscn), headless, ENTER pressed every 0.5 s while a line is open: the presses are found a
    run at a time (a run is ~0.1 s), then one run films every frame (rt_sdl --film)."""
    if sid not in TI_SCENES:
        raise ValueError('scene %s has no TI side yet (SCENE_STUDIO.md: the scene extractor, M2)' % sid)
    cfg = TI_SCENES[sid]
    t0 = time.time()
    subprocess.run(['make', '-s', '-C', str(FFT / 'campaign'), cfg['program']], check=True,
                   capture_output=True)
    prog = FFT / 'campaign' / cfg['program']
    out = WORK / sid / 'ti'
    shutil.rmtree(out, ignore_errors=True)
    data = out / 'data'
    data.mkdir(parents=True)
    for folder in (FFT / 'opening/data', FFT / 'campaign/data'):
        for f in folder.glob('*.bin'):
            if not (data / f.name).exists():
                (data / f.name).symlink_to(f)
    keys, runs = [], 0
    while True:
        opens, done = _ti_run(prog, data, cfg['scenario'], keys, limit)
        runs += 1
        if done or not opens or runs > 400:
            break
        last = opens[-1]['f']
        after = [k for k in keys if k > last]
        if len(after) >= 8:                  # a line that no press closes: stop there
            break
        keys.append(last + TI_HOLD * (len(after) + 1))
    film = out / 'film.raw'
    opens, done = _ti_run(prog, data, cfg['scenario'], keys, limit, film)
    raw = np.fromfile(film, np.uint8).reshape(-1, 100, 40)
    (out / 'frames').mkdir()
    from PIL import Image
    px = np.stack([(raw >> s) & 3 for s in (6, 4, 2, 0)], -1).reshape(-1, 100, 160)
    for i, fr in enumerate(px):
        Image.fromarray(GREYS[fr]).save(out / 'frames' / ('%05d.png' % i), optimize=True)
    film.unlink()
    beats = json.loads((FFT / cfg['beats']).read_text()) if cfg.get('beats') else []
    lines = []
    for o in opens:
        b = beats[o['beat']] if o['beat'] < len(beats) else {}
        lines.append(dict(i=o['f'], f=o['f'], beat=o['beat'], event=b.get('event'), message=b.get('message'),
                          speaker=o['speaker'], text=o['text']))
    track = dict(side='ti', fps=TI_HZ, n=len(px), frames=len(px), width=160, height=100, lines=lines,
                 presses=keys, hold_s=TI_HOLD / TI_HZ, done=done, runs=runs, made=now(),
                 seconds=round(time.time() - t0, 1), source=cfg['note'])
    (out / 'track.json').write_text(json.dumps(track, indent=1, ensure_ascii=False) + '\n')
    shutil.rmtree(data)
    (out / 'keys.txt').unlink(missing_ok=True)
    event('ti-filmed', scene=sid, frames=len(px), lines=len(lines))
    log('ti %s: %d frames, %d lines, %d runs, %.1f s' % (sid, len(px), len(lines), runs, time.time() - t0))
    return track


def track(sid, side):
    p = WORK / sid / side / 'track.json'
    return json.loads(p.read_text()) if p.exists() else None


def cast(sid):
    """The PS1 film's actors: a snapshot at each line and every 0.5 s (cast.json), and the
    sheets' names and files (track.json)."""
    a, p = track(sid, 'ps1'), WORK / sid / 'ps1' / 'cast.json'
    return dict(sheets=(a or {}).get('sheets', {}), cast=json.loads(p.read_text()) if p.exists() else [])


# ---------------------------------------------------------------- the gates before a rip

SPRITE_STUDIO = dict(port=8091, path='/sprites/')   # its page on the Studio server (hub.py)


def _scene_poses(ss, sid):
    """{person: {'sheet', 'poses': {pose ids}, 'unknown': [uses]}} the scene plays, from the
    Sprite Studio's census of the event scripts (scene_poses.uses: every UnitAnim, WalkToAnim
    and UnitAnimRotate of the scenario's events); event extras on a borrowed body left out,
    as the Sprite Studio does. A pose id is the Sprite Studio's: the SHP frame, or
    'E<bank>:<frame>' for an EVTCHR bank's frame. An animation given to every unit at once
    counts, in a scene, for the people the film shows: the ENTD also holds units it never
    draws (033's chocobo). In a battle it adds nobody: the fighters are the battle banks'."""
    out = {}
    shown = {ss._owner(u['sheet']) for s in cast(sid)['cast'] for u in s['units']}
    for u in ss._scene_uses():
        if u['scenario'].lower() != sid or ss.extra(u):
            continue
        key = ss._owner(u['sheet']) if u.get('sheet') is not None else None
        if u.get('everyone') and (u.get('kind') == 'battle' or shown and key not in shown):
            continue
        e = out.setdefault(key if key is not None else ('?', u.get('sheet')),
                           dict(sheet=u.get('sheet'), poses=set(), unknown=[]))
        if key is None:
            e['unknown'].append(u)
            continue
        if not ss.person(key).get('opens', True):  # a body the Sprite Studio does not open yet
            e['closed'] = True
            continue
        if u['source'] == 'sheet':
            i = ss.person(key)['canonical']
            a = next((a for a in ss.anims(i) if a['id'] == u['anim']), None)
            steps = [st for f in a['facings'] for st in f['steps']] if a else []
            e['poses'] |= {ss.pose_id(st['frame']) for st in steps}
        elif u['bank'] is None:
            e['unknown'].append(u)                  # an EVTCHR gesture whose bank is not known
        else:
            tl = ss.timeline('E%d' % u['bank'], u['anim'] - (500 if u['anim'] < 600 else 600))
            e['poses'] |= {ss.pose_id(st['frame'], u['bank']) for st in tl['steps']}
        if not e['poses'] and not e['unknown']:
            e['unknown'].append(u)                  # an animation with no frame
    return out


def owned(m, sid=None):
    """What the game already holds of map m, read before anything is ripped (the user, 2026-12-28:
    « faut que tu fasses ces checks avant »): [(what, what to do with it)]. sid: the scene about
    to be ripped, left out of the list."""
    import scene_stage
    import scenes as packed
    out, route = [], scene_stage.battle_route(m)
    if route:
        out.append(('the battle of route %s is fought on map %d' % (route, m),
                    'its four views are in the package: read them in place, 0 byte, with their scrolls and turns'))
    in_game = {shot.split('.')[0]: scene_stage.record(shot) for shot in ['001', '007'] +
               [x for c in packed.CHAPTER for x in scene_stage.shots(c[0])]}
    for s in catalogue():
        if s['map'] != m or s['scene'] == sid:
            continue
        if s['kind'] == 'battle':
            if not route:
                out.append(('battle %s is fought on map %d, not in the package yet' % (s['scene'], m),
                            'rip the battle first: this scene shows its views'))
            continue
        r = next((r for k, r in in_game.items() if k.split('@')[0] == s['scene']), None)
        if r:
            out.append(('scene %s shows map %d in the game: view %d, trim %s, window %s' % (s['scene'], m, r['view'], r['trim'], r['window']),
                        'take the same view, trim, outline and window: one stored picture (scenes.linked)'))
        else:
            cut = value(s['scene'], 'trim')
            out.append(('scene %s will show map %d too%s' % (s['scene'], m, ', trim %s' % cut if cut else ''),
                        'rip both on one view, trim, outline and window: one stored picture (scenes.linked)'))
    return out


def gates(sid):
    """The three preconditions of a scene rip (the user, 2026-12-19), each approved by the
    user in a tool: 1. the view (this Studio's map step: view, trim and frame approved, not a
    default; for a battle's dialogues, the battle map approved in the map Studio), 2. the characters (each person of the scene with its look approved in the
    Sprite Studio), 3. the poses (each pose the scene plays with a verdict, kept or dropped,
    approved there). The scene rip (beats, M2b) starts only when all three are green."""
    sid = sid.lower()
    sc_ = scene(sid)
    if sc_['kind'] == 'battle':
        # a battle's dialogues play on the battle map itself, its four views ripped and
        # approved in the map Studio (catalog progress approved or shipped)
        import catalog
        st = catalog.progress().get(str(sc_['map']), {}).get('state', 'todo')
        view = dict(ok=st in ('approved', 'shipped'), missing=[] if st in ('approved', 'shipped') else
                    ['carte %d (Studio cartes : %s)' % (sc_['map'], st)], battle_map=st,
                    **items.ref(items.ident('map', sc_['map'])))
    else:
        ds = record(sid)['decisions']
        m, st = map_state(sid)                   # a battle map: its rip approved there, no trim here
        todo = [k for k in (('view', 'frame') if m else ('view', 'trim', 'frame'))
                if ds[k].get('state') != 'approved' or ds[k].get('author') == 'default']
        if m and st not in ('approved', 'shipped'):
            todo.append('carte %d (Studio cartes : %s)' % (m, st))
        view = dict(ok=not todo, missing=todo)
    try:
        import spritestudio as ss
    except ImportError:
        why = 'Studio de sprites absent de cet arbre (feat/fft-sprite-studio pas encore fusionnée)'
        return dict(view=view, characters=dict(ok=False, unavailable=why),
                    poses=dict(ok=False, unavailable=why), ready=False, sprites=SPRITE_STUDIO)
    import lookposes
    chars, poses = [], []
    for key, e in sorted(_scene_poses(ss, sid).items(), key=lambda kv: str(kv[0])):
        if not isinstance(key, str):
            chars.append(dict(person=None, sheet=e['sheet'], ok=False,
                              why='feuille %s inconnue du Studio de sprites' % e['sheet']))
            continue
        if e.get('closed'):
            chars.append(dict(person=key, name=ss.person(key)['name'], sheet=e['sheet'], ok=False,
                              why='corps pas encore ouvert dans le Studio de sprites (non humain)'))
            continue
        rec = ss.record(key)
        look = ss.look_record(key, rec) or {}
        chars.append(dict(person=key, name=ss.person(key)['name'], sheet=e['sheet'],
                          **items.ref(items.ident('char', key)),
                          look=look.get('state'), ok=look.get('state') == 'approved',
                          why=None if look.get('state') == 'approved' else
                          'look %s' % (look.get('state') or 'pas encore choisi')))
        ok = lookposes.allowed(e['sheet'], rec)          # seen in a film, or approved in a batch
        for pid in sorted(e['poses'], key=ss._order):
            if lookposes.drawn_in(key, pid, sid) is False:
                continue                            # never drawn on the TI: nothing to judge
            v = rec['poses'].get(pid, {}).get('verdict') or {}
            poses.append(dict(person=key, pose=pid, verdict=v.get('value'), state=v.get('state'),
                              ok=v.get('state') == 'approved' or pid in ok, **items.ref(items.ident('pose', key, pid))))
        for u in e['unknown']:
            poses.append(dict(person=key, pose=None, anim=u['anim'], event=u['event'], ok=False,
                              why='geste %d (événement %s) : banque EVTCHR inconnue' % (u['anim'], u['event'])))
    c = dict(ok=bool(chars) and all(x['ok'] for x in chars), items=chars)
    p = dict(ok=(bool(poses) or sid in lookposes.traced()) and all(x['ok'] for x in poses), items=poses)
    return dict(view=view, characters=c, poses=p, ready=view['ok'] and c['ok'] and p['ok'],
                sprites=SPRITE_STUDIO)


VIEW_KEYS = dict(view='angle de vue', trim='murs', frame='cadre')


def ti_why(sid, g=None):
    """Why a scene has no TI film yet and what comes next, in the user's words (the web client
    and the console say the same); None when it has one."""
    sid = sid.lower()
    if (WORK / sid / 'ti' / 'track.json').exists():
        return None
    if sid in TI_SCENES:
        return 'Scène TI livrée, pas encore filmée : « fft-scenes record %s --ti » (~40 s).' % sid
    try:
        g = g or gates(sid)
    except Exception as x:          # the gates read the other Studios: said, not fatal
        return "Pas encore de scène TI : l'extracteur de scènes (M2b) la produira ; portes illisibles (%s)." % x
    if g['ready']:
        return ("Pas encore de scène TI : les trois portes sont vertes, la scène attend "
                "l'extracteur de scènes (M2b, pas encore écrit).")
    miss = []
    if not g['view']['ok']:
        miss.append('vue (%s)' % ', '.join(VIEW_KEYS.get(m, m) for m in g['view']['missing']))
    for name, done, x in (('persos', 'validés', g['characters']), ('poses', 'validées', g['poses'])):
        if 'unavailable' in x:
            miss.append('%s : %s' % (name, x['unavailable']))
        elif not x['items']:
            miss.append('%s : aucun repéré dans le film PS1' % name)
        elif not x['ok']:
            miss.append('%s %d/%d %s' % (name, sum(i['ok'] for i in x['items']), len(x['items']), done))
    return ("Pas encore de scène TI : l'extracteur de scènes (M2b) la produira quand les trois "
            "portes seront vertes. Il manque : %s." % ' · '.join(miss))


def frame_path(sid, side, i):
    return WORK / sid / side / 'frames' / ('%05d.%s' % (i, 'jpg' if side == 'ps1' else 'png'))


# ---------------------------------------------------------------- the timeline

def timeline(sid):
    """The PS1 film is the clock (the original's own pacing); the TI follows it, anchored at
    each line both sides open (same event and message), linear in between."""
    a, b = track(sid, 'ps1'), track(sid, 'ti')
    out = dict(ps1=a and dict({k: a[k] for k in ('n', 'fps', 'width', 'height', 'presses', 'hold_s')},
                              lapses=a.get('lapses', []), lapse=a.get('lapse', 1)),
               ti=b and {k: b[k] for k in ('n', 'fps', 'width', 'height', 'presses', 'hold_s')},
               lines=[], anchors=[])
    if not a:
        return out
    tl = {(x['event'], x['message']): x for x in (b['lines'] if b else []) if x.get('event') is not None}
    used = set()
    for x in a['lines']:
        k = (x['event'], x['message'])
        y = tl.get(k)
        row = dict(ps1=x['i'], event=x['event'], message=x['message'], speaker=x['speaker'], text=x['text'],
                   ti=y['i'] if y else None, ti_speaker=y['speaker'] if y else None, ti_text=y['text'] if y else None)
        out['lines'].append(row)
        if y and k not in used and (not out['anchors'] or y['i'] > out['anchors'][-1][1]):
            out['anchors'].append([x['i'], y['i']])
            used.add(k)
    out['ti_only'] = [dict(ti=y['i'], speaker=y['speaker'], text=y['text']) for k, y in tl.items() if k not in used]
    if b:   # the ends: before the first line and after the last, each side's own length
        first = out['anchors'][0] if out['anchors'] else [0, 0]
        lead = max(0, first[1] - round(first[0] * b['fps'] / a['fps']))
        out['anchors'] = [[0, lead]] + out['anchors'] + [[a['n'] - 1, b['n'] - 1]]
    return out


def ti_at(tl, i):
    """The TI frame shown at PS1 picture i (the same rule as the web client)."""
    an = tl['anchors']
    for (p0, t0), (p1, t1) in zip(an, an[1:]):
        if p0 <= i <= p1:
            return round(t0 + (t1 - t0) * (i - p0) / max(1, p1 - p0))
    return an[-1][1] if an else 0


# ---------------------------------------------------------------- the map step

# The scene picture's recipe (tools/scene_picture.py): the shipped chapel's, generalised to any
# scene map; renders are kept for the four views of one trim (~13 MB a render, ~3 s).
_renders = {}


def scene_picture(sid, rot=None, trim='record', canvas=None, outline=None):
    """The scene's picture for one view, whole canvas: grey levels (0 white .. 3 black), the
    PS1 reference in the source colours (unlit), the six planes the scene player reads, the
    canvas (SC_OY, rows) they were drawn on and the furniture found (labels, objects); outline
    ('record': the decision in force, or a value) draws its rings and takes out the objects it
    removes (found still lists them, for the pages; diag: the depth of what is drawn).
    On a battle map (battle_map): no trim, no outline, no furniture listed, and the map Studio's
    greys once the map is ripped (map_rip; `rip` names it, None: the scene recipe's, for now).
    On any other map: the look the user gave it in the map Studio, once there is one; an indoor
    one (the map Studio's `indoor` decision) is black where nothing is drawn, as on the PS1 (sp.indoors), any
    other and every battle map white (the user, 2026-12-28). `blank`: where nothing is drawn,
    `around`: its grey."""
    import extract
    import scene_picture as sp
    m = scene(sid)['map']
    rot = value(sid, 'view') if rot is None else rot
    if trim == 'record':
        trim = value(sid, 'trim')
    if outline == 'record':
        outline = value(sid, 'outline')
    fought, sky, over = battle_map(sid), (outline or {}).get('sky'), (outline or {}).get('over')     # (over: sp.sky's sun and clouds)
    if fought:
        trim = outline = None

    def rendered(trim, canvas):
        key = (m, rot, json.dumps(trim, sort_keys=True), canvas)
        if key in _renders:
            _renders[key] = _renders.pop(key)          # the last used kept longest (the crop page's)
        else:
            while len(_renders) >= 4:
                _renders.pop(next(iter(_renders)))
            disc, files = extract.disc_files(disc_path())
            _renders[key] = sp.render(disc, files, m, rot, trim, canvas, found=True)
        return _renders[key]
    with _render, _ms()._render:                       # extract's globals: the map Studio's renders too
        r = full = rendered(trim, canvas)
        gone = sorted(k for k, st in ((outline or {}).get('objects') or {}).items() if st == sp.REMOVE)
        if gone:                                       # on the same canvas: the window does not move
            r = rendered(dict(trim or dict(view=rot), remove=gone), full[4])
    p = dict(sp.picture(*r, outlined=outline), found=full[5], diag=r[1], rip=None)
    if fought:
        p['found'] = (np.full_like(full[5][0], -1), [])
        mr = map_rip(sid, rot)
        if mr:
            sp.repaint(p, *mr)
            p['rip'] = fought
    elif map_look(sid) is not None:
        sp.repaint(p, *map_rip(sid, rot, dict(trim or dict(view=rot), remove=gone) if gone else trim),
                   found=r[5], outlined=outline)
        p['rip'] = m
    elif (outline or {}).get('edges'):                 # the battle maps' lines (skill fft-visual-design)
        t = dict(trim or dict(view=rot), remove=gone) if gone else trim
        own = p['grey'] if outline.get('own') else None
        sp.repaint(p, *sp.look_greys(m, rot, t, outline['edges'], p if outline.get('own') else None,
                                       outline.get('tone')))
        if (outline.get('mix') or {}).get('ground'):
            first, c = p['grey'], r[2][extract.K // 2::extract.K, extract.K // 2::extract.K]
            ground = (r[5][2] <= outline['mix']['ground']) & ~np.isin(c // 16, _ms().water_palettes(m))
            sp.repaint(p, *sp.look_greys(m, rot, t, outline['edges'], sp.picture(*r, outlined=dict(tone=outline['mix']['tone']))))
            p['grey'] = np.where(ground, p['grey'], first).astype(np.uint8)
        if own is not None:                            # a ringed object keeps its own drawing, no line across it
            ringed = [i for i, o in enumerate(r[5][1]) if outline.get('objects', {}).get(o['key'])]
            p['grey'] = np.where(np.isin(r[5][0], ringed), own, p['grey']).astype(np.uint8)
        sp.repaint(p, p['grey'], p['canvas'][0], found=r[5], outlined=outline)
        if outline.get('rug'):                         # a carpet named by its tiles (sp.rug)
            import scenecrop
            (x0, z0, x1, z1), h = outline['rug']['tiles'], outline['rug']['level']
            nx, nz, _ = scenecrop._geometry(m)
            sp.rug(p, [scenecrop.screen(t, h, rot, nx, nz, p['canvas'][0]) for t in
                       ((x0 - .5, z0 - .5), (x1 + .5, z0 - .5), (x1 + .5, z1 + .5), (x0 - .5, z1 + .5))],
                   outline['rug'].get('light', False))
    p['blank'], p['around'] = p['grey'] == 0, 0
    if not fought and _ms().decision(m, 'indoor'):
        p['blank'] = (p['rgb'] == 255).all(2)          # a white texel is at most 248
        p['around'] = 3
        sp.repaint(p, sp.indoors(p['grey'], p['blank']), p['canvas'][0])
    if sky:                                            # (a battle's bank: where it is white and has no depth)
        sp.sky(p, *sky, void=(p['grey'] == 0) & (np.unpackbits(np.bitwise_or.reduce(p['planes'][2:]), axis=1) == 0) if fought else None,
               **(over or {}))
    return p


def view_picture(sid, kind, rot, trim='record'):
    """One view of the scene map, kind 'ps1' (the source colours, unlit) or 'ti' (the scene
    picture's greys), under the scene's trim (or the one given, to preview it), whole canvas:
    the 100-row TI frame is the scene's window."""
    p = scene_picture(sid, rot, trim)
    return p['rgb'] if kind == 'ps1' else GREYS[p['grey']]


def default_frame(sid):
    """The window a scene opens on: 160 x 100, centred on the trimmed view's terrain."""
    pic = scene_picture(sid, value(sid, 'view'))['blank']
    ys, xs = np.nonzero(~pic)
    if not len(xs):
        return dict(x=80, y=0, w=160)
    cx, cy = (xs.min() + xs.max()) // 2, (ys.min() + ys.max()) // 2
    return dict(x=int(np.clip(cx - 80, 0, pic.shape[1] - 160)) // 8 * 8, y=int(np.clip(cy - 50, 0, pic.shape[0] - 100)), w=160)


def frame_value(sid):
    """The decided window, else the shipped one (a record made before M2c kept None), else a
    first guess."""
    return value(sid, 'frame') or SEEDS.get(sid, {}).get('frame') or default_frame(sid)


def rip(sid, log=print):
    """The scene map ripped for its one view, as the scene player stores a picture: the six
    planes (two colours, two depth layers) cut to the frame, ZX0-packed (scene-picture.bin).
    A scene the TI ships is the round-trip's proof: its picture must come back byte for byte."""
    import extract
    import scene_picture as sp
    from PIL import Image
    rot = value(sid, 'view')
    fr = frame_value(sid)
    p = scene_picture(sid, rot, outline='record')
    pl, g = p['planes'], p['grey']
    cols = sp.window(pl, fr['x'], fr['y'], fr['w'], around=p['around'])
    # the greys through the same window: a pixel column per plane, 40 byte columns wide
    cut = sp.window(g.reshape(-1, 40, 8).transpose(2, 0, 1), fr['x'], fr['y'], fr['w']).transpose(1, 2, 0)
    cut = cut.reshape(100, fr['w'])
    packed = extract.zx0pack.pack(cols.tobytes())
    out = WORK / sid / 'rip'
    out.mkdir(parents=True, exist_ok=True)
    (out / 'scene-picture.bin').write_bytes(packed)
    Image.fromarray(GREYS[cut]).save(out / 'picture.png')
    Image.fromarray(GREYS[g]).save(out / 'view.png')
    trim = value(sid, 'trim')
    full = scene_picture(sid, rot, trim=None, canvas=p['canvas'])['blank']
    rep = dict(view=rot, frame=fr, trim=trim, canvas=list(p['canvas']), planes=int(pl.shape[0]), raw=cols.size, zx0=len(packed),
               ink=int((cut > 0).sum()), trimmed_pixels=int((~full & p['blank']).sum()), made=now(),
               note='two colour planes and %d depth layers, as the scene player reads them' % sp.LAYERS)
    shipped = TI_SCENES.get(sid, {}).get('picture')
    if shipped and (FFT / shipped).exists():
        ref = (FFT / shipped).read_bytes()
        rep['shipped'] = dict(file=shipped, bytes=len(ref), equal=ref == packed)
    (out / 'report.json').write_text(json.dumps(rep, indent=1) + '\n')   # not in the record:
    event('rip', scene=sid, view=rot, zx0=len(packed))
    log('rip %s: view %d, %dx100 at (%d,%d), %d planes, %d bytes ZX0 (raw %d)%s'
        % (sid, rot, fr['w'], fr['x'], fr['y'], rep['planes'], len(packed), rep['raw'],
           '' if 'shipped' not in rep else '; %s: %s' % (rep['shipped']['file'], 'identical, byte for byte'
                                                         if rep['shipped']['equal'] else 'DIFFERENT')))
    return rep


def png(arr):
    import io
    from PIL import Image
    b = io.BytesIO()
    Image.fromarray(arr).save(b, 'PNG')
    return b.getvalue()
