"""The Effects Studio's rules without the disc (make studio-test, < 1 s): plan V3 parsed into
its 70 assets to rip, every one in a category, the console's FXC1 film round-trips, the x1
clock, the console's list format; E3's verdicts, notes and coverage family on scratch
records, E5's plan refusing anything the user has not approved."""
import json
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
    assert by[1][4]['also'] == ['Tackle', 'Dash', 'Turn Punch', 'Eye Gouge']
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
    assert line == ['E017', '0', 'Feu', 'Fire 2', '2,7 Ko', 'image', '1', 'Fire, Fire 2', 'Fire 4', 'livré', '', '-', '0', '', '0', '', '-'], line
    row.update(id='E019', group=dict(rep='E017', label='Feu : Fire 2', score=0.861, size=2))
    assert F.list_text([row]).decode().rstrip('\n').split('\t')[-7] == 'proche de Fire 2 (0.86)'
    row.update(id='E017')
    assert F.list_text([row]).decode().rstrip('\n').split('\t')[-7] == 'représentant de 2 effets'
    row.update(light=F.light(dict(fps_ti=12.1, bytes=2666)))
    assert F.list_text([row]).decode().rstrip('\n').split('\t')[-1] == 'g'


def test_light():
    L = lambda fps, size, **k: (F.light(dict(fps_ti=fps, bytes=size, **k)) or {}).get('color')
    assert L(12.1, 2666) == 'green'                  # Fire 2
    assert L(2.5, 1612) == 'red'                     # Flare
    assert L(7.0, 2000) == 'orange' and L(15.0, 5000) == 'orange'
    assert L(10.0, 4096) == 'green' and L(6.0, 6144) == 'orange'      # the bounds
    assert L(15.0, 6145) == 'red' and L(5.9, 1000) == 'red'
    assert L(15.0, 1000, ti_error='x') is None and F.light(None) is None
    assert F.light(dict(fps_ti=12.1, bytes=2666))['why'] == '12,1 fps · 2,6 Ko'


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


def test_console_texts():
    assert F.size_text(dict(size=2666, film=None)) == '2,7 Ko'
    assert F.size_text(dict(size=None, film=dict(bytes=4576))) == '4,6 Ko'
    assert F.size_text(dict(size=None, film=None)) == 'est. 6 Ko'        # never '~6000': it read '-6000'
    assert F._clip('a, b', 95) == 'a, b'
    long = ', '.join('Ability %d' % i for i in range(30))
    assert len(F._clip(long)) <= 95 and F._clip(long).endswith('…') and ', Ability' not in F._clip(long)[-3:]


def _sandbox():
    import os
    import tempfile
    d = tempfile.mkdtemp(prefix='fxdecide-')
    os.environ['FFT_EFFECT_SANDBOX'] = d
    return d


def test_verdicts_and_notes():
    import fxdecide as D
    d = _sandbox()
    v = D.decide('E901', 'share', by='claude', share_with='E019', note='même goutte')
    assert v['state'] == 'proposed' and D.load('E901')['verdict']['share_with'] == 'E019'
    assert not Path(d, 'ledger.jsonl').exists()          # a proposal is not the user's choice
    assert D.approve('E901')['state'] == 'approved'
    assert Path(d, 'ledger.jsonl').read_text().count('\n') == 1
    for bad in (('E901', 'maybe'), ('E901', 'share'), ('E901', 'variant')):
        try:
            D.decide(*bad)
            raise AssertionError(bad)
        except ValueError:
            pass
    try:
        D.decide('E901', 'variant', variant='nope')
        raise AssertionError('unknown variant accepted')
    except ValueError:
        pass
    D.add_variant('E901', 'petit', ['--scale', '0.5'], 'gain')
    assert D.decide('E901', 'variant', variant='petit')['state'] == 'approved'
    n = D.annotate('E901', 'trop haut ?')
    assert [x['id'] for x in D.waiting()] == ['E901']
    D.reply('E901', n, 'oui, --fit 82')
    assert D.waiting() == []
    assert set(D.all_records()) == {'E901'}


def test_family_and_cover():
    import fxdecide as D
    assert D.family('Hi-Ether') == D.family('Ether') == 'ether'
    assert D.family('X-Potion') == 'potion' and D.family('Fire 3') == 'fire'
    a = dict(shape=[1, 0, 0, 0], colour=[1, 0], rhythm=[0, 1, 0], length=2.0, size=0.2)
    b = dict(a, colour=[0, 1])
    s, parts = D.cover_score(a, b)
    assert s == 0.9 and parts['colour'] == 0, (s, parts)          # a colour swap costs 0.10 only
    assert 'recoloriable' in D._why(parts, True) and D._why(parts, True).startswith('même famille')


