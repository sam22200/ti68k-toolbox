#!/usr/bin/env python3
"""Where a battle frame's cycles go, on the SHIPPED build, per function: ti3ds-pc's profiler
(tools/ti3ds/src/profile.c) counts the cycles of every executed instruction address, and
the linker's own dump of fftbat (ld-tigcc --dump: every symbol at its offset in the
program image) turns the addresses into function names.

    ti3ds_prof.py CORE.89g CHAPTER.89g DUMP [--keep DIR] [--walk KEYS | --auto SECONDS] [--top 40] [--detail FN]

`make -C games/fft/campaign walk-prof` runs it on the packages it builds: the battle state
at Orbonne's start is prepared once per build and cached (as real-check does, same cache),
DUMP is the fftbat link line run again with `--dump` (x/prof/fftbat.dump). The program is
found in RAM by its own bytes (it is unpacked at a heap address), so no base is guessed.
Datasheet cycles are on: the counts are the real calculator's.

What is profiled: Ramza's first Move, WALK from its first frame to its last; with --auto N,
N emulated seconds of the AI playing both sides (real-check's pace scenario), which is where
a change to the per-frame unit work shows (PROF_ARGS="--auto 60" on walk-prof). The busy-wait for the next frame shows up as its own function (time the
calculator had to spare); everything else is the frame's work.
"""
import argparse
import bisect
import json
import re
import sys
from collections import defaultdict
from pathlib import Path

import ti3ds_fft as t3

ROMCALLS = t3.MAIN / 'tools/ti3ds/upstream/tiemu/misc/romcalls.txt'   # TiEmu's AMS ROM call names
OBJDUMP = t3.MAIN / 'tools/gcc4ti-bin/bin/m68k-coff-tigcc-objdump'

SECTION = re.compile(r'\.text\.([A-Za-z_][\w.]*): \(local\)$')
LABEL = re.compile(r'^([A-Za-z_][\w.$]*):( \(local\))?$')
HEX = re.compile(r'^0x([0-9A-F]{6}): (.*)$')


def parse_dump(path):
    """The last dump of ld-tigcc: (sorted [(offset, name)], image bytes, known-byte mask)."""
    text = Path(path).read_text(errors='replace').split('\n')
    start = max(i for i, l in enumerate(text) if l.startswith('*** DUMP'))
    syms, pending = [], []
    image, mask = bytearray(), bytearray()
    for line in text[start + 1:]:
        s = line.strip()
        m = HEX.match(s)
        if m:
            off = int(m.group(1), 16)
            for name in pending:
                syms.append((off, name))
            pending = []
            if len(image) < off:
                image.extend(b'\0' * (off - len(image))); mask.extend(b'\0' * (off - len(mask)))
            for tok in re.findall(r'<(\d)B:[^>]*>|([0-9A-F]{2})', m.group(2)):
                if tok[0]:
                    image.extend(b'\0' * int(tok[0])); mask.extend(b'\0' * int(tok[0]))
                else:
                    image.append(int(tok[1], 16)); mask.append(1)
            continue
        m = SECTION.search(s)
        if m:
            pending.append(m.group(1)); continue
        m = LABEL.match(s)
        if m and not m.group(2) and not s.startswith(('L0', '.L')):
            pending.append(m.group(1))
    # one name per offset: prefer the section's (static functions have no global label)
    best = {}
    for off, name in syms:
        best.setdefault(off, name)
    return sorted(best.items()), bytes(image), bytes(mask)


