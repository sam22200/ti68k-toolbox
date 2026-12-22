"""Pack proposals (P3 of the rip-tooling review, "cartes par lot", 2026-12-22): one complete
proposal per combat map of a pack, ready to judge -- the look the decision ledger predicts,
the depth remedy when a view is over the cap, the kept views, the water and weather effects
among those already coded -- each a PROPOSED decision carrying its confidence and its
reason, which batch approval (batch.py) collects. Then a PS1 | TI board per map. Nothing is
approved or shipped here: Claude proposes, the user decides.

    packprep.py propose II-A [II-B ...]   # the proposals and a summary (x/studio/packprep/)
    packprep.py boards II-A               # the PS1 | TI boards
    packprep.py summary II-A              # the counts, from the records
    FFT_STUDIO_SANDBOX=DIR packprep.py propose --api http://127.0.0.1:8091 [--ledger F] II-A
                                          # on a Studio server's records: each map's record
                                          # copied from the server into the sandbox, the
                                          # proposals computed there, then posted to the server
                                          # (open + decisions, author claude, note, confidence)

A map's confidence is its weakest part's. Today's rules:
- look: the user's recipe fitted to their greys (look.calibrate, 2026-12-22: C2, seams
  « eau + 50 % », silhouettes or full folds, the thresholds with or without the
  underside, whichever fits; the rules of the b004 duel: one lighting for the four views and
  each material's tone shared by them (unify), natural ground in blocks, trees one grey, the
  walls' joints kept; contrast, brightness and shadow searched) on the ledger's
  other knobs: high when its distance to the user's greys is FIT_HIGH or less and its four
  views lie within SPREAD_HIGH of one tone, medium up to FIT_MEDIUM, low beyond; a pale
  view (under 30 % of middle greys on its terrain: every view of the approved maps keeps
  31 % or more) caps it at medium, under 20 % at low;
- depth: high with TIGHT bytes to spare and no remedy; medium when tight or when the remedy
  is the underside (measured to fit); low for a crop or dropped props (judge the picture);
- kept views: the four, high when no view is pale (12 of
  the 13 shipped or validated maps kept four; Fovoham kept two, its views 0-1 "useless"),
  medium when a view is pale;
- effects: the ledger's per-water / per-weather prediction; a dry map without weather has
  none to choose (high).
"""
import json
import sys
import time
from pathlib import Path

import numpy as np

import ledger
import look
import mapstudio as ms

LEVELS = ('low', 'medium', 'high')
OUT = ms.WORK / 'packprep'
LOOK_NAME = 'Proposé par lot'      # the batch's look among the map's proposed looks


def catalogue():
    return json.loads((ms.FFT / 'manifest/maps/catalog.json').read_text())


def pack_maps(packs):
    """The combat maps of the packs, in story order (scene-only maps have their own Studio)."""
    rows = [x for x in catalogue()['maps'] if x.get('pack') in packs and x.get('kind') != 'scene']
    return [x['map'] for x in sorted(rows, key=lambda x: (x.get('order') or 999, x['map']))]


def _census():
    p = ms.FFT / 'campaign/x/depth-budget/all-maps.json'
    return json.loads(p.read_text())['maps'] if p.exists() else {}


def _weakest(levels):
    return LEVELS[min(LEVELS.index(x) for x in levels)]


GRID = ('style', 'contrast', 'brightness', 'volumes')     # what look.grid varies
VIEWS = (0, 1, 2, 3)
MIDDLE_OK, MIDDLE_LOW = .30, .20   # a view's middle greys over its terrain: the approved maps' are all >= 0.31
FIT_HIGH, FIT_MEDIUM, SPREAD_HIGH = .25, .35, .2   # look.calibrate's fit (distance to the greys); the views' tone gap (greys)


def _middle(v):
    """The share of the two middle greys over a view's terrain (look.view's cover): a
    washed-out view is mostly white, Dorter's view 3 at 11 %."""
    g = v['grey'][v['cover'] > 0]
    return float(((g == 1) | (g == 2)).mean()) if g.size else 0.0


def _fit_level(cost, spread):
    """A calibrated look's confidence from its distance to the user's greys and its views'
    tone gap (chapter II, 2026-12-22: 2 high, 6 medium, 3 low -- the low ones Dorter,
    Zaland and Zirekile, where the underside had skewed the old thresholds)."""
    return 'high' if cost <= FIT_HIGH and spread <= SPREAD_HIGH else 'medium' if cost <= FIT_MEDIUM else 'low'


