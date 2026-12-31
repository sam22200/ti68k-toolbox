import unittest

import sky_openings as sky


class Sky(unittest.TestCase):
    def test_chapter_one(self):
        """Orbonne, Gariland, Sweegy, the Windmill and Fort Zeakden's scene come down; the others do not."""
        s = sky.census().scripts
        down = {e: sky.descent(s[e]['ops']) for e in (4, 0xA, 0x10, 0x1F, 0x22, 0x28, 0x2F, 0x3E, 0x47, 0x4F)}
        self.assertEqual({e for e, n in down.items() if n >= sky.SKY_ROWS}, {4, 0xA, 0x1F, 0x47, 0x4F})
        self.assertLess(max(n for n in down.values() if n < sky.SKY_ROWS), 60)     # (no close call)


if __name__ == '__main__':
    unittest.main()
