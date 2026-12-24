#!/usr/bin/env python3
"""The Studios' record core (core.py, STUDIO_CORE.md S4): the clock, the atomic save, the
event line and the stamp. In a temporary folder, no Studio loaded.

usage: test_core.py        (make -C games/fft studio-test)
"""
import datetime
import json
import sys
import tempfile
import threading
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import core  # noqa: E402
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / '.claude/skills/ti-port-ps1/scripts'))
import psxiso  # noqa: E402


def disc_threads():
    """The disc reader under a server's threads (2026-12-23: seek + read on one shared file mixed
    the sectors of requests made at once; Ramza's shapes stayed wrong in the page until a restart)."""
    with tempfile.TemporaryDirectory() as d:
        p = Path(d) / 'd.bin'
        p.write_bytes(b''.join(bytes([n % 251]) * 2048 for n in range(400)) + b'x')     # 2048-byte sectors
        disc, bad = psxiso.Disc(str(p)), []

        def reads(k):
            for _ in range(20):
                b = disc.read(k * 40, 40 * 2048)
                bad.extend(j for j in range(40) if b[2048 * j] != (k * 40 + j) % 251)
        threads = [threading.Thread(target=reads, args=(k,)) for k in range(8)]
        for t in threads:
            t.start()
        for t in threads:
            t.join()
        assert not bad, '%d sectors mixed' % len(bad)


def main():
    disc_threads()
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
    roots = [('decisions', True), ('look', False)]
    rec = dict(decisions=dict(view=dict(value=1)), look=None)
    b = core.parts(rec, roots)
    rec['decisions']['view'] = dict(value=2)
    rec['decisions']['trim'] = dict(value=[0, 9])
    rec['look'] = dict(value='C2')
    assert core.push_change(rec, b, roots, 'view') and not core.push_change(rec, core.parts(rec, roots), roots)
    assert len(rec['undo'][0]['changes']) == 3
    core.step(rec, 'undo')
    assert rec['decisions'] == dict(view=dict(value=1)) and 'look' not in rec and len(rec['redo']) == 1
    core.step(rec, 'redo')
    assert rec['decisions']['trim'] == dict(value=[0, 9]) and rec['look'] == dict(value='C2')
    assert core.step(rec, 'redo') is None
    print('core: clock, atomic save, events, stamp, requests to Claude, note states, undo: OK')


if __name__ == '__main__':
    main()