def _look(m):
    """The look: the user's recipe fitted to their greys (look.calibrate), on the ledger's
    predicted knobs outside the search (crisp, matter...). Its confidence: _fit_level, capped
    by a pale view."""
    pred = ledger.predict_look(m)
    base = {k: v for k, v in pred['params'].items() if k not in GRID and k not in ledger.PER_MAP}
    cal = look.calibrate(m, base)
    p = cal['look']
    vs = [look.view(m, v, p) for v in VIEWS]
    middle = [round(_middle(v), 2) for v in vs]
    shares = np.mean([look._shares(v['grey'][look.parts(m, r)[2]]) for r, v in zip(VIEWS, vs)], 0)
    level = _fit_level(cal['fit'], cal['spread'])   # the greys' distance alone: cost adds the rules' terms
    pale = [v for v, x in zip(VIEWS, middle) if x < MIDDLE_OK]
    if pale:                          # every view the user approved keeps 31 % of middle greys or more
        level = _weakest([level, 'low' if min(middle) < MIDDLE_LOW else 'medium'])
    params = {k: v for k, v in p.items() if v != look.DEFAULT[k]}
    target = ledger.look_target()
    why = ('Recette utilisateur 2026-12-22 et règles du duel b004 : C2, traits matières +50 %%, %s, seuils %s, '
           'un seul éclairage pour les quatre vues, ton commun %d %% (une matière, un ton)%s%s, joints des murs gardés. '
           'Calé sur les gris de tes %d looks approuvés : terrain %s (noir/gris foncé/'
           'gris clair/blanc), ton %.2f (cible %.2f), écart de ton entre vues %.2f, cohérence des matières %.2f, '
           'moucheture du sol %.2f ; distance à ta cible %.2f. ' % (
               look.VOLUMES_FR[p['volumes']],
               'sans le dessous' if p['thresholds'] else 'sur toute la géométrie (sans le dessous, %.2f contre %.2f)' % (
                   cal['by_thresholds'][1], cal['by_thresholds'][0]), round(100 * p['unify']),
               ', sol en blocs ' + look.BLOCKS_FR[p['blocks']] if p['blocks'] else '',
               ", arbres d'un ton" if p['trees'] else '', len(target.get('maps') or []),
               '/'.join('%d' % round(100 * x) for x in shares[::-1]), cal['tone'], target['tone'], cal['spread'],
               cal['coherence'], cal['grain'] if cal['grain'] is not None else 0, cal['cost']))
    if pale:
        why += 'Vue%s %s pâle%s (tes cartes approuvées : 31 %% de gris moyens et plus sur chaque vue). ' % (
            's' if len(pale) > 1 else '', ', '.join(map(str, pale)), 's' if len(pale) > 1 else '')
    if cal['fit'] > FIT_MEDIUM:
        why += 'Loin de ta cible : à juger sur la planche. '
    return dict(key='look', value=params, confidence=level, why=why, score=cal['cost'], fits=cal['fits'],
                middle=middle, pale=pale)


def _depth(m, census):
    """The remedy for a view over the cap, in the fft-map-extraction order (the underside
    first, the fewest props, a crop last), measured; None when the map fits as it is."""
    c = census.get(str(m), {})
    v = ms.verdict(m)
    over = [p for p in v['problems'] if p['code'] in ('depth-over', 'rows-over')]
    tight = [p for p in v['problems'] if p['code'] == 'depth-tight']
    if not over:
        if tight:
            return None, 'medium', 'tient, marge serrée : ' + tight[0]['text']
        return None, 'high', 'tient avec de la marge (pire vue %s octets)' % c.get('worst', '?')
    if ms.decision(m, 'underside') != 'drop':
        d = ms.measure(m, 'drop', 'claude')
        if max(d) <= ms.DEPTH_MAX:
            return (dict(key='underside', value='drop', confidence='medium',
                         why='profondeur %s -> %d octets sans underside (marge %d) : le terrain flotte, '
                             'liseré noir de 2 px' % (c.get('worst', '?'), max(d), ms.DEPTH_MAX - max(d))),
                    'medium', 'underside retiré')
    if c.get('max_fitting_sc_h'):
        rows, off = c['max_fitting_sc_h'], c['fitting_window_offset']
        return (dict(key='crop', value=[rows, off], confidence='low',
                     why='recadrage %d lignes à +%d : %d perdues (%d en haut, %d en bas), pire vue %d octets ; '
                         'cause %s' % (rows, off, c['rows_to_lose'], c['rows_lost_above'], c['rows_lost_below'],
                                       c['fitting_worst'], c.get('cause', '?'))),
                'low', 'recadrage à juger sur l\'image')
    return None, 'low', 'ne tient pas et aucun remède mesuré : ' + over[0]['text']


