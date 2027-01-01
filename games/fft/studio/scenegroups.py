"""Glued bodies (the user, 2026-12-23: « les sprites où il y a deux persos collés [...] un des
persos est mis à côté »): people carried, pulled, hugged, riding, ripped as ONE picture.

The PS1 draws each of them as a sprite of its own and glues them by exact numbers: each one's
place on its screen, depth, mirror and rider / mount link (scenestudio.ps1_actors reads them
from the actor table; fft_decomp battle_gfx_draw_unit_sprite_layers.c). Converted one by one,
each rounded and outlined alone, they came apart on the TI. Here the bodies are laid out at the
source's size as the PS1 lays them out, each converted with its own palette and look on one
canvas, one white outline around the whole, then cut in 16 x 26 strips the player draws as
actors of one depth, back to back.

Only while the TI keeps the PS1's view: an event gesture has one side, its offsets that view's.
Nothing ships from here: scenebatch.hold draws only the pictures the user has approved
(manifest/scene_poses.json, `groups`)."""
import contextlib
import hashlib
import json
import struct
from fractions import Fraction
from pathlib import Path

import numpy as np
from scipy import ndimage

import posebudget as pb
import spritestudio as ss

SIZE, FOOT = 64, 46            # the canvas, the lead body's feet on it (its column SIZE // 2)
R = 64                         # half the source canvas of a body, px
OVER = .12                     # bodies overlapping by this share of the smaller one are glued...
SPOT = 20                      # ...standing this close (source units, 28 a tile): on one spot, not neighbours...
STEADY = 4                     # ...while their offset stays within this (source units)...
HOLD = .4                      # ...this long (s): one who runs past another is not
SHORT = .3                     # s: a shorter episode is not worth a picture
GAP = .62                      # s: two samples further apart are not one moment
SAME = 8                       # px: a picture this close to the one before it is the same
BLOW = .19                     # s a picture of a weapon's blow is held at least: the PS1's whole swing lasts
                               # a third of a second (035, Zalbag), the TI's LCD would show none of it


@contextlib.contextmanager
def canvas():
    import units
    keep = units.W, units.H, units.FOOT
    units.W, units.H, units.FOOT = SIZE, SIZE, FOOT
    try:
        yield units
    finally:
        units.W, units.H, units.FOOT = keep


def turned(tiles, flip):
    """A pose's SHP tiles, mirrored about its anchor as the PS1 does."""
    return [(-sx - w, sy, x, y, w, h, not fx, fy) if flip else (sx, sy, x, y, w, h, fx, fy)
            for sx, sy, x, y, w, h, fx, fy in tiles]


def opaque(sheet, pid, flip):
    """A body's opaque pixels at the source's size, its anchor in the middle."""
    m = np.zeros((2 * R, 2 * R), bool)
    cv = ss.compose(sheet, pid) > 0
    ys, xs = np.nonzero(cv)
    ys, xs = ys - ss.OY, xs - ss.OX
    xs = -xs - 1 if flip else xs
    ok = (abs(ys) < R) & (abs(xs) < R)
    m[ys[ok] + R, xs[ok] + R] = True
    return m


def overlap(a, b):
    """The share of the smaller of two bodies the other one covers or is covered by."""
    ma, mb = opaque(*a['body']), opaque(*b['body'])
    dx, dy = b['at'][0] - a['at'][0], b['at'][1] - a['at'][1]
    ys, xs = np.nonzero(mb)
    ys, xs = ys + dy, xs + dx
    ok = (ys >= 0) & (ys < 2 * R) & (xs >= 0) & (xs < 2 * R)
    return ma[ys[ok], xs[ok]].sum() / max(1, min(ma.sum(), mb.sum()))