def test_ship_refuses_without_the_user():
    import fxdecide as D
    import fxship
    # a manifest with nothing shipped: the abilities below are made up, the real file ships 0x001
    empty = Path(_sandbox(), 'effects.json')
    empty.write_text(json.dumps(dict(json.loads(F.SHIPPED.read_text()), effects=[])))
    keep, F.SHIPPED = F.SHIPPED, empty
    t = dict(effect=[5, 5, -1], names=['Potion', 'Hi-Potion', ''])
    rows = [dict(id='E005', ability=0, shipped=None)]
    assert fxship.plan('E005', rows, t)['refused']                  # no verdict
    D.decide('E005', 'keep', by='claude')
    assert fxship.plan('E005', rows, t)['refused']                  # Claude's proposal only
    D.decide('E005', 'drop')
    assert 'abandon' in fxship.plan('E005', rows, t)['refused']
    try:
        D.approve('E005') and fxship.apply('E005')
        raise AssertionError('apply ran without a request')
    except ValueError:
        pass
    D.decide('E005', 'keep')
    p = fxship.plan('E005', rows, t)
    assert not p['refused'] and p['bank'] == 'ffe005', p
    assert [e['kind'] for e in p['entries']] == ['bank', 'shared'] and p['entries'][1]['of'] == '0x000'
    assert 'effect_manifest.py build 0x000 --out data/ffe005.bin' in p['rule']
    try:                                                            # frozen: a human's --apply only
        fxship.plan = lambda *a, **k: p
        fxship.apply('E005')
        raise AssertionError('apply ran without confirm')
    except ValueError as e:
        assert 'gelée' in str(e), e
    ch = fxship.choices_with('x\n| Ability | Effect | Retenu |\n|---|\n| a |\n\nafter\n', '| new |')
    assert ch == 'x\n| Ability | Effect | Retenu |\n|---|\n| a |\n| new |\n\nafter\n', ch
    F.SHIPPED = keep


def test_render_time_ceiling():
    """A render that never ends (E071-E080) is stopped at RENDER_SECONDS, kept as failed and
    not tried again."""
    import tempfile
    import time
    d = Path(tempfile.mkdtemp(prefix='fxrender-'))
    (d / 'effect_anim.py').write_text('import time\ntime.sleep(60)\n')
    keep = F.OUT, F.TOOLS, F.RENDER_SECONDS
    F.OUT, F.TOOLS, F.RENDER_SECONDS = d / 'out', d, 1
    try:
        t0 = time.time()
        assert F.decoded('E071', effect=71) == []
        assert time.time() - t0 < 30, time.time() - t0
        assert (d / 'out/E071/decoded/failed').exists()
        t0 = time.time()
        assert F.decoded('E071', effect=71) == [] and time.time() - t0 < 0.5
    finally:
        F.OUT, F.TOOLS, F.RENDER_SECONDS = keep


def test_game_categories():
    """Every effect of the game: Claude proposes (plan, family, rules, set), the user decides."""
    import fxcatalog as C
    import fxdecide as D
    d = _sandbox()
    assert C.family('Fire 3') == 'Fire' and C.family('Hi-Potion') == 'Potion' and C.family('Asura Back') == 'Asura'
    planned, fam = {'E017': 'fire'}, {'Fire': 'fire'}
    assert C.propose('E017', ['Fire 2'], [], planned, fam)[0] == 'fire'
    assert C.propose('E016', ['Fire'], [], planned, fam) == ('fire', 'même famille que Fire')
    assert C.propose('E065', ['Shiva'], ['Summon Magic'], planned, fam)[0] == 'summon'   # the summon, not its ice
    assert C.propose('E112', ['Persuade'], ['Talk Skill'], planned, fam)[0] == 'talk'
    assert C.propose('E128', ['Quicksand'], ['Elemental'], planned, fam)[0] == 'terrain'  # not "Quick"
    assert C.propose('E453', ['Move+2'], [], planned, fam)[0] == 'passive'
    assert C.propose('E449', ['Nothing'], [], planned, fam)[0] == 'other'
    t = dict(names=['', 'Fire', 'Fire 2', 'Persuade'], sets=['', 'Black Magic', 'Talk Skill'],
             effect=[None, 16, 17, 112], staging={'1': [1, 0], '2': [1, 1], '3': [2, 0]}, monster={},
             jobs={'1': ['Wizard'], '2': ['Wizard'], '3': ['Mediator']})
    rows = [dict(id='E017', effect=17, name='Fire 2', category='fire', plays=['Fire 2'], film=None)]
    g = {x['id']: x for x in C.game_effects(t, rows)}
    assert set(g) == {'E016', 'E017', 'E112'} and g['E016']['category'] == 'fire' and g['E016']['category_by'] == 'claude'
    assert g['E112']['jobs'] == ['Mediator'] and g['E017']['planned'] and not g['E016']['planned']
    C.set_category('E016', 'blast')
    g = {x['id']: x for x in C.game_effects(t, rows)}
    assert (g['E016']['category'], g['E016']['category_by'], g['E016']['proposed']) == ('blast', 'user', 'fire')
    assert '"category"' in Path(d, 'ledger.jsonl').read_text()
    r = D.enrich([dict(id='E016', category='fire', category_label='Feu')])[0]
    assert (r['category'], r['category_label']) == ('blast', 'Explosion')
    C.set_category('E016', 'claude')
    assert 'category' not in D.load('E016')
    try:
        C.set_category('E016', 'nope')
        raise AssertionError('unknown category taken')
    except ValueError:
        pass


