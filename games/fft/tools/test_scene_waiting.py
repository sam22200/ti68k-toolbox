"""scene_stage.waiting: whoever the scenery hides before coming in is not drawn."""
import unittest

import numpy as np

import scene_stage as g


class Waiting(unittest.TestCase):
    def setUp(self):
        self.planes = np.zeros((6, 100, 20), np.uint8)
        self.planes[2, :, :8], self.planes[3, :, :8] = 40, 0xFF       # a wall over the 64 columns on the left
        cells = np.zeros((4, 26, 16), np.uint8)
        cells[3, 4:22, 4:12] = 1
        self.body = np.packbits(cells).tobytes()

    def shown(self, xs, depth=10):
        beats = [[[0x3C, depth << 2, x, 60, 0]] if x is not None else [] for x in xs]
        return [a[0][1] & 1 if a else None for a in g.waiting(beats, self.planes, lambda q: (self.body, False))]

    def test_comes_in(self):                    # hidden, half out (no outline behind the wall), out
        self.assertEqual(self.shown([30, 30, 64, 100]), [None, None, 1, 0])

    def test_goes_out(self):
        self.assertEqual(self.shown([100, 64, 30, 30]), [0, 1, None, None])

    def test_seen_in_a_gap_before_the_entrance(self):
        self.assertEqual(self.shown([64, 30, 100]), [None, None, 0])

    def test_half_behind_a_table_all_along(self):
        self.assertEqual(self.shown([64, 64, 64]), [0, 0, 0])

    def test_passes_behind(self):               # walking on: his outline all along; stopping there: gone
        self.planes[2, :, 8:], self.planes[3, :, :4] = 0, 0           # a trunk, columns 32 to 63
        self.assertEqual(self.shown([10, 47, 100]), [0, 0, 0])
        self.assertEqual(self.shown([10, 47, 47, 100]), [0, None, None, 0])

    def test_in_front(self):
        self.assertEqual(self.shown([30, 100], 50), [0, 0])


if __name__ == '__main__':
    unittest.main()
