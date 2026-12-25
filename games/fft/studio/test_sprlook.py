#!/usr/bin/env python3
"""The console's own sprite converter (tools/ti3ds/src/studio_sprlook.inc) against units.sprite,
pixel for pixel, on the files the PC sends it: every open character's look poses under random
knobs, and the portraits. A rule changed on one side only fails here.

usage: test_sprlook.py [--all]   (one character in eleven, 2 s; --all: every one, 10 s)"""
import ctypes
import random
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import numpy as np                # noqa: E402
import spritestudio as ss         # noqa: E402
import sprite_tds as st           # noqa: E402

SRC = ss.ROOT / 'tools/ti3ds/src/studio_sprlook.inc'
INTS = ('light', 'contrast', 'vote', 'line', 'ffline', 'skin', 'eyes', 'eye_guard', 'hair', 'clothes', 'materials',
        'eye_h', 'eye_gap', 'eye_dy', 'glint', 'eye_mid', 'eye_dx')


class Look(ctypes.Structure):
    _fields_ = [('scale', ctypes.c_double), ('fill', ctypes.c_double)] + [(k, ctypes.c_int) for k in INTS]


def unspp(b):
    """(frames, palette) of an SPP1 file, read as the console reads it."""
    n, nc, w, h = struct.unpack_from('<4H', b, 4)
    pal = struct.unpack_from('<%dH' % nc, b, 12)
    offs = list(struct.unpack_from('<%dI' % n, b, 12 + 2 * nc)) + [len(b)]
    out = []
    for a, e in zip(offs, offs[1:]):
        px = bytearray()
        while a < e and len(px) < w * h:
            c = b[a]; a += 1
            if c < 128:
                px += b[a:a + c + 1]; a += c + 1
            else:
                px += bytes(c - 126)
        out.append(np.frombuffer(bytes(px), np.uint8).reshape(h, w))
    return out, pal