def _effects(m):
    """The water and weather effects the ledger predicts, among those already coded."""
    ctx = ledger.map_context(m)
    out, levels, words = [], [], []
    wet = ms.decision(m, 'water') not in (None, 'none')
    keys = (('fx_water', 'fx_base') if wet else ()) + ('fx_weather',)
    for k in keys:
        p = ledger.predict_key('maps', k, ctx)
        if p['value'] is None:
            levels.append('low')
            words.append('%s : %s' % (k, p['why']))
            continue
        cur = ms.decision(m, k)
        level = p['confidence']
        if k == 'fx_weather' and ctx.get('weather') in (None, 'none') and not p['value']:
            level = 'high' if not ms.decision(m, 'night') else level   # nothing to place on a dry, clear day
        levels.append(level)
        words.append('%s %s (%s%s)' % (k, ledger._key(p['value']), p['why'],
                                       ' ; bataille de nuit : aucun choix de nuit enregistré' if k == 'fx_weather'
                                       and ms.decision(m, 'night') else ''))
        if not ledger._same(p['value'], cur):
            out.append(dict(key=k, value=p['value'], confidence=level, why=ledger.NOTE + ' : ' + p['why']))
    return out, (_weakest(levels) if levels else 'high'), '; '.join(words)


def propose(m, census=None, author='claude'):
    """Map m's complete proposal: written as PROPOSED decisions with their confidence."""
    census = _census() if census is None else census
    t0 = time.time()
    ms.open_map(m, author)
    rec = ms.record(m)
    parts, reasons = [], []
    lk = _look(m)
    parts.append(lk)
    reasons.append('look %s' % lk['confidence'])
    fix, dlevel, dwhy = _depth(m, census)
    if fix:
        parts.append(fix)
    reasons.append('profondeur %s : %s' % (dlevel, dwhy))
    olevel = 'medium' if lk['pale'] else 'high'
    parts.append(dict(key='orientations', value=[0, 1, 2, 3], confidence=olevel,
                      why='les 4 vues gardées, comme sur 12 de tes 13 cartes (Fovoham : 2 et 3, « la vue 1 et 2 '
                          'servent à rien »)' + (' ; vue%s %s pâle%s : à garder ou non' % (
                              's' if len(lk['pale']) > 1 else '', ', '.join(map(str, lk['pale'])),
                              's' if len(lk['pale']) > 1 else '') if lk['pale'] else '')))
    reasons.append('vues %s' % olevel)
    fx, flevel, fwhy = _effects(m)
    parts += fx
    reasons.append('effets %s : %s' % (flevel, fwhy or 'aucun à choisir'))
    written = []
    for p in parts:
        d = rec['decisions'].get(p['key'], {})
        if d.get('state') == 'locked' or d.get('author') == 'user':
            reasons.append('%s laissé : décidé par toi' % p['key'])
            continue
        ms.decide(m, p['key'], p['value'], author, note=p['why'][:600], confidence=p['confidence'])
        written.append(p['key'])
    if lk['key'] in written:
        others = [dict(name=x['name'], params=x['params'], note=x.get('note', ''))
                  for x in rec.get('looks') or [] if x['name'] != LOOK_NAME]
        look.propose(m, [dict(name=LOOK_NAME, params=lk['value'], note=lk['why'][:110])] + others, author)
    token = ms.PROPOSED.set(True)
    try:
        v = ms.verdict(m)
    finally:
        ms.PROPOSED.reset(token)
    light = v.get('light')
    conf = _weakest([lk['confidence'], dlevel, olevel, flevel])
    if light == 'red':
        conf = 'low'
        reasons.append('feu rouge avec les propositions')
    return dict(map=m, name=rec['name'], confidence=conf, light=light, keys=written,
                remedy=fix and fix['key'], reasons=reasons, seconds=round(time.time() - t0, 1),
                parts=[dict(key=p['key'], value=p['value'], confidence=p['confidence'], why=p['why']) for p in parts])


