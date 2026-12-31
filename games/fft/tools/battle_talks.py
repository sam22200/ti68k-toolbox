#!/usr/bin/env python3
"""Every dialogue the original plays on a battlefield, and who decides where its speakers stand:
the event's script, or the fight. Writes .claude/skills/fft-battle-dialogues/references/battle-talks.md
(numbers and names only, no line of the game).

usage: battle_talks.py DISC.cue [--check] [EVENT...]     events in hex: their rows only, on the screen

OBSERVED (sources/fft_decomp include/fft/script.h, battle_script_run_scenario_conditions.c):
- an event during a battle moves nobody by itself. A unit is somewhere fixed only once the script put it
  there: WARP_UNIT, WALK_TO, ADD_UNIT (its ENTD tile). Otherwise it talks from the tile the fight left it on.
- FOCUS rewrites the next CAMERA so that it shows a unit, wherever it stands: the original pans from one
  speaker to the next.
- a battle's condition chains (ATTACK.OUT) say when each event runs: whose turn, whose HP, the victory.
"""
import json
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE / 'tools'))
import chapter_census as cc  # noqa: E402
import story_text  # noqa: E402

OUT = HERE.parents[1] / '.claude/skills/fft-battle-dialogues/references/battle-talks.md'
PARAM_LENGTHS = 0x801696bc                      # g_battle_script_condition_param_lengths (BATTLE.BIN)
FOCUS, WALK_TO, ADD_UNIT, WARP_UNIT = 0x1f, 0x28, 0x45, 0x5f
VARIABLE, HP_MOST, HP_PC_MOST, TURN, DEFEATED, AT_TILE, RUN = 1, 6, 8, 11, 22, 24, 25
NOT_STARTED = 0x1fd                             # event variable: the battle has not begun


def chains(c, head):
    """{event: [(type, params)]}: what starts each event of that battle."""
    r, at, out = c.rows[head], cc.CONDITIONS - cc.ATTACK_BASE, {}
    size = c.bat[PARAM_LENGTHS - cc.BATTLE_BASE:][:64]
    word = lambda o: struct.unpack_from('<h', c.attack, o)[0]
    block = at + word(at + 2 * r['script'])
    for i in range(r['conditions']):
        o, chain = at + word(block + 2 * i), []
        while len(chain) < 40:
            op = word(o)
            args = [word(o + 2 + 2 * k) for k in range(size[op])]
            o += 2 + 2 * len(args)
            if op == RUN:
                out.setdefault(args[0], chain)
                break
            chain.append((op, args))
    return out


def before(chain):
    return any(op == VARIABLE and a == [NOT_STARTED, 1] for op, a in chain or [])


def when(chain, name):
    if before(chain):
        return 'before the battle'
    if chain is None:
        return 'called by another event'
    out = []
    for op, a in chain:
        if op == TURN:
            out.append("%s's turn" % name(a[0]))
        elif op == HP_PC_MOST:
            out.append('%s at %d %% HP or less' % (name(a[0]), a[1]))
        elif op == HP_MOST:
            out.append('%s KO' % name(a[0]) if a[1] == 0 else '%s at %d HP or less' % (name(a[0]), a[1]))
        elif op == DEFEATED:
            out.append('every enemy beaten')
        elif op == AT_TILE:
            out.append('%s on tile %d,%d' % (name(a[0]), a[1], a[2]))
    return ', '.join(out) or 'as soon as the one before is over'


def played():
    """{event: what the TI does with it} for the battles of manifest/encounters.json; Orbonne and Gariland have their
    own staging (campaign/FACE_TO_FACE.md)."""
    out = {0x005: 'one camera (FACE_TO_FACE.md)', 0x00b: 'VS', 0x006: 'in the game', 0x00c: 'in the game'}
    for e in json.loads((HERE / 'manifest/encounters.json').read_text())['encounters']:
        for s in e.get('script', ()):
            out[s['event']] = 'VS if off screen' if s.get('split') else 'before' if s['when'] == 'before' else 'one camera'
    return out


