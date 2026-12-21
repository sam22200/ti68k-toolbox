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

    def test_full(self):
        for f in ('games/fft/fft.c', 'games/fft/campaign/Makefile', 'games/fft/tools/extract.py',
                  'runtime/core/rt.h', 'lib/unpack68k.s', 'tools/ti3ds/src/emu.c', 'games/fft/surface.inc',
                  'games/fft/campaign/census/chapter-01.json', '.claude/skills/ti-port-ps1/scripts/psxrun.py'):
            self.assertEqual(self.lane('games/fft/README.md', f), 'full', f)
        self.assertEqual(self.lane(), 'light')
        # the Studios' code feeds the rips: rebuilt and checked by the fast lane (was Studio-only)
        self.assertEqual(self.lane('games/fft/studio/look.py', 'tools/bin/fft-effects'), 'fast')

    def test_main_moved(self):
        # the orchestrator's hand rule (2026-12-21), never narrower
        self.assertTrue(gc.main_moved_ok(['games/fft/studio/look.py', 'games/fft/studio/web/x.html',
                                          'tools/bin/fft-studio', 'tools/bin/fft-effects', 'README.md',
                                          '.claude/skills/fft-studio/SKILL.md']))
        for f in ('games/fft/fft.c', 'games/fft/manifest/maps/091.json', 'games/fft/campaign/Makefile'):
            self.assertFalse(gc.main_moved_ok(['a.md', f]), f)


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

    def test_main_moved_shipping(self):
        self.assertFalse(self.moved_main('games/fft/fft.c'))     # the gate must run again
        self.assertNotIn('a.md', self.main_files())


if __name__ == '__main__':
    unittest.main()
