#!/usr/bin/env python3
"""The Scene Studio's rules without the disc (part of `make studio-test`, well under a second):
records and decisions (the user's approved, Claude's proposed and not in force), notes and
replies, the timeline's anchors and the TI clock between them, the trim's polygon rule, the
rip's cut of the six planes."""
import json
import os
import sys
import tempfile
from pathlib import Path

import numpy as np

os.environ['FFT_STUDIO_SANDBOX'] = tempfile.mkdtemp(prefix='scenes-test-')
sys.path.insert(0, str(Path(__file__).resolve().parent))
import testkit             # noqa: E402
testkit.seed(os.environ['FFT_STUDIO_SANDBOX'], 'maps', 'ledger')   # the pinned records, never the live ones
import scenestudio as sc   # noqa: E402
import extract        # noqa: E402

# the catalogue: the census's scenes, the chapel first, its TI side known
s = sc.scene('1')
assert (s['map'], s['events'], s['ti']) == (62, [1, 2], True), s
assert sc.scene('01C')['map'] == 9
# ...and the story battles, whose events carry the battle's dialogues
assert (sc.scene('001')['kind'], sc.scene('003')['kind'], sc.scene('003')['map']) == ('scene', 'battle', 56)
assert sum(x['kind'] == 'battle' for x in sc.catalogue()) == 55

# decisions: the shipped chapel's seed; the user's land approved, Claude's proposed
assert sc.value('001', 'view') == 2 and sc.value('001', 'trim') == dict(view=2, walls=2, hmax=9)
sc.decide('001', 'view', 1, author='claude', note='try')
assert sc.record('001')['decisions']['view']['state'] == 'proposed'
assert sc.value('001', 'view') == 2, 'a proposal is not in force'
sc.set_state('001', 'view', 'rejected')
assert sc.value('001', 'view') == 2 and sc.record('001')['decisions']['view']['state'] == 'approved'
sc.decide('001', 'view', 3)
assert sc.value('001', 'view') == 3
assert sc.value('001', 'trim')['view'] == 3, 'the trim follows the view'
for key, bad in (('view', 4), ('frame', dict(x=0, y=0, w=200)), ('trim', dict(walls=9)), ('trim', dict(walls=[1, 2, 3])), ('look', 1)):
    try:
        sc.decide('001', key, bad)
        raise AssertionError('accepted %s=%r' % (key, bad))
    except ValueError:
        pass
sc.decide('001', 'view', 2, author='user', state='locked')
try:
    sc.decide('001', 'view', 0, author='claude')
    raise AssertionError('a locked decision took a proposal')
except ValueError:
    pass

# notes: the user's open, Claude's reply answers, done closes
n = sc.annotate('001', 'trop sombre', t=120, side='ti')
assert n['state'] == 'open' and sc.open_notes('001')[0]['id'] == n['id']
x = sc.ask('001', 'note', n['id'])
# undo / redo: a view change (which moves the trim's view) undone and done again in one step
v0 = sc.record('001')['decisions']['view']['value']
sc.decide('001', 'view', 3 if v0 != 3 else 1)
v1 = sc.record('001')['decisions']['view']['value']
sc.undo('001')
assert sc.record('001')['decisions']['view']['value'] == v0 and len(sc.record('001')['redo']) == 1
sc.undo('001', 'redo')
assert sc.record('001')['decisions']['view']['value'] == v1 and not sc.record('001')['redo']
sc.undo('001')
try:
    sc.undo('001', 'redo'); sc.undo('001', 'redo')
    raise AssertionError('a second redo')
except ValueError:
    pass
sc.undo('001')
assert sc.ask('001', 'note', n['id']) == x and sc.ask('001', 'notes')['id'] == x['id'] + 1   # the same twice is one
assert [s for s, _ in sc.asks()] == ['001', '001']
assert sc.reply('001', n['id'], 'Fait.')['state'] == 'answered'
assert not sc.asks()            # Claude's reply closes the note's request, and 'notes' (none open)
assert sc.reply('001', n['id'], '', author='user', state='done')['state'] == 'done'
assert not sc.open_notes('001')

# the timeline: PS1 is the clock, anchored at the lines both sides open
for side, tr in (('ps1', dict(n=1000, fps=30, width=256, height=240, presses=[], hold_s=.5, lines=[
        dict(i=100, event=2, message=0, speaker='A', text='a'),
        dict(i=400, event=2, message=1, speaker='B', text='b'),
        dict(i=700, event=2, message=2, speaker='C', text='c')])),
        ('ti', dict(n=300, fps=32, width=160, height=100, presses=[], hold_s=.5, lines=[
            dict(i=60, event=2, message=0, speaker='A', text='a'),
            dict(i=90, event=2, message=2, speaker='C', text='c')]))):
    d = sc.WORK / 'zzz' / side
    d.mkdir(parents=True)
    (d / 'track.json').write_text(json.dumps(tr))
tl = sc.timeline('zzz')
assert tl['anchors'] == [[0, 0], [100, 60], [700, 90], [999, 299]], tl['anchors']
assert [r['ti'] for r in tl['lines']] == [60, None, 90]
assert sc.ti_at(tl, 100) == 60 and sc.ti_at(tl, 400) == 75 and sc.ti_at(tl, 999) == 299

# the cast: none before a film records it, then the film's snapshots and its sheet names
assert sc.cast('zzz') == dict(sheets={}, cast=[])
(sc.WORK / 'zzz/ps1/cast.json').write_text(json.dumps([dict(i=0, f=0, line=None, units=[dict(sheet=7)])]))
tr = json.loads((sc.WORK / 'zzz/ps1/track.json').read_text()); tr['sheets'] = {'7': ['Algus', 'BATTLE/ARU.SPR', 'TYPE1']}
(sc.WORK / 'zzz/ps1/track.json').write_text(json.dumps(tr))
assert sc.cast('zzz')['sheets']['7'][0] == 'Algus' and sc.cast('zzz')['cast'][0]['units'] == [dict(sheet=7)]

# the trim: walls on the camera's tile rows (view 2: low x and z) and everything above hmax
def poly(x, z, h0, h1):
    v = np.array([[x * 28, -h0 * 12, z * 28], [x * 28, -h1 * 12, z * 28], [x * 28 + 1, -h1 * 12, z * 28]], float)
    return (v, None, 0, 0)
P = [poly(1, 5, 0, 4), poly(5, 5, 0, 4), poly(5, 5, 10, 11), poly(5, 1, 2, 2.5)]
assert extract.trimmed(P, 10, 10, None) == set()
assert extract.trimmed(P, 10, 10, dict(view=2, walls=2, hmax=9)) == {0, 2}
assert extract.trimmed(P, 10, 10, dict(view=0, walls=2, hmax=None)) == set()
assert extract.trimmed(P, 10, 10, dict(view=1, walls=6, hmax=None)) == {0, 1}   # view 1: high x or low z
# a pair: [left (u), right (w)]; a wall on the row line itself goes (x = 8 is the line 2 rows in)
assert extract.trimmed(P + [poly(8, 3, 0, 4)], 10, 10, dict(view=0, walls=[2, 0], hmax=None)) == {4}
assert extract.trimmed(P + [poly(8, 3, 0, 4)], 10, 10, dict(view=0, walls=[0, 2], hmax=None)) == set()
assert sc._valid('trim', dict(view=2, walls=[1, 4], hmax=8.08)) == dict(view=2, walls=[1, 4], hmax=9)
# caps: on the cut rows, what floats more than 1 above its tile's lowest polygon goes too (a
# wall's flat top); the floor stays; without caps (the shipped chapel) nothing more
Q = [poly(5, 1, 0, .5), poly(5, 1, 6, 6.5), poly(5, 5, 6, 6.5)]
assert extract.trimmed(Q, 10, 10, dict(view=2, walls=2, hmax=None)) == set()
assert extract.trimmed(Q, 10, 10, dict(view=2, walls=2, hmax=None, caps=True)) == {1}, 'off the cut rows: kept'
assert sc._valid('trim', dict(view=2, walls=1, hmax=8, caps=1)) == dict(view=2, walls=1, hmax=8, caps=True)
# the rip: six planes cut to the frame, byte columns outside the canvas blank (the chapel's
# 224-pixel window starts 24 pixels left of it), packed as the scene player reads a picture
fake = np.arange(40, dtype=np.uint8)[None, None, :].repeat(212, 1).repeat(6, 0) + 1
real_picture = sc.scene_picture
sc.scene_picture = lambda sid, rot=None, trim='record', canvas=None, outline=None: dict(
    grey=np.zeros((212, 320), np.uint8), planes=fake, canvas=(64, 212), around=0,
    blank=np.zeros((212, 320), bool), found=(np.full((212, 320), -1), []))
