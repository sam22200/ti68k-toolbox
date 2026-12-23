#!/usr/bin/env python3
"""The units' sprites from the local Final Fantasy Tactics disc -> units.h, fftu.bin (never committed).

usage: units.py DISC.cue units.h [preview.png]   (also writes fftu.bin next to units.h)
The crystal and the chest the KO units become: BATTLE/OTHER.SPR (obj_sprite).
FFT's battle sprites (format: FFTPatcher's ShishiSpriteEditor and TacticsTemplateG, checked on
this disc, RE_NOTES.md):
- BATTLE/<name>.SPR: 16 palettes of 16 BGR555 colours (colour 0 transparent), then the sheet,
  256 pixels wide, 4 bits (low nibble = left pixel); the rows used here are raw.
- BATTLE/TYPE1.SHP: frames made of up to 8 tiles of the sheet. u32 pointers at 8 + 4 i
  (relative to 0x40A); a frame is byte0 (bits 0-2: tiles - 1), byte1, then per tile s8 x, s8 y
  (from the unit's anchor, near the feet), u16: sheet x / 8 (bits 0-4), y / 8 (5-9), size
  index (10-13), flip x (14), flip y (15). Drawn last to first.
- BATTLE/TYPE1.SEQ: the battle idle is frames 11 10 9 10 11 12 13 12 facing the camera and
  16 15 14 15 16 17 18 17 facing away (6 8 10 8 ticks at 60 Hz), the walk the same frames at
  2 4 6 4 ticks. FFT draws two directions (front: down-left, back: up-left) and mirrors them
  for the other two.
Each of frames 9..18 is composed, scaled by SCALE (0.6: the unit's height against the map's
tiles and doors in FFT, README.md; each TI pixel takes the source pixels whose centre falls in
it, opaque when half of them are, its grey the vote of their greys, FFT's own black line
excluded), cut to 16 columns (a hand or a
ponytail tip in 4 frames of 40), then given a black line on its silhouette's edge and a white
outline (visibility rule). Greys by each palette colour's luminance (0-31): <= 7 black, <= 16
dark, <= 22 light, else white; colour 1 (FFT's line) black. The face is made one grey lighter and the
eyes are placed on their own (below: scaling merged them into a bar or lost one).
"""
import os, struct, sys
import numpy as np
from scipy import ndimage
sys.path.insert(0, os.path.dirname(__file__))
import extract                  # noqa: E402  (disc access)

# the Gariland battle's sheets (tools/battle.py names them): sheet, frame file
CHARS = [('RAMZA', 'RAMUZA', 'TYPE1'), ('DELITA', 'DILY', 'TYPE1'), ('SQUIRE_M', 'MINA_M', 'TYPE1'),
         ('SQUIRE_F', 'MINA_W', 'TYPE1'), ('CHEMIST_M', 'ITEM_M', 'TYPE2'), ('CHEMIST_F', 'ITEM_W', 'TYPE2')]
# TYPE1 and TYPE2 alike: the idle 9-13 front, 14-18 back; then each pose front, back (TYPE1.SEQ:
# hit 19 / 20 (animations 66-69), the swing's wind-up 27 / 29 and its blow 31 / 33 (52-57),
# kneeling 21 / 22 (HP low), lying KO 23 / 24 (the end of 102-105), the throw 28 / 30 after the
# same wind-up (58-59: Throw Stone, seen on the original run headless))
FRAMES = list(range(9, 19)) + [19, 20, 27, 29, 31, 33, 21, 22, 23, 24, 28, 30]
# The armed poses (fftw.bin, the opening's actors): per body family, front then back, the
# level strike's first frame (the wind-up the TI shows) and the body frame on screen when
# each of the three blade frames starts, body SEQ 130/131 and weapon SEQ 2/3 both run from
# tick 0. TYPE1 bodies: TYPE1.SEQ with WEP1 (checked on the original: weapons.py --check);
# TYPE2 bodies: TYPE3.SEQ with WEP2, whose second blade frame is held, so the last two
# match (both families watched on the original's Gariland swings: RE_NOTES.md, Blows).
# Every frame here is drawn from the attack half (page()).
ARMED = {'TYPE1': (86, 87, 89, 90, 135, 136, 138, 139),
         'TYPE2': (76, 79, 84, 84, 140, 144, 147, 147)}
# The held still pose, beside each facing's armed ones (fftw.bin, the opening's actors): DEFEND
# 25 / 26 (animation 0x17: Defending), front then back, held (wait 0) in TYPE1, TYPE2 and
# TYPE3.SEQ alike (battle_unit_set_animation_based_on_status.c; fft.c unit_frame, status_unit.h
# unit_still). Stop and Petrify hold the idle frame, standing straight: the source's STAND
# (8 / 7) is not ripped (the user, 2026-12-20: "pas des poses en plus ... celle toute droite et
# figée").
STILL = (25, 26)
FACING_N = 4 + len(STILL) // 2   # per facing in a body's block: 4 armed, then DEFEND
BODY_N = 4 * FACING_N            # front, back, then both mirrored