def locate(ram, image, mask, probes=8):
    """The program's address in RAM: windows of 24 known bytes found at one consistent base."""
    found = defaultdict(int)
    step = max(1, len(image) // (probes + 1))
    for k in range(1, probes + 1):
        off = k * step
        while off + 24 < len(image) and not all(mask[off:off + 24]):
            off += 2
        if off + 24 >= len(image):
            continue
        at = ram.find(image[off:off + 24])
        if at >= 0:
            found[at - off] += 1
    if not found:
        return None
    base, votes = max(found.items(), key=lambda kv: kv[1])
    return base if votes >= 2 else None


def rom_symbols(table):
    """AMS ROM calls as [(address, name)], from the jump table read in the emulator."""
    names = {}
    if ROMCALLS.exists():
        for line in ROMCALLS.read_text().split('\n'):
            if ':' in line:
                i, n = line.split(':', 1)
                names[int(i, 16)] = n.strip()
    ents = [(int.from_bytes(table[i * 4:i * 4 + 4], 'big'), names.get(i, f'romcall_{i:X}'))
            for i in range(len(table) // 4)]
    return sorted(e for e in ents if 0x200000 <= e[0] < 0xC00000)


def symbolize(prof, base, syms, size, roms=()):
    offs = [o for o, _ in syms]
    roffs = [o for o, _ in roms]
    out = defaultdict(int)
    for addr, cyc in prof['ram']:
        if base is not None and base <= addr < base + size:
            i = bisect.bisect_right(offs, addr - base) - 1
            out[syms[i][1] if i >= 0 else '?fftbat'] += cyc
        else:
            out[f'RAM {addr & ~0xFF:05X} (module/heap)'] += cyc
    for addr, cyc in prof['rom']:
        i = bisect.bisect_right(roffs, addr) - 1
        if i >= 0 and addr - roms[i][0] < 0x1000:
            out[f'ROM {roms[i][1]}'] += cyc
        else:
            out[f'ROM {addr & ~0xFFF:06X}'] += cyc
    if prof['other']:
        out['other'] += prof['other']
    return out


def entries(prof, base, syms):
    """{function: executions of its first instruction} = its calls (ti3ds-pc's "hits", none from
    an older server). resident_report.py reads them to tell a cold function from a hot one."""
    if base is None or 'hits' not in prof:
        return {}
    at = {base + o: n for o, n in syms}
    return {at[a]: h for a, h in prof['hits'] if a in at}


def detail(fn, prof, ram, base, syms, frames, top=25):
    """The function's hottest instructions, with the relocated code disassembled from RAM."""
    import subprocess, tempfile
    start = next((o for o, n in syms if n == fn), None)
    if start is None or base is None:
        print(f'{fn}: not found'); return
    end = next((o for o, n in syms if o > start), start + 0x400)
    hits = {a - base: c for a, c in prof['ram'] if base + start <= a < base + end}
    with tempfile.NamedTemporaryFile(suffix='.bin') as f:
        f.write(ram[base + start:base + end]); f.flush()
        dis = subprocess.run([str(OBJDUMP), '-D', '-b', 'binary', '-m', 'm68k', f.name],
                             capture_output=True, text=True).stdout
    lines = {}
    for l in dis.split('\n'):
        m = re.match(r'\s*([0-9a-f]+):\s+(.*)', l)
        if m:
            lines[start + int(m.group(1), 16)] = m.group(2)
    tot = sum(hits.values())
    print(f'\n{fn}: {end - start} bytes, {tot / max(frames, 1):,.0f} cycles/frame')
    for off in sorted(sorted(hits, key=lambda o: -hits[o])[:top]):
        print(f'  +{off - start:04x} {hits[off] / max(frames, 1):8,.0f}  {lines.get(off, "?")}')


def walk_profile(battle, keys):
    emu = t3.Emu.start(battle)
    try:
        emu.datasheet(True)
        emu.find_state(); emu.watch_fft()
        emu.until('banner', 'eq', 0, max=900)
        emu.until('act', 'eq', 0, max=8000)
        emu.until('mode', 'eq', t3.mode('MENU'), max=900)
        emu.frames(30)
        for _ in range(6):                                   # Move (the menu may still be opening)
            emu.keys('ENTER', gap=30)
            if emu.read('mode') == t3.mode('TARGET'):
                break
        else:
            sys.exit('Move never opened')
        best = t3.longest_walk(emu, [keys] if keys else None)
        if not best:
            sys.exit('no walk: none of the tiles tried is reachable')
        print(f'walk to {best[1]!r}: {best[0]} emulated frames')
        emu.post('/state/load?name=target')
        for k in best[1].split():
            emu.keys(k, gap=12)
        ram = emu.mem(0, 0x40000)
        jt = int.from_bytes(ram[0xC8:0xCC], 'big')
        table = emu.mem(jt, 4 * 1558)
        emu.post('/keys', b'ENTER'); emu.post('/wait')
        if emu.read('mode') != t3.mode('WALK') and not emu.until('mode', 'eq', t3.mode('WALK'), max=60).get('met'):
            sys.exit('no walk on the replay')
        tick0, f0 = emu.read('tick'), emu.get('/status')['frames']
        emu.post(f'/load?addr={emu.addr("tick"):x}')        # each frame's length, in 256 Hz ticks
        emu.post('/profile?on=1')
        emu.until('mode', 'ne', t3.mode('WALK'), max=2000)
        emu.post('/profile?on=0')
        frames = (emu.read('tick') - tick0) & 0xFF
        prof = emu.get('/profile')
        prof['seconds'] = (emu.get('/status')['frames'] - f0) / 60
        prof['ticks'] = emu.load().get('period_ticks', [])
        emu.post('/profile?free=1')
        return ram, prof, frames, table
    finally:
        emu.stop()


def auto_profile(battle, seconds):
    """The AI playing both sides for `seconds` emulated seconds (real-check's auto scenario)."""
    import struct
    emu = t3.Emu.start(battle)
    try:
        emu.datasheet(True)
        emu.find_state(); emu.watch_fft()
        st = emu.snapshot()
        bits = sum(1 << u['i'] for u in st['units'] if u['team'] == 'P')
        emu.post(f'/mem?addr={emu.addr("auto_units")}', struct.pack('>H', bits))
        ram = emu.mem(0, 0x40000)
        jt = int.from_bytes(ram[0xC8:0xCC], 'big')
        table = emu.mem(jt, 4 * 1558)
        tick0, f0, frames = emu.read('tick'), emu.get('/status')['frames'], 0
        emu.post(f'/load?addr={emu.addr("tick"):x}')
        emu.post('/profile?on=1')
        done = 0
        while done < 60 * seconds and not emu.read('end'):
            if emu.read('mode') == t3.mode('MENU') and emu.read('ai') == t3.ai('OFF'):
                emu.post(f'/mem?addr={emu.addr("ai")}', bytes([t3.ai('THINK')]))
                emu.post(f'/mem?addr={emu.addr("mode")}', bytes([t3.mode('BROWSE')]))
            t = emu.read('tick'); emu.frames(60); done += 60
            frames += (emu.read('tick') - t) & 0xFF
        emu.post('/profile?on=0')
        prof = emu.get('/profile')
        prof['seconds'] = (emu.get('/status')['frames'] - f0) / 60
        load = emu.load()
        prof['ticks'] = load.get('period_ticks', [])
        prof['load'] = {k: load.get(k) for k in ('frames', 'fps', 'busy_max', 'period_max', 'dropped', 'over_budget')}
        emu.post('/profile?free=1')
        ram = emu.mem(0, 0x40000)
        return ram, prof, frames, table
    finally:
        emu.stop()

IDLE_SEQ = (2, 2, 2, 1, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 4, 3, 3, 3, 3)


def scroll_profile(battle, keys):
    """Ramza's first menu, [ESC], then each `KEY:FRAMES` of `keys` held in turn (the cursor
    and the camera travel over the map): the cycles, and per unit on screen how many of its
    idle pose changes showed (Work.cover's composed pose key, read every emulated frame)."""
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'campaign'))
    from check_fluidity import find_work
    emu = t3.Emu.start(battle)
    try:
        emu.datasheet(True)
        emu.find_state(); emu.watch_fft()
        emu.until('banner', 'eq', 0, max=900)
        emu.until('act', 'eq', 0, max=8000)
        emu.until('mode', 'eq', t3.mode('MENU'), max=900)
        emu.frames(30)
        L = emu.L
        work = find_work(emu)
        if work is None:
            sys.exit('Work not found in RAM')
        emu.post('/hold?key=ESC&down=1'); emu.frames(4); emu.post('/hold?key=ESC&down=0'); emu.frames(20)
        n = len(emu.snapshot()['units'])
        cover = work + L['Work__cover']
        ram = emu.mem(0, 0x40000)
        jt = int.from_bytes(ram[0xC8:0xCC], 'big')
        table = emu.mem(jt, 4 * 1558)
        f0 = emu.get('/status')['frames']
        emu.post(f'/load?addr={emu.addr("tick"):x}')
        emu.post('/profile?on=1')
        stats = {i: [0, 0, 0] for i in range(n)}            # wanted, shown, game frames in view
        last, frames = None, 0
        for item in keys.split():
            key, hold = item.split(':')
            if key != 'WAIT':                                 # WAIT:N: nothing held, N frames
                emu.post(f'/hold?key={key}&down=1')
            for _ in range(int(hold)):
                emu.frames(1)
                tick = emu.read('tick')
                if last and tick == last[0]:
                    continue
                frames += ((tick - last[0]) & 0xFF) if last else 0
                cov = emu.mem(cover, n * L['Cover'])
                camx = int.from_bytes(emu.mem(emu.addr('camx'), 2), 'big', signed=True)
                camy = int.from_bytes(emu.mem(emu.addr('camy'), 2), 'big', signed=True)
                now = {}
                for i in range(n):
                    c = cov[i * L['Cover']:(i + 1) * L['Cover']]
                    x = int.from_bytes(c[L['Cover__x']:L['Cover__x'] + 2], 'big', signed=True) - camx
                    y = int.from_bytes(c[L['Cover__y']:L['Cover__y'] + 2], 'big', signed=True) - camy
                    now[i] = (c[L['Cover__bd']:L['Cover__bd'] + 2], 8 <= x <= 152 and 21 <= y <= 95
                              and c[L['Cover__bvalid']] in (3, 5))
                if last:
                    for i in range(n):
                        if not (now[i][1] and last[1][i][1]):
                            continue
                        for t in range(last[0] + 1, last[0] + 1 + ((tick - last[0]) & 0xFF)):
                            stats[i][0] += IDLE_SEQ[(t + 11 * i) & 31] != IDLE_SEQ[(t - 1 + 11 * i) & 31]
                        stats[i][1] += now[i][0] != last[1][i][0]
                        stats[i][2] += 1
                last = (tick, now)
            if key != 'WAIT':
                emu.post(f'/hold?key={key}&down=0')
        emu.post('/profile?on=0')
        prof = emu.get('/profile')
        prof['seconds'] = (emu.get('/status')['frames'] - f0) / 60
        load = emu.load()
        prof['ticks'] = load.get('period_ticks', [])
        prof['load'] = {k: load.get(k) for k in ('frames', 'fps', 'busy_max', 'period_max', 'dropped', 'over_budget')}
        prof['poses'] = stats
        emu.post('/profile?free=1')
        return ram, prof, frames, table
    finally:
        emu.stop()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('core'); ap.add_argument('chapter'); ap.add_argument('dump')
    ap.add_argument('--keep', type=Path, default=Path('x/ti3ds-check'))
    ap.add_argument('--walk', default='', help='cursor keys to the tile; default: the longest of ti3ds_fft.WALK_CANDIDATES')
    ap.add_argument('--auto', type=int, default=0, help='profile N seconds of the AI playing both sides instead of a walk')
    ap.add_argument('--scroll', default='', help="keys held in turn after [ESC], e.g. 'DOWN:40 RIGHT:40 WAIT:60': the camera's travel")
    ap.add_argument('--top', type=int, default=40)
    ap.add_argument('--json', type=Path)
    ap.add_argument('--detail', action='append', default=[], help='a function: its hottest instructions, disassembled')
    a = ap.parse_args()
    syms, image, mask = parse_dump(a.dump)
    import ti3ds_check
    a.keep.mkdir(parents=True, exist_ok=True)
    battle = ti3ds_check.prepare(a.core, a.chapter, a.keep)
    ram, prof, frames, table = (auto_profile(battle, a.auto) if a.auto else scroll_profile(battle, a.scroll)
                                if a.scroll else walk_profile(battle, a.walk))
    base = locate(ram, image, mask)
    by = symbolize(prof, base, syms, len(image), rom_symbols(table))
    calls = entries(prof, base, syms)
    total = prof['total']
    print(f'fftbat at {base:#07x}, {len(image)} bytes' if base is not None else 'fftbat NOT found in RAM')
    if prof.get('load'):
        print('load:', prof['load'])
    if prof.get('poses'):
        print('idle pose changes shown / wanted, game frames on screen, per unit:')
        for i, (w, sh, n) in prof['poses'].items():
            if n:
                print(f'  unit {i:2}: {sh:3} / {w:3}  ({n} frames)')
    print(f'{"auto" if a.auto else "scroll" if a.scroll else "walk"}: {prof["seconds"]:.2f} emulated s, {frames} game frames = {frames / prof["seconds"]:.1f} fps; '
          f'{total:,} cycles executed, {total / max(frames, 1):,.0f} per game frame')
    print('frame lengths in 256 Hz ticks (9 = 28.4 fps, 12 = 21.3 fps): '
          + ', '.join(f'{k}:{n}' for k, n in enumerate(prof['ticks']) if n))
    for name, cyc in sorted(by.items(), key=lambda kv: -kv[1])[:a.top]:
        n = f'  {calls[name] / max(frames, 1):7.2f} calls/frame' if name in calls else ''
        print(f'{cyc / total * 100:5.1f} %  {cyc / max(frames, 1):9,.0f}/frame  {name}{n}')
    sites = defaultdict(int)                                 # who sends the CPU into the ROM
    offs = [o for o, _ in syms]
    for addr, cyc in prof.get('sites', []):
        if base is not None and base <= addr < base + len(image):
            i = bisect.bisect_right(offs, addr - base) - 1
            sites[(syms[i][1] if i >= 0 else '?', addr - base - (syms[i][0] if i >= 0 else 0))] += cyc
        else:
            sites[(f'RAM {addr & ~0xFF:05X}', 0)] += cyc
    print('\nROM time by the RAM instruction that entered it:')
    for (fn, off), cyc in sorted(sites.items(), key=lambda kv: -kv[1])[:12]:
        print(f'{cyc / total * 100:5.1f} %  {cyc / max(frames, 1):9,.0f}/frame  {fn}+{off:04x}')
    for fn in a.detail:
        detail(fn, prof, ram, base, syms, frames)
    if a.json:
        a.json.write_text(json.dumps({'base': base, 'frames': frames, 'total': total, 'by': by,
                                      'mode': 'auto' if a.auto else 'scroll' if a.scroll else 'walk',
                                      'seconds': prof['seconds'], 'calls': calls}, indent=1))
    return 0


if __name__ == '__main__':
    sys.exit(main())
