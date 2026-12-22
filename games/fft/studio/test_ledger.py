#!/usr/bin/env python3
"""The decision ledger (studio/ledger.py, DECISION_LEDGER.md) on scratch records and a scratch
ledger (make studio-test, a few seconds): who writes a line and who does not, the 3DS repeats
dropped, live tuning folded, the weights (validated, in progress, a default kept at a ship),
retired values skipped, the look taste and its pairwise evidence, the categorical buckets, the
prediction, the proposals (PROPOSED only: never approved, a locked or user-set decision left
alone), the duel rounds, the sprite verdicts, the backfill (idempotent) and the guarantee that
a sandbox never writes the committed manifest/ledger.jsonl.

usage: test_ledger.py        (make -C games/fft studio-test)
"""
import json
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import catalog as cat    # noqa: E402
import ledger as lg      # noqa: E402
import look              # noqa: E402
import mapstudio as ms   # noqa: E402

CTX = {                                          # four grassy stone maps, one sandy one, the target
    '1': dict(surfaces={'stone': 60, 'grass': 40}, indoor=False, water='still', tags=['ville']),
    '2': dict(surfaces={'stone': 50, 'grass': 50}, indoor=False, water='still', tags=['ville']),
    '3': dict(surfaces={'stone': 70, 'grass': 30}, indoor=False, water='none', tags=[]),
    '4': dict(surfaces={'stone': 55, 'grass': 45}, indoor=False, water='still', tags=['ville']),
    '5': dict(surfaces={'sand': 90, 'rock': 10}, indoor=False, water='none', tags=['désert']),
    '9': dict(surfaces={'stone': 58, 'grass': 42}, indoor=False, water='still', tags=['ville']),
}


def look_line(m, params, at, act='set', **kw):
    return lg.write('maps', m, 'look', act, dict(value=params), at=at, context=CTX[str(m)], **kw)


def synthetic():
    """Five validated maps: crisp and matter raised everywhere, folds 2 on four of them."""
    taste = dict(crisp=1.0, matter=.5, fold=2)
    for i, m in enumerate((1, 2, 3, 4)):
        look_line(m, dict(taste, contrast=.65 + .05 * (i % 2)), '2026-12-1%dT10:00:00-06:00' % i)
        lg.write('maps', m, 'progress', 'progress', dict(value='shipped'), at='2026-12-1%dT11:00:00-06:00' % i,
                 context=CTX[str(m)])
    look_line(5, dict(style='flat', contrast=1.0), '2026-12-15T10:00:00-06:00')   # in progress: half a choice
    # a ship snapshot: water_tone 'light' set by the default (a weak yes), 'scales-light' retired
    for m, tone in ((1, 'light'), (2, 'light'), (3, 'scales-light')):
        lg.write('maps', m, 'ship', 'ship', dict(value='ok'), at='2026-12-16T10:0%d:00-06:00' % m,
                 context=dict(CTX[str(m)], decisions=dict(water_tone=dict(value=tone, author='default'))))


def test_write_and_fold(tmp):
    lg.LEDGER = tmp / 'a.jsonl'
    assert lg.write('maps', 1, 'look', 'set', dict(value={}), author='claude') is None, 'Claude: no line'
    assert lg.write('maps', 1, 'water', 'set', dict(value='still'),
                    previous=dict(value='still', state='approved', author='user')) is None, 'a 3DS repeat: no line'
    for i in range(5):                                       # five slider moves a minute apart: one choice
        look_line(1, dict(contrast=.65 + .1 * i), '2026-12-10T10:0%d:00-06:00' % i)
    look_line(1, dict(contrast=2.0), '2026-12-10T11:00:00-06:00')   # an hour later: another
    a = [x for x in lg.acts() if x['key'] == 'look']
    assert len(lg.lines()) == 6 and len(a) == 2, (len(lg.lines()), len(a))
    assert a[0]['trail'] == 5 and abs(a[0]['chosen']['value']['contrast'] - 1.05) < 1e-9
    assert a[0]['first']['value']['contrast'] == .65
    x = lg.lines()[0]
    assert x['schema'] == lg.SCHEMA and x['build'] and x['via'] == 'cli' and x['source'] == 'live'