def body_block(armed, still, mirror):
    """A body's block in fftw / ACTOR_ARMED order from its 8 armed frames (front 4, back 4)
    and its still ones (units.STILL order, front then back): per facing the armed, then DEFEND;
    then all mirrored by `mirror`."""
    half = list(armed[:4]) + list(still[0::2]) + list(armed[4:]) + list(still[1::2])
    return half + [mirror(f) for f in half]


# native30, the shipped pose profile: FRAMES plus the body family's armed and still poses
# (actor_storage_study.py, CAMPAIGN_PACK_REPORT.md); NATIVE30 is the TYPE1 one
def native30(typ='TYPE1'):
    return list(dict.fromkeys(FRAMES + list(ARMED[typ]) + list(STILL)))


NATIVE30 = native30()
LIFT = {23: 4, 24: 4}            # lying: drawn 4 rows higher to fit (still on its tile)
SIZES = [(8, 8), (16, 8), (16, 16), (16, 24), (24, 8), (24, 16), (24, 24), (32, 8), (32, 16),
         (32, 24), (32, 32), (32, 40), (40, 16), (40, 32), (48, 48), (56, 56)]
SCALE = 0.6
W, H, FOOT = 16, 26, 21         # the TI sprite: 16 x 26, anchor at column 8, row FOOT
SKIN = (13, 14, 15)             # the face's palette colours (the same ramp in all six sheets)
SKIN_STEP, EYE_H = 1, 2         # the face one grey lighter, the eyes two rows tall


