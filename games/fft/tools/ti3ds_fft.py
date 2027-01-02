#!/usr/bin/env python3
"""FFT on a headless ti3ds-pc: the shared client of the ti3ds_*.py scripts.

ti3ds-pc is TiEmu's core without a window, running the real AMS (VAT, heap, archive,
program size). This module prepares states with its command line (no HTTP at all), starts
servers on free ports, finds the battle State once and then measures INSIDE the emulator:
watched State fields and their events, run-until conditions (one request instead of one
per frame), load per game frame (State.tick is the frame byte), AMS heap margin, AMS errors.

    from ti3ds_fft import Emu
    emu = Emu.start(state_file)            # a server on a free port, the state loaded
    emu.watch_fft()                        # mode, act, abil, tick; tick = the frame byte
    emu.until('mode', 'eq', MODE['MENU'], max=4000)
    print(emu.load(), emu.heap(), emu.events())
"""
import json
import os
import socket
import struct
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.request
from pathlib import Path



def _fftmem():
    """fftmem, from TI3DS_FFT_DECODER's tree when set: an OLDER build's State has another
    layout, and that tree's fftmem.py (and state_layout.c) know it."""
    dec = os.environ.get('TI3DS_FFT_DECODER')
    if dec and dec not in sys.path:
        sys.path.insert(0, dec)
    import fftmem
    return fftmem

os.environ.setdefault('TI_TARGET', '3ds')
# The calculator's clock starts at a fixed date, not the PC's: FFT seeds its random numbers
# from it, so with the PC's clock the AI chose differently on every run (Gafgarion's action,
# then Ramza's reach) and a scenario or a pace baseline did not replay.
os.environ.setdefault('TI3DS_CLOCK', '1800000000')
HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
MAIN = Path(subprocess.run(['git', '-C', str(ROOT), 'worktree', 'list', '--porcelain'], text=True,
                           capture_output=True).stdout.split('\n')[0].split(' ', 1)[1])
# this tree's own build when there is one (patched, monitored), else the main checkout's
T3DS = next(p for p in (ROOT / 'tools/ti3ds/build/ti3ds-pc', MAIN / 'tools/ti3ds/build/ti3ds-pc') if p.exists())
IMAGE = MAIN / 'tools/tiemu/89t/.tiemu/images/TI89Titanium_OS.img'
HW3 = MAIN / 'tools/tiemu/89t/states/hw3/.tiemu/state.sav'     # HW3Patch installed (FFT needs it)


def cli(*args, check=True):
    """ti3ds-pc's command line: arguments run in order, no server, as fast as the host goes."""
    p = subprocess.run([str(T3DS), str(IMAGE), *map(str, args)], text=True, capture_output=True)
    if check and p.returncode:
        sys.exit(f'ti3ds-pc failed: {p.stdout[-800:]}{p.stderr[-800:]}')
    return p.stdout


def install(core, chapter, out):
    """A core + chapter-01 pair sent to the HW3Patch state, saved as a .t3s (~13 s)."""
    cli('--tiemu', HW3, '--send', core, '--send', chapter, '--save', out)
    return out


def story_to_battle(installed, out):
    """fftstory() from an installed state, ENTER every 40 frames through the title and the
    opening's beats until Orbonne's battle starts (State.open_stage 0, its banner up):
    driven by one byte of RAM, so it stops on the battle's first frames whatever the timing."""
    emu = Emu.start(installed)
    try:
        emu.post('/run?prog=fftstory&args='); emu.post('/wait'); emu.frames(240)
        for _ in range(400):
            if emu.state is None:
                emu.find_state()
            if emu.state is not None and emu.read('open_stage') == 0 and emu.read('banner'):
                break
            if emu.state is None or not emu.read('open_stage'):
                emu.keys('ENTER', gap=40); continue
            emu.keys('ENTER', gap=2)                      # a line: the battle may follow at once (no fade between)
            for _ in range(19):
                if not emu.read('open_stage'):
                    break
                emu.frames(2)
        else:
            sys.exit('story_to_battle: the battle never started')
        emu.save(out)
    finally:
        emu.stop()
    return out


def free_port():
    s = socket.socket()
    s.bind(('127.0.0.1', 0))
    port = s.getsockname()[1]
    s.close()
    return port