def test_share_picker():
    """The hand-picked share: a planned effect lends its bank, else it borrows; the console's
    all.txt; the likeness order from coverage and the measured near ones."""
    import json
    import tempfile
    import fxcatalog as C
    import fxdecide as D
    _sandbox()
    rows = [dict(id='E017', effect=17, name='Fire 2', near=[dict(id='E019', score=0.7)]),
            dict(id='E019', effect=19, name='Fire 4', near=[])]
    assert C.share_pick('E017', 'E016', rows=rows) == ('E016', 'E017')      # Fire 2 lends to Fire
    assert D.load('E016')['verdict']['share_with'] == 'E017' and D.load('E016')['verdict']['state'] == 'approved'
    assert C.share_pick('E016', 'E017', rows=rows) == ('E016', 'E017')      # Fire borrows Fire 2's
    assert C.share_pick('E019', 'E017', rows=rows) == ('E019', 'E017')      # both planned: E019 borrows
    x = dict(id='E016', abilities=['Fire'], category='fire', jobs=['Wizard'], family='Fire', planned=False,
             light=dict(color='green'))
    assert C.all_text([x]).decode() == 'E016\tFire\tfire\tFeu\tWizard\tFire\t0\tg\t\t0\n'
    assert C.all_text([dict(x, ai=dict(family='fire-blast', head='E016'))]).decode().endswith('\tg\tfire-blast\t1\n')
    keep = F.OUT
    F.OUT = Path(tempfile.mkdtemp(prefix='fxsim-'))
    try:
        (F.OUT / 'coverage.json').write_text(json.dumps(dict(effects=[
            dict(id='E016', suggest=[dict(id='E017', score=0.9)]),
            dict(id='E018', suggest=[dict(id='E019', score=0.95), dict(id='E017', score=0.8)])])))
        assert C.similar('E017', rows) == ['E016', 'E018', 'E019']
        assert C.similar('E016', rows) == ['E017']
    finally:
        F.OUT = keep


def test_console_pull():
    """What the console writes in studio/efx/out/: a dictated report on the TI (the shared
    reporter's shape), a share picked by hand, a verdict; each applied and deleted."""
    import json
    import fxdecide as D
    import fxtds
    import tds
    _sandbox()
    out = {
        '1.json': dict(type='note', kind='framing', studio='effects', effect='E017', side='ti', x=40, y=30,
                       region=[[30, 20], [50, 20], [40, 40]], frame_ps=3, frame_ti=7, text='  trop haut ', **{'from': '3ds'}),
        '2.json': dict(type='share', key='E019', share_with='E017', **{'from': '3ds'}),
        '3.json': dict(type='verdict', key='E017', value='keep', **{'from': '3ds'}),
        '4.json': dict(type='ask', key='E017', value='variants', **{'from': '3ds'}),
        '5.json': dict(type='bogus', key='E017', **{'from': '3ds'}),
        '6.json': dict(type='tone', key='E017', value='1,0', **{'from': '3ds'}),
        '0.json.err': 'an earlier answer, for the console only',
    }
    gone, put = [], {}

    def req(host, token, method, path, body=None, timeout=60):
        name = path.rsplit('/', 1)[-1]
        if method == 'GET' and path.endswith('/out'):
            return 200, json.dumps(dict(entries=[dict(name=k) for k in out])).encode()
        if method == 'GET':
            return 200, json.dumps(out[name]).encode()
        if method == 'PUT':
            put[name] = body.decode()
            return 200, b''
        gone.append(name)
        return 200, b''
    import fxlayers
    keep = tds.target, tds.req, F.catalogue, fxlayers.tone_variant
    tds.target, tds.req = (lambda h=None: ('h', 't')), req
    F.catalogue = lambda: [dict(id='E017', effect=17), dict(id='E019', effect=19)]   # no disc in the test
    fxlayers.tone_variant = lambda eid, v: gone.append('film') or 'ton-l%sc%s' % tuple(v.split(','))   # no export
    try:
        r = fxtds.pull()
    finally:
        tds.target, tds.req, F.catalogue, fxlayers.tone_variant = keep
    # a failure is said back to the console (NAME.err, its strip) and the request deleted, not retried
    assert len(r['errors']) == 1 and sorted(gone) == ['1.json', '2.json', '3.json', '4.json', '5.json', '6.json',
                                                      '6.json', 'film'], (r, gone)
    assert gone.index('6.json') < gone.index('film'), gone       # a slow one is taken first: « le PC calcule »
    assert r['keys'] == ['E017', 'E019'], r                       # sync_once pushes these at once
    assert r['made'] == [('E017', 'ton-l1c0')], r                  # sync_once measures its cycles next
    assert D.ask_state('E017') == 'pending' and D.ask_state('E019') == ''   # ID.txt line 19
    assert list(put) == ['5.json.err'] and 'bogus' in put['5.json.err'], put
    assert [(e, x['what']) for e, x in D.asks()] == [('E017', 'variants')]
    n = D.load('E017')['notes'][-1]
    assert n['text'] == 'trop haut' and n['report']['kind'] == 'framing' and n['report']['side'] == 'ti', n
    assert n['report']['context'] == dict(frame_ps=3, frame_ti=7) and len(n['report']['region']) == 3, n
    assert D.load('E019')['verdict']['share_with'] == 'E017'        # both planned: E019 borrows
    assert D.load('E017')['verdict']['value'] == 'keep'


