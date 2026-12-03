#!/usr/bin/env python3
"""Decode an EFFECT/Exxx.BIN sprite atlas from the local disc into a PNG.

The original's combat effects live in EFFECT/, 512 files, 401 of them non-empty.
291 are data from byte 0; the other 110 are MIPS overlays -- and **every one of
them carries a complete data file behind its code** (`data_base`). Holy (E015)
is an overlay of three native renderers whose sections start at 0x33e8, right
past its brightness tables. All 401 decode.

A data file opens with the little-endian u32 40 and a ten-entry u32 offset table.
Section 9 holds the pictures: 1028 bytes of palette, then an 8bpp image 128 or
256 wide -- byte 0x403 of that section says which.

  **The height is not fixed.** It is (len(section 9) - 1028) / 128, and it varies:
  Fire is 128x120, Fire 2 is 128x160, Fire 3 and 4 are 128x256. Assuming 256 --
  which the community rule of thumb implies for files of 34..70 KB -- silently
  drops every smaller effect, Fire among them.

Colour is PS1 BGR555 with the top bit as the semi-transparency flag:

  * palette index 0 is transparent, whatever colour it holds (here often 0xffff);
  * a raw value of 0x0000 is transparent;
  * **bit 15 set does not mean black.** It marks a colour the hardware blends,
    and these effects blend additively, so a dark flagged colour contributes
    almost nothing and shows the scenery through. Painting those opaque puts a
    black halo around every sprite, which is what a first pass at this did.

**There are two tables in BATTLE.BIN**, and together they answer "which file
does this ability play" without guessing from names:

  * `g_battle_effect_ability_ids` at 0x801b63f0 -- 492 s16, ability id to effect
    id, masked with 0x1ff, negative meaning the ability has no effect file;
  * `g_battle_effect_disc_entries` at 0x801b53e8 -- {sector, size} per effect id,
    which is what `battle_effect_load_lba_and_size` reads.

Resolving the sector back to a file name is the proof that the name convention
holds: ability 15 (Holy) -> effect 15 -> lba 61383 -> EFFECT/E015.BIN. The
14-byte ability record carries the element mask, not an effect id. Names:
https://ffhacktics.com/wiki/Effects

Usage:  effect_rip.py 16 17 18 --out DIR     (or --all)
"""
import argparse
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import core_audit  # noqa: E402
import extract  # noqa: E402

PALETTE_BYTES = 1028
WIDTH = 128
WIDE = 256                 # the palette section's wide_image flag


def data_base(raw):
    """File offset of the effect's data file, or None when the file holds none.

    291 files are data from byte 0. The rest are MIPS overlays -- and many of
    those carry a complete data file *after* their code: Holy (E015) draws
    through three native handlers (a ring mesh, a stack of rings and a 4x4
    textured grid, `fft_decomp` `src/effect/effect_e015_*`) and still ships its
    sections at 0x33e8, right past its brightness tables. Refusing anything
    whose first word is not 40 dropped every one of them.

    The header is the only landmark: `frame_data` is 40, because section 0
    follows the ten-word header, and the nine other offsets never decrease and
    stay inside what is left of the file. `sound_section` is 0 when the effect
    is silent, so a zero is skipped rather than failing the test.
    """
    for off in range(0, len(raw) - 40, 4):
        if struct.unpack_from('<I', raw, off)[0] != 40:
            continue
        rest = len(raw) - off
        o = struct.unpack_from('<10I', raw, off)
        if any(v >= rest for v in o):
            continue
        seen = [v for v in o if v]
        if seen != sorted(seen):
            continue
        if not o[9] or rest - o[9] < PALETTE_BYTES + WIDTH:
            continue
        return off
    return None


def atlas(raw):
    """(width, height, pixels, palette) of an effect file, or None when it is not data.

    The palette section is `clut primary, clut secondary, u8 image_size[3],
    u8 wide_image` and then the pixels (adamrt/fft_decomp,
    `include/fft/effect/effect_file.h`). **`wide_image` is not decoration**: it
    says 256-byte rows instead of 128, and 20 of the 291 effects set it. Read at
    128 they come out as a ribbon of 512 rows with every sprite cut in half.
    """
    base = data_base(raw)
    if base is None:
        return None                      # a MIPS routine with no data of its own
    raw = raw[base:]
    off = struct.unpack_from('<10I', raw, 0)
    if not off[9] or off[9] >= len(raw):
        return None
    sec = raw[off[9]:]
    if len(sec) < PALETTE_BYTES + WIDTH:
        return None
    width = WIDE if sec[0x403] else WIDTH
    height = (len(sec) - PALETTE_BYTES) // width
    # OFFSET 0, NOT 4. `battle_effect_init_palette` hands
    # `battle_map_load_palette_data` the section's own start, and the second
    # block is at `EFFECT_FILE_PALETTE_SECOND_BLOCK_OFFSET` = 0x200
    # (adamrt/fft_decomp). Read from 4 -- which this did until 2026-12-02 -- the
    # whole atlas is shifted by two palette entries and the two it loses are the
    # darkest: Flare's drop came out a solid white block instead of a white core
    # in a grey halo, 8 % of its pixels. Index 0 is the transparent one, and at
    # offset 0 there is exactly one zero in the palette where at offset 4 there
    # were two -- the signature of the shift.
    colours = struct.unpack_from('<256H', sec, 0)
    return width, height, sec[PALETTE_BYTES:PALETTE_BYTES + width * height], colours


