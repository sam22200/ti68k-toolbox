#!/usr/bin/env python3
"""ffs3: the Citadel of Igros Castle (map 9, view 2, the single camera of event 0x1D), milestone 1
of the waterfall work (WATERFALL.md): the C2 picture with its falls and still water animated, no
actors or dialogue yet.

usage: igros_scene.py DISC.cue [--review DIR]

The water is found from the disc, not drawn by hand (skill fft-map-extraction,
references/water-and-falls.md): still water is the slowly cycling palette's top faces, falls the
faster palettes' side faces in their cycled colours. WATER holds the reviewed verdict per map.
The scene set (tools/scenes.py layout) holds a WATER step (8) then a STORY step of silent beats:
  water record: u8 rope and glint speeds (a new phase every 1 << s frames), u16 falls, then per fall byte: u16 offset in the picture's colour plane, u8 mask
  (its fall pixels), u8 phase (y + 5 * column, mod 112); the light-plane pattern of each of the
  112 phases (the ropes clear), twice over so that phase + 112 - frame phase needs no wrap; then the
  glints as in the battle's water bank: four phases of u16 count, count x (x / 2, y).
"""
import argparse
import struct
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE / 'tools'))
import extract  # noqa: E402

# Reviewed water verdicts: palettes of still water and falls, and the colours a fall's palette
# cycles (observed). Igros agrees with the falls the user circled by hand on 2026-12-06: the
# rule finds 927 of their 980 pixels and nothing outside them.
WATER = {9: dict(view=2, still={2}, falls={5, 7}, fall_colours={1, 2, 3, 4})}
# Framing of the review window on the view (scene pixels): the three falls and their basins.
FRAME = {9: (116, 170)}
SC_OY, EXTRA = 180, 120               # a canvas tall enough for the whole map from the source camera
WOB = [0, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, -1, -1, -1, -1, -1]
# The water's pace, a frame shift each (WATERFALL.md "Pace"): ropes 1 px down every 2 frames, a new
# glint phase every 16 (twice the battle's 8: the user's pick for Igros's near-still basins).
SPEED = {9: (1, 4)}


def rope(k):
    """The white bits of a fall byte at phase k (0..111): ropes 2-3 px wide every 8 px, swaying
    one pixel along WOB (WATERFALL.md, variant C)."""
    w, wid = WOB[k % 16], 2 + (k % 14 < 6)
    return sum(0x80 >> i for i in range(8) if (i + w) % 8 < wid)


