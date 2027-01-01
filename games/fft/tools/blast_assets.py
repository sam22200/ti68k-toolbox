#!/usr/bin/env python3
"""The explosions of a story scene, from the disc to the scene player's BLAST step (campaign/scene.c).

The PS1 draws them as combat effects (Fort Zeakden's last scene, event 05A: EFFECT/E457 and E458): their own
choreography (effect_anim.py) is played in the scene's view, behind the walls and the ground the battle's
depth puts in front, added over the scenery, then cut to three greys: white heart, light grey edge, black
debris. Nothing comes from a film. A stage record names them (studio/scenepilot.py CUT 'blast'):
    "blasts": [{"effect": 457, "at": [x, y, z], "bias": -5, "frames": [18, 22, ...], "end": 74, "over": 0}]
effect frames at the PS1's 30 a second, at = its target in the event's units, bias = how far in front of
that target (in the view's diagonals) the scenery starts to hide it, over = drawn over the people.

usage: blast_assets.py SCENE [--png F]     each picture and its bytes (local output, never committed)"""
import math
import struct
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(HERE / 'studio')]
TICKS = 32 / 30                                    # the player's ticks a PS1 picture
K = 12 / (28 * math.sqrt(.5))                      # a tile: 19.8 PS1 pixels across, 12 here
BLAST = 15
AROUND = (70, 70, 78)                              # the evening's scenery the light is added to
SPECK = 8                                          # cells: a smaller debris is noise at four greys


def project(dx, dy, dz=0):
    return (dx + dz) * math.sqrt(.5), ((dx - dz) / 28 * 6 + dy / 12 * 6) / K


project.depth = lambda dx, dy, dz: (dz - dx) / 28 * 16          # four ordering steps a tile


def light(effect, at, diag, corner, frames, bias):
    """{frame: (rgb, changed)} of an effect at the PS1's pixel size, its target at `at` (canvas x, y, diagonal), the
    screen's corner on the canvas, diag the canvas's depth (-1 where nothing is drawn)."""
    import core_audit
    import effect_anim as ea
    import extract
    d, files = extract.disc_files(str(core_audit.DEFAULT_DISC))
    raw = d.read(*files['EFFECT/E%03d.BIN' % effect])
    sec = ea.sections(raw)
    cells, cast = ea.frames(sec[0]), ea.cast(sec[3])
    prims = ea.schedule(cells, ea.script(sec[1]), cast, ea.phases(sec[7]), True, project=project, cur=ea.curves(sec[4]), phys=ea.physics(sec[3]))
    (tex, alpha), four = ea._atlas_rgb(raw), ea.Atlas4(raw)
    w, h = int(160 / K) + 1, int(100 / K) + 1
    yy, xx = np.mgrid[0:h, 0:w]
    cy, cx = (yy * K + corner[1]).astype(int), np.clip((xx * K + corner[0]).astype(int), 0, diag.shape[1] - 1)
    near = np.where((cy < 0) | (cy >= diag.shape[0]), -99, diag[np.clip(cy, 0, diag.shape[0] - 1), cx])
    ax, ay, out = (at[0] - corner[0]) / K, (at[1] - corner[1]) / K, {}
    prim, cov = np.zeros((h, w, 3)), np.zeros((h, w))
    for f in frames:
        fb = np.zeros((h, w, 3))
        fb[:] = AROUND
        for p0 in prims:
            if not p0['t'] <= 2 * f < p0['t'] + max(p0['ticks'], 1):
                continue
            see = near <= at[2] - (p0['ot'] - 160) / 4 + bias
            pts = ea.rotate2(ea.p_pts(cells, p0), p0.get('angle', 0.))
            for k, p in enumerate(cells[p0['frame']]):
                q = [(ax + p0['x'] + px, ay + p0['y'] + py) for px, py in pts[4 * k:4 * k + 4]]
                u, v = p['u'], p['v']
                u1, v1 = (u + p['w']) & 255, (v + p['h']) & 255
                s = [(u, v), (u1, v), (u, v1), (u1, v1)]
                cell = (min(u, u1), min(v, v1), max(u, u1) - 1, max(v, v1) - 1)
                bt, ba = four.clut(p['tpage']) if ((p['clut'] >> 7) & 3) == 0 and four.idx is not None else (tex, alpha)
                tx = bt * np.array(p0['tint']) if p0.get('tint') else bt
                prim[:], cov[:] = 0, 0
                ea._tri(prim, cov, tx, ba, (q[0], q[1], q[2]), (s[0], s[1], s[2]), cell)
                ea._tri(prim, cov, tx, ba, (q[1], q[3], q[2]), (s[1], s[3], s[2]), cell)
                cov *= see
                ea._blend(fb, prim, cov, (p['tpage'] & 0x200) != 0, (p['clut'] >> 5) & 3)
        out[f] = fb, np.abs(fb - np.array(AROUND)).max(2) > 12
    return out


