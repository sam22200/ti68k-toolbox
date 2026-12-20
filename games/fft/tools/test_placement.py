#!/usr/bin/env python3
"""tools/resident_report.py and tools/placement.py, offline: no compiler, no emulator."""
import io
import json
import struct
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path

import module
import placement as P
import resident_report as R


def record(size):
    """A module record of `size` archived bytes (tools/module.py compact_record's shape)."""
    return b'FMD2' + struct.pack('>3H', 0, size - 10, 2) + bytes(size - 10)


def layout(records, nbanks=4, budget=65000, names=None):
    names = names or ['MOD_%c' % (65 + k) for k in range(len(records))]
    cuts, sizes = P.best_cuts(records, nbanks)
    edges = (0,) + tuple(cuts) + (len(records),)
    return {'budget': budget, 'zone': 9000, 'block': [], 'own': [],
            'images': [{'id': k, 'name': n, 'record': r, 'size': r - 8} for k, (n, r) in enumerate(zip(names, records))],
            'banks': [{'first': a, 'end': b, 'bytes': s} for a, b, s in zip(edges, edges[1:], sizes)]}


# Two dumps of one tiny program: main calls hot and cold; cold alone calls helper; loader
# reaches mod_call; table (data) points at exported. Dump 7 names the relocations, dump 8
# holds the final offsets -- as ld-tigcc writes them.
def dump(n, body):
    return '*** DUMP %d ***\nSection\n  Code\n   Segment: native_battle.o (Code)\n%s' % (n, body)


