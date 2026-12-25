#!/usr/bin/env python3
"""ffs9: Alazlam's introduction, between New Game and Orbonne (the user, 2026-12-25: "il manque
la premiere scene du jeu", look "A, pierre lisse"; its last page, the name and birthday, is
left out).

usage: prologue.py DISC [--review DIR]
Not an event: the original's title program plays it (open_title_start_new_game_transition.c,
tune 0x22, silent letters). OBSERVED on the disc:
  OPEN/OPEN.BIN    the 12 pages, 0x70ce8: line count, text sheet, flags, 0, then per line its
                   row in the sheet (in 16 pixels), width, 0, 0
  OPEN/OPNTEX.BIN  the two sheets, TIMs of 256 x 256 in 4 bpp at sectors 67 and 84: every line
                   of text is a picture
  OPEN/OPNBK.BIN   15-bit pictures: the stone wall (256 x 240, sector 75) and what is pasted on
                   it at (0,43), 210 x 180: the map, Ramza dark, Ramza lit, the bare wall
The TI's page: the picture smoothed to calm planes on 72 rows, the text under it. The text is
read back word by word: manifest/prologue_words.json names the pictures of words (by hash, in
the hashes' order), the sentences themselves stay on the disc.
"""
import argparse
import hashlib
import json
import struct
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

import extract
import scenes

HERE = Path(__file__).resolve().parents[1]
WORDS = HERE / 'manifest/prologue_words.json'
BASE, PAGES_AT, PAGES = 0x80067000, 0x80070CE8, 12
SHEETS = {0x14: 67, 0x15: 84}                    # OPNTEX.BIN sectors
MAP, DARK, LIT, WALL = 0, 1, 2, 3                # OPNBK.BIN's pasted pictures
PASTED = (135, 172, 209, 246)
SHOWN = (WALL, WALL, MAP, MAP, MAP, DARK, DARK, LIT, LIT, LIT, LIT)     # each kept page's
W, H = 160, 72
BOX = (-24, 40, 282, 212)                        # of the wall: the whole width, its sides faded
FADE = 30
TEXT_W = 154
CAPTION = 2                                      # scene.c: a NARRATE step's text under its picture
BOX_F = Image.Resampling.BOX


def files(disc):
    d, at = extract.disc_files(disc)
    return {n: d.read(*at['OPEN/' + n]) for n in ('OPEN.BIN', 'OPNTEX.BIN', 'OPNBK.BIN')}


# ---- the text
def words(line):
    """A line's words: runs of ink more than two blank columns apart."""
    xs = np.flatnonzero(line.any(0))
    cut = np.flatnonzero(np.diff(xs) > 2)
    return [line[:, a:b + 1] for a, b in zip(xs[np.r_[0, cut + 1]], xs[np.r_[cut, len(xs) - 1]])]


def word_key(w):
    return hashlib.sha256(bytes([w.shape[1]]) + w.tobytes()).hexdigest()[:12]


def pages(f):
    """Each page's lines, as pictures."""
    sheet = {}
    for t, s in SHEETS.items():
        at = s * 2048 + 8                        # a TIM: its palette's block, then the pixels' own head
        at += struct.unpack_from('<I', f['OPNTEX.BIN'], at)[0] + 12
        a = np.frombuffer(f['OPNTEX.BIN'], 'u1', 128 * 256, at)
        sheet[t] = np.stack([a & 15, a >> 4], 1).reshape(256, 256)
    o, at, out = f['OPEN.BIN'], PAGES_AT - BASE, []
    for _ in range(PAGES):
        n, t = o[at], o[at + 1]
        out.append([sheet[t][16 * o[at + 4 + 4 * i]:][:16, :o[at + 5 + 4 * i]] for i in range(n)])
        at += 4 + 4 * n
    return out


def texts(f):
    known = json.loads(WORDS.read_text())['words']
    return [' '.join(known[word_key(w)] for line in p for w in words(line)) for p in pages(f)[:len(SHOWN)]]


def wrap(text, adv):
    """The fewest lines that fit, then the narrowest such block: no orphan word."""
    def fit(width):
        rows, row = [], ''
        for w in text.split():
            if row and sum(adv[ord(c) - 32] for c in row + ' ' + w) > width:
                rows.append(row); row = w
            else:
                row = (row + ' ' + w).strip()
        return rows + [row]
    wide = fit(TEXT_W)
    return next(r for r in map(fit, range(40, TEXT_W + 1, 2)) if len(r) <= len(wide)
                and max(sum(adv[ord(c) - 32] for c in l) for l in r) <= TEXT_W)


# ---- the pictures
def lum(im):
    return np.asarray(im.convert('L')).astype(float)


