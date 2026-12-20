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
    print('core: clock, atomic save, events, stamp: OK')


if __name__ == '__main__':
    main()
