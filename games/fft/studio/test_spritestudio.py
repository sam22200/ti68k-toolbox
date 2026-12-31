#!/usr/bin/env python3
"""The Sprite Studio's rules on scratch records (studio/SPRITE_STUDIO.md): the SEQ interpreter
against the idle recorded in units.py, the TI frame and its record = the shipped converter's,
the scene census against Chapter I's (campaign/CHAPTER1_EVENT_POSES_FX.md), the TI clusters,
and the verdict rules (Claude proposes, the user decides). Needs the local disc; ~10 s."""
import json
import os
import sys
import struct
import tempfile
from pathlib import Path

os.environ['FFT_SPRITE_SANDBOX'] = tempfile.mkdtemp(prefix='sprite-studio-')
sys.path.insert(0, str(Path(__file__).resolve().parent))
import spritestudio as ss  # noqa: E402
import numpy as np  # noqa: E402
import units  # noqa: E402


def test_seq():
    t = ss.timeline('TYPE1', 3 * 2)                     # idle, facing the camera
    assert [(s['frame'], s['wait']) for s in t['steps']] == [
        (11, 6), (10, 8), (9, 10), (10, 8), (11, 6), (12, 8), (13, 10), (12, 8)], t
    assert t['end'] == 'loop' and t['loop'] == 0
    t = ss.timeline('TYPE1', 3 * 2 + 1)                 # facing away: 14-18
    assert {s['frame'] for s in t['steps']} == set(range(14, 19))
    t = ss.timeline('TYPE1', 0x41 * 2)                  # swing level ends (no loop)
    assert t['end'] == 'end' and t['steps']


def test_ti_frame_is_shipped():
    """Ramza's native frames by the Studio = units.py's own, record for record (fftu.bin
    when this tree has built it: unit 0, the frames in units.FRAMES order). The records here
    are scratch ones, so the Studio is given the look the build applied (manifest/sprites)."""
    fftu = ss.FFT / 'fftu.bin'
    name = units.CHARS[0][1]
    for k, f in enumerate(units.FRAMES):
        s, err = ss.ti_frame(1, f, look=units.approved_look(name, f) or {})
        assert err is None, (f, err)
        rec = units.frame_record(s)
        assert len(rec) == 208
        if fftu.exists():
            assert fftu.read_bytes()[208 * k:208 * (k + 1)] == rec, f
    assert ss.cost(1, 9)['bytes'] > 0
    assert ss.ti_frame(1, 0)[0] is None               # an empty frame: a reason, not a crash


def test_scene_census():
    import scene_poses
    u = scene_poses.uses((1,))
    shown = set()
    for x in u:
        if x['source'] == 'evtchr' and x['bank'] is not None and x['sheet'] is not None:
            idx = x['anim'] - (500 if x['anim'] < 600 else 600)
            for s in ss.timeline('E%d' % x['bank'], idx)['steps']:
                if s['frame'] >= ss.EVT_FIRST:
                    shown.add((x['bank'], x['sheet'], s['frame']))
    assert len({b for b, _, _ in shown}) == 26, 'Chapter I loads 26 EVTCHR banks'
    assert len(shown) == 617, len(shown)


def test_persons_and_clusters():
    p = ss.person('ramza')
    assert p['canonical'] == 1 and set(p['costumes']) == {2, 3}
    poses = [dict(pose=str(f), native30=f in units.NATIVE30, combat=True, appear=0) for f in (9, 10, 11, 70)]
    rep = ss.clusters(1, poses, 0)
    assert rep['70'] == '11' or rep['11'] == '70'     # identical on the TI (measured: 0 px)
    assert rep['9'] == '9' and rep['10'] == '10'


def test_attack_half():
    # frames from 84 (TYPE1) are drawn from the SPR's nibble-RLE attack image at +0x9200:
    # read from the upper sheet, Ramza's sword swing came out in scattered pieces
    assert ss.shp_starts('TYPE1') == (84, 255) and ss.shp_starts('TYPE2') == (76, 255)
    assert len(ss._attack_spr('RAMUZA')) == 512 + 256 * 128
    assert int((ss.compose(1, '86') > 0).sum()) == 319
    # event extras on a borrowed body are not the body's person (Goug, event 0A5)
    goug = [u for u in ss._scene_uses() if u['scenario'] == '0A4' and u['bank'] == 43]
    assert len(goug) == 5 and all(ss.extra(u) for u in goug)
    # unit 0 is every unit there is, not a person: 037 moves its four people only that way
    every = [u for u in ss._scene_uses() if u['scenario'] == '037' and u['everyone']]
    assert {ss._owner(u['sheet']) for u in every} == {'ramza', 'delita', 'algus', 'alma'}
    assert not any(u['units'] == [0] for u in ss._scene_uses())


def test_lying_eyes():
    # a lying pose (lift) gets no redrawn eyes: the squire's KO frame had a stray black pixel
    # in its body, 4 rows below what the search found
    for i in (57, 87):
        for f in ('23', '24'):
            spr, tiles, _ = ss.source(i, f)
            a = units.sprite(spr, tiles, units.LIFT[int(f)])
            assert (a == units.sprite(spr, tiles, units.LIFT[int(f)], dict(units.LOOK, eyes=False))).all()


def test_low_step_eyes():
    # Dycedarg's step 9: its front eye touches the outline and was not found; both eyes there now,
    # a pixel between them, on the columns of the steps around it
    look = dict(light=-1, contrast=2)
    def eyes(p):
        f = ss.ti_frame(9, p, look)[0]
        return next([x for x in range(5, 10) if f[y, x] == f[y + 1, x] == 3] for y in range(8, 10)
                    if f[y, 6] == f[y, 8] == 3 and f[y, 7] < 2)
    assert eyes('9') == eyes('13') == [6, 8], (eyes('9'), eyes('13'))


def test_armed_frames():
    # units.ARMED re-derived from the disc: the strike's first body frame, then the body frame
    # on screen when each of the three blade frames starts (weapons.strike_frames' ticks),
    # both scripts from tick 0 (TYPE1's result is checked on the original by weapons.py --check)
    def blade_ticks(seq, d):
        off = struct.unpack_from('<i', seq, 4 + 4 * (2 + d))[0]
        p, t, out, striking = 0x406 + off, 0, [], False
        while len(out) < 3:
            op = seq[p]
            if op == 0xff:
                assert seq[p + 1] == 0xf2
                p, striking = p + 4, True
                continue
            if striking:
                out.append(t)
            t, p = t + seq[p + 1], p + 2
        return out
    for typ, useq, wep in (('TYPE1', 'TYPE1', 'WEP1'), ('TYPE2', 'TYPE3', 'WEP2')):
        got = []
        for d in (0, 1):
            steps, t, at = ss.timeline(useq, 130 + d)['steps'], 0, []
            for s in steps:
                at.append((t, s['frame'])); t += s['wait']
            on = lambda tick: [f for t0, f in at if t0 <= tick][-1]
            got += [steps[0]['frame']] + [on(k) for k in blade_ticks(ss.read('BATTLE/%s.SEQ' % wep), d)]
        assert tuple(got) == units.ARMED[typ], (typ, got)


