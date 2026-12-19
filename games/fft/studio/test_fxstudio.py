"""The Effects Studio's rules without the disc (make studio-test, < 1 s): plan V3 parsed into
its 70 assets to rip, every one in a category, the console's FXC1 film round-trips, the x1
clock, the console's list format."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fxstudio as F  # noqa: E402


def test_plan():
    rows = F.parse_plan()
    by = {t: [r for r in rows if r['tier'] == t] for t in (1, 2, 3)}
    assert [len(by[t]) for t in (1, 2, 3)] == [30, 20, 20], [len(by[t]) for t in (1, 2, 3)]
    assert [r['n'] for r in by[1]] == list(range(1, 31))
    choco = by[1][0]
    assert (choco['name'], choco['effect'], choco['units']) == ('Choco Attack', 316, 40), choco
    assert by[1][4]['also'] == ['Turn Punch']
    steal = next(r for r in by[1] if r['name'] == 'Steal')
    assert steal['effect'] == 103 and steal['note'] == 'E103-E110'
    names = [r['name'] for r in by[3]]
    assert names[0] == 'Spin Fist' and names[-1] == 'Shock!' and 'Sword Spirit' in names, names
    assert next(r for r in by[3] if r['name'] == 'Tail Swing')['note'] == "and the dragon's Dash"


def test_categories():
    for r in F.parse_plan():
        assert F.category(r['name']) != 'other', r['name']
    assert F.category('Holy') == 'light' and F.category('Icewolf Bite') == 'sword'
    assert F.category('Shell') == 'buff' and F.category('Bite') == 'monster'
    plan = {r['name'] for r in F.parse_plan()} | {'Fire 2', 'Haste'}
    for a, b, _ in F.REUSE:
        assert a in plan and b in plan, (a, b)


def test_fxc_roundtrip():
    import numpy as np
    from PIL import Image
    rng = np.random.default_rng(1)
    base = rng.integers(0, 255, (24, 32, 3), dtype=np.uint8)
    frames = []
    for k in range(5):
        a = base.copy()
        a[k * 4:k * 4 + 4, 8:16] = (255, 255, 255)
        frames.append(Image.fromarray(a))
    data = F.fxc(frames, 34)
    back, ms = F.unfxc(data)
    assert ms == 34 and len(back) == 5 and back[0].shape == (24, 32)
    for im, b in zip(frames, back):
        rgb = np.asarray(im, dtype=np.int32)
        r = (b.astype(np.int32) >> 11) << 3
        assert np.abs(r - rgb[..., 0]).mean() < 40          # one shared palette: close, not exact
    assert (back[1][4:8, 8:16] == back[1][4, 8]).all()          # the white patch decodes flat


def test_timeline():
    t = F.timeline(119, 30)                                      # PS1 2.0 s, TI 1.0 s
    assert len(t) == 40 and t[0] == (0, 0) and t[-1][0] == 116 and t[-1][1] == 29
    assert t[30] == (89, 29)                                     # the TI holds its last picture


def test_list_text():
    row = dict(id='E017', tier=0, category_label='Feu', name='Fire 2', size=2666, kind='image',
               film=dict(variant='livré'), plays=['Fire', 'Fire 2'], reuse=[dict(name='Fire 4')], note='')
    line = F.list_text([row]).decode().rstrip('\n').split('\t')
    assert line == ['E017', '0', 'Feu', 'Fire 2', '2666', 'image', '1', 'Fire, Fire 2', 'Fire 4', 'livré', ''], line
    row.update(id='E019', group=dict(rep='E017', label='Feu : Fire 2', score=0.861, size=2))
    assert F.list_text([row]).decode().rstrip('\n').split('\t')[-1] == '~ Fire 2 (0.86)'
    row.update(id='E017')
    assert F.list_text([row]).decode().rstrip('\n').split('\t')[-1] == 'représentant de 2 effets'


def test_stage():
    # a human set; a monster technique through Goblin's set 0xB3 slot 0 poked; ranges under 2
    # widened to 4 (vertical tolerance off); a range-0 ability cast on the caster
    t = dict(sets=['?'] * 64, staging={'17': [11, 1]}, monster={'270': [0xB3, 0]},
             range={'17': [4, 1, 2, 0], '270': [1, 0, 2, 9], '277': [0, 2, 3, 2]})
    t['sets'][11] = 'Black Magic'
    assert F.stage(t, 0x11) == dict(set=11, index=1, set_name='Black Magic', pokes=[], aim=None, how='humain')
    st = F.stage(t, 0x10e)
    r, m = F.ABILITY_RANGE + 14 * 0x10e, F.MONSTER_SETS + 5 * 3
    assert st['how'] == 'monstre' and (st['set'], st['index'], st['aim']) == (0xB3, 0, None), st
    assert st['pokes'] == ['0x%x=4' % r, '0x%x=1' % (r + 3), '0x%x=128' % m, '0x%x=14' % (m + 1)], st
    st = F.stage(t, 0x115)
    assert st['aim'] == '' and st['pokes'][-1] == '0x%x=21' % (m + 1), st
    assert F.stage(t, None) is None and F.stage(t, 0x171) is None


def test_likeness_and_groups():
    a = dict(shape=[1, 0, 0, 0], colour=[1, 0], rhythm=[0, 1, 0], length=2.0, size=0.2)
    assert F.likeness(a, a)[0] == 1.0
    b = dict(shape=[0, 0, 0, 1], colour=[0, 1], rhythm=[1, 0, 0], length=4.0, size=0.1)
    s, parts = F.likeness(a, b)
    assert s == round(0.10 * 0.5 + 0.10 * 0.5, 3), (s, parts)
    assert parts == dict(shape=0, colour=0, size=0.5, length=0.5, rhythm=0), parts
    score = {}
    for x, y, v in (('A', 'B', 0.9), ('A', 'C', 0.85), ('B', 'C', 0.8), ('A', 'D', 0.3), ('B', 'D', 0.2), ('C', 'D', 0.79)):
        score[x, y] = score[y, x] = v
    assert sorted(map(sorted, F.cluster(['A', 'B', 'C', 'D'], score))) == [['A', 'B', 'C'], ['D']]


if __name__ == '__main__':
    for name, fn in list(globals().items()):
        if name.startswith('test_'):
            fn()
    print('test_fxstudio: ok')
