#!/usr/bin/env python3
"""Pack proposals (studio/packprep.py) on scratch records (make studio-test, under a second):
a proposal carries its confidence and a decision of the user's never does; a knob agrees with
the user's choices within TOL or when it moves their way; a map's confidence is its weakest
part's; the summary counts what it says; a proposal posted to a Studio server (--api) keeps
its confidence as far as batch approval (batch.collect).

usage: test_packprep.py        (make -C games/fft studio-test)
"""
import json
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ledger as lg      # noqa: E402
import mapstudio as ms   # noqa: E402
import packprep as pp    # noqa: E402


def taste(value, up, down, conf='medium'):
    return dict(value=value, up=up, down=down, confidence=conf, agree=.6)


def test_agrees():
    pred = dict(knobs={})
    t = dict(brightness=taste(0.0, 0, 4), contrast=taste(.75, 5, 2, 'low'), crisp=taste(.25, 6, 0),
             percentiles=taste([25.0, 55.0, 82.0], 0, 0, 'high'))
    assert pp._agrees('brightness', -1.0, t, pred), 'lower, the way the user always moved it'
    assert not pp._agrees('brightness', 1.0, t, pred), 'higher: never their way'
    assert pp._agrees('contrast', .85, t, pred) and pp._agrees('contrast', .75, t, pred)
    assert not pp._agrees('contrast', .45, t, pred), '2 moves down against 5 up'
    assert pp._agrees('percentiles', [25, 55, 82], t, pred), '25 and 25.0 alike'
    assert not pp._agrees('crisp', 0.0, t, dict(knobs=dict(crisp=dict(value=.25)))), 'default left against a prediction'
    assert pp._weakest(['high', 'medium', 'high']) == 'medium' and pp._weakest(['high']) == 'high'


def test_confidence_on_proposals(tmp):
    m = 72                          # a bare record: seeding one from the disc costs seconds
    ms.RECORDS.mkdir(parents=True, exist_ok=True)
    ms.record_path(m).write_text(json.dumps(dict(schema=ms.SCHEMA, map=m, name='scratch', decisions={},
                                                 annotations=[], units=[])))
    ms.decide(m, 'orientations', [0, 1, 2, 3], 'claude', note='x', confidence='medium')
    d = ms.record(m)['decisions']['orientations']
    assert d['state'] == 'proposed' and d['confidence'] == 'medium'
    ms.decide(m, 'orientations', [0, 1, 2, 3], 'user', confidence='high')
    assert 'confidence' not in ms.record(m)['decisions']['orientations'], "the user's decision carries none"
    s = pp.summary([dict(confidence='high', remedy=None, seconds=1), dict(confidence='low', remedy='crop', seconds=2.5)])
    assert s == dict(maps=2, confidence=dict(low=1, medium=0, high=1), remedies=1, remedy_kinds=dict(crop=1), seconds=3.5)


def test_api_confidence():
    """--api: packprep.post sends the confidence, the server's decisions route keeps it, and
    batch.collect('maps') reads it (a real server on a free port, the scratch records)."""
    import threading
    from http.server import ThreadingHTTPServer
    import batch
    import server
    m = 72
    sent = []
    real = pp._call
    pp._call = lambda url, path, body=None: sent.append((path, body))
    try:
        pp.post('http://x', m, ['orientations'])
    finally:
        pp._call = real
    assert sent == [('/api/maps/72/decisions', dict(key='orientations', value=[0, 1, 2, 3], author='claude',
                                                     note='', confidence='medium'))], sent
    srv = ThreadingHTTPServer(('127.0.0.1', 0), server.Handler)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    try:
        url = 'http://127.0.0.1:%d' % srv.server_port
        pp._call(url, '/api/maps/%d/decisions' % m, dict(key='orientations', value=[2, 3], author='claude',
                                                          note='vues 0-1 inutiles', confidence='high'))
    finally:
        srv.shutdown()
    got = [e for e in batch.collect('maps') if e.get('key') == 'orientations']
    assert len(got) == 1 and got[0]['confidence'] == 'high' and got[0]['value'] == [2, 3], got
    assert 'vues 0-1 inutiles' in json.dumps(got[0], ensure_ascii=False), got[0]


def main():
    with tempfile.TemporaryDirectory() as t:
        tmp = Path(t)
        ms.RECORDS = tmp / 'maps'
        ms.WORK = tmp / 'work'
        ms.EVENTS = ms.WORK / 'events.jsonl'
        ms.extract.RECORDS = str(ms.RECORDS)
        lg.LEDGER = tmp / 'ledger.jsonl'
        ms.water_seed = lambda m: ('none', 'scratch')     # the disc's water detection: seconds
        test_agrees()
        test_confidence_on_proposals(tmp)
        ms.decide(72, 'orientations', [0, 1, 2, 3], 'claude', note='', confidence='medium')
        test_api_confidence()
    print('packprep-test: knob agreement, weakest part, confidence on proposals only, summary, '
          'confidence through the server to batch.collect hold')


if __name__ == '__main__':
    main()
