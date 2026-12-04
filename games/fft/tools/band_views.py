#!/usr/bin/env python3
"""R4/R5 view -> banded R6/R7 (ZX0) or RA/RB (LZSA1): the colour planes cut into bands of
rows, each its own stream, with an index. RA/RB also pack the depth with LZSA1 (a rotation
decodes it whole: 833k -> 583k cycles for both maps' eight views, +6.3 KB); R8/R9, LZSA1
bands over a ZX0 depth, and R6/R7, ZX0 throughout, are converted to RA/RB in place
when the codec asked for is LZSA1 (tools/lzsa1_data.py: generated banks stay out of git).

Why: the R4 colour planes are raw so the engine can read them IN PLACE from the
archive -- `scene_rows` restores arbitrary bands and `ring_into_scene` reads three
words of a row -- and a whole-plane stream cannot serve either without a 2*SC_PLANE
pristine copy in RAM, which does not fit (measured: 16,160 wanted, 9,606 free, the
largest block 9,600). A band is an independent stream, so a row can be reached by
decoding one band into a small buffer. Measured on Gariland's four views: 32-row
bands pack to 38.9 % with ZX0, BETTER than the whole plane's 39.2 %, because a
band holds the light and dark rows of the same lines, which resemble each other.

Layout (the eight-byte R4 header is kept, so core_view_rows still reads the sizes):
  'R6','R7','RA','RB', u16 colours_raw, u16 mask, u16 depth,  -- the R4 header
  u16 packed, u16 band_rows, u16 off[bands+1],          -- then the band index
  streams..., mask, depth (ZX0 for R6/R7, LZSA1 for RA/RB)
`packed` counts from `band_rows` to the mask, so the mask and depth are still
found by walking from the header. `off` is relative to the first stream.
A band is band_rows light rows then the same dark rows; the last band is short.
An FC02 contour trailer is re-attached, since view 0 carries the contour art.
"""
import struct, subprocess, sys, tempfile, os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / 'lib'))
import zx0pack

LZSA = ROOT / 'tools' / 'bin' / 'lzsa'


def pack_block(data, codec):
    if codec == 'zx0':
        return zx0pack.pack(data)
    with tempfile.TemporaryDirectory() as d:
        src = os.path.join(d, 'b.bin'); open(src, 'wb').write(data)
        out = src + '.l1'
        subprocess.run([str(LZSA), '-f', '1', '-r', src, out], check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return open(out, 'rb').read()


# The tag carries the codec AND the row width: a build decodes one codec and
# reads one stride (games/fft/view_format.h).
BANDED = (b'R6', b'R7', b'RA', b'RB')   # zx0 narrow/wide, lzsa1 narrow/wide
LEGACY = (b'R8', b'R9')                 # lzsa1 bands over a zx0 depth


def unzx0(stream):
    with tempfile.TemporaryDirectory() as d:
        src = os.path.join(d, 'i'); dst = os.path.join(d, 'o')
        open(src, 'wb').write(stream)
        subprocess.run([zx0pack.DZX0, '-f', src, dst], check=True, capture_output=True)
        return open(dst, 'rb').read()


def with_tail(out, tail):
    if tail:
        n = len(out); off = (n + 1) & ~1
        out += bytes(off - n) + tail + b'FC02' + struct.pack('>3H', n, off, len(tail))
    assert len(out) <= 65512, 'view plus AMS trailer exceeds a variable'
    return out


def unband(bank):
    """A ZX0-banded R6/R7 view back to its raw R4/R5 form, its ZX0 depth kept."""
    colours, _, depth_len = struct.unpack_from('>3H', bank, 2)
    packed, band_rows = struct.unpack_from('>2H', bank, 8)
    stride = 44 if bank[1:2] == b'7' else 40
    rows = colours // (2 * stride); bands = -(-rows // band_rows)
    offs = struct.unpack_from('>%dH' % (bands + 1), bank, 12); base = 12 + 2 * (bands + 1)
    light, dark = bytearray(), bytearray()
    for k in range(bands):
        n = min(band_rows, rows - k * band_rows) * stride
        block = unzx0(bank[base + offs[k]:base + offs[k + 1]])
        assert len(block) == 2 * n, 'band size'
        light += block[:n]; dark += block[n:]
    return (b'R' + (b'5' if stride == 44 else b'4') + struct.pack('>3H', colours, 0, depth_len)
            + light + dark + bank[10 + packed:])


def band_view(bank, codec, band_rows=32):
    tag = bank[:2]
    if tag in BANDED and not (codec == 'lzsa1' and tag in (b'R6', b'R7')):
        return None                                 # already banded: the rule is idempotent
    tail = b''
    if bank[-10:-6] in (b'FC01', b'FC02'):
        original, offset, count = struct.unpack('>3H', bank[-6:])
        tail = bank[offset:offset + count]; bank = bank[:original]
    if tag in (b'R6', b'R7'):                       # ZX0 bands: back to raw, then LZSA1
        bank = unband(bank)
    if bank[:2] in LEGACY:                          # its depth repacked, the bands kept
        packed, = struct.unpack_from('>H', bank, 8)
        depth = unzx0(bank[10 + packed:])
        assert len(depth) == struct.unpack_from('>H', bank, 6)[0], 'depth size field'
        return with_tail(b'R' + bytes((ord('A') + (bank[1:2] == b'9'),)) + bank[2:10 + packed]
                         + pack_block(depth, 'lzsa1'), tail)
    assert bank[:2] in (b'R4', b'R5'), 'not a raw-colour view'
    stride = 44 if bank[1:2] == b'5' else 40
    colours, mask_len, depth_len = struct.unpack_from('>3H', bank, 2)
    assert mask_len == 0, 'the banded format carries no width mask'
    rows = colours // (2 * stride)
    plane = colours // 2
    light = bank[8:8 + plane]
    dark = bank[8 + plane:8 + colours]
    rest = bank[8 + colours:]                      # the ZX0 depth, mask already excluded
    if codec != 'zx0':
        rest = pack_block(unzx0(rest), codec)

    streams, offs = [], [0]
    for y in range(0, rows, band_rows):
        n = min(band_rows, rows - y)
        block = light[y * stride:(y + n) * stride] + dark[y * stride:(y + n) * stride]
        s = pack_block(block, codec)
        streams.append(s); offs.append(offs[-1] + len(s))
    index = struct.pack('>%dH' % len(offs), *offs)
    packed = 2 + len(index) + offs[-1]
    out = bytes((ord('R'), (ord('6') if codec == 'zx0' else ord('A')) + (stride == 44))) \
        + struct.pack('>3H', colours, 0, depth_len) \
        + struct.pack('>2H', packed, band_rows) + index + b''.join(streams) + rest
    return with_tail(out, tail)


if __name__ == '__main__':
    if len(sys.argv) < 4:
        sys.exit('usage: band_views.py zx0|lzsa1 [--rows N] in.bin out.bin')
    codec = sys.argv[1]; args = sys.argv[2:]; rows = 32
    if args[0] == '--rows':
        rows = int(args[1]); args = args[2:]
    src, dst = Path(args[0]), Path(args[1])
    data = src.read_bytes()
    out = band_view(data, codec, rows)
    if out is None:
        if src != dst: dst.write_bytes(data)
        print('%s already banded' % dst.name)
    else:
        dst.write_bytes(out)
        print('%s %d -> %d bytes (%.1f%%)' % (dst.name, len(data), len(out), 100 * len(out) / len(data)))
