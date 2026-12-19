#!/usr/bin/env python3
"""The Sprite Studio's rules on scratch records (studio/SPRITE_STUDIO.md): the SEQ interpreter
against the idle recorded in units.py, the TI frame and its record = the shipped converter's,
the scene census against Chapter I's (campaign/CHAPTER1_EVENT_POSES_FX.md), the TI clusters,
and the verdict rules (Claude proposes, the user decides). Needs the local disc; ~10 s."""
import os
import sys
import tempfile
from pathlib import Path

os.environ['FFT_SPRITE_SANDBOX'] = tempfile.mkdtemp(prefix='sprite-studio-')
sys.path.insert(0, str(Path(__file__).resolve().parent))
import spritestudio as ss  # noqa: E402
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
    when this tree has built it: unit 0, the frames in units.FRAMES order)."""
    fftu = ss.FFT / 'fftu.bin'
    for k, f in enumerate(units.FRAMES):
        s, err = ss.ti_frame(1, f)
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
    poses = [dict(pose=str(f), native30=f in units.NATIVE30, combat=True, appear=0) for f in (9, 10, 98, 99)]
    rep = ss.clusters(1, poses, 0)
    assert rep['99'] == '98' or rep['98'] == '99'     # identical on the TI (measured: 0 px)
    assert rep['9'] == '9' and rep['10'] == '10'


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
    nid = ss.annotate('ramza', 'trop proche de 85 ?', pose='84')
    ss.reply('ramza', nid, 'Oui : 14 px.')
    assert ss.record('ramza')['notes'][0]['state'] == 'answered'
    assert not ss.open_notes()
    rec = ss.record('ramza')
    assert rec['disc'] and rec['converter'] and rec['schema'] == ss.SCHEMA


if __name__ == '__main__':
    for name, fn in list(globals().items()):
        if name.startswith('test_'):
            fn()
            print('ok', name)