def test_shared_gestures():
    # The user's table (skill fft-unit-gestures, 2026-12-25 and 31) on every body: a raised arm is the
    # level-up cheer's picture (31 / 33), the throw's (28 / 30) and the armed blow's (87 / 136, a
    # mage's 79 / 144) included; 31 pictures at most (34 for Ramza, who has every gesture).
    for name, sheet, typ in units.CHARS + units.EXTRAS:
        own = {*units.FRAMES, *units.STILL, *units.armed_frames(sheet, typ), *units.gesture_frames(sheet, typ)}
        assert not own & {28, 30, 87, 136, 79, 144}, (name, own)
        assert len(own) <= (34 if name == 'RAMZA' else 31), (name, len(own))


def test_still_frames():
    # Defending (DEFEND, 0x17) holds the source's own frames
    # (battle_unit_set_animation_based_on_status.c): units.STILL is what every human family's
    # SEQ holds, and fftw's still records for unit 0 (Ramza: per facing 4 armed, DEFEND, then
    # mirrored) are the Studio's TI frames of those SHP frames. (Stop and Petrify hold the idle
    # frame: STAND is not ripped, the user 2026-12-20.)
    for seq in ('TYPE1', 'TYPE2', 'TYPE3'):
        held = []
        for anim in (0x17,):
            for facing in (0, 1):
                t = ss.timeline(seq, anim * 2 + facing)
                assert t['end'] == 'hold' and len(t['steps']) == 1, (seq, anim, facing, t)
                held.append(t['steps'][0]['frame'])
        assert tuple(held) == units.STILL, (seq, held)
    assert set(units.STILL) <= set(units.NATIVE30)
    fftw = ss.FFT / 'fftw.bin'
    if fftw.exists():
        raw = fftw.read_bytes()
        name = units.CHARS[0][1]                     # the look the build applied (scratch records here)
        for j, f in enumerate(units.STILL):          # DEFEND front, back
            s, err = ss.ti_frame(1, f, look=units.approved_look(name, f) or {})
            assert err is None, (f, err)
            at = 4 + (j & 1) * units.FACING_N + (j >> 1)
            assert raw[208 * at:208 * (at + 1)] == units.frame_record(s), f
            assert raw[208 * (at + 2 * units.FACING_N):208 * (at + 2 * units.FACING_N + 1)] == units.frame_record(s[:, ::-1]), f


def test_look():
    # the shipped look is units.sprite as it always was; a knob changes the frames; the
    # user's look is approved and Claude never replaces it
    assert ss.look_norm({}) == units.LOOK and ss.look_of('ramza') == units.LOOK
    base, lit = ss.ti_frame(1, '9')[0], ss.ti_frame(1, '9', dict(light=2))[0]
    assert (base == ss.ti_frame(1, '9', units.LOOK)[0]).all() and (lit != base).any()
    assert ss.look_norm({'line': 'false', 'scale': '0.65'}) == dict(units.LOOK, line=False, scale=.65)
    png, info = ss.look_sheet('ramza', ['9', '86'], sweep='scale', zoom=2)
    assert png[:4] == b'\x89PNG' and len(info['rows']) == 5
    ss.set_look('ramza', dict(light=1), by='claude')
    assert ss.record('ramza')['look']['state'] == 'proposed' and ss.look_of('ramza')['light'] == 1
    ss.set_look('ramza', dict(contrast=1), by='user')
    ss.set_look('ramza', dict(light=-2), by='claude')            # refused: approved
    assert ss.look_of('ramza') == dict(units.LOOK, contrast=1)
    assert (ss.ti_frame(1, '9')[0] == ss.ti_frame(1, '9', dict(contrast=1))[0]).all()
    # the generators read it (rule 7): units.approved_look by sheet file, the Studio's frame
    os.environ['FFT_SPRITE_RECORDS'] = str(ss.RECORDS)
    units._approved.clear()
    assert units.approved_look('RAMUZA') == dict(contrast=1) and units.approved_look('DILY') is None
    spr, tiles, _ = ss.source(1, '9')
    assert (units.sprite(spr, tiles, units.LIFT.get(9, 0), units.approved_look('RAMUZA')) == ss.ti_frame(1, '9')[0]).all()
    del os.environ['FFT_SPRITE_RECORDS']
    units._approved.clear()


def test_verdicts():
    ss.decide('ramza', '84', 'dropped', by='claude', note='test')
    v = ss.record('ramza')['poses']['84']['verdict']
    assert v['state'] == 'proposed' and v['by'] == 'claude'
    ss.approve('ramza', '84')
    ss.decide('ramza', '84', 'kept', by='claude')     # Claude never overrides the user
    assert ss.record('ramza')['poses']['84']['verdict']['value'] == 'dropped'
    ss.decide('ramza', '84', 'kept', by='user')
    v = ss.record('ramza')['poses']['84']['verdict']
    assert v['value'] == 'kept' and v['state'] == 'approved'
    ss.undo('ramza')                                   # the user's kept back to dropped (approved)
    v = ss.record('ramza')['poses']['84']['verdict']
    assert v['value'] == 'dropped' and v['state'] == 'approved'
    ss.undo('ramza', 'redo')
    assert ss.record('ramza')['poses']['84']['verdict']['value'] == 'kept'
    nid = ss.annotate('ramza', 'trop proche de 85 ?', pose='84')
    assert ss.record('ramza')['notes'][0]['author'] == 'user'
    ss.ask('ramza', 'note', nid)
    ss.ask('ramza', 'notes')
    assert [(k, x['what']) for k, x in ss.asks()] == [('ramza', 'note'), ('ramza', 'notes')]
    ss.reply('ramza', nid, 'Oui : 14 px.')
    assert ss.record('ramza')['notes'][0]['state'] == 'answered'
    assert ss.record('ramza')['notes'][0]['replies'][0]['author'] == 'claude'
    assert not ss.asks()        # Claude's reply closed both
    assert not ss.open_notes()
    rec = ss.record('ramza')
    assert rec['disc'] and rec['converter'] and rec['schema'] == ss.SCHEMA