def test_learning(tmp):
    lg.LEDGER = tmp / 'b.jsonl'
    synthetic()
    fin = lg.finals('maps', 'look')
    assert {s: f['weight'] for s, f in fin.items()} == {'1': 1, '2': 1, '3': 1, '4': 1, '5': lg.HALF}
    t = lg.look_taste()
    assert t['crisp']['value'] == 1.0 and t['crisp']['confidence'] == 'high' and t['crisp']['up'] == 4
    assert t['fold']['value'] == 2 and t['fold']['down'] == 4 and t['fold']['confidence'] == 'high'
    assert t['style']['value'] == 'c2', 'the in-progress flat map weighs half'
    tone = lg.finals('maps', 'water_tone')
    assert set(tone) == {'1', '2'} and tone['1']['weight'] == lg.WEAK, 'scales-light retired: skipped'
    k = lg.key_taste('maps', 'water_tone')
    assert k['field'] == 'water' and k['buckets']['still']['value'] == 'light'
    assert k['buckets']['still']['confidence'] == 'low', 'weak yeses alone never reach high'
    rep = lg.report()
    assert 'crisp' in rep and 'high' in rep and 'water_tone' in rep


def test_pairwise_and_duel(tmp):
    lg.LEDGER = tmp / 'c.jsonl'
    d = dict(id=7, cands=[dict(name='Texturé', params=dict(crisp=1.0)), dict(name='C2', params={})],
             rounds=[dict(a=0, b=1, rot=0, left=1), dict(a=0, b=1, rot=2, left=0)], votes=['R'])
    x = lg.duel_round(9, d, 'R')                    # the right side was candidate 0
    assert x['chosen']['name'] == 'Texturé' and x['rejected'] == [0] and x['context']['view'] == 0
    d['votes'].append('=')
    assert lg.duel_round(9, d, '=')['chosen'] is None
    assert lg.look_taste()['crisp']['higher_wins'] == 1


