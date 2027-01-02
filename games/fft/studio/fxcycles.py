"""E4 of the Effects Studio (EFFECT_STUDIO.md): what an effect costs the 68000.

The battle-fx carrier of `campaign/check_capacity_render.py` -- the battle itself, the
thirteen-actor worst-case board, the shipping effect flags (FFT_COMBAT_FX, FFT_FX_KEEP,
FFT_FX_BAKED, FFT_FX_BANKS, FFT_FX_IMAGE) -- built twice, for the PC and for the TI, the TI
binary run under `ti-cycles` (datasheet cycles), the two screens' checksums compared. The
bank under test is staged through `--arena-dir`: its export and an `ffex` index naming it
replace the chapter's own, nothing in the repository is touched. A shipped effect (bank or
native program) is measured from the chapter's own data.

The budgets (campaign/COMBAT_FX.md): 418,810 cycles on the frames that draw is the accepted
peak (Meteor, 2026-12-01); a new effect is authored against about 310,000, the rest of the
frame being the battle's own."""
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

import fxstudio as F

ACCEPTED_PEAK = 418810
AUTHOR_BUDGET = 310000
FLAGS = ['--combat-fx', '--fx-keep', '--fx-baked', '--fx-banks', '--fx-image']


def _values(log):
    return [int(v, 16) for v in re.findall(r'value: .*?\(0x([0-9a-f]+)\)', log)]


def measure(eid, variant=None, rows=None, log=print):
    """Cycles a frame of one effect's cast: the shipped export, the candidate ('normale') or a
    recorded variant (fxdecide). Returns and stores the figures beside the film (the
    variant's meta.json, else EID/cycles.json)."""
    import effect_review as R
    import fxdecide as D
    rows = rows or F.catalogue()
    r = next(x for x in rows if x['id'] == eid)
    eid_n, abil = r['effect'], r['ability']
    if abil is None:
        raise ValueError('%s : pas de capacité qui le joue' % eid)
    with tempfile.TemporaryDirectory(prefix='fxcycles-') as tmp:
        tmp = Path(tmp)
        cmd = [R.PY, R.CAMPAIGN / 'check_capacity_render.py', '--out', tmp / 'out', '--case', 'battle-fx',
               '--fx-abil', '0x%03x' % abil, '--measure-only', '--report-only', *FLAGS]
        what = 'livré'
        ticks = (r['shipped'] or {}).get('ticks') or 0
        if variant or not r['shipped']:
            if variant and variant != 'normale':
                v = D.load(eid)['variants'][variant]
                args, pool, what = v['args'], json.loads(F.SHIPPED.read_text())['pools'].get(v['pool'], v['pool']), variant
            else:
                args, pool, what = [], R.POOL, 'normale'
            arena = tmp / 'arena'
            arena.mkdir()
            name = 'ffe%03d' % eid_n
            bank, size, images, ticks, head = R.export(eid_n, arena / (name + '.bin'), ['--pool', pool, '--sizes', tmp / 'sizes.json'] + args)
            land = json.loads((tmp / 'sizes.json').read_text())['land']
            R.sh([R.PY, R.HERE / 'effect_index.py', arena / 'ffex.bin', '%#05x:%s:%d:%d' % (abil, name, min(head or 82, R.CAM_REACH),
                                                                                                  0x80 | land if land else 0)])
            cmd += ['--arena-dir', arena]
        frames = max(90, (ticks or 0) + 60)
        cmd += ['--fx-frames', str(frames)]
        p = subprocess.run([str(c) for c in cmd], cwd=R.CAMPAIGN, capture_output=True, text=True)
        logf = tmp / 'out' / 'battle-fx.log'
        text = logf.read_text() if logf.exists() else ''
        if p.returncode:
            raise RuntimeError('carrier: %s' % (p.stdout + p.stderr).strip().splitlines()[-1][:300])
        vals = _values(text)[:-2]
        # (mode, cost) a frame; mode's top bit marks a cold frame (the scenario's load, a
        # bank's unpack on the wind-up): priced apart, never the effect's peak
        cold = [m >> 31 for m in vals[0::2]]
        every = vals[1::2]
        costs = [c for c, k in zip(every, cold) if not k]
        res = json.loads((tmp / 'out' / 'results.json').read_text())[0]
    drawing = [c for c in costs if c > 0]
    out = dict(variant=what, frames=frames, peak=max(costs), average=sum(costs) // len(costs),
               cold_peak=max([c for c, k in zip(every, cold) if k], default=0), cold_frames=sum(cold),
               ordinary_peak=res['ordinary_peak_cycles'], checksum_pc_ti=res['checksum'],
               over_accepted=max(costs) > ACCEPTED_PEAK, over_author=max(costs) > AUTHOR_BUDGET,
               per_frame=every, cold=[i for i, k in enumerate(cold) if k], frames_measured=len(drawing))
    if variant and variant != 'normale':
        mp = D.variant_dir(eid, variant) / 'meta.json'
        m = json.loads(mp.read_text()) if mp.exists() else {}
        m['cycles'] = {k: v for k, v in out.items() if k not in ('per_frame', 'cold')}
        mp.parent.mkdir(parents=True, exist_ok=True)
        mp.write_text(json.dumps(m, indent=1))
    else:
        F.film_dir(eid).mkdir(parents=True, exist_ok=True)
        (F.film_dir(eid) / 'cycles.json').write_text(json.dumps(out, indent=1))
    log('%s %s : pic %d cycles (%+.1f %% du budget d\'auteur %d, accepté %d), moyenne %d, PC = TI'
        % (eid, what, out['peak'], 100.0 * out['peak'] / AUTHOR_BUDGET - 100, AUTHOR_BUDGET, ACCEPTED_PEAK,
           out['average']))
    return out


def state(eid):
    p = F.film_dir(eid) / 'cycles.json'
    if not p.exists():
        return None
    c = json.loads(p.read_text())
    c.pop('per_frame', None)
    c.pop('cold', None)
    return c


if __name__ == '__main__':
    sys.exit(print(json.dumps(measure(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None), indent=1)))