def test_shift():
    # S7: a pose moved in its cell brings back what the cell cut (Ramza 151: 28 px, none at
    # +2 columns); Claude proposes, the user approves; the generators read the approved one only
    assert ss.cut(1, '151') == 28 and ss.shift_of(1, '151') == (0, 0)
    before = ss.ti_frame(1, '151')[0]
    ss.set_shift('ramza', '151', 2, 0, by='claude')
    assert ss.shift_of(1, '151') == (2, 0) and ss.cut(1, '151') == 0
    assert (ss.ti_frame(1, '151')[0] != before).any()
    os.environ['FFT_SPRITE_RECORDS'] = str(ss.RECORDS)
    try:
        units._approved.clear()
        assert units.approved_look('RAMUZA', 151) == dict(contrast=1)        # a proposal: not shipped
        ss.set_shift('ramza', '151', 2, 0, by='user')
        ss.set_shift('ramza', '151', -1, 0, by='claude')                     # refused: approved
        units._approved.clear()
        lk = units.approved_look('RAMUZA', 151)
        assert lk == dict(contrast=1, shift=(2, 0)) and units.approved_look('RAMUZA', 9) == dict(contrast=1)
        spr, tiles, _ = ss.source(1, '151')
        assert (units.sprite(spr, tiles, 0, lk) == ss.ti_frame(1, '151')[0]).all()
    finally:
        del os.environ['FFT_SPRITE_RECORDS']
        units._approved.clear()
    try:
        ss.set_shift('ramza', '151', 5, 0, by='user')
        raise AssertionError('a shift beyond SHIFT_MAX was taken')
    except ValueError:
        pass
    ss.set_shift('ramza', '151', 0, 0, by='user')
    assert ss.shift_of(1, '151') == (0, 0) and (ss.ti_frame(1, '151')[0] == before).all()


def test_3ds_bridge():
    # S3: the console's files (SPP1 decoded as studio_spr.inc does) and its requests applied
    import numpy as np
    import sprite_tds as tds3
    frames = [np.array([[0, 0, 0, 1, 2, 2], [3, 0, 0, 0, 0, 1]], np.uint8), np.zeros((2, 6), np.uint8)]
    b = tds3.spp(frames, [0, 0x1234, 0x5678, 0x9abc])
    n, ncol, w, h = struct.unpack_from('<HHHH', b, 4)
    offs = struct.unpack_from('<%dI' % n, b, 12 + 2 * ncol) + (len(b),)
    for k in range(n):
        out, i = bytearray(), offs[k]
        while i < offs[k + 1]:
            c = b[i]; i += 1
            if c < 128:
                out += b[i:i + c + 1]; i += c + 1
            else:
                out += bytes(c - 126)
        assert bytes(out) == frames[k].tobytes(), k
    files = tds3.character_files('teta')      # FURAIA: no attack half (its frames say so)
    poses = files['teta/poses.txt'].decode().splitlines()
    assert struct.unpack_from('<H', files['teta/ti.spp'], 4)[0] == len(poses) == \
        struct.unpack_from('<H', files['teta/ps1.spp'], 4)[0]
    assert all(len(line.split('\t')) == 10 for line in poses)
    fs = {'/fs/studio/spr/out/1-0.json': b'{"type": "verdict", "key": "ramza", "pose": "86", "value": "dropped"}',
          '/fs/studio/spr/out/1-1.json': b'{"type": "note", "key": "ramza", "pose": "86", "text": "bras"}',
          '/fs/studio/spr/out/1-2.json': b'{"type": "bogus", "key": "ramza"}',
          '/fs/studio/spr/out/1-3.json': json.dumps(dict(           # the shared reporter (studio_rep.inc)
              type='note', kind='cut', sprite='ramza', side='ti', x=3, y=20, region=[[1, 18], [6, 18], [6, 24]],
              page='anims', pose='86', anim='62', text='la main  sort du cadre', **{'from': '3ds'})).encode()}

    def req(host, token, method, path, body=None, timeout=60):
        if method == 'GET' and path.endswith('/out'):
            return 200, json.dumps(dict(entries=[dict(name=k.rsplit('/', 1)[1]) for k in fs
                                                 if k.rsplit('/', 1)[0] == path])).encode()
        if method == 'GET':
            return (200, fs[path]) if path in fs else (404, b'')
        if method == 'DELETE':
            fs.pop(path)
        return 200, b''
    real, tds3.tds.req = tds3.tds.req, req
    try:
        r = tds3.pull('test:1')
    finally:
        tds3.tds.req = real
    assert r['done'] == ['ramza 86 dropped', 'ramza note #2', 'ramza report #3 cut'] and len(r['errors']) == 1, r
    n = ss.record('ramza')['notes'][-1]
    assert (n['pose'], n['anim'], n['text']) == ('86', '62', 'la main sort du cadre')
    assert n['report'] == dict(kind='cut', side='ti', x=3, y=20, region=[[1, 18], [6, 18], [6, 24]], page='anims')
    assert list(fs) == ['/fs/studio/spr/out/1-2.json']          # the bad one stays, said
    v = ss.record('ramza')['poses']['86']['verdict']
    assert v['value'] == 'dropped' and v['state'] == 'approved' and v['by'] == 'user'


def test_kept():
    # S6: what the committed records ship, as a scene generator asks it (tools/sprite_kept.py)
    import sprite_kept
    os.environ['FFT_SPRITE_RECORDS'] = str(ss.RECORDS)
    units._approved.clear()
    try:
        ss.decide('ramza', '5', 'dropped', by='user', substitute='9')
        ss.decide('ramza', '6', 'dropped', by='claude', substitute='9')     # a proposal ships nothing
        assert sprite_kept.resolve('ramza', '9') == '9'                     # native30
        assert sprite_kept.resolve('ramza', '84') == '84'                   # kept by the user
        assert sprite_kept.resolve('ramza', '5') == '9'                     # dropped, substituted
        assert sprite_kept.resolve('ramza', '86') == '86'                   # native30 wins a drop
        assert sprite_kept.resolve('ramza', '6') is None
        assert sprite_kept.kept('ramza') == ['84'] and sprite_kept.kept('delita') == []
        look = units.approved_look('RAMUZA')
        assert sprite_kept.record('ramza', '84') == units.frame_record(ss.ti_frame(1, '84', look)[0])
        assert len(sprite_kept.record('ramza', '84')) == 208
        rec84 = sprite_kept.record('ramza', '84')
        ss.set_shift('ramza', '84', 1, 0, by='claude')                     # proposed: not shipped
        units._approved.clear()
        assert sprite_kept.record('ramza', '84') == rec84
        ss.set_shift('ramza', '84', 1, 0, by='user')
        units._approved.clear()
        assert sprite_kept.record('ramza', '84') == units.frame_record(ss.ti_frame(1, '84', look)[0]) != rec84
        ss.set_shift('ramza', '84', 0, 0, by='user')
        # a touch-up: its pixels alone, once approved, and only under the look it was drawn on
        lk, plain = ss.sheet_look(1), ss.ti_frame(1, '84', look)[0]
        y, x = np.argwhere(plain == 3)[0]
        ss.set_pixels('ramza', '84', lk, [[y, x, 1]], by='claude')
        got = ss.ti_frame(1, '84')[0]
        assert got[y, x] == 1 and (got != plain).sum() == 1
        units._approved.clear()
        assert sprite_kept.record('ramza', '84') == rec84                   # proposed: not shipped
        ss.set_pixels('ramza', '84', lk, [[y, x, 1]], by='user')
        units._approved.clear()
        assert sprite_kept.record('ramza', '84') == units.frame_record(got) != rec84
        other = dict(lk, light=lk['light'] + 1)
        assert (ss.ti_frame(1, '84', other)[0] == ss.ti_frame(1, '84', other, pixels={})[0]).all()
        ss.set_pixels('ramza', '84', lk, [], by='user')
        assert not ss.pixels_of(1, '84')
    finally:
        del os.environ['FFT_SPRITE_RECORDS']
        units._approved.clear()


