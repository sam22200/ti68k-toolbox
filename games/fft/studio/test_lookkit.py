#!/usr/bin/env python3
"""The look computed on the device that shows it, checked against the PC's: each case's
kit (look.kit_bytes) and the PC's TI picture with the record's units (ms.picture) for a
dozen looks -- every knob, both C2 styles, the flat one, the bank, palette offsets, the rim
-- then the browser's code (web/lookkit.js, under node) and the console's
(tools/ti3ds/src/lookkit.h, compiled on the PC with zlib) must draw the same pixels.

Then the water's animation (look.water_frame) over each case's first picture, a few frames
of every mode and tone.

Cases: Gariland's four views (its bank style too, its bushes outlined), Orbonne's bank and a
C2 re-rip of it,
Sweegy (74: water palettes, foliage cards), falls (83), a mine (28), Zeklaus's cacti (76):
about 130 looks a language, a few seconds once the
views' renders are in the Studio's cache.

usage: test_lookkit.py        (make -C games/fft studio-test)
"""
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path.insert(0, str(HERE))
import numpy as np       # noqa: E402
from scipy import ndimage   # noqa: E402
import look              # noqa: E402
import mapstudio as ms   # noqa: E402

STYLES = ('c2', 'c2-light', 'flat', 'bank')
LOOKS = [{}, dict(contrast=.35), dict(brightness=-2), dict(brightness=3, contrast=1.2), dict(shadow=1),
         dict(shadow=-2), dict(colour=1), dict(colour=-1.5, shadow=2), dict(style='c2-light'),
         dict(style='flat', offsets={'1': 2, '3': -1}), dict(rim=4), dict(rim=0, colour=2, shadow=-1, brightness=-4,
                                                                       contrast=.2),
         dict(outline=1), dict(outline=0, style='c2-light'), dict(outline=1, offsets={'7': -1}),
         dict(matter=.5), dict(matter=1, colour=1, shadow=1), dict(matter=.25, style='flat', brightness=-1),
         dict(crisp=1), dict(light=2), dict(light=-1, shadow=1, crisp=.5), dict(seams=1), dict(features=1),
         dict(features=2), dict(features=1, elements={'P1': 'fill', 'F1': 'off', 'C2': 'fill', 'P3': 'off'}),
         dict(elements={'P2': 'contour', 'F1': 'fill', 'C1': 'contour'}),
         dict(features=3), dict(features=4, colour=1), dict(features=5, style='c2-light'),
         dict(features=1, elements={'C': 'off', 'P': 'dark', 'P3': 'contrast', 'F': 'light', 'F2': 'fill'}),
         dict(matter=.5, crisp=.5, light=1, seams=1, features=2, colour=-1, offsets={'2': 1}, elements={'P4': 'contour'}),
         dict(volumes=1), dict(volumes=2), dict(volumes=2, style='c2-light', colour=1), dict(volumes=2, style='flat', rim=3),
         dict(volumes=1, features=1, outline=1, seams=1, light=-1), dict(volumes=2, fold=1),
         dict(volumes=2, fold=2, style='c2-light'), dict(volumes=2, fold=1, style='flat', colour=-1), dict(volumes=1, fold=1),
         dict(relight=0), dict(relight=1), dict(relight=.25, light=1, colour=1, shadow=1),
         dict(relight=.75, matter=.5, crisp=.5, style='c2-light'),
         dict(relight_view=0), dict(relight_view=0, relight=1), dict(relight_view=3, relight=.25, light=-1, colour=1),
         dict(relight_view=2, relight=1, shadow=-1, style='flat'), dict(relight_view=1, relight=0),
         dict(seams=0), dict(seams=2, style='c2-light', colour=1), dict(seams=2, matter=.5, relight_view=3),
         dict(seams=3), dict(seams=3, style='flat', crisp=.5),
         # a view's own lighting (user 2026-12-11): each case's view takes its own, or the look's
         dict(views={'0': dict(relight=1, relight_view=2), '1': dict(relight=0, relight_view=-1),
                     '2': dict(relight=.25, relight_view=3), '3': dict(relight=.75, relight_view=0)}),
         dict(relight=1, relight_view=1, views={'2': dict(relight=.5, relight_view=-1)}),
         dict(under=0), dict(under=1, style='c2-light'), dict(under=2, volumes=1),   # the underside's grey
         dict(thresholds=1), dict(thresholds=1, style='flat', under=2),          # the thresholds without the underside
         dict(thresholds=1, contrast=.75, brightness=-1.5, shadow=-1, views={'1': dict(relight=1, relight_view=0)}),
         # the rules of 2026-12-22: one tone per material, natural ground in blocks, trees one grey
         dict(unify=1), dict(unify=.5, matter=.5, crisp=.5), dict(blocks=1), dict(blocks=3, shadow=1, seams=3),
         dict(blocks=2, seams=1, style='flat', colour=1), dict(trees=1), dict(trees=1, matter=1, volumes=1),
         dict(unify=1, blocks=1, trees=1, relight_view=0, contrast=1.05, brightness=1, thresholds=1),
         dict(unify=.25, blocks=3, trees=1, relight=.25, relight_view=1, contrast=.75, brightness=.5, volumes=1),
         dict(edge=1), dict(edge=1, under=0, volumes=1), dict(edge=1, style='c2-light', under=1), dict(edge=1, style='flat', rim=2)]
