"""Encounter reactions from the disc: ENTD codes (battle.reaction_code), Gariland's descriptor
records (UnitDef.reaction), the jobs' innate reactions (CJ_REACTIONS) and the permanent states
of jobs and items (CJ_TRAITS) in ffcj."""
import struct
import unittest
from pathlib import Path

import battle
import chapter_desc
import common_tables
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
        states = common_tables.permanent_states(self.d)         # CJ_TRAITS ends the section
        self.assertEqual(cj[at + size - len(states):at + size], states)
        table = cj[at + size - len(states) - 160:at + size - len(states)]       # CJ_REACTIONS
        for job in range(160):
            r = [a for a in self.d.job(job)['innate'] if 0x1A6 <= a < 0x1C6]
            self.assertEqual(table[job], r[0] - 0x1A5 if r else 0, hex(job))
        self.assertEqual(table[0x61] + 0x1A5, 0x1BA)              # a Goblin: Counter

    def test_permanent_states(self):
        t = common_tables.permanent_states(self.d)
        row = lambda k: t[416 + 15 * t[k]:431 + 15 * t[k]]
        undead = [j for j in range(160) if row(j)[0] & 0x10]
        self.assertEqual(undead, [0x3d, 0x3f, 0x42, 0x44, 0x46, 0x47, *range(0x6d, 0x73)])
        for j in range(160):
            self.assertEqual(row(j), self.d.at(battle.JOBS + 48 * j + 0x1a, 15), hex(j))
        for i in range(256):
            a = self.d.at(battle.ITEMS + 12 * i + 7, 1)[0]
            self.assertEqual(row(160 + i), self.d.at(battle.ATTRS + 25 * a + 5, 15), hex(i))


if __name__ == '__main__':
    unittest.main()