def test_anim_verdict():
    # user 2026-12-20: an animation's verdict, written down to its poses (sprite_kept reads poses)
    ss.decide('delita', '120', 'dropped', by='user')                    # the user's own: kept as it is
    ss.decide('delita', '121', 'dropped', by='claude', substitute='9')  # Claude's drop with a substitute
    poses = [('9', True), ('120', False), ('121', False), ('122', False)]
    rec = ss.decide_anim('delita', '99', 'kept', poses, by='claude')    # a proposal touches no pose
    assert rec['anims']['99']['state'] == 'proposed' and '122' not in rec['poses']
    rec = ss.decide_anim('delita', '99', 'kept', poses, by='user')
    v = {p: rec['poses'][p]['verdict'] for p in ('9', '120', '121', '122')}
    assert v['9']['value'] == 'kept' and v['122']['value'] == 'kept' and v['122']['state'] == 'approved'
    assert v['120']['value'] == 'dropped'                               # the user's drop stands
    assert v['121']['value'] == 'dropped' and v['121']['state'] == 'approved' and v['121']['substitute'] == '9'
    rec = ss.decide_anim('delita', 'scn:039', 'dropped', [('9', True), ('122', False), ('123', False)],
                         elsewhere={'122'}, by='user')
    assert rec['poses']['9']['verdict']['value'] == 'kept'               # native30 never dropped
    assert rec['poses']['122']['verdict']['value'] == 'kept'             # another kept animation plays it
    assert rec['poses']['123']['verdict']['value'] == 'dropped'
    assert ss.decide_anim('delita', '99', 'dropped', poses, by='claude')['anims']['99']['value'] == 'kept'


def test_console_names_and_look():
    import sprite_tds as t
    assert t.fr('swing blocked high') == 'Coup de taille paré haut'
    assert t.fr('White Magic (all 15, charge hold)') == 'White Magic (les 15, incantation maintenue)'
    assert t.fr('Slow (Time Magic, action)') == 'Slow (Time Magic, action)'      # the disc's names stay
    assert t.fr('same pose as Attack with that weapon: Holy Sword').startswith("Pose de l'attaque à l'arme : ")
    knobs = {k['key']: k for k in ss.LOOK_KNOBS}
    lk = t.try_look('algus', 'scale=0;eyes=1;nope=3;light=99')
    assert lk['scale'] == knobs['scale']['values'][0] and lk['eyes'] == knobs['eyes']['values'][1]
    assert lk['light'] == knobs['light']['values'][-1] and 'algus' in t.TRIAL
    t.try_look('algus', 'reset')
    assert 'algus' not in t.TRIAL


def test_list_groups():
    # user 2026-12-20: jobs, main characters, secondary in battle / in scenes, monsters
    import sprite_tds as t
    rows = t.characters()
    g = {r['key']: r['group'] for r in rows}
    assert [r['group'] for r in rows] == [r['group'] for r in sorted(rows, key=ss.group_order)]
    assert g['ramza'] == g['delita'] == g['orlandu'] == 'M' and g['mina_m'] == 'J'
    assert sum(1 for r in rows if r['group'] == 'J') == 2 * len(ss.JOBS) - 2       # no male dancer / female bard
    dance = {k: [a['id'] for a in ss.character(k)['anims'] if a['id'] in ss.DANCE]
             for k in ('fixed_male_thief', 'sukeru', 'ika', 'fixed_female_thief')}
    assert dance == dict(fixed_male_thief=[], sukeru=[], ika=[0x29], fixed_female_thief=[0x29, 0x6f])
    assert any(v == 'X' for v in g.values()) and g['cyoko'] == 'C'      # Chapter I's monsters first
    line = t.list_text(rows).decode().splitlines()[0].split('\t')
    assert len(line) == 11 and line[9] == 'C' and line[10] in '01'



def test_eye_guard():
    # user 2026-12-23: no 2 x 2 or L eye, both on one row, still in the head, no black
    # right under or over them: Ramza, Delita, Algus, Gafgarion, Agrias, the knight (whose lock of
    # hair, larger than an eye, was taken for one: his eyes are in columns 6 and 8)
    knight = ss.person('fixed_male_knight')['canonical']
    for i in (1, 4, 7, 23, 52, knight):
        rows = []
        for q in ('9', '10', '11', '12', '13'):
            f, bare = (ss.ti_frame(i, q, dict(eye_guard=True, eyes=on))[0] for on in (True, False))
            e = list(zip(*np.nonzero((f == 3) & (bare != 3))))          # the redrawn eyes' own pixels
            assert e and all(f[y, x - 1] != 3 and f[y, x + 1] != 3 for y, x in e), (i, q, e)
            low = max(y for y, _ in e)
            cols = {x for _, x in e}                                    # an eye black already is not in e
            assert len(cols) < 2 or all(f[y, min(cols) + 1] <= 1 for y, _ in e), (i, q, 'dark between the eyes')
            assert low - min(y for y, _ in e) <= 1, (i, q, e)
            assert all(f[low + 1, x] < 3 and f[low - 2, x] < 3 for _, x in e), (i, q, 'black under or over')
            assert {int(x) for _, x in e} <= {6, 8}, (i, q, e)          # against the face's edge, never moving
            rows.append(low)
        # the head bounces one whole row, its low frames 9 and 13 (user, « D »): no other motion
        assert [r - rows[1] for r in rows] == [1, 0, 0, 0, 1], (i, 'the eyes during the walk', rows)


