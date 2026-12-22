#!/usr/bin/env python3
"""FFT's ring stack as DATA for one shared TI routine: what each effect would ship.

`update_ring_stack_mesh_state` is the same machine code in all 31 overlays that
carry it (fft_decomp, `effect_eNNN_update_ring_stack_mesh_state.c`, identical but
for the names): what differs is the 196-byte geometry entry the timeline hands it
and the overlay's brightness table. So the TI needs one routine and, per effect,
the entries' numbers and the curve rows they read. This writes them.

    pack.py DISC.cue rs_data.h [E167 E041 ...]   the header the prototype builds
                                                  from, and a reference lattice
                                                  (`rs_ref.h`) for the PC test
    pack.py DISC.cue --sizes                      bytes per effect, all 29

Run from anywhere: it imports games/fft/tools (effect_anim, effect_mesh).
"""
import json
import math
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
TOOLS = HERE.parent.parent / 'games' / 'fft' / 'tools'
sys.path.insert(0, str(TOOLS))
import effect_anim as A          # noqa: E402
import effect_mesh as M          # noqa: E402
import extract                   # noqa: E402

# The 31 overlays carrying the routine (effect-catalog.md); E134 and E242 never
# reach theirs from the timeline, so 29 draw one.
CARRIERS = [4, 5, 6, 7, 15, 41, 65, 67, 69, 73, 74, 76, 77, 79, 134, 138, 167, 174, 229,
            242, 244, 247, 248, 249, 255, 256, 257, 258, 259, 383, 395]
SCALE = A.TI_SCALE               # 0.55: the original's 256 px onto 160
# The record the routine reads, in the archive's byte order (big-endian):
#   frm u16, to u16, 16 x s16 (radius, growth, height, row radius, the three
#   steps, spin: start then end each), spawn 6 x s16, 6 curve slots u8 (origin,
#   radius, texture, growth, step, spin; 0xFF none), 3 colour rows u8 (0xFF
#   neutral), 9 brightness bytes (the 12-bit table >> 4, clamped to 255), and the
#   texture's gain: the mean light of the window its quads sample (u, v, spans) in
#   the effect's own atlas, 255 white -- the four greys draw no texture, so a dim
#   texture must make a dim band (Reflect's violet cone, Raise's green streaks).
PARAMS = ['radius', 'growth', 'height', 'row_radius', 'growth_step', 'height_step',
          'row_radius_step', 'spin_speed']
RECORD = 4 + 32 + 12 + 6 + 3 + 9 + 1      # 67 bytes an actor
NONE = 0xFF


def actors(disc, files, e):
    raw = disc.read(*files['EFFECT/E%03d.BIN' % e])
    sec = A.sections(raw)
    cur = A.curves(sec[4])
    out = [a for a in A.mesh_actors(raw, sec, cur, e) if type(a['stack']) is M.RingStack]
    atlas = A._atlas_rgb(raw)
    for a in out:
        a['gain'] = gain(atlas, a['stack'].e)
    return out, cur


def gain(atlas, v):
    """0..255: how bright the texture window is, its brightest channel averaged."""
    if atlas is None:
        return 255
    tex, alpha = atlas
    h, w = alpha.shape
    u0, v0 = max(0, v.u_start), max(0, v.v_start)
    u1, v1 = min(w, u0 + max(1, v.u_span)), min(h, v0 + max(1, v.v_span))
    if u1 <= u0 or v1 <= v0:
        return 255
    win = tex[v0:v1, u0:u1].max(-1) * alpha[v0:v1, u0:u1]
    return int(min(255, round(float(win.mean()))))


def slots(v):
    """The six READ_CURVE nibbles as curve rows (nibble - 1), and the colour rows."""
    nib = [v.scroll_curves & 0xf, (v.wave_curves >> 16) & 0xf, (v.scroll_curves >> 8) & 0xf,
           v.wave_curves & 0xf, (v.wave_curves >> 4) & 0xf, v.scroll_curves >> 28]
    cur = [n - 1 if n else NONE for n in nib]
    if v.flags & M.GEOMETRY_FLAG_COLOUR_CURVES:
        k = v.colour_curves & 0xfff
        col = [k & 0xf, (k >> 4) & 0xf, k >> 8]
    else:
        col = [NONE] * 3
    return cur, col


def record(a):
    v = a['stack'].e
    cur, col = slots(v)
    vals = []
    for p in PARAMS:
        vals += [getattr(v, p + '_start'), getattr(v, p + '_end')]
    spawn = list(struct.unpack_from('<3h', a['stack'].raw, 0x14)) + \
        list(struct.unpack_from('<3h', a['stack'].raw, 0x1a))
    row = a['stack'].bright[v.brightness_row % len(a['stack'].bright)]
    bright = [min(255, k >> 4) for k in row]
    return dict(frm=a['frm'], to=a['to'], vals=vals, spawn=spawn, cur=cur, col=col, bright=bright,
                gain=a['gain'])