def palettes(raw):
    """The effect's TWO palette blocks, 256 colours each, or None.

    `battle_effect_init_palette` loads them into `MAP_PALETTE_BANK_EFFECT` and
    `MAP_PALETTE_BANK_EFFECT_SECOND` (adamrt/fft_decomp), i.e. two VRAM rows of
    sixteen 16-colour CLUTs. A 4-bit part names its CLUT in its own flags word:
    `flags & 0xf` is the row, `flags & 0x10` picks the second block. An 8-bit
    part uses the whole block as one 256-colour CLUT.

    The blocks start at the section's offset 0 and 0x200
    (`EFFECT_FILE_PALETTE_SECOND_BLOCK_OFFSET`); index 0 is transparent.
    """
    base = data_base(raw)
    if base is None:
        return None
    raw = raw[base:]
    off = struct.unpack_from('<10I', raw, 0)
    if not off[9] or off[9] >= len(raw):
        return None
    sec = raw[off[9]:]
    if len(sec) < PALETTE_BYTES:
        return None
    return (struct.unpack_from('<256H', sec, 0),
            struct.unpack_from('<256H', sec, 0x200))


def animation(raw):
    """The frames of an effect: section 0 is the animation.

    An offset table of u16, then one record a frame. A 28-byte record carries the
    atlas cell at bytes 12..15 (u, v, width, height) and six signed 16-bit quad
    corners at 16..27 -- where to draw that cell. **The motion is in the corners**,
    written out frame by frame rather than stored as a curve: Ice walks its top
    edge 62, 58, 53, 49, 45, 40, 36, 32 while the bottom goes the other way, and
    the crystal grows.

    Styles differ. Cure centres its quads, so the corners are exactly half the
    cell. Fire anchors its quads near the base and steps its uv through a grid of
    40x40 cells, a sprite loop rather than a deformation. Ice does both.

    Records are not all 28 bytes -- Fire's table steps by 28, 52, 76 and 100 --
    so longer variants exist and are skipped here rather than guessed at.

    This reads only the single-polygon records, and three of their four corners.
    **Use `effect_anim.py` instead**: it reads the multi-polygon frames too, the
    script in section 1 (which cell, for how many 60 Hz ticks, moved by how much)
    and the cast in section 3, and it plays the result without the console.
    """
    if len(raw) < 40 or struct.unpack_from('<I', raw, 0)[0] != 40:
        return []
    off = struct.unpack_from('<10I', raw, 0)
    if not off[0] or not off[1] or off[1] <= off[0]:
        return []
    sec = raw[off[0]:off[1]]
    words = struct.unpack_from('<%dH' % (len(sec) // 2), sec, 0)
    starts = []
    for v in words[2:]:                  # words[0..1] head, then the offsets
        if v == 0 or v >= len(sec):
            break
        starts.append(v)
    out = []
    for i, a in enumerate(starts):
        b = starts[i + 1] if i + 1 < len(starts) else len(sec)
        if b - a != 28:
            continue                     # a longer, undecoded variant
        rec = sec[a:b]
        out.append(dict(u=rec[12], v=rec[13], w=rec[14], h=rec[15],
                        corners=struct.unpack_from('<6h', rec, 16)))
    return out


def rgba(colours, index):
    """One pixel as RGBA. Transparent where the hardware would not draw."""
    c = colours[index]
    if index == 0 or c == 0:
        return (0, 0, 0, 0)
    r, g, b = (c & 31) << 3, ((c >> 5) & 31) << 3, ((c >> 10) & 31) << 3
    # bit 15: blended, not opaque. Additive blending makes a dark one invisible,
    # so its alpha follows its brightness rather than being forced to 255.
    return (r, g, b, min(255, (r + g + b) // 2) if c >> 15 else 255)


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('ids', nargs='*', type=int, help='effect numbers, e.g. 16 17 18')
    ap.add_argument('--all', action='store_true', help='every effect that is data')
    ap.add_argument('--frames', action='store_true', help='print the frame list instead of writing PNGs')
    ap.add_argument('--all-frames', action='store_true', dest='all_frames', help='every record, not the first six')
    ap.add_argument('--out', type=Path, help='where the PNGs go; not needed with --frames')
    a = ap.parse_args()
    if not a.ids and not a.all:
        ap.error('give effect numbers or --all')
    if not a.frames and not a.out:
        ap.error('--out is required when writing PNGs')
    disc, files = extract.disc_files(str(core_audit.DEFAULT_DISC))
    if not a.frames:
        from PIL import Image
        a.out.mkdir(parents=True, exist_ok=True)
    ids = range(512) if a.all else a.ids
    data = code = empty = 0
    for n in ids:
        key = 'EFFECT/E%03d.BIN' % n
        if key not in files or files[key][1] == 0:
            empty += 1
            continue
        raw = disc.read(*files[key])
        if a.frames:
            fr = animation(raw)
            if not fr:
                code += 1          # a routine, or no decodable 28-byte record
                continue
            print('E%03d  %d frames' % (n, len(fr)))
            # Not fr[:6]. Six records is where three wrong versions of Stasis Sword came
            # from: its animation has 42 of them, and the choreography -- which cell, how
            # big, where, in what order -- is all in the ones that were never printed.
            for i, f in enumerate(fr if a.all_frames else fr[:6]):
                print('   %2d  cell (%3d,%3d) %dx%d  corners %s'
                      % (i, f['u'], f['v'], f['w'], f['h'], f['corners']))
            data += 1
            continue
        got = atlas(raw)
        if not got:
            code += 1
            continue
        w, h, pixels, colours = got
        im = Image.new('RGBA', (w, h))
        im.putdata([rgba(colours, p) for p in pixels])
        im.save(a.out / ('E%03d.png' % n))
        data += 1
        if not a.all:
            print('E%03d  %dx%d' % (n, w, h))
    print('%d %s, %d routines, %d empty%s'
          % (data, 'frame lists' if a.frames else 'atlases', code, empty,
             '' if a.frames else ' -> %s' % a.out))


if __name__ == '__main__':
    main()