def board(m, path):
    """Each kept view's PS1 reconstruction | TI with the proposals in force, at 2x."""
    from PIL import Image
    token = ms.PROPOSED.set(True)
    try:
        views = [r for r in (ms.decision(m, 'orientations') or [0, 1, 2, 3])]
        rows = [(ms.picture(m, 'ps1', r, True, None), ms.picture(m, 'ti', r, True, None)) for r in views]
    finally:
        ms.PROPOSED.reset(token)
    w = max(a.shape[1] + b.shape[1] for a, b in rows) + 8
    h = sum(max(a.shape[0], b.shape[0]) for a, b in rows) + 8 * len(rows)
    sheet = Image.new('RGB', (w, h), (255, 255, 255))
    y = 0
    for a, b in rows:
        sheet.paste(Image.fromarray(a).convert('RGB'), (0, y))
        sheet.paste(Image.fromarray(b).convert('RGB'), (a.shape[1] + 8, y))
        y += max(a.shape[0], b.shape[0]) + 8
    sheet = sheet.resize((w * 2, h * 2), Image.NEAREST)
    path.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(path)
    return path


def _call(url, path, body=None):
    import urllib.request
    req = urllib.request.Request(url.rstrip('/') + path, method='POST' if body is not None else 'GET',
                                 data=None if body is None else json.dumps(body).encode(),
                                 headers={'Content-Type': 'application/json'})
    with urllib.request.urlopen(req, timeout=600) as r:
        return json.loads(r.read() or b'{}')


def fetch(url, m):
    """Map m's record from the server (opened there first) into this process's records: the
    sandbox only, never a live tree (the server is the records' one writer)."""
    if not ms.SANDBOX:
        raise SystemExit('--api needs FFT_STUDIO_SANDBOX: the proposals are computed on a copy')
    _call(url, '/api/maps/%d/open' % m, {})
    ms.save(_call(url, '/api/maps/%d' % m)['record'])


def post(url, m, keys):
    """The proposals written in the copy, posted to the server as Claude's."""
    rec = ms.record(m)
    for k in keys:
        d = rec['decisions'][k]
        _call(url, '/api/maps/%d/decisions' % m, dict(key=k, value=d['value'], author='claude', note=d.get('note', ''),
                                                      confidence=d.get('confidence')))


def summary(results):
    count = {lv: sum(r['confidence'] == lv for r in results) for lv in LEVELS}
    return dict(maps=len(results), confidence=count, remedies=sum(1 for r in results if r['remedy']),
                remedy_kinds={k: sum(r['remedy'] == k for r in results) for k in {r['remedy'] for r in results} if k},
                seconds=round(sum(r['seconds'] for r in results), 1))


def main(argv):
    import argparse
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('cmd', choices=('propose', 'boards'))
    ap.add_argument('packs', nargs='+')
    ap.add_argument('--api', help="a Studio server's URL: its records, read and written through its API")
    ap.add_argument('--ledger', type=Path, help='a decision ledger to read (copied into the sandbox)')
    a = ap.parse_args(argv)
    OUT.mkdir(parents=True, exist_ok=True)
    maps = pack_maps(a.packs)
    if a.ledger:
        if not ms.SANDBOX:
            raise SystemExit('--ledger needs FFT_STUDIO_SANDBOX')
        (Path(ms.SANDBOX) / 'ledger.jsonl').write_bytes(a.ledger.read_bytes())
    if a.cmd == 'propose':
        census = _census()
        res = []
        for m in maps:
            if a.api:
                fetch(a.api, m)
            r = propose(m, census)
            if a.api:
                post(a.api, m, r['keys'])
            res.append(r)
            print('%03d %-26s %-6s feu %-6s %s' % (m, r['name'][:26], r['confidence'], r['light'], ' | '.join(r['reasons'])),
                  flush=True)
        s = summary(res)
        (OUT / ('%s.json' % '+'.join(a.packs))).write_text(json.dumps(dict(summary=s, maps=res), indent=1,
                                                                      ensure_ascii=False) + '\n')
        print(json.dumps(s, ensure_ascii=False))
    else:
        for m in maps:
            print(board(m, OUT / 'boards' / ('%03d.png' % m)), flush=True)


if __name__ == '__main__':
    main(sys.argv[1:])