# every knob that draws a line or moves a grey near the edge, at once
EDGE_LOOKS = [{}, dict(style='c2-light', seams=1, volumes=2, fold=1, features=1, under=2, brightness=-2),
              dict(seams=3, volumes=2, features=2, under=0, contrast=.2, shadow=-2, blocks=3, trees=1)]
WATER_MODES = ('none', 'still', 'rapid', 'static', 'falls', 'plain')
WATERS = [('still', 'dark', 0), ('still', 'texture', 9), ('rapid', 'light', 4), ('static', 'dark', 37),
          ('falls', 'light', 51), ('falls', 'texture', 2), ('none', 'dark', 3), ('still', 'scales-light', 17),
          ('rapid', 'scales-dark', 6), ('plain', 'scales-light', 17)]   # mode, tone, frame
TONES = ('texture', 'light', 'dark', 'scales-light', 'scales-dark')   # the clients' tone numbers (lookkit_water)
CASES = [(22, 0), (22, 1), (22, 2), (22, 3), (56, 0), (56, 1), (74, 0), (83, 1), (28, 2), (76, 0), (50, 2), (77, 2), (103, 0), (103, 3), (73, 1)]


def line(p):
    p = look.normal(p)
    offs = sorted(p['offsets'].items())
    els = list(p['elements'].items())
    vw = sorted(p['views'].items())
    return 'L %d %r %r %r %r %d %d %r %r %r %d %d %d%s %d%s %d %d %r %d %d%s %d %d %r %d %d %d\n' % (
        STYLES.index(p['style']), p['contrast'], p['brightness'], p['shadow'], p['colour'],
        -1 if p['rim'] is None else p['rim'], -1 if p['outline'] is None else p['outline'], p['matter'],
        p['crisp'], p['light'], p['seams'], p['features'], len(offs),
        ''.join(' %s %d' % kv for kv in offs), len(els), ''.join(' %s %d' % (n, look.TREATMENTS.index(t)) for n, t in els),
        p['volumes'], p['fold'], p['relight'], p['relight_view'], len(vw),
        ''.join(' %s %r %d' % (r, v['relight'], v['relight_view']) for r, v in vw), p['under'], p['thresholds'],
        p['unify'], p['blocks'], p['trees'], p['edge'])


