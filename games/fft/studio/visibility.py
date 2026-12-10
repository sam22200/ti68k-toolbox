"""Unit visibility, measured (STUDIO_PLAN P2): for every tile a unit can stand on and every
view, how much of a standing TI sprite the scenery in front hides, whether its head leaves
the scene window, and how its outline contrasts with the floor around its feet.

The cut is the Studio's (per-pixel tile diagonal, map_art_review's review cut-out), not
the engine's two-depth cover: an approximation that finds the walls and roofs that swallow
a unit, which is what a rip decision (orientations, crop, props) has to weigh.
"""
import numpy as np

import look
import mapstudio as ms

HIDDEN = .5          # a unit more than half hidden is "lost" in that view
_LAST = {}           # map -> (decisions and units, measure): the four heat-map views share one


def sprite():
    """The standing TI frame's opaque pixels (gfx 2, facing the camera), anchor (8, 21)."""
    spr = ms._frame(2, 0)[:, :, ::-1]
    return spr[2] == 0


def measure(m):
    import json
    rec = ms.record(m)
    sig = json.dumps([{k: d['value'] for k, d in rec['decisions'].items()}, rec['units']], sort_keys=True, default=str)
    hit = _LAST.get(m)
    if hit and hit[0] == sig:
        return hit[1]
    res = _measure(m)
    _LAST[m] = (sig, res)
    return res


def _measure(m):
    g = ms.geometry(m)
    nx, nz = g['nx'], g['nz']
    mask = sprite()
    ys, xs = np.nonzero(mask)
    head = ys < 8
    out = []
    views = {}
    for rot in range(4):
        v = ms.ti_view(m, rot)
        src = ms.source_view(m, rot)
        diag = src['diag'][ms.window(m, rot)]
        H, W = diag.shape
        grey = v['grey']
        rows = []
        for z in range(nz):
            for x in range(nx):
                t = ms.tile(m, x, z)
                if t['walk'] != 1:
                    continue
                sx, sy = ms.project(m, rot, x + .5, z + .5, t['h'])
                u, w = [(x, z), (nz - 1 - z, x), (nx - 1 - x, nz - 1 - z), (z, nx - 1 - x)][rot]
                td = u + w
                py, px = ys + int(round(sy)) - 21, xs + int(round(sx)) - 8
                inside = (py >= 0) & (py < H) & (px >= 0) & (px < W)
                hid = ~inside.copy()
                ok = inside
                hid[ok] = diag[py[ok], px[ok]] > td
                share = float(hid.mean())
                head_cut = bool((~inside & head).any())
                fy, fx = int(round(sy)), int(round(sx))
                ring = grey[max(fy - 2, 0):fy + 3, max(fx - 7, 0):fx + 8]
                floor = float(ring.mean()) / 3 if ring.size else 0.0
                rows.append(dict(x=x, z=z, hidden=round(share, 3), head_cut=head_cut, floor=round(floor, 3),
                                 sx=round(sx, 1), sy=round(sy, 1)))
        views[rot] = rows
    tiles = {}
    for rot, rows in views.items():
        for r in rows:
            t = tiles.setdefault((r['x'], r['z']), dict(x=r['x'], z=r['z'], hidden=[0] * 4, head_cut=[False] * 4,
                                                        floor=[0] * 4))
            t['hidden'][rot] = r['hidden']
            t['head_cut'][rot] = r['head_cut']
            t['floor'][rot] = r['floor']
    tl = list(tiles.values())
    per_view = []
    for rot in range(4):
        hs = [t['hidden'][rot] for t in tl]
        per_view.append(dict(view=rot, lost=sum(h > HIDDEN for h in hs), heads_cut=sum(t['head_cut'][rot] for t in tl),
                             mean_hidden=round(float(np.mean(hs)) if hs else 0, 3),
                             white_floor=sum(t['floor'][rot] < .2 for t in tl)))
    roster = []
    for u in ms.record(m)['units']:
        t = tiles.get((u['x'], u['z']))
        if t:
            roster.append(dict(name=u['name'], x=u['x'], z=u['z'], hidden=t['hidden'], head_cut=t['head_cut']))
    never = [t for t in tl if min(t['hidden']) > HIDDEN]
    return dict(map=m, tiles=len(tl), views=per_view, roster=roster,
                never_seen=[(t['x'], t['z']) for t in never], worst=sorted(tl, key=lambda t: -max(t['hidden']))[:8],
                rows=views)


def heatmap(m, rot, res=None):
    """The TI view with each standable tile's foot point coloured by its hidden share: green
    seen, orange half, red lost; a black cross where the head leaves the window."""
    res = res or measure(m)
    img = np.repeat(ms.GREYS[ms.ti_view(m, rot)['grey']][:, :, None], 3, 2).copy()
    H, W = img.shape[:2]
    for r in res['rows'][rot]:
        c = (40, 170, 60) if r['hidden'] <= .2 else (240, 150, 0) if r['hidden'] <= HIDDEN else (220, 30, 30)
        x, y = int(round(r['sx'])), int(round(r['sy']))
        img[max(y - 1, 0):min(y + 2, H), max(x - 2, 0):min(x + 3, W)] = c
        if r['head_cut']:
            img[max(y - 4, 0):max(y - 3, 0), max(x - 1, 0):min(x + 2, W)] = 0
    return img
