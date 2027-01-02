#!/usr/bin/env python3
"""The battle program's room, printed by every package build and by the guard
(campaign/RESIDENT_BUDGET.md "The report").

    resident_report.py link --log LOG -- TI-CC COMMAND...   # the fftbat link, then the report
    resident_report.py report [--log LOG] [--modules JSON] [--profiles DIR] [--top N]

`link` runs the shipped fftbat link with `-v --dump7 --dump8` added (ld-tigcc's statistics and
its last two dumps, into LOG), prints the compiler's warnings, then the report. It fails with
the report when ld-tigcc refuses the program ("Program size of N bytes exceeds maximum"): the
dumps are written before that check, so the report still names the largest functions of the
program that did not fit.

The report:
  - the resident: the program variable's size against ld-tigcc's own maximum (65,517 with
    its size word and tag), and its margin;
  - the module banks: data/modules.json (tools/module.py), each bank against BANK_BUDGET;
  - the execution zone (MOD_ZONE) against zone_baseline.json;
  - the largest C functions of the resident, with their calls per game frame in the profiles
    of `make resident-prof` (x/resident/prof-*.json: a walk, AI turns, a camera scroll),
    so a cold one is seen at a glance.
It exits 1 when a limit is crossed; under ALERT bytes of margin it says so and passes.
tools/placement.py reads the same files to propose what moves where.
"""
import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
CAMPAIGN = HERE.parent / 'campaign'
# The program variable's ceiling. ld-tigcc refuses a program whose file size passes
# MAX_TIOS_FILE_SIZE (formats/tios.h, 0xFFEA); its statistics print the variable's size, which
# is that plus the two size bytes and the type tag (export.c GetOutputFile) -- the same number
# ttpack then reads ("Last byte" - 600 + 1 in its -v output). 65,517 is tighter than the
# patched ttpack's 65,535 (RESIDENT_BUDGET.md "Raising the ceiling").
TAG = 3
LIMIT = 0xFFEA + TAG
STARTS = 65395          # the largest image seen to start on the calculator: 65,425 and over end in AMS's Memory error
ALERT = 512             # core_budget.py's resident alert line; a bank under it is said too
OBJ = 'native_battle.o'  # the C of the battle program; libraries and .s files are not placeable

STATS = re.compile(r'Program Variable Size:\s+(\d+) Bytes')
OVER = re.compile(r'Program size of (\d+) bytes exceeds maximum by (\d+)')
DIAG = re.compile(r'(In file included from |\s+from \S+:\d+|\S+: In function |\S+:\d+: (warning|error)|(Error|Warning): )')
HEX = re.compile(r'^0x([0-9A-F]{6}): (.*)$')
TOKEN = re.compile(r'<(\d)B:([^>]*)>|([0-9A-F]{2})')
REF = re.compile(r'^\s*([A-Za-z_][\w.$]*) ')
SECTION = re.compile(r'^(\S+) \.(text|rodata|data|bss)\.([A-Za-z_][\w.$]*)(?: end)?: \(local\)$')
LABEL = re.compile(r'^([A-Za-z_][\w.$]*):$')


class Sym:
    """One symbol of the final image: its offset and size (dump 8), its object and kind, and
    the names its bytes refer to (dump 7, where relocations still carry names)."""
    def __init__(self, name, off, obj, kind):
        self.name, self.off, self.obj, self.kind = name, off, obj, kind
        self.size, self.refs = 0, {}

    def __repr__(self):
        return '%s@%#x+%d' % (self.name, self.off, self.size)


def dumps(text):
    """{dump number: its lines}, for the numbered dumps of one ld-tigcc run."""
    out, cur = {}, None
    for line in text.split('\n'):
        if line.startswith('*** DUMP'):
            m = re.match(r'\*\*\* DUMP (\d+) \*\*\*$', line)
            cur = out.setdefault(int(m[1]), []) if m else None
            continue
        if cur is not None:
            cur.append(line)
    return out


