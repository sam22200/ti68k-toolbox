#!/usr/bin/env python3
"""The battle-start draw on the calculator is the Studio's (user 2026-12-13): surface_pick.inc
compiled for the PC (check_fxpick.c) and studio/fxpick.py's pick give the same set for every
case -- maps with water, without, with falls, towns; the four options; the scenario's rain;
the build's carried subset; a night battle's block; the RAM rule at three heap sizes -- and every
set keeps the rules (under the RAM rule: it installs whole, fxpick.ram_fits) (budget,
slots, groups, scroll, the moment's light: no day effect by night nor night one by day, no sun
by night, about one auto draw in four by night)."""
import random
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent / 'studio'), str(HERE.parent / 'tools')]
import fxpick as P  # noqa: E402
import mapstudio as ms  # noqa: E402
import surface_fx  # noqa: E402

# + the heaviest with water (88: depth and water tiles) and the heaviest view (32)
MAPS = (22, 56, 72, 76, 77, 83, 85, 88, 32)


def engine(path):
    """The engine's own draws (check_surface_fx.c writes surface-draw.txt: a fixed Design and
    the options on a battle): each must be fxpick's set for that map and seed."""
    tab, bad, cat = P.table(), set(P.forbidden()), P.catalogue()
    own = {cat.index(i) for i in P.OWN_RAIN}
    pools, n, fails = {}, 0, 0
    for line in Path(path).read_text().splitlines():
        w = line.split()
        v = dict(zip(w[0:18:2], map(int, w[1:18:2])))
        got = list(map(int, w[19:]))
        m = v['map']
        if m not in pools:
            pools[m] = P.pool(m)
        wi, picks, rain, night = P.pick(pools[m], tab, bad, v['weather'], v['scroll'], P.seed_of(v['design'], m),
                                        v['original'], own, None, v['moment'], P.night_map(m),
                                        cores=P.fx.cores(m))
        want = [e['fx'] for e in picks]
        drew = 255 if wi is None else wi
        if not want and not rain:
            drew = 255                   # nothing drawn: no block installed, no weather to read
        n += 1
        if got != want or v['drew'] != drew or v['rain'] != int(rain) or (want and v['night'] != int(night)):
            fails += 1
            print('FAIL engine %s\n  Py drew %d rain %d night %d fx %s' % (line, drew, rain, night, ' '.join(map(str, want))))
    print('fxpick --engine: %d engine draws = the Studio\'s, %d failures' % (n, fails))
    return fails != 0 or not n