def drawn(st):
    """{t: {cid: body}}: at each sample seen from the TI's view, what the PS1 draws of each actor."""
    import scenepilot as sp
    out, sub = {}, sp.CUT.get(st.sid, {}).get('sub', {})
    for cid, samples in st.tr.items():
        for s in samples:
            # (the PS1's picture is 256 x 240, its x from 128: a pair riding off it needs no picture)
            if not s.get('same') or not 1 <= s['ot'] < 0x180 or not (104 <= s['sx'] <= 408 and 0 <= s['sy'] <= 288):
                continue
            w, z = st.who[cid], s['zoom'] / 4096
            pid = sp.pose_of(w, s['frame'], s['anim'])
            pid = sub.get((w['sheet'], pid), pid)
            if s['mount'] == 1 and not str(pid).startswith('E'):
                pid = 'M%d' % s['frame']           # in the saddle
            try:
                if (ss.compose(w['sheet'], pid) > 0).sum() < 40:       # an empty frame: nobody seen
                    continue
            except (KeyError, ValueError):
                continue
            out.setdefault(s['t'], {})[cid] = dict(
                cid=cid, body=(w['sheet'], pid, bool(s['mir'])), ot=s['ot'], slot=s['slot'], mount=s['mount'],
                mate=s.get('mate'), arms=s.get('arms', []), anim=s['anim'], gesture=s['anim'] >= 500, xyz=(s['x'], s['y'], s['z']),
                at=(int(round(s['sx'] / z)), int(round(s['sy'] / z))))
    return out


def wep_page(page):
    """WEP.SPR's 256 x 256 colour indices of a VRAM page (battle_gfx_load_wep_spr_data): 9 the
    weapons, 8 the trails, whose rows from 0x70 come from the file's last part."""
    if page not in _pages:
        import extract
        import scenestudio as sc
        disc, files = extract.disc_files(sc.disc_path())
        d = np.frombuffer(disc.read(*files['BATTLE/WEP.SPR']), np.uint8)
        raw = d[0x200:0x8200] if page == 9 else np.concatenate([d[0x8400:0x8400 + 0x70 * 128],
                                                                d[0x10600:0x10600 + 0x90 * 128]])
        raw = raw.reshape(256, 128)
        _pages[page] = np.stack([raw & 15, raw >> 4], -1).reshape(256, 256)
    return _pages[page]


_pages = {}


def blade(arm, flip, scale):
    """A weapon layer (scenestudio.ps1_arms) on the canvas, turned as the PS1 turns it: white,
    two pixels thick at least, ringed in black, so it reads on light stone and dark grass
    alike (weapons.py's readability rule; its light grey was lost on the scenes' floors)."""
    a = arm['rot'] * np.pi / 2048
    co, si = np.cos(a), np.sin(a)
    yy, xx = np.mgrid[:SIZE, :SIZE]
    sheet, hits = wep_page(arm['page']), np.zeros((SIZE, SIZE), int)
    for dy in (-1 / 3, 0, 1 / 3):
        for dx in (-1 / 3, 0, 1 / 3):
            x, y = (xx + .5 + dx - SIZE / 2) / scale, (yy + .5 + dy - FOOT) / scale
            rx, ry = co * x + si * y, -si * x + co * y
            rx = -rx if flip else rx
            on = np.zeros(hits.shape, bool)
            for sx, sy, w, h, u, v, fl in arm['parts']:
                tx, ty = np.floor(rx - sx).astype(int), np.floor(ry - sy).astype(int)
                ok = (tx >= 0) & (tx < w) & (ty >= 0) & (ty < h)
                tx, ty = (w - 1 - tx if fl & 2 else tx), (h - 1 - ty if fl & 4 else ty)
                on |= ok & (sheet[(v + ty.clip(0, h - 1)) & 255, (u + tx.clip(0, w - 1)) & 255] != 0)
            hits += on
    thick = ndimage.binary_opening(ndimage.binary_dilation(hits >= 5, np.array([[0, 0, 0], [0, 1, 1], [0, 1, 0]])),
                                   np.ones((2, 2)))
    out = np.full((SIZE, SIZE), -1)
    out[ndimage.binary_dilation(thick)] = 3
    out[thick] = 0
    return out