def size(recs):
    """Archive bytes: the records, and each curve row they name once, cut to the
    longest window that reads it (a row is 160 bytes as effect_anim.curves reads it; a step past that wraps)."""
    need = {}
    for r in recs:
        n = min(160, r['to'] - r['frm'] + 1)
        for c in r['cur'][:2] + r['cur'][3:] + r['col']:     # the texture slot is not drawn
            if c != NONE:
                need[c] = max(need.get(c, 0), n)
    return 2 + RECORD * len(recs) + sum(need.values()), need


def project(x, y, z):
    """The battle camera at the TI's scale, as effect_anim draws it (no rounding)."""
    sx, sy = A.camera()(x, y, z)
    return sx * SCALE, sy * SCALE


def main():
    cue = sys.argv[1]
    disc, files = extract.disc_files(cue)
    if sys.argv[2] == '--sizes':
        tot = 0
        rows = []
        for e in CARRIERS:
            acts, _ = actors(disc, files, e)
            recs = [record(a) for a in acts]
            n, need = size(recs) if recs else (0, {})
            tot += n
            rows.append(dict(id='E%03d' % e, actors=len(recs), curves=len(need), bytes=n,
                             frames=max([r['to'] for r in recs] or [0])))
            print('E%03d  %d actors  %2d curve rows  %5d bytes' % (e, len(recs), len(need), n))
        print('total %d bytes over %d effects' % (tot, sum(1 for r in rows if r['actors'])))
        json.dump(rows, open(HERE / 'x' / 'sizes.json', 'w'), indent=1) if (HERE / 'x').is_dir() else None
        return
    out = Path(sys.argv[2])
    ids = [int(s.lstrip('E')) for s in sys.argv[3:]]
    h = ['/* Generated by pack.py from the disc: do not edit, do not commit (Square data). */',
         '#define RS_EFFECTS %d' % len(ids)]
    ref = ['/* Generated by pack.py: the decoder\'s own lattice through the battle camera,',
           ' * x 0.55, in 1/16 px, for the PC test. */']
    eff = []
    refs = []
    for e in ids:
        acts, cur = actors(disc, files, e)
        recs = [record(a) for a in acts]
        used = sorted({c for r in recs for c in r['cur'] + r['col'] if c != NONE})
        for c in used:
            h.append('static const unsigned char rs_e%03d_c%d[160] = {%s};' % (
                e, c, ','.join(str(b) for b in (cur[c] if c < len(cur) else [0] * 160))))
        h.append('static const unsigned char *const rs_e%03d_curves[16] = {%s};' % (
            e, ','.join(('rs_e%03d_c%d' % (e, c)) if c in used else '0' for c in range(16))))
        h.append('static const RsActor rs_e%03d_actors[%d] = {' % (e, len(recs)))
        for r in recs:
            h.append('  {%d,%d,{%s},{%s},{%s},{%s},{%s},%d},' % (
                r['frm'], r['to'], ','.join(map(str, r['vals'])), ','.join(map(str, r['spawn'])),
                ','.join(map(str, r['cur'])), ','.join(map(str, r['col'])), ','.join(map(str, r['bright'])),
                r['gain']))
        h.append('};')
        last = max(r['to'] for r in recs)
        eff.append('  {%d,%d,%d,rs_e%03d_actors,rs_e%03d_curves}' % (e, len(recs), last, e, e))
        # The reference: every actor's 72 points, every frame it is alive.
        pts = []
        for a in acts:
            for step in range(a['to'] - a['frm']):
                (ox, oy, oz), _, _ = a['stack'].origin(step)
                lat = a['stack'].lattice(step)
                for row in lat:
                    for (x, y, z) in row:
                        sx, sy = project(x + ox, y + oy, z + oz)
                        pts += [int(round(sx * 16)), int(round(sy * 16))]
        refs.append((e, pts))
        ref.append('static const short rs_ref_e%03d[%d] = {%s};' % (e, len(pts), ','.join(map(str, pts))))
    h.append('static const RsEffect rs_effects[RS_EFFECTS] = {')
    h += [x + ',' for x in eff]
    h.append('};')
    out.write_text('\n'.join(h) + '\n')
    ref.append('static const short *const rs_refs[%d] = {%s};' % (len(ids), ','.join('rs_ref_e%03d' % e for e, _ in refs)))
    ref.append('static const long rs_ref_n[%d] = {%s};' % (len(ids), ','.join(str(len(p)) for _, p in refs)))
    (out.parent / 'rs_ref.h').write_text('\n'.join(ref) + '\n')


if __name__ == '__main__':
    main()
