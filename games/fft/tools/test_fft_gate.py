#!/usr/bin/env python3
"""The merge queue's rules, offline (<2 s): the diff classes (gate_classify.py) on real
merges' file lists, and the keeper (tools/bin/fft-gate) on a scratch repository with a
bare origin -- batch, bisection to the culprit, the green prefix pushed, the rest queued, a
conflict sent back, main moving by light files (no rerun) or by shipping ones (rerun).
The gate itself is a stub: green unless the tree holds a file named BAD."""
import importlib.machinery
import importlib.util
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import gate_classify as gc  # noqa: E402

REPO = HERE.parents[2]


class Classify(unittest.TestCase):
    def lane(self, *files):
        return gc.classify(list(files))['lane']

    def test_light(self):
        self.assertEqual(self.lane('games/fft/studio/EFFECT_STUDIO.md', 'games/fft/studio/web/effects.html',
                                   'games/fft/studio/fxserver.py', 'tools/ti3ds/src/studio_efx.inc',
                                   'games/fft/studio/test_fxstudio.py', 'games/fft/campaign/check_banks.py'), 'light')

    def test_fast(self):
        # 785d7426, Thieves Fort shipped (its test_chapter_packages.c aside)
        c = gc.classify(['games/fft/campaign/packages/chapter-01.json', 'games/fft/campaign/packages/shipped.json',
                         'games/fft/campaign/shipped.mk', 'games/fft/manifest/golden.json',
                         'games/fft/manifest/maps/091.json', 'games/fft/manifest/maps/progress.json'])
        self.assertEqual((c['lane'], c['maps']), ('fast', [91]))
        self.assertEqual(self.lane('games/fft/manifest/sprites/ramza.json', 'games/fft/manifest/scenes/001.json',
                                   'games/fft/manifest/effects/E034.json', 'games/fft/studio/SCENE_STUDIO.md'), 'fast')

    def test_story_scene(self):
        # the hut's scene (65516963), its Makefile line aside: a scene is content, the engine is not
        hut = ['games/fft/manifest/scenes/stages/025.json', 'games/fft/manifest/scene_poses.json',
               'games/fft/tools/scenes.py', 'games/fft/tools/common_portraits.py', 'games/fft/tools/story_triggers.py',
               'games/fft/campaign/packages/chapter-01.json', 'games/fft/campaign/check_handoff.c',
               'games/fft/campaign/baseline_history.jsonl', 'tools/ti3ds/test/check_audio.py']
        c = gc.classify(hut)
        self.assertEqual((c['lane'], 'story' in c['kinds'], c['full']), ('fast', True, []))
        self.assertEqual(gc.records_only(hut[:1]), hut[:1])          # never a snapshot without a card
        self.assertEqual(self.lane(*hut, 'games/fft/campaign/scene.c'), 'full')

    def test_full(self):
        for f in ('games/fft/fft.c', 'games/fft/campaign/Makefile', 'games/fft/tools/extract.py',
                  'runtime/core/rt.h', 'lib/unpack68k.s', 'tools/ti3ds/src/emu.c', 'games/fft/surface.inc',
                  'games/fft/campaign/census/chapter-01.json', '.claude/skills/ti-port-ps1/scripts/psxrun.py'):
            self.assertEqual(self.lane('games/fft/README.md', f), 'full', f)
        self.assertEqual(self.lane(), 'light')
        # the Studios' code feeds the rips: rebuilt and checked by the fast lane (was Studio-only)
        self.assertEqual(self.lane('games/fft/studio/look.py', 'tools/bin/fft-effects'), 'fast')

    def test_records(self):
        # a records snapshot holds the live Studio records only (the standing OK, 2026-12-22)
        self.assertEqual(gc.records_only(['games/fft/manifest/maps/103.json', 'games/fft/manifest/maps/progress.json',
                                          'games/fft/manifest/scenes/01a.json', 'games/fft/manifest/sprites/ramza.json',
                                          'games/fft/manifest/effects/E034.json', 'games/fft/manifest/ledger.jsonl',
                                          'games/fft/manifest/batches/b001.json',
                                          'games/fft/manifest/batches/events.jsonl']), [])
        for f in ('games/fft/manifest/batches/x.json', 'games/fft/manifest/golden.json', 'games/fft/campaign/shipped.mk', 'games/fft/studio/look.py',
                  'games/fft/manifest/maps/022/x.json', 'games/fft/campaign/packages/chapter-01.json', 'README.md'):
            self.assertEqual(gc.records_only([f]), [f], f)
        self.assertEqual(self.lane('games/fft/manifest/ledger.jsonl'), 'fast')

    def test_main_moved(self):
        # the orchestrator's hand rule (2026-12-21), never narrower
        self.assertTrue(gc.main_moved_ok(['games/fft/studio/look.py', 'games/fft/studio/web/x.html',
                                          'tools/bin/fft-studio', 'tools/bin/fft-effects', 'README.md',
                                          '.claude/skills/fft-studio/SKILL.md']))
        for f in ('games/fft/fft.c', 'games/fft/manifest/maps/091.json', 'games/fft/campaign/Makefile'):
            self.assertFalse(gc.main_moved_ok(['a.md', f]), f)