assert sc.frame_value('001') == dict(x=-24, y=48, w=224), 'the shipped window when none is decided'
packed = []
pack, extract.zx0pack.pack = extract.zx0pack.pack, lambda raw: packed.append(raw) or b'z'
rep = sc.rip('001', log=lambda *a: None)
extract.zx0pack.pack = pack
cols = np.frombuffer(packed[0], np.uint8).reshape(6, 100, 28)
assert rep['planes'] == 6 and rep['raw'] == 6 * 100 * 28 and rep['zx0'] == 1
assert (cols[:, :, :3] == 0).all() and (cols[:, :, 3:] == np.arange(1, 26, dtype=np.uint8)).all()
# the furniture outline: a one-pixel ring around each object given a style, in that style;
# no style and no decision leave the picture as it was; names P/S/L left to right
import scene_picture as sp_  # noqa: E402
g0, lab = np.full((6, 6), 2, np.uint8), np.full((6, 6), -1, np.int16)
lab[2:4, 2:4] = 0
lab[0, 5] = 1
objs = sp_.named(lab, [dict(key='2.2', level=1), dict(key='5.0', level=1), dict(key='9.9', level=2)])
assert [(o['name'], o['at']) for o in objs] == [('P1', (2, 2)), ('P2', (5, 0)), ('S1', None)]
ring = np.zeros((6, 6), bool)
ring[1:5, 2:4] = ring[2:4, 1:5] = True
ring &= lab != 0
def drawn(style):
    return sp_.outline(g0, lab, objs, dict(objects={'2.2': style}))
assert (sp_.outline(g0, lab, objs, None) == g0).all() and (drawn(None) == g0).all()
assert ((drawn('white') == 0) == ring).all() and ((drawn('light') == 1) == ring).all()
assert ((drawn('black') == 3) == ring).all() and (drawn('dark')[ring] == 2).all()
assert (drawn('inverse')[ring] == 0).all() and (drawn('soft')[ring] == 1).all(), 'on the dark greys: white, light'
assert (sp_.outline(np.zeros((6, 6), np.uint8), lab, objs, dict(objects={'2.2': 'inverse'}))[ring] == 3).all()
assert ((drawn('dotted') == 0) == (ring & ~(np.add.outer(np.arange(6), np.arange(6)) & 1).astype(bool))).all()
assert set(zip(*np.nonzero(drawn('under') == 0))) == {(4, 2), (4, 3)}, 'under: the row below only'
# carpets, found by colour tile by tile: a 2 x 2 blue rug on a brown floor is one; a
# patch at the map's edge or a one-tile strip is not
def tile(x, z, pal_):                      # a floor tile, as the shipped polygons are: two triangles
    v = np.array([[x, 0, z], [x + 1, 0, z], [x, 0, z + 1], [x + 1, 0, z + 1]], float) * [28, 1, 28]
    uv = [(0, 0), (4, 0), (0, 4)]
    return [(v[[0, 1, 2]], uv, pal_, 0), (v[[1, 3, 2]], uv, pal_, 0)]
pals = np.zeros((16, 16), np.uint16)
pals[1, 1], pals[7, 1], pals[8, 1] = 8 | 4 << 5 | 2 << 10, 2 | 2 << 5 | 20 << 10, 20 | 20 << 5 | 20 << 10
texs = np.ones((1024, 256), np.uint8)
fl = [t for z in range(6) for x in range(6)
      for t in tile(x, z, 7 if 2 <= x < 4 and 2 <= z < 4 else 8 if x < 2 and z < 1 or x == 5 and 1 <= z < 4 else 1)]
rugs = sp_.carpets(fl, texs, pals, (), [0] * 36, 6, 6)
assert [(r['key'], r['tiles'], r['level']) for r in rugs] == [('t2.2', 4, 6)], rugs
assert len(rugs[0]['polys']) == 8
assert sp_.LETTERS[6] == 'T' and sp_.LETTERS[7] == 'C' and sp_.PROPOSED[7] == 'white' and sp_.LETTERS[5] == 'D' and sp_.LETTERS[3] == 'V'
assert set(zip(*np.nonzero(drawn('right') == 0))) == {(2, 4), (3, 4)}, 'right: the column right of it only'
assert sc._valid('outline', dict(objects={'2.2': 'white', '5.0': None, '1.1': 'dotted'})) == dict(
    objects={'1.1': 'dotted', '2.2': 'white'}), 'none dropped, sorted'
assert sc._valid('outline', dict(edges=1, objects={})) == dict(edges=1, objects={})
assert sc._valid('outline', dict(edges=1, own=True, objects={})) == dict(edges=1, own=True, objects={})
assert sc._valid('outline', dict(objects={}, shade={'2.2': 2})) == dict(objects={}, shade={'2.2': 2})
assert (sp_.outline(np.zeros((6, 6), np.uint8), lab, objs, dict(objects={}, shade={'2.2': 2}))[lab == 0] == 2).all()
assert sc._valid('outline', dict(objects={'2.2': None})) is None and sc._valid('outline', None) is None
try:
    sc._valid('outline', dict(objects={'2.2': 'bold'}))
    raise AssertionError('bold')
except ValueError:
    pass
# the committed record from-iso builds the chapel from (opening_assets.py): the shipped
# view, trim and window, a proposal not in force
import scene_picture  # noqa: E402
scene_picture.RECORDS = testkit.seed(tempfile.mkdtemp(prefix='scenes-pin-'), 'scenes') / 'scenes'   # pinned, not live
assert scene_picture.decisions('001') == (62, 2, dict(view=2, walls=2, hmax=9), dict(x=-24, y=48, w=224))
assert scene_picture.in_force(dict(state='proposed', value=1, previous=dict(value=2))) == 2
# the gates before a scene rip: the view approved (not a default), each person's look and
# each pose's verdict approved in the Sprite Studio (a fake one here: no disc)
import types  # noqa: E402
sys.modules['spritestudio'] = None                 # absent: its two gates are unavailable
g = sc.gates('01c')
assert 'unavailable' in g['characters'] and not g['ready']
assert not g['view']['ok'] and g['view']['missing'] == ['view', 'trim', 'frame'], g['view']
ss = types.ModuleType('spritestudio')
uses = [dict(scenario='01C', sheet=7, source='sheet', anim=2, bank=None, event='01c', units=[7], clut=None),
        dict(scenario='01c', sheet=7, source='evtchr', anim=501, bank=6, event='01d', units=[7], clut=None),
        dict(scenario='01c', sheet=48, source='evtchr', anim=502, bank=None, event='01d', units=[48], clut=None),
        dict(scenario='01c', sheet=9, source='evtchr', anim=500, bank=6, event='01d', units=[0x81], clut=3),
        dict(scenario='001', sheet=7, source='sheet', anim=2, bank=None, event='002', units=[7], clut=None)]
recs = dict(algus=dict(look=dict(state='approved'), poses={'7': dict(verdict=dict(value='kept', state='approved')),
                                                          'E6:210': dict(verdict=dict(value='dropped', state='approved'))}),
            alma=dict(poses={}))