def test_console_sync_cycles():
    """A variant the console asked for is pushed at once; its 68000 cycles are measured in a
    thread (the loop's next push carries them); a failed measure is logged, the film stays."""
    import time
    import fxcycles
    import fxtds
    calls, logs = [], []
    keep = fxtds.pull, F.push_3ds, fxcycles.measure, fxtds.tell_claude
    fxtds.tell_claude = lambda host=None: None
    fxtds.pull = lambda host=None: dict(done=['E017 ton : ton-l1c0'], errors=[], made=[('E017', 'ton-l1c0'), ('E019', 'x')],
                                        keys=['E017'])
    F.push_3ds = lambda keys, *a, **k: calls.append(('push', keys)) or 1

    def measure(eid, variant, log=None):
        time.sleep(0.05)
        calls.append((eid, variant))
        if eid == 'E019':
            raise RuntimeError('carrier: boom')
    fxcycles.measure = measure
    try:
        fxtds.sync_once(log=logs.append)
        assert calls[0] == ('push', ['E017']), calls                # the film first (that effect only), not after 22 s
        for _ in range(100):
            if len(calls) == 3 and any('cycles' in m for m in logs):
                break
            time.sleep(0.02)
    finally:
        fxtds.pull, F.push_3ds, fxcycles.measure, fxtds.tell_claude = keep
    assert calls == [('push', ['E017']), ('E017', 'ton-l1c0'), ('E019', 'x')], calls
    assert any('E019 x cycles: carrier: boom' in m for m in logs), logs


def test_console_push_only_changes():
    """The loop's whole push (10 s of encoding) runs again only when a film or a record changed,
    or when the console's index has to be read again."""
    import tempfile
    import fxdecide as D
    import fxtds
    import tds
    root = Path(tempfile.mkdtemp(prefix='efx-'))
    for d in ('out/E017/frames', 'rec'):
        (root / d).mkdir(parents=True)
    film = root / 'out/E017/ti.fxa'
    film.write_bytes(b'one')
    calls = []
    keep = fxtds.pull, F.push_3ds, fxtds.tell_claude, F.OUT, D.records_dir, tds.target, fxtds.PUSH_EVERY, list(fxtds._pushed)

    def push(keys, host=None, **k):
        calls.append(keys)
        tds.INDEX[('h', 'studio/efx')] = {}
        return 0
    fxtds.pull, F.push_3ds, fxtds.tell_claude = lambda host=None: dict(done=[], errors=[]), push, lambda host=None: None
    F.OUT, D.records_dir, tds.target, fxtds.PUSH_EVERY = root / 'out', lambda: root / 'rec', lambda h=None: ('h', 't'), 0

    def rounds():
        n = len(calls)
        for _ in range(4):
            fxtds.sync_once()
        return len(calls) - n
    try:
        fxtds._pushed[:] = [0.0, None]
        assert rounds() == 2 and rounds() == 0, calls       # the first ones: before the index is known
        (root / 'out/E017/frames/0001.png').write_bytes(b'x')
        assert rounds() == 0, 'a frame is not a film'
        film.write_bytes(b'three')
        assert rounds() == 1 and rounds() == 0, 'a film made again'
        (root / 'rec/E017.json').write_text('{}')
        assert rounds() == 1, 'a record'
        tds.INDEX.pop(('h', 'studio/efx'))
        assert rounds() == 2 and rounds() == 0, 'the console back from sleep'
    finally:
        (fxtds.pull, F.push_3ds, fxtds.tell_claude, F.OUT, D.records_dir, tds.target, fxtds.PUSH_EVERY) = keep[:7]
        fxtds._pushed[:] = keep[7]
        tds.INDEX.pop(('h', 'studio/efx'), None)


def test_carrier_cache():
    """The battle-fx carrier is built once per ability and defines (18 s of a variant's 27.5 s,
    Fire 2): the bank is data, every variant is filmed by the same binary."""
    import tempfile
    import effect_review as R
    built = []

    def fake(abil, work, extra=(), name='render'):
        built.append(abil)
        (work / name).write_text('bin')
        return work / name
    keep = F.CARRIERS, R.build_carrier
    F.CARRIERS, R.build_carrier = Path(tempfile.mkdtemp(prefix='carriers-')), fake
    try:
        a, b, c = F.carrier(17, ['-DCAP_FX_TRACE']), F.carrier(17, ['-DCAP_FX_TRACE']), F.carrier(18, ['-DCAP_FX_TRACE'])
        assert built == [17, 18] and a == b != c and a.read_text() == 'bin', built
        assert sorted(p.name.split('-')[0] for p in F.CARRIERS.iterdir()) == ['render', 'render']   # no work dir left
    finally:
        F.CARRIERS, R.build_carrier = keep


