#!/usr/bin/env python3
"""What a battle's unit has beyond its UnitDef, from its ENTD record (unit_extra.inc reads it).

The source builds a generic unit's job levels, its unlocked jobs, then draws its secondary command
among them and its random reaction, support and movement among those it learned (main_unit_calculate_jobs_and_skillsets_
from_entd, main_unit_calculate_abilities, main_unit_calculate_rsm). The lists are made here; the
calculator only draws in them.

block(): behind UNIT_REWARDS (PARTY bit 16), 5 bytes a unit:
  flags (1: never pushed and refuses the statuses of IMMORTAL; 2: the party's level; 4: orders on
  the unit that follows; 8: strikes it first), the unit it looks for, its support (id - 0x1C5, 0
  none), its movement (id - 0x1E5, 0 none), its lists' place in the block / 2 (0 none);
then the battle's own: the enemies an event removes before it, which the spoils count all the same
(how many at the party's level, the others' levels added up), and the count of its third pieces of
gear, each (unit << 3 | slot, item): a slot the source draws among three, UnitDef holding two;
then the lists: a count and (command, JP) pairs, one a job it may draw (command 0: none; JP:
(jp - 100) / 50; a fixed command: alone), then for its reaction, support and movement a count (0:
not drawn) and (chance, code) pairs, chances of 256 added up (code: id - the row's base, 0 none).
"""
import random
import struct

import battle

IMMORTAL, PARTY_LEVEL, FOCUS, FIRST = 1, 2, 4, 8
WIDTH = 5
NEEDS, JP_LEVELS = 0x800660c4, 0x80066182      # jobs' requirements (nibbles, from the second job); JP of a job level
RANDOM = 0xFE
MALE, FEMALE, MONSTER = 0x80, 0x40, 0x20
ROWS = ((12, 0x1A5, 0x1C6), (14, 0x1C5, 0x1E6), (16, 0x1E5, 0x1FE))     # ENTD word, ids: reaction, support, movement
SAMPLES = 20000                                 # of the source's own draw, for their chances


