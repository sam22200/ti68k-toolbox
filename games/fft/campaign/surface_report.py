#!/usr/bin/env python3
"""The surface effects' report (the user's goal, 2026-12-14: "à la fin du chantier, fournis un
bilan"): every effect and combo integrated, degraded or impossible, the pace and the stress
results, the scroll level, the storage, the total against 100 KB. Read from what is measured:

- the Studio's catalogue (studio/effects.py: categories, scroll level, rating, TI_K prices);
- each effect's price on every ripped map it suits (effects.cost, the draw's pool rule:
  over fxpick.LIMIT_K a frame it is never drawn there);
- the stress runs: `check_fx_limits.py --each` on Finath (13 units, the heaviest) and on a
  Gariland battle state (11 units), their x/fx-limits-each-*/each.md;
- the banks and the base (campaign/data: ffsurf1/2.bin, surface_layout.json, fxpick.parts).

    surface_report.py [--out SURFACE_FX_REPORT.md]     (~2 min: every map's prices)
"""
import argparse
import math
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
FFT = HERE.parent
sys.path[:0] = [str(FFT / 'studio'), str(FFT / 'tools')]

import effects as fx          # noqa: E402
import fxpick as P            # noqa: E402
import mapstudio as ms        # noqa: E402

STRESS = (('Gariland', '022', 11, HERE / 'x/fx-limits-each-gariland/each.md'),
          ('Finath', '088', 13, HERE / 'x/fx-limits-each-finath/each.md'))
LEVEL = dict(baked='baked', live='scroll OK', light='scroll degraded', held='frozen while scrolling')


def each(path):
    out = {}
    if not path.exists():
        return out
    for line in path.read_text().splitlines():
        c = [x.strip() for x in line.strip().strip('|').split('|')]
        if len(c) == 9 and c[0] not in ('effect', '---'):
            out[c[0]] = dict(kept=c[2] == 'yes', fps=float(c[4]), dropped=int(c[5]), free=int(c[7]))
    return out