def view(disc, files, m):
    """The view's C2 picture (four greys with height/material edges), still water and fall masks,
    at the TI's pixels."""
    import isometric_style as style
    extract.MAP = m; extract.SOURCE_CAMERA = True; extract.SC_OY = SC_OY
    rot = WATER[m]['view']
    recs = extract.gns_records(disc, files)
    tr = next(r for r in recs if r[0] == 0x1701)
    t = np.frombuffer(disc.read(tr[1], tr[2]), np.uint8)
    tex = np.empty((1024, 256), np.uint8); tex[:, 0::2] = (t & 15).reshape(1024, 128); tex[:, 1::2] = (t >> 4).reshape(1024, 128)
    mesh = extract.mesh_blob(disc, files)
    pal = np.array(struct.unpack_from('<256H', mesh, struct.unpack_from('<I', mesh, 0x44)[0])).reshape(16, 16)
    p = struct.unpack_from('<I', mesh, 0x68)[0]; nx, nz = mesh[p], mesh[p + 1]
    maxh = max(mesh[p + 4 + 8 * i] for i in range(nx * nz)) + 6
    sc_h = 6 * (nx + nz) + 6 * maxh + 8 + EXTRA
    polys = extract.shipped_polygons(mesh, nx, nz, m); K = extract.K
    lum, _, face, zb, cidx = extract.render(polys, tex, pal, rot, nx, nz, sc_h, return_depth=True, return_index=True)
    H, W = sc_h, extract.SC_W
    small = lum.reshape(H, K, W, K).mean((1, 3)); bg = (lum == extract.BG).reshape(H, K, W, K).mean((1, 3)) > .5
    # C: the light palette's percentiles, measured on textured pixels (the skirt is untextured)
    q = np.percentile(small[~bg & (small > 5)], [10, 34, 65])
    g = np.where(small > q[2], 0, np.where(small > q[1], 1, np.where(small > q[0], 2, 3))).astype(np.uint8); g[bg] = 0
    _, edge = style.outline(g, zb, style.ledges(polys), rot, nx, nz)
    c = cidx[K // 2::K, K // 2::K]; fc = face[K // 2::K, K // 2::K]; z = zb[K // 2::K, K // 2::K]
    pl, ci, f = c // 16, c % 16, np.where(fc >= 0, fc % 5, -1)
    top = (f == 0) & ~bg
    for dy, dx in ((0, 1), (1, 0)):          # material edges: top pixels of different palettes
        a, b = (slice(0, H - dy), slice(0, W - dx)), (slice(dy, H), slice(dx, W))
        edge[a] |= (pl[a] != pl[b]) & top[a] & top[b] & (np.abs(z[a] - z[b]) < 3) & (c[a] >= 0) & (c[b] >= 0)
    edge &= ~bg
    v = WATER[m]
    still = top & np.isin(pl, list(v['still'])) & (c >= 0) & ~edge
    fall = (f > 0) & np.isin(pl, list(v['falls'])) & np.isin(ci, list(v['fall_colours'])) & (c >= 0) & ~edge
    med = np.median(small[still])
    g[still] = np.where(small[still] < med, 2, 1)     # A: the shipped water's two greys, white for glints
    g[fall] = 1                                       # light grey under the ropes, dark plane clear
    g[edge] = np.where(g[edge] >= 2, 0, 3)            # edge colours (isometric_style.edge_colours)
    return g, still, fall


def glints(still, grey=None):
    """The battle's glint lattice on the still water: 2-px dashes, phase ((x/2) + 3 (y/2)) & 3,
    at most 64 a phase (tools/opening_assets.py). grey: the picture, all the dashes that show on
    it (white on white is left out)."""
    h, w = still.shape; out = []
    for ph in range(4):
        pts = [(x, y) for y in range(0, h, 2) for x in range(0, w - 1, 2)
               if ((x // 2 + 3 * (y // 2)) & 3) == ph and still[y, x] and still[y, x + 1]
               and (grey is None or grey[y, x] or grey[y, x + 1])]
        if grey is None and len(pts) > 64:
            pts = [pts[i] for i in np.linspace(0, len(pts) - 1, 64).astype(int)]
        out.append(pts)
    return out


def water_record(fall, gl, speed):
    rows, cols = fall.shape; bytes_ = []
    for y in range(rows):
        for col in range(cols // 8):
            m = int(np.packbits(fall[y, col * 8:col * 8 + 8])[0])
            if m:
                bytes_.append(struct.pack('>HBB', y * (cols // 8) + col, m, (y + 5 * col) % 112))
    light = bytes(~rope(k) & 255 for k in range(112))
    out = bytes(speed) + struct.pack('>H', len(bytes_)) + b''.join(bytes_) + light + light
    for pts in gl:
        out += struct.pack('>H', len(pts)) + b''.join(bytes((x >> 1, y)) for x, y in pts)
    return out, len(bytes_)


def scene_water(p, m, value):
    """A story scene's picture p (scene_picture.picture) repainted in place with map m's reviewed
    greys and water: value = {tone: look.TONE_SCALES'}. (Still water, falls) on p's canvas."""
    sys.path.insert(0, str(HERE / 'studio'))
    import look
    import mapstudio
    import scene_picture
    import scenestudio
    g, still, fall = view(*extract.disc_files(scenestudio.disc_path()), m)
    k, shift = look.kit(m, WATER[m]['view']), SC_OY - mapstudio.geometry(m)['oy']
    rows = np.arange(len(g)) - shift                   # the map's outer edge as the battle maps draw it:
    ok = (rows >= 0) & (rows < len(k['bg']))           # one solid line, none beside its water (look._border)
    line, white, shore = (np.zeros(g.shape, bool) for _ in range(3))
    line[ok] = (k['ledge'] & k['drawn']['bg'] | (k['border'] == 1))[rows[ok]]
    white[ok], shore[ok] = (k['border'] == 2)[rows[ok]], (k['shore'] > 0)[rows[ok]]
    g[line], g[white] = 3, 0
    still |= shore & ~fall
    off = p['canvas'][0] - SC_OY
    a, b = max(0, off), min(len(p['grey']), off + len(g))
    out = []
    for mask in (still, fall):
        w = np.zeros(p['grey'].shape, bool)
        w[a:b] = mask[a - off:b - off]
        out.append(w)
    scene_picture.repaint(p, g, SC_OY)
    look.water_surface(p['grey'], out[0], value['tone'], look.water_scale(0, *p['grey'].shape))
    scene_picture.repaint(p, p['grey'].copy(), p['canvas'][0])
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('disc'); ap.add_argument('--review')
    args = ap.parse_args()
    disc, files = extract.disc_files(args.disc)
    g, still, fall = view(disc, files, 9)
    x0, y0 = FRAME[9]
    g, still, fall = (a[y0:y0 + 100, x0:x0 + 160] for a in (g, still, fall))
    planes = b''.join(np.packbits(a, axis=1).tobytes() for a in ((g & 1) != 0, (g & 2) != 0))
    picture = extract.zx0pack.pack(planes + bytes(4 * 2000))      # no actors: empty depth planes
    water, nfall = water_record(fall, glints(still), SPEED[9])
    sys.path.insert(0, str(HERE / 'tools'))
    import scenes
    silent = scenes.beat_block([bytes((1, 0, 250, 0)) + b'\0\0'] * 4)   # four holds of 250 frames
    out = scenes.scene_set('', [(scenes.WATER, 0, [water]), (scenes.STORY, 0, [picture, 20, silent])])
    (HERE / 'campaign/data/ffs3.bin').write_bytes(out)
    print('ffs3', len(out), 'bytes: picture', len(picture), 'water', len(water), 'falls bytes', nfall,
          'glints', [len(p) for p in glints(still)])
    if args.review:
        from PIL import Image
        Image.fromarray(np.array([255, 170, 85, 0], np.uint8)[g]).resize((480, 300), Image.NEAREST).save(
            Path(args.review) / 'ffs3-picture.png')


if __name__ == '__main__':
    main()