def job_levels(d, r):
    """The ten packed bytes of job levels, and the unlocked jobs' indices (0 Squire)."""
    needs = [d.at(NEEDS + 10 * k, 10) for k in range(19)]
    if r[8] >= 20:
        return [0] * 10, []
    lv = [0] * 10
    lv[r[8] // 2] = (r[9] & 15) << (0 if r[8] & 1 else 4)
    for i in range(10):
        v = lv[i] | (needs[r[8] - 1][i] if r[8] else 0x11 if i else 1)
        lv[i] = v | (not v & 15) | (not v & 0xF0) << 4
    if r[1] & FEMALE:
        lv[8] &= 0xF0
    if r[1] & MALE:
        lv[9] &= 0x0F
    have = list(lv)
    have[8] |= 15 if r[1] & FEMALE else 0
    have[9] |= 0xF0 if r[1] & MALE else 0
    jobs = [0] + [j + 1 for j in range(19) if all(n >> 4 <= h >> 4 and n & 15 <= h & 15 for n, h in zip(needs[j], have))]
    return lv, [j for j in jobs if j < 20 and not (j == 17 and r[1] & FEMALE) and not (j == 18 and r[1] & MALE)]


def actions(d, k):
    """The 22 entries of a command: 16 actions, 6 reactions, supports and movements."""
    b = d.at(battle.SKILLSETS + 25 * k, 25)
    hi = b[0] << 16 | b[1] << 8 | b[2]
    return [b[3 + i] | (0x100 if hi & 0x800000 >> i else 0) for i in range(22)]


def base_jp(d, lv, j):
    level = lv[j // 2] & 15 if j & 1 else lv[j // 2] >> 4
    return struct.unpack('<9H', d.at(JP_LEVELS, 18))[level] if level else 100


def drawn(d, r):
    """(chance of 256, added up; code) of ENTD's random reaction, support, movement, drawn SAMPLES times."""
    lv, jobs = job_levels(d, r)
    own = lambda j: r[0] if not j and r[0] < 0x80 else 0x4A + j
    primary = d.job(r[10])['set'] if r[29] in (0, battle.NONE) else r[29]
    innate = d.job(r[10])['innate']
    lists = []
    for j in jobs:
        if j > 18:
            continue
        costs = [(a, *struct.unpack('<HB', d.at(battle.ABILITY + 8 * a, 3)))
                 for a in actions(d, primary if own(j) == r[10] else d.job(own(j))['set']) if a]
        lists.append((base_jp(d, lv, j), own(j) == r[10] and r[29] == 0, costs))
    rng, counts = random.Random(r[0] << 16 | r[10] << 8 | r[8]), ({}, {}, {})
    for _ in range(SAMPLES):
        found = ([], [], [])
        for jp, whole, costs in lists:
            jp += rng.randrange(100)
            for a, cost, rate in costs:
                if whole or (rng.randrange(100) < rate and jp >= cost):
                    jp -= 0 if whole else cost
                    for (_, base, end), known in zip(ROWS, found):
                        if base < a < end and a not in innate and a != 0x1BC:      # (Sunken State: never drawn)
                            known.append(a - base)
        for known, count in zip(found, counts):
            a = rng.choice(known) if known else 0
            count[a] = count.get(a, 0) + 1
    rows = []
    for count in counts:
        out, total = [], 0
        for a, n in sorted(count.items(), key=lambda p: -p[1]):
            total += n
            if out and round(256 * total / SAMPLES) == out[-1][0]:
                continue
            out.append((round(256 * total / SAMPLES), a))
        rows.append(out)
    return rows


def unit(d, r):
    """(5 bytes with the lists' place at 0, its target's unit id, its lists)."""
    monster = r[1] & MONSTER or r[10] >= 94
    flags = (IMMORTAL if r[24] & 4 else 0) | (PARTY_LEVEL if r[3] in (0, RANDOM) else 0)
    look = None
    if r[0x23] & 0x48 == 0x48:
        flags |= FOCUS | (FIRST if r[0x23] & 0x10 else 0)
        look = r[0x24]
    support, movement = struct.unpack_from('<2H', r, 14)
    fixed = lambda v, base: v - base if base < v < 0x1FE else 0
    lists = b''
    if not monster:
        primary = d.job(r[10])['set'] if r[29] in (0, battle.NONE) else r[29]
        pairs = b''
        if r[11] == RANDOM:
            lv, jobs = job_levels(d, r)
            for j in jobs:
                k = d.job(r[0] if not j and r[0] < 0x80 else 0x4A + j)['set']
                pairs += bytes((0 if k == primary else k, (base_jp(d, lv, j) - 100) // 50))
        elif r[11] and r[11] != primary:
            lv, _ = job_levels(d, r)
            j = next(j for j in range(19) if d.job(0x4A + j)['set'] == r[11])
            pairs = bytes((r[11], (base_jp(d, lv, j) - 100) // 50))
        rows = drawn(d, r)
        for k, (at, _, _) in enumerate(ROWS):
            if struct.unpack_from('<H', r, at)[0] < 0x1FE:
                rows[k] = []
        if pairs or any(rows):
            lists = bytes((len(pairs) // 2,)) + pairs
            for row in rows:
                lists += bytes((len(row),)) + b''.join(bytes((min(c, 255), a)) for c, a in row)
            lists += bytes(len(lists) & 1)
    return bytes((flags, 0xFF, fixed(support, 0x1C5), fixed(movement, 0x1E5), 0)), look, lists


def block(d, records, ramza=None, left=(), thirds=()):
    """The block of these units, None a slot with no record (the party's); ramza: his slot; left:
    the records an event removes; thirds: (slot of the unit, slot of the gear, item)."""
    rows, lists = [], b''
    reds = [r[3] for r in left if r[24] >> 4 & 3 == 1]
    own_level = [v for v in reds if v not in (0, RANDOM)]
    battle_row = bytes((len(reds) - len(own_level), sum(own_level), len(thirds))) + b''.join(
        bytes((u << 3 | slot, item)) for u, slot, item in thirds)
    first = WIDTH * len(records) + len(battle_row)
    places = {1: ramza} if ramza is not None else {}           # (unit id 1)
    places |= {r[32]: i for i, r in reversed(list(enumerate(records))) if r}
    for r in records:
        row, look, own = unit(d, r) if r else (bytes((0, 0xFF, 0, 0, 0)), None, b'')
        row = bytearray(row)
        if look is not None:
            if look in places:
                row[1] = places[look]
            else:
                row[0] &= ~(FOCUS | FIRST)
        if own:
            at = (first + first % 2 + len(lists)) // 2
            assert at < 256
            row[4] = at
            lists += own
        rows.append(bytes(row))
    return b''.join(rows) + battle_row + bytes(first % 2) + lists


def main():
    """Prints every encounter's units as the block has them."""
    import core_audit
    import story_encounter
    d = battle.Disc(str(core_audit.DEFAULT_DISC))
    for e in story_encounter.encounters():
        recs = [d.entd(e['entd'], s) for s in range(16)]
        recs = [r for s, r in enumerate(recs) if r[0] and s not in e.get('left', ())]
        b = block(d, recs + [None], len(recs))
        print(f"{e['name']} ENTD {e['entd']}: {len(b)} bytes")
        for i, r in enumerate(recs):
            row = b[WIDTH * i:][:WIDTH]
            text, at = '', 2 * row[4]
            for what in ('second', 'reaction', 'support', 'movement') if at else ():
                text += f" {what} [{' '.join(f'{b[at + 1 + 2 * q]:x}:{b[at + 2 + 2 * q]:x}' for q in range(b[at]))}]"
                at += 1 + 2 * b[at]
            print(f"  {i:2d} id{r[0]:02x} job{r[10]:02x} lv{r[3]:3d} flags {row[0]:x} looks {row[1]:3d} support {row[2]:02x} "
                  f"move {row[3]:02x}{text}")


if __name__ == '__main__':
    main()
