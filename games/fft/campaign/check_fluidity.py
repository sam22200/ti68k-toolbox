#!/usr/bin/env python3
"""The battle's speed, held (user 2026-12-14): with the heaviest surface set the draw keeps
on Gariland, and without one, the battle must answer no more than 10 % slower than the
committed build it was measured on. What the player does over
and over must answer at once: the cursor over the tiles, a unit's plate (portrait and all),
the turn menu, the reach tiles, a walk, a turn, the AI's next unit. Only an effect's own
animation may lose frames. Read from RAM only, no picture.

The target is fluidity_baseline.json: both variants as the committed code played them
(2026-12-15, fix/fft-fluidity-check; the first target was the build before the surface
effects, 6a2b431, the parent of c10c113: the battle then matched it or beat it everywhere,
and the user made that speed the guard; the second, 22fa453's, was played on a worktree's
uncommitted changes, and no committed build reproduced it). A deliberate change of pace
writes it again from the build that makes it, built on committed code only:

    check_fluidity.py CORE CHAPTER SPEC --save-baseline fluidity_baseline.json [--accept-drift R]

refused when its numbers drift from the anchor beyond the tolerances below, unless the user
accepts it in words (R); every run and re-record is logged (baseline_history.py).

On the shipped packages on ti3ds-pc (real AMS, datasheet cycles), from Gariland's first
frame (ram-check's state), one common moment (Ramza's first menu, no layer), then two
variants, each in its own server, each held to the target:

  sans     Weather clear and Design "the map's own" (Gariland has none): no layer
  combo    the catalogue's costliest draw on Gariland (fx_worst.py: every set the engine can
           draw, the Settings that make it), among those a fixed Design makes and that install
           whole in the battle's heap hole: the one that "just passes"

The target is keyed by the combo's set (fx_worst.stale; the catalogue's key is kept beside it):
when another set is forced, the check says the target is STALE and
exits 3 without comparing the combo's pace (sans, which draws nothing, is still held).

The scenario, keys held HOLD frames (a human press):
  1. [ESC] out of the menu, the cursor up over the tiles
  2. [F4] from unit to unit towards the enemies: each plate whole within PLATE_MAX frames
  3. [F1] a quarter turn, then an arrow: the frames until the cursor moves (cursor after
     turn; the turn itself may be slow, the cursor may not), [F4] a unit; again
  4. [F4] back to Ramza, [SHIFT] (fft.c: [ENTER] on a unit opens its Status): the turn menu
     whole within MENU_MAX frames
  5. Move: the reach tiles within RING_MAX frames, the longest walk, the menu again, Wait;
     the frames from Wait's last [ENTER] to the next unit's plate (next unit)
  6. the AI plays two turns (Delita, a guest, then the next unit): each thinks within
     THINK_MAX frames, every picture drawn (fft.c AI_THINK_STEPS, check_ai_pause.c); each
     action's second picture counted from its first (attack start)

Work is found in RAM by its signature, checked on that side's pan state (pan_ok 1, a sane
window count, w >= 0x5000): a looser match once took a block of AMS's low RAM, and the old
build's menu and rings read None.

Fails on a limit above, and when a variant is slower than its target: another cursor path
(no common moment to compare), a later plate, menu, reach, cursor after a turn, next unit,
attack start or AI phase (more than SLOWER, 10 %, and at least JITTER, three frames: the
frames are whole numbers, and moving the code's bytes alone moves a short count by up to
three, see JITTER; an AI phase by kind, the longest
of each, when the rolls before Ramza's turn give another unit order; the quarter turn's own
length is not held: the user does not mind a slow turn), more walk game frames, or, over the
player's part, a rate more than FPS_LOWER (5 %) under the target's or over MAX_DROPPED_MORE
more dropped frames. ~3 min after packages.

    check_fluidity.py CORE.89g CHAPTER.89g SPEC.json [--baseline F | --save-baseline F]
                      [--accept-drift R] [--ram-cache DIR] [--keep DIR] [--shots]
"""
import argparse
import hashlib
import json
import struct
import sys
import threading
from pathlib import Path

HERE = Path(__file__).resolve().parent
FFT = HERE.parent
sys.path[:0] = [str(FFT / 'studio'), str(FFT / 'tools')]
import check_fx_limits as L
import baseline_history as H

MAP = 22                     # Gariland, the chapter's second battle
HOLD = 6                     # emulated frames a key is held (100 ms; ti3ds's tap is 3, and a
                             # 50 ms press can fall inside one long frame and be lost)