def test_render_cache():
    """$FFT_RENDER_CACHE (effect_anim.cached): the decoder's frames kept by key (a Ton then
    only re-quantises), read back identical; another key draws again."""
    import tempfile
    import numpy as np
    import effect_anim as X
    drawn = []

    def draw(v):
        drawn.append(v)
        return [np.full((4, 3, 3), v, np.uint8), np.full((4, 3, 3), v + 1, np.uint8)]
    c = Path(tempfile.mkdtemp(prefix='renders-'))
    a = X.cached(c, (b'raw', 0.55, '0,1', None, 300), lambda: draw(7))
    b = X.cached(c, (b'raw', 0.55, '0,1', None, 300), lambda: draw(9))
    d = X.cached(c, (b'raw', 0.55, '0', None, 300), lambda: draw(3))
    assert drawn == [7, 3], drawn
    assert len(b) == 2 and all((x == y).all() and y.dtype == np.uint8 for x, y in zip(a, b)), b
    assert int(d[0][0, 0, 0]) == 3
    assert len(list(c.glob('*.npz'))) == 2 and not list(c.glob('*.tmp*'))
    # render itself: drawn each time without the variable, once with it (keep's order ignored)
    import inspect
    import os
    calls = []

    def fake(*a, **k):
        calls.append(1)
        return [np.zeros((2, 2, 3), np.uint8)]
    fake.__signature__ = inspect.signature(X._render_drawn)
    keep = X._render_drawn, os.environ.pop('FFT_RENDER_CACHE', None)
    X._render_drawn = fake
    try:
        X.render(b'r', [], [], [], (8, 8), (4, 4), 0.55, keep={1, 2})
        X.render(b'r', [], [], [], (8, 8), (4, 4), 0.55, keep={1, 2})
        os.environ['FFT_RENDER_CACHE'] = str(c / 'r')
        X.render(b'r', [], [], [], (8, 8), (4, 4), 0.55, keep={2, 1})
        X.render(b'r', [], [], [], (8, 8), (4, 4), 0.55, keep={1, 2})
        X.render(b'r', [], [], [], (8, 8), (4, 4), 0.6, keep={1, 2})
    finally:
        X._render_drawn = keep[0]
        os.environ.pop('FFT_RENDER_CACHE', None)
        if keep[1] is not None:
            os.environ['FFT_RENDER_CACHE'] = keep[1]
    assert len(calls) == 4, calls                                 # 2 unset, 1 kept and read, 1 other scale


def test_layer_combos():
    """Every layer combination filmed ahead (two layers: three films), resumable; the console
    gets ID.cmb and ID_K<mask>.fxa; a combo whose layers changed is left out; retaining the
    ticked set as a variant serves the combo's film without filming again."""
    import json
    import tempfile
    import fxdecide as D
    import fxlayers
    from PIL import Image
    _sandbox()
    filmed = []

    def fake_ti(r, log, args=None, pool=None, variant=None):
        filmed.append(variant)
        kept = args[args.index('--keep') + 1].split(',')                     # the films' order varies (threads)
        return [Image.new('RGB', (160, 100), 'white')] * 2, dict(variant=variant, bytes=1500 + 100 * len(kept),
                                                                  images=10, ticks=30, head=60, peak=None, args=args)
    keep = F.OUT, F._ti, F.catalogue
    F.OUT = Path(tempfile.mkdtemp(prefix='fxcombo-'))
    F._ti, F.catalogue = fake_ti, lambda: [dict(id='E019', effect=19, ability=19), dict(id='E020', effect=20, ability=20)]
    try:
        for eid, names in (('E019', ['0', '2']), ('E020', [str(i) for i in range(7)])):   # E020: seven, too many
            fxlayers.layers_dir(eid).mkdir(parents=True)
            (fxlayers.layers_dir(eid) / 'layers.json').write_text(json.dumps(dict(layers=[dict(inst=n) for n in names])))
        assert fxlayers.combos(log=lambda m: None) == (3, 0, 0) and sorted(filmed) == ['combo-1', 'combo-2', 'combo-3']
        assert fxlayers.combos(log=lambda m: None) == (0, 3, 0) and len(filmed) == 3        # resumed: nothing to do
        files = fxlayers.combo_files('E019', ['0', '2'])
        assert sorted(files) == ['E019.cmb', 'E019_K1.fxa', 'E019_K2.fxa', 'E019_K3.fxa'], sorted(files)
        assert files['E019.cmb'].decode().splitlines() == ['1 1600 10.0', '2 1600 10.0', '3 1700 10.0'], files['E019.cmb']
        assert fxlayers.combo_files('E019', ['2', '0']) == {}                  # the layers reordered: stale
        name = fxlayers.kept_variant('E019', '0,2', log=lambda m: None)       # Y on the console
        assert len(filmed) == 3 and D.variants('E019')[-1]['bytes'] == 1700, name
    finally:
        F.OUT, F._ti, F.catalogue = keep


def test_console_link():
    """claude.txt on the console: 1 while a Claude session reads the requests, written on a
    change only, told again to a console that comes back."""
    import os
    import tempfile
    import core
    import fxtds
    import tds
    puts = []
    keep = tds.req, core.WATCH
    tds.req = lambda h, t, m, path, body=None, timeout=60: puts.append((path, body)) or (200, b'')
    with tempfile.TemporaryDirectory() as d:
        core.WATCH = Path(d) / 'x/claude-watch'
        try:
            fxtds._told.clear()
            fxtds.tell_claude('h'); fxtds.tell_claude('h')
            core.watch_beat()
            fxtds.tell_claude('h'); fxtds.tell_claude('h')
            os.utime(core.WATCH, (1, 1))                       # the session is gone
            fxtds.tell_claude('h')
            fxtds._told.clear()
            fxtds.tell_claude('h')
        finally:
            tds.req, core.WATCH = keep
            fxtds._told.clear()
    assert puts == [('/fs/studio/efx/claude.txt', v) for v in (b'0', b'1', b'0', b'0')], puts


