#!/usr/bin/env python3
"""The surface effects' final report (campaign/SURFACE_FX.md "Base and parts", 2026-12-13): per
effect and per Studio set, what the calculator can run -- CPU (the measured k cycles a frame
against the draw's budget), RAM (what a battle must have free for the base, the block, the
planes, the tiles, the part and its masks, against what the shipped battles leave), the scroll
level, the measured runs at the limits (check_fx_limits.py --each), and the storage.

    surface_report.py [--each NAME=DIR ...] [--json OUT.json]

RAM need (surface.inc surf_begin, the sizes from campaign/data/surface_layout.json, which
module.py writes from the compiler): MOD_SURF's base, the Surf block (Surf + 64 bytes a water
tile when the effect reads the water + 2,000 a plane + the zone table), the effect's part and
the mask parts it needs, each heap block 4 bytes of AMS header. Checked against the runs:
63 alone at Gariland 8,962 computed = 9,846 - 884 measured. When that does not fit, the door
tries again with the water tiles in the pose cache's last entries (at most LEND, surface.inc
surf_begin): the block then without them, `lent` the entries.
"""
import argparse
import json
import re
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
FFT = HERE.parent
DATA = FFT / 'campaign/data'
sys.path[:0] = [str(FFT / 'studio'), str(HERE)]

SN = dict(WET=1, EDGE=2, NEAR=4, ZONE=8, WPTS=16, ZPTS=32, TILE=64, PAN=128)
MASKS = ('EDGE', 'NEAR', 'ZPTS', 'ZONE', 'SPOT', 'SPR')     # surface_parts.py parts 1-6
HEAP = 4                                                    # an AMS heap block's header
KEEP = 256                                                  # surface_door.inc SURF_DOOR_KEEP
UNIT_FB = 208                                               # units.h: a pose cache entry
LEND = 12                                                   # surface.inc SURF_AC_LEND


def needs():
    """{catalogue number: SN flags}: surface.inc surf_needs, read from its switch."""
    import surface_fx
    text = (FFT / 'surface.inc').read_text()
    body = text[text.index('surf_needs(u8 fx)\n{'):]
    body = body[:body.index('\n}\n')]
    ids = {n: int(v) for n, v in re.findall(r'^#define SURF_(\w+) (\d+)$', (FFT / 'surface_ids.h').read_text(), re.M)}
    out, pend = {}, []
    for line in body.splitlines():
        pend += re.findall(r'case SURF_(\w+):', line)
        r = re.search(r'return ([^;]+);', line)
        if r:
            v = 0 if r[1].strip() == '0' else sum(SN[f] for f in re.findall(r'SN_(\w+)', r[1]))
            if 'return SN_WET;' in line and not pend:
                default = v
            for n in pend:
                out[ids[n]] = v
            pend = []
    default = SN['WET']
    return {i: out.get(i, default) for i in range(len(surface_fx.catalogue()))}


def banks():
    """{part number: (RAM bytes, archive bytes)} and the banks' sizes and the shared tables'."""
    parts, sizes, tables = {}, {}, 0
    for name in ('ffsurf1', 'ffsurf2'):
        b = (DATA / (name + '.bin')).read_bytes()
        sizes[name] = len(b)
        first, count, tab = struct.unpack_from('>3H', b, 4)
        if tab:
            tables = len(b) - tab
        for j in range(count):
            at = struct.unpack_from('>H', b, 10 + 2 * j)[0]
            _, ram, stored = struct.unpack_from('>3H', b, at)
            parts[first + j] = (ram, stored + 8)
    return parts, sizes, tables