PLATE_MAX = 8                # emulated frames, as real-check (ti3ds_check.PLATE_MAX)
MENU_MAX = 12                # [SHIFT] from the map to the turn menu whole
RING_MAX = 16                # [ENTER] on Move to the reach tiles (ti3ds_check.RING_MAX)
THINK_MAX = 66               # emulated frames of an AI unit's THINK, its camera glide included:
                             # 68-76 at one step a frame (2026-12-14), 49-56 at AI_THINK_STEPS 4;
                             # 60 -> 66 (user 2026-12-16, "jamais caché"): the glide is a pan, which
                             # draws its first effect whatever the estimate (65 under the costliest set).
                             # Every picture drawn meanwhile: check_ai_pause.c (thinking_cadence)
FPS_LOWER = 0.95             # the player's part: its rate at least 95 % of the target's
MAX_DROPPED_MORE = 6         # the player's part, dropped frames over the target: over 30 builds
                             # none slower (22.5 to 23.0 fps) the combo dropped 10 to 16, on the
                             # code's layout alone; 3 failed the ones held to a low target
                             # (2026-12-27). FPS_LOWER is what catches a slower build.
SLOWER = 1.10                # a latency or an AI phase: at most 10 % over the target, and at
                             # least JITTER frames (the user, 2026-12-14: "pas une baisse de plus
                             # de 5 ou 10 %")
JITTER = 3                   # frames a short count moves when only the code's bytes move: nine
                             # layouts of one build (bytes of padding in Work, one data file,
                             # 2026-12-17) gave plates 3-6, menu 1-3, reach 8-10, a FACE 15-17,
                             # while fps and dropped frames held; one frame of slack failed two
                             # merges in a row on that noise. Over 30 frames, 10 % is the rule.
TOL = dict(fps=FPS_LOWER, frames=SLOWER, dropped=(1.0, MAX_DROPPED_MORE))   # the drift from the anchor
ARROWS = ('UP', 'RIGHT', 'DOWN', 'LEFT')


def heaviest(spec, hole):
    """(fx_opt, design, [effects], cost k, fx_worst.forced): the costliest draw a fixed Design
    makes on Gariland, among those that install whole in the battle's hole (fx_worst.py)."""
    import fx_worst
    f = fx_worst.forced(spec, 'g', 'cost', hole)
    return f['fx_opt'], f['design'], f['ids'], f['cost_k'], f


def options(emu, opt, design):
    if opt is None:                           # the build before the effects: no such options
        return
    emu.post('/mem?addr=%d' % emu.addr('fx_opt'), bytes([opt]))
    sc = emu.read('scenery')
    emu.post('/mem?addr=%d' % emu.addr('scenery'), bytes([(sc & 0x1F) | design << 5]))


def find_work(emu):
    """Work's address: the acting unit's plate, shown on one side, holds its number (1-based),
    HP, MP, level and maxima (Work.pan_fk); the shown flags are 0 or 1, that side's is 1, the
    menu's parts at most its count. Work is on the heap: a copy of the plate in AMS's low RAM
    passed the weaker test once (0x10ae, 2026-12-14), and every number read from it was noise.
    Tried on a few frames: right after a state load the plate may not be whole yet."""
    Lw = emu.L
    for _ in range(30):
        d = emu.mem(0, 0x40000)
        act = emu.read('act')
        u = [x for x in emu.snapshot()['units'] if x['i'] == act][0]
        key = struct.pack('>6H', act + 1, u['hp'], u['mp'], u['lv'], u['mhp'], u['mmp'])
        at = d.find(key)
        while at >= 0:
            for side in (0, 1):
                w = at - Lw['Work__pan_fk'] - 12 * side
                ok = d[w + Lw['Work__pan_ok']:w + Lw['Work__pan_ok'] + 2] if w >= 0x5000 else b'\x09\x09'
                if w >= 0x5000 and max(ok) < 2 and ok[side] == 1 and d[w + Lw['Work__hud_ok']] < 2 \
                        and d[w + Lw['Work__win_n']] <= d[w + Lw['Work__win_m']] <= 16:
                    return w
            at = d.find(key, at + 2)
        emu.frames(1)
    return None


