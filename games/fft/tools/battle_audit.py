#!/usr/bin/env python3
"""Every story battle's outcome, read from the disc: what ends it, what it pays, who joins.

usage: battle_audit.py [DISC.cue] [--write]    prints the raw audit, or writes campaign/BATTLES.md

Sources, all of the byte-exact decompilation (sources/fft_decomp):
- the battles, their events and the roster changes: tools/chapter_census.py;
- what ends a battle: ATTACK.OUT's condition script of its scenario, up to ten blocks tried in
  order, each a list of records ending in RUN_EVENT (battle_script_run_scenario_conditions,
  battle_script_check_scenario_condition; operand counts from BATTLE.BIN 0x801696bc). A block's
  event that shows the congratulations (DISPLAY_CONDITIONS 2) is a victory;
- the pay: 100 gil per enemy level (battle_unit_set_enemy_level_data), then per unit on the
  field its ENTD byte 0x1F x 100 gil and its trophy, byte 0x1E
  (battle_unit_find_war_trophies_and_bonus_money); an ENTD level above 99 follows the party's.
"""
import argparse
import json
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE / 'tools'))
import battle            # noqa: E402
import chapter_census as cc     # noqa: E402
import core_audit        # noqa: E402
import management_data   # noqa: E402

LENGTHS = 0x801696bc - cc.BATTLE_BASE
CONGRATULATIONS, GIL, TROPHIES, UNIT_CHANGES = 2, 3, 4, 7
RUN_EVENT, ENEMIES_DEFEATED, ACTING = 25, 22, 11


def blocks(c, script):
    """The condition script's blocks: [([(type, operands)], event or None)]."""
    base = cc.CONDITIONS - cc.ATTACK_BASE
    s16 = lambda o: struct.unpack_from('<h', c.attack, base + o)[0]
    at, out = s16(2 * script), []
    for i in range(10):
        o = s16(at + 2 * i)
        if not o:
            break
        recs = []
        while True:
            t = s16(o)
            n = c.bat[LENGTHS + t]
            args = [s16(o + 2 + 2 * k) for k in range(n)]
            o += 2 + 2 * n
            if t == RUN_EVENT:
                out.append((recs, args[0]))
                break
            recs.append((t, args))
            if len(recs) > 24:
                raise ValueError('condition script %d: no end' % script)
    return out


def units(c, entd, names, jobs, items):
    out = []
    for slot in range(16):
        b = c.d.entd(entd, slot)
        if b[0]:
            out.append(dict(id=b[0x20], identity=b[0], who=names.get(b[0], jobs[b[10]] if b[10] < len(jobs) else '?')
                            if b[0] < 0x80 else jobs[b[10]], level=b[3], team=b[0x18],
                            trophy=items[b[0x1e]] if b[0x1e] else '', gil=100 * b[0x1f]))
    return out


def shows(c, e):
    return {a[0] for op, a in c.scripts[e]['ops'] if op == 0x78} if e in c.scripts else set()


def text(t, a, who):
    u = lambda i: who.get(i, 'unit %02X' % i)
    if t in (1, 2, 3):
        return 'var %03X %s %d' % (a[0], {1: '=', 2: '>=', 3: '<='}[t], a[1])
    return {4: lambda: '%s present' % u(a[0]), 5: lambda: '%s HP >= %d' % (u(a[0]), a[1]),
            6: lambda: '%s KO' % u(a[0]) if a[1] == 0 else '%s HP <= %d' % (u(a[0]), a[1]),
            7: lambda: '%s HP >= %d %%' % (u(a[0]), a[1]), 8: lambda: '%s HP <= %d %%' % (u(a[0]), a[1]),
            11: lambda: "%s's turn" % u(a[0]), 18: lambda: 'casualties >= %d' % a[0],
            19: lambda: 'casualties <= %d' % a[0], 22: lambda: 'every enemy defeated',
            24: lambda: '%s at (%d,%d)' % (u(a[0]), a[1], a[2])}.get(t, lambda: 'condition %d %s' % (t, a))()