def test_console_api():
    """`fft-effects 3ds ACT`: the names become the console's efx acts (studio_efx.inc efx_api),
    a shot fetches both screens by efxshot."""
    import fxtds
    import tds
    assert [fxtds.api_act(x) for x in ('open', 'tap', 'state', 'efxkey', 'cmp', 'confirm')] == [
        'efx', 'efxtap', 'efxstate', 'efxkey', 'efxcmp', 'efxconfirm']
    calls = []
    keep = tds.act, tds.shot
    tds.act = lambda a, host=None, **kv: calls.append((a, kv)) or dict(ok=True)
    tds.shot = lambda d, host=None, action='shot': calls.append((action, d)) or dict(files=[d + '/shot-top.png'])
    try:
        assert fxtds.act('verdict', None, None, v='keep') == dict(ok=True)
        assert fxtds.act('tap', None, '/x', x='10', y='40')['shot'] == ['/x/shot-top.png']
        fxtds.act('shot', None, '/y')
    finally:
        tds.act, tds.shot = keep
    assert calls == [('efxverdict', dict(v='keep')), ('efxtap', dict(x='10', y='40')), ('efxshot', '/x'), ('efxshot', '/y')], calls


def test_native_entry():
    """A shipped native program is filmed off its `@N` entry and its ffpz program, not refused."""
    import fxstudio as F
    m = F.native_entry(0x02c)
    assert m['prim'] == 126 and m['program'] == 'meteor' and m['once'] and m['ticks'] == 150, m
    assert F.native_entry(0x010) is None


def test_claude_variants():
    """Point 7: a click asks once; Claude's three renders are filmed, a known setting is served
    again without filming, the request is closed, the console gets the variants' line and films."""
    import json
    import tempfile
    import fxdecide as D
    import fxstudio as F
    from PIL import Image
    _sandbox()
    a = D.ask('E019')
    assert D.ask('E019')['id'] == a['id'] and [e for e, _ in D.asks()] == ['E019']
    filmed = []

    def fake_ti(r, log, args=None, pool=None, variant=None):
        filmed.append(variant)
        assert D.ask_state('E019') == 'working'                       # « Claude y travaille »
        return [Image.new('RGB', (160, 100), 'white')] * 3, dict(variant=variant, bytes=2048 + 100 * len(args),
                                                                  images=12, ticks=30, head=60, peak=None, args=args)
    keep = F.OUT, F._ti, F.catalogue
    F.OUT = Path(tempfile.mkdtemp(prefix='fxvar-'))
    F._ti, F.catalogue = fake_ti, lambda: [dict(id='E019', effect=19, ability=19)]
    try:
        out = D.claude_variants('E019', [('petit', ['--scale', '0.6'], 'fx'), ('court', ['--keep', '0,2'], 'fx'),
                                         ('vif', ['--step', '1'], 'fx')])
        assert sorted(filmed) == ['court', 'petit', 'vif'] and all('error' not in m for m in out.values()), out
        assert not D.asks() and D.load('E019')['asks'][0]['state'] == 'done' and D.ask_state('E019') == 'done'
        D.add_variant('E019', 'encore', ['--scale', '0.6'], 'fx')       # petit's settings again
        m = D.film_variant('E019', 'encore')
        assert len(filmed) == 3 and m['name'] == 'encore' and m['hash'] == out['petit']['hash']
        vs = {v['name']: v for v in D.variants('E019')}
        assert vs['petit']['light']['color'] == 'green' and vs['petit']['by'] == 'claude'
        mp = D.variant_dir('E019', 'petit') / 'meta.json'                # fxcycles' figures, measured after
        mp.write_text(json.dumps(dict(json.loads(mp.read_text()), cycles=dict(peak=287410))))
        line, films = D.console_variants('E019')
        assert line.split(';')[0].startswith('encore|g|') and len(films) == 4 and len(line.split(';')) == 4, line
        vs = {v.split('|')[0]: v.split('|') for v in line.split(';')}
        assert vs['petit'][4] == '287410' and vs['encore'][4] == '', line      # name|light|bytes|fps|peak
    finally:
        F.OUT, F._ti, F.catalogue = keep


def test_kept_images():
    """Point c: images.json becomes the console's ID.img; « Images gardées » makes a variant of
    the effect's own export with --frames, filmed."""
    import json
    import tempfile
    import fxdecide as D
    import fxstudio as F
    from PIL import Image
    _sandbox()
    k = dict(archive=2666, ticks=42, raw=[300, 320, 310], src=[0, 2, 4], image=[-1, 0, 0, 1, 2, -1],
             wash=[0, 1, 2, 3, 4, 0], args=['--scale', '0.6'], pool='9512,3000', parts=[3], source=5)
    lines = F.img_text(k).splitlines()
    assert lines[0] == '2666 42 3 6' and lines[2] == '0 2 4' and lines[3] == '-1 0 0 1 2 -1', lines
    seen = []

    def fake_ti(r, log, args=None, pool=None, variant=None):
        seen.append((args, pool))
        return [Image.new('RGB', (160, 100), 'white')] * 2, dict(variant=variant, bytes=1000, images=2, ticks=42,
                                                                  head=60, peak=None, args=args, kept=k)
    keep = F.OUT, F._ti, F.catalogue
    F.OUT = Path(tempfile.mkdtemp(prefix='fxkept-'))
    F._ti, F.catalogue = fake_ti, lambda: [dict(id='E017', effect=17, ability=17)]
    try:
        F.film_dir('E017').mkdir(parents=True)
        (F.film_dir('E017') / 'images.json').write_text(json.dumps(k))
        assert D.kept_variant('E017', '0,4') == 'images-2'
        assert seen == [(['--scale', '0.6', '--frames', '0,4'], '9512,3000')], seen
        m = json.loads((D.variant_dir('E017', 'images-2') / 'meta.json').read_text())
        assert 'kept' not in m and D.load('E017')['variants']['images-2']['by'] == 'user'
    finally:
        F.OUT, F._ti, F.catalogue = keep


