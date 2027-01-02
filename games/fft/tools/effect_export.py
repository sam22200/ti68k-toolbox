#!/usr/bin/env python3
"""Bake one decoded effect into the frames the TI draws.

Why baked and not per quad. The preview thresholds the BLENDED sum of the
effect's quads -- at Stasis Sword's peak frame, 68 of them overlapping -- and
stamping each quad separately gives a different, much lighter picture. The thing
that has to reach the calculator is therefore the composite, per displayed
frame, cropped to its own bounding box: three planes (light, dark, mask) and the
box's offset from the victim's feet.

What it costs is measured and printed, not assumed: raw bytes, ZX0 bytes, the
widest box, and the blit each frame asks for.

    effect_export.py 163 --keep 0,2,3,4,5,6,9,10 --out data/ffe163.bin
"""
import argparse
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(ROOT / '.claude/skills/ti-port-ps1/scripts'))
import effect_anim as A            # noqa: E402
import core_audit, extract         # noqa: E402

# Levels as the engine spells them: grey = light + 2 * dark, 0 is white.
WHITE, LIGHT, DARK, BLACK = 0, 1, 2, 3


def luminance(im):
    import numpy as np
    a = im.astype(np.int32)
    return (a[:, :, 0] * 77 + a[:, :, 1] * 151 + a[:, :, 2] * 28) >> 8


def dilate(m):
    o = m.copy()
    o[1:, :] |= m[:-1, :]; o[:-1, :] |= m[1:, :]
    o[:, 1:] |= m[:, :-1]; o[:, :-1] |= m[:, 1:]
    return o


def tone(a, l, core):
    """The luminance the halo and core cuts are applied to (`--tone L,C`, the Effects
    Studio's, like a sprite's light and contrast): L lightens by 8 a step, C spreads the
    luminance around the middle of the two cuts by 15 % a step. The cuts are measured on the
    untoned picture, or a lighter picture would only raise them. Unchanged without it."""
    lt, ct = ([float(v) for v in a.tone.split(',')] + [0.0])[:2] if getattr(a, 'tone', None) else (0.0, 0.0)
    if not (lt or ct):
        return l
    m = (a.halo + core) / 2.0
    return m + (l + 8 * lt - m) * (1 + .15 * ct)


def drawn_ims(a, *args, **kw):
    """(frames, ink): the render the thresholds read. An effect whose every part subtracts
    (B-F: Black Ink) draws nothing on black, so it is drawn on white and turned over: what
    it takes from the picture is then its light, and `ink` says to draw it black."""
    ims = A.render(*args, **kw)
    if not ims or any((luminance(im) > a.halo).any() for im in ims[::a.step]):
        return ims, False
    ink = [255 - im for im in A.render(*args, ground=255, **kw)]
    lit = any((luminance(im) > a.halo).any() for im in ink[::a.step])
    return (ink, True) if lit else (ims, False)


def rows_of(level, drawn, rim, x0, y0, w, h, black=None):
    """One frame as PER-ROW SPANS: (x0 byte, n bytes, light, mask, rim) a row.

    A rectangle pays for every byte of its bounding box, and an effect's box is
    mostly empty: Night Sword's blade is 73 rows tall and a handful of pixels
    wide over most of them. Trimming each row to its own run took the frame from
    368,888 cycles -- over the budget -- to what the measurement below says.

    THERE IS NO DARK PLANE. The effect only ever uses two of the four levels,
    white for the core and light grey for the halo, and both have their dark bit
    clear. The blit clears the destination's dark bit wherever it draws.

    `black` (an ink): a pixel both opaque and in the rim. The mask clears the
    destination first, so the rim, the opposite of what it covers, is black there
    whatever the map (`fx_bank_blit`).
    """
    out = bytearray()
    stride = (w + 7) // 8
    for y in range(h):
        light = bytearray(stride)
        mask = bytearray(b'\xff' * stride)
        rimp = bytearray(stride)
        for x in range(w):
            bit = 0x80 >> (x & 7)
            o = x >> 3
            if black is not None and black[y0 + y, x0 + x]:
                mask[o] &= (0xff ^ bit)
                rimp[o] |= bit
                continue
            if rim[y0 + y, x0 + x]:
                rimp[o] |= bit
                continue
            if not drawn[y0 + y, x0 + x]:
                continue
            mask[o] &= (0xff ^ bit)
            lv = int(level[y0 + y, x0 + x])
            assert not (lv & 2), 'un pixel sombre : le plan dark ne peut pas partir'
            if lv & 1:
                light[o] |= bit
        first, last = 0, stride
        while first < stride and mask[first] == 0xff and rimp[first] == 0:
            first += 1
        while last > first and mask[last - 1] == 0xff and rimp[last - 1] == 0:
            last -= 1
        n = last - first
        out += bytes((first, n))
        out += bytes(light[first:last]) + bytes(mask[first:last]) + bytes(rimp[first:last])
    return bytes(out)