def colours(raw, sector, w, h):
    v = np.frombuffer(raw, '<u2', w * h, sector * 2048).reshape(h, w)
    return Image.fromarray(np.stack([((v >> s) & 31) * 255 // 31 for s in (0, 5, 10)], 2).astype('u1'))


def shrink(a):
    """BOX of a 256 x 240 plane on W x H, its left and right sides fading to black."""
    ramp = np.r_[np.linspace(0, 1, FADE), np.ones(256), np.linspace(1, 0, FADE)]
    a = np.pad(a.astype(float), ((0, 0), (FADE, FADE)), mode='edge') * ramp
    return np.asarray(Image.fromarray(a.astype('f4')).resize((W, H), BOX_F, box=(BOX[0] + FADE, BOX[1], BOX[2] + FADE, BOX[3])))


def on_wall(a):
    out = np.zeros((240, 256))
    out[43:223, :210] = a
    return out


def picture(f, i):
    """One page's picture in the TI's greys, 0 white to 3 black."""
    raw = f['OPNBK.BIN']
    wall = colours(raw, 75, 256, 240)
    pasted = [colours(raw, s, 210, 180) for s in PASTED]
    full = [wall.copy() for _ in pasted]
    for a, b in zip(full, pasted):
        a.paste(b, (0, 43))
    im, bare = full[i], lum(pasted[WALL])
    stone = shrink(lum(im.convert('L').filter(ImageFilter.GaussianBlur(3.5))))
    g = np.where(stone < 26, 3, np.where(stone < 68, 2, 1))
    if i == WALL:
        return g
    px = lambda x, y: (int(round((x - BOX[0]) * W / (BOX[2] - BOX[0]))), int(round((y - BOX[1]) * H / (BOX[3] - BOX[1]))))
    if i == MAP:                                 # yellow land, green sea with a dark shore, a frame
        (x0, y0), (x1, y1) = px(50, 59), px(202, 169)
        warm = np.asarray(im.filter(ImageFilter.GaussianBlur(1.6))).astype(float) @ np.array([1, 0, -1.])
        sub = np.where(shrink(warm) > 47, 0, 2)
        sub[(sub == 2) & (np.roll(sub, 1, 0) == 0)] = 3
        g[y0:y1, x0:x1] = sub[y0:y1, x0:x1]
        g[[y0, y1 - 1], x0:x1] = 3
        g[y0:y1, [x0, x1 - 1]] = 3
        return g
    # Ramza, found on the lit picture: what is coloured, or bright and not the wall; his shadow
    lit = np.asarray(pasted[LIT]).astype(float)
    light, apart = shrink(lum(full[LIT])), shrink(on_wall(np.abs(lum(pasted[LIT]) - bare)))
    body = (shrink(on_wall(lit.max(2) - lit.min(2))) > 62) | ((apart > 70) & (light > 60))
    grown = Image.fromarray((body * 255).astype('u1')).filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.MinFilter(3))
    body = (np.asarray(grown) > 0) & (abs(np.arange(W) - (122 - BOX[0]) * W / (BOX[2] - BOX[0])) < 46 * W / (BOX[2] - BOX[0]))
    shadow = (apart > 24) & ~body & (light < shrink(on_wall(bare)))
    g[shadow] = np.maximum(g[shadow], 2 if i == DARK else 3)
    s = shrink(lum(im.convert('L').filter(ImageFilter.UnsharpMask(3, 160, 0))))
    sub = np.where(s > 150, 0, np.where(s > 92, 1, np.where(s > 48, 2, 3))) if i == LIT else np.where(s > 92, 1, np.where(s > 40, 2, 3))
    g[body] = sub[body]
    ring = (np.asarray(Image.fromarray((body * 255).astype('u1')).filter(ImageFilter.MaxFilter(3))) > 0) & ~body
    g[ring] = 0 if i == LIT else 3
    return g


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('disc')
    ap.add_argument('--review', help='also writes the four pictures there as PNGs')
    a = ap.parse_args()
    f = files(a.disc)
    adv = (HERE / 'campaign/data/ffcu.bin').read_bytes()[:95]
    said, steps = texts(f), []
    for i in sorted(set(SHOWN), key=SHOWN.index):
        g = np.full((100, W), 3)
        g[:H] = picture(f, i)
        planes = b''.join(np.packbits((g >> b & 1).astype('u1'), axis=1).tobytes() for b in (0, 1))
        beats = scenes.beat_block([bytes(4) + b'\0' + '\n'.join(wrap(t, adv)).encode() + b'\0'
                                   for t, s in zip(said, SHOWN) if s == i])
        steps.append((scenes.NARRATE, CAPTION | (not steps), [extract.zx0pack.pack(planes + bytes(8000)), 20, beats]))
        if a.review:
            Image.fromarray(np.array([255, 170, 85, 0], 'u1')[g]).save(Path(a.review) / ('prologue-%d.png' % i))
    out = scenes.scene_set('', steps)
    (HERE / 'campaign/data/ffs9.bin').write_bytes(out)
    print('ffs9', len(out), 'bytes:', len(said), 'pages,', len(steps), 'pictures')


if __name__ == '__main__':
    main()