ss._scene_uses = lambda: uses
ss.extra = lambda u: min(u['units']) >= 0x80 and u['clut'] is not None
ss._owner = {7: 'algus', 48: 'alma', 59: 'boco'}.get
ss.person = lambda k: dict(canonical={'algus': 7, 'alma': 48, 'boco': 59}[k], name=k.title(), opens=k != 'boco')
ss.anims = lambda i: [dict(id=2, facings=[dict(steps=[dict(frame=7), dict(frame=8)]), dict(steps=[dict(frame=7)])])]
ss.timeline = lambda name, idx: dict(steps=[dict(frame=210 + idx)])
ss.pose_id = lambda f, bank=None: str(f) if bank is None or f < 0xd2 else 'E%d:%d' % (bank, f)
ss._order = lambda pid: (pid.startswith('E'), pid)
ss.record = lambda k: recs[k]
ss.look_record = lambda key, rec=None, field='look': (rec or ss.record(key)).get(field)
sys.modules['spritestudio'] = ss
sc.decide('01c', 'view', 2); sc.decide('01c', 'trim', None); sc.decide('01c', 'frame', dict(x=104, y=52, w=160))
g = sc.gates('01c')
assert g['view']['ok']
assert [(c['person'], c['ok']) for c in g['characters']['items']] == [('algus', True), ('alma', False)]
assert [(x['person'], x['pose'], x['ok']) for x in g['poses']['items']] == [
    ('algus', 'E6:211', False), ('alma', None, False)], g['poses']            # 7, 8: never drawn there (lookposes)
assert not g['ready'] and not g['characters']['ok'] and not g['poses']['ok']
recs['alma']['look'] = dict(state='approved')
recs['algus']['poses'].update({p: dict(verdict=dict(value='kept', state='approved')) for p in ('8', 'E6:211')})
uses.pop(2)                                      # Alma's gesture of unknown bank, gone
uses[1:1] = [dict(scenario='01c', sheet=48, source='sheet', anim=2, bank=None, event='01c', units=[48], clut=None)]
recs['alma']['poses'] = {p: dict(verdict=dict(value='kept', state='approved')) for p in ('7', '8')}
assert sc.gates('01c')['ready']
# a battle's view is its battle map, approved in the map Studio (Orbonne, 56: shipped); a
# use with no sheet is a missing character, not a crash
uses.append(dict(scenario='003', sheet=None, source='sheet', anim=2, bank=None, event='003', units=[3], clut=None))
g = sc.gates('003')
assert g['view'] == dict(ok=True, missing=[], battle_map='shipped', id='map:056', port=8091, path='/maps/?map=56')
assert [(c['person'], c['ok']) for c in g['characters']['items']] == [(None, False)]
# every gate item links to the Studio that opens it (items.py, STUDIO_CORE S2)
g = sc.gates('01c')
assert all((c['id'], c['path']) == ('char:' + c['person'], '/sprites/?char=' + c['person']) for c in g['characters']['items'])
assert 'char:alma' in {c['id'] for c in g['characters']['items']}
assert all(p['id'] == 'pose:%s/%s' % (p['person'], p['pose']) and p['port'] == 8091
           for p in g['poses']['items'] if p['pose'])
assert g['sprites'] == dict(port=8091, path='/sprites/')
uses.append(dict(scenario='003', sheet=59, source='sheet', anim=2, bank=None, event='003', units=[4], clut=None))
assert [(c['person'], c['ok']) for c in sc.gates('003')['characters']['items']] == [(None, False), ('boco', False)]
# an animation given to every unit at once (unit 0) counts for the people the film shows, not
# for the ENTD's units it never draws, and adds nobody to a battle
every = [dict(scenario=s, sheet=i, source='sheet', anim=2, bank=None, event=s, units=[i], clut=None, everyone=True, kind=k)
         for s, i, k in (('037', 7, 'scene'), ('037', 59, 'scene'), ('003', 7, 'battle'))]
uses += every
film, sc.cast = sc.cast, lambda sid: dict(sheets={}, cast=[dict(units=[dict(sheet=7)])])
assert [c['person'] for c in sc.gates('037')['characters']['items']] == ['algus']
assert [c['person'] for c in sc.gates('003')['characters']['items']] == [None, 'boco']
sc.cast = film
assert [c['person'] for c in sc.gates('037')['characters']['items']] == ['algus', 'boco']   # no film: the ENTD
del sys.modules['spritestudio']

# the 3DS client (scenetds.py, the console's "Studio scènes"): its samples, the TI frames it
# gets, its text, and what the console writes back (no console, no disc)
import scenetds  # noqa: E402
scenetds._gates = lambda sid: 'vue à faire · persos 0/1 · poses 0/1'   # the gates are tested above
w = scenetds.sc.WORK / '018'
for side, n, lines in (('ps1', 400, [dict(i=100, f=200, event=1, message=0, speaker='Algus', text='Hi.'),
                                     dict(i=300, f=600, event=1, message=1, speaker='Ramza', text='Yo.')]),
                       ('ti', 900, [dict(i=50, event=1, message=0, speaker='Algus', text='Hi.'),
                                    dict(i=700, event=1, message=1, speaker='Ramza', text='Yo!')])):
    (w / side).mkdir(parents=True, exist_ok=True)
    (w / side / 'track.json').write_text(json.dumps(dict(side=side, fps=30.0, n=n, width=256, height=240,
                                                         presses=[115, 130, 315, 330] if side == 'ps1' else [], hold_s=0.5,
                                                         lines=lines)))
idx, at_line = scenetds.samples('018')
assert [idx[k] for k in at_line] == [129, 329], 'a line\'s picture: the one before the A press closing it'
assert idx[:3] == [0, 5, 10] and len(idx) == 82
keep, stride = scenetds.ti_frames('018')
assert (keep, stride) == (list(range(900)), 1), 'the whole TI film at its own rate'
scenetds.TI_MAX = 400
keep, stride = scenetds.ti_frames('018')
assert stride == 3 and len(keep) == 300 and keep[1] == 3, 'the console decoder\'s bound'
scenetds.TI_MAX = 1200
t = scenetds.scene_text('018', idx, at_line).decode().splitlines()
tl = scenetds.sc.timeline('018')
assert t[0] == 'F\t30.0\t82' and t[1].startswith('S\t0,5,10,')
assert t[2] == 'A\t1\t' + ','.join('%d,%d' % (p, q) for p, q in tl['anchors']) and t[2].endswith(',399,899'), t[2]
assert t[3:5] == ['L\t26\t100\tAlgus\tHi.\tsame', 'L\t67\t300\tRamza\tYo.\tdiff'], t[3:5]
assert scenetds.sc.ti_why('018') is None and not any(x.startswith('W\t') for x in t), 'filmed: nothing to explain'
why = scenetds.sc.ti_why('007', g=dict(ready=False, view=dict(ok=False, missing=['view', 'trim']),
                                       characters=dict(ok=False, items=[dict(ok=True), dict(ok=False)]),
                                       poses=dict(ok=False, items=[])))
assert why.endswith('Il manque : vue (angle de vue, murs) · persos 1/2 validés · poses : aucun repéré dans le film PS1.'), why
# forced weather: the census strength through the map Studio's rule (mapstudio.weather_of, FORCED_FX)
sc_ = scenetds.sc
storm = dict(map=91, weather=dict(strength=3, start=0, changes=[['033', 3]]))
assert sc_.scene_weather(storm) == 'storm' and sc_.scene_weather(dict(map=1, weather=None)) == 'none'
assert sc_.weather_badge('rain') == '☂' and sc_.weather_badge('rain', console=False) == '🌧' and sc_.weather_badge('none') == ''
assert sc_.weather_text('storm') == 'orage, effet 66b' and sc_.weather_text('none') == 'aucune'
d = sc_.weather_seed(storm)
assert (d['value'], d['author'], d['state']) == ('storm', 'disc', 'approved') and 'WEATHER 033: 3' in d['note'], d
assert sc_.weather_seed(dict(map=1, weather=None))['author'] == 'default'
try:
    sc_._valid('weather', '77')
    raise AssertionError('an effect id is not a weather')