def test_eyes_look_ahead():
    # user 2026-12-23: the eyes where the face looks (pose 2 = pose 4 mirrored), centred facing us
    # (3), none on a back, the right ones in a pose of its own (Ramza's 36: a shadow was taken for
    # an eye), and the position and colour knobs
    def eyes(i, q, **kn):
        f, bare = (ss.ti_frame(i, q, dict(kn, eyes=on))[0] for on in (True, False))
        return f, sorted({(int(y), int(x)) for y, x in zip(*np.nonzero((f == 3) & (bare != 3)))})
    for i in (1, 4, 7, 52):
        a, b = ({x for _, x in eyes(i, q)[1]} for q in ('2', '4'))
        m = {15 - x for x in b}                                  # an eye black already is not in them
        assert a and b and (a <= m or m <= a), (i, a, b)
        assert not any(eyes(i, q)[1] for q in ('7', '15', '16', '29')), (i, 'eyes on a back')
        f, e = eyes(i, '3')
        y, xs = e[0][0], [x for _, x in e]
        head = np.nonzero(ss.ti_frame(i, '3', dict(eyes=False))[0][y] >= 0)[0]
        assert abs(min(xs) + max(xs) - head[0] - head[-1]) <= 1, (i, 'pose 3 off centre', xs)
    assert {x for _, x in eyes(1, '36')[1]} == {x for _, x in eyes(1, '35')[1]}
    f, e = eyes(1, '10')
    for k, dy, dx in ('eye_dx', 0, 1), ('eye_dy', 1, 0):
        g, m = eyes(1, '10', **{k: 1})
        back = max(e)[1]                                                # the eye behind, whole
        assert {(y + dy, x + dx) for y, x in e if x == back} <= set(m), (k, e, m)
        assert all(g[y, x - 1] != 3 and g[y, x + 1] != 3 for y, x in m), (k, 'a black clump')
    assert all(eyes(1, '10', eye_mid=0)[0][y, e[0][1] + 1] == 0 for y, _ in e)


def test_walk_side_by_side():
    # the console's walk: the character first, four others, five poses each, one look a character
    import sprite_tds as t
    f = t.walk_files('delita')
    head, *rows = f['delita/walk.txt'].decode().splitlines()
    assert len(rows) == 5 and rows[0].startswith('Delita')
    assert all(len(r.split('\t')[1].split(';')) == 5 and len(r.split('\t')[2].split('|')) == len(ss.LOOK_KNOBS) for r in rows)
    n, nc, w, h = (int.from_bytes(f['delita/walk.spp'][k:k + 2], 'little') for k in (4, 6, 8, 10))
    assert (n, nc) == (25, 80) and w * 2 <= 79 and max(map(len, rows)) < 1500      # what the console holds


def test_walk_sheet():
    # every decided look's walk in one file: approved first, in the list's order, every step's
    # picture there, the feet of men and monsters on one row, a second round free
    import time
    import sprite_tds as t
    for key, by in (('delita', 'claude'), ('ramza', 'user'), ('gob', 'user'), ('arli', 'user')):
        ss.set_look(key, ss.look_of(key), by)
    chars = t.characters()
    f = t.sheet_files(chars)
    head, *rows = [r.split('\t') for r in f['sheet.txt'].decode().splitlines()]
    x0, y0 = map(int, head[0].split(','))
    n, nc, w, h = (int.from_bytes(f['sheet.spp'][k:k + 2], 'little') for k in (4, 6, 8, 10))
    keys = [c['key'] for c in chars]
    order = [(r[2] != 'approved', keys.index(r[0])) for r in rows]
    assert order == sorted(order) and {r[2] for r in rows} <= {'approved', 'proposed'}
    assert {('ramza', 'approved'), ('gob', 'approved'), ('delita', 'proposed')} <= {(r[0], r[2]) for r in rows}
    assert sum(len(r[3].split(',')) for r in rows) == n <= t.SPP_FRAMES and nc == 5 and max(w, h) <= 64
    at = 0
    for r in rows:
        ids, steps = r[3].split(','), [tuple(map(int, s.split(':'))) for s in r[4].split()]
        assert len(ids) <= 8 and len(steps) <= 16 and {s[0] for s in steps} == set(range(at, at + len(ids))) and all(s[1] for s in steps), r
        at += len(ids)
    steps, cells = t._walk_cells(ss.person('ramza')['canonical'])
    assert [p for p, _ in steps] == ['10', '9', '10', '11', '12', '13', '12', '11']      # the disc's walk
    want, _ = ss.ti_frame(ss.person('ramza')['canonical'], '9')
    fx, fy = ss.FMB_FEET[0] - units.W // 2, ss.FMB_FEET[1] - units.FOOT
    assert (cells['9'][fy:fy + 26, fx:fx + 16] == want + 1).all()
    t0 = time.time()
    assert t.sheet_files(chars) is f and time.time() - t0 < .5


def test_scene_only_and_steps():
    # S12: Teta is staged at Zeakden, never fights: no battle item, only her scenes
    import sprite_tds as t
    ch = t._character('teta')
    assert ss.group(ch['person'])[0] == 'S' and t.scene_only(ch)
    rows = t.anim_rows(ch, [q['pose'] for q in t.shown(ch)], True)
    assert rows and all(r['kind'] == 'S' for r in rows)
    # S13: a scene gesture is held (01C's were 2/60 s each), a battle step keeps its wait and
    # its mirror reaches the console (Spin Fist's turn)
    sc = next(r for r in rows if r['key'] == 'scn:01C')
    assert sc['steps'] and all(st['wait'] >= t.SCENE_HOLD for st in sc['steps'])
    # only what the TI plays is listed (lookposes, user 2026-12-23): a battle animation beyond
    # native30 only when the user approved one of its poses, or a scene not traced yet plays it
    ch = t._character('algus')
    use = {str(a['key']): a['use'] for a in ch['anims']}
    listed = t.anim_rows(ch, [q['pose'] for q in t.shown(ch)])
    assert 'useless' in use.values() and all(use[m] != 'useless' for r in listed for m in r['members'])
    every = dict(ch, anims=[dict(a, use='useful') for a in ch['anims']])
    steps = ['%d:%d%s' % (n, st['wait'], ':1' if st['flip'] & 1 else '')               # Spin Fist turns (mirrored)
             for r in t.anim_rows(every, [q['pose'] for q in t.shown(every)]) for n, st in enumerate(r['steps'])]
    assert any(st.endswith(':1') for st in steps) and any(st.count(':') == 1 for st in steps)



def test_triage_default_middles():
    import sprite_tds as t
    import units
    # S2: 'default' tries the shipped look, 'reset' drops the trial
    assert t.try_look('algus', 'default') == units.LOOK == ss.look_norm(None)
    t.try_look('algus', 'reset')
    assert 'algus' not in t.TRIAL
    # S16: battle animations showing the same poses are one row, its verdict theirs
    ch = t._character('algus')
    ch = dict(ch, anims=[dict(a, use='useful') for a in ch['anims']])      # the useless ones too: there they are many
    rows = t.anim_rows(ch, [q['pose'] for q in t.shown(ch)])
    sets = [frozenset(r['poses']) for r in rows if r['kind'][0] == 'C']
    assert len(sets) == len(set(sets)) and any(r.get('alike') for r in rows)
    # S17 + P2: middle images proposed dropped for the kept image before them; an evenly
    # paced one (Treasure, eight facings) gets the rule too, flagged moyenne
    c = ss.character('algus')
    m = ss._middles(c, set())
    treasure = next(a for a in c['anims'] if str(a['key']) == '21')
    assert m and all(v == 'dropped' and sub and sub != p and conf in ('haute', 'moyenne') for p, v, _, sub, conf in m)
    w = [s['wait'] for s in treasure['facings'][0]['steps']]
    assert len(set(w)) == 1 and all(conf == ('moyenne' if 'rythme régulier' in note else 'haute')
                                    for _, _, note, _, conf in m)


