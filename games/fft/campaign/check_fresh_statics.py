#!/usr/bin/env python3
"""FFT_FRESH_STATICS holds only where fftbat starts from its own image (fft.c, game_init).

The shipped fftbat drops game_init's resets: TIGCC's launcher decompresses the packed
program into a new handle at every launch, so its statics already hold their initial
values. That is true only if (1) every build given the flag is packed (`-pack`), and (2)
every static reset in that block is declared with the very value it is reset to (no
initializer: 0). Fails on either. Text only, well under a second.
"""
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
FFT = HERE.parent
fails = []

# (1) the flag rides on packed links only, and the shipped fftbat still carries it
make = (HERE / 'Makefile').read_text().splitlines()
for n, line in enumerate(make, 1):
    if '-DFFT_FRESH_STATICS' in line and not re.search(r'\s-pack\s+\S', line):
        fails.append(f'Makefile:{n}: FFT_FRESH_STATICS on a link without -pack')
if not any('-DFFT_FRESH_STATICS' in l and '-o fftbat' in l for l in make):
    fails.append('Makefile: the fftbat -pack link no longer carries FFT_FRESH_STATICS')

# (2) the block's resets against the declarations
src = (FFT / 'fft.c').read_text()
m = re.search(r'#ifndef FFT_FRESH_STATICS\n(.*?)#endif // FFT_FRESH_STATICS', src, re.S)
if not m:
    sys.exit('check_fresh_statics: the FFT_FRESH_STATICS block is gone from game_init')
block = re.sub(r'#ifndef __m68k__.*?#endif', '', m.group(1), flags=re.S)   # the PC's frees
block = re.sub(r'//[^\n]*', '', block)
macros = {}
for f in sorted(FFT.glob('*.inc')) + sorted(FFT.glob('*.h')) + [FFT / 'fft.c']:
    for name, body in re.findall(r'^#define (\w+)\(\)\s*\((.*)\)\s*$', f.read_text(), re.M):
        macros.setdefault(name, []).append(body)
resets = {}


def assign(stmt):
    parts = [p.strip() for p in stmt.split('=')]
    for name in parts[:-1]:
        resets[name] = parts[-1]


for stmt in re.split(r'[;\n]', block):
    stmt = stmt.strip()
    if not stmt or stmt.startswith('#'):
        continue
    if re.fullmatch(r'\w+\(\)', stmt):                      # SURF_RESET(): every variant's
        for body in macros.get(stmt[:-2], []):              # assignments
            for s in body.split(','):
                assign(s)
        continue
    mm = re.fullmatch(r'memset\((\w+),\s*0,\s*sizeof (\w+)\)', stmt)
    if mm and mm.group(1) == mm.group(2):
        resets[mm.group(1)] = '0'
        continue
    if '=' not in stmt or '(' in stmt:
        fails.append(f'game_init: a statement this check cannot read in the block: {stmt!r}')
        continue
    assign(stmt)

ZERO = {'0', 'RT_NULL'}
files = [FFT / 'fft.c'] + sorted(FFT.glob('*.inc')) + sorted(FFT.glob('*.h')) + \
        [FFT.parent.parent / 'runtime/core/rt_core.c']
decls = {}
for f in files:
    for line in f.read_text().splitlines():
        if not line or line[0] in ' \t#/' or line.startswith(('extern', 'typedef', 'return')):
            continue
        code = line.split('//')[0]
        for name in resets:
            d = re.search(r'(?:[\s*,]|\(\*)' + name + r'\)?\s*(\[[^\]]*\])?\s*(=\s*([^,;{]+))?\s*[,;]', code)
            if d and '(' not in code[:d.start()]:
                decls.setdefault(name, []).append((f.name, (d.group(3) or '0').strip()))
for name, value in sorted(resets.items()):
    found = decls.get(name)
    if not found:
        fails.append(f'{name}: reset to {value}, no file-scope declaration found')
        continue
    for where, init in found:
        if not (init == value or (init in ZERO and value in ZERO)):
            fails.append(f'{name} ({where}): declared {init}, reset to {value}: a packed launch '
                         'would not start from the reset value')
for f in fails:
    print('FAIL', f)
print(f'fresh-statics: {len(resets)} resets checked, {len(fails)} failures')
sys.exit(1 if fails else 0)
