#!/usr/bin/env python3
"""Bake one decoded effect into the frames the TI draws.

Why baked and not per quad. The preview thresholds the BLENDED sum of the
effect's quads -- at Stasis Sword's peak frame, 68 of them overlapping -- and
stamping each quad separately gives a different, much lighter picture. The thing
that has to reach the calculator is therefore the composite, per displayed
frame, cropped to its own bounding box: three planes (light, dark, mask) and the
box's offset from the victim's feet.

What it costs is measured and printed, not assumed: raw bytes, ZX0 bytes, the
widest box, and the blit each frame asks for.

    effect_export.py 163 --keep 0,2,3,4,5,6,9,10 --out data/ffe163.bin
"""
import argparse
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(ROOT / '.claude/skills/ti-port-ps1/scripts'))
import effect_anim as A            # noqa: E402
import core_audit, extract         # noqa: E402

# Levels as the engine spells them: grey = light + 2 * dark, 0 is white.
WHITE, LIGHT, DARK, BLACK = 0, 1, 2, 3


def luminance(im):
    import numpy as np
    a = im.astype(np.int32)
    return (a[:, :, 0] * 77 + a[:, :, 1] * 151 + a[:, :, 2] * 28) >> 8


def dilate(m):
    o = m.copy()
    o[1:, :] |= m[:-1, :]; o[:-1, :] |= m[1:, :]
    o[:, 1:] |= m[:, :-1]; o[:, :-1] |= m[:, 1:]
    return o


def planes(level, drawn, rim, x0, y0, w, h):
    """light, dark, mask and RIM rows for one box.

    A set mask bit is TRANSPARENT, which is the frame record's own convention
    (`fft-assets` SKILL). The rim is kept as its own plane rather than baked
    black, because the outline has to take the opposite of whatever is under it:
    black over pale scenery, white over dark. Baked black it disappears on a
    dimmed map, which is exactly what the first build did.
    """
    stride = (w + 7) // 8
    out = [bytearray(stride * h) for _ in range(2)]
    rimp = bytearray(stride * h)
    # The mask starts ALL TRANSPARENT and is cleared where a pixel is drawn, so
    # the bits past `w` in the last byte stay transparent. Built the other way
    # round they read as opaque white and the effect came with a white bar down
    # its right-hand side.
    out.append(bytearray(b'\xff' * (stride * h)))
    for y in range(h):
        for x in range(w):
            bit = 0x80 >> (x & 7)
            o = y * stride + (x >> 3)
            if rim[y0 + y, x0 + x]:
                rimp[o] |= bit
                continue                   # le contour : dessine a l'execution
            if not drawn[y0 + y, x0 + x]:
                continue
            out[2][o] &= (0xff ^ bit)
            lv = int(level[y0 + y, x0 + x])
            if lv & 1:
                out[0][o] |= bit
            if lv & 2:
                out[1][o] |= bit
    out.append(rimp)
    return out


def main():
    import numpy as np
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('id', type=int)
    ap.add_argument('--keep', default=None)
    ap.add_argument('--halo', type=int, default=12)
    ap.add_argument('--factor', type=float, default=0.90)
    ap.add_argument('--map-centre', dest='centre', default=None)
    ap.add_argument('--out', type=Path, default=None)
    a = ap.parse_args()

    disc, files = extract.disc_files(str(core_audit.DEFAULT_DISC))
    raw = disc.read(*files['EFFECT/E%03d.BIN' % a.id])
    sec = A.sections(raw)
    fr, seqs, cs = A.frames(sec[0]), A.script(sec[1]), A.cast(sec[3])
    centre = [int(v) for v in a.centre.split(',')] if a.centre else None
    # The victim's feet are the origin: the renderer is handed a screen point and
    # every box is placed from it.
    feet = (A.TI_W // 2, A.TI_H // 2)
    ims = A.render(raw, fr, seqs, cs, (A.TI_W, A.TI_H), feet, A.TI_SCALE, sec, True,
                   effect_id=a.id, eye=True, centre=centre, keep=A.parse_keep(a.keep))
    if not ims:
        print('rien a exporter'); return 1
    first, last, _ = A.ti_window(ims, a.halo)
    shown = ims[::2][first:last + 1]

    vals = []
    for im in shown[::max(1, len(shown) // 12)]:
        l = luminance(im); v = l[l > a.halo]
        if v.size:
            vals.append(np.percentile(v, 65))
    core = max(a.halo + 4, int(np.mean(vals) * a.factor)) if vals else a.halo + 6

    boxes, blobs, widest, tallest = [], [], 0, 0
    for im in shown:
        l = luminance(im).astype(float)
        hm = l > a.halo
        level = np.full(hm.shape, BLACK, np.uint8)
        level[hm] = LIGHT
        level[l > core] = WHITE
        rim = dilate(hm) & ~hm
        drawn = hm | rim
        if not drawn.any():
            boxes.append((0, 0, 0, 0)); blobs.append(b''); continue
        ys, xs = np.nonzero(drawn)
        x0, x1 = int(xs.min()), int(xs.max()) + 1
        y0, y1 = int(ys.min()), int(ys.max()) + 1
        x0 &= ~7                               # aligne l'octet : le blit part sur un octet
        w, h = x1 - x0, y1 - y0
        widest, tallest = max(widest, w), max(tallest, h)
        p = planes(level, drawn, rim, x0, y0, w, h)
        boxes.append((x0 - feet[0], y0 - feet[1], w, h))
        blobs.append(bytes(p[0]) + bytes(p[1]) + bytes(p[2]) + bytes(p[3]))

    head = struct.pack('>4sHH', b'FFX2', len(shown), 0)
    table, body = bytearray(), bytearray()
    for (dx, dy, w, h), blob in zip(boxes, blobs):
        table += struct.pack('>hhBBH', dx, dy, w, h, len(body))
        body += blob
    data = head + bytes(table) + bytes(body)

    with tempfile.TemporaryDirectory() as t:
        src = Path(t) / 'e.bin'; src.write_bytes(data)
        dst = Path(t) / 'e.zx0'
        subprocess.run([str(ROOT / 'tools/bin/zx0'), '-f', str(src), str(dst)],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
        packed = dst.read_bytes()

    print('E%03d  %d images  boite max %dx%d' % (a.id, len(shown), widest, tallest))
    print('  brut %d octets, ZX0 %d (%.0f%%)'
          % (len(data), len(packed), 100.0 * len(packed) / max(1, len(data))))
    print('  table %d, pixels %d' % (len(table), len(body)))
    if a.out:
        # The bank ships UNPACKED and is blitted out of the archive: 16 KB of RAM
        # to unpack into do not exist (426 bytes free on a live battle, measured
        # in TiEmu). The ZX0 figure is printed to say what the choice costs.
        a.out.parent.mkdir(parents=True, exist_ok=True)
        a.out.write_bytes(data)
        sys.path.insert(0, str(Path(__file__).resolve().parent))
        import chapter_packages
        var = chapter_packages.Variable(a.out.stem, 0x1c, 3, data + b'\0dat\0\xf8')
        a.out.with_suffix('.89y').write_bytes(
            chapter_packages.group_bytes([var], single=True))
        print('  -> %s et %s' % (a.out, a.out.with_suffix('.89y')))
    return 0


if __name__ == '__main__':
    sys.exit(main())
