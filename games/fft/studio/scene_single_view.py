#!/usr/bin/env python3
"""EXPERIMENT (branch proto/fft-scene-single-view, off by default, nothing ships it).
Scene 001: the PS1 camera turns from view 2 to view 1 at 41 s; the TI keeps view 2's picture.
From the turn, the actors are laid out five ways, each compared with view 1 (what the PS1 shows):
  tile     where they really stand, seen from view 2 (the shipping extractor);
  rotate   a quarter turn about the camera's point: the PS1's own screen layout;
  reflect  mirrored across the platform's axis (z -> 252 - z): the PS1's left-right order,
           still on the platform;
  mix      reflect's places, with the very sprites the PS1 shows (its facings on screen);
  two      a second picture, view 1's (exact by construction).
The remap is made on the trace, so the depth, the cover and the sprite's side follow the
remapped tile; `rotate` is also tried with the real tile's depth and with view 1's own cover.
  scene_single_view.py metrics | build MODE"""
import json
import sys
from pathlib import Path

import numpy as np

import posebudget as pb
import scenebatch as sb
import scenepilot as sp
import scenepilot_ti as spt
import scenestudio as sc
import spritestudio as ss

SID, TURN = '001', 41.0
TRIM1 = dict(view=1, walls=[0, 4], hmax=9)
PIVOT = (110., 130.)                       # the PS1 camera's point after the turn (x 440 / 4), z the best of a sweep
                                           # (126, the platform's axis, falls on a tile's edge: 791 over the edge, not 283)