class Trials(unittest.TestCase):
    def test_every(self):
        sys.argv, argv = ['ship_gate'], sys.argv
        try:
            import ship_gate as sg
        finally:
            sys.argv = argv
        for f in ('games/fft/studio/trial.py', 'games/fft/tools/ti3ds_fft.py', 'games/fft/tools/ti3ds_ram.py',
                  'games/fft/tools/ti3ds_check.py'):
            self.assertTrue(sg.trial_every('auto', ['games/fft/README.md', f]), f)
        self.assertFalse(sg.trial_every('auto', ['games/fft/manifest/maps/091.json', 'games/fft/studio/look.py']))
        self.assertTrue(sg.trial_every('all', []))


class Golden(unittest.TestCase):
    def test_owed_after_a_red_run(self):
        sys.argv, argv = ['ship_gate'], sys.argv
        try:
            import ship_gate as sg
        finally:
            sys.argv = argv
        want = {'files': {'a': {'sha256': 'old'}, 'b': {'sha256': 'b'}, 'c': {'sha256': 'c'}}}
        names, out = list('abc'), sg.OUT
        sg.OUT = Path(tempfile.mkdtemp(prefix='ship-gate-test-'))
        try:
            now = {'a': 'new', 'b': 'b', 'c': 'leftover'}
            self.assertEqual(sg.owed(names, dict(now, a='old'), now, want), {'a'})      # the red run builds it
            self.assertEqual(sg.owed(names, now, now, want), {'a'}, 'the next run, nothing rebuilt')
            want['files']['a']['sha256'] = 'new'                                        # recorded
            self.assertEqual(sg.owed(names, now, now, want), set())
            want['files']['a']['sha256'] = 'old'
            self.assertEqual(sg.owed(names, now, now, want), set(), 'forgotten once it matched')
        finally:
            subprocess.run(['rm', '-rf', str(sg.OUT)])
            sg.OUT = out


def load_gate():
    path = REPO / 'tools/bin/fft-gate'
    loader = importlib.machinery.SourceFileLoader('fft_gate', str(path))
    spec = importlib.util.spec_from_loader('fft_gate', loader)
    mod = importlib.util.module_from_spec(spec)
    loader.exec_module(mod)
    return mod


STABLE_PATHS = list(load_gate().STABLE_FILES.values())   # fft-gate and the gate tools


def sh(cwd, *cmd):
    return subprocess.run(cmd, cwd=cwd, check=True, capture_output=True, text=True).stdout.strip()


