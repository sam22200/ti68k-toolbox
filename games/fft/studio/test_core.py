#!/usr/bin/env python3
"""The Studios' record core (core.py, STUDIO_CORE.md S4): the clock, the atomic save, the
event line and the stamp. In a temporary folder, no Studio loaded.

usage: test_core.py        (make -C games/fft studio-test)
"""
import datetime
import json
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import core  # noqa: E402


def main():
    t = datetime.datetime.fromisoformat(core.now())
    assert t.utcoffset() is not None and t.microsecond == 0
    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        rec = d / 'records' / '091.json'
        core.write_json(rec, {'map': 91, 'name': 'Fort des voleurs'})
        assert json.loads(rec.read_text()) == {'map': 91, 'name': 'Fort des voleurs'}
        assert 'Fort des voleurs' in rec.read_text()            # UTF-8 kept as is
        assert [p.name for p in rec.parent.iterdir()] == ['091.json']   # no .tmp left
        log = d / 'work' / 'events.jsonl'
        assert core.stamp(log) == 0 and core.events(log) == []
        core.event(log, 'maps', 'note', map=91, id=1)
        s1 = core.stamp(log)
        core.event(log, 'scenes', 'decide', scene='001', key='view')
        assert core.stamp(log) > s1 > 0
        ev = core.events(log)
        assert [(e['studio'], e['kind']) for e in ev] == [('maps', 'note'), ('scenes', 'decide')]
        assert ev[0]['map'] == 91 and 'at' in ev[0]
        assert core.events(log, 1) == ev[1:]
    asks = []
    x, added = core.ask_add(asks, 'note', 3, 'user')
    assert added and x['id'] == 1 and x['state'] == 'pending'
    assert core.ask_add(asks, 'note', 3, 'user') == (x, False)            # the same twice is one
    assert core.ask_add(asks, 'notes', None, 'user')[0]['id'] == 2
    assert core.ask_close(asks, 'note', 3) == 1 and core.ask_close(asks, ident=2) == 1
    assert all(y['state'] == 'done' and y['done_by'] == 'claude' for y in asks)
    for i in range(40):
        core.ask_add(asks, 'note', i, 'user')
    assert len(asks) == 30
    assert core.author(dict(by='claude')) == 'claude' and core.author(dict(author='user', by='x')) == 'user'
    assert core.next_state('claude') == 'answered' and core.next_state('user') == 'open'
    assert core.next_state('user', 'done') == 'done'
    print('core: clock, atomic save, events, stamp, requests to Claude, note states: OK')


if __name__ == '__main__':
    main()
