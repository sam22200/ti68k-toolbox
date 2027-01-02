#!/usr/bin/env python3
"""Chapter 1's story on the calculator's own software, asserted in RAM (no screen, no log).

    ti3ds_story.py CORE.89g CHAPTER.89g [--keep DIR] [--states DIR]

The SHIPPED packages on ti3ds-pc (the real AMS, its VAT and archive), as the PSX QA of
2026-12-05 walked them: fftstory() from the installed pair, scenes skipped with [shift],
every battle won by setting State.end. Read on the way:

  Orbonne      Ramza's turn menu; [F4] looks around (B6); a charging unit's Act list opens
               (B3); Move spreads a reach (E1)
  the story    the save variables in the VAT (ffsave = the live progress, ffsave1 = slot 1,
               save_types.h's offsets): Orbonne's location; Academy (flow 1), and NO slot
               written before it -- the source proposes the save only then (D3); the
               deployment (flow 2) with a party; Gariland's title (flow 3); Gariland's battle;
               after it, Gariland's location on the world map; leaving it, the father's
               scene, Gariland again, then Mandalia

--states DIR keeps each moment as a .t3s (the 3DS verification set, ti-3ds bugs verify-push):
orbonne, ramza-menu, b3-charging, ramza-move, academy-save, deployment, gariland, worldmap.
Exit status 1 on the first moment that does not come, or comes wrong. ~2 min after the
install (cached in --keep, real-check's and ram-check's own key).
"""
import argparse
import hashlib
import struct
import sys
import time
from pathlib import Path

import ti3ds_fft as t3
from ti3ds_states import to_ramza_menu

KEYS = ('SHIFT', 'UP', 'ENTER', 'ALPHA', 'ENTER')   # ti3ds_ram.py's cycle: skip, place, confirm, results
RAM = 256 * 1024
HANDLES = 0x7FCE                                 # AMS: the handle table's pointer
ARCHIVED = 0x0200
LOC, N, MONEY, FLOW = 37, 36, 3110, 3114         # save_types.h: Save.loc, .n, .money, .flow
ORBONNE, GARILAND, MANDALIA = 19, 7, 25                        # Save.loc: FFT location + 1
STEPS = 400


def variable(emu, name):
    """A variable's bytes (RAM or archive), by its VAT entry; None when absent."""
    data = emu.mem(0, RAM)
    table = struct.unpack_from('>I', data, HANDLES)[0]
    key = name.encode().ljust(8, b'\0')
    o = data.find(key)
    while o >= 0:
        if not o & 1:
            flags, h = struct.unpack_from('>HH', data, o + 10)
            p = struct.unpack_from('>I', data, table + 4 * h)[0] if 0 < h < 4000 else 0
            if 0x100 <= p < RAM - 2 or (flags & ARCHIVED and p >= 0x200000):
                n = struct.unpack('>H', emu.mem(p, 2))[0]
                if 8 < n < 8192:
                    return emu.mem(p + 2, n)
        o = data.find(key, o + 1)
    return None


class Story:
    def __init__(self, states):
        self.states, self.fails, self.seen = states, [], []

    def check(self, ok, what):
        print(('ok    ' if ok else 'FAIL  ') + what, flush=True)
        if not ok:
            self.fails.append(what)
        return ok

    def keep(self, emu, name):
        if self.states:
            emu.save(self.states / f'{name}.t3s')


def orbonne(story, battle):
    """The first turn's keys, from Orbonne's first frame (a server of its own)."""
    emu = t3.Emu.start(battle)
    try:
        to_ramza_menu(emu)
        story.check(emu.read('mode') == t3.mode('MENU') and emu.read('act') == 0, "Orbonne: Ramza's turn menu")
        story.keep(emu, 'ramza-menu')
        emu.post('/state/save?name=story-menu')
        # held 6 frames (~100 ms, a finger's press): the API's 3-frame tap can fall inside one
        # game frame of the menu's first second and never be seen, whatever the build
        emu.post('/hold?key=F4&down=1'); emu.frames(6); emu.post('/hold?key=F4&down=0'); emu.frames(20)
        story.check(emu.read('mode') == t3.mode('BROWSE'), 'B6: [F4] from the turn menu looks around')
        emu.post('/state/load?name=story-menu')
        p = emu.addr('pending')                  # Ramza charging Fire (0x10) on a tile, as a mage would
        emu.post(f'/mem?addr={p}', bytes([0x00, 0x10, 4, 10, emu.read('cursor_cell'), 0, 0, 0]))
        cmd = emu.addr('unit') + emu.L['Unit__statuses']             # and Charging, as incantation.inc
        emu.post(f'/mem?addr={cmd}', bytes([emu.mem(cmd, 1)[0] & 0xF0 | 8]))   # sets it: the star (KCK_04)
        emu.frames(2)
        story.keep(emu, 'b3-charging')
        for key in ('DOWN', 'ENTER'):            # held, as F4 above: a tap was missed on some builds
            emu.post(f'/hold?key={key}&down=1'); emu.frames(6); emu.post(f'/hold?key={key}&down=0'); emu.frames(20)
        emu.frames(60)
        story.check(emu.read('mode') == t3.mode('ACTS'), "B3: a charging unit's Act list opens")
        emu.post('/state/load?name=story-menu')
        for _ in range(6):
            emu.keys('ENTER', gap=30)
            if emu.read('mode') == t3.mode('TARGET'):
                break
        emu.frames(40)
        reach = emu.mem(emu.addr('reach'), 256)
        story.check(emu.read('mode') == t3.mode('TARGET') and sum(r not in (0, 0xFF) for r in reach) > 0,
                    "E1: Move spreads Ramza's reach")
        story.keep(emu, 'ramza-move')
    finally:
        emu.stop()


