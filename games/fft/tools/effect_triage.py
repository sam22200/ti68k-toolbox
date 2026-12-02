#!/usr/bin/env python3
"""Price every effect of the disc BEFORE ripping it, from its drawn area.

WHY. An effect's archive cost is ~4 KB and its RAM cost is zero whatever the
count (`campaign/COMBAT_FX.md`, 2026-12-02), so neither bounds how many can
ship. What bounds it is the frame budget, and the frame budget is spent on
PIXELS: measured on the nine shipped banks, a wash frame costs about

    315,000 + 29.4 * (area of the biggest drawn box)        cycles

(least squares on nine points, worst residual 33k). The accepted ceiling for a
frame that draws an effect is 418,810 (2026-12-01), i.e. about 3,500 px, and the
ordinary 360,000 budget is about 1,500. Flare, at 7,623 px, is 557,072 and is
the reason this file exists: it was ripped, shipped and only then measured.

The area needs no rip -- `effect_anim.render` gives the frames, and the box is
the same computation `effect_export` does. 4 to 5 seconds an effect, so the
whole disc is minutes. Every figure here is an UPPER BOUND: it renders every
layer, where a rip keeps a few (`--keep`) and may shrink (`--scale`).

    effect_triage.py --all --out x/triage.json      the 401 used slots
    effect_triage.py 163 164 --keep 163=0,2,3,4,5,6,9,10
"""
import argparse, json, sys, traceback
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor, as_completed

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parents[2] / '.claude/skills/ti-port-ps1/scripts'))

FLOOR, PER_PX = 315079.0, 29.4          # the fit; COMBAT_FX.md 2026-12-02
BUDGET, CEILING = 360000, 418810

_disc = _files = None


def _open():
    global _disc, _files
    if _disc is None:
        import core_audit, extract
        _disc, _files = extract.disc_files(str(core_audit.DEFAULT_DISC))
    return _disc, _files


def measure(eid, keep=None, scale=None, halo=12):
    """(frames shown, mean area, max area) of one effect, or None if it draws nothing."""
    import numpy as np
    import effect_anim as A
    from effect_export import luminance, dilate
    disc, files = _open()
    key = 'EFFECT/E%03d.BIN' % eid
    if key not in files:
        return None
    raw = disc.read(*files[key])
    sec = A.sections(raw)
    fr, seqs, cs = A.frames(sec[0]), A.script(sec[1]), A.cast(sec[3])
    CANVAS_H = 3 * A.TI_H
    feet = (A.TI_W // 2, CANVAS_H - A.TI_H // 2)
    ims = A.render(raw, fr, seqs, cs, (A.TI_W, CANVAS_H), feet,
                   scale if scale else A.TI_SCALE, sec, True,
                   effect_id=eid, eye=True, keep=A.parse_keep(keep) if keep else None)
    if not ims:
        return None
    first, last, _ = A.ti_window(ims, halo)
    shown = ims[::2][first:last + 1]
    areas = []
    for im in shown:
        l = luminance(im)
        hm = l > halo
        drawn = hm | (dilate(hm) & ~hm)
        if not drawn.any():
            continue
        ys, xs = np.nonzero(drawn)
        x0 = int(xs.min()) & ~7
        areas.append((int(xs.max()) + 1 - x0) * (int(ys.max()) + 1 - int(ys.min())))
    if not areas:
        return None
    return len(shown), sum(areas) // len(areas), max(areas)


def one(job):
    eid, keep, scale = job
    try:
        r = measure(eid, keep, scale)
    except Exception:
        return {'id': eid, 'error': traceback.format_exc().strip().splitlines()[-1]}
    if not r:
        return {'id': eid, 'error': 'draws nothing'}
    n, mean, mx = r
    return {'id': eid, 'frames': n, 'area_mean': mean, 'area_max': mx,
            'peak': int(FLOOR + PER_PX * mx)}


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('ids', nargs='*', type=int)
    ap.add_argument('--all', action='store_true', help='every used slot of the disc')
    ap.add_argument('--generators', action='store_true', help='only the overlay slots (effect_catalog.py)')
    ap.add_argument('--pictures', action='store_true', help='only the slots with no overlay: the banks\' vivier')
    ap.add_argument('--keep', action='append', default=[], metavar='ID=LIST')
    ap.add_argument('--scale', action='append', default=[], metavar='ID=F')
    ap.add_argument('--jobs', type=int, default=8)
    ap.add_argument('--out', type=Path)
    ap.add_argument('--resume', action='store_true',
                    help="reprend: les effets deja dans --out ne sont pas remesures")
    a = ap.parse_args()

    import effect_catalog as C
    sizes = C.sizes()
    ids = a.ids
    if a.all or a.generators or a.pictures:
        ov = C.overlays()
        ids = [n for n in range(512) if sizes[n]
               and not (a.generators and n not in ov)
               and not (a.pictures and n in ov)]
    keeps = dict(kv.split('=', 1) for kv in a.keep)
    scales = dict(kv.split('=', 1) for kv in a.scale)
    # A SCAN IS RESUMABLE AND WRITES AS IT GOES. A render averages 45 seconds --
    # some effects carry hundreds of frames -- so the whole disc is a twenty
    # minute run, and a run that only writes at the end loses everything when
    # the session it was launched from goes away. Each result is appended to
    # --out as soon as it lands, and --resume skips what is already there.
    rows = []
    if a.resume and a.out and a.out.exists():
        rows = json.loads(a.out.read_text())
        done = {r['id'] for r in rows if 'peak' in r}
        ids = [n for n in ids if n not in done]
        rows = [r for r in rows if r['id'] not in set(ids)]
        print('reprise: %d deja mesures, %d restants' % (len(rows), len(ids)), file=sys.stderr)
    jobs = [(n, keeps.get(str(n)), float(scales[str(n)]) if str(n) in scales else None)
            for n in ids]

    # as_completed order, not map order: a slow effect early on must not hold
    # back every result behind it.
    with ProcessPoolExecutor(max_workers=a.jobs) as ex:
        futures = {ex.submit(one, j): j[0] for j in jobs}
        for i, f in enumerate(as_completed(futures), 1):
            r = f.result()
            r['bytes'] = sizes[r['id']]
            rows.append(r)
            if a.out:
                a.out.write_text(json.dumps(rows, indent=1))
            print('\r  %d/%d' % (i, len(jobs)), end='', file=sys.stderr, flush=True)
    print('', file=sys.stderr)

    ok = sorted((r for r in rows if 'peak' in r), key=lambda r: r['peak'])
    bad = [r for r in rows if 'peak' not in r]
    print('%-6s %6s %8s %8s %9s  %s' % ('effet', 'img', 'aire_moy', 'aire_max', 'pic', 'verdict'))
    for r in ok:
        v = 'OK' if r['peak'] <= BUDGET else ('limite' if r['peak'] <= CEILING else 'TROP GROS')
        print('E%03d  %6d %8d %8d %9d  %s'
              % (r['id'], r['frames'], r['area_mean'], r['area_max'], r['peak'], v))
    for r in bad:
        print('E%03d  %s' % (r['id'], r['error']))
    print('\n%d sous %d, %d entre %d et %d, %d au-dessus, %d muets'
          % (sum(1 for r in ok if r['peak'] <= BUDGET), BUDGET,
             sum(1 for r in ok if BUDGET < r['peak'] <= CEILING), BUDGET, CEILING,
             sum(1 for r in ok if r['peak'] > CEILING), len(bad)))


if __name__ == '__main__':
    main()
