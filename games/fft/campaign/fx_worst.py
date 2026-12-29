#!/usr/bin/env python3
"""The surface effects' worst case on each battle of a chapter, for the checks that measure a
battle with its effects (fluidity-check, real-check, ram-check; user 2026-12-15).

Those checks once measured whatever set the battle happened to draw: when the catalogue
changed (the surface effects in asm, e1b0fb4), the heaviest draw changed under them, three pace
targets failed that were not regressions, and a set that never installed (Gariland drew
11+58+68b, 68b's part had a 1,394-byte hole for 1,314 + 256) went unseen. Now:

  draws      every set the engine can draw on a battle: surface_pick.inc compiled for the PC
             (check_fxworst.c) on the battle's own SURF_FX block, as the chapter package ships
             it, over every weather, scroll and moment option and every seed (Design "a new
             draw" takes the clock's), the scenario's weather byte fixed; plus Design "the
             map's own" (the Studio's set). Each with the Settings that make it, when a fixed
             Design does ("settable": the checks force it from RAM), its cost (the block's k
             cycles a frame, + rain.inc's when it rains) and its RAM (tools/surface_report.py
             ram_need: the base, the Surf block, the parts, each block's header)
  worst      per battle the costliest draw and the biggest in RAM, over every draw and over the
             settable ones (what a check forces)
  key        a hash of what the draws are made of: the SURF_FX blocks and the pick tables
             (surface_fx.pick_header). A target is stale when the forced set is another one: a
             pace measured on another draw is never compared. Another key with the same set
             is compared as usual (2026-12-27: 25 of the 43 re-records asked for a new key
             alone had the same set, a red gate each time for nothing).

    fx_worst.py [SPEC.json] [--json OUT]       the table, per battle

Cached in x/fx-worst/ by key and the parts' sizes (~10 s cold: 5.3 M draws a battle).
"""
import argparse
import hashlib
import json
import re
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
FFT = HERE.parent
sys.path[:0] = [str(FFT / 'studio'), str(FFT / 'tools')]
SPEC = HERE / 'packages/chapter-01.json'
OUT = HERE / 'x/fx-worst'
KEEP = 256                       # surface_door.inc SURF_DOOR_KEEP: the air a part must leave
KEEP_HEAP = 4                    # MOD_SURF's base copy's heap header
AC_ENTRY, AC_LEND, AC_BOTH = 208, 12, 17   # surface.inc: a pose entry, SURF_AC_LEND, SURF_AC_BOTH
# What the base copy takes from the hole as surf_begin's HeapMax() sees it: its header AND the
# 6 bytes HeapMax() leaves below the block size ti-mem reads (measured 2026-12-15 on ti3ds-pc:
# hole - avail = heap + 10 on Orbonne, 11432 -> 6696, and Gariland, 10632 -> 5896). With 4 the
# model saw 6 bytes the engine had not, and forced Orbonne a set (25b+47c+72+65) it then trimmed.
AVAIL_LOSS = 10
MODEL = 2                        # in the cache's names: +1 when priced() or sizes() counts otherwise


def battles(spec=SPEC):
    """[(band, prefix, descriptor path)] of the chapter's battles, in story order; the
    descriptor is the route's ff<prefix>d (tools/chapter_desc.py NAMES)."""
    import ti3ds_ram
    out = []
    for band, prefix in ti3ds_ram.battles(json.loads(Path(spec).read_text())):
        name = 'ff%sd.bin' % prefix
        found = sorted(FFT.glob('*/data/' + name))
        if not found:
            raise SystemExit('fx_worst: %s not built (make -C games/fft/campaign packages)' % name)
        out.append((band, prefix, found[0]))
    return out