except ValueError:
    pass
assert sc_._valid('weather', 'snow') == 'snow' and sc_._valid('weather', None) == 'none'
assert [x.split('\t')[1] + ':' + x.split('\t')[4] for x in t if x[0] == 'D'] == ['view:default', 'trim:default', 'frame:default', 'staging:default', 'weather:default', 'outline:default']

# the console's « Recadrage » page: a preview asked for waits for the pull's answer; the crop
# set there lands as the user's trim and frame together; a refused one says why (no disc)
del scenetds.CROPS[:]
assert scenetds.apply(dict(type='crop', scene='1', seq=3)) == 'crop preview 001' and scenetds.CROPS[-1][:2] == ('001', 3)
rot = scenetds._crop().view_of('001')
assert scenetds.apply(dict(type='set', scene='1', cut=1, walls=[2, 3], hmax=10, x=13, y=40)) == 'crop set on 001'
assert sc_.value('001', 'trim') == dict(view=rot, walls=[2, 3], hmax=10, caps=True), sc_.value('001', 'trim')
assert sc_.value('001', 'frame') == dict(x=8, y=40, w=160) and sc_.record('001')['decisions']['frame']['author'] == 'user'
scenetds.apply(dict(type='set', scene='1', cut=0, walls=[2, 3], hmax=9, x=16, y=40))
assert sc_.value('001', 'trim') is None, 'no cut: the walls and the height go with it'
bad = scenetds.crop_files('001', 4, dict(cut=1, walls=[9, 1], hmax=3, x=0, y=0))
assert list(bad) == ['001.crop.txt'] and bad['001.crop.txt'].decode().startswith('V\t4\nE\ttrim.walls'), bad
# prerendered: a preview is rendered once (the seq is the request's), the neighbours are the
# crops one console step away (frame first), and the idle turns render them while HOT
import time  # noqa: E402
from PIL import Image  # noqa: E402
cr_, renders = scenetds._crop(), []
real_preview, cr_.preview = cr_.preview, lambda sid, trim, frame, outline=None, sel=None: (
    renders.append((trim, frame)) or dict(ps1=Image.new('RGB', (400, 240)), ti=np.zeros((100, 160), np.uint8),
                                          info=['x'], objects=[], outline=outline))
try:
    scenetds.PREVIEWS.clear()
    o = dict(cut=1, walls=[2, 3], hmax=10, x=16, y=40)
    a1, a2 = scenetds.crop_files('001', 5, o), scenetds.crop_files('001', 6, o)
    assert len(renders) == 1 and a1['001.crop.fxc'] == a2['001.crop.fxc'], 'one render'
    assert a2['001.crop.txt'].decode().startswith('V\t6\t1\t2\t3\t10\t16\t40\t160\nI\tx'), a2['001.crop.txt']
    nb = scenetds.neighbours('001', *scenetds.crop_of('001', o))
    assert nb[0] == scenetds.crop_of('001', dict(o, x=24)) and len(nb) == 11, nb   # x±8 y±4 l±1 r±1 h±1, cut off
    assert nb[-1] == (None, dict(x=16, y=40, w=160)), 'the cut off'
    assert scenetds.neighbours('001', *scenetds.crop_of('001', o), step=(3, 1))[0] == \
        scenetds.crop_of('001', dict(o, hmax=11)), 'the step just taken first'
    scenetds.HOT[0] = 0
    assert scenetds.prerender() == 0, 'no crop page open'
    scenetds.HOT[0] = time.time() + 60
    while scenetds.prerender():
        scenetds.HOT[0] = time.time() + 60    # the page stays open: a cold cache on a loaded machine is slow
    assert len(renders) == 12 and all(scenetds.prerender() == 0 for _ in '12'), len(renders)
    scenetds.crop_files('001', 7, dict(o, walls=[3, 3]))
    assert len(renders) == 12, 'a step answered without rendering'
    assert scenetds.apply(dict(type='warm', scene='1')) == 'crop warm 001' and scenetds.WARM == ['001']
    names = ['scn-001-5-0-crop.json', 'scn-001-6-1.json', 'scn-001-7-2-crop.json', 'scn-00d-8-3-crop.json']
    assert scenetds._stale(names) == {'scn-001-5-0-crop.json'}, 'a burst: its last request per scene only'
finally:
    cr_.preview, scenetds.HOT[0] = real_preview, 0
    del scenetds.WARM[:]
    scenetds.PREVIEWS.clear(); scenetds.SHOWN.clear()

# who joins and leaves (tools/roster_changes.py): the require rules run by opcode 0x78 7,
# CallFunction 1 joins silently, DismissUnit removes; an AddUnit holds for the ENTD's events
sys.path.insert(0, str(sc_.FFT / 'tools'))
import roster_changes as rc   # noqa: E402
FFT = sc_.FFT
U = lambda ident, fl, team=0x80, uid=None: dict(identity=ident, flags=fl, team=team,
                                               unit_id=ident if uid is None else uid, source='t')
RULES, SILENT = (0x78, bytes([7, 0])), (0x43, bytes([1]))
party = {}
got = rc.changes([dict(event=1, entd=1, ops=[SILENT],
                       units=[U(1, 0x90), U(4, 0x91), U(0x80, 0x90, uid=0x80)])], party)
assert [(x['change'], x['identity'], x['panel']) for x in got] == [('guest', 4, False), ('member', 0x80, False)], got
assert party == {4: 'guest'}, 'Ramza and generics stay out of the identities'
got = rc.changes([dict(event=2, entd=2, ops=[(0x45, bytes([0x16, 0, 1]))], units=[U(0x16, 0x91, team=0x04)]),
                  dict(event=3, entd=2, ops=[RULES], units=[U(0x16, 0x91, team=0x04), U(9, 0x90, uid=2)]),
                  dict(event=4, entd=3, ops=[RULES], units=[U(0x16, 0x98), U(4, 0x88), U(0x30, 0x51, team=0)])], party)
assert [(x['change'], x['identity'], x['event']) for x in got] == [
    ('guest', 0x16, '003'), ('guest-to-member', 0x16, '004'), ('leaves', 4, '004')], got
assert party == {0x16: 'member'}, 'unit ids under 4 and absent units (no presence bit, not added) join nobody'
got = rc.changes([dict(event=5, entd=0, units=[], ops=[(0x7a, bytes([0x16, 0])), (0x7a, bytes([0x22, 0]))])], party)
assert [(x['change'], x['from']) for x in got] == [('leaves', 'member')] and party == {}
assert rc.who('mustadio_join') == rc.who('mustadio_guest') == 'mustadio'
ch2 = {r['scenario'] + r['change']: r for r in json.loads((FFT / 'campaign/census/chapter-02.json').read_text())['roster']}
assert '0A9guest-to-member' in ch2 and '080leaves' in ch2 and ch2['0AFmember']['who'] == 'agrias', sorted(ch2)
assert sc_.roster_text(sc_.scene('0a9')['roster']) == 'Mustadio : invité → membre'
assert sc_.roster_text(sc_.scene('007')['roster']) == '+ Delita (invité) · + 6 recrues'
assert sc_.roster_text(sc_.scene('079')['roster']) == '+ 1 monstre' and sc_.roster_text([]) == ''
assert not [x for x in t if x[0] == 'R'], '018 changes nobody'
assert 'R\t+ Delita (invité) · + 6 recrues' in scenetds.scene_text('007', idx, at_line).decode().splitlines()
r = scenetds.apply(dict(type='note', scene='18', t=129, line=0, side='both', text='trop sombre', **{'from': '3ds'}))
n = scenetds.sc.record('018')['notes'][-1]
assert r.startswith('note #') and (n['t'], n['line'], n['author'], n['state']) == (129, 0, 'user', 'open')
assert any(x.startswith('N\t%d\t26\tboth\topen\ttrop sombre' % n['id'])
           for x in scenetds.scene_text('018', idx, at_line).decode().splitlines())
