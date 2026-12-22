#!/usr/bin/env python3
"""Batch approval (studio/batch.py) on copies of the records, in sandboxes (make studio-test,
a few seconds): the block and the doubts split by confidence, the sample drawn again from the
seed alone, the user's gesture only, no block before the whole sample is approved, a rejected
sample item closing the block, a proposal changed since the batch skipped, every verdict
through the Studio's own functions (records approved, undo, ledger lines with the batch id),
the sprite and effect sides, and the committed records, batches and ledger untouched.

usage: test_batch.py        (make -C games/fft studio-test)
"""
import hashlib
import json
import os
import sys
import tempfile
from pathlib import Path

SB = Path(tempfile.mkdtemp(prefix='batch-'))
os.environ['FFT_STUDIO_SANDBOX'] = str(SB)
os.environ['FFT_SPRITE_SANDBOX'] = str(SB)
os.environ['FFT_EFFECT_SANDBOX'] = str(SB)
sys.path.insert(0, str(Path(__file__).resolve().parent))
import testkit         # noqa: E402
testkit.seed(SB, 'maps', 'ledger')                # the pinned records, never the live ones
import batch            # noqa: E402
import ledger as lg     # noqa: E402
import mapstudio as ms  # noqa: E402

FFT = Path(__file__).resolve().parents[1]
REAL = [FFT / 'manifest/ledger.jsonl'] + sorted((FFT / 'manifest/maps').glob('*.json')) \
    + sorted((FFT / 'manifest/sprites').glob('*.json'))


def digest():
    return {str(p): hashlib.sha1(p.read_bytes()).hexdigest() for p in REAL if p.exists()}


def maps_proposed(n=12):
    """Claude's look proposals on up to n maps of the sandbox (locked looks left alone)."""
    out = []
    for p in sorted(ms.RECORDS.glob('[0-9][0-9][0-9].json')):
        m = int(p.stem)
        try:
            ms.decide(m, 'look', dict(crisp=.5, matter=.25), author='claude')
        except ValueError:
            continue
        out.append(m)
        if len(out) == n:
            break
    return out


def ledger_lines():
    p = lg.where()
    return [json.loads(x) for x in p.read_text().splitlines()] if p.exists() else []


def test_draw():
    assert batch.draw(5, 7) == batch.draw(5, 7) and len(batch.draw(5, 7)) == 3, 'at least three'
    assert len(batch.draw(80, 1)) == 8, 'a tenth of a large block'
    assert len(batch.draw(2, 1)) == 2, 'never more than the block'
    assert batch.draw(40, 1) != batch.draw(40, 2)
    assert batch.from_ledger(dict(studio='maps', subject='16', key='look', why='Claude')) is None, \
        'only the ledger\'s own proposals take its confidence'
    assert batch.from_ledger(dict(studio='sprites', subject='x', key='look', why=lg.NOTE)) is None


def test_block():
    maps = maps_proposed()
    assert len(maps) >= 6, maps
    es = batch.collect('maps', confidence=lambda e: 'high' if int(e['subject']) != maps[-1] else 'low')
    assert len(es) == len(maps) and all(e['item'].startswith('map:') and e['ps1'] and '&look=' in e['ti'] for e in es)
    rec = batch.create(es, 'looks de test', seed=1234)
    assert rec['id'] == 'b001' and rec['state'] == 'sampling'
    assert sum(e['part'] == 'doubt' for e in rec['items']) == 1
    assert batch.replay(batch.load(rec['id'])) == rec['sample'] and len(rec['sample']) == 3
    assert batch.create(es, 'même graine', seed=1234)['sample'] == rec['sample'], 'the seed alone draws it'
    bid = rec['id']
    rest = [i for i, e in enumerate(rec['items']) if e['part'] == 'block' and i not in rec['sample']]
    doubt = next(i for i, e in enumerate(rec['items']) if e['part'] == 'doubt')
    for bad in (lambda: batch.judge(bid, rec['sample'][0], 'approve', author='claude'),
                lambda: batch.approve_block(bid, author='claude')):
        try:
            bad()
            raise AssertionError('Claude cannot judge a batch')
        except PermissionError:
            pass
    for bad in (lambda: batch.approve_block(bid), lambda: batch.judge(bid, rest[0], 'approve')):
        try:
            bad()
            raise AssertionError('no block, no block item, before the sample')
        except ValueError:
            pass
    out = rest.pop(0)
    rec = batch.judge(bid, out, 'reject', words='exception')      # the user's exception, before the block
    assert rec['state'] == 'sampling' and rec['verdicts'][str(out)]['value'] == 'reject'
    assert ms.record(int(rec['items'][out]['subject']))['decisions']['look']['state'] != 'proposed'
    assert ledger_lines()[-1]['act'] == 'reject' and ledger_lines()[-1]['batch'] == bid
    n0 = len(ledger_lines())
    for k, i in enumerate(rec['sample']):
        rec = batch.judge(bid, i, 'approve', words='ok' if k == 0 else None)
        assert rec['state'] == ('open' if k == 2 else 'sampling'), rec['state']
    m_stale = int(rec['items'][rest[-1]]['subject'])               # changed by Claude after the batch
    ms.decide(m_stale, 'look', dict(crisp=1.0), author='claude')
    rec = batch.approve_block(bid, words='bloc ok')
    assert rec['block']['skipped'] == [rest[-1]] and len(rec['block']['applied']) == len(rest) - 1
    assert rec['block']['excepted'] == [out] and out not in rec['block']['applied'], 'the block went without it'
    assert rec['verdicts'][str(rest[-1])]['value'] == 'skipped'
    assert rec['state'] == 'doubts', 'the block went, a doubt is left'
    for i in rec['sample'] + rec['block']['applied']:
        d = ms.record(int(rec['items'][i]['subject']))['decisions']['look']
        assert d['state'] == 'approved', d
    assert ms.record(m_stale)['decisions']['look']['state'] == 'proposed', 'a changed proposal is never approved'
    m_doubt = int(rec['items'][doubt]['subject'])
    assert ms.record(m_doubt)['decisions']['look']['state'] == 'proposed', 'a doubt waits for its own verdict'
    new = ledger_lines()[n0:]
    assert len(new) == len(rec['sample']) + len(rec['block']['applied'])
    assert all(x['batch'] == bid and x['act'] == 'approve' and x['studio'] == 'maps' for x in new), new[:2]
    rec = batch.judge(bid, doubt, 'reject')
    assert ms.record(m_doubt)['decisions']['look']['state'] != 'proposed'
    assert ledger_lines()[-1]['act'] == 'reject' and ledger_lines()[-1]['batch'] == bid
    assert rec['state'] == 'closed'