def test_predict_and_propose(tmp):
    lg.LEDGER = tmp / 'd.jsonl'
    synthetic()
    real_ctx = lg.map_context
    lg.map_context = lambda m: CTX.get(str(m), CTX['9'])
    try:
        p = lg.predict_look(9)
        assert p['params'].get('crisp') == 1.0 and p['params'].get('fold') == 2 and p['confidence'] != 'low'
        assert p['near'][0][1] in ('1', '2', '4') and p['near'][-1][1] != '5'
        why = lg.why_look(p)
        assert why.startswith(lg.NOTE) and 'crisp' in why and 'cartes voisines' in why
        two = [dict(name='plat', params={}), dict(name='goût', params=dict(crisp=1.0, fold=2))]
        c = lg.taste_check()
        assert c['trusted'] == (c['right'] - c['wrong'] >= max(2, -(-(c['right'] + c['wrong']) // 10)))
        real_check = lg.taste_check
        try:
            lg.taste_check = lambda path=None: dict(right=2, wrong=14, trusted=False)   # the real ledger, 2026-12-22
            assert lg.rank_looks(9, two) == two, 'cut until it beats chance'
            lg.taste_check = lambda path=None: dict(right=9, wrong=1, trusted=True)
            assert lg.rank_looks(9, two)[0]['name'] == 'goût'
        finally:
            lg.taste_check = real_check

        m = 72                                       # a real record, in the scratch records
        ms.decide(m, 'look', {}, 'claude', state='approved')          # a look nobody locked, not the user's
        done = lg.propose_map(m, 'claude')
        d = ms.record(m)['decisions']['look']
        assert [x['key'] for x in done] == ['look'] and d['state'] == 'proposed' and d['author'] == 'claude'
        assert d['note'].startswith(lg.NOTE) and look.normal(d['value'])['crisp'] == 1.0
        assert ms.record(m)['looks'][0]['name'] == lg.LOOK_NAME
        assert look.normal(ms.decision(m, 'look'))['crisp'] == 0.0, 'a proposal changes nothing until approved'
        n = len(lg.lines())
        ms.set_state(m, 'look', 'approved', 'user')                    # the user's yes: a line, proposed by the ledger
        x = lg.lines()[-1]
        assert len(lg.lines()) == n + 1 and x['act'] == 'approve' and x['proposed_by'] == 'ledger'
        ms.decide(m, 'look', {}, 'user')
        look.step(m, 'pick=0')                                         # the user picks the ledger's look
        x = lg.lines()[-1]
        assert x['act'] == 'pick' and x['proposed_by'] == 'ledger' and x['chosen']['name'] == lg.LOOK_NAME
        assert x['rejected'] == [1] and x['offered'][1]['name'] == 'C2 de base'
        ms.set_state(m, 'look', 'locked', 'user')
        assert lg.propose_map(m, 'claude') == [], 'a locked look is left alone'
        ms.set_state(m, 'look', 'approved', 'user')
        ms.decide(m, 'look', dict(contrast=1.3), 'user')
        assert lg.propose_map(m, 'claude', dry=True) == [], "the user's own look is left alone"
    finally:
        lg.map_context = real_ctx


def test_hooks(tmp):
    lg.LEDGER = None                                 # where(): beside the scratch records
    assert lg.where() == ms.RECORDS.parent / 'ledger.jsonl'
    m = 56
    ms.decide(m, 'water', 'static', 'claude')
    ms.set_state(m, 'water', 'rejected', 'user')
    x = lg.lines()[-1]
    assert x['act'] == 'reject' and x['offered'][0]['value'] == 'static' and x['rejected'] == [0]
    n = len(lg.lines())
    ms.decide(m, 'water', ms.decision(m, 'water'), 'user')
    assert len(lg.lines()) == n, 'the same value again: no line'
    ms.decide(m, 'water_tone', 'dark', 'user')
    ms.undo(m, 'user')
    x = lg.lines()[-1]
    assert x['act'] == 'undo' and x['offered'][0]['value'] == 'dark'
    ms.annotate(m, 'ti:0', None, None, 'trop sombre en haut', 'fix', 'user')
    assert lg.lines()[-1]['words'] == 'trop sombre en haut'
    cat.set_progress(m, 'approved', 'user', 'ok pour moi')
    acts = [y['act'] for y in lg.lines()[-2:]]
    assert acts == ['progress', 'validate'] and 'water' in lg.lines()[-1]['context']['decisions']
    assert lg.lines()[-1]['context']['decisions']['water']['author'] in ('default', 'user')


def test_sprite_verdict(tmp):
    lg.LEDGER = tmp / 'e.jsonl'
    x = lg.sprite_verdict('ramza', 151, 'kept', dict(value='dropped', state='proposed', by='claude',
                                                      note='indiscernable de 150', substitute=150), False, None, None)
    assert x['act'] == 'set' and x['rejected'] == [0] and x['context']['reason'] == 'cluster'
    x = lg.sprite_verdict('ramza', 2, 'kept', dict(value='kept', state='proposed', by='claude',
                                                    note='profil livré native30'), False, None, None)
    assert x['act'] == 'approve' and x['proposed_by'] == 'claude' and x['context']['reason'] == 'native30'
    assert lg.key_taste('sprites', 'verdict')['buckets']['cluster']['value'] == 'kept'


def test_backfill(tmp):
    lg.LEDGER = tmp / 'f.jsonl'
    log = tmp / 'events.jsonl'
    ev = [dict(kind='decision', map=56, key='water', value='static', state='proposed', author='claude'),
          dict(kind='decision-state', map=56, key='water', state='rejected', author='user'),
          dict(kind='decision', map=56, key='look', value=dict(crisp=1.0), state='approved', author='user'),
          dict(kind='decision', map=56, key='look', value=dict(crisp=1.0), state='approved', author='user'),
          dict(kind='duel-won', map=56, name='Texturé', points=5, author='user'),
          dict(kind='progress', map=56, state='shipped', before='ripped', author='user', note=''),
          dict(kind='annotation', map=56, id=1, author='user', text='la tour se lit mal')]
    log.write_text(''.join(json.dumps(dict(e, at='2026-12-10T10:%02d:00-06:00' % i)) + '\n' for i, e in enumerate(ev)))
    c = lg.backfill([log], records=False)
    got = [(x['key'], x['act']) for x in lg.lines()]
    assert got == [('water', 'reject'), ('look', 'duel'), ('progress', 'progress'), ('note', 'note')], got
    assert lg.lines()[0]['offered'][0]['value'] == 'static', 'the proposal the user rejected'
    assert lg.lines()[1]['chosen']['name'] == 'Texturé' and lg.lines()[1]['source'].startswith('backfill:')
    assert sum(c.values()) == 4 and lg.backfill([log], records=False) == {}, 'idempotent'


def main():
    real = lg.REAL.read_bytes() if lg.REAL.exists() else None
    with tempfile.TemporaryDirectory() as t:
        tmp = Path(t)
        ms.RECORDS = tmp / 'maps'
        ms.WORK = tmp / 'work'
        ms.EVENTS = ms.WORK / 'events.jsonl'
        ms.extract.RECORDS = str(ms.RECORDS)
        ms._census = lambda: {}
        cat.PROGRESS = tmp / 'progress.json'
        ms.context = lambda m, view, x, y: dict(palette=3, tile=(4, 5), grey=1)
        test_write_and_fold(tmp)
        test_learning(tmp)
        test_pairwise_and_duel(tmp)
        test_predict_and_propose(tmp)
        test_hooks(tmp)
        test_sprite_verdict(tmp)
        test_backfill(tmp)
    assert (lg.REAL.read_bytes() if lg.REAL.exists() else None) == real, 'the committed ledger was written'
    print('ledger-test: lines and no-ops, folding, weights, retired values, taste, duels, prediction, '
          'proposals (PROPOSED only), hooks, sprite verdicts, backfill hold')


if __name__ == '__main__':
    main()
