#!/usr/bin/env python3
"""Learning everywhere (P1-M2, studio/ledger.py) on sandbox copies (make studio-test, ~20 s,
the local disc): the persons' approved looks backfilled once, a prediction made without a
person finding its own contrast, the predicted looks proposed (never over an approved one)
and graded by the batch, the scenes' crops proposed only where a default stands, the auto
score's weights adopted only when they predict held-out choices better (synthetic terms: no
map is drawn), look.scores unchanged without a weights file, and the committed records and
ledger untouched.

usage: test_learn.py        (make -C games/fft studio-test)
"""
import hashlib
import json
import os
import sys
import tempfile
from pathlib import Path

SB = Path(tempfile.mkdtemp(prefix='learn-'))
os.environ['FFT_STUDIO_SANDBOX'] = str(SB)
os.environ['FFT_SPRITE_SANDBOX'] = str(SB)
import shutil                                      # noqa: E402
for _d in ('sprites', 'scenes'):                    # the approved looks, the chapel's crop
    shutil.copytree(Path(__file__).resolve().parents[1] / 'manifest' / _d, SB / _d)
sys.path.insert(0, str(Path(__file__).resolve().parent))
import batch            # noqa: E402
import ledger as lg     # noqa: E402

FFT = Path(__file__).resolve().parents[1]
REAL = [FFT / 'manifest/ledger.jsonl', FFT / 'manifest/score_weights.json'] \
    + sorted((FFT / 'manifest/sprites').glob('*.json')) + sorted((FFT / 'manifest/scenes').glob('*.json'))


def digest():
    return {str(p): hashlib.sha1(p.read_bytes()).hexdigest() for p in REAL if p.exists()}