def test_rejected_sample():
    maps_proposed()
    es = batch.collect('maps', confidence=lambda e: 'high')
    rec = batch.create(es, 'refus', seed=99)
    bid = rec['id']
    rec = batch.judge(bid, rec['sample'][0], 'reject')
    assert rec['state'] == 'review'
    try:
        batch.approve_block(bid)
        raise AssertionError('a rejected sample item closes the block')
    except ValueError:
        pass
    rest = [i for i, e in enumerate(rec['items']) if e['part'] == 'block' and i not in rec['sample']]
    rec = batch.judge(bid, rest[0], 'approve')                  # one by one now
    assert rec['verdicts'][str(rest[0])]['value'] == 'approve'
    v = batch.view(bid)
    assert v['replay_ok'] and all('now' in e for e in v['items'])


def test_links_and_views():
    href = lambda **e: batch.studio_href(dict(e, item=batch.SIDE[e['studio']].item(dict(e))))   # noqa: E731
    assert href(studio='maps', subject='16', key='look') == '/maps/?map=16&tab=look'
    assert href(studio='maps', subject='16', key='fx_rain') == '/maps/?map=16&tab=fx'
    assert href(studio='maps', subject='16', key='orientations') == '/maps/?map=16&tab=dec'
    assert href(studio='scenes', subject='037', key='trim') == '/scenes/?scene=037&tab=map'
    assert href(studio='sprites', subject='ramza', key='pose:32') == '/sprites/?char=ramza&pose=32'
    assert href(studio='sprites', subject='ramza', key='anim:3') == '/sprites/?char=ramza&anim=3'
    assert href(studio='sprites', subject='ramza', key='look') == '/sprites/?char=ramza'
    assert href(studio='effects', subject='E025', key='verdict') == '/effects/?fx=E025'
    v = batch.views(dict(studio='maps', subject='16', key='look', value=dict(crisp=.5)))
    assert [x['rot'] for x in v] == [0, 1, 2, 3] and all('&look=' in x['ti'] and x['kept'] for x in v)
    v = batch.views(dict(studio='maps', subject='16', key='orientations', value=[0, 2]))
    assert [x['kept'] for x in v] == [True, False, True, False] and '&look=' not in v[0]['ti']
    assert len(batch.views(dict(studio='effects', subject='E025', key='verdict', ps1='a', ti='b'))) == 1
    # the name a person reads beside the id (the user, 2026-12-22: « 083 c'est Zirekile Falls »)
    name = lambda studio, subject: batch.name(dict(studio=studio, subject=subject))   # noqa: E731
    assert name('maps', '83') == name('maps', 83) == 'Zirekile Falls'
    assert name('scenes', '001') == 'Chapel of Orbonne Monastery' and name('sprites', 'ramza') == 'Ramza'
    assert name('effects', 'E025') == 'Ice 2' and name('maps', '999') == ''


