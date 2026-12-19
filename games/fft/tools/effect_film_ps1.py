#!/usr/bin/env python3
"""Film the ORIGINAL playing an effect in a real battle, at Gariland.

THE SCALE OF AN EFFECT CANNOT BE JUDGED ON A BLACK BACKGROUND. `effect_anim.py`
draws the quads alone, which answers "what shape is it" and says nothing at all
about "how big is it next to a soldier" -- and that second question is the one
that decides `--scale`. Judging it from the decoded shape got Haste exported at
nearly twice the size the original plays it.

So this stages the ability on the PlayStation itself, the way
`effect_stage_set.py` does -- the skill set poked onto Ramza, all of it learned,
the MP held up every frame because the engine recomputes it -- drives the menu
to it, and saves the frames of the battle that follows. The unit in them is the
reference: whatever fraction of a soldier the effect covers there is the
fraction it must cover on the calculator.

    effect_film_ps1.py SET INDEX OUT [--frames 260] [--skip 0] [--poke ADDR=BYTE]

    0x0b 1  Fire 2        0x0c 0  Haste       0x0a 15 Holy
    0x0b 15 Flare         0x0c 12 Meteor      0x1d 0  Stasis Sword
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '../../../.claude/skills/ti-port-ps1/scripts'))
sys.path.insert(0, HERE)
import core_audit        # noqa: E402
import oracle            # noqa: E402
from psxrun import PSX   # noqa: E402

STATE = os.path.join(HERE, '../../../sources/fft_ps1/gariland_t1.state')


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('skill_set')
    ap.add_argument('index', type=int)
    ap.add_argument('out')
    ap.add_argument('--frames', type=int, default=260,
                    help='frames to save once the cast is ordered')
    ap.add_argument('--skip', type=int, default=0,
                    help='frames to run before saving starts (the wind-up)')
    ap.add_argument('--aim', default='LEFT:40 UP:40',
                    help="how the cursor leaves the caster to pick a target.\n"
                         " Gariland's roofs mask half an effect and a masked\n"
                         " effect cannot be judged, so this matters. A TALL\n"
                         " effect needs a target standing high with open sky\n"
                         " above it, not merely an unobstructed tile:\n"
                         "   LEFT:40 UP:40  a unit up on the roofs, nothing in\n"
                         "                  front and nothing overhead -- the\n"
                         "                  default, and the only one of five\n"
                         "                  tried that both casts AND shows the\n"
                         "                  whole of Holy's column\n"
                         "   DOWN:40        casts, but from down in the street:\n"
                         "                  a roof cuts the effect in half\n"
                         "   RIGHT:40       more lit pixels, the base cut\n"
                         " Most two-tile aims (UP:40, UP:40 UP:40, RIGHT:40 UP:40,\n"
                         " DOWN:40 DOWN:40) leave the valid targets and the cast\n"
                         " is simply cancelled, which films a menu. The tell is\n"
                         " that the screen never DIMS: a staged ability darkens\n"
                         " the picture, so a film whose minimum brightness never\n"
                         " drops is a film of a menu.")
    ap.add_argument('--poke', action='append', default=[], metavar='ADDR=BYTE',
                    help="a byte written into the PlayStation's RAM after the state\n"
                         " loads, repeatable. The Effects Studio widens a melee\n"
                         " monster technique's range (ABILITY_RANGE + 14 * id) so\n"
                         " the default aim reaches a target; nothing on the disc.")
    a = ap.parse_args()
    skill_set = int(a.skill_set, 0)
    os.makedirs(a.out, exist_ok=True)

    psx = PSX(str(core_audit.DEFAULT_DISC))
    psx.load(STATE)
    for p in a.poke:
        addr, val = p.split('=')
        psx.write(int(addr, 0), int(val, 0))
    unit = oracle.UNITS + oracle.UNIT_SIZE * oracle.ATTACKER
    psx.write(unit + 0x12, skill_set)
    for k in range(0x90, 0xb0):                  # every ability of the set learned
        psx.write(unit + k, 0xFF)
    psx.write(unit + 0x91, psx.read(unit + 0x91) | 0x08)

    def play(script):
        keys = oracle.taps(script)
        for f in range(len(keys) + 1):
            psx.write(unit + 0x2c, 99, 2)        # MP: recomputed from the stats, so held
            psx.write(unit + 0x2e, 99, 2)
            psx.pressed = keys[f] if f < len(keys) else 0
            psx.run()

    if skill_set >= 0xB0:                        # a monster set: Act lists its techniques
        play('DOWN:30 CIRCLE:40 ' + 'DOWN:20 ' * a.index + 'CIRCLE:80 CIRCLE:80 ' + a.aim + ' CIRCLE:60')
    else:
        play('DOWN:30 CIRCLE:40 DOWN:20 CIRCLE:80 ' + 'DOWN:20 ' * a.index
             + 'CIRCLE:80 CIRCLE:80 ' + a.aim + ' CIRCLE:60')
    play('CIRCLE:60 CIRCLE:60')                  # the OK? prompt, then execute

    for _ in range(a.skip):
        psx.pressed = 0
        psx.run()
    for i in range(a.frames):
        psx.pressed = 0
        psx.run()
        psx.image().convert('RGB').save(os.path.join(a.out, 'p%03d.png' % i))
    print('%d frames -> %s' % (a.frames, a.out))


main()
