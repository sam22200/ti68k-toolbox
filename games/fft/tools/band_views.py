#!/usr/bin/env python3
"""A battle view's bank -> the shipped RC/RD (LZSA1, by columns) or the ZX0 control R6/R7:
the colour planes cut into bands of 32 rows, each its own stream, with an index.

Why bands: a whole-plane stream needs a 2*SC_PLANE pristine copy in RAM, which does not fit
(measured: 16,160 wanted, 9,606 free); a band is reached by decoding it into a small buffer.

Why columns (2026-12-23): a scenery byte repeats downwards. Measured on the 34 views of nine
maps, whole files: 390,770 bytes by rows (RA/RB, 16-row bands), 292,115 by columns. The bytes
are turned back into rows by games/fft/view_columns.inc, which says what it costs.

Layout (the eight-byte R4 header is kept, so core_view_rows still reads the sizes):
  'R6','R7','RC','RD', u16 colours_raw, u16 0, u16 depth_raw,   -- the R4 header
  u16 packed, u16 band_rows, u16 off[bands+1],                  -- then the band index
  streams..., depth
`packed` counts from `band_rows` to the depth; `off` is relative to the first stream. The tag
carries the codec AND the row width: the second of a pair is the 44-byte rows.
- R6/R7: a band is its light rows then its dark ones; the depth is one ZX0 stream of
  extract.ragged_depth.
- RC/RD: a band is, for each byte column, its light bytes then its dark ones. The depth is
  u16 length of the first stream, then two LZSA1 streams:
    x0 of every row, w of every row, u16 length of the runs, the runs (for each word column:
    count, then first row and row count of each), planes 0 and 2;
    the masks 1 and 3.
  A plane is stored by word columns, each word XORed with the one above it in its run.
  depth_raw stays ragged_depth's size: what the engine rebuilds in vbuf.
Every former bank (R4/R5 raw, R6-R9, RA/RB) converts to RC/RD in place; generated banks stay out
of git. An FC02 contour trailer is re-attached, since view 0 carries the contour art.
usage: band_views.py zx0|lzsa1 in.bin out.bin
"""
import struct, subprocess, sys, tempfile, os
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / 'lib'))
import zx0pack

LZSA = ROOT / 'tools' / 'bin' / 'lzsa'
BAND_ROWS = 32                                  # fft.c BAND_SHIFT, view_format.h
WIDE = b'579BD'                                 # tags of the 44-byte rows