class Emu:
    root = None

    def __init__(self, port, proc=None):
        self.host = f'127.0.0.1:{port}'
        self.proc = proc
        os.environ['TI3DS_HOST'] = self.host
        fftmem = _fftmem()
        self.fftmem = fftmem
        self.battle = fftmem.Battle()           # once: it loads ti-mem and the layout
        self.L = self.battle.lay
        self.state = None

    @classmethod
    def start(cls, state_file=None, port=None, extra=()):
        port = port or free_port()
        args = [str(T3DS), str(IMAGE), *extra] + (['--load', str(state_file)] if state_file else []) + ['--serve', str(port)]
        # its own data folder: named states of two servers never overwrite each other
        root = tempfile.mkdtemp(prefix=f'ti3ds-{port}-')
        proc = subprocess.Popen(args, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                env={**os.environ, 'TI3DS_ROOT': root})
        for _ in range(100):
            try:
                urllib.request.urlopen(f'http://127.0.0.1:{port}/status', timeout=1).read()
                break
            except OSError:
                time.sleep(0.05)
        emu = cls(port, proc)
        emu.root = root
        return emu

    def stop(self):
        if self.proc:
            self.proc.terminate()
            self.proc.wait()

    # ---- HTTP ----
    def post(self, path, body=b''):
        r = urllib.request.Request(f'http://{self.host}{path}', data=body, method='POST')
        return json.loads(urllib.request.urlopen(r, timeout=600).read())

    def get(self, path):
        return json.loads(urllib.request.urlopen(f'http://{self.host}{path}', timeout=600).read())

    def get_raw(self, path):
        return urllib.request.urlopen(f'http://{self.host}{path}', timeout=60).read()

    def mem(self, addr, n):
        return urllib.request.urlopen(f'http://{self.host}/mem?addr={addr}&len={n}', timeout=60).read()

    def load_state(self, path):
        r = urllib.request.Request(f'http://{self.host}/state/load', data=Path(path).read_bytes(), method='POST')
        urllib.request.urlopen(r, timeout=60).read()
        self.state = None

    def save(self, path):
        """The machine now, as a .t3s file at `path`."""
        self.post('/state/save?name=snap')
        shutil.copyfile(os.path.join(self.root, 'states', 'snap.t3s'), path)

    def frames(self, n):
        return self.post(f'/frames?n={n}')

    def keys(self, *names, gap=8):
        for k in names:
            self.post('/keys', k.encode()); self.post('/wait'); self.frames(gap)

    # ---- the battle State ----
    def find_state(self):
        """The battle State's TI address (one 256 KB read), or None outside a battle."""
        self.state = self.battle.find(self.mem(0, 0x40000))
        return self.state

    def addr(self, field):
        return self.state + self.L['State__' + field]

    def read(self, field, n=1):
        b = self.mem(self.addr(field), n)
        return int.from_bytes(b, 'big')

    def snapshot(self):
        d = self.mem(0, 0x40000)
        return self.battle.decode(d, self.state)

    def watch_fft(self):
        """mode, act, abil, tick in the emulator (events on change); tick is the frame byte."""
        for name, n in (('mode', 1), ('act', 1), ('abil', 2), ('end', 1), ('banner', 1), ('ai', 1)):
            self.post(f'/watch?name={name}&addr={self.addr(name):x}&len={n}')
        self.post(f'/load?addr={self.addr("tick"):x}')

    def until(self, name=None, op='eq', value=0, max=600, event=None):
        q = f'/until?op={op}&value={value}&max={max}'
        if name:
            q += f'&name={name}'
        if event:
            q += '&event=' + urllib.request.quote(event)
        return self.post(q)

    # ---- measurement ----
    def load(self):
        return self.get('/load')

    def heap(self):
        return self.get('/heap')

    def events(self, since=0):
        return self.get(f'/events?since={since}')['events']

    def datasheet(self, on=True):
        return self.post(f'/datasheet?on={int(on)}')


# cursor keys from Ramza (Orbonne, Move open) to a tile; which ones are reachable depends on
# Gafgarion's first action, so callers try them in turn
WALK_CANDIDATES = ['UP UP UP UP RIGHT', 'UP UP RIGHT RIGHT', 'RIGHT RIGHT UP UP', 'UP UP UP RIGHT', 'UP UP UP UP',
                   'DOWN DOWN DOWN', 'LEFT LEFT LEFT', 'RIGHT RIGHT RIGHT', 'DOWN DOWN LEFT LEFT', 'UP UP LEFT LEFT',
                   'DOWN DOWN RIGHT RIGHT', 'LEFT LEFT UP UP', 'UP UP UP', 'RIGHT RIGHT', 'LEFT LEFT', 'DOWN DOWN']


def start_walk(emu, keys):
    """From a state saved as `target` (Move open): the cursor to a tile, ENTER; True once WALKing."""
    emu.post('/state/load?name=target')
    for k in keys.split():
        emu.keys(k, gap=12)
    emu.post('/keys', b'ENTER'); emu.post('/wait')
    walk = mode('WALK')
    return emu.read('mode') == walk or bool(emu.until('mode', 'eq', walk, max=60).get('met'))


def longest_walk(emu, candidates=None):
    """(emulated frames, keys) of the longest walk on offer from Move, its state saved as `target`."""
    emu.post('/state/save?name=target')
    best = None
    for cand in candidates or WALK_CANDIDATES:
        if not start_walk(emu, cand):
            continue
        n = emu.until('mode', 'ne', mode('WALK'), max=2000)['frames']
        if not best or n > best[0]:
            best = (n, cand)
    return best


def ai(name):
    return _fftmem().AI.index(name)


def mode(name):
    return _fftmem().MODES.index(name)