BLADES = json.loads((Path(__file__).parent.parent / 'manifest/scene_blades.json').read_text())


def blades(sheet, pid):
    """The swords drawn in an event pose, [tip x, y, guard x, y] in source pixels from the feet: at the
    TI's size they were a broken black line, or cut by the 16 columns (the user, 2026-12-28: « rends
    bien visibles les épées »)."""
    return BLADES.get(str(sheet), {}).get(str(pid), [])


def linked(a, b):
    return {a['mount'], b['mount']} == {1, 2} and (a['mate'] == b['cid'] % pb.RECORDS or
                                                   b['mate'] == a['cid'] % pb.RECORDS)


def steady(shots, times, a, b):
    """The samples (indices of times) where the offset of b from a holds for HOLD seconds."""
    runs, cur = [], []
    off = lambda k: np.subtract(shots[times[k]][b]['xyz'], shots[times[k]][a]['xyz'])     # noqa: E731
    for k, t in enumerate(times):
        if a not in shots[t] or b not in shots[t]:
            cur = []
            continue
        if cur and (t - times[cur[-1]] > GAP or abs(off(k) - off(cur[0])).max() > STEADY):
            cur = []
        if not cur:
            runs.append(cur)
        cur.append(k)
    return {k for r in runs for k in r if times[r[-1]] - times[r[0]] >= HOLD}


def order(bodies):
    """Back to front, as the PS1 walks its ordering table: the farthest first (at one depth the
    later record first), a rider between its mount's body and the mount's first three parts.
    [(body, whether only its first three parts are drawn again)]."""
    if any('part' in b for b in bodies):           # a stage record's, in its own order (together)
        return [(b, b['part']) for b in bodies]
    seq = []
    riders = {}
    for b in bodies:
        if b['mount'] == 1 and any(linked(b, m) for m in bodies):
            riders[next(m['cid'] for m in bodies if linked(b, m))] = b
    for b in sorted(bodies, key=lambda b: (-b['ot'], -b['slot'])):
        if b in riders.values():
            continue
        r = riders.get(b['cid'])
        seq.append((b, False))
        if r is not None:
            seq += [(r, False), (b, True)]
    return seq


def picture(bodies, lead, seam=False):
    """The bodies on one SIZE canvas (greys 0-3, -1 empty), the lead's feet at (SIZE // 2, FOOT):
    each converted by the shipped converter with its own palette and look, one white ring around
    them all. seam: a light line on the body behind along the one before it (two dark bodies)."""
    at = (0, 0) if lead is None else next(b['at'] for b in bodies if b['cid'] == lead)
    out = np.full((SIZE, SIZE), -1)
    with canvas() as units:
        for b, part in order(bodies):
            sheet, pid, flip = b['body']
            spr, tiles, texels = ss.source(sheet, pid)
            dx, dy = b['at'][0] - at[0], b['at'][1] - at[1]
            look = ss.look_norm(ss.sheet_look(sheet))
            # the offset: a whole number of TI pixels (5 source px are 3 of them) once converted,
            # the rest before, so every body falls on the same grid whatever its distance
            f = Fraction(look['scale']).limit_denominator(100)
            tx, ty = (int(np.floor(d / f.denominator)) for d in (dx, dy))
            dx, dy = dx - tx * f.denominator, dy - ty * f.denominator
            tiles = [(sx + dx, sy + dy, *rest) for sx, sy, *rest in turned(tiles, flip)]
            # (an empty part is parked far off: the chocobo's first, at 124, 124)
            g = units.sprite(spr, [q for q in tiles if texels[q[3]:q[3] + q[5], q[2]:q[2] + q[4]].any()], 0, look)
            if part:
                px = []
                for sx, sy, x, y, w, h, fx, fy in tiles[:3]:
                    t = texels[y:y + h, x:x + w]
                    px.append((sx, sy, t[::-1 if fy else 1, ::-1 if fx else 1]))
                g = np.where(front(px, look['scale']), g, -1)
            g = moved(g, tx * f.numerator, ty * f.numerator)
            on = g >= 0
            arms = [] if part else [(a['over'], moved(blade(a, flip, look['scale']), round((b['at'][0] - at[0]) * look['scale']),
                                                      round((b['at'][1] - at[1]) * look['scale']))) for a in b['arms'][::-1]]
            for over, w in arms:
                if not over:
                    out[w >= 0] = w[w >= 0]
            p = np.pad(on, 1)
            ring = on & (g == 0) & ~(p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:])
            m = on & ~ring
            if seam:
                out[ring & (out == 2) | ring & (out == 3)] = 1
            out[m] = g[m]
            out[ring & (out < 0)] = 0
            for over, w in arms:
                if over:
                    out[w >= 0] = w[w >= 0]
            if not part:
                for x0, y0, x1, y1 in blades(sheet, pid):
                    ax, ay = b['at'][0] - at[0], b['at'][1] - at[1]
                    out = bright(out, *(int(round(v * look['scale'])) for v in
                                        (ax + (-x0 if flip else x0), ay + y0, ax + (-x1 if flip else x1), ay + y1)))
    return out


