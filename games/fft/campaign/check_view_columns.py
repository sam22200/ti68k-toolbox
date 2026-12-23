#!/usr/bin/env python3
"""The RC/RD views (tools/band_views.py): awkward made-up views packed, read back by the packer,
and turned back into rows by the engine's own view_columns.inc on the PC and the 68000
(test_view_columns.c). The shapes: gaps in a column, empty rows, full rows, both widths, a short
last band, streams that start on an odd address."""
import random
import re
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path[:0] = [str(HERE.parent / 'tools'), str(ROOT / 'lib')]
import band_views  # noqa: E402
import extract  # noqa: E402
import zx0pack  # noqa: E402

R = np.random.default_rng(9)
P = random.Random(9)


def made(rows, cols, spans):
    noise = lambda: np.where(R.random((rows, cols)) < .15, R.integers(0, 256, (rows, cols)), 0x55).astype(np.uint8)  # noqa: E731
    planes = [noise() for _ in range(6)]
    for y, (x, w) in enumerate(spans):
        for k in range(2, 6):
            keep = planes[k][y, x:x + w].copy(); planes[k][y] = 0; planes[k][y, x:x + w] = keep
        if w:
            planes[3][y, x] |= 1; planes[3][y, x + w - 1] |= 1
    return np.stack(planes).tobytes()


diamond = lambda n, c: [(max(0, c // 2 - y // 2 * 2 - 2), min(c, 2 * (y // 2 * 2 + 2))) if y < n // 2 else (0, c) if y == n // 2  # noqa: E731
                        else (min(c // 2 - 2, (y - n // 2) // 4 * 2), 4) for y in range(n)]
wild = lambda n, c: [(0, 0) if P.random() < .3 else (x := 2 * P.randrange(c // 2 - 4), 2 * P.randrange(1, (c - x) // 2)) for _ in range(n)]  # noqa: E731


def hashed(*parts):
    h = 0
    for b in b''.join(parts): h = ((h << 1 | h >> 15) & 0xFFFF) ^ b
    return h


cases, text = [], ''
for rows, cols, spans in ((100, 40, diamond(100, 40)), (97, 44, wild(97, 44)), (33, 40, wild(33, 40)), (64, 40, wild(64, 40))):
    raw = made(rows, cols, spans)
    depth = extract.ragged_depth(raw, cols)
    colours = raw[:2 * rows * cols]
    r4 = extract.view_bank(b'R5' if cols == 44 else b'R4', colours, b'', depth, row_bytes=cols)
    bank = band_views.band_view(r4, 'lzsa1')
    stride, planes, back = band_views.read_view(bank)
    assert (stride, planes.tobytes(), back) == (cols, colours, depth), 'the packer reads back another view'
    assert band_views.band_view(bank, 'lzsa1') is None
    assert extract.view_info(bank) == extract.view_info(r4)
    six = band_views.band_view(r4, 'zx0')                    # and from the other banded form
    assert band_views.band_view(six, 'lzsa1') == bank
    full = np.frombuffer(extract.unragged_depth(depth, rows, cols), np.uint8).reshape(4, rows, cols)
    at = [(depth[4 * y + 2], depth[4 * y + 3]) for y in range(rows)]
    want = hashed(b''.join(map(bytes, at)), b''.join(full[k, y, x:x + w].tobytes() for k in range(4) for y, (x, w) in enumerate(at)), colours)
    n = len(cases)
    cases.append('{ b%d, %d, %d, %dU }' % (n, len(depth), cols, want))
    text += 'static const u8 b%d[] __attribute__((aligned(2))) = {%s};\n' % (n, ','.join(map(str, bank)))
text += '#define NCASE %d\nstatic const struct { const u8 *bank; u16 depth, cols, hash; } cases[NCASE] = {\n%s };\n' % (len(cases), ',\n'.join(cases))

out = HERE / 'x/qa/view-columns'
out.mkdir(parents=True, exist_ok=True)
(out / 'cases.h').write_text(text)
source = (HERE.parent / 'base.inc').read_text()
(out / 'lzsa1.h').write_text(re.search(r'static u8 \*lzsa1_asm\(.*?\n}\n', source, re.S)[0])
run = lambda *a: subprocess.run(list(map(str, a)), cwd=out, check=True, capture_output=True, text=True).stdout  # noqa: E731
run('cc', '-std=gnu99', '-O1', '-g', '-w', '-fsanitize=address,undefined', '-fno-sanitize=alignment', '-I', out, '-o', 'pc', HERE / 'test_view_columns.c')
print(run(out / 'pc').strip())
run(ROOT / 'tools/bin/ti-cc', '-o', 'vcol', '-I' + str(out), HERE / 'test_view_columns.c', ROOT / 'lib/unpack68k.s')
values = re.findall(r'^value: (-?\d+)', run(ROOT / 'tools/bin/ti-cycles', '--max', 200, out / 'vcol.89z'), re.M)
assert values == [str(len(cases)), '0'], values
print('view columns: the same on the 68000')