def battles(cue):
    c = cc.Census(cue)
    jobs = management_data.names(c.bat, management_data.JOB_NAMES, 160)
    items = management_data.names(c.bat, management_data.ITEM_NAMES, 256)
    idn = {k: v.replace('_', ' ').title() for k, v in cc.identity_names().items()}
    with tempfile.TemporaryDirectory() as t:
        subprocess.run([sys.executable, str(HERE / 'tools/chapter_census.py'), cue, t], check=True,
                       stdout=subprocess.DEVNULL)
        chapters = [json.loads((Path(t) / ('chapter-%02d.json' % k)).read_text()) for k in (1, 2, 3, 4)]
    out = []
    for ch in chapters:
        for b in ch['story_battles']:
            head = int(b['scenario'], 16)
            row = c.rows[head]
            ents = []
            for e in b['events']:
                x = c.rows[int(e, 16)]['entd']
                if x and x not in ents:
                    ents.append(x)
            cast = units(c, row['entd'], idn, jobs, items)
            who = {u['id']: u['who'] for u in cast}
            ends = []
            for recs, e in blocks(c, row['script']):
                s = shows(c, e)
                ends.append(dict(when=[(t, a) for t, a in recs], text=[text(t, a, who) for t, a in recs],
                                 event=e, victory=CONGRATULATIONS in s, pays=GIL in s, trophies=TROPHIES in s,
                                 roster=UNIT_CHANGES in s))
            out.append(dict(chapter=ch['chapter'], scenario=b['scenario'], map=b['map'], name=b['map_name'],
                            entds=ents, units=cast, ends=ends, roster=b['roster'], events=b['events']))
    return out


def paper(rows):
    """campaign/BATTLES.md."""
    o = ['# Story battles: what ends them, what they pay, who joins (from the disc)', '',
         'Generated by `tools/battle_audit.py --write`; do not edit. Every victory also pays 100 gil per',
         'enemy level (a level "party" follows the party\'s). The bonus gil and trophies are those of the',
         'units still on the field. "Panel": the source asks whether the unit joins.', '']
    for ch in (1, 2, 3, 4):
        o += ['## Chapter %d' % ch, '',
              '| Scenario | Map | ENTD | Enemy levels | Bonus gil | Trophies | Victory | Other endings and scenes in battle | Roster |',
              '|---|---|---|---|---|---|---|---|---|']
        for b in (b for b in rows if b['chapter'] == ch):
            goal = lambda e: ', '.join(t for (k, _), t in zip(e['when'], e['text']) if k not in (1, 2, 3, 4) and not t.endswith('HP >= 1'))
            wins = [e for e in b['ends'] if e['victory']] or [e for e in b['ends'] if any(k == ENEMIES_DEFEATED for k, _ in e['when'])]
            rest = ['%03X: %s' % (e['event'], goal(e) or 'at once') for e in b['ends'] if e not in wins and e['when'] != [(1, [0x1FD, 1])]]
            foes = [u for u in b['units'] if u['team'] & 0x30]
            o.append('| %s | %03d %s | %s | %s | %d | %s | %s | %s | %s |' % (
                b['scenario'], b['map'], b['name'], ' '.join('%X' % e for e in b['entds']),
                ' '.join('party' if u['level'] > 99 else str(u['level']) for u in foes), sum(u['gil'] for u in b['units']),
                ', '.join(u['trophy'] for u in b['units'] if u['trophy']) or '-',
                '<br>'.join(dict.fromkeys(goal(e) or 'script' for e in wins)) or 'script', '<br>'.join(rest) or '-',
                '<br>'.join('%s %s%s' % (r['change'], r['name'], ' (panel)' if r['panel'] else '') for r in b['roster']) or '-'))
        o.append('')
    return '\n'.join(o).rstrip() + '\n'


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('disc', nargs='?', default=str(core_audit.DEFAULT_DISC))
    ap.add_argument('--write', action='store_true')
    args = ap.parse_args()
    rows = battles(args.disc)
    if args.write:
        (HERE / 'campaign/BATTLES.md').write_text(paper(rows))
        sys.exit()
    for b in rows:
        foes = [u for u in b['units'] if u['team'] & 0x30]
        print('%d %s map %03d %s entd %s foes %d levels %s gil %d trophies %s' % (
            b['chapter'], b['scenario'], b['map'], b['name'], ['%X' % e for e in b['entds']], len(foes),
            [u['level'] for u in foes], sum(u['gil'] for u in b['units']), [u['trophy'] for u in b['units'] if u['trophy']]))
        for e in b['ends']:
            print('     ', '%03X' % e['event'], 'WIN' if e['victory'] else '   ', 'pay' if e['pays'] else '   ',
                  'tro' if e['trophies'] else '   ', 'ros' if e['roster'] else '   ', '; '.join(e['text']))
        for r in b['roster']:
            print('      ->', r['change'], r['name'], 'panel' if r['panel'] else '')
