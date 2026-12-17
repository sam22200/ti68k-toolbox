#!/usr/bin/env python3
"""The surface effects' cost model against the engine: each effect alone on Gariland, measured
on the shipped packages under ti3ds-pc (the real AMS, datasheet cycles), still and while the
camera pans, against what the engine charges its frame budget for it.

The model: studio/effects.py TI_K (surface_fx.cost_k, compiled into surface.inc's surf_costs:
W->left is charged it for each effect drawn standing), PAN_K (surface_fx.pan_cost_k, its
surf_pcosts: the same while the camera pans) and surface.inc SURF_SLIDE_K (charged on a pan
frame for a water plane slid with the scene: only when an effect reads it panning, not one
drawn by its tiles then, effects.PAN_LIVE / PAN_LIGHT). The draw picks a duo or a trio from these
figures, so a model too cheap lets a frame go over 360k.

Each run starts from Ramza's first menu with no layer (check_fluidity.base_state), forces one
effect (State.dbg_surf), lets it settle, then profiles STILL emulated frames standing, or
GLIDE's game frames of a camera glide ([ESC], LEFT held): the glide steps a game frame at a time, so every run profiles the same camera positions whatever
its pace (a fixed window of emulated frames cut the glide elsewhere: +-11k of noise). A
frame's work is the profiled cycles minus the idle loop (the hottest RAM address of the base
run, +-64 bytes: the battle busy-waits for the plane switch) and minus the interrupts (the
addresses whose cycles are the same, within 2 %, in every still run: time-driven, ~2.3M a window, the
grayscale driver; the 360k budget already leaves them out), divided by the game frames
(State.tick). An effect's cost
is its work over the base run's, per draw (Surf.shown). Water layers give the map's glints
back (surface.inc surf_dark), so their figure is net of them, as the frame is.

Fails when no effect drew (nothing measured), and when the model is too cheap: measured above model x TOL and by more than MIN_K
(PAN_MIN_K panning), still (per draw, against TI_K) or panning (per game frame, against SURF_SLIDE_K for a slid plane
plus PAN_K per draw). A model too dear is listed, not failed: a rare or rhythmic effect
(15, 58...) is priced at its full frame, which a 2-second window averages away. Effects that
do not draw on Gariland (no water of their kind) are listed as not measured.

The raw measures are cached per packages in KEEP/raw-KEY.json: a second run only compares
(< 2 s); --remeasure plays them again. ~1 min after packages and ram-check's states.

    check_fx_costs.py CORE.89g CHAPTER.89g SPEC.json [--remeasure] [--ids ID...]
"""
import argparse
import json
import re
import struct
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
FFT = HERE.parent
sys.path[:0] = [str(FFT / 'studio'), str(FFT / 'tools')]
import check_fx_limits as L
import check_fluidity as F

SETTLE = 40                  # emulated frames the forced effect settles (cut, anchors) before
STILL = 240                  # emulated frames profiled standing (~120 game frames: a window's
                             # ends cut a game frame, +-6k at 120 emulated frames)
GLIDE = (9, 39)              # the game frames profiled of Gariland's glide (LEFT held from
                             # Ramza's menu: the same camera at each whatever the pace): its fast
                             # stretch, 3-10 px a frame; it pauses on frames 4 and 8 (a still frame:
                             # the plane is cut), sometimes 39, then creeps a pixel a frame
TOL, MIN_K = 1.10, 3         # too cheap: over the model by 10 % and 3k (piste 8, 2026-12-16)
PAN_MIN_K = 6                # ...panning, 6k: 30 game frames, the ends' noise 4k (sd between builds)
PAUSES = 2                   # still game frames the glide may take in GLIDE (it varies by run)
JOBS = 8                     # ti3ds-pc servers at once
SLIDE_K = int(re.search(r'#define SURF_SLIDE_K (\d+)', (FFT / 'surface.inc').read_text())[1])


def glide(emu, upto, cb=None):
    """LEFT held from Ramza's menu (after [ESC]), an emulated frame at a time until `upto`
    game frames have passed: [the camera at each game frame]; cb(n) at each new game frame."""
    cam = lambda: struct.unpack('>hh', emu.mem(emu.addr('camx'), 4))
    emu.post('/hold?key=ESC&down=1'); emu.frames(6); emu.post('/hold?key=ESC&down=0'); emu.frames(20)
    emu.post('/hold?key=LEFT&down=1')
    t0, seen = emu.read('tick'), [cam()]
    for _ in range(12 * upto):
        emu.frames(1)
        n = (emu.read('tick') - t0) & 0xFF
        while len(seen) <= n:
            seen.append(cam())
            if cb:
                cb(len(seen) - 1)
        if n >= upto:
            break
    emu.post('/hold?key=LEFT&down=0')
    return seen


