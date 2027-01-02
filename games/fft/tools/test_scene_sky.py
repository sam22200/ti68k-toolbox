import unittest

import sky_openings as sky


class Sky(unittest.TestCase):
    def test_chapter_one(self):
        """Orbonne, Gariland, Sweegy, the Windmill and Fort Zeakden's scene come down; Mandalia, the
        Thieves' Fort and Lenalia turn around the field instead, and come down too; Dorter and the Cellar do neither."""
        s = sky.census().scripts
        down = {e: sky.descent(s[e]['ops']) for e in (4, 0xA, 0x10, 0x1F, 0x22, 0x28, 0x2F, 0x3E, 0x47, 0x4F)}
        self.assertEqual({e for e, n in down.items() if n >= sky.SKY_ROWS}, {4, 0xA, 0x1F, 0x47, 0x4F})
        self.assertLess(max(n for n in down.values() if n < sky.SKY_ROWS), 60)     # (no close call)
        turns = {e: sky.turn(s[e]['ops']) for e in down}
        self.assertEqual({e for e, n in turns.items() if n >= sky.TURN}, {4, 0x10, 0x1F, 0x2F, 0x3E, 0x47})
        self.assertEqual(sky.sky_events() & set(down), set(down) - {0x22, 0x28})


if __name__ == '__main__':
    unittest.main()