def lzsa1(data, *flags):
    with tempfile.TemporaryDirectory() as d:
        src = os.path.join(d, 'b.bin'); open(src, 'wb').write(data)
        out = src + '.l1'
        subprocess.run([str(LZSA), *flags, '-f', '1', '-r', src, out], check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return open(out, 'rb').read()


def unzx0(stream):
    with tempfile.TemporaryDirectory() as d:
        src = os.path.join(d, 'i'); dst = os.path.join(d, 'o')
        open(src, 'wb').write(stream)
        subprocess.run([zx0pack.DZX0, '-f', src, dst], check=True, capture_output=True)
        return open(dst, 'rb').read()


HEAD_ROWS = 64                                  # core_limits.h VIEW_HEAD


def with_head(bank, grey):
    """The bank with the HEAD_ROWS rows of greys (0 to 3, 320 wide) just above its window, raw: its
    light rows then its dark ones, their offset in word 2. Read in place, no RAM; no depth: a unit
    there is always drawn in front."""
    assert bank[:2] == b'RC' and bank[4:6] == b'\0\0' and bank[-10:-6] not in (b'FC01', b'FC02')
    rows = np.zeros((HEAD_ROWS, 320), np.uint8)
    n = min(HEAD_ROWS, len(grey))
    rows[HEAD_ROWS - n:] = grey[len(grey) - n:]
    bank += bytes(len(bank) & 1)
    return bank[:4] + struct.pack('>H', len(bank)) + bank[6:] + np.packbits(rows & 1, axis=1).tobytes() \
        + np.packbits(rows >> 1, axis=1).tobytes()


def with_tail(out, tail):
    if tail:
        n = len(out); off = (n + 1) & ~1
        out += bytes(off - n) + tail + b'FC02' + struct.pack('>3H', n, off, len(tail))
    assert len(out) <= 65512, 'view plus AMS trailer exceeds a variable'
    return out


def split_tail(bank):
    """(the view, its contour tail or nothing)"""
    if bank[-10:-6] not in (b'FC01', b'FC02'):
        return bank, b''
    original, offset, count = struct.unpack('>3H', bank[-6:])
    return bank[:original], bank[offset:offset + count]


def runs_of(covered):
    """For each word column: the (first row, row count) runs of the rows that cover it."""
    return [list(zip(e[::2], e[1::2])) for e in
            (np.flatnonzero(np.diff(np.r_[0, covered[:, c].astype(int), 0])).tolist()
             for c in range(0, covered.shape[1], 2))]


def covered_by(spans, stride):
    m = np.zeros((len(spans), stride), bool)
    for y, (x, w) in enumerate(spans):
        assert not (x | w) & 1, 'odd span'
        m[y, x:x + w] = True
    return m


def pack_depth(depth, rows, stride):
    """extract.ragged_depth's stream -> the RC/RD depth section."""
    import extract
    spans = [(depth[4 * y + 2], depth[4 * y + 3]) for y in range(rows)]
    planes = np.frombuffer(extract.unragged_depth(depth, rows, stride), np.uint8).reshape(4, rows, stride)
    columns = runs_of(covered_by(spans, stride))
    runs = b''.join(bytes([len(c)]) + b''.join(bytes((a, b - a)) for a, b in c) for c in columns)
    runs += bytes(len(runs) & 1)

    def turned(p):
        out = b''
        for c, col in enumerate(columns):
            for a, b in col:
                words = p[a:b, 2 * c:2 * c + 2].copy()
                words[1:] ^= p[a:b - 1, 2 * c:2 * c + 2]
                out += words.tobytes()
        return out
    head = bytes(x for x, _ in spans) + bytes(w for _, w in spans) + struct.pack('>H', len(runs)) + runs
    first = head + turned(planes[0]) + turned(planes[2])
    # view_columns.inc unpacks it in the scene's planes, whose end holds a word a row
    assert len(first) <= 2 * rows * stride - 2 * rows, 'depth stream larger than the scene planes'
    a = lzsa1(first)
    return struct.pack('>H', len(a)) + a + lzsa1(turned(planes[1]) + turned(planes[3]))


def unpack_depth(data, rows, stride):
    """The RC/RD depth section -> extract.ragged_depth's stream."""
    import extract
    n, = struct.unpack_from('>H', data)
    first, masks = lzsa1(data[2:2 + n], '-d'), lzsa1(data[2 + n:], '-d')
    spans = list(zip(first[:rows], first[rows:2 * rows])); plane = sum(first[rows:2 * rows])
    at = 2 * rows + 2 + struct.unpack_from('>H', first, 2 * rows)[0]
    columns = runs_of(covered_by(spans, stride))
    full = np.zeros((4, rows, stride), np.uint8)
    for k, src in enumerate((first[at:at + plane], masks[:plane], first[at + plane:], masks[plane:])):
        assert len(src) == plane, 'depth plane size'
        o = 0
        for c, col in enumerate(columns):
            for a, b in col:
                words = np.frombuffer(src, np.uint8, 2 * (b - a), o).reshape(-1, 2)
                full[k, a:b, 2 * c:2 * c + 2] = np.bitwise_xor.accumulate(words, axis=0)
                o += 2 * (b - a)
    return extract.ragged_depth(bytes(2 * rows * stride) + full.tobytes(), stride)


def read_view(bank):
    """Any view bank -> (row bytes, light and dark planes as one array [2, rows, row bytes], the
    raw ragged depth stream)."""
    bank, _ = split_tail(bank)
    tag = bank[1:2]
    assert bank[:1] == b'R' and tag and tag in b'456789ABCD', 'not a chapter view'
    stride = 44 if tag in WIDE else 40
    colours, mask, depth_len = struct.unpack_from('>3H', bank, 2)
    rows = colours // (2 * stride)
    if tag == b'C' and mask:
        bank = bank[:mask]                      # without its head (with_head)
    if tag in b'45':
        assert mask == 0, 'the banded format carries no width mask'
        planes = np.frombuffer(bank, np.uint8, colours, 8).reshape(2, rows, stride)
        rest = bank[8 + colours:]
    else:
        packed, band_rows = struct.unpack_from('>2H', bank, 8)
        bands = -(-rows // band_rows)
        offs = struct.unpack_from('>%dH' % (bands + 1), bank, 12); base = 12 + 2 * (bands + 1)
        parts = []
        for k in range(bands):
            n = min(band_rows, rows - k * band_rows)
            stream = bank[base + offs[k]:base + offs[k + 1]]
            block = unzx0(stream) if tag in b'67' else lzsa1(stream, '-d')
            assert len(block) == 2 * n * stride, 'band size'
            block = np.frombuffer(block, np.uint8)
            parts.append(block.reshape(stride, 2, n).transpose(1, 2, 0) if tag in b'CD'
                         else block.reshape(2, n, stride))
        planes = np.concatenate(parts, axis=1)
        rest = bank[10 + packed:]
    depth = unpack_depth(rest, rows, stride) if tag in b'CD' else \
        lzsa1(rest, '-d') if tag in b'AB' else unzx0(rest)
    assert len(depth) == depth_len, 'depth size field'
    return stride, planes, depth


def band_view(bank, codec):
    """The bank in this codec's format, or None when it is already."""
    if bank[:2] in ((b'R6', b'R7') if codec == 'zx0' else (b'RC', b'RD')):
        return None                                 # the rule is idempotent
    stride, planes, depth = read_view(bank)
    rows = planes.shape[1]
    streams, offs = [], [0]
    for y in range(0, rows, BAND_ROWS):
        band = planes[:, y:y + BAND_ROWS]
        s = zx0pack.pack(band.tobytes()) if codec == 'zx0' else lzsa1(band.transpose(2, 0, 1).tobytes())
        streams.append(s); offs.append(offs[-1] + len(s))
    index = struct.pack('>%dH' % len(offs), *offs)
    tag = (b'R7' if stride == 44 else b'R6') if codec == 'zx0' else (b'RD' if stride == 44 else b'RC')
    return with_tail(tag + struct.pack('>5H', 2 * rows * stride, 0, len(depth), 2 + len(index) + offs[-1], BAND_ROWS)
                     + index + b''.join(streams)
                     + (zx0pack.pack(depth) if codec == 'zx0' else pack_depth(depth, rows, stride)),
                     split_tail(bank)[1])


if __name__ == '__main__':
    if len(sys.argv) != 4 or sys.argv[1] not in ('zx0', 'lzsa1'):
        sys.exit('usage: band_views.py zx0|lzsa1 in.bin out.bin')
    codec, src, dst = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3])
    data = src.read_bytes()
    out = band_view(data, codec)
    if out is None:
        if src != dst: dst.write_bytes(data)
        print('%s already banded' % dst.name)
    else:
        dst.write_bytes(out)
        print('%s %d -> %d bytes (%.1f%%)' % (dst.name, len(data), len(out), 100 * len(out) / len(data)))