def run(base, lay, image, cat, fx, pan):
    """One effect (None: the base) measured standing, or over the game frames pan = (first,
    last) of the glide: raw numbers."""
    import ti3ds_fft as t3
    emu = t3.Emu.start(str(base))
    try:
        emu.datasheet(True)
        emu.find_state()
        if fx:
            emu.post('/mem?addr=%d' % emu.addr('dbg_surf'), bytes([cat.index(fx) + 1]))
        emu.frames(SETTLE)
        st = L.layer_state(emu, image) if fx else None
        surf = wet = None
        if st is not None:
            at = [a for s, a in L.heap_blocks(emu.host, True) if image <= s <= image + 4][0]
            surf = struct.unpack('>I', emu.mem(at + lay['surf'], 4))[0]
            wet = struct.unpack('>I', emu.mem(surf + lay['wet'], 4))[0] != 0
        shown = lambda: emu.mem(surf + lay['shown'], 1)[0] if surf else 0
        mark = {}

        def cb(n):                            # the profile over game frames [first, last)
            if n == pan[0]:
                mark['s0'] = shown(); emu.post('/profile?on=1')
            elif n == pan[1]:
                emu.post('/profile?on=0'); mark['s1'] = shown()
        if pan:
            path = glide(emu, pan[1], cb)[pan[0]:pan[1] + 1]
            draws, frames = (mark['s1'] - mark['s0']) & 0xFF, pan[1] - pan[0]
        else:
            path = None
            s0, t0 = shown(), emu.read('tick')
            emu.post('/profile?on=1'); emu.frames(STILL); emu.post('/profile?on=0')
            draws, frames = (shown() - s0) & 0xFF, (emu.read('tick') - t0) & 0xFF
        prof = emu.get('/profile'); emu.post('/profile?free=1')
        return dict(fx=fx, pan=bool(pan), kept=st and st['kept'], wet=wet, path=path,
                    draws=draws, frames=frames, total=prof['total'], ram=prof['ram'])
    finally:
        emu.stop()


def glide_frames(base):
    """GLIDE, checked: the base's camera moves on each of its game frames."""
    import ti3ds_fft as t3
    emu = t3.Emu.start(str(base))
    try:
        emu.datasheet(True)
        emu.find_state()
        emu.frames(SETTLE)
        seen = glide(emu, GLIDE[1] + 1)
    finally:
        emu.stop()
    still = [n for n in range(GLIDE[0], GLIDE[1] + 1) if seen[n] == seen[n - 1]]
    assert len(still) <= PAUSES, 'the glide changed: game frames %s of %d-%d keep the camera still (%s)' % (
        still, GLIDE[0], GLIDE[1], seen)    # a pause or two is the camera's (frame 39 sometimes)
    return GLIDE


def measure(base, ids):
    lay = json.loads((HERE / 'data/surface_layout.json').read_text())
    image, cat = L.surf_image_bytes(), __import__('surface_fx').catalogue()
    span = glide_frames(base)
    jobs = [(f, p) for p in (None, span) for f in [None] + ids]
    with ThreadPoolExecutor(JOBS) as ex:
        return list(ex.map(lambda j: run(base, lay, image, cat, *j), jobs))


def irq_addresses(still, hot):
    """The interrupts' addresses: within 2 % of the same cycles in every still run (a fixed
    window of time: an interrupt that lands mid-loop moves a count by one pass), outside the
    idle loop -- time-driven, whatever the effect and the pace."""
    d = [dict(map(tuple, r['ram'])) for r in still]
    out = set()
    for a in d[0]:
        v = [x.get(a, 0) for x in d]
        if not hot - 64 <= a < hot + 64 and min(v) > 0 and max(v) <= 1.02 * min(v):
            out.add(a)
    return out


def works(group, hot, irq):
    """{fx: (work a game frame, the run)}: each run's cycles, its idle loop and its interrupts
    out; the mean interrupt cycles of a run."""
    res, ic = {}, []
    for r in group:
        x = dict(map(tuple, r['ram']))
        i = sum(x.get(a, 0) for a in irq)
        ic.append(i)
        res[r['fx']] = ((r['total'] - sum(c for a, c in x.items() if hot - 64 <= a < hot + 64) - i) / max(r['frames'], 1), r)
    return res, sum(ic) / len(ic)


def same_glide(a, b):
    """The same glide over the profiled frames: its ends within a game frame of the base's (the
    camera is read between emulated frames: a game frame's position can be seen a frame late,
    or torn between camx and camy)."""
    a, b = [tuple(x) for x in a], [tuple(x) for x in b]
    return a[1] in b[:3] and a[-2] in b[-3:]