def walk(lines):
    """[(name, object, kind, offset, [reference names])] in image order. A symbol is a
    section's own label (`obj .text.NAME: (local)`, which every C function has with
    -ffunction-sections) or a global label; its bytes run to the next one."""
    syms, cur, pending, obj = [], None, {}, ''
    for raw in lines:
        s = raw.strip()
        if s.startswith('Segment: ') or s.startswith('File: '):
            obj = Path(s.split(': ', 1)[1].split(' (')[0]).name
            continue
        m = HEX.match(s)
        if m:
            off = int(m[1], 16)
            for name, (o, kind) in pending.items():
                cur = [name, o, kind, off, []]
                syms.append(cur)
            pending = {}
            if cur is not None:
                for t in TOKEN.finditer(m[2]):
                    if t[1]:
                        r = REF.match(t[2])
                        if r and not r[1].startswith(('.L', 'L0')):
                            cur[4].append(r[1])
            continue
        m = SECTION.match(s)
        if m:
            if not s.endswith(' end: (local)'):        # (it names the global label before it)
                pending[m[3]] = (m[1], 'code' if m[2] == 'text' else 'data')
            continue
        m = LABEL.match(s)
        if m and not m[1].startswith(('L0', '.L')):
            pending.setdefault(m[1], (obj, None))
    return syms


def symbols(text):
    """{name: Sym} of the final image (dump 8), references from dump 7. None without dumps."""
    d = dumps(text)
    if 8 not in d:
        return None
    final = walk(d[8])
    out, order = {}, []
    for name, obj, kind, off, _ in final:
        if name in out:
            continue
        sym = Sym(name, off, obj, kind)
        out[name] = sym
        order.append(sym)
    order.sort(key=lambda s: s.off)
    end = max((s.off for s in order), default=0)
    for line in d[8]:                      # the image's end: the last byte any hex line holds
        m = HEX.match(line.strip())
        if m:
            n = sum(int(t[1][0]) if t[1] else 1 for t in TOKEN.finditer(m[2]))
            end = max(end, int(m[1], 16) + n)
    for a, b in zip(order, order[1:] + [None]):
        a.size = (b.off if b else end) - a.off
    for name, obj, kind, off, refs in walk(d.get(7, [])):
        if name in out:
            for r in refs:
                out[name].refs[r] = out[name].refs.get(r, 0) + 1
    # a global label with no section label of its own takes its kind from its section's
    for s in order:
        if s.kind is None:
            s.kind = 'code'
    return out


def functions(syms):
    """The placeable functions: the battle program's own C code, not libraries or asm."""
    return {n: s for n, s in syms.items() if s.kind == 'code' and s.obj == OBJ}


def callers(syms):
    """{name: {referrer: count}} over every symbol (code and data)."""
    out = {}
    for s in syms.values():
        for r, n in s.refs.items():
            out.setdefault(r, {})[s.name] = n
    return out


def profiles(folder):
    """[(mode, frames, {function: calls}, {function: cycles})] from `make resident-prof`
    (ti3ds_prof.py --json)."""
    out = []
    for p in sorted(Path(folder).glob('prof-*.json')):
        j = json.loads(p.read_text())
        if 'calls' in j:
            out.append((j.get('mode', p.stem), j['frames'], j['calls'], j.get('by', {})))
    return out


def per_frame(name, profs):
    """The most calls per game frame any profile saw, None without profiles."""
    if not profs:
        return None
    return max(p[2].get(name, 0) / max(p[1], 1) for p in profs)


def ran(name, profs):
    """Whether any profile spent a cycle in it: a function entered before the profile began
    (the battle's own loop, battle_runtime_main) runs without one call."""
    return any(p[3].get(name, 0) for p in profs)


def link_result(text):
    """(size, over): the program variable's bytes from ld-tigcc's statistics or its refusal."""
    m = OVER.search(text)
    if m:
        return int(m[1]) + TAG, int(m[2])
    m = STATS.search(text)
    return (int(m[1]), None) if m else (None, None)


def zone_lines(modules, baseline):
    z = modules.get('zone')
    if z is None:
        return []
    was = json.loads(Path(baseline).read_text())['MOD_ZONE'] if Path(baseline).exists() else None
    return ['  zone       MOD_ZONE %6d bytes%s' % (z, '' if was is None else '   (baseline %d%s)' % (
        was, ', %+d' % (z - was) if z != was else ''))]