def attack_pixels(spr):
    """The SPR's attack half: a nibble-RLE image at +0x9200 expanded to 0x6400 bytes of 4bpp
    (200 rows; battle_gfx_decompress_attack_spritesheet.c). Bounded offline reader, checked
    against the retail MIPS (monster_body_assets compares it with the oracle's)."""
    packed = spr[0x9200:]
    position = 0

    def nibble():
        nonlocal position
        if position >= len(packed)*2:
            raise ValueError('truncated SPR attack image')
        value = (packed[position//2] >> (4*(1-(position & 1)))) & 15
        position += 1
        return value

    pixels = []
    while len(pixels) < 0x6400*2:
        value = nibble()
        if value:
            pixels.append(value)
        else:
            count = nibble()
            if count == 0:
                count = nibble()
            elif count in (7, 8):
                marker = count
                count = nibble() | (nibble() << 4)
                if marker == 8:
                    count |= nibble() << 8
            if len(pixels)+count > 0x6400*2:
                raise ValueError('SPR transparent run exceeds attack image')
            pixels.extend([0]*count)
    return bytes((pixels[i] << 4) | pixels[i+1] for i in range(0, len(pixels), 2))


def attack_page(spr):
    """The SPR as the original uploads it for attack frames, in the layout sprite() reads
    (palettes, then 256 rows): the 200 attack rows, then the 32-row strip at +0x8200."""
    return spr[:512] + attack_pixels(spr) + spr[0x8200:0x9200] + bytes(24 * 128)


def page(spr, shp, frame):
    """The SPR a SHP frame is drawn from: frames from the SHP header's attack start (u16 at 4:
    TYPE1 84, TYPE2 76; battle_gfx_unpack_unit_shp_data.c) use the attack half. `shp` is the
    SHP file's bytes. A frame from its SP2 start (u16 at 6, 255 = none) needs an SP2 file."""
    attack, sp2 = struct.unpack_from('<HH', shp, 4)
    if frame >= sp2:
        raise ValueError('frame %d is drawn from an SP2 file' % frame)
    return attack_page(spr) if frame >= attack else spr


def shp_frames(d, low=False):
    """A SHP file's frames. low: its second table, the bodies cut at the legs, which the game
    draws for a rider and in deep water (fft_decomp battle_gfx_unpack_unit_shp_data.c: at the
    file's first word; battle_gfx_select_unit_shp_frame.c)."""
    out, i = [], 0
    at = struct.unpack_from('<I', d)[0] if low else 8
    while True:
        p = struct.unpack_from('<I', d, at + 4 * i)[0]
        if i and not p or i == 0xd0:
            return out
        o = at + 0x402 + p
        tiles = []
        for j in range((d[o] & 7) + 1):
            sx, sy, fl = struct.unpack_from('<bbH', d, o + 2 + 4 * j)
            w, h = SIZES[fl >> 10 & 15]
            tiles.append((sx, sy, (fl & 31) * 8, (fl >> 5 & 31) * 8, w, h, fl >> 14 & 1, fl >> 15 & 1))
        out.append(tiles)
        i += 1


def sheet_table(disc, files, ids):
    """{sheet: (name, BATTLE/X.SPR, shape)} of the event sheets ids (the actor table's `sheet`,
    ENTD's sprite set): BATTLE.BIN's file table (LBA, size at 0x80094cd4) and shape bytes
    (0x80094748), the names of EVENT/SMALL.OUT (meaningful below 96; jobs above)."""
    import management_research
    bat, small = disc.read(*files['BATTLE.BIN']), disc.read(*files['EVENT/SMALL.OUT'])
    at = 0xec + struct.unpack_from('<I', small, 0x70)[0]
    names = ['\n'.join(management_research.decode(x)[0]) for x in
             small[at:].replace(b'\xff', b'\xfe').split(b'\xfe')[:256]]
    by_lba = {v[0]: k for k, v in files.items()}
    out = {}
    for i in ids:
        lba = struct.unpack_from('<I', bat, 0x80094cd4 - 0x80067000 + 8 * i)[0]
        shp = bat[0x80094748 - 0x80067000 + 4 * i]
        out[i] = (names[i], by_lba.get(lba), ('TYPE1', 'TYPE2')[shp] if shp < 2 else None)
    return out


# A look: the converter's knobs (the Sprite Studio tunes them per character). LOOK is the
# shipped one; sprite(..., look=None) is exactly the converter this file always had.
LOOK = dict(scale=SCALE, light=0, contrast=0, fill=.5, vote='majority', line=True,
            ffline=True, skin=SKIN_STEP, eyes=True,
            # the Sprite Studio's later knobs, neutral here: the shipped frames do not move
            # until a look the user approves uses them (user 2026-12-21, S6-S9)
            hair=0, clothes=0, materials=0, eye_h=EYE_H, eye_gap=2, eye_dy=0, glint=False,
            eye_guard=True)                 # on for every body (user 2026-12-23)


def ramps(pal):
    """S6: each palette index's material, a ramp of rising luminance (FFT's unit palettes:
    3-6 cloth, 7-9 leather, 10-12 hair...; a darker colour starts the next one); the skin
    (13-15) is its own, the line (1) and the glint (2) none (-1)."""
    lum = (pal & 31) * .299 + (pal >> 5 & 31) * .587 + (pal >> 10 & 31) * .114
    out, g = [-1, -1, -1], 0
    for i in range(3, 16):
        if i > 3 and (lum[i] < lum[i - 1] or i == SKIN[0]):
            g += 1
        out.append(g)
    return np.array(out)


# The looks the user approved in the Sprite Studio (studio/SPRITE_STUDIO.md rule 7): a
# record manifest/sprites/<person>.json whose look is 'approved' names the person's sheets;
# every generator converting one of them passes approved_look(file, frame). A pose's approved
# shift (S7: dx, dy TI pixels, the pose moved inside the 16 x 26 cell) comes with it as the
# look's 'shift'. No such record: None, the shipped converter. FFT_SPRITE_RECORDS: another
# folder (tests).
_approved = {}


def approved_look(file, pose=None):
    """The approved look of the person a sheet (BATTLE/<file>.SPR) belongs to, with the
    approved shift of `pose` (a SHP frame or the Studio's pose id), or None."""
    import json
    from pathlib import Path
    import decision_rule
    folder = Path(os.environ.get('FFT_SPRITE_RECORDS') or Path(__file__).resolve().parents[1] / 'manifest/sprites')
    if folder not in _approved:
        looks, shifts = {}, {}
        for f in sorted(folder.glob('*.json')) if folder.is_dir() else []:
            rec = json.loads(f.read_text())
            look = rec.get('look') or {}
            sh = {p: tuple(decision_rule.value(s['shift'])) for p, s in rec.get('poses', {}).items()
                  if decision_rule.in_force(s.get('shift'))[0]}
            for name in rec.get('sheets') or []:
                if decision_rule.in_force(look)[0]:
                    looks[name] = dict(decision_rule.value(look) or {})
                if sh:
                    shifts[name] = sh
        _approved[folder] = looks, shifts
    looks, shifts = _approved[folder]
    sh = shifts.get(file, {}).get(str(pose)) if pose is not None else None
    if sh:
        return dict(looks.get(file) or {}, shift=sh)
    return looks.get(file)


def thresholds(look):
    """The three luminance cuts (black, dark, light) of a look: 7 16 22 shifted by `light`
    (+ = lighter) and pulled towards their middle by `contrast` (+ = more black and white)."""
    c, k = 14.5, 1 - .15 * look['contrast']
    return [c + (t - c) * k - look['light'] for t in (7, 16, 22)]


SHIN = 8                         # source rows over the feet's anchor that take up the walk's raise


def walk_bob(tiles):
    """Source rows from this frame's body to the walk's middle height, -1 to 1 (its 32 x 40
    tile's own height); 0 for a frame that is not of the walk or idle."""
    return next((-34 - t[1] for t in tiles if t[0] == -17 and t[4:6] == (32, 40) and -35 <= t[1] <= -33), 0)


def sprite(spr, tiles, lift=0, look=None):
    """One frame at the TI's size: greys 0-3, -1 transparent, H x W."""
    lk = dict(LOOK, scale=SCALE, skin=SKIN_STEP)   # a caller may set units.SCALE (the opening's chocobo)
    lk.update(look or {})
    scale = lk['scale']
    pal = np.frombuffer(spr[:32], '<u2').astype(int)
    lum = (pal & 31) * .299 + (pal >> 5 & 31) * .587 + (pal >> 10 & 31) * .114
    t0, t1, t2 = thresholds(lk)
    grey = np.where(lum <= t0, 3, np.where(lum <= t1, 2, np.where(lum <= t2, 1, 0)))
    if lk['ffline']:
        grey[1] = 3
    px = np.frombuffer(spr[512:512 + 128 * 256], np.uint8).reshape(256, 128)
    sheet = np.empty((256, 256), np.uint8)
    sheet[:, 0::2] = px & 15; sheet[:, 1::2] = px >> 4
    cv = np.zeros((128, 128), np.uint8); ox, oy = 64, 96          # the anchor
    for sx, sy, x, y, w, h, fx, fy in reversed(tiles):
        t = sheet[y:y + h, x:x + w]
        t = t[:, ::-1] if fx else t
        t = t[::-1] if fy else t
        r = cv[oy + sy:oy + sy + h, ox + sx:ox + sx + w]
        r[t > 0] = t[t > 0]
    o = cv > 0
    p = np.pad(o, 1)
    inner = o & p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:]
    top = np.nonzero(o.sum(1) > 2)[0][0]                            # the hair (a 1-2 px tuft aside)
    face = np.zeros_like(o); face[top + 5:top + 14] = True         # from the eyebrows to the chin
    if lk['glint'] and not lift:
        # S9: the white glint FFT puts beside an eye for CRTs (colour 2 in the face) made
        # skin, so the eye stays two pixels wide on the TI
        cv = np.where((cv == 2) & face, SKIN[1], cv)
    skin = np.isin(cv, SKIN) & face
    # the eyes: FFT's line colour inside the skin, rows 7-10 under the hair's top, one or two
    # 8-connected groups of 2-4 pixels (the far one partly hidden: the face is seen 3/4)
    sk = np.pad(skin | (cv == 2), 1)                                # skin or the eyes' glint
    near = sk[:-2, 1:-1] | sk[2:, 1:-1] | sk[1:-1, :-2] | sk[1:-1, 2:]
    eye = (cv == 1) & inner & near
    eye[:top + 7] = False; eye[top + 11:] = False
    lab, k = ndimage.label(eye, np.ones((3, 3)))
    groups = sorted(range(1, k + 1), key=lambda i: -(lab == i).sum())
    cols = {}
    if lk['eye_guard'] and k > 1:
        # the pair spaced like eyes, two columns apart, in the lightest skin, not the two
        # largest: a lock of hair beside the face is larger (the knight's, user 2026-12-23), and
        # may touch an eye, whose column is then the group's fullest, the nearest to the other's
        light = np.isin(cv, SKIN[1:]) & face
        def col(i, x):
            c = np.bincount(np.nonzero(lab == i)[1])
            return min(np.nonzero(c == c.max())[0], key=lambda v: abs(v - x))
        def pair(i, j):
            a = col(i, np.nonzero(lab == j)[1].mean())
            return int(a), int(col(j, a))
        def far(p):
            (a, b), up = pair(*p), [np.nonzero(lab == i)[0].min() for i in p]
            around = ndimage.binary_dilation(np.isin(lab, p), np.ones((3, 3))) & light
            return abs(abs(a - b) - 2) + 4 * (abs(int(up[0]) - int(up[1])) > 2), -int(around.sum())
        best = min(((i, j) for n, i in enumerate(groups) for j in groups[n + 1:]), key=far)
        groups, cols = list(best), dict(zip(best, pair(*best)))
    groups = groups[:2]
    # every source pixel into its TI cell
    ys, xs = np.mgrid[:128, :128]
    dx, dy = lk.get('shift') or (0, 0)                              # S7: the pose moved in its cell
    tx = np.floor((xs + .5 - ox) * scale).astype(int) + W // 2 + dx

    def cells(bob):
        """The drawing cut into TI cells, the body `bob` source rows lower: mask, greys, skin and
        opaque counts. (Rows from the anchor first: the console's C twin rounds alike.)"""
        ty = np.floor((ys - oy + bob * np.clip((oy - ys) / SHIN, 0, 1) + .5) * scale).astype(int) + FOOT - lift + dy
        ok = (ty >= 1) & (ty < H) & (tx >= 1) & (tx < W - 1)        # room for the outline (a raised
                                                                    # hand's top row cut in 7 swing frames)
        assert not (o & (ty >= H - 1)).any(), 'a frame does not fit 26 rows'
        cell = ty * W + tx
        def acc(m):
            return np.bincount(cell[ok & m], minlength=H * W).reshape(H, W)
        n, opq, skins = acc(np.ones_like(o)), acc(o), acc(skin)
        votes = o & (cv != 1) if lk['ffline'] else o
        hist = np.stack([acc(votes & (grey[cv] == g)) for g in range(4)], 2)
        m = (opq >= n * lk['fill']) & (n > 0) if lk['fill'] != .5 else (opq * 2 >= n) & (n > 0)
        if lk['vote'] == 'dark':                                    # a dark detail wins its cell
            hist = hist * np.array([1, 1, 2, 3])
        if lk['vote'] == 'mean':
            g = np.where(hist.sum(2) > 0, np.rint((hist * np.arange(4)).sum(2) / hist.sum(2).clip(1)), 3).astype(int)
        else:
            g = np.where(hist.sum(2) > 0, hist.argmax(2), 3)
        isskin = skins * 2 >= hist.sum(2).clip(1)
        g = np.where(isskin, np.maximum(g - lk['skin'], 0), g)      # lighter skin
        if lk['materials']:
            # S6: where two materials meet (two palette ramps side by side), the cell darkened
            mat = ramps(pal)[cv]
            mp = np.pad(mat, 1, constant_values=-1)
            bd = o & (mat >= 0)
            bd &= ((mp[:-2, 1:-1] >= 0) & (mp[:-2, 1:-1] != mat)) | ((mp[2:, 1:-1] >= 0) & (mp[2:, 1:-1] != mat)) | \
                  ((mp[1:-1, :-2] >= 0) & (mp[1:-1, :-2] != mat)) | ((mp[1:-1, 2:] >= 0) & (mp[1:-1, 2:] != mat))
            g = np.where((acc(bd) * 3 >= n.clip(1)) & ~isskin, np.minimum(g + lk['materials'], 3), g)
        if (lk['hair'] or lk['clothes']) and not lift:
            # S7: the head (hair, the face's rows) lighter, the body under the chin darker
            chin = int(np.floor((top - oy + 14 + bob + .5) * scale)) + FOOT + dy
            rows = np.arange(H)[:, None]
            g = np.where((rows < chin) & ~isskin, np.maximum(g - lk['hair'], 0), g)
            g = np.where(rows >= chin, np.minimum(g + lk['clothes'], 3), g)
        return m, g, skins, opq

    # the walk (and idle) raises the whole body 0, 1 or 2 source pixels, and 0.6 cut it into TI rows
    # another way at each height: the face flickered (Delita, user 2026-12-23). One cut for all, the
    # middle height's, which keeps the most shades in the hair (Agrias; 95 bodies measured), and a
    # whole row lower on the low frames so that the head still bounces. The legs take up the
    # difference: at the neck it ate the chin, the collar and the shoulder
    bob = walk_bob(tiles) if lk['eye_guard'] and not lift else 0
    if bob < 0:
        bob += 1 / scale
    m, g, skins, opq = cells(bob)
    if bob:
        # the hair keeps the shades of the frame's own cut, slid where it looks most like the
        # steady one: the face alone is still (user, same day)
        m2, g2 = cells(0)[:2]
        t = np.nonzero(m.any(1))[0][0]
        head = slice(max(t - 1, 0), t + 9)
        a, b = np.where(m, g, -1), np.where(m2, g2, -1)
        k = min((0, 1, -1, 2, -2), key=lambda k: (np.roll(b, k, 0)[head] != a[head]).sum())
        m2, g2 = np.roll(m2, k, 0), np.roll(g2, k, 0)
        still, last = skins * 2 >= opq.clip(1), 0
        for i in groups:
            yy, xx = np.nonzero(lab == i)
            y = int(np.rint(((yy - oy).mean() + bob + .5) * scale)) + FOOT + dy
            x = int(np.floor((cols.get(i, xx.mean()) + .5 - ox) * scale)) + W // 2 + dx
            still[max(y - 2, 0):y + 3, max(x - 1, 0):x + 2] = True
            last = max(last, y + 1)
        g = np.where((np.arange(H)[:, None] <= last) & ~still & m & m2, g2, g)
    out = np.full((H, W), -1)
    out[m] = g[m]
    p = np.pad(m, 1)
    edge = m & ~(p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:])
    if lk['line']:
        out[edge] = 3                                               # black line
    # each eye placed on its own: its group's centre column, its top row; the second one at
    # least two columns from the first (a skin pixel between: halving merged them in a bar).
    # Not on a lying pose (lift): the search assumes an upright face and found stray dark
    # pixels there, drawn 4 rows low in the body (17 KO frames, 2026-12-20)
    pos = []
    for i in groups if lk['eyes'] and not lift else ():
        yy, xx = np.nonzero(lab == i)
        pos.append([int(np.floor((yy.min() + .5 - oy) * scale)) + FOOT + dy + lk['eye_dy'],
                    int(np.floor((cols.get(i, xx.mean()) + .5 - ox) * scale)) + W // 2 + dx])
    pos.sort(key=lambda e: e[1])
    if len(pos) == 2 and pos[1][1] - pos[0][1] < lk['eye_gap']:     # S8: the gap and height
        pos[1][1] = pos[0][1] + lk['eye_gap']
    if lk['eye_guard'] and pos:
        # the eyes guarded (user 2026-12-23, after Delita's walk): both on one row, centred on the
        # drawing's own (rounded apart, one eye jumped a row against the other from step to step)...
        mid = np.mean([(lambda r: r.min() + min(np.ptp(r) + 1, 2) / 2)(np.nonzero(lab == i)[0]) for i in groups])
        y = int(np.rint((mid - oy + bob) * scale - lk['eye_h'] / 2)) + FOOT + dy + lk['eye_dy']
        pos = [[y, x] for _, x in pos]
    drawn = []
    for y, x in pos:
        for r in range(lk['eye_h']):
            if 0 <= y + r < H and 0 <= x < W and m[y + r, x] and not edge[y + r, x]:
                out[y + r, x] = 3
                drawn.append((y + r, x))
    if lk['eye_guard'] and drawn:
        # ...and no black stuck to them (a 2 x 2 block, an L, a longer eye): beside, black turns
        # dark grey; right over and under, one grey lighter. No more: a white cut wiped the
        # face's own shades (user 2026-12-23)
        for y, x in drawn:
            for a, b in (y, x - 1), (y, x + 1), (y - 1, x), (y + 1, x):
                if a < H and m[a, b] and (a, b) not in drawn and out[a, b] >= (3 if a == y else 2) and (a == y or not edge[a, b]):
                    out[a, b] -= 1
        if len(pos) == 2 and pos[1][1] - pos[0][1] == 2:            # between them, light grey at most
            for y in {y for y, _ in drawn}:                         # (Ramza, user 2026-12-23)
                out[y, pos[0][1] + 1] = min(out[y, pos[0][1] + 1], 1)
    ring = (p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:]) & ~m
    out[ring] = 0                                                   # white outline
    return out


# the battle's objects (BATTLE/OTHER.SPR, palette 0), boxes of the sheet (x, y, w, h): a crystal (one
# of its eight turning images; no OTHER.SHP frame composes it) and a closed chest.
# These y values are measured on the sheet unpacked from 0x200, as obj_sprite and
# chest_sprite below do. OTHER.SPR is the one sheet whose pixels really start at
# 0x400 - it carries 512 colours, not 256 - so each box sits four rows below the
# coordinate OTHER.SHP would name, and the two errors cancel. Verified: every box
# here extracts exactly what it extracts from a correctly based sheet at y - 4.
# Re-measure them if the unpacking is ever moved to 0x400.
CRYSTAL = (98, 97, 13, 26)
# Complete closed-chest artwork, excluding the stray rows above it. The former
# y=5,h=19 crop lost the front bottom corner (the source extends through row 27).
CHEST = (225, 6, 23, 22)
CHEST_GREYS = [3, 3, 0, 2, 1, 1, 0, 3, 2, 1, 2, 1, 0, 3, 3, 0]
OBJ_LIFT = 6                     # source rows above the anchor: the crystal floats, the chest's
                                 # front corner (6 below FFT's anchor) fits the sprite's rows


def obj_sprite(spr, box, scale=SCALE, greys=None):
    """An object at the TI's size: the units' scaling and greys, no face, a black line and a
    white outline; anchored at the tile centre (row FOOT)."""
    pal = np.frombuffer(spr[:32], '<u2').astype(int)
    lum = (pal & 31) * .299 + (pal >> 5 & 31) * .587 + (pal >> 10 & 31) * .114
    grey = np.where(lum <= 7, 3, np.where(lum <= 16, 2, np.where(lum <= 22, 1, 0)))
    if greys:
        grey = np.array(greys)
    n = (len(spr) - 512) // 128
    px = np.frombuffer(spr[512:512 + 128 * n], np.uint8).reshape(n, 128)
    sheet = np.empty((n, 256), np.uint8)
    sheet[:, 0::2] = px & 15; sheet[:, 1::2] = px >> 4
    cv = np.zeros((128, 128), np.uint8); ox, oy = 64, 96
    x, y, w, h = box                                # bottom centre on the anchor, lifted
    cv[oy - h - OBJ_LIFT:oy - OBJ_LIFT, ox - w // 2:ox - w // 2 + w] = sheet[y:y + h, x:x + w]
    o = cv > 0
    ys, xs = np.mgrid[:128, :128]
    ty = np.floor((ys + .5 - oy) * scale).astype(int) + FOOT
    tx = np.floor((xs + .5 - ox) * scale).astype(int) + W // 2
    ok = (ty >= 1) & (ty < H - 1) & (tx >= 1) & (tx < W - 1)
    assert not (o & ~ok).any(), 'an object does not fit'
    cell = ty * W + tx
    acc = lambda m: np.bincount(cell[ok & m], minlength=H * W).reshape(H, W)
    cnt, opq = acc(np.ones_like(o)), acc(o)
    hist = np.stack([acc(o & (cv != 1) & (grey[cv] == g)) for g in range(4)], 2)
    out = np.full((H, W), -1)
    m = (opq * 2 >= cnt) & (cnt > 0)
    g = np.where(hist.sum(2) > 0, hist.argmax(2), 3)
    out[m] = g[m]
    p = np.pad(m, 1)
    out[m & ~(p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:])] = 3
    out[(p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:]) & ~m] = 0
    return out


