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
    assert line == ['E017', '0', 'Feu', 'Fire 2', '2666', 'image', '1', 'Fire, Fire 2', 'Fire 4', 'livré'], line


if __name__ == '__main__':
    for name, fn in list(globals().items()):
        if name.startswith('test_'):
            fn()
    print('test_fxstudio: ok')
