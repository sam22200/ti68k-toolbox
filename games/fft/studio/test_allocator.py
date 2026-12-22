#!/usr/bin/env python3
"""Pack I's budget allocator (studio/allocator.py, P1-M4) on synthetic poses in sandboxes
(make studio-test, a few seconds, no pose measured): the ranking by value per byte, Claude's
line at a quarter kept, the user's line approved and in the decision ledger, Claude never
moving it back, mirrors and repeats pooled per person, the user's verdicts above the line,
the proposed verdicts (high far from the line, low near it, never over the user's) graded the
same by the batch, the hub's /budget/ page, and the committed records and ledger untouched.

usage: test_allocator.py        (make -C games/fft studio-test)
"""
import hashlib
import json
import os
import sys
import tempfile
from pathlib import Path

SB = Path(tempfile.mkdtemp(prefix='alloc-'))
os.environ['FFT_STUDIO_SANDBOX'] = str(SB)
os.environ['FFT_SPRITE_SANDBOX'] = str(SB)
sys.path.insert(0, str(Path(__file__).resolve().parent))
import allocator as al  # noqa: E402
import batch            # noqa: E402
import ledger as lg     # noqa: E402

FFT = Path(__file__).resolve().parents[1]
REAL = [FFT / 'manifest/ledger.jsonl', FFT / 'manifest/allocator/pack1.json'] \
    + sorted((FFT / 'manifest/sprites').glob('*.json'))


def digest():
    return {str(p): hashlib.sha1(p.read_bytes()).hexdigest() for p in REAL if p.exists()}


def rows():
    """40 poses of two persons; pose 3 of each is pose 2 mirrored (free once 2 is kept)."""
    out = []
    for person, group in (('ramza', 'M'), ('delita', 'B')):
        for k in range(20):
            out.append(dict(person=person, name=person.title(), group=group, pose='E9:%d' % k, bytes=100 + 10 * k,
                            scenes=1 + k % 3, appear=20 - k, where=['001'],
                            rec='r%s%d' % (person, k), mir='r%s%d' % (person, 2 if k == 3 else 99 + k)))
    for r in out:
        if r['pose'] == 'E9:2':
            r['mir'] = 'r%s3' % r['person']
    return out


def main():
    before = digest()
    assert al.RECORD == SB / 'allocator/pack1.json' and lg.where() == SB / 'ledger.jsonl'
    rs = rows()
    ranked = al.rank(rs)
    per = [al.value(r) / r['bytes'] for r in ranked]
    assert per == sorted(per, reverse=True) and ranked[0]['person'] == 'ramza', 'main cast and cheap poses first'
    p = al.plan(rs=rs)
    assert p['n'] == 40 and p['line']['value'] == 10 and p['line']['state'] == 'proposed', p['line']
    assert p['kept_n'] == 10 and p['bytes_all'] < sum(r['bytes'] for r in rs), 'mirrors pooled'
    assert p['freed'] == p['bytes_all'] - p['bytes_kept'] and p['free_after'] == al.FREE_PACK1 + p['freed']
    # Claude proposes, the user moves: approved, one ledger line; Claude cannot move it back
    al.set_line(12, 'claude', note='essai')
    assert al.line()['state'] == 'proposed' and not lg.lines()
    al.set_line(16, 'user', note='un peu plus')
    ln = al.line()
    assert ln['value'] == 16 and ln['state'] == 'approved' and ln['previous']['value'] == 12
    got = [x for x in lg.lines() if x['studio'] == 'budget']
    assert len(got) == 1 and got[0]['chosen'] == dict(value=16) and got[0]['key'] == 'pose_line'
    try:
        al.set_line(10, 'claude')
        raise AssertionError('Claude moved the user\'s line')
    except ValueError:
        pass
    # the user's verdicts above the line: a cut pose kept, a kept pose dropped
    import spritestudio as ss
    low = al.plan(rs=rs)['rows'][-1]
    top = al.plan(rs=rs)['rows'][0]
    ss.decide(low['person'], low['pose'], 'kept', by='user')
    ss.decide(top['person'], top['pose'], 'dropped', by='user')
    p = al.plan(rs=rs)
    byid = {(r['person'], r['pose']): r for r in p['rows']}
    assert byid[(low['person'], low['pose'])]['kept'] and not byid[(top['person'], top['pose'])]['kept']
    assert p['user_n'] == 2 and p['kept_n'] == 16
    # the line as Claude's proposed verdicts, graded by the batch
    out = al.propose_verdicts(rs=rs)
    assert len(out) == 38 and sum(d['verdict'] == 'kept' for d in out) == 15
    near = [d for d in out if d['confidence'] == 'low']
    assert near and all(abs(byid[(d['person'], d['pose'])]['rank'] - 17) <= p['band'] for d in near)
    assert ss.record(top['person'])['poses'][top['pose']]['verdict']['state'] == 'approved', 'the user\'s verdict stands'
    assert al.propose_verdicts(rs=rs) == [], 'the same proposals are not written twice'
    real = al.rows
    al.rows = lambda chapter=1, fresh=False: rs
    try:
        es = batch.collect('sprites', confidence=batch.from_ledger)
        conf = {(e['subject'], e['key'][5:]): e['confidence'] for e in es if e['key'].startswith('pose:')}
        assert all(conf[(d['person'], d['pose'])] == d['confidence'] for d in out), 'the batch grades as the allocator'
    finally:
        al.rows = real
    # the hub serves the page
    import threading
    import urllib.request
    from http.server import ThreadingHTTPServer
    import hub
    srv = ThreadingHTTPServer(('127.0.0.1', 0), hub.Hub)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    page = urllib.request.urlopen('http://127.0.0.1:%d/budget/' % srv.server_port).read().decode()
    assert 'Budget du pack I' in page and 'api/line' in page
    srv.shutdown()
    assert digest() == before, 'the committed records and ledger are never written'
    print('allocator-test: value per byte, Claude\'s quarter, the user\'s line (ledger, never moved back), pooled '
          'mirrors, the user\'s verdicts first, proposed verdicts graded alike by the batch, /budget/')


if __name__ == '__main__':
    main()
