"""The Studios' one 3DS link (S5, sync3ds.py, tds.push_index / pull_outbox) on a console
held in a dict: only what changed is written, the index last and kept whole; the outbox
applied oldest first, a bad request kept; one Studio failing leaves the others going; a
console away is waited for and every index read again when it is back."""
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sync3ds  # noqa: E402
import tds      # noqa: E402


class Console:
    def __init__(self):
        self.fs, self.puts, self.gets, self.up = {}, [], 0, True

    def __call__(self, host, token, method, path, body=None, timeout=60):
        if not self.up:
            raise tds.Unreachable('3DS %s unreachable (test)' % host)
        k = path[4:]
        if method == 'GET' and k.endswith('/out'):
            names = sorted(n.rsplit('/', 1)[1] for n in self.fs if n.startswith(k + '/'))
            return 200, json.dumps(dict(entries=[dict(name=n) for n in names])).encode()
        if method == 'GET':
            self.gets += 1
            return (200, self.fs[k]) if k in self.fs else (404, b'')
        if method == 'PUT':
            self.fs[k] = body; self.puts.append(k)
            return 200, b'{}'
        if method == 'DELETE':
            return (200, b'') if self.fs.pop(k, None) is not None else (404, b'')
        return 404, b''


def main():
    con = Console()
    real = tds.req
    tds.req = con
    try:
        tds.INDEX.clear()
        sent, n = tds.push_index('studio/spr', {'a.txt': b'1', 'b.txt': b'2'}, 'h', '')
        assert sent == ['a.txt', 'b.txt'] and n == 2 and con.puts[-1] == 'studio/spr/index.txt'
        con.puts.clear()
        assert tds.push_index('studio/spr', {'a.txt': b'1'}, 'h', '') == ([], 0) and not con.puts, 'nothing changed'
        tds.push_index('studio/spr', {'a.txt': b'3'}, 'h', '')
        idx = con.fs['studio/spr/index.txt'].decode()
        assert con.puts == ['studio/spr/a.txt', 'studio/spr/index.txt'] and 'b.txt' in idx, 'the index keeps b'
        # a second process (a fresh cache) reads the console's index and sends nothing
        tds.INDEX.clear()
        con.puts.clear()
        assert tds.push_index('studio/spr', {'a.txt': b'3', 'b.txt': b'2'}, 'h', '') == ([], 0)
        # studio/fx: the index names the effect, the file is ID.fxa
        tds.push_index('studio/fx', {'E025': b'x'}, 'h', '', path=lambda k: k + '.fxa')
        assert 'studio/fx/E025.fxa' in con.fs and con.fs['studio/fx/index.txt'].startswith(b'E025\t')

        con.fs['studio/scn/out/2.json'] = b'{"n": 2}'
        con.fs['studio/scn/out/1.json'] = b'{"n": 1}'
        con.fs['studio/scn/out/3.json'] = b'{"bad": 1}'
        done, errors = tds.pull_outbox('studio/scn', lambda o: 'n%d' % o['n'], 'h', '')
        assert done == ['n1', 'n2'] and len(errors) == 1 and 'KeyError' in errors[0]
        assert [k for k in con.fs if '/out/' in k] == ['studio/scn/out/3.json'], 'the bad one stays'

        # the console's one outbox (S5b): each Studio takes its own, an older app's
        # requests (no "studio") are the maps'
        con.fs['studio/out/056-1-0.json'] = b'{"type": "note", "map": 56}'
        con.fs['studio/out/spr-2-0.json'] = b'{"studio": "sprites", "n": 5}'
        con.fs['studio/out/scn-003-3-0.json'] = b'{"studio": "scenes", "n": 6}'
        done, errors = tds.pull_outbox('studio', lambda o: 'n%d' % o['n'], 'h', '', studio='sprites')
        assert done == ['n5'] and not errors and 'studio/out/spr-2-0.json' not in con.fs
        done, errors = tds.pull_outbox('studio', lambda o: o['type'], 'h', '', studio='maps')
        assert done == ['note'] and sorted(k for k in con.fs if k.startswith('studio/out/')) == ['studio/out/scn-003-3-0.json']

        # one turn: a Studio that fails is said once, the others go on
        calls, logs = [], []

        def ok(host, log):
            calls.append('ok')
            return 'pushed'

        def bad(host, log):
            calls.append('bad')
            raise ValueError('boom')
        rounds, sync3ds.ROUNDS = sync3ds.ROUNDS, dict(a=bad, b=ok)
        try:
            said = {}
            sync3ds.turn('h', log=logs.append, said=said)
            sync3ds.turn('h', log=logs.append, said=said)
            assert calls == ['bad', 'ok', 'bad', 'ok'], calls
            assert sum('boom' in t for t in logs) == 1 and sum('pushed' in t for t in logs) == 2, logs
            sync3ds.turn('h', only=('b',), log=logs.append)
            assert calls[-1] == 'ok' and calls.count('bad') == 2
            # the console away: the turn stops, the loop forgets every index
            con.up = False
            sync3ds.ROUNDS = dict(maps=lambda host, log: tds.req(host, '', 'GET', '/fs/studio/map.txt'))
            try:
                sync3ds.turn('h')
                raise AssertionError('an unreachable console must stop the turn')
            except tds.Unreachable:
                pass
            sync3ds._forget('h')
            assert not [k for k in tds.INDEX if k[0] == 'h']
        finally:
            sync3ds.ROUNDS = rounds
    finally:
        tds.req = real
    print('sync3ds: one pusher, one outbox (a Studio each), one loop, a console away: OK')


if __name__ == '__main__':
    main()