def battle(path):
    """A descriptor's source map, scenario weather byte, SURF_FX block (b'' when none) and the
    water tiles the battle has: its tiles' water bytes (the route's ff<prefix>i, map_tiles =
    igfx + TILES, the Tile's last byte), what surf_begin counts -- not the Studio's wet tiles
    (Orbonne's had none before its pools became water, 2026-12-16)."""
    import chapter_desc
    import surface_data
    body, _ = surface_data.detach_descriptor(Path(path).read_bytes())
    field = lambda f: struct.unpack_from('>H', body, 4 + 2 * chapter_desc.FIELDS.index(f))[0]
    src, at = field('SOURCE_MAP'), field('SURF_FX')
    ig = Path(path).with_name(Path(path).name[:-5] + 'i.bin').read_bytes()
    tiles = field('TILES')
    nw = sum(1 for k in range(field('MAP_W') * field('MAP_H')) if ig[tiles + 12 * k + 11])
    return dict(map=src & 0xFF, original=src >> 8, block=bytes(body[at:]) if at else b'', nw=nw)


def key(spec=SPEC):
    """The catalogue as the chapter's draws see it, their battles' water tiles: 12 hex digits."""
    import surface_fx
    h = hashlib.sha1(surface_fx.pick_header().encode())
    for band, prefix, path in battles(spec):
        b = battle(path)
        # (the water tiles too: the RAM rule counts them; Orbonne's went 0 -> 20, 2026-12-16)
        h.update(b'%d %s %d %d %d ' % (band, prefix.encode(), b['map'], b['original'], b['nw']) + b['block'])
    return h.hexdigest()[:12]


def _exe():
    exe = OUT / 'check_fxworst'
    src = [HERE / 'check_fxworst.c', HERE / 'check_fxram.h', FFT / 'surface_pick.inc', FFT / 'surface_pick.h',
           FFT / 'surface_ids.h']
    if not exe.exists() or exe.stat().st_mtime < max(p.stat().st_mtime for p in src):
        OUT.mkdir(parents=True, exist_ok=True)
        subprocess.run(['cc', '-std=gnu99', '-O2', '-w', '-o', exe, HERE / 'check_fxworst.c'], check=True)
    return exe


def options(design, wopt, scroll, mopt):
    """The Settings bytes a check writes: (State.fx_opt, the Design for State.scenery's bits 5-7)."""
    return wopt | scroll << 4 | mopt << 6, design


def avail(hole):
    """What the draw's RAM rule sees in a battle whose free block is `hole` before the layer:
    the block once MOD_SURF's base copy is in it (surface.inc surf_begin reads HeapMax then)."""
    lay = json.loads((HERE / 'data/surface_layout.json').read_text())
    return max(0, hole - lay['heap'] - AVAIL_LOSS)


def draws(b, hole=None):
    """Every set battle b (battle()) can draw, in a battle whose free block before the layer
    is `hole` bytes (None: the draw without its RAM rule): [{fx: [catalogue numbers], rain, w,
    night, count (cases over the 5.3 M), settable: (design, wopt, scroll, mopt) or None}]."""
    import fxpick
    blk = b['block']
    if not blk:
        return [dict(fx=[], rain=0, w=255, night=0, count=1, settable=(1, 0, 0, 0))]
    cat = fxpick.catalogue()
    straight = cat.index(fxpick.STRAIGHT_RAIN)
    out = []
    if blk[1] & 0x80:                    # the draw's candidates: the engine's own pick
        seeds = ','.join('%d:%d' % (d, fxpick.seed_of(d, b['map'])) for d in range(2, 8))
        OUT.mkdir(parents=True, exist_ok=True)
        tmp = OUT / ('block-%d.bin' % b['map'])
        tmp.write_bytes(blk)
        ram = ''
        if hole is not None:
            ram = OUT / ('ram-%d.txt' % b['map'])
            ram.write_text(fxpick.ram_text(fxpick.ram_model(b['map'], avail(hole), nw=b['nw'])))
        runs = [subprocess.Popen([_exe(), tmp, str(b['original']), seeds, ram, str(w)], stdout=subprocess.PIPE, text=True)
                for w in range(9)]       # (a weather option each, in parallel: ~4 s instead of ~35)
        got = {}
        for p in runs:
            text = p.communicate()[0]
            if p.returncode:
                raise SystemExit('fx_worst: check_fxworst failed (%d)' % p.returncode)
            for line in text.splitlines():
                head, fx, how = (x.split() for x in line.split('|'))
                count, rain, w, night = map(int, head)
                k = (tuple(map(int, fx)), rain, w, night)
                d = got.setdefault(k, dict(fx=list(k[0]), rain=rain, w=w, night=night, count=0, settable=None))
                d['count'] += count
                if d['settable'] is None and how != ['-']:
                    d['settable'] = tuple(map(int, how))
        out += got.values()
    own = [blk[6 + 4 * i] for i in range(blk[0])]   # Design "the map's own" (surface.inc surf_begin)
    out.append(dict(fx=sorted(f for f in own if f != straight), rain=int(straight in own), w=255, night=0,
                    count=0, settable=(1, 0, 0, 0), own=True))
    return out