def compare(raw):
    """(table rows, failures, notes)."""
    import surface_fx, effects
    still = [r for r in raw if not r['pan']]
    pan = [r for r in raw if r['pan']]
    hot = max(dict(map(tuple, still[0]['ram'])).items(), key=lambda ac: ac[1])[0]
    irq = irq_addresses(still, hot)
    ws, irq_s = works(still, hot, irq)
    wp, irq_p = works(pan, hot, irq)
    fails, notes, rows = [], [], []
    if len({r['frames'] for r in still}) < 2:
        notes.append('every still run kept one pace: the interrupts cannot be told from the work')
    b_s, b_p = ws[None][0], wp[None][0]
    absent = []
    for f in [r['fx'] for r in still[1:]]:
        (w, r), (pw, pr) = ws[f], wp[f]
        if not r['draws'] or not r['kept']:
            absent.append(f)
            continue
        m = surface_fx.cost_k(f)
        k = (w - b_s) * r['frames'] / r['draws'] / 1000
        pk = (pw - b_p) / 1000
        slid = bool(pr['wet']) and f not in effects.PAN_LIVE + effects.PAN_LIGHT   # surface.inc SN_PWET
        pm = SLIDE_K * slid + surface_fx.pan_cost_k(f) * pr['draws'] / max(pr['frames'], 1)
        rows.append(dict(fx=f, model=m, still=round(k, 1), pan=round(pk, 1), pan_model=round(pm, 1),
                         pan_draws=pr['draws'], pan_frames=pr['frames'], wet=pr['wet'], fps=r['frames']))
        if k > m * TOL and k - m > MIN_K:
            fails.append('%s still: %.1fk a draw, the model %dk (TI_K too cheap)' % (f, k, m))
        if not same_glide(pr['path'], wp[None][1]['path']):
            notes.append('%s: another glide than the base\'s (the pan not compared)' % f)
        elif pk > pm * TOL and pk - pm > PAN_MIN_K:
            fails.append('%s panning: %.1fk a frame, the model %.1fk (%s%d/%d draws x %dk)' % (
                f, pk, pm, 'slide %dk + ' % SLIDE_K if slid else '', pr['draws'], pr['frames'], surface_fx.pan_cost_k(f)))
    notes.append('not drawn on Gariland (not measured): %s' % ' '.join(absent))
    notes.append('interrupts %.2fM a still run, %.2fM a glide (%d addresses); base work %.0fk still, %.0fk panning a frame'
                 % (irq_s / 1e6, irq_p / 1e6, len(irq), b_s / 1000, b_p / 1000))
    return rows, fails, notes


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('core'); ap.add_argument('chapter'); ap.add_argument('spec', type=Path)
    ap.add_argument('--ram-cache', type=Path, default=HERE / 'x/ram-check')
    ap.add_argument('--keep', type=Path, default=HERE / 'x/fx-costs')
    ap.add_argument('--remeasure', action='store_true', help='play the runs again despite the cache')
    ap.add_argument('--ids', nargs='+', help='these effects only (not cached)')
    a = ap.parse_args()
    import surface_fx
    a.keep.mkdir(parents=True, exist_ok=True)
    a.ram_cache.mkdir(parents=True, exist_ok=True)
    key, state = F.gariland(a.core, a.chapter, a.spec, a.ram_cache)
    if state is None:
        return 1
    cache = a.keep / ('raw-%s.json' % key)
    if a.ids or a.remeasure or not cache.exists():
        base = a.keep / ('menu-%s.t3s' % key)
        if not base.exists():
            F.base_state(str(state), base, 'cost' + key[:6], (1 | 1 << 6, 1), dest=[0, 0])
        raw = measure(base, a.ids or list(surface_fx.catalogue()))
        if not a.ids:
            cache.write_text(json.dumps(raw))
    else:
        raw = json.loads(cache.read_text())
    rows, fails, notes = compare(raw)
    if not rows:                              # a run that drew nothing proves nothing
        fails.append('no effect measured on Gariland: the forced effects drew nothing')
    out = ['| effect | model k | still k/draw | panning k/frame | pan model k | pan draws | wet plane |',
           '|---|---|---|---|---|---|---|']
    for r in sorted(rows, key=lambda r: r['still'] - r['model'], reverse=True):
        out.append('| %s | %d | %.1f | %.1f | %.1f | %d/%d | %s |' % (r['fx'], r['model'], r['still'], r['pan'],
                   r['pan_model'], r['pan_draws'], r['pan_frames'], 'yes' if r['wet'] else ''))
    (a.keep / 'report.md').write_text('\n'.join(out + [''] + notes) + '\n')
    (a.keep / 'result.json').write_text(json.dumps(dict(key=key, slide_k=SLIDE_K, rows=rows, fails=fails, notes=notes), indent=1))
    for n in notes:
        print('fx-costs:', n)
    for f in fails:
        print('FAIL', f)
    print('fx-costs: %d effects measured on Gariland, %s (table: %s)'
          % (len(rows), '%d too cheap' % len(fails) if fails else 'every model holds', a.keep / 'report.md'))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