class Keeper(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix='fft-gate-test-'))
        self.origin = self.tmp / 'origin.git'
        self.work = self.tmp / 'work'
        sh(self.tmp, 'git', 'init', '--quiet', '--bare', '-b', 'main', str(self.origin))
        sh(self.tmp, 'git', 'clone', '--quiet', str(self.origin), str(self.work))
        for k, v in (('user.email', 'test@example.com'), ('user.name', 'test')):
            sh(self.work, 'git', 'config', k, v)
        (self.work / 'README.md').write_text('x\n')
        self.tools('main v1')
        sh(self.work, 'git', 'add', '.')
        sh(self.work, 'git', 'commit', '--quiet', '-m', 'init')
        sh(self.work, 'git', 'push', '--quiet', 'origin', 'HEAD:main')
        g = self.g = load_gate()
        g.HOME = self.tmp / 'home'
        g.TREE, g.QUEUE, g.STATUS, g.LOGS = self.work, g.HOME / 'queue', g.HOME / 'status', g.HOME / 'log'
        g.HERE, g.STABLE = self.work, g.HOME / 'bin'
        g.link_local = lambda tree: None
        self.gates = []

        def stub(base, entries, tag):
            green = not (self.work / 'BAD').exists()
            self.gates.append((tag, [e['branch'] for e in entries], green))
            return {'green': green, 'red': [] if green else ['stub'], 'log': 'log', 'wall': 0, 'lane': 'light',
                    'passed': sh(self.work, 'git', 'rev-parse', 'HEAD')}
        g.gate = stub
        g.print = lambda *a, **k: None
        g.status.__globals__['print'] = lambda *a, **k: None

    def tearDown(self):
        subprocess.run(['rm', '-rf', str(self.tmp)])

    def tools(self, text, cwd=None):
        """The scratch repository's fft-gate and gate tools, all holding TEXT."""
        for path in STABLE_PATHS:
            f = (cwd or self.work) / path
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_text(text + '\n')

    def stable(self):
        return {n: (self.g.STABLE / n).read_text().strip() for n in self.g.STABLE_FILES}

    def branch(self, name, path, text='y\n'):
        sh(self.work, 'git', 'switch', '--quiet', '-c', name, 'origin/main')
        (self.work / path).parent.mkdir(parents=True, exist_ok=True)
        (self.work / path).write_text(text)
        sh(self.work, 'git', 'add', path)
        sh(self.work, 'git', 'commit', '--quiet', '-m', name)
        sh(self.work, 'git', 'push', '--quiet', 'origin', name)
        sha = sh(self.work, 'git', 'rev-parse', 'HEAD')
        sh(self.work, 'git', 'switch', '--quiet', '--detach', 'origin/main')
        e = {'branch': name, 'sha': sha, 'card': 'c', 'full': False, 'at': '%s' % len(self.g.queued())}
        self.g.write(self.g.QUEUE / (name + '.json'), e)
        return e

    def state(self, name):
        return self.g.read(self.g.STATUS / (name + '.json'))['state']

    def main_files(self):
        sh(self.work, 'git', 'fetch', '--quiet', 'origin')
        return sh(self.work, 'git', 'ls-tree', '--name-only', '-r', 'origin/main').split()

    def test_bisect(self):
        for n, p in (('b1', 'a.md'), ('b2', 'BAD'), ('b3', 'c.md'), ('b4', 'd.md')):
            self.branch(n, p)
        self.g.batch(self.g.queued(), dry=False)
        self.assertEqual([self.state(b) for b in ('b1', 'b2', 'b3', 'b4')], ['merged', 'red', 'queued', 'queued'])
        self.assertEqual([t for t, _, _ in self.gates], ['batch4', 'bisect2-of-4', 'bisect1-of-4'])
        self.assertIn('a.md', self.main_files())
        self.assertNotIn('BAD', self.main_files())
        self.g.batch(self.g.queued(), dry=False)                 # the rest, next batch
        self.assertEqual([self.state(b) for b in ('b3', 'b4')], ['merged', 'merged'])
        self.assertTrue({'c.md', 'd.md'} <= set(self.main_files()))
        self.assertEqual(self.g.queued(), [])

    def test_conflict(self):
        self.branch('b1', 'x.md', 'one\n')
        self.branch('b2', 'x.md', 'two\n')
        self.g.batch(self.g.queued(), dry=False)
        self.assertEqual((self.state('b1'), self.state('b2')), ('merged', 'conflict'))

    def moved_main(self, path):
        """A batch gated green while someone else pushes PATH to main."""
        e = self.branch('b1', 'a.md')
        base = sh(self.work, 'git', 'rev-parse', 'origin/main')
        other = self.tmp / 'other'
        sh(self.tmp, 'git', 'clone', '--quiet', str(self.origin), str(other))
        (other / path).parent.mkdir(parents=True, exist_ok=True)
        (other / path).write_text('z\n')
        sh(other, 'git', '-c', 'user.email=o@example.com', '-c', 'user.name=o', 'add', path)
        sh(other, 'git', '-c', 'user.email=o@example.com', '-c', 'user.name=o', 'commit', '--quiet', '-m', 'o')
        sh(other, 'git', 'push', '--quiet', 'origin', 'HEAD:main')
        self.g.build(base, [e])
        return self.g.land(base, [e], {'green': True, 'log': 'l', 'wall': 0, 'lane': 'light'}, dry=False)

    def test_main_moved_light(self):
        self.g.doc_index_ok = lambda: True
        self.assertTrue(self.moved_main('games/fft/studio/web/index.html'))
        self.assertEqual(self.state('b1'), 'merged')
        self.assertTrue({'a.md', 'games/fft/studio/web/index.html'} <= set(self.main_files()))

    def test_main_moved_studio_code(self):
        self.g.doc_index_ok = lambda: True
        self.assertTrue(self.moved_main('games/fft/studio/look.py'))

    def test_stable_ignores_old_submit(self):
        # a branch cut before a gate fix: its checkout carries an older fft-gate, and submit runs
        # from that checkout; the stable copy keeps main's tools
        self.g.install_stable()
        sh(self.work, 'git', 'switch', '--quiet', '-c', 'old', 'origin/main')
        self.tools('old branch')
        sh(self.work, 'git', 'commit', '--quiet', '-am', 'old tools')
        sh(self.work, 'git', 'push', '--quiet', 'origin', 'old')
        g, started = self.g, []
        g.card_ok, g.ensure_tree, g.keeper_running = (lambda c: None), (lambda: None), (lambda: False)
        run = g.subprocess.run
        g.subprocess = type('S', (), {'run': staticmethod(
            lambda cmd, **k: started.append(cmd) if cmd[0] == 'systemd-run' else run(cmd, **k))})
        try:
            g.submit(type('A', (), {'branch': 'old', 'card': 'c', 'full': False})())
        finally:
            g.subprocess = subprocess
        self.assertEqual(len(started), 1)                       # the keeper was started...
        self.assertEqual(started[0][-2], str(g.STABLE / 'fft-gate'))
        self.assertEqual(set(self.stable().values()), {'main v1'})  # ...on main's tools

    def test_stable_follows_main_after_push(self):
        self.g.install_stable()
        e = self.branch('b1', 'a.md')
        sh(self.work, 'git', 'switch', '--quiet', 'b1')
        self.tools('main v2')
        sh(self.work, 'git', 'commit', '--quiet', '-am', 'gate fix')
        sh(self.work, 'git', 'push', '--quiet', 'origin', 'b1')
        e['sha'] = sh(self.work, 'git', 'rev-parse', 'HEAD')
        sh(self.work, 'git', 'switch', '--quiet', '--detach', 'origin/main')
        self.g.write(self.g.QUEUE / 'b1.json', e)
        self.g.batch(self.g.queued(), dry=False)
        self.assertEqual(self.state('b1'), 'merged')
        self.assertEqual(set(self.stable().values()), {'main v2'})

    def test_records_snapshot(self):
        # `fft-gate submit --records`: no card, Studio records only, gated apart, red if golden moves
        g = self.g
        g.ensure_tree, g.keeper_running = (lambda: None), (lambda: True)
        rec = self.branch('rec', 'games/fft/manifest/scenes/01a.json', '{}\n')
        bad = self.branch('bad', 'games/fft/manifest/golden.json', '{}\n')
        for e in (rec, bad):
            g.dequeue(e['branch'])
            try:
                g.submit(type('A', (), {'branch': e['branch'], 'card': None, 'records': True, 'full': False})())
            except SystemExit as x:
                self.assertEqual((e['branch'], x.code), ('bad', 1))
        self.assertEqual((self.state('rec'), self.state('bad')), ('queued', 'refused'))
        card = dict(self.branch('card', 'a.md'), at='~')         # queued after the snapshot
        g.write(g.QUEUE / 'card.json', card)
        self.assertEqual([e['branch'] for e in g.next_batch(g.queued())], ['card'])   # code first
        self.assertEqual([e['branch'] for e in g.next_batch([card] + g.queued()[:1])], ['card'])
        self.assertEqual([e['branch'] for e in g.next_batch(g.queued()[:1])], ['rec'])  # then records
        # a mixed queue, records at its head: a batch of code alone, then one of records alone
        q = [{'branch': 'records/a', 'records': True}, {'branch': 'c1'}, {'branch': 'records/b', 'records': True},
             {'branch': 'c2'}]
        first = g.next_batch(q)
        self.assertEqual([e['branch'] for e in first], ['c1', 'c2'])
        self.assertEqual([e['branch'] for e in g.next_batch([e for e in q if e not in first])],
                         ['records/a', 'records/b'])
        self.assertEqual(g.next_batch([]), [])
        q = g.queued()
        self.assertIsNotNone(g.snapshot_moved([q[0]], {'golden': {'moved': ['games/fft/campaign/data/ffs3.bin']}}))
        self.assertIsNone(g.snapshot_moved([q[0]], {'golden': {'moved': []}}))
        self.assertIsNone(g.snapshot_moved([card], {'golden': {'moved': ['x']}}))   # a card branch re-records

    def test_snapshot(self):
        # `fft-gate snapshot`: the server tree's records onto main, never anything else
        g = self.g
        server = self.tmp / 'server'
        man = server / 'games/fft/manifest'
        for rel, text in (('scenes/01a.json', '{"decisions": {"staging": {"value": "normal"}}}'),
                          ('scenes/033.json', '{"decisions": {"staging": {"value": "face"}}}'),
                          ('scenes/bad.json', '{'), ('maps/103.json', '{}'), ('maps/022/x.json', '{}'),
                          ('effects/E034.json', '{}'), ('ledger.jsonl', '{"a": 1}\n{"a": 2}\n'),
                          ('batches/b001.json', '{}'), ('batches/events.jsonl', '{"a": 1}\n{"a": 2}\n')):
            (man / rel).parent.mkdir(parents=True, exist_ok=True)
            (man / rel).write_text(text)
            os.utime(man / rel, (0, 0))
        files, refused, busy = g.snapshot_files(server)
        self.assertEqual(sorted(files), ['games/fft/manifest/batches/b001.json',
                                         'games/fft/manifest/batches/events.jsonl',
                                         'games/fft/manifest/effects/E034.json', 'games/fft/manifest/ledger.jsonl',
                                         'games/fft/manifest/maps/103.json', 'games/fft/manifest/scenes/01a.json'])
        self.assertEqual(sorted(refused), ['games/fft/manifest/scenes/033.json', 'games/fft/manifest/scenes/bad.json'])
        self.assertEqual(busy, [])
        (man / 'maps/103.json').write_text('{"x": 1}')              # being written
        self.assertEqual(g.snapshot_files(server)[2], ['games/fft/manifest/maps/103.json'])
        # the ledger is a union: main's lines stay, the server's new ones follow
        self.assertEqual(g.ledger_union(b'{"m": 1}\n{"a": 1}\n', b'{"a": 1}\n{"a": 2}\n'),
                         b'{"m": 1}\n{"a": 1}\n{"a": 2}\n')
        self.assertEqual(g.ledger_union(b'{"a": 1}\n', b'{"a": 1}\n'), b'{"a": 1}\n')
        self.assertEqual([g.group_of('games/fft/manifest/' + p) for p in (
            'maps/103.json', 'maps/progress.json', 'scenes/01a.json', 'sprites/ramza.json', 'effects/E0.json',
            'ledger.jsonl', 'batches/b001.json')],
            ['maps', 'maps', 'scenes', 'sprites', 'effects', 'ledger', 'batches'])

    def test_snapshot_cancelled(self):
        # a snapshot cancelled from the queue is a verdict: the same records are not resubmitted
        g = self.g
        prev = {'branch': 'records/x-maps', 'digest': 'd1'}
        for state, same, skip in (('cancelled', 'd1', True), ('red', 'd1', True), ('refused', 'd1', True),
                                  ('cancelled', 'd2', False), ('merged', 'd1', False), ('queued', 'd1', False)):
            self.assertEqual(bool(g.snapshot_skip({'state': state, 'reason': 'x'}, prev, same)), skip, (state, same))
        self.assertIsNone(g.snapshot_skip({}, {}, 'd1'))

    def test_snapshot_hold(self):
        # `snapshot --hold G --until C`: G waits until C is in main, then the hold drops by itself
        g = self.g
        g.SNAP = self.tmp / 'snap'
        c = sh(self.work, 'git', 'rev-parse', 'origin/main')
        g.MAIN = self.work
        g.snapshot(type('A', (), {'hold': 'maps', 'until': c})())
        g.snapshot(type('A', (), {'hold': 'sprites', 'until': c})())
        self.assertEqual(g.read(g.SNAP / 'hold.json'), {'maps': c, 'sprites': c})
        self.assertEqual(g.snapshot_holds(lambda x: False), {'maps': c, 'sprites': c})
        self.assertEqual(g.snapshot_holds(lambda x: x == c), {})          # merged: released
        self.assertEqual(g.read(g.SNAP / 'hold.json'), {})
        g.snapshot(type('A', (), {'hold': 'all', 'until': c})())
        self.assertEqual(sorted(g.read(g.SNAP / 'hold.json')), sorted(n for n, _ in g.GROUPS))
        for bad in (dict(hold='nope', until=c), dict(hold='maps', until=None)):
            with self.assertRaises(SystemExit):
                g.snapshot(type('A', (), bad)())

    def test_server_tree_update(self):
        # the server's tree to main: its live records (untracked, modified) survive, live wins
        g = self.g
        sh(self.work, 'git', 'switch', '--quiet', '-c', 'r', 'origin/main')
        man = self.work / 'games/fft/manifest'
        (man / 'scenes/stages').mkdir(parents=True)
        for f in ('01c', '01d', '01e'):                           # the server's checkout has them
            (man / f'scenes/stages/{f}.json').write_text('{"old": 1}')
        sh(self.work, 'git', 'add', 'games')
        sh(self.work, 'git', 'commit', '--quiet', '-m', 'stages')
        for f in ('01c', '01d'):
            (man / f'scenes/stages/{f}.json').write_text('{"main": 1}')
        (man / 'scenes/stages/01e.json').unlink()
        (man / 'scenes/001.json').write_text('{"main": 1}')
        (man / 'ledger.jsonl').write_text('{"m": 1}\n')
        (man / 'batches').mkdir()
        (man / 'batches/b001.json').write_text('{"main": 1}')
        (man / 'maps').mkdir()
        (man / 'maps/catalog.json').write_text('{"main": 1}')
        sh(self.work, 'git', 'add', 'games')
        sh(self.work, 'git', 'commit', '--quiet', '-m', 'records')
        sh(self.work, 'git', 'push', '--quiet', 'origin', 'HEAD:main')
        server = self.tmp / 'server'
        sh(self.work, 'git', 'worktree', 'add', '--quiet', '--detach', str(server), 'HEAD~1')
        sm = server / 'games/fft/manifest'
        (sm / 'scenes/stages/01d.json').write_text('{"live": 5}')
        (sm / 'scenes/001.json').write_text('{"live": 1}')        # untracked there, tracked on main
        (sm / 'scenes/01a.json').write_text('{"live": 2}')
        (sm / 'ledger.jsonl').write_text('{"s": 1}\n')
        (sm / 'batches').mkdir()
        (sm / 'batches/b001.json').write_text('{"live": 3}')
        (sm / 'maps').mkdir()
        (sm / 'maps/catalog.json').write_text('{"old": 1}')
        (sm / 'maps/022.json').write_text('{"live": 4}')
        g.SERVER_TREE, g.SNAP = server, g.HOME / 'snapshot'
        for root, text in ((g.TREE, 'new'), (server, 'old')):
            (root / 'games/fft/campaign/data').mkdir(parents=True, exist_ok=True)
            for f in ('ffx.bin', 'ffx.89y'):
                (root / 'games/fft/campaign/data' / f).write_text(text)
            (root / 'games/fft/campaign/x/build-packages').mkdir(parents=True, exist_ok=True)
            for f in ('units.h', 'art.inc', 'campaign/x/build-packages/fft-core.89g', 'campaign/x/other.txt', 'mine.c'):
                (root / 'games/fft' / f).write_text(text)
        (g.TREE / 'games/fft/.gitignore').write_text('*.bin\n*.89y\nunits.h\nart.inc\nx/\n')
        g.server_tree_update(type('A', (), {'port': 1})())
        self.assertEqual(sh(server, 'git', 'rev-parse', 'HEAD'), sh(self.work, 'git', 'rev-parse', 'origin/main'))
        self.assertEqual((sm / 'scenes/001.json').read_text(), '{"live": 1}')
        self.assertEqual((sm / 'scenes/01a.json').read_text(), '{"live": 2}')
        self.assertEqual((sm / 'scenes/stages/01c.json').read_text(), '{"main": 1}')  # untouched there: main's
        self.assertEqual((sm / 'scenes/stages/01d.json').read_text(), '{"live": 5}')
        self.assertFalse((sm / 'scenes/stages/01e.json').exists())                    # untouched, gone from main
        self.assertEqual((sm / 'ledger.jsonl').read_text(), '{"m": 1}\n{"s": 1}\n')
        self.assertEqual((sm / 'batches/b001.json').read_text(), '{"live": 3}')
        self.assertEqual((sm / 'maps/022.json').read_text(), '{"live": 4}')
        self.assertEqual((sm / 'maps/catalog.json').read_text(), '{"main": 1}')      # built, no record
        for f in ('ffx.bin', 'ffx.89y'):                                              # the previews read the banks
            self.assertEqual((server / 'games/fft/campaign/data' / f).read_text(), 'new', f)
        for f in ('units.h', 'art.inc', 'campaign/x/build-packages/fft-core.89g'):    # generated: the films need them
            self.assertEqual((server / 'games/fft' / f).read_text(), 'new', f)
        for f in ('campaign/x/other.txt', 'mine.c'):                                  # not generated data
            self.assertEqual((server / 'games/fft' / f).read_text(), 'old', f)

    def test_main_moved_shipping(self):
        self.assertFalse(self.moved_main('games/fft/fft.c'))     # the gate must run again
        self.assertNotIn('a.md', self.main_files())


if __name__ == '__main__':
    unittest.main()