def _parts_tag():
    data = HERE / 'data'
    h = hashlib.sha1()
    for n in ('surface_layout.json', 'surface_parts.h', 'ffsurf1.bin', 'ffsurf2.bin'):
        p = data / n
        h.update(p.read_bytes() if p.exists() else b'-')
    return h.hexdigest()[:8]


def priced(b, ds):
    """Each draw with its cost (k cycles a frame) and its RAM: `need`, the free block it takes
    before the layer (MOD_SURF's base copy, then fxpick.ram_bytes: the Surf block and the parts,
    as the engine's draw counts them, the water tiles in the pose cache's tail), and its parts."""
    import fxpick
    import surface_fx
    blk = b['block']
    cost, zone = {}, {}
    if blk:
        for i in range(blk[0]):              # the Studio's own set
            zone[blk[6 + 4 * i]] = blk[7 + 4 * i]
    if blk and blk[1] & 0x80:
        at0 = 6 + 4 * blk[0]
        for k in range(blk[at0]):
            e = blk[at0 + 2 + 6 * k:at0 + 8 + 6 * k]
            cost[e[0]], zone[e[0]] = e[4], e[1]
    zbits = (True, bool(blk[2] | blk[3]) if blk else False, bool(blk[4] | blk[5]) if blk else False)
    lay = json.loads((HERE / 'data/surface_layout.json').read_text())
    r = fxpick.ram_model(b['map'], 0, True, b['nw'])
    cat = fxpick.catalogue()
    rams = {}
    for d in ds:
        d['ids'] = [cat[f] for f in d['fx']]
        d['cost_k'] = sum(cost.get(f, surface_fx.cost_k(cat[f])) for f in d['fx']) + fxpick.RAIN_K * d['rain']
        t = tuple(d['fx'])
        if t not in rams:                # (the same set under another weather or moment)
            ents = [dict(fx=f, zone=zone.get(f, 0)) for f in t]
            rams[t] = dict(need=lay['heap'] + KEEP_HEAP + fxpick.ram_bytes(ents, r, zbits) if t else 0,
                           parts=sorted({r['part'][f] for f in t if r['part'][f]}), sizes=sizes(t, r),
                           lent=min(AC_LEND, -(-b['nw'] * r['tile'] // AC_ENTRY)))
        d['ram'] = rams[t]
    return ds


def pick_room(hole):
    """(the battle-start draw's part, the room it has): the door copies that part after the
    base, into what the base leaves of the hole (surface_door.inc surf_load, no air kept); a
    part over it means no draw at all, so no effect on that battle (Gariland 2026-12-16: the
    wide water's base +308 bytes left 4,760 for a 4,908-byte part, and ram-check only said
    "keeps nothing")."""
    import surface_report
    lay = json.loads((HERE / 'data/surface_layout.json').read_text())
    pick = int(re.search(r'#define SURF_PART_PICK (\d+)', (HERE / 'data/surface_parts.h').read_text())[1])
    return surface_report.banks()[0][pick][0], hole - lay['heap'] - AVAIL_LOSS


# The pose cache the draw's part borrows when the heap cannot take it (surface_door.inc, op 8
# bit 7: AC_N entries of UNIT_FB bytes, one left; 2026-12-21).
PICK_CACHE = (32 - 1) * 208


def sizes(fx, r):
    """The parts of a set in the order the door copies them (surface.inc surf_begin: each effect's,
    then the sprites' when it draws with them; the masks' last: edge, near, points, zone)."""
    out, need = [], 0
    for f in fx:
        need |= r['needs'][f]
        out += [p for p in (r['part'][f], r['p_spr'] if r['spr'][f] else 0) if p and p not in out]
    out += [r[p] for bit, p in ((2, 'p_edge'), (4, 'p_near'), (32, 'p_zpts'), (8, 'p_zone')) if need & bit]
    return [r['psize'][p] for p in out]


def fits(d, hole):
    """The set installs whole in a free block of `hole` bytes before the layer: the last part
    leaves KEEP bytes (surface_door.inc), or one part goes into the pose cache under the lent
    tiles (surface.inc op 8). The engine's own draw does not count on the latter."""
    ram = d['ram']
    if not d['fx'] or ram['need'] + KEEP <= hole:
        return True
    if not d.get('own') or not ram['sizes'] or not ram['lent']:
        return False
    free, under = hole - ram['need'] + sum(s + KEEP_HEAP for s in ram['sizes']), False
    if free < KEEP:
        return False
    for s in ram['sizes']:
        if free >= s + KEEP:
            free -= s + KEEP_HEAP
        elif not under and ram['lent'] - (-s // AC_ENTRY) <= AC_BOTH:
            under = True
        else:
            return False
    return True


def name(d):
    return '+'.join(d['ids']) or 'no layer'


def worst(spec=SPEC, holes=None):
    """{'key', 'battles': [{band, prefix, map, original, hole, draws, costliest, costliest_settable,
    biggest, biggest_settable}]}, the four as draws (dicts above). holes: {prefix: the battle's free
    block before the layer} (ram-check measures it), the draws then under their RAM rule."""
    holes = holes or {}
    k = key(spec)
    tag = '-'.join('%s%d' % (p, holes[p]) for p in sorted(holes))
    tag = tag and tag + '-l%d' % AVAIL_LOSS   # (the hole's draws depend on it: the cache too)
    cache = OUT / ('worst%d-%s-%s%s.json' % (MODEL, k, _parts_tag(), '-' + tag if tag else ''))
    if cache.exists():
        return json.loads(cache.read_text())
    out = dict(key=k, battles=[])
    lst = [(band, prefix, battle(path)) for band, prefix, path in battles(spec)]
    _exe()
    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(len(lst)) as pool:   # (the C, ~5 s a battle, in parallel)
        found = list(pool.map(lambda t: draws(t[2], holes.get(t[1])), lst))
    for (band, prefix, b), ds in zip(lst, found):
        ds = priced(b, ds)
        sett = [d for d in ds if d['settable']]
        top = lambda lst, f: max(lst, key=lambda d: (f(d), len(d['fx']), d['fx']))
        cost, ram = (lambda d: d['cost_k']), (lambda d: d['ram']['need'])
        out['battles'].append(dict(band=band, prefix=prefix, map=b['map'], original=b['original'], draws=ds,
                                   hole=holes.get(prefix),
                                   costliest=top(ds, cost), costliest_settable=top(sett, cost),
                                   biggest=top(ds, ram), biggest_settable=top(sett, ram)))
    OUT.mkdir(parents=True, exist_ok=True)
    cache.write_text(json.dumps(out) + '\n')
    return out


def of(spec, prefix, hole=None):
    """The battle of route `prefix` in worst(), its draws under the RAM rule of `hole`."""
    return [b for b in worst(spec, {prefix: hole} if hole is not None else None)['battles'] if b['prefix'] == prefix][0]


def forced(spec, prefix, what, hole=None):
    """The settable draw a check forces on battle `prefix`: the costliest ('cost') or the biggest
    in RAM ('ram'), among those that install whole in `hole` bytes when given (a set the engine
    trims measures another one; the draws that do not fit are ram-check's rule).
    {ids, cost_k, ram, settable, fx_opt, design, key, worst (the same over every draw, a new
    draw's included)}."""
    b = of(spec, prefix, hole)
    f = (lambda d: d['cost_k']) if what == 'cost' else (lambda d: d['ram']['need'])
    lst = [d for d in b['draws'] if d['settable'] and (hole is None or fits(d, hole))]
    every = [d for d in b['draws'] if hole is None or fits(d, hole)]
    top = lambda l: max(l, key=lambda d: (f(d), len(d['fx']), d['fx']))
    if not lst:
        raise SystemExit('fx_worst: no draw a fixed Design makes on %s installs in %s bytes' % (prefix, hole))
    d, w = top(lst), top(every)
    opt, design = options(*d['settable'])
    return dict(ids=d['ids'], cost_k=d['cost_k'], ram=d['ram'], settable=d['settable'], fx_opt=opt,
                design=design, key=key(spec), worst=dict(ids=w['ids'], cost_k=w['cost_k'], ram=w['ram']))


def hole(emu, strict=True):
    """The free block the layer is installed in: the largest, at a battle's first frame, before
    MOD_SURF's base is in the heap (ram-check's states, story_to_battle's). The layer already
    in: an error, or None when not strict (check_fx_limits' trials, which do not read it)."""
    import check_fx_limits as L
    if L.layer_state(emu, L.surf_image_bytes()) is not None:
        if not strict:
            return None
        raise SystemExit('fx_worst: the surface layer is already in the heap, no hole to read')
    return emu.heap()['max_block']


def force(emu, f):
    """The Settings that make draw f (forced()), written in State before the layer is set up."""
    for _ in range(10):                  # (a state caught inside the game's own write of `scenery`
        # lost it, and a new draw was measured in its place: Sweegy, 2026-12-27; the layer comes
        # some 8 game frames later)
        emu.post('/mem?addr=%d' % emu.addr('fx_opt'), bytes([f['fx_opt']]))
        sc = emu.read('scenery')
        emu.post('/mem?addr=%d' % emu.addr('scenery'), bytes([(sc & 0x1F) | f['design'] << 5]))
        emu.frames(1)
        if emu.read('scenery') >> 5 == f['design'] and emu.read('fx_opt') == f['fx_opt']:
            return
    raise SystemExit('fx_worst: the battle does not keep the forced Settings')


def stale(target, now, what='target'):
    """Why a target saved under another forced draw cannot be compared, or None: {effects} in
    both. The catalogue's key alone moves with any map or price: the set played is the same."""
    if target.get('effects') == now['ids']:
        return None
    return ('%s STALE, regenerate it: saved on catalogue %s with %s, the catalogue is now %s and its '
            'draw %s (fx_worst.py; a deliberate change: --save-baseline, the before/after in the ti-card)'
            % (what, target.get('catalogue'), '+'.join(target.get('effects') or []) or 'no layer',
               now['key'], '+'.join(now['ids']) or 'no layer'))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('spec', nargs='?', type=Path, default=SPEC)
    ap.add_argument('--json', type=Path)
    ap.add_argument('--hole', action='append', default=[], metavar='PREFIX=BYTES',
                    help='a battle\'s free block before the layer (ram-check): its draws under the RAM rule')
    a = ap.parse_args()
    w = worst(a.spec, {h.split('=')[0]: int(h.split('=')[1]) for h in a.hole} or None)
    print('catalogue key %s' % w['key'])
    for b in w['battles']:
        n = len(b['draws'])
        print('%s (band %d, map %03d, scenario weather %d): %d distinct draws, %d settable'
              % (b['prefix'], b['band'], b['map'], b['original'], n, sum(1 for d in b['draws'] if d['settable'])))
        for what in ('costliest', 'costliest_settable', 'biggest', 'biggest_settable'):
            d = b[what]
            print('  %-19s %-22s %3dk  %5d bytes  %s' % (what, name(d), d['cost_k'], d['ram']['need'],
                                                   d['settable'] or 'new draw only'))
    if a.json:
        a.json.write_text(json.dumps(w, indent=1) + '\n')
    return 0


if __name__ == '__main__':
    sys.exit(main())
