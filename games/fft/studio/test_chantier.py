#!/usr/bin/env python3
"""The chapter's worksite (studio/chantier.py) on sandbox copies of the records (make
studio-test, ~15 s, the local disc): Chapter I's scenes and battles all listed, each element
with a state, the combat effects frozen and never blocking, the queue sorted by what unblocks
the most, a verdict approved in the Sprite Studio taking its pose out of the queue (the cache
follows the records), the console rows (todo.txt) and the committed records untouched.

usage: test_chantier.py        (make -C games/fft studio-test)
"""
import hashlib
import os
import sys
import tempfile
from pathlib import Path

SB = Path(tempfile.mkdtemp(prefix='chantier-'))
os.environ['FFT_STUDIO_SANDBOX'] = str(SB)
os.environ['FFT_SPRITE_SANDBOX'] = str(SB)
sys.path.insert(0, str(Path(__file__).resolve().parent))
import testkit       # noqa: E402
testkit.seed(SB, 'maps', 'ledger')                # the pinned records, never the live ones
import chantier      # noqa: E402
import todo          # noqa: E402

FFT = Path(__file__).resolve().parents[1]
REAL = sorted((FFT / 'manifest/sprites').glob('*.json')) + sorted((FFT / 'manifest/scenes').glob('*.json'))


def digest():
    return {str(p): hashlib.sha1(p.read_bytes()).hexdigest() for p in REAL}


def main():
    import spritestudio as ss
    before = digest()
    c = chantier.cached(1)
    k = c['counts']
    assert k['entries'] == 27 and len(c['entries']) == 27, k               # Chapter I: 27 scenes and battles
    states = {e['state'] for en in c['entries'] for e in en['needs']}
    assert states <= set(chantier.STATE_FR), states
    for en in c['entries']:
        fx = [e for e in en['needs'] if e['kind'] == 'fx']
        assert (en['kind'] == 'battle') == bool(fx) and all(e['state'] == 'frozen' for e in fx)
        assert en['missing'] == sum(e['state'] not in ('ok', 'frozen') for e in en['needs'])
        assert en['ready'] == (en['missing'] == 0)
    assert all(r['state'] != 'frozen' for r in c['queue']), 'frozen effects never block'
    q = c['queue']
    assert [(-r['unblocks'], -r['score']) for r in q] == sorted((-r['unblocks'], -r['score']) for r in q)
    assert k['queue'] == len(q) and k['user'] + k['claude'] == sum(r['who'] in ('user', 'claude') for r in q)
    # a scene pose Claude has not proposed yet, approved by the user: out of the queue
    pose = next(r for r in q if r['kind'] == 'pose' and r['state'] == 'todo' and r.get('path'))
    _, rest = pose['id'].split(':', 1)
    person, pid = rest.split('/')
    ss.decide(person, pid, 'kept', by='user')
    c2 = chantier.cached(1)
    assert c2 is not c, 'a record changed: computed again'
    assert pose['id'] not in {r['id'] for r in c2['queue']}
    assert c2['counts']['queue'] == k['queue'] - 1
    assert chantier.cached(1) is c2, 'nothing changed: the cache answers'
    # the console's « À faire »: the worksite's head first, studio / key / label
    rows = chantier.todo_rows(1, 4)
    assert rows and all(r['studio'] in todo.DIRS and r['key'] and r['label'].startswith('Ch. 1') for r in rows), rows
    lines = todo.text(worksite=True).decode().splitlines()
    assert lines[:len(rows)] == ['%s\t%s\t%s' % (r['studio'], r['key'], r['label']) for r in rows][:len(lines)]
    assert chantier.studio_of(dict(id='map:077')) == ('maps', '077')
    assert chantier.studio_of(dict(id='char:ramza#portrait')) == ('sprites', 'ramza')
    assert chantier.studio_of(dict(id='scene:037#trim')) == ('scenes', '037')
    assert chantier.studio_of(dict(id='fx:003')) is None
    assert digest() == before, 'the committed records are never written'
    print('chantier-test: Chapter I listed, states, frozen effects, the queue order, a verdict taking a pose out, '
          'the cache, the console rows')


if __name__ == '__main__':
    main()