# the shared reporter (tools/ti3ds/src/studio_rep.inc -> studio/reports.py): kind, point, zone
r = scenetds.apply({'type': 'note', 'kind': 'pose', 'scene': '018', 'side': 'ti', 'x': 40, 'y': 30,
                    'region': [[30, 20], [50, 20], [50, 40]], 't': 129, 'line': 0, 'text': 'Algus  assis', 'from': '3ds'})
n = scenetds.sc.record('018')['notes'][-1]
assert (n['side'], n['text'], n['report']) == ('ti', 'Algus assis',
       dict(kind='pose', x=40, y=30, region=[[30, 20], [50, 20], [50, 40]])), n
for bad in (dict(kind='colour'), dict(region=[[1, 2], [3, 4]]), dict(text='  '), dict(side='left')):
    o = dict({'type': 'note', 'kind': 'pose', 'scene': '018', 'side': 'ps1', 'x': 1, 'y': 1, 'text': 'x'}, **bad)
    try:
        scenetds.apply(o)
        raise AssertionError('accepted %r' % bad)
    except ValueError:
        pass
w = scenetds.reports.read({'type': 'note', 'kind': 'other', 'side': 'both', 'x': -1, 'y': -1, 'scene': '018',
                           'region': [[0, 0], [1, 1], [2, 2]], 't': 5, 'text': 'tout'}, 'scenes', subject=('scene',))
assert (w['x'], w['region'], w['context']) == (None, None, {'t': 5}), w   # no point: the zone is dropped
scenetds.apply(dict(type='decision', scene='018', key='view', state='approved'))    # the default, chosen
d = scenetds.sc.record('018')['decisions']['view']
assert (d['state'], d['author']) == ('approved', 'user')
try:
    scenetds.apply(dict(type='decision', scene='018', key='look', state='approved'))
    raise AssertionError('a key the scenes do not have')
except (ValueError, KeyError):
    pass
# nothing to answer: said and dropped, not raised (the console kept the request and tried it every round)
was_ = scenetds.sc.record('018')['decisions']
for void in (dict(key='trim', state='approved'), dict(key='view', state='rejected')):
    assert 'no' in scenetds.apply(dict(type='decision', scene='018', **void)), void
assert scenetds.sc.record('018')['decisions'] == was_
scenetds.sc.decide('018', 'view', 3, author='claude')
scenetds.apply(dict(type='decision', scene='018', key='view', state='rejected'))
assert scenetds.sc.record('018')['decisions']['view']['value'] == d['value'], 'a refusal puts the previous one back'

# the dialogues' staging (campaign/FACE_TO_FACE.md): normal by default, also on an older record;
# chosen on the web or the console (the only value the console sets), Claude's proposed
assert sc.value('003', 'staging') == 'normal'
rec = sc.record('018'); del rec['decisions']['staging']; sc.save(rec)
assert sc.record('018')['decisions']['staging']['value'] == 'normal', 'a record made before the staging'
scenetds.apply(dict(type='decision', scene='018', key='staging', value='face', state='approved'))
assert sc.value('018', 'staging') == 'face' and sc.record('018')['decisions']['staging']['author'] == 'user'
assert 'D\tstaging\tapproved\tface à face\tuser' in scenetds.scene_text('018', idx, at_line).decode()
sc.decide('018', 'staging', 'normal', author='claude')
assert sc.value('018', 'staging') == 'face', 'a proposal is not in force'
for bad in (lambda: sc.decide('018', 'staging', 'split'), lambda: sc.decide('018', 'staging', 'versus'),
            lambda: scenetds.apply(dict(type='decision', scene='018', key='view', value=1, state='approved'))):
    try:
        bad()
        raise AssertionError('accepted')
    except ValueError:
        pass
# the script's camera: CAMERA keyframes (10000 keeps a component), the line before each,
# a FOCUS's placeholder point dropped; the summary keeps scrolls only (no zoom, no tilt)
import struct  # noqa: E402
import scenecam  # noqa: E402


def _cam(x, z, y, yaw, zoom, n):
    return (scenecam.CAMERA, struct.pack('<8h', x, z, y, 300, yaw, 0, zoom, n))


real_scene, real_scripts = scenecam.sc, scenecam._scripts
scenecam.sc = type('S', (), dict(scene=staticmethod(lambda sid: dict(events=[1, 2]))))
scenecam._scripts = lambda: {1: dict(ops=[_cam(560, -96, 448, 3584, 4096, 1)]),
                             2: dict(ops=[(scenecam.MESSAGE, bytes([0, 0, 3, 0])), _cam(10000, 10000, 672, 10000, 8192, 60),
                                          (scenecam.FOCUS, b'\0' * 5), _cam(0, 0, 0, 4608, 4096, 30)])}
