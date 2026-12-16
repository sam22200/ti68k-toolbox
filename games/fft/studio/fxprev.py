"""The effects stacked on the real map, drawn by the engine (user 2026-12-14: "quand on empile
les effets il faudrait voir l'effet final empilé sur la vraie carte du jeu", and on leaving
the Effets page "il faut avoir le rendu final aussi").

film(m, rot, water, weather): the chapter battle compiled for the PC (campaign/fx_preview.c)
on map m's Studio route (trial.route: its views, tiles and descriptor where Gariland's stand),
the descriptor's surface block replaced by this choice as the map's own set (Design 1), turned
to view `rot`, the turn menu closed, FRAMES frames -> an FXA1 animation (fxtiles.encode) the
3DS plays on its top screen (studio/fxprev.fxa, its key in fxprev.txt).

The route is made once per map and kept while the map's decisions other than its effects stay
the same (x/fxprev/NNN, ~14 s); a film then takes ~1 s. Square-derived frames: x/ only.
"""
import hashlib
import json
import struct
import subprocess
import tempfile
from pathlib import Path

import numpy as np

import mapstudio as ms

FFT = Path(__file__).resolve().parent.parent
CAMPAIGN = FFT / 'campaign'
CACHE = FFT / 'x/fxprev'
EXE = CACHE / 'fx_preview'
FRAMES = 60                      # the film (70 ms a frame on the console: ~4 s loop)
SETTLE = 24                      # frames after the last turn before filming
TURN = 40                        # frames a quarter turn takes, with room


def _exe():
    deps = [CAMPAIGN / 'fx_preview.c', FFT / 'fft.c', CAMPAIGN / 'gariland.c', FFT / 'contour.h',
            *FFT.glob('surface*.inc'), *FFT.glob('surface*.h')]
    if not EXE.exists() or EXE.stat().st_mtime < max(d.stat().st_mtime for d in deps if d.exists()):
        CACHE.mkdir(parents=True, exist_ok=True)
        subprocess.run(['cc', '-std=gnu99', '-O1', '-w', '-DRT_DRAW_ROWS=100', '-DFFT_SURFACE', '-o', EXE,
                        CAMPAIGN / 'fx_preview.c', ms.ROOT / 'runtime/core/rt_core.c',
                        ms.ROOT / 'runtime/platform-sw/rt_sw.c'], check=True, cwd=CAMPAIGN)
    return EXE


def _key(m):
    """What the route depends on: every decision in force but the effects, and the units."""
    rec = ms.record(m)
    d = {k: ms.decision(m, k) for k in rec['decisions'] if k not in ('fx_water', 'fx_weather')}
    return hashlib.sha1(json.dumps([d, rec.get('units')], sort_keys=True, default=str).encode()).hexdigest()[:12]


def route(m):
    """x/fxprev/NNN/route: the map's route files, named as Gariland's (ffgv0.. ffga ffgi ffgd)."""
    import trial
    out = CACHE / ('%03d' % m)
    r, key = out / 'route', _key(m)
    if (out / 'key').exists() and (out / 'key').read_text() == key:
        return r
    r.mkdir(parents=True, exist_ok=True)
    for f in r.iterdir():
        f.unlink()
    with trial.LOCK:
        trial.route(m, r, 'claude', prefix='g', record=False)
    (out / 'key').write_text(key)
    return r


def _data(m, tmp, water, weather):
    """The battle's data folder: the chapter's files, the route's over Gariland's, the
    descriptor's surface block this choice (no pool: the map's own set is drawn)."""
    import sys
    sys.path[:0] = [str(FFT / 'tools'), str(CAMPAIGN)]
    import surface_data
    import surface_fx
    import chapter_desc
    from chapter_resources import contour_tail
    import band_views
    for origin in (FFT / 'opening/data', CAMPAIGN / 'data'):
        for src in origin.glob('*.bin'):
            p = tmp / src.name
            if p.exists() or p.is_symlink():
                p.unlink()
            p.symlink_to(src.resolve())
    r = route(m)
    for src in r.glob('*.bin'):
        p = tmp / src.name
        if p.exists() or p.is_symlink():
            p.unlink()
        raw = src.read_bytes()
        if src.name == 'ffgv0.bin' and not contour_tail(raw)[1]:
            raw = band_views.with_tail(raw, contour_tail((CAMPAIGN / 'data/ffgv0.bin').read_bytes())[1])
        if src.name == 'ffgd.bin':
            body, surface = surface_data.detach_descriptor(raw)
            body = bytearray(body)
            at = 4 + 2 * chapter_desc.FIELDS.index('SURF_FX')
            nx, nz = (struct.unpack_from('>H', body, 4 + 2 * chapter_desc.FIELDS.index(k))[0] for k in ('MAP_W', 'MAP_H'))
            old = struct.unpack_from('>H', body, at)[0]
            if old:
                del body[old:]               # the block is the descriptor body's last part (trial.descriptor)
            blk = surface_fx.effects_block(m, water, weather, nx, nz, [])
            struct.pack_into('>H', body, at, 0)
            if blk:
                body += bytes(len(body) & 1)
                struct.pack_into('>H', body, at, len(body))
                body += blk
            raw = surface_data.attach_descriptor(bytes(body), surface)
        p.write_bytes(raw)


