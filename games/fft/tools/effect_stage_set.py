#!/usr/bin/env python3
"""Does the original DIM for this ability, and for how long -- for ANY skill set.

`effect_watch.py` measures exactly this, but only for the abilities
`oracle.SKILLS` knows: Gariland's own units carry Basic Skill and Item and
nothing else. Every ability whose effect is worth baking is somewhere else.

So this is effect_watch's measurement -- the mean screen brightness against its
own first frames, the dim being every frame under 60 % of it -- fed by
`capture_ability.py`'s staging: the skill set poked onto Ramza, all of it
learned (+0x90..+0xb0, wider than oracle.skill_setup writes), the MP held up
every frame because the engine recomputes it.

Two things make the answer wrong if they are skipped:

* **count from the EXECUTE tap.** The targeting raises an "Executing action.
  OK?" prompt and a second CIRCLE runs it. Frames measured across the prompt are
  a still bright screen and stretch the window;
* **the absolute second is not comparable to effect_watch's.** The walk, the
  camera and the distance to the target all change it -- Night Sword alone was
  measured at 1.07, 1.80, 1.83, 2.52 and 5.47 s. What this settles is the BIT:
  staged or not. A sword art bottoms out near 1 on a 53-bright screen; a plain
  action never leaves the fifties.

And the bit is not cosmetic. An ability the engine thinks is unstaged reserves
no dimming, so the frame believes it has room for the optional work, does it,
and then pays the dim anyway: measured on `battle-fx` with 13 actors, Lightning
Stab came to 262,165 mean / 425,094 peak unstaged against 196,547 / 351,846
staged -- for the same picture, checksum 619D either way.

    effect_stage_set.py SET INDEX [NAME]      e.g. 0x1d 1 "Split Punch"
"""
import sys
import os

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '../../../.claude/skills/ti-port-ps1/scripts'))
sys.path.insert(0, HERE)
import core_audit        # noqa: E402
import oracle            # noqa: E402
from psxrun import PSX   # noqa: E402

STATE = os.path.join(HERE, '../../../sources/fft_ps1/gariland_t1.state')


def main():
    skill_set, index = int(sys.argv[1], 0), int(sys.argv[2], 0)
    name = sys.argv[3] if len(sys.argv) > 3 else '%#04x/%d' % (skill_set, index)
    psx = PSX(str(core_audit.DEFAULT_DISC))
    psx.load(STATE)
    a = oracle.UNITS + oracle.UNIT_SIZE * oracle.ATTACKER
    psx.write(a + 0x12, skill_set)
    for k in range(0x90, 0xb0):
        psx.write(a + k, 0xFF)
    psx.write(a + 0x91, psx.read(a + 0x91) | 0x08)

    def play(script):
        keys = oracle.taps(script)
        for f in range(len(keys) + 1):
            psx.write(a + 0x2c, 99, 2)          # MP: recomputed from the stats, so held
            psx.write(a + 0x2e, 99, 2)
            psx.pressed = keys[f] if f < len(keys) else 0
            psx.run()

    play('DOWN:30 CIRCLE:40 DOWN:20 CIRCLE:80 ' + 'DOWN:20 ' * index
         + 'CIRCLE:80 CIRCLE:80 LEFT:40 CIRCLE:60')
    play('CIRCLE:60 CIRCLE:60')                 # the OK? prompt, then execute
    lum = []
    for _ in range(400):
        psx.pressed = 0
        psx.run()
        small = psx.image().convert('RGB').resize((80, 60)).convert('L')
        lum.append(sum(small.getdata()) / 4800.0)
    bright = sum(lum[:5]) / 5.0
    dark = [i for i, v in enumerate(lum) if v < bright * 0.6]
    if dark:
        n = dark[-1] - dark[0] + 1
        print('%-16s DIM frames %d..%d  %d frames  %.2f s  clair %.1f  min %.1f'
              % (name, dark[0], dark[-1], n, n / 60.0, bright, min(lum)))
    else:
        print('%-16s pas de dim  clair %.1f  min %.1f (%.0f %%)'
              % (name, bright, min(lum), 100.0 * min(lum) / bright))


main()
