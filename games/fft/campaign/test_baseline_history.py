#!/usr/bin/env python3
"""baseline_history.py on a scratch log: a re-record beyond the anchor's tolerance is refused,
an accepted one becomes the anchor, a run is logged once per packages, and the committed log
starts from 7af9610's anchor for each check."""
import contextlib
import io
import tempfile
from pathlib import Path

import baseline_history as H

COMMITTED = H.read()
for check in ('fluidity', 'real', 'ram'):
    a = H.anchor(check, COMMITTED)
    assert a and a['numbers'], check
    assert any(e['kind'] == 'anchor' and e['commit'] == '7af9610' for e in COMMITTED if e['check'] == check), check

H.HISTORY = Path(tempfile.mkdtemp()) / 'history.jsonl'
TOL = dict(fps=0.95, dropped=(1.10, 10))
pace = lambda fps, dropped: dict(fps=fps, dropped=dropped, heap_min_block=900)
H._append(dict(kind='anchor', check='real', when='2026-12-14 00:00', commit='anchor0', numbers=H.numbers('real', pace(22.93, 290))))


def quiet(f, *a):
    with contextlib.redirect_stdout(io.StringIO()):
        return f(*a)


assert quiet(H.record, 'real', pace(22.0, 300), pace(22.93, 290), 'k1', TOL)          # -4 %: within
assert not quiet(H.record, 'real', pace(21.5, 300), pace(22.0, 300), 'k2', TOL)       # -6.2 %: refused
assert not quiet(H.record, 'real', pace(22.9, 340), None, 'k2', TOL)                  # 340 > 290*1.1+10
assert len(H.read()) == 2                                                             # refusals log nothing
assert quiet(H.record, 'real', pace(21.5, 300), None, 'k3', TOL, 'the user: rain costs it')
assert H.anchor('real')['numbers']['auto.fps'] == 21.5                               # the new anchor
assert H.read()[-1]['over'] == ['auto.fps']

quiet(H.log_check, 'real', pace(21.4, 301), 'k4', 'ok', TOL)
quiet(H.log_check, 'real', pace(21.3, 302), 'k4', 'ok', TOL)                          # same packages
assert [e['kind'] for e in H.read()].count('check') == 1

f = dict(variants=dict(combo=dict(load_player=dict(fps=22.32, dropped=15), ring_frames=7, think_frames=[60, 53])))
assert H.numbers('fluidity', f) == {'combo.player_fps': 22.32, 'combo.player_dropped': 15, 'combo.ring': 7, 'combo.think': 60}
d = {k: over for k, _, _, over in H.drift({'combo.ring': 9, 'combo.think': 66}, H.numbers('fluidity', f), dict(frames=1.10))}
assert d == {'combo.ring': True, 'combo.think': False}                               # 9 > 8, 66 = 60*1.1
print('baseline-history-test: refusal, acceptance, one run per packages, 7af9610 anchors')
