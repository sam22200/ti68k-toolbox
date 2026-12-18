"""Which water effects a map's baked bottom hides (user 2026-12-18: "fais la détection toi-même
avec les pixels qui bougent"): each effect the battle may draw on the map is filmed by the real
engine over the map's own views, bottom baked in (fxprev.view, the route of the decisions in
force), and its pixels counted. An effect pixel is VISIBLE when its grey appears nowhere in the
bottom's 3x3 neighbourhood there (a dark ring pixel beside a dark joint is not); the reference is
what the same pixels would show on the flat light water, where every grey but the water's own
reads. Under THRESHOLD of it the effect leaves the map's battle-start draw (effects.unsuited) and
is marked in the Studio's selector (effects.excluded), still selectable by hand.

The bottoms keep no white or black (bottoms.py), so an effect pixel in white or black is always
visible and only the dark grey can be lost; a dark-grey pixel over the bottom's dark grey does
not differ from the film without the effect, so the reference counts the dark-grey pixels seen
over the light grey divided by the light grey's share of the water (the effects' draw does not
read the water: where they fall is independent of the bottom).

The result lives in the map's record (rec['fxsee']: the tone it was measured for, each effect's
visible and reference pixels, the hidden ones) and only counts while the tone is still the one
in force: a new bottom needs a new pass (`fft-studio fxsee N`, ~15 s per kept view and the
route's rebuild after the tone changed)."""
import numpy as np

import mapstudio as ms

THRESHOLD = 0.5          # the share of the flat water's visible pixels an effect must keep
MIN_PX = 20              # fewer reference pixels in the film: too rare to judge, kept


def hidden(m):
    """{id: share kept}: the water effects map m's bottom hides, as last measured for the tone in
    force (none when the tone has changed or was never measured)."""
    s = ms.record(m).get('fxsee')
    if not s or s.get('tone') != ms.decision(m, 'water_tone'):
        return {}
    return {i: s['scores'][i][0] / s['scores'][i][1] for i in s['hidden']}


def _neighbours(b):
    """has[v]: grey v occurs in b's 3x3 neighbourhood."""
    p = np.pad(b, 1, mode='edge')
    has = np.zeros((4,) + b.shape, bool)
    for dy in range(3):
        for dx in range(3):
            s = p[dy:dy + b.shape[0], dx:dx + b.shape[1]]
            for v in range(4):
                has[v] |= s == v
    return has


def count(frames, base, bottom, wet):
    """(visible, reference) pixels of one effect's film over its film without effect: where the
    effect drew, not where it only put the bottom back over one of the glints (an effect's set
    replaces them)."""
    e = (frames != base) & wet[None] & (frames != 1) & (frames != bottom[None])
    v = frames[e]
    seen = ~_neighbours(bottom)[v, np.nonzero(e)[1], np.nonzero(e)[2]]
    light = max(float((bottom[wet] == 1).mean()), 0.05)
    ref = int((v == 0).sum() + (v == 3).sum()) + int(round((v == 2).sum() / light))
    return int(seen.sum()), ref


def candidates(m):
    """The water effects the draw may pick on map m, the ones this pass hid included."""
    import effects as fx
    pool = fx.pool(m, light='both')['fx_water']
    back = [i for i in (ms.record(m).get('fxsee') or {}).get('hidden', []) if i not in pool]
    return [i for i in fx.BY_ID['fx_water'] if i in pool or i in back]


def run(m, log=print):
    """Film and score every candidate on map m's kept views; record and return the result."""
    import bottoms
    import fxprev as F
    import look
    tone = ms.decision(m, 'water_tone')
    rec = ms.record(m)
    if tone not in bottoms.BOTTOMS:
        rec.pop('fxsee', None)
        ms.save(rec)
        log('map %03d: no baked bottom (%s), nothing hidden' % (m, tone))
        return None
    d = F.route(m)
    ids = candidates(m)
    tot = {i: [0, 0] for i in ids}
    for rot in d['keep']:
        k = look.kit(m, rot)
        top, rows = k['top'], k['rows']
        base = F.view(m, rot, [], [])
        h, w = base.frames.shape[1:]
        x0, y0, x1, y1 = F.reach(m, rot)
        wet = k['water'][top:top + rows][:h, :w].astype(bool) & base.cov
        box = np.zeros_like(wet)
        box[y0:y1, x0:x1] = True
        wet &= box
        if not wet.any():
            continue
        bottom = look.water_under(tone, top, rows, w)[:h, :w]
        for i in ids:
            vis, ref = count(F.view(m, rot, [i], []).frames, base.frames, bottom, wet)
            tot[i][0] += vis
            tot[i][1] += ref
        log('map %03d view %d: %d effects filmed' % (m, rot, len(ids)))
    hid = [i for i, (v, r) in tot.items() if r >= MIN_PX and v < THRESHOLD * r]
    rec = ms.record(m)
    rec['fxsee'] = dict(tone=tone, threshold=THRESHOLD, scores=tot, hidden=hid)
    ms.save(rec)
    for i, (v, r) in tot.items():
        log('  %-4s %-28s %s' % (i, fx_name(i), '%3d %%%s' % (round(100 * v / r), '  masqué' if i in hid else '')
                                  if r >= MIN_PX else 'pas vu dans le film'))
    return rec['fxsee']


def fx_name(i):
    import effects as fx
    return fx.BY_ID['fx_water'][i]['name'][:28]


_running = set()


def follow(m):
    """After a water_tone decision (web or console): a bottom not yet measured for this tone gets
    its pass in the background, with the route lock the trials hold (the tone back to a flat grey
    clears nothing: hidden() ignores a pass made for another tone)."""
    import threading
    import bottoms
    tone = ms.decision(m, 'water_tone')
    s = ms.record(m).get('fxsee') or {}
    if tone not in bottoms.BOTTOMS or s.get('tone') == tone or m in _running:
        return False
    _running.add(m)

    def go():
        import trial
        try:
            with trial.LOCK:
                run(m)
        except Exception as e:
            ms.event('fxsee-failed', map=m, error='%s: %s' % (type(e).__name__, e))
        finally:
            _running.discard(m)
    threading.Thread(target=go, daemon=True).start()
    return True
