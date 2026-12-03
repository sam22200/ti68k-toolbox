#!/usr/bin/env python3
"""Name the disc's 512 effect files from the abilities that play them.

**There is no name inside an effect file**, and no table on the disc maps a
file to a word. What the disc does hold is the other direction:

    g_battle_effect_ability_ids  0x801b63f0 (BATTLE.BIN), 492 s16
        ability id -> effect id, masked with 0x1ff; negative = no effect file

and the effect id IS the file number (`effect_rip.py` proves it through
`g_battle_effect_disc_entries`: ability 15 Holy -> effect 15 -> lba 61383 ->
EFFECT/E015.BIN). So an effect is named by inverting that table: E173 is "the
file Night Sword plays", because ability 0x0a5 points at it.

The ability names themselves are not on the disc in a form worth parsing; they
come from FFTPatcher's `EntryEdit/EntryData/PSX/AbilityEffectNames.xml`
(github.com/Glain/FFTPatcher), which despite its name is indexed by **ability
id**, not by effect id. Proof, 2026-12-03: XML[0x09b] = "Stasis Sword" and
g_battle_effect_ability_ids[0x09b] = 163, which is the file this project ripped
and the user approved as Stasis Sword; read as effect ids the same XML would
call E163 "Icewolf Bite" and E173 "Space Storage", contradicting both. Ten of
ten checks agree with the ability reading.

Coverage, measured: 391 of the 401 non-empty files are named; 10 are played by
no ability (events, summons' own stages); 20 files are shared by several
abilities (Cure and the Arithmeticks' nine selectors all run E001).

    effect_names.py --names AbilityEffectNames.xml --out effect_names.json
"""
import argparse
import collections
import html
import json
import re
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import core_audit  # noqa: E402
import extract  # noqa: E402

ABILITY_IDS, BAT, N_ABILITIES = 0x801b63f0, 0x80067000, 492


def mapping(cue, names):
    """{effect id: [ability names]} for every effect an ability plays."""
    disc, files = extract.disc_files(cue)
    bat = disc.read(*files['BATTLE.BIN'])
    ids = struct.unpack_from('<%dh' % N_ABILITIES, bat, ABILITY_IDS - BAT)
    out = collections.defaultdict(list)
    for ability, effect in enumerate(ids):
        if effect >= 0:
            out[effect & 0x1ff].append(names.get(ability, 'ability 0x%03x' % ability))
    empty = {n for n in range(512)
             if ('EFFECT/E%03d.BIN' % n) not in files or not files['EFFECT/E%03d.BIN' % n][1]}
    return out, empty


def ability_names(xml):
    text = Path(xml).read_text(encoding='utf-8-sig')
    return {int(v): html.unescape(n).strip()
            for v, n in re.findall(r'<Entry value="(\d+)" name="([^"]*)"', text)}


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--names', required=True, help="FFTPatcher's AbilityEffectNames.xml")
    ap.add_argument('--out', type=Path, default=HERE / 'effect_names.json')
    a = ap.parse_args()
    played, empty = mapping(str(core_audit.DEFAULT_DISC), ability_names(a.names))
    rows = {'E%03d' % n: played[n] for n in sorted(played) if n not in empty}
    a.out.write_text(json.dumps(rows, indent=1, ensure_ascii=False) + '\n')
    print('%d files named, %d non-empty files unnamed'
          % (len(rows), 512 - len(empty) - len(rows)))


if __name__ == '__main__':
    main()