def main():
    out = HERE / 'x/fxpick'
    out.mkdir(parents=True, exist_ok=True)
    h, text = HERE.parent / 'surface_pick.h', surface_fx.pick_header()   # (tools/chapter_desc.py writes it too)
    if not h.exists() or h.read_text() != text:
        h.write_text(text)
    exe = out / 'check_fxpick'
    subprocess.run(['cc', '-std=gnu99', '-O1', '-Wall', '-Wno-unused-function', '-o', exe, HERE / 'check_fxpick.c'], check=True)
    tab, bad, cat = P.table(), set(P.forbidden()), P.catalogue()
    own = {cat.index(i) for i in P.OWN_RAIN}
    rnd = random.Random(5)
    cases = fails = nights = autos = night_fx = day_fx = ram_cases = 0
    for m in MAPS + ('night',):
        nmap = m == 'night'              # Gariland's block marked as a night battle's
        if nmap:
            m = 22
        g = ms.geometry(m)
        pool = P.pool(m)
        blk = bytearray(surface_fx.effects_block(m, [], [], g['nx'], g['nz'], pool))
        if nmap:
            blk[1] |= 0x40
        assert bool(blk[1] & 0x40) == (nmap or P.night_map(m))
        (out / 'b.bin').write_bytes(blk)
        # the entries as the C reads them back from the block (offsets included)
        at0 = 6 + 4 * blk[0]
        ents = [dict(fx=blk[at0 + 2 + 6 * k], zone=blk[at0 + 3 + 6 * k], at=struct.unpack_from('>H', blk, at0 + 4 + 6 * k)[0],
                     cost=blk[at0 + 6 + 6 * k], weight=blk[at0 + 7 + 6 * k]) for k in range(blk[at0])]
        assert [e['fx'] for e in ents] == [e['fx'] for e in pool]
        cores = P.fx.cores(m)            # the wide water's cores, in the block's pad byte
        assert blk[at0 + 1] == cores and all(P.fx.core_ok(m, cat[e['fx']]) for e in ents)
        for carried in (None, set(rnd.sample(range(len(cat)), 30))):
            lines = [(w, sc, rnd.randrange(65536), orig, mo) for w in range(9) for sc in range(3) for orig in (0, 2, 3, 9)
                     for mo in range(3) for _ in range(4 if mo else 12)]
            arg = '' if carried is None else ','.join(map(str, sorted(carried)))
            res = subprocess.run([exe, out / 'b.bin', arg], input=''.join('%d %d %d %d %d\n' % x for x in lines),
                                 capture_output=True, text=True, check=True).stdout.splitlines()
            for (w, sc, seed, orig, mo), got in zip(lines, res):
                wi, picks, rain, night = P.pick(ents, tab, bad, w, sc, seed, orig, own, carried, mo, bool(blk[1] & 0x40),
                                                cores=blk[at0 + 1])
                want = '%d %d %d' % (255 if wi is None else wi, rain, night) + ''.join(' %d:%d:%d' % (e['fx'], e['zone'], e['at']) for e in picks)
                cases += 1
                if not mo and not nmap and w != 2 and not P.night_map(m):
                    autos += 1; nights += night
                night_fx += night and any(tab[e['fx']][1] >> 6 == 2 for e in picks)   # (a night effect drawn)
                day_fx += not night and any(tab[e['fx']][1] >> 6 == 1 for e in picks)
                # the rules, on the Python side (the same set as the C's)
                limit = P.LIMIT_K - (P.RAIN_K if wi in (P.RAIN, P.STORM) else 0)
                plimit = P.PAN_LIMIT_K - (P.RAIN_K if wi in (P.RAIN, P.STORM) else 0)
                slots = [tab[e['fx']][1] & 7 for e in picks]
                ok = (got == want and not (orig == 9 and not w and wi in P.WET_ONLY) and sum(e['cost'] for e in picks) <= limit
                      and sum(P.pan_k(e['fx']) for e in picks if e['cost']) <= plimit   # whole on a pan
                      and len({tab[e['fx']][2] for e in picks}) == len(picks)
                      and sum(s < 2 for s in slots) <= 1 and slots.count(2) <= 2
                      and all(slots.count(s) <= 1 for s in (3, 4, 5))
                      and all(P.level_ok(tab[e['fx']][1] >> 3 & 3, sc) for e in picks)
                      and (sc != 1 or sum(1 for e in picks if e['cost']) <= 1)
                      and P.catalogue().index(P.STRAIGHT_RAIN) not in [e['fx'] for e in picks]   # rain.inc's
                      and (not rain or wi in (P.RAIN, P.STORM))
                      and night == (mo == 2 if mo else nmap or P.night_map(m) or (w != 2 and night))
                      and not (night and wi == P.SUN and w != 2)
                      and all(tab[e['fx']][1] >> 6 != (1 if night else 2) for e in picks)
                      and (carried is None or all(e['fx'] in carried for e in picks))
                      and (not cores or sum(cat[e['fx']] in P.fx.CORE for e in picks) <= cores))
                if not ok:
                    fails += 1
                    if fails < 6:
                        print('FAIL map %d case %s carried=%s\n  C  %s\n  Py %s' % (m, (w, sc, seed, orig), arg[:40], got, want))
        # the RAM rule (user 2026-12-15): the same draw from the same model, every set fitting
        zb = (True, bool(blk[2] | blk[3]), bool(blk[4] | blk[5]))
        for av in (2500, 6000, 9500):
            ram = P.ram_model(m, av)
            if ram is None:                  # (before a build: no banks to read the parts from)
                continue
            (out / 'ram.txt').write_text(P.ram_text(ram))
            lines = [(w, sc, rnd.randrange(65536), orig, mo) for w in range(9) for sc in range(3) for orig in (0, 2)
                     for mo in range(3) for _ in range(2)]
            res = subprocess.run([exe, out / 'b.bin', '', out / 'ram.txt'], input=''.join('%d %d %d %d %d\n' % x for x in lines),
                                 capture_output=True, text=True, check=True).stdout.splitlines()
            for (w, sc, seed, orig, mo), got in zip(lines, res):
                wi, picks, rain, night = P.pick(ents, tab, bad, w, sc, seed, orig, own, None, mo, bool(blk[1] & 0x40),
                                                None, ram, zb, cores=blk[at0 + 1])
                want = '%d %d %d' % (255 if wi is None else wi, rain, night) + ''.join(' %d:%d:%d' % (e['fx'], e['zone'], e['at']) for e in picks)
                cases += 1; ram_cases += 1
                ok = got == want and (not picks or P.ram_fits(picks, ram, zb))
                if not ok:
                    fails += 1
                    if fails < 6:
                        print('FAIL RAM map %d avail %d case %s\n  C  %s\n  Py %s' % (m, av, (w, sc, seed, orig, mo), got, want))
    share = nights / max(1, autos)
    print('fxpick: %d cases on %d maps + a night battle (%d under the RAM rule), %d failures; auto by night %.1f %% (%d of %d); '
          'sets with a night effect by night %d, with a day effect by day %d'
          % (cases, len(MAPS), ram_cases, fails, 100 * share, nights, autos, night_fx, day_fx))
    return fails != 0 or not 0.18 < share < 0.32 or not night_fx or not day_fx


if __name__ == '__main__':
    sys.exit(engine(sys.argv[2]) if sys.argv[1:2] == ['--engine'] else main())