def fn(name, off, nbytes, refs=(), static=False, n=8, data=False):
    kind = 'rodata' if data else 'text'
    toks = ' '.join('<4B: %s (rel)>' % r for r in refs) if n == 7 else ''
    head = '' if static else '   %s:\n' % name
    hexes = ' '.join(['4E 71'] * ((nbytes - 4 * (len(refs) if n == 7 else 0)) // 2))
    return (head + '   native_battle.o .%s.%s: (local)\n     0x%06X: %s %s\n'
            '   native_battle.o .%s.%s end: (local)\n' % (kind, name, off, hexes, toks, kind, name))


PROGRAM = [  # name, offset, bytes, references, static, data
    ('battle_main', 0x000, 0x40, ('hot', 'cold', 'loader', 'table'), False, False),
    ('hot', 0x040, 0x20, (), True, False),
    ('cold', 0x060, 0x100, ('helper',), True, False),
    ('helper', 0x160, 0x80, (), True, False),
    ('loader', 0x1E0, 0x60, ('mod_call',), False, False),
    ('mod_call', 0x240, 0x40, (), True, False),
    ('exported', 0x280, 0x30, (), True, False),
    ('table', 0x2B0, 0x10, ('exported',), True, True),
]


# The view buffer's rules: game_init runs before MOD_RESOURCES allocates it; launch reaches
# scen_call, which copies MOD_SCENARIO over it; small alone calls big, a larger callee.
VIEW_PROGRAM = [
    ('battle_main', 0x000, 0x40, ('game_init', 'launch', 'small'), False, False),
    ('game_init', 0x040, 0x200, ('mod_call',), False, False),
    ('launch', 0x240, 0x100, ('scen_call',), True, False),
    ('scen_call', 0x340, 0x40, (), True, False),
    ('mod_call', 0x380, 0x40, (), True, False),
    ('small', 0x3C0, 0x20, ('big',), True, False),
    ('big', 0x3E0, 0x90, (), True, False),
]


def program_text(program=PROGRAM):
    out = []
    for n in (7, 8):
        out.append(dump(n, ''.join(fn(a, o, b, r, s, n, d) for a, o, b, r, s, d in program)))
    return 'header\nProgram Variable Size:                    64640 Bytes\n' + '\n'.join(out)


class Dumps(unittest.TestCase):
    def test_symbols_sizes_and_references(self):
        syms = R.symbols(program_text())
        self.assertEqual({n: syms[n].size for n in ('battle_main', 'cold', 'helper', 'table')},
                         {'battle_main': 0x40, 'cold': 0x100, 'helper': 0x80, 'table': 0x10})
        self.assertEqual(set(syms['battle_main'].refs), {'hot', 'cold', 'loader', 'table'})
        self.assertEqual(syms['table'].kind, 'data')
        self.assertEqual(R.callers(syms)['exported'], {'table': 1})
        self.assertNotIn('table', R.functions(syms))

    def test_link_result(self):
        self.assertEqual(R.link_result('Program Variable Size:      64640 Bytes'), (64640, None))
        self.assertEqual(R.link_result('Error: Program size of 65600 bytes exceeds maximum by 86.'), (65603, 86))
        self.assertEqual(R.link_result('nothing'), (None, None))


class Report(unittest.TestCase):
    def files(self, d, text, records):
        (d / 'log').write_text(text)
        (d / 'modules.json').write_text(json.dumps(layout(records)))
        (d / 'prof-walk.json').write_text(json.dumps({'mode': 'walk', 'frames': 100,
                                                      'calls': {'battle_main': 0, 'hot': 300, 'loader': 1},
                                                      'by': {'battle_main': 5000, 'hot': 9000, 'loader': 40}}))
        return d / 'log', d / 'modules.json'

    def test_fits(self):
        with tempfile.TemporaryDirectory() as d:
            log, mods = self.files(Path(d), program_text(), [20000] * 12)
            lines, failed = R.report(log, mods, d, 10, Path(d) / 'none.json')
        self.assertFalse(failed)
        text = '\n'.join(lines)
        self.assertIn('64640 of 65517 bytes   margin    877', text)
        self.assertIn('   never  cold', text)
        self.assertIn('3.00  hot', text)
        self.assertIn(' running  battle_main', text)   # in its loop, entered before the profile

    def test_over_fails(self):
        with tempfile.TemporaryDirectory() as d:
            log, mods = self.files(Path(d), 'Program size of 65600 bytes exceeds maximum by 86.\n'
                                   + program_text(), [20000] * 12)
            lines, failed = R.report(log, mods, d, 5, Path(d) / 'none.json')
        self.assertTrue(failed)
        self.assertIn('OVER by 86', '\n'.join(lines))

    def test_bank_over_fails(self):
        with tempfile.TemporaryDirectory() as d:
            log, mods = self.files(Path(d), program_text(), [33000] * 8)
            lines, failed = R.report(log, mods, d, 5, Path(d) / 'none.json')
        self.assertTrue(failed)
        self.assertIn('placement.py banks', '\n'.join(lines))


class Banks(unittest.TestCase):
    def test_cuts_are_module_py_s(self):
        for sizes in ((100, 220, 40, 80, 90, 130, 60, 70), (5000, 9000, 300, 7000, 7000, 12000, 800, 900, 4000)):
            mods = [record(s) for s in sizes]
            for k in (4, 5):    # (five banks, the active set since 2026-12-20)
                cuts, banks = module.shard_banks(mods, k)
                self.assertEqual(P.best_cuts(list(sizes), k), (cuts, [len(b) for b in banks]))
                self.assertEqual(max(P.best_cuts(list(sizes), k)[1]), P.min_max(list(sizes), k))

    def test_overflow_cured_by_one_swap(self):
        # 2026-12-15's case in miniature: 20 bytes over, one swap away from fitting.
        recs = [34000, 8000, 15000, 20000, 15000, 30000, 15000, 30000, 15000, 2000, 20000, 30000]
        mods = layout(recs, budget=65000)
        self.assertGreater(max(P.best_cuts(recs, 4)[1]), 65000)
        worst, pairs = next(c for c in P.propose_banks(mods, depth=1) if c[1])
        self.assertLessEqual(worst, 65000)
        self.assertEqual(len(pairs), 1)
        self.assertEqual(worst, max(P.best_cuts(P.swapped(recs, pairs), 4)[1]))

    def test_two_swaps_never_worse(self):
        recs = [34000, 8000, 15000, 20000, 15000, 30000, 15000, 30000, 15000, 2000, 20000, 30000]
        best = P.propose_banks(layout(recs))
        one = next(c for c in best if len(c[1]) == 1)
        two = next(c for c in best if len(c[1]) == 2)
        self.assertLessEqual(two[0], one[0])
        self.assertEqual(best[0][0], min(one[0], two[0]))
        self.assertEqual(two[0], max(P.best_cuts(P.swapped(recs, two[1]), 4)[1]))

    def test_apply_writes_fft_h(self):
        recs = [34000, 8000, 15000, 20000, 15000, 30000, 15000, 30000, 15000, 2000, 20000, 30000]
        mods = layout(recs)
        worst, pairs = next(c for c in P.propose_banks(mods, depth=1) if c[1])
        with tempfile.TemporaryDirectory() as d:
            h = Path(d) / 'fft.h'
            h.write_text(''.join('#define %s %d   // image %d\n' % (i['name'], i['id'], i['id'])
                                 for i in mods['images']) + '#define MOD_COUNT 12\n')
            (Path(d) / 'm.json').write_text(json.dumps(mods))
            a = type('A', (), dict(modules=str(Path(d) / 'm.json'), apply=True, fft_h=str(h), swaps=1))
            with redirect_stdout(io.StringIO()):
                self.assertEqual(P.banks_main(a), 0)
            text = h.read_text()
        (i, j), = pairs
        self.assertIn('#define MOD_%c %d   // image %d\n' % (65 + i, j, i), text)
        self.assertIn('#define MOD_%c %d   // image %d\n' % (65 + j, i, j), text)
        self.assertIn('#define MOD_COUNT 12\n', text)


class Functions(unittest.TestCase):
    def test_cold_group_and_conductor(self):
        syms = R.symbols(program_text())
        profs = [('walk', 100, {'battle_main': 1, 'hot': 300}, {'battle_main': 900, 'hot': 9000})]
        mods = layout([3000, 3000, 3000, 3000, 3000, 9000])
        props = {p['root']: p for p in P.propose_functions(syms, profs, mods)}
        self.assertEqual(props['cold']['group'], ['helper'])       # only cold reaches helper
        self.assertEqual(props['cold']['bytes'], 0x180)
        self.assertFalse(props['cold']['conductor'])
        self.assertTrue(props['loader']['conductor'])               # it calls mod_call
        self.assertNotIn('hot', props)                             # called every frame
        self.assertNotIn('exported', props)                        # a table points at it
        self.assertNotIn('battle_main', props)                     # (seen in the profile)
        profs = [('walk', 100, {'hot': 300}, {'battle_main': 900, 'hot': 9000})]
        props = {p['root']: p for p in P.propose_functions(syms, profs, mods)}
        self.assertNotIn('battle_main', props)                     # running, though never entered
        self.assertNotIn('helper', props)                          # inside cold's group
        self.assertEqual(props['cold']['callers'], ['battle_main'])
        self.assertTrue(props['cold']['into'])                     # the zone images have room
        self.assertEqual(props['loader']['into'], [])               # no MOD_SCENARIO here
        mods = layout([3000, 3000, 3000, 3000, 3000, 9000],
                      names=['MOD_A', 'MOD_B', 'MOD_SCENARIO', 'MOD_D', 'MOD_SURF', 'MOD_F'])
        mods['own'] = [2, 4]
        props = {p['root']: p for p in P.propose_functions(syms, profs, mods)}
        self.assertEqual([x[0] for x in props['loader']['into']], ['MOD_SCENARIO'])
        self.assertNotIn('MOD_SURF', [x[0] for x in props['cold']['into']])

    def test_view_buffer(self):
        syms = R.symbols(program_text(VIEW_PROGRAM))
        profs = [('walk', 100, {'battle_main': 1}, {'battle_main': 900})]
        mods = layout([3000, 3000, 3000, 3000, 3000, 9000],
                      names=['MOD_A', 'MOD_B', 'MOD_SCENARIO', 'MOD_D', 'MOD_SURF', 'MOD_F'])
        mods['own'] = [2, 4]
        props = {p['root']: p for p in P.propose_functions(syms, profs, mods)}
        self.assertTrue(props['game_init']['conductor'])
        self.assertEqual(props['game_init']['into'], [])           # no view buffer yet
        self.assertTrue(props['launch']['conductor'])               # scen_call runs mod_call
        self.assertEqual(props['launch']['into'], [])               # would overwrite itself
        self.assertEqual(props['small']['group'], ['big'])          # each function once
        self.assertNotIn('big', props)


if __name__ == '__main__':
    unittest.main()