def main():
    t0, rng, n = time.time(), random.Random(1), 0
    knobs = {k['key']: k for k in ss.LOOK_KNOBS}
    assert set(knobs) == set(INTS) | {'scale', 'fill'}, 'a knob the console does not know'
    with tempfile.TemporaryDirectory() as d:
        c = Path(d) / 'l.c'
        c.write_text('#include "%s"\nint look(const unsigned char*s,int w,int h,int ox,int oy,const unsigned short*p,'
                     'const char*t,const SprLook*k,void*o){SprFace f;return spr_face_read(t,&f)?spr_look_render(s,w,h,ox,oy,p,&f,k,o):-1;}\n'
                     'int body(const unsigned char*s,int w,int h,int ox,int oy,const unsigned short*p,int m,const SprLook*k,void*o){return spr_body_render(s,w,h,ox,oy,p,m,k,o);}\n'
                     'void port(const unsigned char*s,const unsigned short*p,int a,int b,int c,void*o){spr_portrait_render(s,p,a,b,c,o);}\n' % SRC)
        subprocess.run(['cc', '-O2', '-Wall', '-Werror', '-ffp-contract=off', '-shared', '-fPIC', str(c), '-o', d + '/l.so', '-lm'], check=True)
        lib = ctypes.CDLL(d + '/l.so')
        for p in ss.persons()[::1 if '--all' in sys.argv else 11]:
            if not p['opens'] or ss.fmb_of(p['canonical']):
                continue
            i = p['canonical']
            pids = [q for q in list(st.REPS) + ['2', '3', '4', '10', '11', '36', '90', '137'] if ss.ti_frame(i, q)[0] is not None]
            if not pids:
                continue
            blob, meta = st.look_src(i, pids)
            assert blob, (p['key'], 'no source for the console')
            frames, pal = unspp(blob)
            box, *per = meta.split(';')
            ox, oy = map(int, box.split(','))
            pal = (ctypes.c_ushort * 16)(*pal)
            for t in range(3):
                at = {k: rng.randrange(len(v['values'])) if t else [ss.look_norm(None)[k] == x for x in v['values']].index(True)
                      for k, v in knobs.items()}
                raw = {k: float(st.raw_values(v).split('|')[at[k]]) for k, v in knobs.items()}
                look = {k: v['values'][at[k]] for k, v in knobs.items()}
                kn = Look(raw['scale'], raw['fill'], *(int(raw[k]) for k in INTS))
                for q, f, m in zip(pids, frames, per):
                    out = np.empty((26, 16), np.int8)
                    ok = lib.look(f.ctypes.data_as(ctypes.c_char_p), f.shape[1], f.shape[0], ox, oy, pal, m.encode(), ctypes.byref(kn),
                                  out.ctypes.data_as(ctypes.c_void_p))
                    want = ss.ti_frame(i, q, look)[0]
                    assert ok >= 0 and bool(ok) == (want is not None), (p['key'], q, look)
                    if ok and not (out == want).all():
                        raise AssertionError((p['key'], q, look, np.argwhere(out != want)[:6].tolist()))
                    n += 1
            pf = st.portrait_files(p['key'], i, ss.portrait_norm(None))
            (s,), pp = unspp(pf[p['key'] + '/psrc.spp'])
            v = [rng.choice(k['values']) for k in ss.PORTRAIT_KNOBS]
            out = np.empty((29, 32), np.int8)
            lib.port(s.ctypes.data_as(ctypes.c_char_p), (ctypes.c_ushort * 16)(*pp), *v, out.ctypes.data_as(ctypes.c_void_p))
            want = ss.portrait_ti(i, dict(zip((k['key'] for k in ss.PORTRAIT_KNOBS), v)))
            assert (out == want).all(), (p['key'], 'portrait', v)
        # every pose the animations page shows (src.txt, src.spp), event poses included, under
        # the look in force: what the console draws there without waiting for the PC
        for key in ('algus', 'alma', 'cyoko') + (('ramza', 'delita', 'dycedarg', 'dora2') if '--all' in sys.argv else ()):
            i = ss.person(key)['canonical']
            pids = [str(f) for f in range(1, 140)] + ['E%d:%d' % (b, f) for b in (3, 6, 14) for f in range(210, 216)]
            pids = [q for q in pids if ss.ti_frame(i, q)[0] is not None][::1 if '--all' in sys.argv else 5]
            got = st.all_src('', i, pids)
            frames, pal = unspp(got['src.spp'])
            box, *per = got['src.txt'].decode().splitlines()
            ox, oy, *milli = map(int, box.split(','))
            assert len(per) == len(frames) == len(pids) > 8 and '-' not in per, (key, per.count('-'))
            pal = (ctypes.c_ushort * 16)(*pal)
            look = ss.look_norm(dict(ss.look_of(key) or {}, light=-1, contrast=2))
            raw = {k: float(st.raw_values(v).split('|')[v['values'].index(look[k])]) for k, v in knobs.items()}
            kn = Look(raw['scale'], raw['fill'], *(int(raw[k]) for k in INTS))
            for q, f, m in zip(pids, frames, per):
                if m == '-':
                    continue
                out = np.empty((64, 64) if milli else (26, 16), np.int8)
                at = f.ctypes.data_as(ctypes.c_char_p), f.shape[1], f.shape[0], ox, oy, pal
                res = out.ctypes.data_as(ctypes.c_void_p)
                ok = lib.body(*at, milli[0], ctypes.byref(kn), res) if milli else lib.look(*at, m.encode(), ctypes.byref(kn), res)
                want = ss.ti_frame(i, q, look)[0]
                assert want is None or ok > 0 and (out == want).all(), (key, q, 'the animations page')
                n += 1
        seen = set()                            # the monsters' wide body, every family, its shipped frames
        for p in ss.persons():
            fam = ss.fmb_of(p['canonical'])
            if not p['opens'] or not fam:
                continue
            i = p['canonical']; seen.add(fam[0])
            pids = [str(q) for q in ss.native_frames(i)][::1 if '--all' in sys.argv else 7]
            blob, meta = st.look_src(i, pids)
            assert blob, (p['key'], 'no source for the console')
            frames, pal = unspp(blob)
            ox, oy, milli, bx, by = map(int, meta.split(','))
            pal = (ctypes.c_ushort * 16)(*pal)
            mk = {k['key']: k for k in ss.FMB_KNOBS}
            for t in range(4):
                look = {k: ss.units.LOOK[k] if not t else rng.choice(v['values']) for k, v in mk.items()}
                raw = {k: float(st.raw_values(v).split('|')[v['values'].index(look[k])]) for k, v in mk.items()}
                kn = Look(0, raw['fill'], *(int(raw.get(k, 0)) for k in INTS))
                for q, f in zip(pids, frames):
                    out = np.empty((64, 64), np.int8)
                    ok = lib.body(f.ctypes.data_as(ctypes.c_char_p), f.shape[1], f.shape[0], ox, oy, pal, milli, ctypes.byref(kn),
                                  out.ctypes.data_as(ctypes.c_void_p))
                    want = ss.ti_frame(i, q, look)[0]
                    assert ok or want is None, (p['key'], q, look)
                    if want is not None and not (out == want).all():
                        raise AssertionError((p['key'], q, look, np.argwhere(out != want)[:6].tolist()))
                    n += 1
        assert len(seen) >= 14, seen
    print('console look = PC look: %d pictures, %.1f s' % (n, time.time() - t0))


if __name__ == '__main__':
    main()