def chest_sprite(spr):
    """The actual OTHER.SPR closed chest, sampled intact to 14x14, palette 0.

    Preserve the source lid, metal straps, lock and side; do not grow a black inner
    contour over them. Only the external white visibility outline is added. The
    bottom rests at the common FOOT anchor instead of floating above its shadow.
    All work is offline; the packed frame and runtime drawing remain unchanged.
    """
    from PIL import Image
    packed = np.frombuffer(spr[512:], np.uint8).reshape(-1, 128)
    sheet = np.empty((len(packed), 256), np.uint8)
    sheet[:, ::2] = packed & 15; sheet[:, 1::2] = packed >> 4
    x, y, w, h = CHEST
    source = sheet[y:y+h, x:x+w]
    small = np.array(Image.fromarray(source).resize((14, 14), Image.Resampling.NEAREST))
    # A majority of bright source metal in a cell wins over one nearest wood pixel:
    # keep the original narrow straps visible at calculator resolution.
    for row in range(14):
        for col in range(14):
            cell = source[row*h//14:(row+1)*h//14, col*w//14:(col+1)*w//14]
            if np.isin(cell, (2, 6, 15)).sum() >= (cell.size + 1) // 2:
                small[row, col] = 2
    out = np.full((H, W), -1)
    out[FOOT-14:FOOT, 1:15] = np.where(small, np.array(CHEST_GREYS)[small], -1)
    mask = out >= 0; p = np.pad(mask, 1)
    outline = (p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:]) & ~mask
    out[outline] = 0
    return out