def _run(tmp, keys, frames, first, at=None):
    (tmp / 'p.keys').write_text(keys)
    out = subprocess.run([str(_exe()), 'p.keys', str(frames), str(first), str(tmp / 'f%03d.png')]
                         + (['%d,%d' % at] if at else []), cwd=tmp, capture_output=True, text=True)
    if out.returncode:
        raise RuntimeError('fx_preview: exit %d %s' % (out.returncode, out.stdout + out.stderr))
    return out.stdout


def start_rot(m):
    """The view the battle opens on (the descriptor's), read once per route."""
    f = CACHE / ('%03d' % m) / 'rot'
    route(m)
    if f.exists() and f.stat().st_mtime >= (CACHE / ('%03d' % m) / 'key').stat().st_mtime:
        return int(f.read_text())
    with tempfile.TemporaryDirectory(prefix='fxprev-') as t:
        t = Path(t)
        _data(m, t, [], [])
        rot = int(_run(t, '0\n', 2, 99).split()[2])
    f.write_text(str(rot))
    return rot


def water_middle(m):
    """The water tile nearest the middle of the map's water (x, z), or None."""
    import effects as fx
    g = ms.geometry(m)
    _, wet, _, _ = fx.heights(m)
    cells = [(c % g['nx'], c // g['nx']) for c in range(g['nx'] * g['nz']) if wet[c]]
    if not cells:
        return None
    mx, mz = sum(x for x, _ in cells) / len(cells), sum(z for _, z in cells) / len(cells)
    return min(cells, key=lambda c: (c[0] - mx) ** 2 + (c[1] - mz) ** 2)


class Frames(list):
    """The frames, and `cam`: where the 160x100 window stands in the view (st.camx, camy)."""
    cam = (0, 0)


def frames(m, rot, water, weather, cursor=None):
    """FRAMES 160x100 arrays of 0..3 (0 white): the battle on view rot with this choice, the
    cursor (the camera) on the map's water middle, or on `cursor` (False: left where the
    battle puts it). 'base' (the map's glints, tds.BASE_FX) needs nothing: the engine draws
    them when no water layer replaces them."""
    from PIL import Image
    water = [i for i in water if i != 'base']
    turns = (rot - start_rot(m)) % 4         # F5 turns one way: measured below (TURN_STEP)
    turns = (turns * TURN_STEP) % 4
    keys = ['6 ESC', '7'] + ['%d F5\n%d' % (12 + TURN * k, 13 + TURN * k) for k in range(turns)]
    first = 12 + TURN * turns + SETTLE
    with tempfile.TemporaryDirectory(prefix='fxprev-') as t:
        t = Path(t)
        _data(m, t, water, weather)
        # one framing per map and view, whatever the choice: the water's middle when it has water
        said = _run(t, '\n'.join(keys) + '\n', first + FRAMES, first, cursor if cursor is not None else water_middle(m))
        out = Frames()
        out.cam = tuple(int(v) for v in said.split()[-2:])   # the camera: the film's place in the view
        for k in range(FRAMES):
            a = np.asarray(Image.open(t / ('f%03d.png' % k)).convert('L'), dtype=np.int16)[:100, :160]
            lv = np.array([216, 152, 88, 24])             # the PC's greys, white first
            out.append(np.abs(a[..., None] - lv).argmin(-1).astype(np.uint8))
    return out


TURN_STEP = 1                    # F5: +1 view a press (measured 2026-12-14 on maps 22 and 56)


BARE = {}                        # (map, route key, view, cursor) -> the battle with no effect and no glints


def bare(m, rot, cursor=None):
    """The same battle with nothing drawn on the water: 8, a baked bottom, draws nothing and
    takes the glints away (surface.inc surf_dark). Kept per route, view and cursor."""
    k = (m, _key(m), rot, cursor)
    if k not in BARE:
        BARE[k] = frames(m, rot, ['8'], [], cursor)
    return BARE[k]


def _quantised(m, rot, units=True):
    """The Studio's TI picture of the view, as 0..3 (0 white)."""
    img = ms.picture(m, 'ti', rot, units)
    g = (img if img.ndim == 2 else img[..., 0]).astype(np.int16)
    return np.abs(g[..., None] - np.array([255, 170, 85, 0])).argmin(-1).astype(np.uint8)


def windows(m, rot):
    """The cursor tiles whose 160x100 camera windows cover the view's picture (user
    2026-12-15: the preview covered only the water's middle): the camera follows the cursor
    and stops at the view's edges, so the corners' windows are asked for -- the tile whose
    projection lies nearest each window's middle -- and each one's camera is measured on the
    bare battle (0.2 s a film). Then a tile for any band left uncovered. Kept per route."""
    f = CACHE / ('%03d' % m) / ('win%d.json' % rot)
    key = _key(m)
    if f.exists():
        d = json.loads(f.read_text())
        if d['key'] == key:
            return [(tuple(c), tuple(w)) for c, w in d['win']]
    h, w = ms.picture(m, 'ti', rot).shape[:2]
    g = ms.geometry(m)
    tiles = [(x, z) for z in range(g['nz']) for x in range(g['nx'])]
    proj = {t: ms.project(m, rot, t[0] + .5, t[1] + .5, ms.tile(m, *t)['h']) for t in tiles}

    def nearest(px, py):
        return min(tiles, key=lambda t: (proj[t][0] - px) ** 2 + (proj[t][1] - py) ** 2)
    out, cover = [], np.zeros((h, w), bool)

    def take(t):
        if any(c == t for c, _ in out):
            return
        cam = bare(m, rot, t).cam
        if any(c2 == cam for _, c2 in out):
            return
        out.append((t, cam))
        cover[max(cam[1], 0):max(cam[1] + 100, 0), max(cam[0], 0):max(cam[0] + 160, 0)] = True
    xs = sorted({0, max(w - 160, 0)} | set(range(160, w - 160, 160)))
    ys = sorted({0, max(h - 100, 0)} | set(range(100, h - 100, 100)))
    for y in ys:
        for x in xs:
            take(nearest(x + 80, y + 56))
    for _ in range(4):                   # what the corners left: aim at its middle
        miss = np.argwhere(~cover)
        if not len(miss):
            break
        cy, cx = miss.mean(0)
        take(nearest(cx, cy + 6))
    f.write_text(json.dumps(dict(key=key, win=out)))
    return out


def overlay(m, rot, water, weather):
    """The choice as it shows on the Studio's TI picture (user 2026-12-14: back on the main
    screen, "les effets sélectionnés qui run"), over the whole view (2026-12-15): each window
    the engine films (windows) gives its pixels where the effects (and glints) change its own
    bare battle -- no plate, no cursor, no breathing units --, the picture's own elsewhere and
    on the picture's units.
    The frames are the picture's size; `cam` (0, 0)."""
    from concurrent.futures import ThreadPoolExecutor
    pic = _quantised(m, rot)
    keep = pic != _quantised(m, rot, False)  # the Studio's own units stay in front (user 2026-12-15:
    wins = windows(m, rot)                   # the effects drawn round the engine's units covered them)
    with ThreadPoolExecutor(len(wins)) as ex:
        films = list(ex.map(lambda wc: frames(m, rot, water, weather, wc[0]), wins))
    out = Frames(pic.copy() for _ in range(FRAMES))
    h, w = pic.shape
    for (cur, cam), fr in zip(wins, films):
        b = bare(m, rot, cur)
        cx, cy = fr.cam
        x0, y0 = max(cx, 0), max(cy, 0)
        x1, y1 = min(cx + 160, w), min(cy + 100, h)
        if x0 >= x1 or y0 >= y1:
            continue
        for o, a, c in zip(out, fr, b):
            sa, sc = a[y0 - cy:y1 - cy, x0 - cx:x1 - cx], c[y0 - cy:y1 - cy, x0 - cx:x1 - cx]
            reg, d = o[y0:y1, x0:x1], (sa != sc) & ~keep[y0:y1, x0:x1]
            reg[d] = sa[d]
    out.cam = (0, 0)
    return out


def film(m, rot, water, weather):
    """The FXA1 animation of this choice on map m's whole view rot (fxtiles.encode), laid on
    the Studio's picture (overlay), and its place in the view (0, 0)."""
    import fxtiles
    fr = overlay(m, rot, water, weather)
    w = fr[0].shape[1] & ~3              # (four pixels a byte)
    fr2 = Frames(a[:, :w] for a in fr)
    return fxtiles.encode(fr2, 70, (0, 0)), fr.cam


def key_of(m, rot, water, weather):
    """The preview's key: the console shows a film only for the choice it asked."""
    return '%03d:%d:%s:%s' % (m, rot, ','.join(water), ','.join(
        x['id'] + (':' + x['zone'] if x.get('zone') and x['zone'] != 'all' else '') for x in weather))


def _framed(m, rot, water, weather):
    """The frames and the tile's crop where they differ from the same battle without effects
    (the units breathe: the most-changing window would be theirs, fxtiles.crop)."""
    import fxtiles
    at = False if m == DUO_MAP else None     # the board's own camera: the single tiles' framing
    fr = frames(m, rot, water, weather, at)
    base = frames(m, rot, [], [], at)
    d = sum((a != b).astype(np.int32) for a, b in zip(fr, base))
    if not d.any():                  # baked effects draw nothing: the first one's single tile crop
        for i in water + [x['id'] for x in weather]:
            f = fxtiles.OUT / ('%s.fxa' % i)
            if f.exists():
                return fr, 70, tuple(struct.unpack_from('<2H', f.read_bytes(), 12))
        return fr, 70, None
    return fr, 70, fxtiles.crop_weights(d)


def base_tile():
    """fxtiles.OUT/base.fxa: the map's glints alone (tds.BASE_FX), on DUO_MAP, cropped where
    they are: against the same battle under a baked bottom (8 draws nothing, the glints go)."""
    import fxtiles
    fr = frames(DUO_MAP, DUO_ROT, [], [], False)
    d = sum((a != b).astype(np.int32) for a, b in zip(fr, frames(DUO_MAP, DUO_ROT, ['8'], [], False)))
    (fxtiles.OUT / 'base.fxa').write_bytes(fxtiles.encode(fr, 70, fxtiles.crop_weights(d) if d.any() else None))


DUO_MAP, DUO_ROT = 77, 2          # where the water tiles were drawn (fft-studio: combos.py 77 2)


def duo_tiles(force=False, only=None):
    """The duos and trios (effects.combos) no review GIF draws, filmed by the engine on map
    DUO_MAP's water (user 2026-12-14: "certains duos n'ont pas d'aperçu"): fxtiles.OUT/SET.fxa,
    which tds.push_fx sends with the others."""
    import effects as fx
    import fxtiles
    made = []
    for x in fx.combos():
        sid = fxtiles.set_id(x['ids'])
        f = fxtiles.OUT / ('%s.fxa' % sid)
        if (f.exists() and not force) or (only and sid not in only):
            continue
        water = x['ids'] if x['menu'] == 'fx_water' else []
        weather = [] if water else [dict(id=i, zone=fx.ZONE_OF.get(i, 'all')) if fx.BY_ID['fx_weather'][i]['kind'] != 'spot'
                                    else dict(id=i, tiles=(fx._placed(DUO_MAP, i) or {}).get('tiles') or []) for i in x['ids']]
        fxtiles.OUT.mkdir(parents=True, exist_ok=True)
        f.write_bytes(fxtiles.encode(*_framed(DUO_MAP, DUO_ROT, water, weather)))
        made.append(sid)
    return made


if __name__ == '__main__':
    import sys
    if sys.argv[1:] == ['--duos']:
        print(duo_tiles())
        base_tile()
        sys.exit(0)
    m, rot = int(sys.argv[1]), int(sys.argv[2])
    w = [i for i in (sys.argv[3] if len(sys.argv) > 3 else '').split(',') if i]
    t = [dict(id=i.partition(':')[0], zone=i.partition(':')[2] or 'all') for i in (sys.argv[4] if len(sys.argv) > 4 else '').split(',') if i]
    fr = frames(m, rot, w, t)
    from PIL import Image
    g = np.array([255, 170, 85, 0], np.uint8)
    imgs = [Image.fromarray(g[a]).resize((480, 300), Image.NEAREST) for a in fr]
    out = Path(sys.argv[5] if len(sys.argv) > 5 else CACHE / 'preview.gif')
    imgs[0].save(out, save_all=True, append_images=imgs[1:], duration=70, loop=0, optimize=False)
    print(out, 'start view', start_rot(m))
