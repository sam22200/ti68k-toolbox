"""Encounter reactions from the disc: ENTD codes (battle.reaction_code), Gariland's descriptor
records (UnitDef.reaction) and the jobs' innate reactions in ffcj (CJ_REACTIONS)."""
import struct
import unittest
from pathlib import Path

import battle
import chapter_desc
import surface_data

HERE = Path(__file__).resolve().parents[1]
CUE = HERE.parents[1] / 'roms/ps1/Final Fantasy Tactics (USA)/Final Fantasy Tactics (USA).cue'
# Chapter I's fixed ENTD reactions (chapter_audit.py rsm rows; check_encounter_reactions.c)
FIXED = {(395, 2): 0x1BF, (399, 1): 0x1BA, (400, 1): 0x1BA, (401, 0): 0x1B9}


class Reactions(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.d = battle.Disc(str(CUE))

    def test_chapter_one_fixed(self):
        seen = {}
        for e in range(0x180, 0x192):
            for slot in range(16):
                b = self.d.entd(e, slot)
                if b[0] and battle.reaction_code(b) not in (0, 0xFF):
                    seen[(e, slot)] = 0x1A5 + battle.reaction_code(b)
        self.assertEqual(seen, FIXED)

    def test_codes(self):
        b = bytearray(40)
        for r, code in ((0, 0), (0x1FE, 0xFF), (0x1FF, 0xFF), (0x1A6, 1), (0x1C5, 32)):
            struct.pack_into('<H', b, 12, r)
            self.assertEqual(battle.reaction_code(b), code)
        struct.pack_into('<H', b, 12, 0x1C6)            # a support: refused
        self.assertRaises(ValueError, battle.reaction_code, b)

    def test_gariland_records(self):
        body, _ = surface_data.detach_descriptor((HERE / 'campaign/data/ffgd.bin').read_bytes())
        get = lambda n: struct.unpack_from('>H', body, 4 + 2 * chapter_desc.FIELDS.index(n))[0]
        defs = get('UNIT_DEFS')
        for i, u in enumerate(battle.UNITS):
            where = battle.unit_entd(u)
            want = battle.reaction_code(self.d.entd(*where)) if where else 0
            self.assertEqual(body[defs + 28 * i + 23], want, (i, u))

    def test_innate(self):
        cj = (HERE / 'campaign/data/ffcj.bin').read_bytes()
        at = struct.unpack_from('>H', cj, 4 + 2 * 13)[0]       # CJ_BATTLE
        size = struct.unpack_from('>H', cj, 4 + 2 * 14)[0] - at
        table = cj[at + size - 160:at + size]                   # CJ_REACTIONS ends the section
        for job in range(160):
            r = [a for a in self.d.job(job)['innate'] if 0x1A6 <= a < 0x1C6]
            self.assertEqual(table[job], r[0] - 0x1A5 if r else 0, hex(job))
        self.assertEqual(table[0x61] + 0x1A5, 0x1BA)              # a Goblin: Counter


if __name__ == '__main__':
    unittest.main()