def prices(i, maps):
    """{map: k cycles a frame} where effect i suits the map (the draw's pool rule)."""
    menu = P.menu_of(i)
    out = {}
    for m in maps:
        if i not in fx.pool(m, light='both')[menu]:
            continue
        anim = ms.decision(m, 'water') in ('still', 'rapid', 'falls')
        if menu == 'fx_water':
            if not (anim and fx.screen(m)['water'] > 0):
                continue
            c = fx.cost(m, [i], [], True)['total']
        else:
            place = P.placed(m, i)
            if place is None:
                continue
            c = fx.cost(m, [], [place], anim)['total']
        out[m] = math.ceil(c / 1000)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--out', type=Path, default=HERE / 'SURFACE_FX_REPORT.md')
    a = ap.parse_args()
    maps = sorted(int(p.stem) for p in (FFT / 'manifest/maps').glob('[0-9][0-9][0-9].json'))
    cat = fx.catalogue()
    stress = [(name, m, u, each(p)) for name, m, u, p in STRESS]
    parts = P.parts() or dict(fx={}, base=0, spr_ram=0)
    limit = P.LIMIT_K
    rows, counts = [], {'OK': 0, 'degraded': 0, 'over budget': 0}
    for menu, lst in cat['menus'].items():
        for e in lst:
            i = e['id']
            pr = prices(i, maps)
            best = min(pr.values()) if pr else fx.TI_K.get(i, math.ceil(e['cycles'] / 1000))
            level = e['scroll']
            why = []
            if level == 'baked':
                best = 0
            if best > limit:
                status = 'over budget'          # in the engine, forced from DEBUG; the draw never takes it
                why.append('%dk at best, budget %dk: never drawn' % (best, limit))
            else:
                status = 'OK' if level in ('baked', 'live') else 'degraded'
                if level in ('light', 'held'):
                    why.append(LEVEL[level])
                refused = [n for n, _, _, d in stress if i in d and not d[i]['kept'] and level != 'baked'
                           and i != P.STRAIGHT_RAIN and not i.startswith('59')]
                if refused and len(refused) == len(stress):
                    status = 'degraded'
                    why.append('refused for RAM in a full battle (%s)' % ', '.join(refused))
            if not pr and level != 'baked':
                why.append('no ripped map suits it')
            counts[status] += 1
            st = []
            for n, _, _, d in stress:
                r = d.get(i)
                st.append('—' if r is None else ('%.1f fps' % r['fps']) + ('' if r['kept'] or level == 'baked'
                                                                         or i == P.STRAIGHT_RAIN else ' (refused)'))
            part = parts['fx'].get(i)
            rows.append('| %s | %s | %s | %s | %s | %s | %s | %s | %s | %s |' % (
                i, e['name'], dict(fx_water='water', fx_weather='weather')[menu], dict(top='top', moyen='medium', bof='poor', inutile='useless').get(e['rank'], '—'), ('%dk' % best) if best else '0',
                LEVEL[level], status, ' / '.join(st), part[1] if part else ('core' if i == P.STRAIGHT_RAIN else 'baked'),
                '; '.join(why) or ''))
    # combos: their price on Gariland, the reference battle, and their scroll level
    crow, ccount = [], dict(OK=0, degraded=0, impossible=0)
    for c in cat['combos']:
        w = [i for i in c['ids'] if P.menu_of(i) == 'fx_water']
        t = [P.placed(22, i) or dict(id=i, zone='all') for i in c['ids'] if P.menu_of(i) == 'fx_weather']
        k = math.ceil(fx.cost(22, w, t, True)['total'] / 1000)
        status = 'OK' if c['scroll'] == 'live' and k <= limit else 'degraded'
        note = []
        if k > limit:
            note.append('over %dk on Gariland: drawn only on a map where it fits' % limit)
        ccount[status] += 1
        crow.append('| %s | %s | %dk | %s | %s | %s |' % (c['name'], ' + '.join(c['ids']), k, LEVEL[c['scroll']],
                                                      status, '; '.join(note)))
    bad = [k for k, v in fx.COMBO_MEASURED.items() if v == 'none']
    b1, b2 = (HERE / 'data/ffsurf1.bin').stat().st_size, (HERE / 'data/ffsurf2.bin').stat().st_size
    import json
    image = json.loads((HERE / 'data/surface_layout.json').read_text())['image']
    blocks = {}
    import surface_fx
    for m in maps:
        g = ms.geometry(m)
        blocks[m] = len(surface_fx.effects_block(m, [], [], g['nx'], g['nz'], P.pool(m)))
    per_map = round(sum(blocks.values()) / len(blocks))
    core = b1 + b2 + image
    L = ['# Surface effects: the report', '',
         'Generated by `campaign/surface_report.py` from the measures (do not edit by hand). '
         'The rules and history: [SURFACE_FX.md](SURFACE_FX.md).', '',
         '## Summary', '',
         '- **Effects**: %d. %d integrated whole, %d integrated degraded, %d over the budget: their code is '
         'in the engine and runs when forced from the DEBUG page, but over %dk cycles a frame the '
         'battle-start draw never takes them.' % (len(rows), counts['OK'], counts['degraded'], counts['over budget'], limit),
         '- **Combos**: %d listed, %d whole while scrolling, %d degraded; %d pairs impossible.'
         % (len(crow), ccount['OK'], ccount['degraded'], len(bad)),
         '- **Storage**: %s bytes in the core (banks %s + %s, base image %s). Each map adds a '
         'block of about %d bytes in its chapter. %s' % (
             f'{core:,}', f'{b1:,}', f'{b2:,}', f'{image:,}', per_map,
             '**Over 100 KB.**' if core > 100 * 1024 else 'Under 100 KB (%.1f KB).' % (core / 1024)),
         '- **Stress**: each effect forced alone, %s.' % '; '.join(
             '%s (%d units, map %s): %d of %d effects with a part kept' % (
                 n, u, m, sum(1 for r in d.values() if r['kept']), len(d)) for n, m, u, d in stress), '',
         '## Effects', '',
         'Price: the cheapest frame cost over the ripped maps the effect suits (Gariland\'s '
         'measure when none). Stress: fps on Gariland / Finath, the effect forced alone from the '
         'DEBUG page, played by the AI for 20 s.', '',
         '| id | effect | menu | rating | price | scroll | status | stress (fps) | part RAM | notes |',
         '|---|---|---|---|---|---|---|---|---|---|'] + rows + [
         '', '## Combos', '',
         'Price on Gariland. While the camera moves, one effect of a set draws whole and the '
         'others lightened: no set of two drawn effects is whole while scrolling.', '',
         '| combo | effects | Gariland | scroll | status | notes |', '|---|---|---|---|---|---|'] + crow + [
         '', 'Impossible pairs (`effects.COMBO_MEASURED`): %s.' % ', '.join(bad), '',
         '## Storage', '',
         '| what | bytes | where |', '|---|---|---|',
         '| `ffsurf1` (tables, shared sprite data, parts) | %s | core package, archive |' % f'{b1:,}',
         '| `ffsurf2` (the other parts) | %s | core package, archive |' % f'{b2:,}',
         '| `MOD_SURF` base image | %s | core package (module bank) |' % f'{image:,}',
         '| **core total** | **%s** | %s |' % (f'{core:,}', 'over 100 KB' if core > 100 * 1024 else 'under 100 KB'),
         '| a map\'s `SURF_FX` block (its pool) | %d-%d | its chapter\'s descriptor |' % (min(blocks.values()), max(blocks.values())),
         '']
    a.out.write_text('\n'.join(L))
    print('%s: %d effects (%s), %d combos, core %d bytes' % (a.out, len(rows), counts, len(crow), core))


if __name__ == '__main__':
    main()