def father(story, emu):
    """Leaving Gariland plays Ramza's father's death (event 00D) and comes back to Gariland; the
    next departure reaches Mandalia (worldmap.c story_door, the original's own order)."""
    def leave():
        emu.frames(300)
        for key, held in (('LEFT', 24), ('UP', 6)):       # the hand from Gariland to Mandalia
            emu.post(f'/hold?key={key}&down=1'); emu.frames(held); emu.post(f'/hold?key={key}&down=0'); emu.frames(4)
        emu.frames(60); emu.keys('ENTER', gap=30); emu.frames(900)

    def save():
        v = variable(emu, 'ffsave') or bytes(4096)
        return v[LOC], v[4] >> 3 & 1                      # the place, story flag 4
    leave()
    story.check(save() == (GARILAND, 0), f'leaving Gariland starts the scene, no journey yet {save()}')
    for _ in range(120):
        emu.keys('ENTER', gap=80)
        if save()[1]:
            break
    emu.frames(600)
    story.check(save() == (GARILAND, 1), f'the scene over: its flag, the map at Gariland {save()}')
    leave()
    story.check(save() == (MANDALIA, 1), f'the next departure reaches Mandalia {save()}')


def walk(story, installed, cache, key):
    emu = t3.Emu.start(installed)
    battles, ended, academy, prev = 0, True, None, None
    try:
        emu.post('/run?prog=fftstory&args='); emu.post('/wait'); emu.frames(240)
        for i in range(STEPS):
            emu.state = None
            if emu.find_state() is not None:
                if ended and emu.read('open_stage') == 0 and emu.read('banner') and emu.read('end') == 0:
                    battles += 1
                    if battles == 1:
                        story.check(variable(emu, 'ffsave1') is None, 'Orbonne starts, no slot saved yet')
                        state = cache / f'story-{key}-orbonne.t3s'
                        emu.save(state)
                        story.keep(emu, 'orbonne')
                        orbonne(story, state)
                    else:
                        live = variable(emu, 'ffsave') or bytes(4096)
                        story.check(live[FLOW] == 3, f"Gariland's battle starts after its title (flow {live[FLOW]})")
                        story.keep(emu, 'gariland')
                    emu.post(f'/mem?addr={emu.addr("end")}', bytes([1]))      # won: go on
                    ended = False
            else:
                ended = True
                live, slot = variable(emu, 'ffsave'), variable(emu, 'ffsave1')
                now = (live[FLOW], live[LOC], live[N]) if live else None
                if now != prev:
                    print(f'      step {i}: flow {now[0] if now else "-"} loc {now[1] if now else "-"} '
                          f'party {now[2] if now else "-"} slot1 {"yes" if slot else "no"}', flush=True)
                    story.seen.append(now)
                if live and live[FLOW] == 1 and not slot and story.states:
                    emu.save(story.states / 'academy-save.t3s')               # the prompt's last frame before it is answered
                if slot and academy is None:
                    academy = i
                    story.check(live is not None and live[FLOW] >= 1 and slot[FLOW] == 1 and slot[LOC] == ORBONNE,
                                f'D3: slot 1 first written at the Academy (flow {slot[FLOW]}, loc {slot[LOC]})')
                if live and live[FLOW] == 2 and (not prev or prev[0] != 2):
                    story.check(live[N] > 0, f'the deployment has a party ({live[N]} units)')
                    story.keep(emu, 'deployment')
                if battles == 2 and live and live[LOC] == GARILAND:
                    story.check(True, f'after Gariland: the world map at Gariland (loc {live[LOC]}, '
                                      f'{int.from_bytes(live[MONEY:MONEY + 4], "big")} gil)')
                    emu.frames(120)
                    story.keep(emu, 'worldmap')
                    father(story, emu)
                    return i
                prev = now
            emu.keys(KEYS[i % len(KEYS)], gap=30)
        story.check(False, f'the story stopped after {battles} battles, {STEPS} steps (last {prev})')
        return STEPS
    finally:
        emu.stop()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('core'); ap.add_argument('chapter')
    ap.add_argument('--keep', type=Path, default=Path('x/story-check'))
    ap.add_argument('--states', type=Path)
    a = ap.parse_args()
    t0 = time.time()
    a.keep.mkdir(parents=True, exist_ok=True)
    if a.states:
        a.states.mkdir(parents=True, exist_ok=True)
    key = hashlib.sha1(Path(a.core).read_bytes() + Path(a.chapter).read_bytes()).hexdigest()[:12]
    installed = a.keep / f'installed-{key}.t3s'
    if not installed.exists():
        t3.install(a.core, a.chapter, installed)
    story = Story(a.states)
    steps = walk(story, installed, a.keep, key)
    if story.seen and not any(s and s[0] == 1 for s in story.seen):
        story.check(False, 'the Academy (flow 1) never came')
    print(f'story: {steps} steps, {len(story.fails)} failures, {time.time() - t0:.0f} s')
    return 1 if story.fails else 0


if __name__ == '__main__':
    sys.exit(main())