def test_corrected_in_studio():
    """A proposal the user corrects in its Studio (the batch page's « Studio ↗ ») is out of
    date: the page shows it, it can no longer be judged, and the block goes without it."""
    maps_proposed()
    es = batch.collect('maps', confidence=lambda e: 'high')
    rec = batch.create(es, 'corrigée', seed=5)
    bid = rec['id']
    rest = [i for i, e in enumerate(rec['items']) if e['part'] == 'block' and i not in rec['sample']]
    fixed = rest[0]
    m = int(rec['items'][fixed]['subject'])
    v = batch.view(bid)
    assert v['items'][fixed]['now'] == '' and v['items'][fixed]['href'] == '/maps/?map=%d&tab=look' % m
    ms.decide(m, 'look', dict(crisp=.25), author='user')                    # corrected in the map Studio
    v = batch.view(bid)
    assert v['items'][fixed]['now'].startswith('plus proposée'), v['items'][fixed]['now']
    for i in rec['sample']:
        batch.judge(bid, i, 'approve')
    rec = batch.approve_block(bid)
    assert fixed in rec['block']['skipped'] and fixed not in rec['block']['applied']
    d = ms.record(m)['decisions']['look']
    assert d['author'] == 'user' and d['value'].get('crisp') == .25, 'the correction stays'


def test_sprites_and_effects():
    import spritestudio as ss
    import fxdecide
    key = ss.persons()[0]['key']
    pids = ['9', '10', '11']
    for p in pids:
        ss.decide(key, p, 'dropped', by='claude', note='test')
    ss.set_look(key, dict(contrast=1), by='claude')
    es = batch.collect('sprites', subject=key)                  # no confidence: all doubts
    assert {e['key'] for e in es} == {'pose:%s' % p for p in pids} | {'look'}, [e['key'] for e in es]
    assert all(e['part'] == 'doubt' for e in batch.create(es, 'x', seed=1)['items'])
    rec = batch.create(es, 'sprites', seed=5)
    ix = {e['key']: i for i, e in enumerate(rec['items'])}
    assert rec['state'] == 'review' and not rec['sample'], 'no block: one by one'
    batch.judge(rec['id'], ix['pose:9'], 'approve')
    batch.judge(rec['id'], ix['pose:10'], 'reject')
    batch.judge(rec['id'], ix['look'], 'reject')
    r = ss.record(key)
    assert r['poses']['9']['verdict']['value'] == 'dropped' and r['poses']['9']['verdict']['state'] == 'approved'
    assert r['poses']['10']['verdict']['value'] == 'kept' and r['poses']['10']['verdict']['by'] == 'user', \
        'rejecting a kept/dropped proposal is the other verdict'
    assert r['poses']['11']['verdict']['state'] == 'proposed'
    assert 'look' not in r and 'look_claude' not in r, 'a turned-down look proposal goes'
    last = ledger_lines()[-3:]
    assert [x['studio'] for x in last] == ['sprites'] * 3 and all(x['batch'] == rec['id'] for x in last)
    for eid in ('E900', 'E901'):                                 # the effects: one approved, one turned down
        fxdecide.decide(eid, 'keep', by='claude',
                        note='famille F3 : hérite du verdict de E025 (forme 0.12)' if eid == 'E901' else None)
    es = batch.collect('effects')
    assert [e['item'] for e in es] == ['fx:E900', 'fx:E901'], es
    assert 'family' not in es[0] and (es[1]['family'], es[1]['rep']) == ('F3', 'E025'), 'fxfamily\'s note read'

    rec = batch.create(es, 'effets', seed=3)
    batch.judge(rec['id'], 0, 'approve')
    batch.judge(rec['id'], 1, 'reject')
    assert fxdecide.load('E900')['verdict']['state'] == 'approved' and fxdecide.load('E901')['verdict'] is None
    assert batch.load(rec['id'])['state'] == 'closed'


def main():
    before = digest()
    real_batches = sorted((FFT / 'manifest/batches').glob('*')) if (FFT / 'manifest/batches').exists() else []
    test_draw()
    test_block()
    test_rejected_sample()
    test_links_and_views()
    test_corrected_in_studio()
    test_sprites_and_effects()
    assert digest() == before, 'the committed records and ledger are never written'
    assert (sorted((FFT / 'manifest/batches').glob('*')) if (FFT / 'manifest/batches').exists() else []) == real_batches
    assert batch.records_dir() == SB / 'batches' and lg.where() == SB / 'ledger.jsonl'
    print('batch-test: block and doubts, the seed replayed, the user\'s gesture only, the sample first, '
          'a rejected sample closing the block, an exception out of the block, changed proposals skipped, Studio '
          'functions and ledger, sprites, effects and their families, Studio links and details, a proposal '
          'corrected in its Studio out of date')


if __name__ == '__main__':
    main()