def main():
    # the decor cards the white silhouette goes around: Gariland's two bushes, Zeklaus's
    # cacti (the C2 control's 64 triangles), none in a mine
    for m, n in ((22, 32), (76, 64), (28, 0)):
        g = ms.geometry(m)
        got = len(ms.extract.card_polygons(g['polys'], g['tex'], g['pal']))
        assert got == n, 'map %d: %d decor cards, expected %d' % (m, got, n)
    tmp = Path(tempfile.mkdtemp(prefix='lookkit-'))
    try:
        manifest = []
        for m, rot in CASES:
            # the bank style on Orbonne's view 0 and on one of Gariland's; Orbonne's view 1 re-ripped
            looks = [dict(p, style='bank') for p in LOOKS] if (m, rot) in ((56, 0), (22, 3)) else LOOKS
            kit = tmp / ('%03d-%d.kit' % (m, rot))
            kit.write_bytes(look.kit_bytes(m, rot))
            exp = tmp / ('%03d-%d.exp' % (m, rot))
            exp.write_bytes(b''.join(ms.picture(m, 'ti', rot, params=p).tobytes() for p in looks))
            manifest.append('K %s %s %d %d\n' % (kit, exp, len(looks), rot) + ''.join(line(p) for p in looks))
            # the map's outer edge: a relief line there is solid in every look, back and front (user
            # 2026-12-25 and 12-27), the decor's own white silhouette aside; beside water none, or
            # solid too with the edge knob
            k = look.kit(m, rot)
            for p in EDGE_LOOKS:
                g, _ = look.render(k, dict(p, edge=1))
                white = 0 if look.normal(p)['under'] >= (1 if p.get('style') == 'c2-light' else 2) else 3
                for side in (k['border'] * (k['still'] == 0), k['shore'] * (k['still'] == 0)):
                    for v, want in ((1, 3), (2, white)):
                        holes = (g[(side == v) & ~k['outline']] != want).sum()
                        assert not holes, 'map %d view %d: %d dots on the outer edge with %r' % (m, rot, holes, p)
                assert not (look.render(k, p)[1] & (k['shore'] > 0)).any(), 'a line beside water: map %d view %d' % (m, rot)
            bg = np.fliplr(look.base(m, rot)['bg'])
            edge = k['ledge'] & ndimage.binary_dilation(bg) & ~k['outline'] & (k['border'] != 2) & (k['still'] == 0)
            for p in EDGE_LOOKS:
                holes = (look.render(k, p)[0][edge] != 3).sum()
                assert not holes, 'map %d view %d: %d dots on the edge with %r' % (m, rot, holes, p)
            # the water's frames over the first look's picture (look.water_frame)
            k = look.kit(m, rot)
            top, rows = k['top'], k['rows']
            bits = (k['drawn']['water'] * 4 | k['falls'] * 64).astype(np.uint8)
            unit = np.zeros(bits.shape, np.uint8)
            unit[top:top + rows] = look.overlay(m, rot)
            grey = np.searchsorted(-np.array(ms.GREYS, int), -ms.picture(m, 'ti', rot, params=looks[0]).astype(int))
            for j, (mode, tone, t) in enumerate(WATERS):
                w = tmp / ('%03d-%d-w%d.exp' % (m, rot, j))
                w.write_bytes(np.array(ms.GREYS, np.uint8)[look.water_frame(bits, unit, top, grey, t, mode, tone)].tobytes())
                manifest.append('W %d %d %d %s\n' % (WATER_MODES.index(mode), TONES.index(tone), t, w))
        (tmp / 'cases.txt').write_text(''.join(manifest))
        cbin = tmp / 'lookkit_test'
        subprocess.run(['gcc', '-O2', '-Wall', '-o', str(cbin), str(ROOT / 'tools/ti3ds/test/lookkit_test.c'), '-lz',
                        '-lm'], check=True)
        bad = 0
        sent = [p for m, rot in CASES for p in ([dict(q, style='bank') for q in LOOKS] if (m, rot) in ((56, 0), (22, 3)) else LOOKS)]
        for cmd in ([str(cbin), str(tmp / 'cases.txt')],
                    ['node', str(HERE / 'web/test_lookkit.mjs'), str(tmp / 'cases.txt')]):
            r = subprocess.run(cmd, capture_output=True, text=True)
            wires = [x.split(' ', 2) for x in r.stdout.splitlines() if x.startswith('WIRE ')]
            for _, i, w in wires:                    # the console's snapshot: its look, read back by the PC
                if look.from_wire(w) != look.normal(sent[int(i)]):
                    print('C wire %s: %s is not %r' % (i, w, sent[int(i)]))
                    bad += 1
            if wires:
                print('lookkit C wire: %d looks read back' % len(wires))
            print('\n'.join(x for x in r.stdout.splitlines() if not x.startswith('WIRE ')))
            if r.returncode:
                print(r.stderr.strip())
                bad += 1
        if bad:
            sys.exit('test_lookkit: the clients do not draw the PC\'s look')
        print('test_lookkit: the browser and the console draw the PC\'s look pixel for pixel')
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main()