def remap(mode, s):
    x, z, f = s['x'], s['z'], s['facing']
    if mode == 'rotate':
        x, z, f = PIVOT[0] + (z - PIVOT[1]), PIVOT[1] - (x - PIVOT[0]), f + 1024 & 4095
    elif mode == 'reflect':
        z, f = 252 - z, 2048 - f & 4095
    elif mode == 'mix':
        z, f = 252 - z, f + 1024 & 4095
    return dict(s, x=x, z=z, facing=f, tile=[int(x // 28), int(z // 28)])


def stage(mode):
    if mode == 'two':                      # its near wall cut, as the PS1 leaves it out
        import scenecrop
        keep = scenecrop.measure
        scenecrop.measure = lambda sid, rot: dict(keep(sid, rot), trim=TRIM1)
        try:
            return sp.Stage(SID, 1)
        finally:
            scenecrop.measure = keep
    st = sp.Stage(SID, 2)
    if mode in ('rotate', 'reflect', 'mix'):
        seqs = {i['id']: i['seq'] for i in ss.sheets()}
        for cid, v in st.tr.items():
            v = [remap(mode, s) if s['t'] >= TURN else s for s in v]
            st.tr[cid] = sp.seen_from(2, v, seqs[st.who[cid]['sheet']])
        st.runs = {cid: sp.runs(v) for cid, v in st.tr.items()}
    return st


def cover(st, a, dep):
    """The actor's pixels the scenery hides at depth dep, on its 26 x 16 sprite."""
    ys, xs = np.nonzero(a['spr'] >= 0)
    cy, cx = ys + a['oy'], xs + a['ox']
    K = st.K
    ok = (cy >= 0) & (cy < st.rows) & (cx >= 0) & (cx < st.grey.shape[1])
    d = np.full(len(ys), -1)
    d[ok] = st.diag[np.clip(cy[ok] * K + K // 2, 0, st.diag.shape[0] - 1), np.clip(cx[ok] * K + K // 2, 0, st.diag.shape[1] - 1)]
    m = np.zeros(a['spr'].shape, bool)
    m[ys, xs] = d > dep
    return m


def ground(st, x, z):
    import extract
    global _TOP
    if '_TOP' not in globals():
        disc, files = extract.disc_files(sc.disc_path())
        old, extract.MAP = extract.MAP, st.s['map']
        _TOP = extract.terrain(extract.mesh_blob(disc, files), st.nx, st.nz)[1]
        extract.MAP = old
    u, v = int(x // 28), int(z // 28)
    return _TOP[v * st.nx + u] if 0 <= u < st.nx and 0 <= v < st.nz else None


def metrics(fps=10):
    ref = stage('two')
    out, detail = {}, {}
    for mode in ('tile', 'rotate', 'reflect', 'mix', 'two'):
        st = stage(mode)
        n = dict(samples=0, pairs=0, order=0, updown=0, front=0, extra_overlap=0, side=0, off_ground=0, cover=0, cover_real_depth=0,
                 hidden=0, frames=0, bad_frames=0)
        for t in np.arange(TURN + .2, ref.end, 1 / fps):
            ref.win = st.win = None
            A = {a['cid']: a for a in ref.shot(t)[1]}
            B = {a['cid']: a for a in st.shot(t)[1]}
            n['frames'] += 1
            bad = 0
            for c in A.keys() & B.keys():
                a, b, s = A[c], B[c], B[c]['sample']
                n['samples'] += 1
                ca, cb = cover(ref, a, a['dep']), cover(st, b, b['dep'])
                body = max(1, int((b['spr'] >= 0).sum()))
                va, vb = ca.sum() / max(1, (a['spr'] >= 0).sum()), cb.sum() / body
                n['cover'] += abs(va - vb) > .2
                n['hidden'] += vb > .5
                if mode == 'rotate':                 # the real tile's depth at the remapped place
                    r = st.place(A[c]['sample']['x'], 0, A[c]['sample']['z'])[2]
                    n['cover_real_depth'] += abs(va - cover(st, b, r).sum() / body) > .2
                x, z = s['x'], s['z']
                h, g = -s['y'] / 12, ground(st, x, z)
                off = g is None or abs(g - h) > 1.5
                n['off_ground'] += off
                side = (a['flip'], a['pid']) != (b['flip'], b['pid'])
                n['side'] += side
                bad += off or abs(va - vb) > .2
            for c in A.keys() & B.keys():
                for d in A.keys() & B.keys():
                    if c >= d:
                        continue
                    n['pairs'] += 1
                    dx = [q[d]['ox'] - q[c]['ox'] for q in (A, B)]
                    dy = [q[d]['oy'] - q[c]['oy'] for q in (A, B)]
                    dd = [q[d]['dep'] - q[c]['dep'] for q in (A, B)]
                    ov = [max(0, 11 - abs(x)) * max(0, 22 - abs(y)) / 242. for x, y in zip(dx, dy)]
                    order = min(map(abs, dx)) >= 6 and dx[0] * dx[1] < 0
                    front = min(ov) > .1 and dd[0] * dd[1] < 0
                    extra = ov[1] > .35 and ov[0] < .15
                    n['order'] += order
                    n['updown'] += min(map(abs, dy)) >= 6 and dy[0] * dy[1] < 0
                    n['front'] += front
                    n['extra_overlap'] += extra
                    bad += order or front or extra
            n['bad_frames'] += bool(bad)
        out[mode] = {k: int(v) for k, v in n.items()}
        print(mode, out[mode], flush=True)
    return out


def bud_of(st):
    csub = sb.chapter_sub(1)[0]
    b = sb.scene_bud(st, csub)
    sb.hold(st, b)
    return b


def build(mode, out):
    """The mode's film on the real player (its own work folder), measured on the 68000."""
    import struct
    import extract
    import scenes
    work = Path(out) / mode
    (work / SID).mkdir(parents=True, exist_ok=True)
    if not (work / SID / 'ps1').exists():
        (work / SID / 'ps1').symlink_to((sc.WORK / SID / 'ps1').resolve())
    sts = [(m, stage(m)) for m in (('tile', 'two') if mode == 'two' else (mode,))]
    buds = [bud_of(st) for _, st in sts]
    got, keep = [], scenes.scene_set

    def catch(table, steps):
        got.append(steps[0])
        return keep(table, steps)
    scenes.scene_set = catch
    was, sc.WORK = sc.WORK, work
    try:
        infos = []
        windows = spt.frame_windows
        for (m, st), bud in zip(sts, buds):
            if len(sts) > 1:               # each part's windows from its own beats

                def own(beats, *a, late=m == 'two'):
                    mine = [b for b in beats if (b['t'] >= TURN) == late]
                    r = windows(mine, *a)
                    for b in beats:
                        b.setdefault('win', mine[0]['win'])
                    return r
                spt.frame_windows = own
            infos.append(spt.build(SID, st=st, bud=bud, log=lambda *a: None))
            if len(sts) > 1:
                r = work / SID / 'ti-real'
                infos[-1]['files'] = [(r / (n + '.bin')).read_bytes() for n in (spt.TABLE, spt.BANK)]
        if len(sts) > 1:
            merge(infos, got, work / SID / 'ti-real', scenes, extract, struct)
        if len(sts) > 1:                   # the player counts its beats from 0 again in the second step
            import inspect
            n0 = sum(b['t'] < TURN for b in infos[0]['trace'])
            src = inspect.getsource(spt.play).replace("        if 'scene done' in err or not opens:",
                "        opens = later(opens, %d)\n        if 'scene done' in err or not opens:" % n0)
            assert 'later(' in src
            spt.later = later
            exec(src, spt.__dict__)
        px, err, keys = spt.play(SID, log=lambda *a: None)
        m = spt.measure(SID, log=lambda *a: None)
        info = json.loads((work / SID / 'ti-real/build.json').read_text())
        res = dict(mode=mode, finished='scene done' in err, bytes=info['bytes'], pack_added=info['pack_added'],
                   peak=m['frame_peak'], render=m['render'], update=m['update'], avg=m['frame_avg'],
                   mallocs=m['mallocs'], pc_ti=m['pc_ti_same'], frames=len(px))
        (work / 'result.json').write_text(json.dumps(res, indent=1))
        print(json.dumps(res), flush=True)
    finally:
        sc.WORK, scenes.scene_set = was, keep


def later(opens, n0):
    out, add, last = [], 0, -1
    for f, b in opens:
        if b < last:
            add = n0
        last = b
        out.append((f, b + add))
    return out


def merge(infos, got, out, scenes, extract, struct):
    """Two STORY steps: view 2's beats up to the turn, view 1's after, one pose table and one
    bank with the poses each part really shows."""
    old = len(spt.bank_frames('ffca')) + len(spt.bank_frames('ffcb'))
    table, streams, steps, trace = [], [], [], []
    for k, info in enumerate(infos):
        tb, bank = info['files']
        tb = struct.unpack('>%dH' % (len(tb) // 2), tb)
        n = struct.unpack_from('>H', bank)[0]
        at = list(struct.unpack_from('>%dH' % n, bank, 2)) + [len(bank) - 2 - 2 * n]
        st_ = [bank[2 + 2 * n + at[i]:2 + 2 * n + at[i + 1]] for i in range(n)]
        tr = info['trace']
        part = [i for i, b in enumerate(tr) if (b['t'] >= TURN) == bool(k)]
        kind, pan, (pic, stride, block) = got[k]
        m = struct.unpack_from('>H', block)[0]
        ofs = list(struct.unpack_from('>%dH' % m, block, 2)) + [len(block)]
        blob = []
        for i in part:
            r = bytearray(block[ofs[i]:ofs[i + 1]])
            for j in range(r[1] & 15):
                p = 4 + 8 * j + 6
                v = tb[struct.unpack_from('>H', r, p)[0]]
                if v & 0x7FFF >= old:
                    s = st_[(v & 0x7FFF) - old]
                    if s not in streams:
                        streams.append(s)
                    v = v & 0x8000 | old + streams.index(s)
                if v not in table:
                    table.append(v)
                struct.pack_into('>H', r, p, table.index(v))
            z = bytes(r)
            blob.append(z)
        steps.append((kind, blob[0][3], [pic, stride, scenes.beat_block(blob)]))
        trace += [tr[i] for i in part]
    scene = scenes.scene_set(spt.TABLE, steps)
    raw = struct.pack('>%dH' % len(table), *table)
    head, at = bytearray(struct.pack('>H', len(streams))), 0
    for s in streams:
        head += struct.pack('>H', at)
        at += len(s)
    bank = bytes(head) + b''.join(streams)
    for n, r in ((spt.SET, scene), (spt.TABLE, raw), (spt.BANK, bank)):
        (out / (n + '.bin')).write_bytes(r)
    info = {k: v for k, v in infos[0].items() if k != 'files'}
    info.update(trace=trace, beats=len(trace), pack_added=len(scene) + len(raw) + len(bank),
                bytes={spt.SET: len(scene), spt.TABLE: len(raw), spt.BANK: len(bank),
                       'picture': [len(g[2][0]) for g in got]})
    (out / 'build.json').write_text(json.dumps(info, indent=1))


if __name__ == '__main__':
    if '--records' in sys.argv:
        sc.RECORDS = Path(sys.argv[sys.argv.index('--records') + 1])
    if sys.argv[1] == 'metrics':
        metrics()
    else:
        build(sys.argv[2], sys.argv[3])