try:
    k = scenecam.keyframes('x')
    assert [(c['x'], c['y'], c['z'], c['yaw'], c['zoom']) for c in k] == \
        [(560, 448, -96, 3584, 4096), (560, 672, -96, 3584, 8192), (0, 0, 0, 4608, 4096)], k
    assert k[1]['after'] == (2, 3) and k[2]['focus'] and not k[1]['focus'], k
    pts = [dict(c, sx=c['x'] // 4, sy=c['y'] // 8) for c in k[:2]] + k[2:]   # a FOCUS keeps no point
    r = scenecam.summary(pts)
    assert (r['moves'], r['across'], r['down'], r['turn'], r['focus']) == (1, 0, 28, 90, 1), r
    assert scenecam.words(r) == 'Caméra : 1 défilement, 0 px en large, 28 en hauteur, tourne de 90°, 1 visée sur un personnage'
    assert scenecam.words(scenecam.summary(pts[:1])) == 'Caméra : fixe'
finally:
    scenecam.sc, scenecam._scripts = real_scene, real_scripts
# the scene pilot: the script camera's yaw -> the TI view (the chapel: yaw 3584, view 2;
# 00d: yaw 4608, view 1, its curtains left and stained glass right as on the PS1), and the
# shipped chapel's mirroring rule (opening_assets.dialogue)
import scenepilot
assert [scenepilot.ps1_rot(y) for y in (3584, 4608, 512, 1536, 2560)] == [2, 1, 1, 0, 3]
assert [scenepilot.mirror(2, f) for f in (0, 1024, 2048, 3072)] == [True, False, False, True]
import scenepilot_ti
assert scenepilot_ti.pages('a b c', None) == ['a b c']
assert all(len(x) <= 3 * scenepilot.CHARS for x in scenepilot_ti.pages(' '.join(['word'] * 60), 3))
assert scenepilot_ti.ascii_text('Father\u2026') == 'Father...'
# the placement extractor's windows: an actor wholly in or out of a window, and a scene whose
# actors walk 192 px right and 144 px down is followed within the player's reach (8 px across,
# 8 rows down), the box of a line put on the side away from its actors
T = scenepilot_ti
assert T.outside([(0, 0, 80, 60, 0)], 0, 0) == 0 and T.outside([(0, 0, 300, 60, 0)], 0, 0) == 1
walk = [dict(line=None, text='', event=1, actors=((0, 0, 40 + 16 * k, 40 + 12 * k, 0),)) for k in range(13)]
talk = dict(line=0, text='Look up there.', event=1, actors=((0, 0, 232, 184, 0),))
ox, oy, w, h = T.frame_windows(walk + [talk])
assert 0 < h - 100 <= T.PAN_Y and w - 160 <= T.PAN_X and all(b['win'][0] % 8 == 0 == b['win'][1] % 8 for b in walk)
# in fixed shots (the user, 2026-12-23): two for this walk, nobody more than half out of frame
moves = [(b['win'][0] - a['win'][0], b['win'][1] - a['win'][1]) for a, b in zip(walk, walk[1:] + [talk]) if a['win'] != b['win']]
assert len(moves) <= 2 and all(max(abs(x), abs(y)) >= T.NUDGE for x, y in moves), moves
assert all(T.outside(b['actors'], *b['win']) <= .5 for b in walk) and T.outside(talk['actors'], *talk['win']) == 0
# a conversation with its silences: the camera does not go up for a box and back down after it
two = ((0, 0, 60, 70, 0), (16, 0, 100, 70, 0))
chat = [dict(line=k if k % 2 else None, text='Wait, Delita. Where are you going?' if k % 2 else '', event=1, hold=0 if k % 2 else 20,
             dwell=60, actors=two, cam=(80, 60)) for k in range(12)]
T.frame_windows(chat)
assert len({b['win'] for b in chat}) == 1 and len({b['event'] & 0x80 for b in chat if b['text']}) == 1
# who is who (posebudget.snapshots): 001's Agrias was drawn as a wizard and 035's knight as a wall
# (records past the PS1's 16, read as actors), and Zalbag's id was the thief's before him; one id,
# two sheets = two persons, each with its own samples
import posebudget  # noqa: E402
u = lambda slot, id_, sheet, facing=0, anim=2: dict(slot=slot, id=id_, sheet=sheet, facing=facing, anim=anim,  # noqa: E731
                                                    frame=2, x=0, y=0, z=0, tile=[0, 0])
film = [dict(i=0, f=0, line=None, units=[u(3, 1, 52), u(17, 1, 109), u(4, 4, 114)]),
        dict(i=30, f=60, line=None, units=[u(3, 1, 52), u(22, 1, 109), u(4, 4, 8), u(5, 6, 9, facing=5000)])]
real_cast, real_uses = sc.cast, posebudget.ss._scene_uses
sc.cast = lambda sid: dict(cast=film)
posebudget.ss._scene_uses = lambda: [dict(scenario='X', sheet=52, anim=a, bank=b, clut_bank=0, clut=0)
                                     for a, b in ((501, 14), (601, 15))]
try:
    who = posebudget.actors('x')
    assert {c: w['sheet'] for c, w in who.items()} == {1: 52, 4: 114, 20: 8}, who
    assert [len(posebudget.tracks('x')[c]) for c in (1, 4, 20)] == [2, 1, 1]
    # an event's two EVTCHR banks (035's Alma): the animation's own, not the last read
    assert [posebudget.bank_of(who[1], a) for a in (501, 601)] == [14, 15]
    assert scenepilot.pose_of(who[1], 231, 501) == 'E14:231' and scenepilot.pose_of(who[1], 220, 601) == 'E15:220'
finally:
    sc.cast, posebudget.ss._scene_uses = real_cast, real_uses
# an actor leaves with the first snapshot without it (01c: the stone's ring counted for the 10 s
# until Zalbag, under its id); one snapshot missed (a record caught being rewritten) is no exit
s_ = lambda t, anim=645, frame=248: dict(t=t, anim=anim, frame=frame)      # noqa: E731
gone = posebudget.leaves({8: [s_(0), s_(.1), s_(10., 2, 2)], 1: [s_(0), s_(.2)]}, [0, .1, .2, .5, 10.])
assert [q.get('end') for q in gone[8] + gone[1]] == [None, .2, None, None, .5], gone
assert all([r[1:3] for r in f(gone[8])] == [[0, .2], [10., 10.5]] for f in (posebudget.runs, scenepilot.runs))
# a sprite seen from the kept view, not from the PS1's (001: Ramza turns to Gafgarion, facing
# 2048 -> 1024 -> 2048, seen from view 1 as two backs; from view 2 he shows his face)
turn = [dict(anim=4, frame=8, facing=f) for f in (2048, 1024, 2048)]
assert [(q['anim'], q['frame']) for q in scenepilot.seen_from(2, turn, 'TYPE1')] == [(4, 8), (2, 2), (4, 8)]
assert scenepilot.seen_from(1, turn, 'TYPE1') == turn
assert scenepilot.seen_from(2, [dict(anim=7, frame=16, facing=1024)], 'TYPE1')[0]['frame'] == 11
assert scenepilot.seen_from(2, [dict(anim=609, frame=242, facing=1024)], 'TYPE1')[0]['frame'] == 242
# the actor's drawn place: its own, its animation's script and the event's move (+0x40, +0x50, +0x60)

# past the table's 16 records, other data: not an actor
ram = bytearray(24 * 0x440)
for slot in (3, 17):
    at = slot * 0x440
    struct.pack_into('<BxBBxxxH', ram, at + 4, 1, 52, 2, 1)                       # id, sheet, palette, drawn
    struct.pack_into('<3h', ram, at + 0x40, 154, -60, 154)
    struct.pack_into('<3h', ram, at + 0x50, 28, 0, -3)
    struct.pack_into('<3h', ram, at + 0x60, 0, -4, 0)
    struct.pack_into('<H', ram, at + 0x1e0, 8)
acts = sc.ps1_actors(types.SimpleNamespace(ram=ram, addr=lambda a: a - 0x800b7308))
assert [(q['slot'], q['x'], q['y'], q['z'], q['tile'], q['pal']) for q in acts] == [(3, 182, -64, 151, [6, 5], 2)], acts
# what it holds beside its body, by the game's layer order (Zalbag's sword under him, its trail over)
at = 3 * 0x440
for n, d in ((0, 0x80200000), (1, 0x80200100)):
    struct.pack_into('<H', ram, at + 0x208 + 0x30 * n, 1)
    struct.pack_into('<I', ram, at + 0x208 + 0x30 * n + 0x24, d)
mem = {0x80200000: struct.pack('<3xBHHxxxxh', 1, 9, 0, -1024) + struct.pack('<2b5B', -3, 7, 24, 16, 224, 16, 2),
       0x80200100: struct.pack('<3xBHHxxxxh', 1, 8, 0, -797) + struct.pack('<2b5B', -28, 17, 32, 16, 0, 0, 39),
       sc.LAYERS: struct.pack('<4I', 2, 0, 1, 3)}


def peek(a, size=1, signed=False):
    k = max(m for m in mem if m <= a)
    return int.from_bytes(mem[k][a - k:a - k + size], 'little', signed=signed)


arms = sc.ps1_actors(types.SimpleNamespace(ram=ram, addr=lambda a: a - 0x800b7308, read=peek, vram=bytes(32)))[0]['arms']
assert [(a['page'], a['over'], a['rot'], a['parts'][0][:2]) for a in arms] == [(8, True, -797, [-28, 17]), (9, False, -1024, [-3, 7])], arms
# a narration card is one text, no speaker (no name colour on its first line); event 2's prayer is Ovelia's
assert sc.line_text(54, 17) == ('', 'Meanwhile, at Igros, capital of Gallione, Beoulve castle')
assert sc.line_text(54, 0)[0] == 'Teta' and sc.line_text(2, 0)[0] == 'Ovelia'
# a quote inside a line (one byte, 0x91): 025's line was shown as an error
assert sc.line_text(38, 20)[1].endswith('Captain of the "Death Corps".'), sc.line_text(38, 20)
# no event pose the user has not seen (scenebatch.hold): Agrias's hand -> a battle pose
import scenebatch  # noqa: E402
who = {1: dict(sheet=52, key='agrias', banks={}, bank=0), 2: dict(sheet=12, key='ovelia', banks={}, bank=0)}
st_ = types.SimpleNamespace(who=who, runs={1: [[4, 0, 1, [8], [0]], [600, 1, 2, [231], [1]]], 2: [[4, 0, 1, [211], [0]]]})
bud_ = dict(sub={}, poses={})
held = scenebatch.hold(st_, bud_)
assert 'agrias 52:E0:231' in held and bud_['sub'][(52, 'E0:231')].isdigit() and not any('ovelia' in k for k in held), held
# what the game draws an actor with: the side its facing gives from the view, its event's own
# mirror kept, and the PS1's very flag while the TI looks from the PS1's view
assert [scenepilot.flipped(512, f, 2) for f in (0, 1024, 2048, 3072)] == [False, False, True, True]
assert [scenepilot.ps1_rot(scenepilot.yaw_of(r)) for r in range(4)] == [0, 1, 2, 3]
seen = dict(anim=8, frame=2, facing=2048, yaw=512, flip=0, own=1)
assert [(q['same'], q['mir']) for v in (1, 3) for q in scenepilot.seen_from(v, [seen], 'TYPE1')] == [(True, False), (False, True)]
assert scenepilot.part('003@6') == ('003', 6) and scenepilot.part('003') == ('003', None)
assert scenepilot_ti.folder('003@6').name == 'ti-real-6' and scenepilot_ti.folder('003').name == 'ti-real'
# glued bodies (scenegroups): back to front by the PS1's depth, a rider between its mount's body
# and the mount's first three parts; the strips give the whole picture back
import scenegroups  # noqa: E402
b_ = lambda cid, ot, slot, mount=0, mate=None: dict(cid=cid, ot=ot, slot=slot, mount=mount, mate=mate)  # noqa: E731
row = scenegroups.order([b_(1, 90, 1), b_(2, 80, 2, 1, 3), b_(3, 80, 3, 2, 2), b_(4, 80, 4)])
assert [(b['cid'], again) for b, again in row] == [(1, False), (4, False), (3, False), (2, False), (3, True)]
g_ = np.full((scenegroups.SIZE,) * 2, -1)
g_[10:46, 20:57] = np.arange(36 * 37).reshape(36, 37) % 4
back = np.full((scenegroups.SIZE + 30,) * 2, -1)
cut = scenegroups.strips(g_)
import units as units_  # noqa: E402
for x, y, rec in cut:
    lo, hi, clear, _ = np.unpackbits(np.frombuffer(rec, np.uint8)).reshape(4, 26, 16).astype(int)
    y0, x0 = y - units_.FOOT + scenegroups.FOOT, x - 8 + scenegroups.SIZE // 2
    block = back[y0:y0 + 26, x0:x0 + 16]
    block[clear == 0] = (lo + 2 * hi)[clear == 0]
assert len(cut) == 6 and (back[:scenegroups.SIZE, :scenegroups.SIZE][g_ >= 0] == g_[g_ >= 0]).all()
# a rider's frames: the SHP's second table, cut at the legs (035's Golagros was an empty frame)
low, high = posebudget.ss.shp('TYPE1', low=True), posebudget.ss.shp('TYPE1')
assert low[2] != high[2] and (posebudget.ss.compose(100, 'M76') > 0).sum() > 40 > (posebudget.ss.compose(100, '76') > 0).sum()
# the shipped chapel's people stand on its picture (until 2026-12-23, 120 pixels left of it)
import opening_assets  # noqa: E402
_, _, _, frame_ = __import__('scene_picture').decisions('001')
simon = dict(xyz=[154, -84, 154], animation=5, frame=7, facing=3072, sprite=None)
(_, x_, y_, dep_, *_), = opening_assets.chapel_stage((frame_['x'], frame_['y'], 14, 10, 1), [(10, simon)])
assert (x_ + frame_['x'], y_ + frame_['y'], dep_) == (164, 82, 9), (x_, y_, dep_)
p_ = real_picture('001', 1, trim=dict(view=1, walls=[0, 4], hmax=9))
assert p_['grey'][76:88, 156:172].mean() > 2, 'on the platform\'s dark carpet'
# an object taken out (« retirer »): 035's cypress, its pixels and its depth, still listed
sc.scene_picture = real_picture
sc.decide('035', 'outline', dict(objects={'c2.5': 'remove'}), note='test')
was, now_ = sc.scene_picture('035', 2, trim=None), sc.scene_picture('035', 2, trim=None, outline='record')
lines_ = sc.scene_picture('035', 2, trim=None, outline=dict(edges=1, objects={}))      # the battle maps' edges
own_ = sc.scene_picture('035', 2, trim=None, outline=dict(edges=1, own=True, objects={}))   # on the scene's own greys
assert 0 < (own_['grey'] != was['grey']).sum() < (lines_['grey'] != was['grey']).sum()
assert (lines_['grey'] != was['grey']).any() and (sc.scene_picture('035', 2, trim=None)['grey'] == was['grey']).all()
tree = was['found'][0] == [o['key'] for o in was['found'][1]].index('c2.5')
assert was['canvas'] == now_['canvas'] and (was['grey'] != now_['grey'])[tree].any() and (was['grey'] == now_['grey'])[~tree].mean() > .998
assert 'c2.5' in [o['key'] for o in now_['found'][1]] and (was['diag'] != now_['diag']).any()
# a scene on a battle map shows that map's rip over its own canvas (a stand-in here, 25 s
# saved: the bank and build.canvas_picture both come from build.painted), no trim, no outline; before
# the rip, the scene recipe
import build  # noqa: E402
import catalog  # noqa: E402
import mapstudio as ms  # noqa: E402
assert [sc.battle_map(s) for s in ('018', '03b', '033', '059', '02a', '035')] == [85, 85, 91, 49, None, None]
for key, v in (('trim', dict(view=2, walls=1, hmax=8)), ('outline', dict(objects={'c2.5': 'white'}))):
    try:
        sc.decide('059', key, v)
        raise AssertionError('a %s on a battle map' % key)
    except ValueError:
        pass
import ledger  # noqa: E402
assert ledger.predict_scene('059')['trim'] is None, 'no cut proposed either'
catalog.PROGRESS = Path(os.environ['FFT_STUDIO_SANDBOX']) / 'progress-test.json'
catalog.PROGRESS.write_text(json.dumps(dict(maps={'49': dict(state='todo')})))      # it ships since 2026-12-31
own_ = sc.scene_picture('059')
assert own_['rip'] is None and 'pas encore' in sc.map_text('059')
gate_ = sc.gates('059')['view']['missing']
assert 'carte 49 (Studio cartes : todo)' in gate_ and 'trim' not in gate_, gate_
catalog.PROGRESS.write_text(json.dumps(dict(maps={'49': dict(state='ripped')})))
fake_ = np.random.default_rng(1).integers(0, 4, (ms.geometry(49)['sc_h'], 320)).astype(np.uint8)
build.canvas_picture = lambda m, rot: fake_
p_ = sc.scene_picture('059', trim=dict(view=2, walls=3, hmax=4))
off_ = p_['canvas'][0] - ms.geometry(49)['oy']
assert p_['rip'] == 49 and p_['found'][1] == [] and p_['canvas'] == own_['canvas']
assert (p_['grey'][100] == fake_[100 - off_]).all() and (np.packbits(p_['grey'] >> 1, axis=1) == p_['planes'][1]).all()
assert (p_['planes'][2:] == own_['planes'][2:]).all(), 'the scene keeps its depth'
key_ = sc.map_key('059')
ms.decide(49, 'water_tone', 'dark', note='test')
assert sc.map_key('059') != key_, 'a decision on the map redraws the scene'
# a map no battle uses opens in the map Studio on its scenes' views, cut as they show it
# (the user, 2026-12-24); its scenes keep their picture until the user sets a look there, then
# take it, cut and ringed as before, and an undo gives the first picture back
import scene_picture as sp_  # noqa: E402
import tds  # noqa: E402
views_, trim_ = sc.map_scenes(23)
assert views_ == sorted({sc.value(s, 'view') if (sc.record(s)['decisions']['view']).get('state') != 'proposed'
                         else sc.record(s)['decisions']['view']['value'] for s in ('035', '039')}), views_
cuts_ = {r: [c.get('remove') for c in v] for r, v in trim_['views'].items()}
assert ['c2.5'] in cuts_[2] and ms.scene_trim(23) == trim_ and extract.decision(23, 'trim') == trim_, trim_
assert ms.decision(23, 'orientations') == views_ and sc.map_scenes(49) == ([], None) == sc.map_scenes(22)
# each view loses what its own scenes cut, and is blank outside what they show
sc.decide('039', 'view', 1, author='claude')
sc.decide('039', 'trim', dict(view=1, walls=[2, 2], hmax=9), author='claude')
sc.decide('039', 'frame', dict(x=96, y=113, w=160, span=[96, 113, 168, 124]), author='claude')
sc.decide('035', 'frame', dict(x=120, y=60, w=160), author='claude')
g_ = ms.geometry(23)
assert ms.scene_views(23) == [1, 2] and len(g_['cut'][1]) > len(g_['cut'][2]) > 0 and set(g_['shown']) == {1, 2}
x0_, y0_, x1_, y1_ = g_['shown'][1]
assert (x1_ - x0_, y1_ - y0_, x0_) == (168 + 16, 124 + 16, 96 - 8), g_['shown']
assert sum(not q[0].any() for q in ms.view_polys(g_, 1)) >= len(g_['cut'][1]) and ms.view_polys(g_, 0) is g_['polys']
assert ms.unshown(g_, 0) is None and not ms.unshown(g_, 1)[y0_:y1_, x0_:x1_].any() and ms.unshown(g_, 1).sum() > 30000
views_, trim_ = sc.map_scenes(23)
for bad_ in ([0, 0, 100, 100], [0, 0, 160]):
    try:
        sc._valid('frame', dict(x=0, y=0, w=160, span=bad_))
        raise AssertionError('span %r' % bad_)
    except ValueError:
        pass
before_ = sc.scene_picture('035', outline='record')
assert before_['rip'] is None and sc.map_look('035') is None and sc.map_key('035') is None and not sc.map_text('035')
ms.decide(23, 'look', dict(contrast=.2), author='claude', state='proposed')
assert sc.map_look('035') is None, 'a look proposed changes no scene'
ms.decide(23, 'look', dict(contrast=.3), 'user')
seen_ = []
def greys_(m, rot):
    seen_.append(extract.decision(m, 'trim'))
    return np.full((ms.geometry(m)['sc_h'], 320), 1, np.uint8)
build.canvas_picture = greys_
look_ = sc.scene_picture('035', outline='record')
assert look_['rip'] == 23 and sc.map_look('035') == dict(contrast=.3) and 'carte 23' in sc.map_text('035')
assert seen_[0]['remove'] == ['c2.5'] and extract.decision(23, 'trim') == trim_, 'the objects taken out stay out'
assert (look_['grey'][120] == 1).all() and (look_['planes'][2:] == before_['planes'][2:]).all()
ms.undo(23); ms.undo(23)
assert sc.map_look('035') is None and (sc.scene_picture('035', outline='record')['planes'] == before_['planes']).all()
import trial  # noqa: E402
assert 'carte de scène' in str(trial.trial(23, run=False)), 'no battle to try there'
# the visual design rules (skill fft-visual-design): a shipped scene on a map of its own has its edges
# and its main objects ringed. The furniture finder misses what touches a wall or the ground's mesh (the
# mill's chests): an empty list means « look at the picture and name them », never « there are none ».
OWED = set()                                       # shipped before this check: only ever shrinks
PLAIN = {'025', '035'}                             # the user's own choice: « 025 - go e1 » (2026-12-28), « base C1 » 035 (2026-12-29), no line at all
EDGES_ONLY = {'044', '04c', '02a', '02c', '001', '007', '039'}   # the user, 2026-12-28: the edges alone (« A » the mill, « C2 tel quel » 02C, « e2 » the others; 039 « E2 », 2026-12-29)
PAINTED = {'01c'}                                  # its own painter's edges (tools/igros_scene.py)


def unruled(sid, rec):
    """What a stage record lacks of the mandatory rules, None when it follows them."""
    if sc.battle_map(sid.partition('@')[0]) or sid in PAINTED | PLAIN:
        return None                                # a battle map's rip has them; the user's exception
    o = rec['outline'] or {}
    return 'edges' if not o.get('edges') else None if o.get('objects') or sid in EDGES_ONLY else 'main objects'


assert unruled('02a', dict(outline=None)) == 'edges'
assert unruled('02a', dict(outline=dict(edges=1, objects={}))) is None
assert unruled('01a', dict(outline=dict(edges=1, objects={}))) == 'main objects'
assert unruled('01a', dict(outline=dict(edges=1, objects={'1.1': 'black'}))) is None
stages_ = {f.stem: json.loads(f.read_text()) for f in (Path(sc.__file__).parent.parent / 'manifest/scenes/stages').glob('*.json')}
lacks_ = {k: unruled(k, r) for k, r in stages_.items() if unruled(k, r)}
assert not {k: v for k, v in lacks_.items() if k not in OWED}, 'visual design rules not followed: %s' % lacks_
assert OWED <= set(lacks_), 'done, take them out of OWED: %s' % (OWED - set(lacks_))
# an indoor scene is black where the source draws nothing, with a light grey line round the room; the
# black foot goes with it, a small gap inside stays without a line
grey_, blank_ = np.zeros((60, 60), np.uint8), np.ones((60, 60), bool)
blank_[20:40, 20:40], blank_[30, 30] = False, True
grey_[40:44, 20:40] = 3                                   # a foot under the floor
in_ = __import__('scene_picture').indoors(grey_, blank_)
assert (in_[blank_] == 3).all() and (in_[20:40, 20] == 1).all() and (in_[39, 20:40] == 1).all()
assert (in_[21:39, 21:39][~blank_[21:39, 21:39]] == 0).all()
# 02A: Elmdor lies wounded and Gustav ends on the floor, poses lower than their cell (both stood, 2026-12-28)
import spritestudio as ss_  # noqa: E402
assert ss_.lift_of(27, 'E13:214') == (4, False) and ss_.lift_of(100, 'E12:227') == (0, True)
assert ss_.lift_of(100, '23') == (4, False) and ss_.lift_of(100, 'E12:210') == (0, False)
assert ss_.ti_frame(27, 'E13:214')[0] is not None and ss_.ti_frame(100, 'E12:229')[0] is not None
# a sword in a scene is a white line one pixel wide, ringed in black (the user, 2026-12-28), and its poses exist
import scenegroups  # noqa: E402
g_ = scenegroups.bright(np.full((scenegroups.SIZE, scenegroups.SIZE), -1), -12, -10, -2, -10)
row_ = scenegroups.FOOT - 10
assert (g_[row_, 23:29] == 0).all() and (g_[[row_ - 1, row_ + 1]][:, 23:29] == 3).all(), g_[row_ - 2:row_ + 3]
for sheet_, poses_ in scenegroups.BLADES.items():
    for pose_, lines_ in poses_.items() if sheet_ != 'note' else ():
        assert ss_.ps1_rgba(int(sheet_), pose_)[..., 3].any() and all(len(l_) == 4 for l_ in lines_), (sheet_, pose_)
assert scenepilot.CUT['02a']['flash'] and scenepilot_ti.FLASH == 0x40         # the mortal blow
# a character the user has settled gets no sheet of looks
import lookvariants  # noqa: E402
for key_ in ('bom', 'behi'):
    try:
        lookvariants.sheet(key_, '/dev/null')
    except ValueError:
        continue
    raise AssertionError(key_)
print('scenes: records, decisions, notes, timeline, trim, rip, gates and 3DS client, camera, outline, pilot: OK')