def test_layers():
    """Point a: the layers' console files (ID.lay's calibrated line, a cropped FXA1 a layer),
    the record's titles and core, the « Couches » variant (--keep replaced)."""
    import json
    import tempfile
    import numpy as np
    import fxdecide as D
    import fxlayers as L
    import fxstudio as F
    import fxtiles
    _sandbox()
    assert L.with_keep(['--keep', '0,1', '--scale', '0.55'], ['2', 'mesh']) == ['--keep', '2,mesh', '--scale', '0.55']
    assert L.keep_of(['--fit', '9']) is None and L.keep_of(['--keep', '4,5']) == ['4', '5']
    a = np.zeros((3, 100, 160), np.uint8)
    a[1, 40:44, 70:72] = 2
    b = np.zeros((3, 100, 160), np.uint8)
    b[2, 50:52, 90:91] = 1
    # one image of 4 rows 2 px wide (x 70-71): its rim's two rows span one byte, its own
    # four rows two (x 69-72): 8 + 2 x (2 + 3) + 4 x (2 + 6)
    assert L.estimate_raw({'0': a}, ['0']) == 8 + 2 * 5 + 4 * 8
    keep = F.OUT, F.catalogue
    F.OUT = Path(tempfile.mkdtemp(prefix='fxlay-'))
    r = dict(id='E017', effect=17, ability=17, shipped=dict(kind='bank', args=['--keep', '0', '--scale', '0.55'], pool='fx'))
    F.catalogue = lambda: [r]
    seen = []
    keep_film = D.film_variant
    D.film_variant = lambda eid, name, log=print: seen.append((eid, name))
    try:
        d = L.layers_dir('E017')
        d.mkdir(parents=True)
        np.savez_compressed(d / 'layers.npz', L0=a, L1=b)
        (d / 'layers.json').write_text(json.dumps(dict(effect=17, frames=3, keep='0', layers=[
            dict(inst='0', draws=9, pixels=8, frames=1), dict(inst='1', draws=2, pixels=2, frames=1)])))
        (d / 'sizes.json').write_text(json.dumps(dict(source=3, ticks=6, archive=40, packed=True,
                                                      images=[dict(src=1, raw=46)], parts=[1])))
        L.set_title('E017', '1', 'étincelles', core=True)
        f = L.console_files('E017', r)
        lines = f['E017.lay'].decode().splitlines()
        head = lines[0].split()
        assert head[:7] == ['2', '3', '6', '40', '46', '1', '12512'], head
        assert (int(head[7]), int(head[8])) == (68, 39) and int(head[9]) == round(1000 * 46 * 3 / 50), head
        assert lines[1] == '0|0|couche 0' and lines[2] == '1|1|étincelles', lines   # Claude's core first
        fr, _ = fxtiles.decode(f['E017_L0.fxa'])
        assert len(fr) == 3 and fr[1][40 - 39, 70 - 68] == 2 and fr[1].shape[1] % 4 == 0
        assert D.load('E017')['layers']['1'] == dict(D.load('E017')['layers']['1'], title='étincelles', by='claude', core=True)
        assert L.kept_variant('E017', '0,1') == 'couches-0.1' and seen == [('E017', 'couches-0.1')]
        v = D.load('E017')['variants']['couches-0.1']
        assert v['args'] == ['--keep', '0,1', '--scale', '0.55'] and v['pool'] == 'fx' and v['by'] == 'user', v
        assert [w['inst'] for w in L.web_rows('E017')] == ['0', '1'] and L.web_rows('E017')[1]['core']
        # point b: the tone variant, the base's own arguments plus --tone (clamped to 3)
        assert L.tone_variant('E017', '1,-5') == 'ton-l1c-3' and seen[-1] == ('E017', 'ton-l1c-3')
        assert D.load('E017')['variants']['ton-l1c-3']['args'] == ['--keep', '0', '--scale', '0.55', '--tone', '1,-3']
    finally:
        F.OUT, F.catalogue = keep
        D.film_variant = keep_film


def test_ai_look():
    """Claude's look (fxai): the taxonomy is enforced, proposals land as 'proposed', a user's
    decision survives a new pass (kept beside it as `next`), families pick their head, the
    console's line and the share list read them."""
    import fxai as A
    import fxdecide as D
    _sandbox()
    one = lambda i, fam, head, conf=0.8, shape='burst': dict(id=i, shape=shape, motion='expand', element='fire', scale='target',
                                                         summary='Une boule de feu éclate.', family=dict(id=fam, head=head, confidence=conf))
    try:
        A.apply([dict(one('E900', 'fire-blast', 'E900'), shape='sphere')])
        assert False, 'hors taxonomie accepté'
    except ValueError:
        pass
    assert A.apply([one('E900', 'fire-blast', 'E901'), one('E901', 'fire-blast', 'E901'), one('E902', 'glow', 'E902', 0.4)]) == 3
    f = A.families()
    assert f['fire-blast']['head'] == 'E901' and f['fire-blast']['members'] == ['E901', 'E900'], f
    assert f['fire-blast']['confidence'] == 0.8 and f['glow']['members'] == ['E902']
    assert D.load('E900')['ai']['state'] == 'proposed' and D.load('E900')['ai']['by'] == 'claude'
    A.decide('E902', 'overridden', family='fire-blast', summary='Une lueur.')
    assert A.view(D.load('E902'))['family']['id'] == 'fire-blast' and A.view(D.load('E902'))['summary'] == 'Une lueur.'
    assert A.families()['fire-blast']['members'] == ['E901', 'E900', 'E902']
    A.apply([one('E902', 'other', 'E902')])                 # a new pass keeps the user's word
    assert D.load('E902')['ai']['state'] == 'overridden' and D.load('E902')['ai']['next']['family']['id'] == 'other'
    line = A.console_line('E900')
    assert line.startswith('p|Une boule de feu éclate.|explosion, s\'ouvre, feu · famille fire-blast (3, chef E901, 80 %)'), line
    assert A.console_line('E903') == ''