def talk(s):
    """Speakers in order, those the script placed before their first line, whether the camera follows a unit."""
    placed, said, fixed, focus = set(), {}, set(), False         # said: {unit: his first message}
    for op, a in s['ops']:
        if op in (WALK_TO, ADD_UNIT, WARP_UNIT):
            placed.add(cc.u16(a, 0))
        elif op == FOCUS:
            focus = True
        elif op == cc.MESSAGE:
            u = cc.u16(a, 4)
            if u and u not in said:
                said[u] = cc.u16(a, 2)
                if u in placed:
                    fixed.add(u)
    return said, fixed, focus


def main():
    c = cc.Census(sys.argv[1])
    ids = cc.identity_names()
    only = {int(x, 16) for x in sys.argv[2:] if x != '--check'}
    heads = {g['head']: g for g in c.groups()}
    text, count, ti, todo = {}, {}, played(), []
    for n in range(1, 5):
        j = json.loads((HERE / ('campaign/census/chapter-0%d.json' % n)).read_text())
        for b in j['story_battles'] + [x for x in j['optional'] if x.get('battle')]:
            head = int(b['scenario'], 16)
            why, told = chains(c, head), {}
            for e in heads[head]['events']:         # a generic unit's name is the one its lines give it
                for u, m in talk(c.scripts[e])[0].items():
                    try:
                        told.setdefault(u, story_text.message(c.evt, e, m - 1)[0])
                    except (ValueError, IndexError):
                        pass
            name = lambda u: told.get(u) or ids.get(u, 'unit 0x%02x' % u).replace('_', ' ')
            for e in heads[head]['events']:
                said, fixed, focus = talk(c.scripts[e])
                if not said:
                    continue
                chain = why.get(e)
                free = [u for u in said if u not in fixed]
                if before(chain):
                    verdict = 'start'
                elif not free:
                    verdict = 'script'
                elif len(said) == 1:
                    verdict = 'fight, alone'
                else:
                    verdict = '**fight**' if len(free) == len(said) else '**fight, partly**'
                count[verdict] = count.get(verdict, 0) + 1
                here = ti.get(e, '')
                if here == 'one camera' and verdict.startswith('**'):
                    here = '**VS missing**'
                    todo.append('%03X' % e)
                row = '| %03X | %03X %s | %s | %s | %s | %s | %s |' % (
                    e, head, b['map_name'], when(chain, name),
                    ', '.join(name(u) + (' (placed)' if u in fixed else '') for u in said),
                    'on a unit' if focus else 'set', verdict, here)
                text.setdefault(n, []).append(row)
                if e in only:
                    print(row)
    if only:
        return
    head = '| Event | Battle | When | Speakers | Camera | Positions | TI |\n|---|---|---|---|---|---|---|\n'
    out = ['# Dialogues on a battlefield: who decides where the speakers stand', '',
           'Written by `games/fft/tools/battle_talks.py DISC.cue` from the disc; do not edit by hand.', '',
           '- **fight**: nobody is placed by the script, two people or more talk: they may be at both ends of the map.',
           '- **fight, partly**: some are placed, the others stand where the fight left them.',
           '- fight, alone: one speaker, from his own tile: the camera goes to him.',
           '- script: every speaker is placed (WARP_UNIT, WALK_TO, ADD_UNIT) before his first line.',
           '- start: before the battle: the starting tiles, and the squad where the player deployed it (Ramza included).', '',
           'Totals: ' + ', '.join('%s %d' % (k, count[k]) for k in sorted(count)) + '.',
           'In the game without the split they need: %s.' % (', '.join(todo) or 'none'), '']
    for n in sorted(text):
        out += ['## Chapter %d' % n, '', head + '\n'.join(text[n]), '']
    body = '\n'.join(out)
    if '--check' in sys.argv:
        sys.exit(0 if OUT.read_text() == body else 'battle-talks.md is stale: run battle_talks.py')
    OUT.write_text(body)
    print('%s: %s; VS missing: %s' % (OUT.name, count, ', '.join(todo) or 'none'))


if __name__ == '__main__':
    main()