BITS = 1 << (15 - np.arange(W))


def _erode(k, r):                       # row r's opaque pixels whose four neighbours are opaque
    o = ~k[r] & 0xFFFF
    return o & (o << 1) & 0xFFFF & (o >> 1) & ~k[r - 1] & ~k[r + 1] & 0xFFFF


def _inside(k):                         # eroded twice, rows 2 .. H - 3 (fft.c draw_unit_covered)
    e = [0] * H
    for r in range(2, H - 2):
        a, b, d = _erode(k, r - 1), _erode(k, r), _erode(k, r + 1)
        e[r] = b & (b << 1) & 0xFFFF & (b >> 1) & a & d
    return e


def frame_record(s):
    """One H x W frame (greys 0-3, -1 transparent) -> the 208-byte actor record (fft-assets):
    light, dark, mask (1 = transparent) and inside rows, the shadow under the feet included."""
    from art import SHADOW              # the shadow under the feet (rows FOOT - 1 .. FOOT + 1)
    shadow = [[c != '.' for c in r.ljust(W, '.')] for r in SHADOW.strip('\n').split('\n')]
    e = _inside([(BITS * (s[y] < 0)).sum() for y in range(H)])      # the unit's own mask
    s = s.copy()
    under = [0] * H                     # the shadow's pixels left uncovered by the unit
    for r, row in enumerate(shadow):
        y = FOOT - 1 + r
        for x in range(W):
            if row[x] and s[y, x] < 0:
                s[y, x] = 2; under[y] |= 0x8000 >> x
    l = [(BITS * ((s[y] >= 0) & ((s[y] & 1) > 0))).sum() for y in range(H)]
    d = [(BITS * ((s[y] >= 0) & ((s[y] & 2) > 0))).sum() for y in range(H)]
    k = [(BITS * (s[y] < 0)).sum() for y in range(H)]
    return struct.pack('>%dH' % (4 * H), *(l + d + k + [a | b for a, b in zip(e, under)]))