def test_family_verdicts():
    """Verdicts by family (fxfamily): nothing is proposed before the user judges the head;
    then every member inherits it as Claude's proposal with its confidence, except the
    members the user judged and the families without a look; a second pass changes nothing."""
    import fxai as A
    import fxdecide as D
    import fxfamily as M
    _sandbox()
    one = lambda i, fam, head, conf: dict(id=i, shape='burst', motion='expand', element='fire', scale='target',
                                          summary='Une boule de feu.', family=dict(id=fam, head=head, confidence=conf))
    A.apply([one('E910', 'fire', 'E910', .9), one('E911', 'fire', 'E910', .9), one('E912', 'fire', 'E910', .9),
             one('E913', 'fire', 'E910', .9), one('E920', 'nothing-visible', 'E920', .3), one('E921', 'nothing-visible', 'E920', .3)])
    shapes = {('E911', 'E910'): .95, ('E912', 'E910'): .7, ('E913', 'E910'): .4}
    assert M.propose(M.plan(shapes=shapes), log=lambda *a: None) == []
    D.decide('E913', 'drop')
    D.decide('E910', 'keep')
    D.decide('E920', 'drop')
    rows = M.plan(shapes=shapes)
    made = M.propose(rows, log=lambda *a: None)
    assert made == [('E911', 'share', 'E910', 'high'), ('E912', 'share', 'E910', 'medium')], made
    v = D.load('E911')['verdict']
    assert (v['state'], v['by'], v['confidence']) == ('proposed', 'claude', 'high'), v
    assert D.load('E913')['verdict']['value'] == 'drop' and D.load('E921')['verdict'] is None
    assert M.propose(M.plan(shapes=shapes), log=lambda *a: None) == []
    t = M.tally(rows)
    assert (t['heads'], t['inheriting'], t['excepted']) == (1, 2, 3), t
    assert M.inherited(dict(value='share', share_with='E002'), 'E910') == ('share', 'E002')
    assert M.inherited(dict(value='drop'), 'E910') == ('drop', None)


def test_colour_blind_likeness():
    """fxshape: the same art recoloured (bright green, dim pink) scores 1, another shape
    does not; the colour-weighted features had them apart."""
    import tempfile
    import numpy as np
    from PIL import Image
    import fxshape as S
    old = F.OUT
    F.OUT = Path(tempfile.mkdtemp(prefix='fxshape-'))
    try:
        def film(key, colour, shape):
            d = F.OUT / key / 'decoded'
            d.mkdir(parents=True)
            for t in range(10):
                a = np.zeros((40, 40, 3), np.uint8)
                if shape == 'grow':
                    a[20 - t:20 + t + 1, 20 - t:20 + t + 1] = colour
                else:
                    a[2:6, 4 * t:4 * t + 4] = colour
                Image.fromarray(a).save(d / ('f%03d.png' % t))
        film('E930', (40, 255, 40), 'grow')
        film('E931', (110, 20, 90), 'grow')
        film('E932', (40, 255, 40), 'slide')
        same, parts = S.score(S.seq('E930'), S.seq('E931'))
        assert same >= 0.99 and parts['shape'] >= 0.99, (same, parts)
        assert S.score(S.seq('E930'), S.seq('E932'))[0] < 0.6
        keys, tot = S.matrix(['E930', 'E931', 'E932', 'E933'])
        assert keys == ['E930', 'E931', 'E932'] and abs(tot[0, 1] - same) < 1e-3, (keys, tot)
        import fxdecide as D
        _sandbox()
        pairs = [dict(a='E930', b='E931', score=.99), dict(a='E931', b='E934', score=.96), dict(a='E940', b='E941', score=.98)]
        gs = S.groups(pairs, planned={'E931'})
        assert gs[0]['rep'] == 'E931' and [m['id'] for m in gs[0]['members']] == ['E930', 'E934'], gs
        assert gs[1]['rep'] == 'E940' and gs[1]['far'] == [], gs
        D.decide('E934', 'keep')
        made = S.propose(gs, planned={'E931'}, log=lambda *a: None)
        assert made == [('E930', 'E931', .99)], made           # E934: the user's word; E940: no bank
        v = D.load('E930')['verdict']
        assert (v['value'], v['share_with'], v['state'], v['confidence']) == ('share', 'E931', 'proposed', 'high'), v
    finally:
        F.OUT = old


if __name__ == '__main__':
    for name, fn in list(globals().items()):
        if name.startswith('test_'):
            fn()
    print('test_fxstudio: ok')