class Run:
    """One variant's emulator, a frame at a time, a picture every 2 frames when shots is set."""

    def __init__(self, emu, shots):
        import ti3ds_fft as t3
        self.emu, self.t3, self.shots, self.n, self.work, self.keymap = emu, t3, shots, 0, None, {}
        self.M, self.A = t3._fftmem().MODES, t3._fftmem().AI
        self.walls = set()                    # the tiles the cursor cannot enter, met so far

    def frame(self, k=1):
        for _ in range(k):
            self.emu.frames(1)
            self.n += 1
            if self.shots and self.n % 2 == 0:
                (self.shots / ('%05d.png' % (self.n // 2))).write_bytes(self.emu.get_raw('/screen.png?scale=1'))

    def mode(self):
        return self.M[self.emu.read('mode')]

    def b(self, field, k=0):
        return self.emu.mem(self.work + self.emu.L['Work__' + field] + k, 1)[0]

    def plate_of(self, who):
        """The unit's plate whole on a side, the HUD complete."""
        e = self.emu
        if not self.b('hud_ok'):
            return False
        for side in (0, 1):
            fk = int.from_bytes(e.mem(self.work + e.L['Work__pan_fk'] + 12 * side, 2), 'big')
            if fk == who + 1 and self.b('pan_ok', side):
                return True
        return False

    def menu_whole(self):
        return self.mode() == 'MENU' and self.b('hud_ok') and self.b('win_n') == self.b('win_m') and \
            int.from_bytes(self.emu.mem(self.work + self.emu.L['Work__win_k'], 2), 'big') == self.t3.mode('MENU')

    def rings(self):
        e = self.emu
        y0, y1 = struct.unpack('>hh', e.mem(self.work + e.L['Work__ring_y0'], 4))
        return self.b('ring_style') & 1 and y0 < y1

    def cursor_unit(self):
        """The unit on the cursor's node (State.cursor_cell = Unit.cell: a tile can hold two
        levels), or None."""
        e, Lw = self.emu, self.emu.L
        cell, n = e.read('cursor_cell'), len(e.snapshot()['units'])
        units = e.mem(e.state + Lw['State__unit'], n * Lw['Unit'])
        on = [i for i in range(n) if units[i * Lw['Unit'] + Lw['Unit__cell']] == cell]
        return on[0] if on else None

    def press(self, key, until=None, cap=60):
        """Holds the key HOLD frames; frames from the press until `until()` (None: not met)."""
        self.emu.post('/hold?key=%s&down=1' % key)
        got = None
        for f in range(1, cap + 1):
            self.frame()
            if f == HOLD:
                self.emu.post('/hold?key=%s&down=0' % key)
            if got is None and until is not None and until():
                got = f
            if got is not None and f >= HOLD:
                break
        if f - HOLD < 2:                      # two frames up: the next press is a new edge
            self.frame(2 - max(f - HOLD, 0))
        return got

    def tap(self, key, after=HOLD):
        """Held HOLD frames, then released `after` frames: the next press is a new edge."""
        self.press(key, None, HOLD + after)

    def around(self, start, end, keymap):
        """The first arrow of the shortest way to `end` that crosses no tile known closed."""
        steps = {k: d for k, d in keymap.items() if d != (0, 0)}
        for k, d in list(steps.items()):      # an arrow not pressed yet: its opposite's step
            steps.setdefault(ARROWS[(ARROWS.index(k) + 2) % 4], (-d[0], -d[1]))
        first, queue = {start: None}, [start]
        for c in queue:
            for k, d in steps.items():
                n = (c[0] + d[0], c[1] + d[1])
                if n not in first and n not in self.walls and 0 <= n[0] < 32 and 0 <= n[1] < 32:
                    first[n] = first[c] or k
                    queue.append(n)
        return first.get(end)

    def goto(self, x, z, who=None):
        """The cursor to tile (x, z) with the arrows, whatever the view: each arrow's step is
        learnt per orientation the first time it is pressed. With who: the frames from the
        last press until that unit's plate is whole (None when not met). A tile nobody can enter
        stops the cursor (2027-01-02): it is learnt when met, and walked around."""
        keymap = self.keymap.setdefault(self.emu.read('rot'), {})
        lat = None
        for _ in range(60):
            cx, cz = self.emu.snapshot()['cursor']
            if (cx, cz) == (x, z):
                break
            want = ((x > cx) - (x < cx), (z > cz) - (z < cz))
            good = [k for k, d in keymap.items() if d != (0, 0) and (d[0] and d[0] == want[0] or d[1] and d[1] == want[1])]
            k = good[0] if good else next((k for k in ARROWS if k not in keymap), None)
            if self.walls:
                k = self.around((cx, cz), (x, z), keymap) or k
            if k is None:
                break                         # no arrow gets closer (an edge)
            lands = k in keymap and (cx + keymap[k][0], cz + keymap[k][1]) == (x, z)
            if lands and who is not None:
                lat = self.press(k, lambda: self.cursor_unit() == who and self.plate_of(who))
            else:
                self.tap(k)
            nx, nz = self.emu.snapshot()['cursor']
            if k not in keymap or keymap[k] == (0, 0):
                keymap[k] = (nx - cx, nz - cz)
            elif (nx, nz) == (cx, cz):
                self.walls.add((cx + keymap[k][0], cz + keymap[k][1]))
        if who is not None and lat is None and tuple(self.emu.snapshot()['cursor']) == (x, z):
            n = 0                             # reached by a learning press: wait from here (the
                                              # decoder's cursor is a tuple: never equal to a list)
            while not (self.cursor_unit() == who and self.plate_of(who)) and n < 60:
                self.frame(); n += 1
            lat = n if n < 60 else None
        return lat

    def unit_step(self, key='F4'):
        """[F4]: the cursor on the next unit; (unit, frames until its plate is whole)."""
        before = self.emu.snapshot()['cursor']
        state = {}

        def met():
            if self.emu.snapshot()['cursor'] == before:
                return False
            state['who'] = self.cursor_unit()
            return state['who'] is not None and self.plate_of(state['who'])
        f = self.press(key, met)
        return state.get('who'), f


def gariland(core, chapter, spec, cache):
    """(the packages' key, Gariland's start state): ram-check's walk, cached in cache under the
    same name (None, and a FAIL line, when the battle never starts)."""
    import ti3ds_fft as t3
    import ti3ds_ram
    key = hashlib.sha1(Path(core).read_bytes() + Path(chapter).read_bytes()).hexdigest()[:12]
    expected = ti3ds_ram.battles(json.loads(Path(spec).read_text()))
    idx = [p for _, p in expected].index('g')
    state = cache / ('ram-%s%s-%d.t3s' % (key, ti3ds_ram.SEED_TAG, idx))   # (the seeded walk's)
    if not state.exists():
        installed = cache / ('installed-%s.t3s' % key)
        if not installed.exists():
            t3.install(core, chapter, installed)
        starts, _, last = ti3ds_ram.walk(installed, expected[:idx + 1], cache, key + ti3ds_ram.SEED_TAG, seed=True)
        if len(starts) <= idx:
            print('FAIL Gariland never started (%d bytes free, largest block %d)' % (last['free'], last['max_block']))
            return key, None
    return key, state


def base_state(state, out, tag, opt, dest=None):
    """Ramza's first menu with no layer, saved as out; the longest walk's tile (dest when
    given: the target's own, so both builds walk the same path)."""
    import ti3ds_fft as t3
    emu = t3.Emu.start(state)
    try:
        emu.datasheet(True)
        assert emu.find_state() is not None, 'no battle State'
        options(emu, *opt)
        emu.watch_fft()
        emu.until('banner', 'eq', 0, max=900)
        for _ in range(1200):                 # the first menu the PLAYER drives (Delita is a guest)
            if emu.read('open_stage'):        # his first turn opens on the quarrel (map_cue.inc)
                emu.keys('ENTER', gap=4)
            elif emu.read('mode') == t3.mode('MENU') and emu.read('ai') == t3.ai('OFF'):
                break
            emu.frames(10)
        else:
            raise SystemExit('FAIL no player menu on Gariland')
        emu.frames(60)
        emu.post('/state/save?name=fluid-%s-menu' % tag)
        emu.save(out)
        if dest:
            return dest
        for _ in range(6):
            emu.keys('ENTER', gap=30)
            if emu.read('mode') == t3.mode('TARGET'):
                break
        emu.post('/state/save?name=fluid-%s-target' % tag)
        walks, act = {}, emu.read('act')
        for c in t3.WALK_CANDIDATES:              # ti3ds_fft.start_walk, from this build's state
            emu.post('/state/load?name=fluid-%s-target' % tag)
            for k in c.split():
                emu.keys(k, gap=12)
            emu.post('/keys', b'ENTER'); emu.post('/wait')
            if emu.read('mode') == t3.mode('WALK') or emu.until('mode', 'eq', t3.mode('WALK'), max=60).get('met'):
                f = emu.until('mode', 'ne', t3.mode('WALK'), max=2000)['frames']
                u = [x for x in emu.snapshot()['units'] if x['i'] == act][0]
                walks[(u['x'], u['z'])] = f
        if not walks:
            raise SystemExit('FAIL no candidate walk from Ramza\'s tile')
        return list(max(walks, key=walks.get))     # the longest walk's tile
    finally:
        emu.stop()


def play(state, name, opt, design, dest, image, m, shots, tag):
    """One variant: the scenario above; RAM numbers in m."""
    import ti3ds_fft as t3
    emu = t3.Emu.start(state)
    try:
        load = lambda: {k: emu.load()[k] for k in ('frames', 'fps', 'dropped', 'busy_max')}
        emu.datasheet(True)
        assert emu.find_state() is not None
        options(emu, opt, design)
        # Camera "actions only" (fft.h CAM_NO_MOVE, st.dbg's top bit), as the target was played
        emu.post('/mem?addr=%d' % emu.addr('dbg'), bytes([emu.read('dbg') | 0x80]))
        emu.watch_fft()
        emu.frames(120)                       # the layer draws its set on the new key
        emu.post('/state/save?name=fluid-%s-%s' % (tag, name))   # one folder for every server
        emu.post('/state/load?name=fluid-%s-%s' % (tag, name))
        emu.datasheet(True)                   # resets the load counters
        emu.frames(4)                         # a state load's first picture is not a game frame
        r = Run(emu, shots)
        me = m['unit'] = emu.read('act')
        r.frame(10)
        # (after the same 10 frames in every build: a search that had to wait a frame would
        # move the calculator's clock, and FFT's AI rolls from it)
        r.work = find_work(emu)
        if r.work is None:
            m['error'] = 'Work not found in RAM (the acting unit\'s plate)'
            return
        # 1-3. out of the menu, the cursor over the tiles to the enemies, two quarter turns
        r.tap('ESC', 10)
        m['browse_mode'] = r.mode()
        st0 = emu.snapshot()
        ramza = [u for u in st0['units'] if u['i'] == me][0]
        foes = sorted((abs(u['x'] - ramza['x']) + abs(u['z'] - ramza['z']), u['i'], u['x'], u['z'])
                      for u in st0['units'] if u['team'] == 'E' and u['hp'])
        m['plates'], m['turns'], m['cursor_after_turn'] = [], [], []
        for k in range(4):
            if k in (2, 3):
                rot = emu.read('rot')
                t0, f0 = emu.read('tick'), r.n
                r.press('F1', lambda: emu.read('rot') != rot and not emu.read('turn'), 180)
                m['turns'].append({'frames': r.n - f0, 'game_frames': (emu.read('tick') - t0) & 0xFF})
                # the cursor answering at once once the view stands: an arrow pressed the frame
                # the turn ends, the frames until the cursor is on another tile
                c0, lat = emu.read('cursor_cell'), None
                for i, key in enumerate(ARROWS):
                    lat = r.press(key, lambda: emu.read('cursor_cell') != c0)
                    if lat is not None:
                        r.tap(ARROWS[(i + 2) % 4])   # back: the rest of the run as before
                        break
                m['cursor_after_turn'].append(lat)
            _, who, x, z = foes[k % len(foes)]
            m['plates'].append((who, r.goto(x, z, who)))
        m['cursor_end'] = emu.snapshot()['cursor']
        # 4. back to Ramza: [SHIFT] (fft.c: [ENTER] on a unit opens its Status), his menu
        m['menu_frames'] = r.press('SHIFT', r.menu_whole)
        m['back_on_ramza'] = r.cursor_unit() == me
        # 5. Move, the walk, Wait
        m['ring_frames'] = r.press('ENTER', r.rings)
        r.goto(*dest)
        m['dest'], m['move_to'] = list(dest), emu.snapshot()['cursor']
        m['reach_tiles'] = emu.snapshot()['reach']
        r.tap('ENTER', 2)
        seen, ticks = False, []
        for _ in range(1200):
            r.frame(); md = r.mode(); seen = seen or md == 'WALK'
            if md == 'WALK':
                ticks.append(emu.read('tick'))
            if seen and md != 'WALK':
                break
        u = [x for x in emu.snapshot()['units'] if x['i'] == me][0]
        m['ramza_at'] = [u['x'], u['z']]
        m['walk_game_frames'] = (ticks[-1] - ticks[0]) % 256 if ticks else None
        n = 0
        while not r.menu_whole() and n < 60:
            r.frame(); n += 1
        m['menu_after_walk_frames'] = n
        r.tap('DOWN')
        r.tap('ENTER')
        m['wait_face'] = r.mode() == 'FACE'
        f_wait = r.n                          # the facing confirmed: the next unit's turn
        r.tap('ENTER', 2)
        m['load_player'] = load()             # the player's part: comparable with the target
        # 6. the AI: two turns, each phase's length; the frames from Wait's last [ENTER] until
        # the next unit's plate is whole, and from each attack's first frame until two game
        # frames of it are drawn (a module or a bank loaded there stalls the blow)
        phases, cur, t0, f0, done = [], None, 0, 0, []
        m['unit_change'], m['attack_start'], act0 = None, [], None
        for _ in range(60 * 40):
            md, ai, a = r.mode(), r.A[emu.read('ai')], emu.read('act')
            if m['unit_change'] is None and a != me and r.plate_of(a):
                m['unit_change'] = r.n - f_wait
            if act0 is not None and (emu.read('tick') - act0[1]) & 0xFF >= 2:
                m['attack_start'].append(r.n - act0[0]); act0 = None
            ph = (a, md, ai)
            if ph != cur:
                if md == 'ACT' and (cur is None or cur[1] != 'ACT'):
                    act0 = (r.n, emu.read('tick'))
                if cur is not None:
                    phases.append({'unit': cur[0], 'mode': cur[1], 'ai': cur[2], 'frames': r.n - f0,
                                   'game_frames': (emu.read('tick') - t0) & 0xFF})
                if a != me and a not in done:
                    done.append(a)
                team = [u['team'] for u in emu.snapshot()['units'] if u['i'] == a][0]
                if len(done) > 2 or (md == 'MENU' and ai == 'OFF' and a != me and team == 'P'):
                    break
                cur, t0, f0 = ph, emu.read('tick'), r.n
            r.frame()
        m['ai_order'] = done[:2]
        m['ai_phases'] = [p for p in phases if p['unit'] in done[:2] and p['frames'] > 2]   # not a passing mode
        m['think_frames'] = [p['frames'] for p in m['ai_phases'] if p['ai'] == 'THINK']
        m['load'] = load()
        m['layer'] = L.layer_state(emu, image) if image else None
        m['events'] = [e['text'] for e in emu.events() if e['text'].startswith(('AMS ', 'hardware protection'))]
        m['frames'] = r.n
    except Exception as e:                    # a dead server: reported, not a traceback per thread
        m['error'] = repr(e)
    finally:
        emu.stop()


def limits(n, v, think=True):
    f = []
    for who, fr in v['plates']:
        if fr is None or fr > PLATE_MAX:
            f.append('%s: unit %s\'s plate whole %s frames after the cursor landed, over %d' % (n, who, fr, PLATE_MAX))
    if not v['back_on_ramza']:
        f.append('%s: [SHIFT] never brought the cursor back to the acting unit' % n)
    if v['menu_frames'] is None or v['menu_frames'] > MENU_MAX:
        f.append('%s: the turn menu whole %s frames after [SHIFT], over %d' % (n, v['menu_frames'], MENU_MAX))
    if v['ring_frames'] is None or v['ring_frames'] > RING_MAX:
        f.append('%s: the reach tiles %s frames after Move, over %d' % (n, v['ring_frames'], RING_MAX))
    if v['ramza_at'] != v['dest']:
        f.append('%s: Ramza walked to %s, not to the longest walk\'s tile %s' % (n, v['ramza_at'], v['dest']))
    if not v['wait_face']:
        f.append('%s: Wait never opened the facing' % n)
    if len(v['ai_order']) < 2:
        f.append('%s: the AI played %d turn(s), 2 expected' % (n, len(v['ai_order'])))
    for t in v['think_frames'] if think else ():   # the old build half froze while thinking
        if t > THINK_MAX:
            f.append('%s: an AI unit thought %d frames (its camera glide included), over %d' % (n, t, THINK_MAX))
    return f


def errors(r):
    f = ['%s: %s' % (n, e) for n in r for e in r[n].get('events', [])]
    return f + ['%s: %s' % (n, r[n]['error']) for n in r if 'error' in r[n]]


def against(n, v, t):
    """Variant n against the target t (the build before the effects): no slower."""
    f = []
    slow = lambda a, b: a > max(b * SLOWER, b + JITTER)
    if list(v['ramza_at']) != list(t['ramza_at']) or list(v['cursor_end']) != list(t['cursor_end']):
        f.append('%s: the cursor ended on %s / Ramza on %s, the target %s / %s: a key press was lost?'
                 % (n, v['cursor_end'], v['ramza_at'], t['cursor_end'], t['ramza_at']))
    for (who, a), (_, b) in zip(v['plates'], t['plates']):
        if a is not None and b is not None and slow(a, b):
            f.append('%s: unit %d\'s plate whole %d frames after the cursor, the target %d' % (n, who, a, b))
    for k in ('menu_frames', 'ring_frames', 'menu_after_walk_frames'):
        if v[k] is None or t[k] is None or slow(v[k], t[k]):
            f.append('%s: %s %s, the target %s' % (n, k, v[k], t[k]))
    if list(v['ramza_at']) == list(t['ramza_at']) and (v['walk_game_frames'] is None
                                           or v['walk_game_frames'] > (t['walk_game_frames'] or 0) + 1):   # read a frame apart
        f.append('%s: the walk took %s game frames, the target %s' % (n, v['walk_game_frames'], t['walk_game_frames']))
    # A quarter turn's own length is not held (the user, 2026-12-14: the 3D turn may take what
    # its algorithm takes); the cursor answering right after it is (cursor_after_turn).
    if v['ai_order'] == t['ai_order'] and [(p['unit'], p['mode'], p['ai']) for p in v['ai_phases']] == \
            [(p['unit'], p['mode'], p['ai']) for p in t['ai_phases']]:
        for a, b in zip(v['ai_phases'], t['ai_phases']):
            if a['ai'] != 'GO' and slow(a['frames'], b['frames']):
                f.append('%s: unit %d %s.%s lasted %d frames, the target %d' % (n, a['unit'], a['mode'], a['ai'], a['frames'], b['frames']))
    else:
        # Another unit acted after Ramza (the AI's rolls before his turn differ between builds):
        # the phases whose length does not depend on the tile chosen, kind against kind, the
        # longest of each (the walk and the cursor's glide to the plan depend on the distance)
        kinds = lambda r, k: [p['frames'] for p in r['ai_phases'] if (p['mode'], p['ai']) == k]
        for k in (('BROWSE', 'THINK'), ('TARGET', 'MOVE'), ('AIM', 'AIM'), ('ACT', 'AIM'), ('FACE', 'FACE')):
            a, b = kinds(v, k), kinds(t, k)
            if a and b and slow(max(a), max(b)):
                f.append('%s: %s.%s lasted up to %d frames, the target %d (other units: %s, the target %s)'
                         % (n, k[0], k[1], max(a), max(b), v['ai_order'], t['ai_order']))
    for k, what in (('cursor_after_turn', 'the cursor moved %s frames after a quarter turn, the target %s'),
                    ('attack_start', 'an attack drew its second frame %s frames after it began, the target %s')):
        for a, b in zip(v.get(k) or [], t.get(k) or []):
            if a is None or (b is not None and slow(a, b)):
                f.append(n + ': ' + what % (a, b))
    if t.get('unit_change') is not None and (v['unit_change'] is None or slow(v['unit_change'], t['unit_change'])):
        f.append('%s: the next unit\'s plate %s frames after Wait, the target %s' % (n, v['unit_change'], t['unit_change']))
    lv, lt = v['load_player'], t['load_player']
    if lv['fps'] < lt['fps'] * FPS_LOWER:
        f.append('%s: the player\'s part at %.1f fps, the target %.1f (%d %% at most lost)' % (n, lv['fps'], lt['fps'], round(100 * (1 - FPS_LOWER))))
    if lv['dropped'] - lt['dropped'] > MAX_DROPPED_MORE:
        f.append('%s: %d dropped frames in the player\'s part, the target %d (%d more at most)'
                 % (n, lv['dropped'], lt['dropped'], MAX_DROPPED_MORE))
    return f


def rules(r, combo, target, against_target=True):
    f = errors(r)
    if f:
        return f
    s, c = r['sans'], r['combo']
    f += limits('sans', s) + limits('combo', c)
    if s['layer'] and s['layer']['kept']:
        f.append('sans: the layer keeps %s, none expected' % '+'.join(s['layer']['kept']))
    kept = (c['layer'] or {}).get('kept', [])
    if kept != combo[2]:
        f.append('combo: the layer keeps %s, the draw is %s: the check measures another set'
                 % ('+'.join(kept) or 'nothing', '+'.join(combo[2])))
    if not against_target:
        return f
    return f + against('sans', s, target['variants']['sans']) + against('combo', c, target['variants']['combo'])


def summary(n, v):
    if 'error' in v:
        return '%-5s error %s' % (n, v['error'])
    ph = ' '.join('u%d.%s.%s:%d' % (p['unit'], p['mode'], p['ai'], p['frames']) for p in v['ai_phases'])
    return ('%-5s %s\n      plates %s  turns %s  cursor after %s  menu %s  rings %s  walk %s game frames  menu again %s\n'
            '      next unit %s  attack start %s\n'
            '      AI %s  think %s frames\n      player %.1f fps %d dropped  all %.1f fps %d dropped  %dk max  %d frames'
            % (n, '+'.join((v['layer'] or {}).get('kept', [])) or 'no layer',
               ' '.join('u%s:%s' % p for p in v['plates']), [t['frames'] for t in v['turns']], v.get('cursor_after_turn'),
               v['menu_frames'], v['ring_frames'], v['walk_game_frames'], v['menu_after_walk_frames'],
               v.get('unit_change'), v.get('attack_start'),
               ph, v['think_frames'], v['load_player']['fps'], v['load_player']['dropped'], v['load']['fps'], v['load']['dropped'], v['load']['busy_max'] // 1000, v['frames']))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('core'); ap.add_argument('chapter'); ap.add_argument('spec', type=Path)
    ap.add_argument('--ram-cache', type=Path, default=HERE / 'x/ram-check',
                    help='ram-check\'s states (reused when they match the packages)')
    ap.add_argument('--keep', type=Path, default=HERE / 'x/fluidity')
    ap.add_argument('--shots', action='store_true', help='a picture every 2 emulated frames in KEEP/<variant>/ (GIFs)')
    ap.add_argument('--baseline', type=Path, default=HERE / 'fluidity_baseline.json', help='the target')
    ap.add_argument('--save-baseline', type=Path, help='play the scenario on this build and write its speed as the target')
    ap.add_argument('--accept-drift', metavar='REASON', help='with --save-baseline: the user accepts a target that '
                    'drifts from the anchor (baseline_history.py), in their words')
    a = ap.parse_args()
    import ti3ds_fft as t3
    a.keep.mkdir(parents=True, exist_ok=True)
    a.ram_cache.mkdir(parents=True, exist_ok=True)
    key, state = gariland(a.core, a.chapter, a.spec, a.ram_cache)
    if state is None:
        return 1
    base = a.keep / 'menu-base.t3s'
    # the walk's tile stays the one the target was played with (another walk is another run)
    target = json.loads(a.baseline.read_text()) if a.baseline.exists() else {}
    probe = t3.Emu.start(str(state))         # the heap hole the layer is installed in
    try:
        probe.find_state()
        hole = __import__('fx_worst').hole(probe)
    finally:
        probe.stop()
    combo = heaviest(a.spec, hole)
    dest = base_state(str(state), base, key[:8], (1 | 1 << 6, 1), target.get('walk_to'))
    image = L.surf_image_bytes()
    plan = {'sans': (1 | 1 << 6, 1), 'combo': combo[:2]}
    res = {n: {} for n in plan}
    shots = {}
    for n in plan:
        shots[n] = None
        if a.shots:
            shots[n] = a.keep / n
            shots[n].mkdir(exist_ok=True)
            for p in shots[n].glob('*.png'):
                p.unlink()
    th = [threading.Thread(target=play, args=(str(base), n, o, d, dest, image, res[n], shots[n], key[:8])) for n, (o, d) in plan.items()]
    for t in th:
        t.start()
    for t in th:
        t.join()
    for n, v in res.items():
        print(summary(n, v))
    if a.save_baseline:                       # this build's speed becomes the target
        fails = errors(res) or rules(res, combo, None, against_target=False)
        for f in fails:
            print('FAIL', f)
        if fails:
            return 1
        new = dict(variants=res, walk_to=dest, hold=HOLD, map=MAP, core=key, catalogue=combo[4]['key'],
                   effects=combo[2], cost_k=combo[3], settable=combo[4]['settable'], hole=hole)
        if not H.record('fluidity', new, target, key, TOL, a.accept_drift):
            return 1
        a.save_baseline.write_text(json.dumps(new, indent=1) + '\n')
        print('fluidity: target written to %s' % a.save_baseline)
        return 0
    if target.get('hold') != HOLD or target.get('map') != MAP:
        print('FAIL the target was played with another scenario (hold %s, map %s): save it again' % (target.get('hold'), target.get('map')))
        return 1
    import fx_worst
    old = fx_worst.stale(target, combo[4], 'fluidity target')
    fails = rules(res, combo, target, against_target=not old)
    if old:                                   # the combo measured another draw: sans alone is held
        fails += against('sans', res['sans'], target['variants']['sans'])
    (a.keep / 'result.json').write_text(json.dumps(dict(map=MAP, walk_to=dest, hold=HOLD, combo=dict(
        fx_opt=combo[0], design=combo[1], effects=combo[2], cost_k=combo[3], catalogue=combo[4]['key'],
        worst=combo[4]['worst'], hole=hole), target=target, variants=res), indent=1) + '\n')
    for f in fails:
        print('FAIL', f)
    print('fluidity: Gariland with %s (%dk of %dk; every draw\'s costliest %s, %dk): %s'
          % ('+'.join(combo[2]), combo[3], __import__('fxpick').LIMIT_K, '+'.join(combo[4]['worst']['ids']),
             combo[4]['worst']['cost_k'], 'no more than 10 % slower than the target build' if not fails else '%d failure(s)' % len(fails)))
    H.log_check('fluidity', dict(variants=res), key, 'fail' if fails else 'stale' if old else 'ok', TOL)
    if old:
        print('STALE', old)
        return 1 if fails else 3
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
