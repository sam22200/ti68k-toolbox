#!/usr/bin/env python3
"""A look the user approves -> the character's drawn poses in one batch (studio/lookposes.py),
in a sandbox: Claude's own look starts nothing; the user's makes one batch of the poses the
scenes draw and nothing else; the look approved again adds none; a batch pose approved may be
drawn by a scene; a person with nothing to show gets no batch; a sheet's twin id has its owner.

usage: test_lookposes.py        (make -C games/fft studio-test, ~2 s)
"""
import os
import sys
import tempfile
from pathlib import Path

SB = Path(tempfile.mkdtemp(prefix='lookposes-'))
for k in ('STUDIO', 'SPRITE', 'EFFECT'):
    os.environ['FFT_%s_SANDBOX' % k] = str(SB)
sys.path.insert(0, str(Path(__file__).resolve().parent))
import testkit         # noqa: E402
testkit.seed(SB, 'ledger')
import batch            # noqa: E402
import lookposes as lp  # noqa: E402
import spritestudio as ss  # noqa: E402

assert str(SB) in str(ss.RECORDS) and str(SB) in str(batch.records_dir())
started = []
ss.AFTER_LOOK = lambda key: started.append(lp.approved(key))


def look(key, by):
    ss.set_look(key, ss.look_of(key), by=by)
    while started:
        started.pop().join()
    return batch.all_batches()


assert look('algus', 'claude') == []
want = lp.todo('algus')
assert want and all(p.startswith('E') for p in want)
b, = look('algus', 'user')
assert {e['key'] for e in b['items']} == {'pose:' + p for p in want}
assert set(ss.record('algus')['poses']) == set(want)               # nothing written on any other pose
assert all(q['verdict']['state'] == 'proposed' for q in ss.record('algus')['poses'].values())
assert len(look('algus', 'user')) == 1                              # approved again: nothing new
pid = next(iter(want))
assert pid not in lp.allowed(7)
ss.approve('algus', pid)
assert pid in lp.allowed(7) and pid not in lp.todo('algus')
assert len(look('larg', 'user')) == 1                               # every pose of theirs seen in a film
assert ss._owner(100) == ss._owner(61) == 'fixed_male_knight'       # KNIGHT_M.SPR under two ids
q = dict(pose='0', native30=False, verdict=None, scenes=[])
assert lp.use('algus', q) == 'useless' and lp.use('algus', dict(q, native30=True)) == 'useful'
assert lp.use('algus', dict(q, scenes=[dict(scenario='0A4')])) == 'later' and lp.use('algus', dict(q, pose=pid)) == 'useful'
print('look -> poses: %d drawn poses of Algus in one batch, asked once' % len(want))