def test_frame_rule():
    # P2 (user 2026-12-22): first, last, held, then one in two of the others
    import posebudget as pb
    assert pb.frame_rule(list('AB')) == (['A', 'B'], {})
    kept, sub = pb.frame_rule(list('ABCDEFG'), [1, 1, 1, 9, 1, 1, 1])     # D held
    assert kept == list('ACDFG') and sub == dict(B='A', E='D')
    kept, sub = pb.frame_rule(list('ABCDEA'), [2] * 6)                   # a cycle: no held image
    assert kept == list('ACE') and sub == dict(B='A', D='C')
    assert pb.even([2] * 6) and not pb.even([1, 2])
    q = dict(dist=127, t=3.0, near='9')
    assert pb.replaced(q)[0] == 'basse'
    assert pb.replaced(dict(q, t=.2, brief=True))[0] == 'haute'
    assert pb.replaced(dict(q, dist=6))[0] == 'haute'
    assert pb.replaced(dict(q, t=1.0))[0] == 'moyenne'
    assert pb.replaced(dict(q, dist=None))[0] == 'basse'



def test_look_knobs():
    # S6-S10: neutral by default (units.LOOK; fftu.bin itself is test_ti_frame_is_shipped's),
    # each knob moves a frame, the advanced ones flagged for the console
    import sprite_tds as t
    import units
    knobs = {k['key']: k for k in ss.LOOK_KNOBS}
    assert all(units.LOOK[k] == knobs[k]['values'][knobs[k]['values'].index(units.LOOK[k])] for k in knobs)
    i = ss.person('gafgarion')['canonical']
    base = ss.ti_frame(i, '3', ss.look_norm({}))[0]
    for lk in (dict(hair=1), dict(clothes=1), dict(materials=1), dict(eye_h=3), dict(glint=True)):
        assert (ss.ti_frame(i, '3', ss.look_norm(lk))[0] != base).any(), lk
    rows = [ln.split('\t') for ln in t.look_files('gafgarion')['gafgarion/look.txt'].decode().splitlines()[1:]]
    assert all(len(r) == 7 and len(r[6].split('|')) == len(r[3].split('|')) for r in rows)      # the raw values
    assert {r[0] for r in rows if r[5] == 'A'} == {'eyes', 'eye_guard', 'eye_mid', 'eye_dx', 'eye_dy', 'eye_h', 'eye_gap', 'glint'}



def test_look_ask():
    # S3: « Claude » on the console asks the open session for a look; its proposal closes it
    import sprite_tds as t
    out = {}
    assert t._apply(dict(studio='sprites', type='ask', key='agrias', value='look'), out).startswith('agrias ask')
    assert t.look_files('agrias')['agrias/look.txt'].decode().splitlines()[0].split('\t')[7] == '1'
    assert [x['what'] for p, x in ss.asks() if p == 'agrias'] == ['look']
    ss.set_look('agrias', dict(contrast=1), by='claude', note='test')
    assert not [x for p, x in ss.asks() if p == 'agrias']
    assert t.look_files('agrias')['agrias/look.txt'].decode().splitlines()[0].split('\t')[7] == '0'
    # on an approved look, Claude's waits apart: the console tries it, the user validates it
    ss.set_look('agrias', dict(contrast=2), by='user')
    t._apply(dict(type='ask', key='agrias', value='look'), {})
    ss.set_look('agrias', dict(light=1), by='claude')
    assert ss.look_of('agrias')['contrast'] == 2 and not [x for p, x in ss.asks() if p == 'agrias']
    assert t.look_files('agrias')['agrias/look.txt'].decode().splitlines()[0].split('\t')[8] == '1'
    assert t.try_look('agrias', 'claude')['light'] == 1
    ss.set_look('agrias', t.TRIAL.pop('agrias'), by='user')
    assert 'look_claude' not in ss.record('agrias') and ss.look_of('agrias')['light'] == 1



def test_every_monster_listed():
    # S14: the console lists every monster on the disc, the later chapters' too, by name
    import sprite_tds as t
    mon = {c['key']: c for c in ss.catalogue() if c['group'] in 'CX'}
    assert {'yurei', 'uri', 'ki', 'behi', 'dora2', 'cyoko'} <= set(mon)
    assert set(mon) <= {c['key'] for c in t.characters()}
    assert mon['dora2']['label'] == 'Hydre' and mon['uri']['label'] == 'Uribo'



def test_bosses():
    # the demons and the bosses open through the same conversion, every pose the battle would draw
    # (their ability included) in the bank's frame; Altima's giants take their own scale and anchor
    from monster_appearance import BOSSES
    cat = {ss.sheet(c['canonical'])['name']: c for c in ss.catalogue() if c['group'] == 'X'}
    for name, scale in BOSSES.items():
        i = cat[name]['canonical']
        assert cat[name]['opens'] and cat[name]['family'] == 'FMB1' and scale in (None, ss.fmb_of(i)[2]), name
        nat = ss.native_frames(i)
        assert len(nat) >= 24 and all(ss.ti_frame(i, str(f))[1] is None for f in nat), name
        heads = ss.fmb_heads(i)
        back = {s['frame'] for a in (3, 12) for s in ss.timeline(ss.sheet(i)['seq'], 2 * a + 1)['steps']}
        eyes = {f for f in nat if heads.at(ss.fmb_canvas(i, str(f)), ss.fmb_of(i)[2])[2]}
        front = {s['frame'] for a in (3, 12) for s in ss.timeline(ss.sheet(i)['seq'], 2 * a)['steps']}
        assert not eyes & back and (front <= eyes or not heads.views), name      # an eye on every step, none on a back
    assert not cat['DAMI']['opens']                 # the disc's test card


