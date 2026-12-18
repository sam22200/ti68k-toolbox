"""FRP1 route containers (chapter_resources.route_containers / route_banks): a route's
seven banks packed into ff?r0.. and read back, aliases included; synthetic banks only."""
import struct
import unittest

import chapter_packages as packages
import chapter_resources as resources


def bank(name, raw):
    return packages.Variable(name, 0x1c, 3, bytes(raw) + resources.TRAILER)


def route(prefix, sizes):
    return [bank('ff' + prefix + part, bytes((k * 37 + i) & 255 for i in range(size)))
            for k, (part, size) in enumerate(zip(resources.ROUTE_PARTS, sizes))]


def entries(raw):
    return [struct.unpack_from('>BBBBHH', raw, 6 + 8 * j) for j in range(raw[5])]


class RouteContainers(unittest.TestCase):
    def round_trip(self, variables, prefixes):
        spec = {'routes': [{'prefix': p} for p in prefixes]}
        packed = resources.route_containers(variables, spec, set())
        back = {v.name: v.raw for v in resources.route_banks(packed)}
        return packed, back

    def test_one_container_per_route(self):
        o, g = route('o', (9, 10, 11, 12, 3, 5, 7)), route('g', (4, 4, 4, 4, 4, 4, 4))
        other = bank('ffcu', b'shared')
        packed, back = self.round_trip(o + [other] + g, 'og')
        self.assertEqual([v.name for v in packed], ['ffor0', 'ffcu', 'ffgr0'])
        for v in o + g + [other]:
            self.assertEqual(back[v.name], v.raw)
        raw = packed[0].raw
        self.assertEqual(raw[:6], b'FRP1\0\7')
        for k, q, c, _, at, size in entries(raw):     # word-aligned, in its own container
            self.assertEqual((q, c, at & 1), (ord('o'), ord('0'), 0))
            self.assertEqual(raw[at:at + size], o[k].raw)

    def test_alias_becomes_an_entry(self):
        o = route('o', (8, 8, 8, 8, 20, 6, 6))
        g = route('g', (8, 8, 8, 8, 0, 6, 6))
        g[4] = bank('ffga', b'FRF1' + b'ffoa'.ljust(8, b'\0') + struct.pack('>HH', 4, 12))
        packed, back = self.round_trip(o + g, 'og')
        self.assertEqual({v.name for v in packed}, {'ffor0', 'ffgr0'})
        self.assertEqual(back['ffga'], o[4].raw[4:16])
        k, q, c, _, at, size = entries(packed[1].raw)[4]
        self.assertEqual((k, chr(q), chr(c), size), (4, 'o', '0', 12))

    def test_split_over_two_containers(self):
        o = route('o', (30000, 30000, 30000, 100, 10, 10, 10))
        packed, back = self.round_trip(o, 'o')
        self.assertEqual([v.name for v in packed], ['ffor0', 'ffor1'])   # 30000 + 30000 fill ff?r0
        self.assertEqual(packed[1].raw[:6], b'FRP1\0\0')
        for v in o:
            self.assertEqual(back[v.name], v.raw)
        for v in packed:
            self.assertLessEqual(len(v.raw), resources.ROUTE_LIMIT)

    def test_alias_to_a_folded_bank_is_refused(self):
        o = route('o', (8, 8, 8, 8, 8, 8, 8))
        stray = bank('ffxx', b'FRF1' + b'ffoa'.ljust(8, b'\0') + struct.pack('>HH', 0, 8))
        with self.assertRaises(ValueError):
            self.round_trip(o + [stray], 'o')

    def test_taken_name_is_refused(self):
        o = route('o', (8, 8, 8, 8, 8, 8, 8))
        with self.assertRaises(ValueError):
            resources.route_containers(o, {'routes': [{'prefix': 'o'}]}, {'ffor0'})


if __name__ == '__main__':
    unittest.main()