def ram_need(fxs, k, lay, parts, m, nw=None):
    """Bytes a battle on map m must have free for the set fxs (catalogue numbers); nw its water
    tiles (None: the Studio's wet tiles; campaign/fx_worst.py reads the battle's own)."""
    import effects
    import mapstudio as ms
    import fxpick
    g = ms.geometry(m)
    if nw is None:
        nw = sum(1 for w in effects.heights(m)[1] if w)
    held = fxpick.parts()['fx']
    cat = fxpick.catalogue()
    need = 0
    for i in fxs:
        need |= k[i]
    zone = bool(need & SN['ZONE'])     # (its table leaves the water tiles out: no wet plane, 2026-12-14)
    planes = sum(bool(need & SN[f]) for f in ('WET', 'EDGE', 'NEAR')) + zone
    tiles = nw if need & (SN['WET'] | SN['WPTS'] | SN['TILE']) else 0
    ztab = ((21 * (g['nx'] + g['nz']) + 1) & ~1) + lay['zbuf'] if zone else 0
    block = lay['surf_size'] + lay['tile_size'] * tiles + lay['plane'] * planes + ztab
    block += lay.get('zpts', 0) * bool(need & SN['ZPTS'])      # one zone's anchors (the forced zone)
    own = {held[cat[i]][0] for i in fxs if cat[i] in held}
    pk = fxpick.parts()
    if any(cat[i] in pk['spr'] for i in fxs):
        own.add(pk['spr_part'])                              # the sprite part, once for the set
    for n, f in enumerate(MASKS, 1):
        if f not in ('SPOT', 'SPR') and need & SN[f]:
            own.add(n)
    total = lay['heap'] + HEAP + block + HEAP + sum(parts[p][0] + HEAP for p in own)
    tb = lay['tile_size'] * tiles                            # the door's second try: the tiles in
    lent = -(-tb // UNIT_FB) if tiles else 0                 # the pose cache's tail (surf_begin)
    lent = lent if lent <= LEND else 0
    return total, dict(tiles=tiles, planes=planes, block=block, parts=sorted(own), lent=lent,
                       need_lent=total - tb if lent else total)


def each(path):
    """{id: row} from a check_fx_limits.py --each table, and the battle's free bytes without
    the layer (the rows the layer refused)."""
    rows, bare = {}, None
    for line in Path(path).read_text().splitlines()[6:]:
        c = [x.strip() for x in line.strip('|').split('|')]
        if len(c) < 9 or c[2].startswith('error'):
            continue
        rows[c[0]] = dict(kept=c[2] == 'yes', fps=float(c[4]), dropped=int(c[5]), peak=int(c[6]), free=int(c[7]))
        if c[2] == 'out' and c[3] == '0':
            bare = int(c[7])
    return rows, bare


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--each', action='append', default=[], help='NAME=MAP:DIR (a check_fx_limits --each keep dir)')
    ap.add_argument('--json', type=Path)
    a = ap.parse_args()
    import effects
    import fxpick
    import surface_fx
    cat = surface_fx.catalogue()
    lay = json.loads((DATA / 'surface_layout.json').read_text())
    parts, sizes, tables = banks()
    k = needs()
    held = fxpick.parts()['fx']
    costs = [surface_fx.cost_k(f) for f in cat]
    tab = fxpick.table()
    limit = fxpick.LIMIT_K
    runs = {}
    for spec in a.each:
        name, rest = spec.split('=')
        m, d = rest.split(':')
        rows, bare = each(Path(d) / 'each.md')
        runs[name] = dict(map=int(m), rows=rows, bare=bare)
    share = {}
    for i in cat:
        if i in held:
            share.setdefault(held[i][0], []).append(i)
    out = dict(base=lay['heap'], banks=sizes, tables=tables, limit_k=limit,
               masks={f: dict(part=n, ram=parts[n][0], archive=parts[n][1]) for n, f in enumerate(MASKS, 1)},
               pick=dict(part=7, ram=parts[7][0], archive=parts[7][1]), effects=[], sets=[], runs={})
    for name, r in runs.items():
        out['runs'][name] = dict(map=r['map'], free_without_layer=r['bare'])
    for n, i in enumerate(cat):
        menu = fxpick.menu_of(i)
        e = effects.BY_ID[menu][i]
        p = held.get(i)
        row = dict(id=i, name=e['name'], menu=menu, cost_k=costs[n], level=fxpick.LEVELS[tab[n][1] >> 3 & 3],
                   part=p[0] if p else None, ram=p[1] if p else 0,
                   archive=parts[p[0]][1] if p else 0, shared=share.get(p[0], []) if p else [],
                   cpu='impossible' if costs[n] > limit else 'ok', runs={})
        for name, r in runs.items():
            need, why = ram_need([n], k, lay, parts, r['map'])
            got = r['rows'].get(i, {})
            miss = max(0, need + KEEP - r['bare'])
            if miss and why['lent']:                         # ...when the first try left it out
                miss = max(0, why['need_lent'] + KEEP - r['bare'])
            else:
                why['lent'] = 0
            row['runs'][name] = dict(need=need, missing=miss, **got, **why)
        row['verdict'] = verdict(row)
        out['effects'].append(row)
    for kind, lst in (('fx_water', effects.WATER_SETS), ('fx_weather', effects.SKY_SETS)):
        for title, ids, what in lst:
            nums = [cat.index(i) for i in ids]
            water, weath = (ids, []) if kind == 'fx_water' else ([], ids)
            row = dict(name=title, ids=list(ids), what=what, cost_k=sum(costs[x] for x in nums),
                       scroll=effects.combo_scroll(water, weath), runs={})
            row['cpu'] = 'impossible' if row['scroll'] == 'none' or row['cost_k'] > limit else 'ok'
            for name, r in runs.items():
                need, why = ram_need(nums, k, lay, parts, r['map'])
                miss = max(0, need + KEEP - r['bare'])
                if miss and why['lent']:
                    miss = max(0, why['need_lent'] + KEEP - r['bare'])
                row['runs'][name] = dict(need=need, missing=miss, parts=why['parts'],
                                         lent=why['lent'] if need + KEEP > r['bare'] else 0)
            row['verdict'] = verdict(row)
            out['sets'].append(row)
    text = json.dumps(out, indent=1, ensure_ascii=False) + '\n'
    if a.json:
        a.json.write_text(text)
    else:
        sys.stdout.write(text)
    return 0


def verdict(row):
    """ok: the CPU budget holds and every measured battle keeps it at 18 fps or more (or its
    RAM fits where unmeasured); dégradé: it runs, lighter while the camera moves (light /
    held) or under 18 fps, or only where a battle has the RAM -- the shipped ones lack it;
    impossible: over the CPU budget alone (never drawn) or a pair the TI cannot hold."""
    if row['cpu'] == 'impossible':
        return 'impossible'
    fits = [not r['missing'] for r in row['runs'].values()]
    slow = any(r.get('kept') and r.get('fps', 99) < 18 for r in row['runs'].values())
    if row['runs'] and not any(fits):
        return 'ram'
    if slow or row.get('level', row.get('scroll')) in ('light', 'held'):
        return 'dégradé'
    return 'ok'


if __name__ == '__main__':
    sys.exit(main())