def greys(rgb, changed):
    """A frame on the TI's screen: 0 white, 1 light grey, 3 black, -1 the scene."""
    import scipy.ndimage as nd
    from PIL import Image
    fit = lambda a: np.asarray(Image.fromarray(a.astype(np.uint8)).resize((160, 100), Image.BOX)).astype(float)     # noqa: E731
    on, lum = fit(changed * 255.) > 127, fit(rgb) @ [.3, .59, .11]
    out = np.full((100, 160), -1)
    out[on & (lum > 100)], out[on & (lum > 185)], out[on & (lum < 42)] = 1, 0, 3
    for grey in (0, 1, 3):
        lab, n = nd.label(out == grey, np.ones((3, 3)))
        few = 1 + np.flatnonzero(nd.sum(out == grey, lab, range(1, n + 1)) < SPECK)
        out[np.isin(lab, few)] = -1 if grey else 1
    return out


def packed(g):
    """(first row, rows, LZSA1: scene.c draw_fire's two planes, 20 bytes a row: white 00, light grey 10, black 11, the scene 01)."""
    import extract
    rows = np.flatnonzero((g >= 0).any(1))
    if not len(rows):
        return 0, 0, b''
    g = g[rows[0]:rows[-1] + 1]
    return int(rows[0]), len(g), extract.lzsa1pack(np.packbits(g > 0, axis=1).tobytes() + np.packbits((g < 0) | (g == 3), axis=1).tobytes())


def spans(beats, bit):
    """[(first beat, end)] of the beats whose flags hold `bit`."""
    on = [bool(b[1] & bit) for b in beats] + [False]
    edge = [k for k in range(len(on)) if on[k] != (on[k - 1] if k else False)]
    return list(zip(edge[::2], edge[1::2]))


def step(sid, show=None):
    """The BLAST step's record of a scene, b'' without one (scene_stage.py: a beat's flags 8 a blast starts, 16
    everything shakes, 32 the scenery is darker)."""
    import scene_stage
    import scenecrop
    import scenestudio
    rec = scene_stage.record(sid) if isinstance(sid, str) else sid
    beats, blasts = rec['beats'], rec.get('blasts', [])
    starts = [k for k, b in enumerate(beats) if b[1] & 8]
    assert len(starts) == len(blasts), 'a blast is flagged on its beat'
    quakes, darks = spans(beats, 16), spans(beats, 32)
    if not (blasts or quakes or darks):
        return b''
    w, rot, whole = rec['window'], rec['view'], scene_stage.whole(rec['scene'])
    p = scenestudio.scene_picture(whole, rot, trim=rec['trim'], outline=rec['outline'])
    nx, nz, _ = scenecrop._geometry(scenestudio.scene(whole)['map'])
    import extract
    diag = p['diag'][extract.K // 2::extract.K, extract.K // 2::extract.K]
    table, body = [], []
    for b, e in zip(starts, blasts):
        x, y, z = e['at']
        sx, sy = scenecrop.screen((x / 28 - .5, z / 28 - .5), -y / 12, rot, nx, nz, p['canvas'][0])
        u, v = scenecrop.uw((x // 28, z // 28), rot, nx, nz)
        down = min(beats[b][3] * 8 - w['sky'], w['h'] - 100)
        corner = w['x'] + beats[b][2], w['y'] + down
        pics = light(e['effect'], (sx, sy, math.floor(u) + math.floor(v)), diag, corner, e['frames'], e['bias'])
        for f in e['frames']:
            g = greys(*pics[f])
            top, rows, raw = packed(g)
            table.append((b, round((f - e['frames'][0]) * TICKS), e['over'], rows, top + down, raw))
            if show:
                show(e['effect'], f, g, corner, len(raw))
        table.append((b, round((e['end'] - e['frames'][0]) * TICKS), 0, 0, 0, b''))
    head = bytes((len(quakes), len(darks), len(table), max(t[3] for t in table))) + b''.join(bytes(s) for s in quakes + darks)
    at = len(head) + 8 * len(table)
    for *_, raw in table:
        body.append(at)
        at += len(raw)
    return head + b''.join(struct.pack('>4BhH', *t[:5], o) for t, o in zip(table, body)) + b''.join(t[5] for t in table)


if __name__ == '__main__':
    from PIL import Image
    import scene_stage
    import scenestudio
    sid, rec, tiles = sys.argv[1], scene_stage.record(sys.argv[1]), []
    scene = scenestudio.scene_picture(scene_stage.whole(sid), rec['view'], trim=rec['trim'], outline=rec['outline'])['grey']

    def show(n, f, g, corner, size):
        print('E%03d frame %d: %d bytes' % (n, f, size))
        under = np.minimum(scene[corner[1]:corner[1] + 100, corner[0]:corner[0] + 160] + 1, 3)
        tiles.append(np.where(g < 0, under, g))
    raw = step(sid, show)
    print(len(tiles), 'pictures,', len(raw), 'bytes')
    if '--png' in sys.argv:
        rows = [np.hstack((tiles[k:k + 6] + [np.zeros((100, 160), int)] * 6)[:6]) for k in range(0, len(tiles), 6)]
        Image.fromarray(np.array([255, 170, 85, 0], np.uint8)[np.vstack(rows)]).save(sys.argv[sys.argv.index('--png') + 1])
