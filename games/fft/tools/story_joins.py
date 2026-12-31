#!/usr/bin/env python3
"""Who joins the party in a story event, and how: every place of the game, read from the disc.

    tools/pyenv/bin/python games/fft/tools/story_joins.py [EVENT]     # hex; none: the whole game

The rule is the source's (fft_decomp, event/require_party_save_battle_units_and_find_join_candidates.c):
an ENTD unit with UNIT_FLAG_JOIN_AFTER_EVENT joins; with UNIT_FLAG_SAVE_FORMATION too it joins without
a word (a guest), without it the player is asked, one unit after the other, in the ENTD's order.
The question is DISPLAY_CONDITIONS 7; CALL_FUNCTION 1 makes the event's units join in silence.
"""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / 'campaign')]
import chapter_census as cc  # noqa: E402
import core_audit  # noqa: E402
import extract  # noqa: E402

SAVE, JOIN, MONSTER, FEMALE = 0x01, 0x10, 0x20, 0x40
NAMES = {4: 'Delita', 7: 'Algus', 0xc: 'Ovelia', 0xd: 'Orlandu', 0xf: 'Reis', 0x16: 'Mustadio', 0x17: 'Gafgarion',
         0x19: 'Rafa (guest)', 0x1a: 'Malak', 0x1e: 'Agrias', 0x1f: 'Beowulf', 0x22: 'Mustadio (guest)', 0x29: 'Rafa',
         0x2a: 'Meliadoul', 0x30: 'Alma (guest)', 0x32: 'Cloud', 0x34: 'Agrias (guest)', 0x48: 'Reis (dragon)'}
JOBS = {0x4a: 'Squire', 0x4b: 'Chemist', 0x4c: 'Knight', 0x5e: 'Chocobo', 0x91: 'Steel Giant'}


def ask(flags):
    return not flags & SAVE


def joins(ent, n):
    """[(slot, name, level, asked)] of ENTD record n's units that join (Ramza aside)."""
    out = []
    for u in range(16):
        b = ent[n * 640 + u * 40:][:40]
        if b[0] > 3 and b[1] & JOIN and b[0x20] >= 4 and b[0x20] != 0xFF:
            who = NAMES.get(b[0]) or ('monster' if b[1] & MONSTER else 'F' if b[1] & FEMALE else 'M')
            if b[0] >= 0x80:
                who = f'{JOBS.get(b[10], "job %02x" % b[10])} {who}'
            out.append((u, who, b[3], ask(b[1])))
    return out


def main(argv):
    disc = str(core_audit.DEFAULT_DISC)
    d, f = extract.disc_files(disc)
    ent = b''.join(d.read(*f[f'BATTLE/ENTD{i}.ENT']) for i in range(1, 5))
    c = cc.Census(disc)
    only = int(argv[0], 16) if argv else None
    for e, r in sorted(c.rows.items()):
        if e not in c.scripts or (only is not None and e != only):
            continue
        ops = c.scripts[e]['ops']
        shown = [a[0] for op, a in ops if op == 0x78]
        silent = any(op == 0x43 and a[0] == 1 for op, a in ops)
        who = joins(ent, r['entd'])
        if not who or not (7 in shown or silent):
            continue
        card = [a[0] for op, a in ops if op == 0x7D]
        print(f'event {e:03x} map {r["map"]:3d}', 'after the spoils' if 2 in shown else 'story scene',
              *(['card %d' % k for k in card]), '| ' + ', '.join(
                  f'{w} lv {"party" if lv == 254 else lv}: {"asked" if q and not silent else "silent"}' for _, w, lv, q in who))


if __name__ == '__main__':
    main(sys.argv[1:])