def test_fmb_monsters():
    # S2: the ordinary monster families open through the game's FMB1 conversion
    # (monster_body_assets), its frames and their bytes as the bank packs them
    import monster_body_bank as mb
    import sprite_tds as t
    cat = {c['key']: c for c in ss.catalogue()}
    for k in ('cyoko', 'bom', 'hyou', 'arli', 'tori', 'minota', 'mol', 'dora1', 'gob', 'sukeru'):
        assert cat[k]['opens'] and cat[k]['family'] == 'FMB1', k
    i = ss.person('bom')['canonical']
    job, pal, scale, flying = ss.fmb_of(i)
    assert job == 100 and not flying and ss.fmb_of(ss.person('arli')['canonical'])[3]
    nat = ss.native_frames(i)
    for f in nat:                                   # every shipped frame converts
        g, err = ss.ti_frame(i, str(f))
        assert err is None and g.shape == ss.FMB_SIZE[::-1] and (g == 0).any()
    g = ss._fmb_gray(i, str(nat[0]), ss.look_norm(None))
    assert ss.cost(i, str(nat[0]))['bytes'] == len(mb.encode(g.clip(0, 3), g >= 0, ss.FMB_FEET)) + 2
    ch = ss.character('bom')
    assert ch['fmb'] and ch['budget']['native30'] > 0 and sum(q['native30'] for q in ch['poses']) == len(nat)
    assert any('SP2' in (q['err'] or '') for q in ch['poses'])     # a failure shows its reason
    assert ss.cut(i, str(nat[0])) == 0
    files = t.character_files('bom')
    assert any(k.endswith('ti.spp') for k in files)


def test_monster_look():
    # the user, 2026-12-24: a monster's look, six knobs, then its eyes and materials (2026-12-25); one look per family, nothing ships
    # before it is approved, and a look tuned on the human converter never reaches a wide body
    import monster_appearance as ma
    import sprite_tds as t
    six = ['light', 'contrast', 'fill', 'vote', 'line', 'ffline']
    eyes = ['m_eyes', 'm_style', 'm_ring', 'm_dx', 'm_dy']
    assert [k['key'] for k in ss.knobs('hyou')] == six + eyes and [k['key'] for k in ss.knobs('bom')] == six     # the Bomb: as it ships (user)
    assert [k['key'] for k in ss.knobs('ki')] == six, 'no eye drawn on the tree'
    assert [k['label'] for k in ss.knobs('sukeru') if k['key'][:3] == 'mat'] == ['Cape', 'Bras, jambes', 'Crâne, côtes']
    assert ss.knobs('ramza') is ss.LOOK_KNOBS
    i = ss.person('bom')['canonical']
    pid = str(ss.native_frames(i)[0])
    base = ss.ti_frame(i, pid, {})[0]
    for k, v in (('light', 6), ('contrast', 3), ('fill', .25), ('fill', .67), ('vote', 'dark'), ('line', False), ('ffline', False)):
        assert (ss.ti_frame(i, pid, {k: v})[0] != base).any(), k
    assert (ss.ti_frame(i, pid, dict(scale=.4, eye_h=1))[0] == base).all(), 'a human knob does nothing'
    old_look = ss.record('sukeru')                       # as the user approved it on the human converter, before S14
    old_look['look'] = dict(value=dict(contrast=2), state='approved', by='user', at='2026-12-20T10:00:00')
    ss.path('sukeru').write_text(json.dumps(old_look))
    assert ss.record('sukeru')['look'] and ss.look_record('sukeru') is None
    assert ss.look_of('sukeru') == ss.look_norm(None)
    old = ss.RECORDS
    folder = ma.os.environ.get('FFT_SPRITE_RECORDS')
    try:
        ss.set_look('bom', dict(light=4, eye_h=1), 'claude')
        rec = ss.record('bom')['look']
        assert rec['value'] == dict(light=4) and rec['body'] == ma.BODY and rec['state'] == 'proposed'
        ma.os.environ['FFT_SPRITE_RECORDS'] = str(ss.RECORDS); ma._looks.cache_clear()
        assert ma.approved_look('BATTLE/BOM.SPR') == {}, 'a proposal never ships'
        ss.set_look('bom', dict(light=4), 'user'); ma._looks.cache_clear()
        assert ma.approved_look('BATTLE/BOM.SPR') == dict(light=4) and ma.approved_look('BATTLE/CYOKO.SPR') == {}
        assert ma.approved_look('BATTLE/SUKERU.SPR') == {}
        f = t.look_files('bom')
        head, *kn = f['bom/look.txt'].decode().splitlines()
        assert head.split('\t')[0] == 'approved' and len(kn) == 6 and len(head.split('\t')[-1].split(';')[0].split('|')[0].split(',')) == 9
        assert not any(k.endswith(('ref.spp', 'walk.spp', 'pti.spp')) for k in f)
        ss.undo('bom'); ss.undo('bom')
    finally:
        ss.RECORDS = old
        ma.os.environ.pop('FFT_SPRITE_RECORDS', None) if folder is None else ma.os.environ.update(FFT_SPRITE_RECORDS=folder)
        ma._looks.cache_clear()


def test_monster_eyes():
    # the user, 2026-12-25: each family its own eye, found in every step; the head never changes in the walk
    import monster_eyes as me
    front, back, fly = (9, 10, 11, 12, 13), (14, 15, 16, 17, 18), (1, 2, 5, 8, 9)
    for key, walks in (('cyoko', (front, back)), ('sukeru', (front, back)), ('gob', (front,)), ('ika', (front,)),
                       ('yurei', (fly,)), ('arli', (fly,)), ('uri', (fly,)), ('dora2', (fly,))):
        i = ss.person(key)['canonical']
        h, scale = ss.fmb_heads(i), ss.fmb_of(i)[2]
        for v, walk in enumerate(walks):
            for f in walk:
                px, py, eyes = h.at(ss.fmb_canvas(i, str(f)), scale)
                x2, y2, push, n = next(e for e in eyes if e[3] == (1 if key == 'dora2' else v))
                own, g = me.VIEWS[h.name][n]['own'], ss._fmb_gray(i, str(f), ss.look_norm(dict(m_eyes=True)))
                (x, y), rows = me.cell(x2, y2, scale, px, py), own
                if isinstance(own, str):
                    rows = [(push, r, t) for r, t in enumerate(me.STYLES[own])]
                m = g >= 0
                edge = m & ~(np.roll(m, 1, 0) & np.roll(m, -1, 0) & np.roll(m, 1, 1) & np.roll(m, -1, 1))
                for c, r, t in rows:
                    for q, grey in enumerate(t):
                        at = y + 44 + r, x + 32 + c + q
                        assert grey == '.' or not m[at] or edge[at] or g[at] == int(grey), (key, f, c + q, r)
    def eye(key, f, **k):
        i = ss.person(key)['canonical']
        return ss._fmb_gray(i, f, ss.look_norm(dict(m_eyes=True, **k)))
    assert (eye('gob', '11') != eye('gob', '11', m_style='gris')).any()
    assert (eye('hyou', '2') == eye('hyou', '2', m_style='gris')).all()          # the Panther's own is the grey slant
    i = ss.person('cyoko')['canonical']                 # shut eyes: nothing is drawn, the grid does not slide
    assert ss.fmb_heads(i).at(ss.fmb_canvas(i, '25'), ss.fmb_of(i)[2]) == (0, 0, [])
    i = ss.person('sukeru')['canonical']                # a material alone
    a, b = (ss._fmb_gray(i, '15', ss.look_norm(dict(mat1=v))) for v in (0, 1))
    assert (b >= a).all() and (b != a).any()