def together(bodies):
    """The picture of a stage record's ["together", ...] pose: [sheet, pose, mirrored, x, y, blade?, head?]
    back to front, x, y from the feet of the one they hold to in source pixels; head: a mount's neck and head again,
    over its rider."""
    g = picture([dict(cid=k, body=tuple(b[:3]), at=b[3:5], part=len(b) > 6 and b[6], arms=[]) for k, b in enumerate(bodies)], None)
    for b in bodies:
        if len(b) > 5 and b[5]:
            g = bright(g, *b[5])
    return g


POINT = 2.5                     # TI pixels of a blade's point, one pixel wide: it tapers (the user, 2026-12-28)


def bright(g, x0, y0, x1, y1):
    """A sword drawn in its bearer's body, a black line once converted: its blade again, white, one
    pixel wide (two read as a club: the user, 2026-12-28), ringed in black, its point the black line
    alone, and the white outline around it. From the feet, in TI pixels."""
    on, tip = np.zeros((2, *g.shape), bool)
    for t in np.linspace(0, 1, 41):
        x, y = int(x0 + (x1 - x0) * t + SIZE // 2), int(y0 + (y1 - y0) * t + FOOT)
        (on if np.hypot(x1 - x0, y1 - y0) * t >= POINT else tip)[y, x] = True
    ring = (ndimage.binary_dilation(on) | tip) & ~on
    out = g.copy()
    out[ring], out[on] = 3, 0
    out[ndimage.binary_dilation(on | ring) & (out < 0)] = 0
    return out


def wielded(b):
    """A blow as a stage record's body: its weapon a thin pointed blade (bright) along the PS1's, no trail (the
    user, 2026-12-28: swords thin, one pixel wide)."""
    scale = ss.look_norm(ss.sheet_look(b['body'][0]))['scale']
    row = [*b['body'], 0, 0]
    for a in b['arms']:
        if a['page'] == 9:
            ys, xs = np.nonzero(blade(a, b['body'][2], scale) == 0)
            if len(xs) < 2:
                continue
            p = np.stack([xs - SIZE // 2, ys - FOOT], 1).astype(float)
            mid = p.mean(0)
            along = (p - mid) @ np.linalg.svd(p - mid, full_matrices=False)[2][0]
            ends = [p[along.argmin()], p[along.argmax()]]
            ends.sort(key=lambda e: -np.hypot(e[0], e[1] + 12))       # the point is far from his chest
            row = row[:5] + [[int(v) for e in ends for v in e]]
    return row


def blows(st, shots, times, found):
    """The moments one person alone wields a weapon the PS1 draws beside its body (035: Zalbag's
    sword): episodes of one, five pictures at most (the wind-up and the pose it
    holds longest, the trail's first and last, the pose after), each held BLOW at least on the
    time of the animation's end."""
    import scenepilot
    out, shooters = [], {who for _, who, _ in scenepilot.CUT.get(st.part, {}).get('bolt', ())}     # a crossbow is no blade
    for cid in st.tr:
        if cid in shooters:
            continue
        runs = []
        for t in times:
            b = shots[t].get(cid)
            if b is None or not b['arms'] or any(cid in ep['cids'] and ep['t0'] <= t < ep['t1'] for ep in found):
                continue
            if not runs or t - runs[-1][-1] > GAP:
                runs.append([])
            runs[-1].append(t)
        for ts in runs:
            after = [t for t in times if t > ts[-1] and cid in shots[t]]
            stop = next((t for t in after if shots[t][cid]['anim'] != shots[ts[0]][cid]['anim']), after[-1] if after else ts[-1])
            seq, pics, rows = [], {}, {}
            for t, u in zip(ts, ts[1:] + [after[0] if after else ts[-1]]):
                row = wielded(shots[t][cid])
                g = together([row])
                i = pic_id(g)
                pics[i], rows[i] = g, [row]
                trail = any(a['page'] == 8 for a in shots[t][cid]['arms'])
                if seq and seq[-1][0] == i:
                    seq[-1][2] += u - t
                else:
                    seq.append([i, trail, u - t])
            hits = [k for k, s in enumerate(seq) if s[1]]
            if not hits:
                continue                           # carried, not swung
            pre, post = range(hits[0]), range(hits[-1] + 1, len(seq))
            keep = {hits[0], hits[-1]} | set(pre[:1])
            keep |= {max(r, key=lambda k: seq[k][2]) for r in (pre, post) if r}
            t, at = ts[0], []
            for k in sorted(keep):
                at.append((t, seq[k][0]))
                t += max(BLOW, seq[k][2])
            kept = [i for _, i in at]
            out.append(dict(cids=(cid,), lead=cid, t0=ts[0], t1=min(t, stop), shots=at, pics=pics, sub={},
                            kept=list(dict.fromkeys(kept)), gesture=False, bodies=rows))
    return out


WIDE_LOSS, WIDE_HELD = 40, 1.           # cells a 16-column frame cuts off, and how long it is seen, to be worth strips


def lying(st, shots, times, found):
    """The moments one person alone is too wide for a 16 x 26 frame (02A: a body on the floor, a sword
    pointed): episodes of one, drawn in strips as glued bodies are."""
    held, wide = {}, {}
    for t, u in zip(times, times[1:] + times[-1:]):
        for b in shots[t].values():
            held[b['body'][:2]] = held.get(b['body'][:2], 0) + u - t

    def is_wide(body):
        k = body[:2]
        if k not in wide:
            if ss.fmb_of(k[0]) or not str(k[1]).startswith('E'):
                wide[k] = False
            elif blades(*k):                       # its sword leaves the frame
                wide[k] = True
            else:
                g, err = ss.ti_frame(*k)
                wide[k] = 'does not fit' in (err or '') if g is None else held[k] >= WIDE_HELD and \
                    (together([[*k, False, 0, 0]]) >= 0).sum() - (g >= 0).sum() >= WIDE_LOSS
        return wide[k]
    out = []
    for cid in st.tr:
        runs = []
        for t in times:
            b = shots[t].get(cid)
            if b is None or any(cid in ep['cids'] and ep['t0'] <= t < ep['t1'] for ep in found):
                continue
            if not is_wide(b['body']):
                runs.append([])
            elif runs and runs[-1] and t - runs[-1][-1] <= GAP:
                runs[-1].append(t)
            else:
                runs.append([t])
        for ts in filter(None, runs):
            nxt = next((t for t in times if t > ts[-1]), st.end)
            pics, seq = {}, []
            for t in ts:
                g = together([[*shots[t][cid]['body'], 0, 0]])
                seq.append(pic_id(g))
                pics[seq[-1]] = g
            kept, sub = pb.frame_rule(seq, [b - a for a, b in zip(ts, ts[1:] + [nxt])])
            out.append(dict(cids=(cid,), lead=cid, t0=ts[0], t1=nxt, shots=list(zip(ts, seq)), pics=pics, sub=sub,
                            kept=kept, gesture=False, bodies={i: [[*shots[t][cid]['body'], 0, 0]] for t, i in zip(ts, seq)}))
    return out


def moved(g, dx, dy):
    out = np.full(g.shape, -1)
    ys, xs = np.nonzero(g >= 0)
    ok = (ys + dy >= 0) & (ys + dy < SIZE) & (xs + dx >= 0) & (xs + dx < SIZE)
    out[ys[ok] + dy, xs[ok] + dx] = g[ys[ok], xs[ok]]
    return out


def front(tiles, scale):
    """The TI cells a mount's first three parts (its neck and head) fill: over its rider."""
    m = np.zeros((SIZE, SIZE), int)
    for sx, sy, px in tiles:
        ys, xs = np.nonzero(px)
        ty = np.floor((ys + sy + .5) * scale).astype(int) + FOOT
        tx = np.floor((xs + sx + .5) * scale).astype(int) + SIZE // 2
        ok = (ty >= 0) & (ty < SIZE) & (tx >= 0) & (tx < SIZE)
        np.add.at(m, (ty[ok], tx[ok]), 1)
    return m * scale * scale >= .5


def pic_id(g):
    return hashlib.sha1(np.ascontiguousarray(g, np.int8).tobytes()).hexdigest()[:10]


def strips(g):
    """[(x, y, 208-byte record)]: the picture cut in the fewest 16 x 26 blocks, columns from its
    left edge and each column from its own top; x, y the strip's feet from the lead's. The fourth plane (inside, what scenery may
    cover) is eroded on the whole, so no line shows between two blocks behind it."""
    import units
    inside = ndimage.binary_erosion(g >= 0, iterations=2)     # units._inside, on the whole
    xs = np.flatnonzero((g >= 0).any(0))
    out = []
    word = lambda m: [int((units.BITS * r).sum()) for r in m]                          # noqa: E731
    for x in range(int(xs[0]), int(xs[-1]) + 1, 16):
        col = np.full((SIZE + 26, 16), -1)
        c = g[:, x:x + 16]
        col[:SIZE, :c.shape[1]] = c
        ins = np.zeros(col.shape, bool)
        ins[:SIZE, :c.shape[1]] = inside[:, x:x + 16]
        ys = np.flatnonzero((col >= 0).any(1))
        y = int(ys[0]) if len(ys) else None
        while y is not None and y <= ys[-1]:
            s, n = col[y:y + 26], ins[y:y + 26]
            rec = struct.pack('>104H', *word((s >= 0) & (s & 1 > 0)), *word((s >= 0) & (s & 2 > 0)),
                              *word(s < 0), *word(n))
            out.append((x + 8 - SIZE // 2, y + units.FOOT - FOOT, rec))
            y = next((int(v) for v in ys if v >= y + 26), None)
    return out


def episodes(st):
    """The moments bodies are glued: [dict(cids, lead, t0, t1, shots [(t, id)], pics {id: grey},
    sub {id dropped: the one shown}, gesture)]. Each shows the frame rule's pictures: its first,
    its last, the one held longest and one in two of the others (posebudget.frame_rule)."""
    shots = drawn(st)
    times = sorted(shots)
    pairs = {}
    for t in times:
        for a in shots[t]:
            for b in shots[t]:
                if a < b:
                    pairs.setdefault((a, b), []).append(t)
    glue = {t: [] for t in times}
    for (a, b), ts in pairs.items():
        near = [t for t in ts if linked(shots[t][a], shots[t][b]) or
                (shots[t][a]['gesture'] or shots[t][b]['gesture']) and
                max(abs(np.subtract(shots[t][a]['xyz'], shots[t][b]['xyz'])[[0, 2]])) <= SPOT]
        if not near:
            continue
        ok = steady(shots, times, a, b)
        for t in near:
            if linked(shots[t][a], shots[t][b]) or \
                    times.index(t) in ok and overlap(shots[t][a], shots[t][b]) >= OVER:
                glue[t].append((a, b))
    found, live = [], {}
    for k, t in enumerate(times):
        comps = []
        for e in glue[t]:
            hit = [c for c in comps if c & set(e)]
            comps = [c for c in comps if c not in hit] + [set(e).union(*hit)]
        now = {}
        for c in comps:
            key = tuple(sorted(c))
            ep = live.get(key)
            if ep is None or t - ep['times'][-1] > GAP:
                ep = dict(cids=key, times=[])
                found.append(ep)
            ep['times'].append(t)
            now[key] = ep
        live = now
    out = []
    for ep in found:
        ts = ep['times']
        nxt = next((t for t in times if t > ts[-1]), ts[-1])
        t1 = min(nxt, ts[-1] + GAP)
        if t1 - ts[0] < SHORT:
            continue
        first = shots[ts[0]]
        lead = min(ep['cids'], key=lambda c: (first[c]['mount'] != 2, first[c]['gesture'], c))
        pics, keys, seq, rows = {}, {}, [], {}
        for t in ts:
            bs = [shots[t][c] for c in ep['cids']]
            at = shots[t][lead]['at']
            frames = tuple((b['cid'],) + b['body'] for b in bs) + tuple(b['cid'] for b, _ in order(bs))
            off = tuple(tuple(np.subtract(b['at'], at)) for b in bs)
            same = next((i for o, i in keys.get(frames, ()) if abs(np.subtract(o, off)).max() <= 1), None)
            if same is None:                      # a pixel's jitter of the PS1's camera is not a move
                g = picture(bs, lead)
                same = pic_id(g)
                pics[same] = g
                if not any(b['arms'] for b in bs):         # as a stage record's "together", its first body the origin
                    seq_ = order(bs)
                    rows[same] = [[*b['body'], *map(int, np.subtract(b['at'], at))] + [None, True] * part for b, part in seq_]
                keys.setdefault(frames, []).append((off, same))
            seq.append(same)
        waits = [b - a for a, b in zip(ts, ts[1:] + [t1])]
        near, prev = {}, None
        for i in seq:
            if prev is not None and i != prev and i not in near and \
                    ((pics[i] != pics[prev]) & ((pics[i] >= 0) | (pics[prev] >= 0))).sum() <= SAME:
                near[i] = prev
            prev = near.get(i, i)
        seq = [near.get(i, i) for i in seq]
        kept, sub = pb.frame_rule(seq, waits)
        sub = {**{i: sub.get(j, j) for i, j in near.items()}, **sub}
        out.append(dict(cids=ep['cids'], lead=lead, t0=ts[0], t1=t1, shots=list(zip(ts, seq)), pics=pics, sub=sub,
                        kept=kept, gesture=any(shots[t][c]['gesture'] for t in ts for c in ep['cids']), bodies=rows))
    out += blows(st, shots, times, out)
    out += lying(st, shots, times, out)
    import scenepilot
    same = scenepilot.CUT.get(st.sid, {}).get('same', {})            # a picture drawn as another, chosen by eye
    for ep in out:
        ep['sub'] = {**{i: same.get(j, j) for i, j in ep['sub'].items()}, **{i: j for i, j in same.items() if i in ep['pics']}}
        ep['kept'] = [i for i in ep['kept'] if i not in same]
    return out


def shown(ep, t):
    """The picture an episode shows at t (its t0 <= t < t1): the frame rule's."""
    i = [i for u, i in ep['shots'] if u <= t + 1e-6][-1]
    return ep['sub'].get(i, i)