def report(log, modules_path, prof_dir, top, baseline):
    """The report's lines and whether a limit is crossed."""
    lines, failed = [], False
    text = Path(log).read_text(errors='replace') if log and Path(log).exists() else ''
    size, over = link_result(text)
    lines.append('FFT battle program: resident and module banks (tools/resident_report.py)')
    if size is None:
        lines.append('  resident   unknown: no link log %s (make packages writes it)' % log)
    else:
        margin = STARTS - size
        mark = ('OVER by %d: ld-tigcc refuses it' % (size - LIMIT) if size > LIMIT else
                'OVER by %d: it links, and the battle never starts (AMS: Memory)' % -margin if margin < 0 else 'LOW' if margin < ALERT else '')
        lines.append('  resident   %6d of %d bytes   margin %6d   %s' % (size, STARTS, margin, mark))
        failed |= margin < 0
    modules = json.loads(Path(modules_path).read_text()) if modules_path and Path(modules_path).exists() else {}
    if modules:
        budget = modules['budget']
        names = {i['id']: i['name'] for i in modules['images']}
        lines.append('  banks      %d bytes each, contiguous id ranges (tools/module.py):' % budget)
        for k, b in enumerate(modules['banks']):
            margin = budget - b['bytes']
            mark = 'OVER by %d' % -margin if margin < 0 else 'LOW' if margin < ALERT else ''
            lines.append('    bank %d   ids %2d-%-2d  %6d   margin %6d   %s' % (
                k, b['first'], b['end'] - 1, b['bytes'], margin, mark))
            failed |= margin < 0
        lines += zone_lines(modules, baseline)
        if failed and any(b['bytes'] > budget for b in modules['banks']):
            lines.append('  -> tools/placement.py banks: the renumbering that makes them fit')
    syms = symbols(text) if text else None
    if syms:
        fns = functions(syms)
        profs = profiles(prof_dir)
        how = (', '.join('%s %d frames' % p[:2] for p in profs) if profs
               else 'none: make resident-prof')
        lines.append('  largest resident C functions (calls a game frame, most of any profile: %s):' % how)
        for s in sorted(fns.values(), key=lambda s: -s.size)[:top]:
            pf = per_frame(s.name, profs)
            freq = '' if pf is None else ('%8.2f' % pf if pf else ' running' if ran(s.name, profs) else '   never')
            lines.append('    %6d %s  %s' % (s.size, freq, s.name))
        total = sum(s.size for s in fns.values())
        lines.append('    (%d functions, %d bytes of C; %s)' % (len(fns), total,
                     'tools/placement.py functions: the cold ones and where they could go'))
    if size is not None and over is not None:
        lines.append('ld-tigcc refused the program, %d bytes over: move cold code into a module '
                     'image (tools/placement.py functions)' % over)
        failed = True
    return lines, failed


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('mode', choices=('link', 'report'))
    ap.add_argument('--log', default=str(CAMPAIGN / 'x/resident/fftbat.log'))
    ap.add_argument('--modules', default=str(CAMPAIGN / 'data/modules.json'))
    ap.add_argument('--profiles', default=str(CAMPAIGN / 'x/resident'))
    ap.add_argument('--baseline', default=str(CAMPAIGN / 'zone_baseline.json'))
    ap.add_argument('--top', type=int, default=12)
    argv = sys.argv[1:]
    cmd = argv[argv.index('--') + 1:] if '--' in argv else []
    a = ap.parse_args(argv[:len(argv) - len(cmd) - (1 if '--' in argv else 0)])
    rc = 0
    if a.mode == 'link':
        if not cmd:
            ap.error('link needs the ti-cc command after --')
        Path(a.log).parent.mkdir(parents=True, exist_ok=True)
        # stderr apart: written unbuffered, it would land in the middle of the dumps' lines
        p = subprocess.run(cmd + ['-v', '--dump7', '--dump8'], text=True, errors='replace',
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        Path(a.log).write_text(p.stdout + '\n*** STDERR ***\n' + p.stderr)
        for line in p.stderr.split('\n'):      # what the build printed without -v: its diagnostics
            if DIAG.match(line):
                print(line)
        rc = p.returncode
    lines, failed = report(a.log, a.modules, a.profiles, a.top, a.baseline)
    print('\n'.join(lines))
    if rc:
        print('link failed (exit %d), its whole output: %s' % (rc, a.log))
    return 1 if failed or rc else 0


if __name__ == '__main__':
    sys.exit(main())