def sprites():
    import spritestudio as ss
    led = SB / 'ledger.jsonl'
    assert lg.where() == led
    if led.exists():                                # the live ledger may be backfilled already
        keep = [x for x in led.read_text().splitlines() if json.loads(x).get('studio') != 'sprites']
        led.write_text(''.join(x + '\n' for x in keep))
    approved = [f.stem for f in sorted(ss.RECORDS.glob('*.json'))
                if (json.loads(f.read_text()).get('look') or {}).get('state') == 'approved'
                and json.loads(f.read_text())['look'].get('by') == 'user']
    added = lg.backfill_sprites()
    assert len(added) >= 30 and added == approved and lg.backfill_sprites() == [], 'once only'
    fin = lg.finals('sprites', 'look')
    assert set(added) <= set(fin) and all(fin[k]['weight'] == 1 for k in added)
    t = lg.sprite_taste()
    cs = sorted(ss.look_norm(fin[k]['value'])['contrast'] for k in fin)
    assert t['contrast']['value'] == cs[(len(cs) - 1) // 2], (t['contrast'], cs)   # the (lower) median
    c = lg.sprite_check()
    assert c['contrast'][0] >= .6 * c['contrast'][1], c           # held out, the contrast is found again
    out = lg.propose_sprites('claude')
    assert out and all(d['key'] not in fin for d in out), 'an approved look is never proposed over'
    d = out[0]
    rec = ss.record(d['key'])
    assert rec['look']['state'] == 'proposed' and rec['look']['note'].startswith(lg.NOTE)
    assert lg.propose_sprites('claude', keys=[d['key']]) == [], 'the same proposal is not written twice'
    es = batch.collect('sprites', d['key'], confidence=batch.from_ledger)
    look = next(e for e in es if e['key'] == 'look')
    assert look['confidence'] == d['confidence'], (look, d)
    return out


def scenes():
    import scenestudio as sc
    for f in sorted(sc.RECORDS.glob('*.json')):     # the live records move: only the chapel's crop chosen
        if f.stem != '001':
            rec, first = sc.record(f.stem), sc.seed(f.stem)
            rec['decisions'].update({k: first['decisions'][k] for k in ('view', 'trim', 'frame')})
            sc.save(rec)
    assert list(lg._scene_crops()) == ['001']
    p = lg.predict_scene('037')
    assert p['trim'] == dict(view=p['view'], walls=2, hmax=9), p     # the chapel's trim, the only one chosen
    assert set(p['confidence'].values()) == {'low'}
    assert lg.propose_scenes(['001']) == [], "the chapel's shipped crop is never proposed over"
    out = lg.propose_scenes(['037'])
    assert [d['key'] for d in out] == ['view', 'trim', 'frame']
    ds = sc.record('037')['decisions']
    assert all(ds[k]['state'] == 'proposed' and ds[k]['author'] == 'claude' for k in ('view', 'trim', 'frame'))
    assert lg.propose_scenes(['037']) == [], 'proposed already'
    es = batch.collect('scenes', '037', confidence=batch.from_ledger)
    assert {e['key']: e['confidence'] for e in es if e['key'] in ('view', 'trim', 'frame')} == \
        dict(view='low', trim='low', frame='low')


def weights():
    import look
    terms = {}                          # synthetic: the user always keeps the look with fewer edges
    pairs = []
    for m in range(1, 7):
        for j in range(3):
            a = dict(balance=.9, edges=.5 + .05 * j, materials=.6, relief=.6, units=.3, specks=.01, step=.1)
            b = dict(a, edges=a['edges'] + .3, balance=.92)
            pairs.append(dict(map=m, win=dict(contrast=.5 + j / 10), lose=dict(contrast=.9 + j / 10), at='', act='set'))
            terms['%d %g' % (m, .5 + j / 10)], terms['%d %g' % (m, .9 + j / 10)] = a, b
    real = lg.score_pairs, lg._terms, lg.predict_look
    lg.score_pairs = lambda path=None: pairs
    lg._terms = lambda m, p, cache: terms['%d %g' % (m, p['contrast'])]
    lg.predict_look = lambda m, path=None: dict(knobs={})
    try:
        r = lg.recalibrate(cache_file=SB / 'terms.json')
        assert r['pairs'] == 18 and r['now'] == 0, r                # the starting weights reward the edges
        assert r['held_out'] == 18 and r['better'] and not r['adopted'] and r['weights']['edges'] < 1.5, r
        assert not lg.weights_path().exists()
        r = lg.recalibrate(adopt=True, cache_file=SB / 'terms.json')
        assert r['adopted'] and lg.weights_path() == SB / 'score_weights.json'
        assert lg.score_weights()['edges'] == r['weights']['edges']
        # the user now keeps the look with more edges: held out, the fitted weights are no better
        pairs[:] = [dict(p, win=p['lose'], lose=p['win']) for p in pairs]
        lg.weights_path().unlink()
        r = lg.recalibrate(adopt=True, cache_file=SB / 'terms.json')
        assert r['now'] == 18 and not r['better'] and not r['adopted'] and not lg.weights_path().exists()
    finally:
        lg.score_pairs, lg._terms, lg.predict_look = real
    assert lg.score_weights() == look.SCORE_W0
    t = dict(balance=.9, edges=.4, materials=.6, relief=.5, units=.3, specks=.01, step=.5)
    old = 2 * t['balance'] + 1.5 * min(t['edges'] / .35, 1) + t['materials'] + t['relief'] + .6 * t['units'] \
        - 6 * t['specks'] - abs(t['step'] - .55)
    tt = look.score_terms(t)
    new = 0.0
    for k in look.SCORE_TERMS:
        new += look.SCORE_W0[k] * tt[k]
    assert new == old, (new, old)       # without a weights file, the same score to the last bit


def main():
    before = digest()
    lg.LEDGER = None
    weights()
    out = sprites()
    scenes()
    assert digest() == before, 'the committed records and ledger are never written'
    print('learn-test: sprite looks backfilled once, held out, proposed and graded (%d), scene crops proposed '
          'over defaults only, auto-score weights adopted only when better held out, the score unchanged '
          'without them' % len(out))


if __name__ == '__main__':
    main()