def write_layers(a, raw, fr, seqs, cs, sec, centre, scale, out, feet0, canvas_h):
    """The Effects Studio's layers (user 2026-12-21: "cocher ou décocher les layers"): each
    emitter (and the native mesh) rendered ALONE, framed like the whole cast so the frames
    line up, and quantised with the export's own halo and core: 0 none, 1 light, 2 white, in
    the TI's 160x100 window (the ground at row 86). The console composites the ticked ones
    (the highest level, a black rim around) and estimates the bank from it.
    `layers.npz`: `L<inst>` (frames x 100 x 160), `C<inst>` colour thumbnails for the
    sheet; `layers.json`: each layer's draws and drawn pixels; `sheet.png`: a row a layer."""
    import json
    import numpy as np
    from collections import Counter
    from PIL import Image
    tl = A.schedule(fr, seqs, cs, A.phases(sec[7]), True, cur=A.curves(sec[4]), centre=centre,
                    phys=A.physics(sec[3])) or []
    draws = Counter(d['inst'] for d in tl)
    insts = sorted(draws) + (['mesh'] if A.mesh_actors(raw, sec, A.curves(sec[4]), a.id) else [])
    g = min(canvas_h - 14, feet0[1] + out['drop'])
    y0 = max(0, g - 86)
    first, last, core = out['first'], out['last'], out['core']
    arrays, info, sheet_rows = {}, [], []
    for inst in insts:
        ims = A.render(raw, fr, seqs, cs, (A.TI_W, canvas_h), feet0, scale, sec, True,
                       effect_id=a.id, eye=True, centre=centre, keep={inst})
        shown = ims[::a.step][first:last + 1] if ims else []
        lv = np.zeros((len(shown), 100, A.TI_W), np.uint8)
        for k, im in enumerate(shown):
            l = tone(a, luminance(im[y0:y0 + 100]).astype(float), core)
            lv[k][l > a.halo] = 1
            lv[k][l > core] = 2
        key = str(inst)
        arrays['L' + key] = lv
        pick = [int(i) for i in np.linspace(0, max(0, len(shown) - 1), 8)] if shown else []
        sheet_rows.append([np.asarray(shown[i][y0:y0 + 100], np.uint8) for i in pick])
        info.append(dict(inst=key, draws=draws.get(inst, 0), pixels=int((lv > 0).sum()),
                         frames=int((lv > 0).any(axis=(1, 2)).sum())))
    np.savez_compressed(a.layers / 'layers.npz', **arrays)
    (a.layers / 'layers.json').write_text(json.dumps(dict(
        effect=a.id, frames=last - first + 1, keep=a.keep, layers=info)))
    # the sheet, for whoever names the layers: cropped to the effect, enlarged
    union = np.zeros((100, A.TI_W), bool)
    for v in arrays.values():
        union |= (v > 0).any(0)
    ys, xs = np.nonzero(union)
    cx0, cx1 = (int(xs.min()), int(xs.max()) + 1) if len(xs) else (0, A.TI_W)
    cy0, cy1 = (int(ys.min()), int(ys.max()) + 1) if len(ys) else (0, 100)
    k = max(1, min(4, 120 // max(1, cy1 - cy0), 150 // max(1, cx1 - cx0)))
    W, H = (cx1 - cx0) * k, (cy1 - cy0) * k
    sh = Image.new('RGB', (40 + 8 * (W + 4), max(1, len(sheet_rows)) * (H + 4)), (40, 40, 40))
    from PIL import ImageDraw
    dr = ImageDraw.Draw(sh)
    for r, row in enumerate(sheet_rows):
        dr.text((4, r * (H + 4) + H // 2), info[r]['inst'], fill=(255, 255, 0))
        for c, im in enumerate(row):
            sh.paste(Image.fromarray(im[cy0:cy1, cx0:cx1]).resize((W, H), Image.NEAREST),
                     (40 + c * (W + 4), r * (H + 4)))
    sh.save(a.layers / 'sheet.png')
    print('  couches : %d -> %s' % (len(insts), a.layers))


# `--ball`: 22 images at the usual 15 a second, 44 ticks (fx_play.inc FX_SOUL).
BALL_IMAGES = 22
FX_SLOW = 64                           # `land`: with this bit, a slow fall (fx_play.inc fx_sky_high)
BALL_ARGS = '--exact --step 2 --rim black --halo 26 --factor 1.1'.split()


def main():
    import numpy as np
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('id', type=int)
    ap.add_argument('--keep', default=None)
    ap.add_argument('--pool', default='', metavar='A,B,C',
                    help="les blocs de RAM prêtés pendant un lavage, en octets. La "
                         "banque est découpée en autant de morceaux, chacun taillé "
                         "pour son bloc, et décimée JUSTE assez pour que l'ensemble "
                         "tienne. Le pool est le même pour tous les effets : c'est "
                         "ce qui rend la recette valable pour cinquante.")
    ap.add_argument('--ram', type=int, default=0, metavar='OCTETS',
                    help='un seul bloc : raccourci pour --pool OCTETS')
    ap.add_argument('--halo', type=int, default=12)
    ap.add_argument('--cap', type=int, default=82, metavar='PX',
                    help="rows the CAMERA can actually use above the feet. The screen\n"
                         " has a hundred and `cam_target` frames on head + FXB_CAM_PAD,\n"
                         " so beyond this the victim would be off the bottom. An effect\n"
                         " taller than this keeps its size and runs off the TOP of the\n"
                         " screen -- which a column survives and a shrink does not.")
    ap.add_argument('--scale', type=float, default=None, metavar='F',
                    help="render at this scale instead of TI_SCALE. The decoder draws\n"
                         " the original's quads, so going ABOVE 0.55 is a bigger render\n"
                         " and not an upscale -- an effect the original keeps small can\n"
                         " be made to read on a 160x100 screen. `--fit` still applies.")
    ap.add_argument('--fit', type=int, default=140, metavar='PX',
                    help="rows the effect may stand above the victim's feet. The"
                         " screen has a hundred and the camera keeps FXB_CAM_PAD"
                         " of sky, so this is what decides how low the victim"
                         " sits. An effect taller than this is SCALED DOWN, never"
                         " cropped.")
    ap.add_argument('--factor', type=float, default=0.90)
    ap.add_argument('--speed', type=float, default=1.0, metavar='F',
                    help="joue le lavage F fois plus vite. L'image affichee est\n"
                         " `(wash_t - 1) * frames / ticks` (fx_play.inc), donc\n"
                         " RACCOURCIR LES TICKS accelere l'effet sans toucher a\n"
                         " une seule image: la meme animation, moins longtemps.\n"
                         " C'est l'autre levier que --ram, et ils ne coutent pas\n"
                         " la meme chose -- --ram paie en images par seconde,\n"
                         " --speed ne paie qu'en duree. Plancher: un tick par\n"
                         " image, sous lequel des images ne seraient jamais vues.")
    ap.add_argument('--ball', default='', metavar='ID:EMITTER:SCALE',
                    help="a ball thrown by the caster before the effect: two steady pictures of that"
                         " emitter over BALL_IMAGES images, moved by the engine (fx_play.inc FX_SOUL;"
                         " the manifest's `flight` is 64 + its ticks)")
    ap.add_argument('--glide', default='', metavar='EMITTER:TICKS:I,J',
                    help="an object that comes down slowly from the sky (Raise's light) moved by the engine:"
                         " source images I and J in turn for TICKS ticks (62 at most), cut under that emitter's"
                         " middle and kept where it lands; --frames then picks what follows the landing")
    ap.add_argument('--pin', type=int, default=0, metavar='ROWS',
                    help="every image centred ROWS above the feet, whatever the original's motion: for a"
                         " shape the engine moves itself (the Souls' ball, fx_play.inc FX_SOUL)")
    ap.add_argument('--on-body', action='store_true',
                    help="every image centred on the target's column: a burst whose smoke drifts"
                         " sideways stays on the body")
    ap.add_argument('--frames', default=None, metavar='0,2,5-9',
                    help="the source images kept (the Effects Studio's choice), before the"
                         " pool's own decimation; the pace is kept. None: every image")
    ap.add_argument('--sizes', type=Path, default=None, metavar='JSON',
                    help="writes each shipped image's raw bytes and source index, the"
                         " archive and raw totals (the Studio's console counts with them)")
    ap.add_argument('--tone', default=None, metavar='L,C',
                    help="the Effects Studio's tone, like a sprite's look: L lightens (+8"
                         " luminance a step), C spreads the luminance around the middle of"
                         " the halo and core cuts (+15%% a step); the cuts themselves are"
                         " measured as before. None or 0,0: unchanged")
    ap.add_argument('--step', type=int, default=2, choices=(1, 2),
                    help="one image every STEP frames of the original's 30 a second: 2, or 1 for a"
                         " blow so short that one image in two loses it (Choco Attack's star)")
    ap.add_argument('--exact', action='store_true',
                    help="the particles' motion as the decompilation has it (effect_anim.EXACT):"
                         " needed by an effect that spins or sheds dust. Off, the reading the"
                         " first banks were approved on")
    ap.add_argument('--rim', choices=('all', 'black'), default='all',
                    help="the outline: the opposite of what it covers (all), or black on any"
                         " map (black: an effect of small stars)")
    ap.add_argument('--layers', type=Path, default=None, metavar='DIR',
                    help="the Effects Studio's layers: every emitter rendered alone at the"
                         " export's scale and thresholds (layers.npz, sheet.png); the bank"
                         " is unchanged")
    ap.add_argument('--shift', default='0,0', metavar='X,Y',
                    help="move the whole effect, TI pixels right and down: the engine draws it from a point "
                         "6 rows above the sprite's last one (Choco Attack burst on the victim's head)")
    ap.add_argument('--still', action='store_true',
                    help="the effect's own camera is not played: for a fall the original follows by "
                         "scrolling, where the calculator's map stays put (Choco Meteor)")
    ap.add_argument('--top', type=int, default=0, metavar='PX',
                    help="drop the pixels more than PX rows above the anchor: 100, a whole screen, "
                         "never shows and stops an object that falls from the sky filling the pool")
    ap.add_argument('--fall', type=int, default=0, metavar='N',
                    help="the first N images cross the screen in a straight line, from its top edge "
                         "(--cap + 14 rows up) to the anchor: a fall whose real path is off the screen")
    ap.add_argument('--sky', type=int, default=0, metavar='N',
                    help="with --fall: N empty images first, while the camera climbs, and the falling images "
                         "kept at the anchor: the engine slides them down and follows (fx_play.inc fx_sky_high). "
                         "Prints the tick of the landing, the manifest's `sky`")
    ap.add_argument('--map-centre', dest='centre', default=None)
    ap.add_argument('--out', type=Path, default=None)
    a = ap.parse_args()
    A.EXACT = a.exact

    disc, files = extract.disc_files(str(core_audit.DEFAULT_DISC))
    raw = disc.read(*files['EFFECT/E%03d.BIN' % a.id])
    effect_file = raw              # `raw` is reused below for a part's size
    sec = A.sections(raw)
    fr, seqs, cs = A.frames(sec[0]), A.script(sec[1]), A.cast(sec[3])
    centre = [int(v) for v in a.centre.split(',')] if a.centre else None
    # The victim's feet are the origin: the renderer is handed a screen point and
    # every box is placed from it.
    #
    # THE CANVAS IS NOT THE SCREEN. Rendering onto 160x100 with the feet in the
    # middle gives an effect fifty rows of headroom and CROPS everything above
    # them -- Split Punch's column and Lightning Stab's bolt both came out with
    # a flat top, and the "hauteur au-dessus des pieds" the camera is framed on
    # was the canvas edge rather than the effect. So the render is three times
    # as tall and the feet sit near its bottom; the box each frame is trimmed to
    # its own content anyway, so nothing of this reaches the calculator except a
    # taller effect and the camera scroll that goes with it.
    CANVAS_H = 3 * A.TI_H
    feet0 = (A.TI_W // 2, CANVAS_H - A.TI_H // 2)

    def build(scale):
        """Everything that depends on the render scale, so it can be done twice.

        A UNIFORM scale, not a vertical squash. Squashing only the height keeps
        the width, which is tempting when the original's column is 1.6 screens
        tall -- but a tall thin pillar squashed to 0.38 is a lump, and Lightning
        Stab's diagonal bolt becomes a smear. Tried and reverted.
        """
        feet = feet0
        ims, ink = drawn_ims(a, raw, fr, seqs, cs, (A.TI_W, CANVAS_H), feet, scale, sec, True,
                             effect_id=a.id, eye=not a.still, centre=centre, keep=A.parse_keep(a.keep))
        if not ims:
            return None
        first, last, _ = A.ti_window(ims, a.halo, a.step)
        shown = list(ims[::a.step][first:last + 1])
        if a.step == 1:        # the engine stops one tick before `ticks`: at one tick an image
            shown.append(np.zeros_like(shown[0]))             # the last would never show
        vals = []
        for im in shown[::max(1, len(shown) // 12)]:
            l = luminance(im); v = l[l > a.halo]
            if v.size:
                vals.append(np.percentile(v, 65))
        core = max(a.halo + 4, int(np.mean(vals) * a.factor)) if vals else a.halo + 6
        boxes, blobs, widest, tallest = [], [], 0, 0
        glide, under, alone = {}, {}, {}
        if a.glide:
            em, _t, pair = a.glide.split(':')
            own, _ = drawn_ims(a, raw, fr, seqs, cs, (A.TI_W, CANVAS_H), feet, scale, sec, True,
                               effect_id=a.id, eye=not a.still, centre=centre, keep=A.parse_keep(em))
            for n, im in enumerate(own[::a.step][first:last + 1]):
                lit = luminance(im) > a.halo
                rows = np.nonzero(lit.any(1))[0]
                if rows.size:
                    under[n], alone[n] = int(rows.max()) + 1, (int(rows.min() + rows.max()) // 2, dilate(lit))
            glide = {int(v): None for v in pair.split(',')}
        for n, im in enumerate(shown):
            l = tone(a, luminance(im).astype(float), core)
            hm = l > a.halo
            level = np.full(hm.shape, BLACK, np.uint8)
            level[hm] = LIGHT
            level[l > core] = WHITE
            rim = dilate(hm) & ~hm
            drawn = hm | rim
            body = rim if a.rim == 'black' else None   # black whatever it covers
            if ink:                            # a black body, light edges, a white outline
                body = l > core
                level[rim] = WHITE
                rim = np.zeros_like(hm)
            down = 0
            if n < a.fall and drawn.any():
                down = (0 if a.sky else (a.cap + 14) * (n + 1) // a.fall - a.cap - 14) \
                    - (int(np.nonzero(drawn.any(1))[0].max()) + 1 - feet[1])
            if n in glide:                     # what hangs over the object, set down where it lands
                mid, body_of = alone[n]
                drawn[mid:] &= body_of[mid:]
                down = under[max(under)] - under[n]
            if a.top:
                drawn[:max(0, feet[1] - a.top - down)] = False
            if not drawn.any():
                boxes.append((0, 0, 0, 0)); blobs.append(b''); continue
            ys, xs = np.nonzero(drawn)
            x0, x1 = int(xs.min()), int(xs.max()) + 1
            y0, y1 = int(ys.min()), int(ys.max()) + 1
            x0 &= ~7                           # aligne l'octet : le blit part sur un octet
            w, h = x1 - x0, y1 - y0
            widest, tallest = max(widest, w), max(tallest, h)
            boxes.append((x0 - feet[0], y0 - feet[1] + down, w, h))
            blobs.append(rows_of(level, drawn, rim, x0, y0, w, h, body))
            if a.pin:                          # its middle held still: the engine moves it
                cy, cx = (int(round(v.mean())) for v in np.nonzero(hm))
                boxes[-1] = (x0 - cx, y0 - cy - a.pin, w, h)
            if a.on_body:
                cols = np.nonzero(hm.any(0))[0]
                boxes[-1] = (x0 - int(cols[0] + cols[-1] + 1) // 2, *boxes[-1][1:])
        # A GROUND-ANCHORED effect ends at the tile surface. The decoder's origin
        # is the unit's own screen point, not the ground, so the lowest drawn row
        # sits BELOW it -- 19 px for Stasis Sword, 21 for Night Sword -- and the
        # pillar started in the river. The engine does this lowering itself from
        # the unit's record (battle_effect_resolve_target_render_coords); an
        # export has no unit, so it bakes the same shift in. The flag is read
        # from the file, not guessed.
        drop = 0
        if A.anchor_height(sec) == 'ground':
            # The MEDIAN of the per-frame bottoms, not the deepest one. A single
            # frame that reaches lower than the rest -- Stasis Sword's last puff
            # spreads 16 px below the pillar it leaves behind -- defined the
            # ground for the whole animation and lifted the ice clear of the
            # victim's tile, which is what "the effect is not on her feet"
            # looked like. The ground is where the effect RESTS, so it is read
            # from the frames that rest on it.
            bottoms = sorted(dy + h for _dx, dy, _w, h in boxes if h)
            drop = bottoms[len(bottoms) // 2] if bottoms else 0
            if drop:
                boxes = [(dx, dy - drop, w, h) for dx, dy, w, h in boxes]
        sx, sy = map(int, a.shift.split(','))
        boxes = [(dx + sx, dy + sy, w, h) if h else (dx, dy, w, h) for dx, dy, w, h in boxes]
        head = max([-dy for _dx, dy, _w, h in boxes if h] or [0])
        for n in glide:
            glide[n] = (boxes[n], blobs[n])
        return dict(glide=list(glide.values()), shown=shown, boxes=boxes, blobs=blobs, widest=widest,
                    tallest=tallest, head=head, drop=drop, core=core, first=first, last=last)

    # FIT THE EFFECT TO THE SCREEN, NOT TO THE CANVAS.
    #
    # The original zooms its camera right in: Split Punch's column is 185 px tall
    # above the victim's feet at 0.55, Stasis Sword's 162, where the calculator
    # has a hundred rows in all. The export used to hide that by rendering onto a
    # 160x100 canvas, which simply CUT everything above fifty rows -- a flat top
    # on the column and a bolt with no beginning.
    #
    # So it is scaled down until it fits instead, and the camera then puts the
    # victim near the bottom of the screen with the whole effect above her:
    # `cam_target` frames on `head + FXB_CAM_PAD`, so a head of `--fit` leaves
    # the feet at row `fit + 14` and the effect's top at row 14.
    build_out = None
    scale = a.scale if a.scale else A.TI_SCALE
    for _ in range(4):
        build_out = build(scale)
        if build_out is None:
            print('rien a exporter'); return 1
        if build_out['head'] <= a.fit:
            break
        scale *= a.fit / float(build_out['head'] + 1)
    shown = build_out['shown']; boxes = build_out['boxes']; blobs = build_out['blobs']
    widest, tallest = build_out['widest'], build_out['tallest']
    source_n = len(shown)          # the pace is kept whatever is dropped below
    origin = list(range(len(boxes)))  # each image's source index, for --sizes
    if a.frames:                   # the user's choice of images, the pace untouched
        pick = set()
        for part in a.frames.split(','):
            lo, _, hi = part.strip().partition('-')
            if lo:
                pick.update(range(int(lo), int(hi or lo) + 1))
        origin = [i for i in origin if i in pick] or origin[:1]
        boxes = [boxes[i] for i in origin]
        blobs = [blobs[i] for i in origin]
    # THE PACE, in ticks. The engine shows image `(wash_t - 1) * frames / ticks`
    # (fx_play.inc), so this one number is the whole duration: halve it and the
    # same animation plays twice as fast, with every image still shown. Floor at
    # one tick an image, below which images would be skipped outright.
    ticks = max(len(boxes), int(round(a.step * source_n / a.speed)))
    if a.speed != 1.0:
        print('  vitesse x%.2f : %d ticks au lieu de %d (%.2f s au lieu de %.2f)'
              % (a.speed, ticks, a.step * source_n, ticks / 30.0, a.step * source_n / 30.0))
    if build_out['drop']:
        print('  ancre au sol : %d images, bas median %d px -> recale de %d'
              % (len(boxes), build_out['drop'], -build_out['drop']))
    if scale != A.TI_SCALE:
        print('  echelle %.3f au lieu de %.2f (%d px au-dessus des pieds, budget %d)'
              % (scale, A.TI_SCALE, build_out['head'], a.fit))

    # The second u16 was a reserved zero; it now carries the pace, in ticks per
    # image, so the engine reads the cadence off the bank instead of assuming two.
    # THE SCRATCH POOL DECIDES HOW MANY IMAGES SURVIVE, and it takes as few as
    # it can.
    #
    # The bank is unpacked whole into blocks borrowed for the wash, so the pool's
    # total is a hard ceiling and each block's size is a hard ceiling on the part
    # that lives in it. Rather than halve the animation whenever that is exceeded
    # -- which is what one-in-two does, and it shows -- drop images evenly until
    # it fits and not one more: 24 of 32 reads as the same effect, 16 of 32 does
    # not.
    #
    # The pool is the SAME for every effect, so this scales: fifty banks, one
    # ceiling, no per-effect decision. The engine spreads whatever survives over
    # the wash's own length, so an effect always lasts exactly as long.
    shown_n = len(boxes)           # before the pool's cut
    pool = [int(v) for v in a.pool.split(',') if v] or ([a.ram] if a.ram else [])
    parts = [list(range(len(boxes)))]
    ball, moved = [], BALL_IMAGES
    if a.glide:
        moved = int(a.glide.split(':')[1]) // a.step
        ball = build_out['glide']
        if pool:
            pool[0] -= 8 * moved + sum(len(b) for _box, b in ball)
    if a.ball:
        e, em, sc = a.ball.split(':')
        with tempfile.TemporaryDirectory() as t:
            f = Path(t) / 'ball.bin'
            subprocess.run([sys.executable, __file__, e, '--keep', em, '--scale', sc, '--pin', '12', '--out', str(f)]
                           + BALL_ARGS, stdout=subprocess.DEVNULL, check=True)
            raw = f.read_bytes()
        n = struct.unpack_from('>H', raw, 4)[0]
        rows = [struct.unpack_from('>hhBBH', raw, 8 + 8 * k) for k in range(n)] + [(0, 0, 0, 0, len(raw) - 8 - 8 * n)]
        ball = [(rows[k][:4], raw[8 + 8 * n + rows[k][4]:8 + 8 * n + rows[k + 1][4]]) for k in (n // 2, n // 2 + 1)]
        if pool:
            pool[0] -= 8 * BALL_IMAGES + sum(len(b) for _box, b in ball)
    if pool:
        def part_size(sel):
            return 8 + 8 * len(sel) + sum(len(blobs[i]) for i in sel)

        def split(keep):
            """Greedy fill, smallest block first: the early images go in the
            blocks that are released first (`comp_block` is taken back by the
            combat core at the impact), the tail stays in the biggest."""
            out, k = [], 0
            for size in pool:
                cur = []
                while k < len(keep) and part_size(cur + [keep[k]]) <= size:
                    cur.append(keep[k]); k += 1
                out.append(cur)
            return (out, k == len(keep))

        keep = list(range(len(boxes)))
        cut, ok = split(keep)
        while not ok and len(keep) > 1:
            n = len(keep) - 1
            keep = sorted(set(round(i * (len(boxes) - 1) / (n - 1)) if n > 1 else 0
                              for i in range(n)))
            cut, ok = split(keep)
        if not ok:
            print('  POOL %s : meme une image ne tient pas' % pool); return 2
        print('  pool %s : %d images sur %d (%.0f%%), parts %s'
              % ('+'.join(str(v) for v in pool), len(keep), len(boxes),
                 100.0 * len(keep) / len(boxes),
                 '+'.join('%d img/%d o' % (len(c), part_size(c)) for c in cut if c)))
        parts = [c for c in cut if c]
        boxes = [boxes[i] for i in keep]
        blobs = [blobs[i] for i in keep]
        origin = [origin[i] for i in keep]
        # re-index the parts against the kept list
        pos = {v: i for i, v in enumerate(keep)}
        parts = [[pos[v] for v in c] for c in parts]

    land = 0
    if a.sky:
        # after the pool's cut, which would drop empty images as readily as drawn ones
        n = len(boxes)
        ticks = int(round(ticks * (n + a.sky) / n))
        land = -(-(a.sky + sum(i < a.fall for i in origin)) * ticks // (n + a.sky)) + 1
        boxes = [(0, 0, 0, 0)] * a.sky + boxes
        blobs = [b''] * a.sky + blobs
        origin = [origin[0]] * a.sky + origin
        parts = [list(range(a.sky)) + [i + a.sky for i in parts[0]]] + [[i + a.sky for i in p] for p in parts[1:]]
        print('  ciel : %d images vides, le choc au tick %d' % (a.sky, land))

    if ball:
        n = len(boxes)
        if a.glide:                            # every image lasts as long, before the landing and after
            fall, rest = moved * a.step, a.step * shown_n
            ticks, moved = fall + rest, int(round(fall * n / rest))
        else:
            ticks = int(round(ticks * (n + moved) / n))
        seq = [ball[k // 2 % 2] for k in range(moved)]
        boxes = [b for b, _ in seq] + boxes
        blobs = [b for _, b in seq] + blobs
        origin = [origin[0]] * moved + origin
        source_n += moved
        if a.glide:
            land = FX_SLOW + fall
            print('  ciel : descente lente, le choc au tick %d' % land)
        parts = [list(range(moved)) + [i + moved for i in parts[0]]] \
            + [[i + moved for i in p] for p in parts[1:]]

    def one_image(sel):
        """A complete FFX4 image for the frames `sel`: its own header, table and
        pixels, so each part of a split bank stands on its own and the blit needs
        nothing but the block it was unpacked into."""
        tb, bd, at = bytearray(), bytearray(), {}
        for i in sel:
            dx, dy, w, h = boxes[i]
            if ball and blobs[i] in at:                 # the ball's two pictures, stored once
                tb += struct.pack('>hhBBH', dx, dy, w, h, at[blobs[i]])
                continue
            at[blobs[i]] = len(bd)
            if len(bd) > 0xffff:
                # The offset is a u16 and this part has outgrown it. That is not a
                # format limit to raise: a bank is for a picture that stays SMALL,
                # and a shape that covers the screen wants a primitive, not stored
                # pictures. `ti_fill_rule` says which is which.
                raise SystemExit('  TROP GROS : %d octets pour une seule partie ; '
                                 'cet effet veut un primitif, pas une banque' % len(bd))
            tb += struct.pack('>hhBBH', dx, dy, w, h, len(bd))
            bd += blobs[i]
        return struct.pack('>4sHH', b'FFX4', len(sel), ticks) + bytes(tb) + bytes(bd)

    # ONE PART IS STILL PACKED  (2026-12-02)
    #
    # This read `len(parts) > 1`, so an effect small enough to unpack into a
    # single block shipped as a RAW FFX4 and paid full price in the archive:
    # Crush Punch 11,619 bytes where ZX0 takes it to about 4,200, Haste 9,059,
    # Lightning Stab 7,716, Dark Sword 6,607. Four effects, 22 KB wasted, and
    # the engine has always been able to read a one-part FFZ5 -- the borrow loop
    # runs `for i < fxb_parts` and does not care that the count is one.
    #
    # It matters because the target is 50 to 70 effects in 350 KB: at the raw
    # size that is 411 KB and does not fit; packed it is ~260 KB and does.
    if pool and len(parts) >= 1:
        # FFZ5: one ZX0 stream per pool block, each unpacking to a self-contained
        # FFX4 image. The engine reads `first` to know which part a frame is in and
        # `raw` to refuse a block that is too small rather than write past it.
        #
        #   FFZ5 | parts u8 | 0 u8 | frames u16 | ticks u16
        #        | per part: first u16, raw u16, packed u16
        #        | streams
        streams, meta = [], []
        for sel in parts:
            img = one_image(sel)
            with tempfile.TemporaryDirectory() as t:
                src = Path(t) / 'p.bin'; src.write_bytes(img)
                dst = Path(t) / 'p.zx0'
                subprocess.run([str(ROOT / 'tools/bin/zx0'), '-f', str(src), str(dst)],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
                z = dst.read_bytes()
            meta.append((sel[0], len(img), len(z))); streams.append(z)
        data = struct.pack('>4sBBHH', b'FFZ5', len(parts), 0, len(boxes), ticks)
        for first, raw, pk in meta:
            data += struct.pack('>HHH', first, raw, pk)
        data += b''.join(streams)
        print('  FFZ5 : %d octets dans l\'archive  (%s)'
              % (len(data), ' + '.join('%d->%d' % (pk, raw) for _f, raw, pk in meta)))
    else:
        data = one_image(list(range(len(boxes))))

    print('E%03d  %d images sur %d (%.0f%%), %d ticks au total  boite max %dx%d'
          % (a.id, len(boxes), source_n, 100.0 * len(boxes) / source_n,
             ticks, widest, tallest))
    print('  premiere image au tick %d de l\'effet' % max(0, build_out['first'] * a.step - a.sky * ticks // len(boxes) - a.step * moved * bool(ball)))
    # What the camera has to keep free above the victim's feet: fx_bank.h's
    # `fxb_head`. Printed because the camera must know it before the bank is
    # opened, so the number lives in a table and a table drifts unless it is said.
    real_head = max((-dy for _dx, dy, _w, h in boxes if h), default=0)
    # THE CAMERA'S share is capped. `cam_target` frames on `head +
    # FXB_CAM_PAD`, so a head past `--cap` would put the victim off the bottom
    # of the screen. An effect taller than that keeps its SIZE and runs off the
    # top instead -- a column survives that, and a shrink to fit destroys the
    # one thing that reads: Split Punch's sword became a blob at 0.237.
    print('  hauteur au-dessus des pieds : %d px%s'
          % (real_head, '' if real_head <= a.cap
             else '   -> camera %d, le haut sort de l\'ecran' % a.cap))
    if not (pool and len(parts) > 1):
        with tempfile.TemporaryDirectory() as t:
            src = Path(t) / 'e.bin'; src.write_bytes(data)
            dst = Path(t) / 'e.zx0'
            subprocess.run([str(ROOT / 'tools/bin/zx0'), '-f', str(src), str(dst)],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
            packed = dst.read_bytes()
        # Read in place out of the archive, so this is what it would cost packed --
        # printed, not taken, because unpacking needs RAM a wash has to borrow.
        print('  brut %d octets, ZX0 %d (%.0f%%)'
              % (len(data), len(packed), 100.0 * len(packed) / max(1, len(data))))

    if a.layers:
        write_layers(a, effect_file, fr, seqs, cs, sec, centre, scale, build_out, feet0, CANVAS_H)
    if a.sizes:
        import json
        a.sizes.write_text(json.dumps(dict(
            source=source_n, land=land, ticks=ticks, archive=len(data), packed=bool(pool and len(parts) >= 1),
            images=[dict(src=k, raw=8 + len(b)) for k, b in zip(origin, blobs)],
            parts=[len(c) for c in parts] if pool else [len(boxes)])))
    if a.out:
        # The bank ships UNPACKED and is blitted out of the archive: 16 KB of RAM
        # to unpack into do not exist (426 bytes free on a live battle, measured
        # in TiEmu). The ZX0 figure is printed to say what the choice costs.
        a.out.parent.mkdir(parents=True, exist_ok=True)
        a.out.write_bytes(data)
        sys.path.insert(0, str(Path(__file__).resolve().parent))
        import chapter_packages
        var = chapter_packages.Variable(a.out.stem, 0x1c, 3, data + b'\0dat\0\xf8')
        a.out.with_suffix('.89y').write_bytes(
            chapter_packages.group_bytes([var], single=True))
        print('  -> %s et %s' % (a.out, a.out.with_suffix('.89y')))
    return 0


if __name__ == '__main__':
    sys.exit(main())