def test_compare_with_shipped():
    # S5: the look page's comparison, the shipped characters' same poses
    import sprite_tds as t
    f = t.look_files('algus')
    rows, *names = f['algus/ref.txt'].decode().strip().split('\t')
    assert names[0] == 'Ramza' and len(names) == 6 and rows == '3'
    assert f['algus/ref.spp'][:4] == b'SPP1' and int.from_bytes(f['algus/ref.spp'][4:6], 'little') == 18
    assert t.look_files('ramza')['ramza/ref.txt'].decode().split('\t')[1] == 'Delita'     # not itself



def test_portrait():
    # S11: the portrait's conversion, neutral = the bytes common_portraits ships; tried and
    # validated from the console as a Studio decision
    import sprite_tds as t
    import common_portraits as cp
    import extract
    import interface
    disc, files = extract.disc_files(ss.DISC)
    i = ss.person('algus')['canonical']
    assert bytes(interface.planes(ss.portrait_ti(i), 32)) == cp.portrait(disc, files, ss.sheet(i)['name'])
    assert (ss.portrait_ti(i, dict(plight=2)) != ss.portrait_ti(i)).any()
    f = t.look_files('algus')
    assert [ln.split('\t')[0] for ln in f['algus/look.txt'].decode().splitlines() if ln.split('\t')[5:6] == ['P']] == \
        ['plight', 'pcontrast', 'pskin']
    assert f['algus/pti.spp'][:4] == b'SPP1' and f['algus/pps1.spp'][:4] == b'SPP1'
    t._apply(dict(type='ptry', key='algus', value='plight=5'), {})
    assert t.PTRIAL['algus']['plight'] == 2
    t._apply(dict(type='portrait', key='algus'), {})
    assert ss.portrait_of('algus')['plight'] == 2 and ss.record('algus')['portrait']['state'] == 'approved'
    assert 'algus' not in t.PTRIAL
    # the generator ships the approved conversion, on every sheet of the person; a proposal
    # elsewhere ships nothing
    ss.set_portrait('delita', dict(pskin=1), by='claude')
    os.environ['FFT_SPRITE_RECORDS'] = str(ss.RECORDS)
    cp._approved.clear()
    try:
        name = ss.sheet(i)['name']
        assert cp.approved(name) == dict(plight=2) and cp.approved('DILY') is None
        assert cp.portrait(disc, files, name) == bytes(interface.planes(ss.portrait_ti(i, dict(plight=2)), 32))
        assert cp.portrait(disc, files, name, {}) == bytes(interface.planes(ss.portrait_ti(i), 32))
    finally:
        del os.environ['FFT_SPRITE_RECORDS']
        cp._approved.clear()



def test_scene_people():
    # Chapter I's people a scene draws whole from an EVTCHR bank on a borrowed body (user
    # 2026-12-21: « il manque le père de Ramza »): their own person, their bank's colours,
    # their scene poses only; a known person's such poses stay on its page
    p = ss.person('balbanes')
    assert p['name'] == 'Balbanes' and p['chapters'] == [1] and ss.group(p) == ('S', 'Balbanes')
    ch = ss.character('balbanes')
    assert ch['poses'] and all(q['pose'].startswith('E3:') and not q['err'] for q in ch['poses'])
    assert not any(a['actions'] for a in ch['anims'])
    i = p['canonical']
    a = ss.ps1_rgba(i, ss.idle_pose(i))
    assert a[..., 3].any() and ss.ti_frame(i, '9')[0] is None           # no battle frame
    assert any(q['pose'].startswith('E25:') for q in ss.character('dycedarg')['poses'])
    for k, frames in (('soldat_moulin_1', {'E26:217', 'E26:226'}), ('soldat_moulin_2', {'E26:211', 'E26:227'})):
        ch = ss.character(k)                 # a job's design: its own scene poses only
        assert ss.group(ss.person(k))[0] == 'S' and {q['pose'] for q in ch['poses']} == frames
        assert all(a['kind'] == 'scene' for a in ch['anims'])
    assert any(q['pose'].startswith('E26:') for q in ss.character('teta')['poses'])
    # no colour swap (user 2026-12-21): a knight recoloured has no page; Golagros keeps only
    # his own scene pose (bank 14, carrying Teta off)
    assert not any(s.get('label') in ('gustav', 'miluda') or s.get('pal') for s in ss.sheets())
    g = ss.character('golagros')
    assert ss.group(ss.person('golagros')) == ('S', 'Golagros')
    assert g['poses'] and all(q['pose'].startswith('E14:') for q in g['poses'])
    # its record names the bank, never the borrowed body: Alma's shipped look stays hers
    ss.set_look('balbanes', dict(contrast=1), by='user')
    assert ss.record('balbanes')['sheets'] == ['EVT3_0']
    os.environ['FFT_SPRITE_RECORDS'] = str(ss.RECORDS)
    units._approved.clear()
    try:
        assert units.approved_look('ARUMA') is None and units.approved_look('KNIGHT_W') is None
    finally:
        del os.environ['FFT_SPRITE_RECORDS']
        units._approved.clear()
    # the web's list: the console's groups and names (Chapter I's monsters under « Monstres »)
    cat = {c['key']: c for c in ss.catalogue()}
    assert cat['cyoko']['label'] == 'Chocobo' and cat['cyoko']['group_name'] == 'Monstres du chapitre 1'
    assert cat['dora2']['group_name'] == 'Monstres'
    assert sorted(c['order'] for c in cat.values()) == list(range(len(cat)))



def test_walk_jumps():
    """An eye that leaves its place on the head is seen, the head's own bounce is not (the lancers, 2026-12-28)."""
    import numpy as np
    import walkplate
    head = np.full((26, 16), -1)
    head[1:12, 3:13], head[2:12, 4:12], head[3:12, 5:11] = 0, 3, 1
    head[7:9, [6, 8]] = 3
    low = np.vstack([head[:1], head[:-1]])
    f = {'9': low, '10': head, '11': head, '12': head, '13': low}
    assert walkplate.jumps(f) == {}
    moved = head.copy()
    moved[7:9, 8], moved[7:9, 9] = 1, 3
    assert walkplate.jumps({**f, '12': moved}) == {'12': [(7, 8), (7, 9)]}

if __name__ == '__main__':
    for name, fn in list(globals().items()):
        if name.startswith('test_'):
            fn()
            print('ok', name)