def main():
    disc, files = extract.disc_files(sys.argv[1])
    shp = {t: shp_frames(disc.read(*files['BATTLE/%s.SHP' % t])) for t in ('TYPE1', 'TYPE2')}
    sprites = []
    for _, name, t in CHARS:
        spr = disc.read(*files['BATTLE/%s.SPR' % name])
        sprites.append([sprite(spr, shp[t][k], LIFT.get(k, 0), approved_look(name, k)) for k in FRAMES])
    spr = disc.read(*files['BATTLE/OTHER.SPR'])
    objs = [obj_sprite(spr, box=CRYSTAL), chest_sprite(spr)]
    # Preserve the two legacy object slots, then complete the eight source rotation phases.
    objs += [obj_sprite(spr, box=(2 + 16 * k, 97, 13, 26)) for k in (7, 0, 1, 2, 3, 4, 5)]
    # Two offline lifts; shadows are added afterwards at the unchanged ground anchor.
    for lift in (1, 2):
        raised = np.full((H, W), -1)
        raised[:-lift] = objs[1][lift:]
        assert not (objs[1][:lift] >= 0).any(), 'chest lift clips its outline'
        objs.append(raised)
    f = open(sys.argv[2], 'w')
    f.write('// Generated by tools/units.py from the local FFT disc (BATTLE/*.SPR, TYPE1.SHP, TYPE2.SHP): never\n'
            '// committed. The frames are in the data file fftu (fftu.bin, big-endian u16 rows; on\n'
            '// the TI the archived variable read in place): per unit UNIT_FRAMES frames, 0-4 facing\n'
            '// the camera (FFT TYPE1 9-13, looking down-left), 5-9 facing away (14-18, up-left), then\n'
            '// the poses P_*, each facing the camera then away, then all of them mirrored; per frame\n'
            '// light, dark, mask (1 = transparent) rows, the shadow under the feet (art.py) included,\n'
            '// then the inside (the opaque pixels eroded twice, and the shadow\'s own: what a cover\n'
            '// takes away, the contour kept), 16 wide, the anchor (the tile centre under the feet)\n'
            '// at column 8, row UNIT_FOOT.\n')
    f.write('enum { %s, UNIT_GFX_N };\n' % ', '.join('UG_' + c for c, _, _ in CHARS))
    f.write('enum { P_HIT = 10, P_WIND = 12, P_BLOW = 14, P_KNEEL = 16, P_KO = 18, P_THROW = 20 };\n')
    f.write('#define UNIT_FRAMES %d\n#define UNIT_SH %d\n#define UNIT_FOOT %d\n' % (len(FRAMES), H, FOOT))
    f.write('#define UNIT_FB (8 * UNIT_SH)          // bytes per frame\n')
    f.write('// Per body after fftu (fftw, ACTOR_ARMED), facing the camera then away, then all of\n'
            '// them mirrored: the 4 armed frames (1-4), then DEFEND (units.STILL).\n'
            '#define UNIT_BODY_N %d\nenum { STILL_DEFEND = 5 };\n' % BODY_N)
    f.write('// Objects: crystal phase 0, chest, crystal phases 1..7, chest lifts 1..2.\n'
            'enum { OBJ_CRYSTAL, OBJ_CHEST, OBJ_CHEST_UP1 = 9, OBJ_CHEST_UP2, OBJ_N };\n'
            '#define CRYSTAL_FRAMES 8\n')
    f.close()
    out = bytearray()
    for frames in sprites + [objs]:
        for s in frames + ([s[:, ::-1] for s in frames] if frames is not objs else []):   # mirrored
            out += frame_record(s)
    open(os.path.join(os.path.dirname(sys.argv[2]) or '.', 'fftu.bin'), 'wb').write(out)
    if len(sys.argv) > 3:
        from PIL import Image
        lcd = np.array([[208, 214, 190], [150, 158, 135], [90, 96, 80], [30, 34, 28]], np.uint8)
        rows = []
        for frames in sprites + [objs + [objs[0]] * (2 * len(FRAMES) - len(objs))]:
            tiles = []
            for s in frames + ([s[:, ::-1] for s in frames] if len(frames) == len(FRAMES) else []):
                im = np.tile(lcd[1], (H, W, 1)); im[s >= 0] = lcd[s[s >= 0]]
                tiles.append(np.pad(im, ((2, 2), (2, 2), (0, 0)), constant_values=255))
            rows.append(np.concatenate(tiles, 1))
        img = np.concatenate(rows)
        Image.fromarray(img).resize((img.shape[1] * 4, img.shape[0] * 4), Image.NEAREST).save(sys.argv[3])


if __name__ == '__main__':
    main()
