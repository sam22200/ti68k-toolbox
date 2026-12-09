"""The map module of fft-studio (STUDIO_PLAN.md sections 4-6, P2): one map's model, its
pictures, its verdict and its record, shared by the server (the user's web client) and the
`fft-studio` CLI (Claude). Nothing here exists only for one client.

What it reuses rather than rewrites:
  - the disc, mesh and rasterizer of tools/extract.py (`render`, `shipped_polygons`, the
    approved decisions KEEP_UNDERSIDE / MAP_CROP / PROPS_DROPPED);
  - the source-colour reconstruction of tools/cosmetic_prop_review.py (`colour_view`), the
    same picture the prop and underside reviews were judged on -- unlit, NOT a PS1 capture;
  - the shipped chapter banks themselves for the TI side: what the calculator reads, decoded
    (banded LZSA1 colours, ragged depth), so the light measures the real export;
  - the actor frames of tools/map_art_review.py (`frame`: ffga + the shared ffca..ffcf).

Handedness: the shipped views are source-handed (extract.SOURCE_CAMERA, mirrored against the
historical controls). `check()` renders each view's coverage and requires it to match the
shipped bank's depth masks, so a mirror or an offset error fails here, not on the LCD.

The record (manifest/maps/NNN.json, FFT_STUDIO_MAP_1) holds decisions, annotations and the
preview units. v0: the decisions seeded from extract.py are a mirror of its constants
(`check()` asserts they agree); the extractor does not read the record yet.
"""
import datetime
import hashlib
import json
import os
import struct
import sys
import threading
from pathlib import Path

import numpy as np

FFT = Path(__file__).resolve().parents[1]
ROOT = FFT.parents[1]
sys.path.insert(0, str(FFT / 'tools'))
import extract             # noqa: E402
import map_budget          # noqa: E402

DISC = os.environ.get('FFT_DISC', str(ROOT / 'roms/ps1/Final Fantasy Tactics (USA)'
                                      / 'Final Fantasy Tactics (USA).cue'))
RECORDS = FFT / 'manifest/maps'
WORK = FFT / 'x/studio'
EVENTS = WORK / 'events.jsonl'
SCHEMA = 'FFT_STUDIO_MAP_1'
DEPTH_MAX = map_budget.DEPTH_MAX           # core_limits.h FFT_CORE_DEPTH_MAX, a RAM cap
SC_HMAX = map_budget.SC_HMAX               # chapters.h
TIGHT = 512                                # under this many spare depth bytes: orange
GREYS = np.array([255, 170, 85, 0], np.uint8)

# The maps that ship today: their banks, the window the bank keeps (first rendered row) and
# where their decisions come from. Pack I's other maps join as they are ripped (P4).
SHIPPED = {
    56: dict(name='Orbonne Monastery', banks='opening/data/ffov{}.bin', top=0,
             role='battle (opening, ENTD 387)', entd=0x183, water='still', water_palettes=[5],
             water_source='opening_assets.py: still water, palette 5 asserted',
             concessions=['Recadrée aux 192 premières lignes : les tours décoratives du haut sont '
                          'coupées, tout le terrain jouable est là (opening_assets.py).'],
             crop_source='opening_assets.py: the first 192 rows of its MAXH-10 views; the '
                         'decorative towers above are cut, the walkable terrain is whole'),
    22: dict(name='Magic City Gariland', banks='campaign/data/ffgv{}.bin', top=16,
             role='battle (Gariland, ENTD 388)', entd=0x184, water='still',
             water_source='canal tiles (surface 0x0E); slow glints shipped'),
}
LIGHTS = ('green', 'orange', 'red')
LIGHT_FR = dict(green='VERT', orange='ORANGE', red='ROUGE')
_lock = threading.Lock()      # records and the event log
_render = threading.RLock()   # extract.py's module globals (MAP, SOURCE_CAMERA, KEEP_UNDERSIDE)


def now():
    return datetime.datetime.now().astimezone().isoformat(timespec='seconds')


def event(kind, **fields):
    """Every change is an event: the web client polls the stamp, Claude reads the log."""
    WORK.mkdir(parents=True, exist_ok=True)
    with _lock, open(EVENTS, 'a') as f:
        f.write(json.dumps(dict(at=now(), kind=kind, **fields)) + '\n')


def stamp():
    try:
        return EVENTS.stat().st_size
    except FileNotFoundError:
        return 0


# ---------------------------------------------------------------- disc and geometry

_disc = None
_geo = {}


def disc():
    global _disc
    if _disc is None:
        _disc = extract.disc_files(DISC)
    return _disc


def geometry(m):
    """mesh, size, texture and palette of map m, and its shipped polygon set."""
    if m not in _geo:
        d, files = disc()
        with _render:
            extract.MAP = m
            mesh, nx, nz, maxh = map_budget.load(d, files, m)
            recs = extract.gns_records(d, files)
            tex_rec = next(r for r in recs if r[0] == 0x1701)
            t = np.frombuffer(d.read(tex_rec[1], tex_rec[2]), np.uint8)
            tex = np.empty((1024, 256), np.uint8)
            tex[:, 0::2] = (t & 15).reshape(1024, 128)
            tex[:, 1::2] = (t >> 4).reshape(1024, 128)
            pal = np.array(struct.unpack_from('<256H', mesh, struct.unpack_from('<I', mesh, 0x44)[0])).reshape(16, 16)
            polys = extract.shipped_polygons(mesh, nx, nz, m)
            p = struct.unpack_from('<I', mesh, 0x68)[0]
            cells = [mesh[p + 2 + 8 * i:p + 10 + 8 * i] for i in range(nx * nz)]
        _geo[m] = dict(mesh=mesh, nx=nx, nz=nz, maxh=maxh, tex=tex, pal=pal, polys=polys,
                       cells=cells, sc_h=6 * (nx + nz) + 6 * maxh + 8)
    return _geo[m]


def tile(m, x, z):
    """A tile's standing height (height units, slope midpoint), walkability and water."""
    g = geometry(m)
    b = g['cells'][z * g['nx'] + x]
    st = b[3] & 0x1F
    c = extract.corners(b[2], st, b[4] if st else 0)
    return dict(h=sum(c) / 4, walk=0 if b[6] & 1 else 2 if b[6] & 2 else 1,
                water=(b[0] & 0x3F) == 0x0E)


def water_tiles(m):
    g = geometry(m)
    return sum((b[0] & 0x3F) == 0x0E for b in g['cells'])


# ---------------------------------------------------------------- the shipped TI view

def decode_bank(bank):
    """A shipped RA/RB chapter view -> grey (rows x width, 0..3), coverage mask, the raw
    ragged-depth size (what fft.c unpacks into vbuf: the FFT_CORE_DEPTH_MAX gate)."""
    if bank[-10:-6] in (b'FC01', b'FC02'):
        bank = bank[:int.from_bytes(bank[-6:-4], 'big')]
    tag = bank[:2]
    if tag not in (b'RA', b'RB'):
        raise ValueError('shipped views are LZSA1-banded RA/RB, not %r' % tag)
    colours, _, depth_len = struct.unpack_from('>3H', bank, 2)
    rb = 44 if tag == b'RB' else 40
    rows = colours // (2 * rb)
    packed, band_rows = struct.unpack_from('>2H', bank, 8)
    bands = -(-rows // band_rows)
    offs = struct.unpack_from('>%dH' % (bands + 1), bank, 12)
    base = 12 + 2 * (bands + 1)
    light, dark = bytearray(), bytearray()
    for k in range(bands):
        n = min(band_rows, rows - k * band_rows) * rb
        block = extract.unlzsa1(bank[base + offs[k]:base + offs[k + 1]])
        assert len(block) == 2 * n, 'band size'
        light += block[:n]
        dark += block[n:]
    depth = extract.unlzsa1(bank[10 + packed:])
    assert len(depth) == depth_len, 'depth size field'
    planes = np.frombuffer(extract.unragged_depth(depth, rows, rb), np.uint8).reshape(4, rows, rb)

    def bits(a):
        return np.unpackbits(np.frombuffer(bytes(a), np.uint8).reshape(rows, rb), axis=1)
    cover = (np.unpackbits(planes[1], axis=1) | np.unpackbits(planes[3], axis=1)).astype(bool)
    return dict(grey=bits(light) + 2 * bits(dark), cover=cover, depth=depth_len,
                rows=rows, width=8 * rb, tag=tag.decode())


def bank_path(m, rot):
    return FFT / SHIPPED[m]['banks'].format(rot)


_views = {}


def shipped_view(m, rot):
    """The bank as shipped, decoded once per file version (size and mtime)."""
    path = bank_path(m, rot)
    st = path.stat()
    key = (str(path), st.st_size, st.st_mtime_ns)
    if key not in _views:
        data = path.read_bytes()
        v = decode_bank(data)
        v.update(bytes=len(data), sha256=hashlib.sha256(data).hexdigest(),
                 path=str(path.relative_to(ROOT)))
        _views[key] = v
    return _views[key]


# ---------------------------------------------------------------- the source pictures

def _cached(key, make):
    """Renders are seconds each: cached by their inputs (map, view, decisions, code)."""
    WORK.mkdir(parents=True, exist_ok=True)
    path = WORK / 'cache' / (hashlib.sha256(key.encode()).hexdigest()[:20] + '.npz')
    if path.exists():
        with np.load(path) as f:
            return {k: f[k] for k in f.files}
    out = make()
    path.parent.mkdir(exist_ok=True)
    tmp = path.with_name('%s.%d.tmp.npz' % (path.stem, threading.get_ident()))
    np.savez_compressed(tmp, **out)
    tmp.replace(path)
    return out


def _code_key():
    return '|'.join(hashlib.sha256(p.read_bytes()).hexdigest()[:12]
                    for p in (FFT / 'tools/extract.py', FFT / 'tools/cosmetic_prop_review.py',
                              Path(__file__)))


def source_view(m, rot, underside=None):
    """Source colours (RGB), per-pixel tile diagonal and coverage of view rot, source-handed,
    cut to the shipped window. `underside` None: the shipped polygon set."""
    g = geometry(m)
    key = 'src|%d|%d|%s|%s' % (m, rot, underside, _code_key())

    def make():
        import cosmetic_prop_review as cpr
        with _render:
            polys = g['polys']
            saved = extract.KEEP_UNDERSIDE, extract.SOURCE_CAMERA
            try:
                if underside is not None:
                    keep = set(extract.KEEP_UNDERSIDE)
                    (keep.add if underside == 'keep' else keep.discard)(m)
                    extract.KEEP_UNDERSIDE = keep
                    polys = extract.shipped_polygons(g['mesh'], g['nx'], g['nz'], m)
                extract.SOURCE_CAMERA = True
                rgb, _, _ = cpr.colour_view(polys, g['tex'], g['pal'], rot, g['nx'], g['nz'], g['sc_h'])
                _, diag, _ = extract.render(polys, g['tex'], g['pal'], rot, g['nx'], g['nz'], g['sc_h'])
            finally:
                extract.KEEP_UNDERSIDE, extract.SOURCE_CAMERA = saved
        K = extract.K
        d = diag[K // 2::K, K // 2::K]
        cover = (diag >= 0).reshape(g['sc_h'], K, extract.SC_W, K).mean((1, 3)) > .5
        # the two frontmost depths' masks, as extract.views() packs them: the ragged span
        mk, dd = np.zeros(d.shape, bool), d.copy()
        for _ in range(2):
            thr = dd.reshape(g['sc_h'], extract.SC_W // 8, 8).max(2)
            front = (dd == np.repeat(thr, 8, 1)) & (dd >= 0)
            mk |= front
            dd = np.where(front, -1, dd)
        return dict(rgb=rgb, diag=d.astype(np.int16), cover=cover, front=mk)
    return _cached(key, make)


def window(m, rot, rows):
    top = SHIPPED[m]['top']
    return slice(top, top + rows)


def measure(m, underside, author='user'):
    """Measure a variant and keep the numbers in the record, where the verdict and both
    clients read them (a job: a first render takes ~15 s a map, then it is cached)."""
    depths = depth_variant(m, underside)
    with _lock:
        rec = record(m)
        rec.setdefault('measures', {})['underside=' + underside] = dict(
            depth=depths, worst=max(depths), spare=DEPTH_MAX - max(depths), at=now(), author=author)
        save(rec)
    event('measure', map=m, variant='underside=' + underside, depth=depths, author=author)
    return depths


def depth_variant(m, underside):
    """The shipped depths moved by what the variant changes: the shipped bank's own number
    plus (variant - as shipped) measured the same way, since Gariland's views are mirrored
    after rendering and their even-byte spans can differ from a source-handed render by a
    few bytes (18,296 measured, 18,304 shipped, view 2)."""
    base, var = depth_of_variant(m, None), depth_of_variant(m, underside)
    return [shipped_view(m, r)['depth'] + var[r] - base[r] for r in range(4)]


def depth_of_variant(m, underside):
    """Every view's ragged depth with the underside kept or dropped (None: as shipped), on
    the shipped window, by tools/depth_budget.depth_of's accounting: 4 bytes a row plus four
    planes over each row's even byte span of the two frontmost masks."""
    out = []
    for rot in range(4):
        v = shipped_view(m, rot)
        src = source_view(m, rot, underside)
        cov = src['front'][window(m, rot, v['rows'])]
        # the ragged span of each row (fft.c depth_rows): even bytes around the mask bits
        size = 4 * v['rows']
        for y in range(v['rows']):
            nz = np.nonzero(np.packbits(cov[y]))[0]
            if len(nz):
                size += 4 * (((int(nz[-1]) + 2) & ~1) - (int(nz[0]) & ~1))
        out.append(size)
    return out


# ---------------------------------------------------------------- units on the pictures

_frames = {}


def _frame(gfx, direction):
    import map_art_review
    logical = gfx * 44 + (5 if direction & 1 else 0) + (22 if direction & 2 else 0)
    return map_art_review.frame(logical, _frames)


# The PS1 side draws the original's own sprites, in colour: the unit's sheet (BATTLE/*.SPR,
# its SHP frames) in the palette its ENTD record gives (byte 0x17, entd_unit_t), scaled 0.6
# like the TI frames (units.py's cell vote) but without the TI's black line and white outline.
PS1_W, PS1_H, PS1_FOOT = 24, 32, 27          # room for a sprite wider than the TI's 16 columns
_ps1 = {}


def _disc_files():
    if 'files' not in _ps1:
        _ps1['disc'], _ps1['files'] = extract.disc_files(DISC)
    return _ps1['disc'], _ps1['files']


def _read(name):
    disc, files = _disc_files()
    return disc.read(*files[name])


def _entd(m):
    """The map's ENTD encounter, 16 records of 40 bytes (BATTLE/ENTDn.ENT)."""
    e = SHIPPED[m]['entd']
    if ('entd', e) not in _ps1:
        raw = _read('BATTLE/ENTD%d.ENT' % (e // 0x80 + 1))
        o = (e % 0x80) * 640
        _ps1[('entd', e)] = [raw[o + 40 * s:o + 40 * s + 40] for s in range(16)]
    return _ps1[('entd', e)]


def ps1_look(m, un):
    """(sheet file, SHP file, palette) of one record unit, or None: Orbonne by the opening's
    actor table (opening_assets.CHARS, the gfx the frozen roster carries), Gariland by the
    battle's (units.CHARS, by name); the palette from the encounter's record of the same
    tile (Gariland) or the same sheet (Orbonne, whose units the event script moves)."""
    if m == 56:
        import opening_assets
        if not 0 <= un.get('gfx', -1) < len(opening_assets.CHARS):
            return None
        _, sheet, shp = opening_assets.CHARS[un['gfx']]
    else:
        import units as units_tool
        row = next((c for c in units_tool.CHARS if c[0] == un.get('name', '').upper()), None)
        if row is None:
            return None
        _, sheet, shp = row
    pal = 0
    for b in _entd(m):
        if not b[0]:
            continue
        same_tile = (b[0x19], b[0x1a]) == (un['x'], un['z'])
        if (m == 56 and _sheet_file(b) == sheet) or (m != 56 and same_tile):
            pal = b[0x17]
            break
    return sheet, shp, pal


def _sheet_file(b):
    """main_unit_get_spritesheet_palette, through chapter_census (the decompilation's rule)."""
    if 'census' not in _ps1:
        import chapter_census
        _ps1['census'] = chapter_census.Census(DISC)
    return _ps1['census'].sheet_file(_ps1['census'].sheet_of(b)).split('/')[-1][:-4]


def ps1_frame(sheet, shp, pal, back):
    """One idle frame in the original's colours at the TI's 0.6: RGBA PS1_H x PS1_W, the feet
    at (PS1_FOOT, PS1_W / 2). Frame 9 faces the camera, 14 turns away (units.FRAMES)."""
    key = (sheet, shp, pal, back)
    if key in _ps1:
        return _ps1[key]
    import units as units_tool
    spr = _read('BATTLE/%s.SPR' % sheet)
    if ('shp', shp) not in _ps1:
        _ps1[('shp', shp)] = units_tool.shp_frames(_read('BATTLE/%s.SHP' % shp))
    tiles = _ps1[('shp', shp)][14 if back else 9]
    c = np.frombuffer(spr[32 * pal:32 * pal + 32], '<u2').astype(int)
    rgb = np.stack([(c & 31), (c >> 5 & 31), (c >> 10 & 31)], 1) * 255 // 31
    px = np.frombuffer(spr[512:512 + 128 * 256], np.uint8).reshape(256, 128)
    sheet_px = np.empty((256, 256), np.uint8)
    sheet_px[:, 0::2] = px & 15
    sheet_px[:, 1::2] = px >> 4
    cv = np.zeros((128, 128), np.uint8)
    ox, oy = 64, 96
    for sx, sy, x, y, w, h, fx, fy in reversed(tiles):
        tl = sheet_px[y:y + h, x:x + w]
        tl = tl[:, ::-1] if fx else tl
        tl = tl[::-1] if fy else tl
        r = cv[oy + sy:oy + sy + h, ox + sx:ox + sx + w]
        r[tl > 0] = tl[tl > 0]
    ys, xs = np.mgrid[:128, :128]
    ty = np.floor((ys + .5 - oy) * .6).astype(int) + PS1_FOOT
    tx = np.floor((xs + .5 - ox) * .6).astype(int) + PS1_W // 2
    ok = (ty >= 0) & (ty < PS1_H) & (tx >= 0) & (tx < PS1_W)
    cell = ty * PS1_W + tx
    n = np.bincount(cell[ok], minlength=PS1_H * PS1_W)
    votes = np.stack([np.bincount(cell[ok & (cv == i)], minlength=PS1_H * PS1_W) for i in range(16)], 1)
    opaque = votes[:, 1:].sum(1) * 2 >= np.maximum(n, 1)
    out = np.zeros((PS1_H * PS1_W, 4), np.uint8)
    idx = votes[:, 1:].argmax(1) + 1
    out[opaque, :3] = rgb[idx[opaque]]
    out[opaque, 3] = 255
    _ps1[key] = out.reshape(PS1_H, PS1_W, 4)
    return _ps1[key]


def project(m, rot, x, z, h):
    """Screen point of a world tile point in the shipped window (source-handed)."""
    g = geometry(m)
    nx, nz = g['nx'], g['nz']
    u, w = [(x, z), (nz - z, x), (nx - x, nz - z), (z, nx - x)][rot]
    vh = nx if rot & 1 else nz
    sx = extract.SC_W - (u - w + vh) * 12
    sy = extract.SC_OY + (u + w) * 6 - h * 6 - SHIPPED[m]['top']
    return sx, sy


def tile_at(m, rot, sx, sy):
    """The tile under a screen point of view rot (the top face nearest the viewer)."""
    g = geometry(m)
    best = None
    for z in range(g['nz']):
        for x in range(g['nx']):
            t = tile(m, x, z)
            px, py = project(m, rot, x + .5, z + .5, t['h'])
            d = abs(px - sx) / 12 + abs(py - sy) / 6
            u, w = [(x, z), (g['nz'] - 1 - z, x), (g['nx'] - 1 - x, g['nz'] - 1 - z), (z, g['nx'] - 1 - x)][rot]
            if d <= 1 and (best is None or u + w > best[0]):
                best = (u + w, x, z)
    return None if best is None else dict(x=best[1], z=best[2])


def draw_units(pixels, m, rot, units, diag, grey):
    """Units at their tiles, cut by the scenery in front (per-pixel tile diagonal, the
    review cut-out of map_art_review.preview_actors: not the engine's two-depth cover).
    The TI panel (grey) draws the shipped TI frames; the PS1 panel the original's sprites."""
    g = geometry(m)
    nx, nz = g['nx'], g['nz']
    placed = []
    for i, un in enumerate(units):
        x, z = un['x'], un['z']
        if not (0 <= x < nx and 0 <= z < nz):
            continue
        sx, sy = project(m, rot, x + .5, z + .5, tile(m, x, z)['h'])
        u, w = [(x, z), (nz - 1 - z, x), (nx - 1 - x, nz - 1 - z), (z, nx - 1 - x)][rot]
        placed.append((u + w, sx, sy, un, i))
    for td, sx, sy, un, i in sorted(placed, key=lambda p: p[0]):
        face = (un.get('face', 0) + rot) & 3
        look = None if grey else ps1_look(m, un)
        if look:
            spr = ps1_frame(*look, face & 1)
            spr = spr if face & 2 else spr[:, ::-1]   # source-handed, as the TI frames below
            x0, y0 = int(round(sx)) - PS1_W // 2, int(round(sy)) - PS1_FOOT
            for yy, xx in zip(*np.nonzero(spr[:, :, 3])):
                y, x = y0 + yy, x0 + xx
                if 0 <= y < pixels.shape[0] and 0 <= x < pixels.shape[1] and diag[y, x] <= td:
                    pixels[y, x] = spr[yy, xx, :3]
            continue
        gfx = un.get('gfx', 0) if un.get('gfx', 0) < 8 else (0 if un.get('team', 0) == 0 else 2)
        spr = _frame(gfx, face)[:, :, ::-1]          # source-handed views: mirrored frames
        x0, y0 = int(round(sx)) - 8, int(round(sy)) - 21
        for yy in range(26):
            y = y0 + yy
            if not 0 <= y < pixels.shape[0]:
                continue
            for xx in range(16):
                x = x0 + xx
                if not 0 <= x < pixels.shape[1] or spr[2, yy, xx]:
                    continue
                if 0 <= y < diag.shape[0] and diag[y, x] > td:
                    continue
                v = spr[0, yy, xx] + 2 * spr[1, yy, xx]
                pixels[y, x] = GREYS[v] if grey else (GREYS[v],) * 3
        if un.get('team', 0):                       # enemies: FFT's diamond above the head
            for dy in range(3):
                for dx in range(-dy, dy + 1):
                    y, x = y0 - 5 + dy, int(round(sx)) + dx
                    if 0 <= y < pixels.shape[0] and 0 <= x < pixels.shape[1]:
                        pixels[y, x] = 0 if grey else (0, 0, 0)
    return pixels


def picture(m, kind, rot, units=True):
    """The PNG-ready array of one panel: kind 'ps1' (source colours, reconstruction) or
    'ti' (the shipped bank, four greys), with the record's preview units."""
    v = shipped_view(m, rot)
    src = source_view(m, rot)
    win = window(m, rot, v['rows'])
    diag = src['diag'][win]
    if kind == 'ps1':
        img = src['rgb'][win].copy()
        img[~src['cover'][win]] = 255
        grey = False
    else:
        img = GREYS[v['grey']]
        grey = True
    if units:
        img = draw_units(img.copy(), m, rot, record(m)['units'], diag, grey)
    return img


def png(arr):
    import io
    from PIL import Image
    b = io.BytesIO()
    Image.fromarray(arr).save(b, 'PNG')
    return b.getvalue()


# ---------------------------------------------------------------- the record

def record_path(m):
    return RECORDS / ('%03d.json' % m)


def seed(m):
    """A first record from what is already decided (extract.py constants, the frozen
    rosters), every decision marked approved by its legacy author."""
    s = SHIPPED[m]
    legacy = dict(state='approved', author='extract.py', at='2026-11-26')
    dec = {
        'underside': dict(value='keep' if m in extract.KEEP_UNDERSIDE else 'drop', applied=True,
                          note='underside_census.py: worst view with the skirt under the cap',
                          **legacy),
        'crop': dict(value=list(extract.MAP_CROP[m]) if m in extract.MAP_CROP else None,
                     applied=True, note=s.get('crop_source', 'extract.MAP_CROP (rows, offset below the first lit row)'),
                     **legacy),
        'props_dropped': dict(value=[list(t) for t in extract.PROPS_DROPPED.get(m, [])],
                              applied=True, note='extract.PROPS_DROPPED', **legacy),
        'orientations': dict(value=[0, 1, 2, 3], applied=True,
                             note='all four views ship', **legacy),
        'water': dict(value=s['water'], applied=True, note=s['water_source'],
                      **dict(legacy, author='approved art')),
        'water_tone': dict(value='dark', applied=True, note='the shipped water: texture split '
                           'light/dark at its median, slow white glints (water-and-falls.md)',
                           **dict(legacy, author='approved art')),
    }
    units = []
    if m == 56:
        for u in json.loads((FFT / 'manifest/opening-units.json').read_text())['units']:
            units.append(dict(name=u.get('name', ''), gfx=u['gfx'], x=u['x'], z=u['z'],
                              face=u['face'], team=1 if u['team'] == 1 else 0))
    elif m == 22:
        import re
        body = re.search(r'unit_defs\[NUNIT\] = \{(.*?)\n\};', (FFT / 'battle.h').read_text(), re.S)[1]
        for row in re.findall(r'\{ (UG_\w+), ([^{]*)\{', body):
            v = [int(t, 0) for t in row[1].replace(' ', '').strip(',').split(',')]
            units.append(dict(name=row[0][3:].title(), gfx=0 if row[0] == 'UG_RAMZA' else 2,
                              x=v[6], z=v[7], face=v[8], team=1 if v[9] == 1 else 0))
    return dict(schema=SCHEMA, map=m, name=s['name'], role=s['role'], decisions=dec,
                annotations=[], units=units, created=now())


def record(m):
    p = record_path(m)
    if not p.exists():
        return seed(m)
    rec = json.loads(p.read_text())
    fresh = seed(m)['decisions']                 # what the extractor applies today (v0)
    for k in DECISIONS:
        if k not in rec['decisions']:            # a decision added after the record was made
            rec['decisions'][k] = fresh[k]
        rec['decisions'][k]['applied'] = rec['decisions'][k].get('value') == fresh[k]['value']
    return rec


def save(rec):
    RECORDS.mkdir(parents=True, exist_ok=True)
    tmp = record_path(rec['map']).with_suffix('.tmp')
    tmp.write_text(json.dumps(rec, indent=1, ensure_ascii=False) + '\n')
    tmp.replace(record_path(rec['map']))


def annotate(m, view, x, y, text, kind='fix', author='user'):
    """A note pinned on a panel point ('ps1:2', 'ti:0'): to Claude, a task; to the user, a
    question or a proposal. The tile under the point is kept too."""
    with _lock:
        rec = record(m)
        n = 1 + max([a['id'] for a in rec['annotations']] + [0])
        kind_, rot = view.split(':')
        a = dict(id=n, view=view, x=x, y=y, tile=None, kind=kind, text=text, state='open',
                 author=author, at=now(), replies=[])
        rec['annotations'].append(a)
    try:
        a['tile'] = tile_at(m, int(rot), x, y)
    except Exception:
        pass
    with _lock:
        save(rec)
    event('annotation', map=m, id=n, author=author, text=text)
    return a


def reply(m, n, text, author='claude', state=None):
    """A reply moves the note along: Claude's makes it 'answered' (the user's turn), the
    user's re-opens it (Claude's turn); 'done' closes it either way."""
    if text and not state:
        state = 'answered' if author != 'user' else 'open'
    with _lock:
        rec = record(m)
        a = next(a for a in rec['annotations'] if a['id'] == n)
        if text:
            a['replies'].append(dict(author=author, text=text, at=now()))
        if state:
            a['state'] = state
        save(rec)
    event('reply', map=m, id=n, author=author, state=state, text=text)
    return a


DECISIONS = {
    'underside': ('keep', 'drop'),
    'orientations': None,          # a list of kept views
    'water': ('still', 'rapid', 'falls', 'static', 'none'),   # calm, twice as fast, ropes, frozen, none
    'water_tone': ('dark', 'light'),     # the shipped dark water, or lit (white / light grey, glints XOR)
    'crop': None, 'props_dropped': None,
}


def decide(m, key, value, author='user', state=None, note=''):
    """A change of decision. Claude's land as 'proposed'; the user's as 'approved' unless
    they lock it. A locked decision is never changed by a proposal."""
    if key not in DECISIONS:
        raise ValueError('unknown decision %r (one of %s)' % (key, ', '.join(DECISIONS)))
    allowed = DECISIONS[key]
    if allowed and value not in allowed:
        raise ValueError('%s: %r not in %s' % (key, value, allowed))
    with _lock:
        rec = record(m)
        cur = rec['decisions'].get(key, {})
        if cur.get('state') == 'locked' and author != 'user':
            raise ValueError('%s is locked by the user' % key)
        state = state or ('proposed' if author != 'user' else 'approved')
        prev = {k: cur.get(k) for k in ('value', 'state', 'author', 'at', 'applied', 'note')}
        rec['decisions'][key] = dict(value=value, state=state, author=author, at=now(), note=note,
                                     applied=value == seed(m)['decisions'][key]['value'],
                                     previous=prev)
        save(rec)
    event('decision', map=m, key=key, value=value, state=state, author=author)
    return rec['decisions'][key]


def set_state(m, key, state, author='user'):
    with _lock:
        rec = record(m)
        d = rec['decisions'][key]
        if state == 'rejected':
            prev = d.get('previous') or {}
            rec['decisions'][key] = dict(value=prev.get('value'), state=prev.get('state') or 'approved',
                                         author=prev.get('author'), at=prev.get('at') or now(),
                                         note=prev.get('note') or '', applied=prev.get('applied', False))
        else:
            d['state'] = state
            d['at'] = now()
        save(rec)
    event('decision-state', map=m, key=key, state=state, author=author)


def set_units(m, units, author='user'):
    with _lock:
        rec = record(m)
        rec['units'] = units
        save(rec)
    event('units', map=m, author=author, count=len(units))


# ---------------------------------------------------------------- the verdict

def golden():
    try:
        return json.loads((FFT / 'manifest/golden.json').read_text())['files']
    except (FileNotFoundError, KeyError):
        return {}


def verdict(m):
    """The traffic light and the problems behind it, each with what can be done.
    green: fits with room; orange: fits with a risk, a concession or a doubt; red: does not fit."""
    rec = record(m)
    views = [shipped_view(m, r) for r in range(4)]
    gold = golden()
    probs = []

    def add(level, code, text, actions=(), **data):
        probs.append(dict(level=level, code=code, text=text, actions=list(actions), **data))

    depths = [v['depth'] for v in views]
    worst = max(range(4), key=lambda r: depths[r])
    spare = DEPTH_MAX - depths[worst]
    if spare < 0:
        add('red', 'depth-over', 'Vue %d : profondeur %d octets, %d de trop pour la RAM (plafond %d).'
            % (worst, depths[worst], -spare, DEPTH_MAX),
            [dict(label='Mesurer sans underside', do='measure', underside='drop'),
             dict(label='Recadrer (crop_review.py)', do='note'),
             dict(label='Retirer le moins de props (cosmetic_prop_review.py --minimal)', do='note')],
            view=worst)
    elif spare < TIGHT:
        add('orange', 'depth-tight', 'Vue %d : %d octets de marge seulement sur %d. Tout changement de '
            'cadrage, de props ou d\'underside doit être remesuré avant de livrer.'
            % (worst, spare, DEPTH_MAX),
            [dict(label='Mesurer sans underside', do='measure', underside='drop')]
            if rec['decisions']['underside']['value'] == 'keep' else
            [dict(label='Mesurer avec underside', do='measure', underside='keep')], view=worst)
    cur = rec['decisions']['underside']['value']
    for name, ms_ in sorted(rec.get('measures', {}).items()):
        alt = name.split('=')[1]
        if alt == cur:
            continue
        add('info', 'measured', '%s l\'underside : pire vue %d octets, marge %d (au lieu de %d). Mesuré le %s.'
            % ('Avec' if alt == 'keep' else 'Sans', ms_['worst'], ms_['spare'], spare, ms_['at'][:10]),
            [dict(label='Choisir underside = %s' % alt, do='decide', key='underside', value=alt)]
            if ms_['spare'] >= 0 else [])
    for r, v in enumerate(views):
        if v['rows'] > SC_HMAX:
            add('red', 'rows-over', 'Vue %d : %d lignes de scène, plus que SC_HMAX %d.' % (r, v['rows'], SC_HMAX))
        g = gold.get(v['path'])
        if g is None:
            add('orange', 'golden-missing', 'Vue %d : %s absent du golden.' % (r, v['path']))
        elif g['sha256'] != v['sha256']:
            add('orange', 'golden-differs', 'Vue %d : la banque diffère du golden (%d octets contre %d) : '
                'export à réenregistrer ou extracteur changé.' % (r, v['bytes'], g['bytes']),
                [dict(label='Lancer make from-iso', do='note')], view=r)
    d = rec['decisions']
    water = water_tiles(m)
    if water and d.get('water', {}).get('value') in (None, 'none'):
        add('orange', 'water-open', '%d cases d\'eau sans verdict (eau calme, cascade, rien).' % water,
            [dict(label='Eau calme', do='decide', key='water', value='still'),
             dict(label='Cascade', do='decide', key='water', value='falls')])
    for key, dd in d.items():
        if dd.get('state') == 'proposed':
            add('orange', 'proposed', 'Décision « %s » proposée par %s : %s.' % (key, dd.get('author'), dd.get('value')),
                [dict(label='Approuver', do='state', key=key, state='approved'),
                 dict(label='Rejeter', do='state', key=key, state='rejected')], key=key)
        elif not dd.get('applied', True):
            add('orange', 'not-applied', 'Décision « %s » = %s approuvée mais pas encore appliquée par '
                'l\'extracteur (v0 : le Studio enregistre, l\'export ne la lit pas encore).' % (key, dd.get('value')), key=key)
    for text in SHIPPED[m].get('concessions', []):
        add('orange', 'concession', 'Concession : ' + text)
    if d['underside']['value'] == 'drop':
        add('orange', 'concession', 'Concession : sans underside, le terrain flotte sur le fond blanc.')
    if d['props_dropped']['value']:
        add('orange', 'concession', 'Concession : décor retiré sur %s.' % d['props_dropped']['value'])
    if d['crop']['value']:
        add('orange', 'concession', 'Concession : recadrée à %d lignes (décalage %d).' % tuple(d['crop']['value']))
    opened = [a for a in rec['annotations'] if a['state'] == 'open']
    if opened:
        add('orange', 'notes-open', '%d note(s) en attente de Claude : %s.'
            % (len(opened), ', '.join('#%d' % a['id'] for a in opened)))
    answered = [a for a in rec['annotations'] if a['state'] == 'answered']
    if answered:
        add('info', 'notes-answered', '%d réponse(s) de Claude à lire : %s.'
            % (len(answered), ', '.join('#%d' % a['id'] for a in answered)))
    level = max([LIGHTS.index(p['level']) for p in probs if p['level'] in LIGHTS] + [0])
    return dict(map=m, name=rec['name'], light=LIGHTS[level], problems=probs,
                result=result(LIGHTS[level], probs, spare),
                depth=depths, depth_max=DEPTH_MAX, spare=spare, worst_view=worst,
                rows=[v['rows'] for v in views], bytes=[v['bytes'] for v in views],
                archive=sum(v['bytes'] for v in views), water_tiles=water,
                width=views[0]['width'])


def result(light, probs, spare):
    """The one line the user reads first: green = everything passes on this version, orange =
    it passes with these risks or concessions, red = we must act."""
    head = {'green': 'Tout passe sur cette version (marge %d octets).' % spare,
            'orange': 'Ça passe, avec ces risques ou concessions :',
            'red': 'Il faut agir :'}[light]
    return dict(light=light, headline=head,
                items=[p['text'] for p in probs if p['level'] == light])


# ---------------------------------------------------------------- the inventory

# What the map reviews already wrote down (fft-map-extraction, c2-pipeline.md and
# water-and-falls.md), kept with the map so the inventory says it at a glance.
KNOWN = {
    5: [('orange', 'Roof of Riovanes : la plus serrée après Bethla (marge 24 à 56 octets).')],
    9: [('orange', 'Trois cascades sur des faces latérales (palettes 5 et 7), cinématique : vue 2 seule.')],
    16: [('orange', 'Recadrée 176 lignes : rien de perdu.')],
    26: [('orange', 'Recadrée 195 lignes : rien de perdu.')],
    32: [('orange', 'Recadrée 194 lignes : 26 lignes de tête perdues (dont 14 inhérentes). Sans underside.')],
    62: [('orange', 'Recadrée 180 lignes : seulement la voûte vide au-dessus de la salle.')],
    67: [('orange', 'Plafond relevé de 32 octets pour elle : tient à 0 octet. Perd 2 lignes de sol si on '
                    'revient au plafond d\'avant.')],
    72: [('orange', 'Fovoham : sans underside (19 480 avec), le terrain flotte.')],
    74: [('orange', 'Sweegy : son plus grand arbre retiré (le seul prop retiré du jeu), sans underside.')],
    83: [('orange', 'Zirekile : sans underside (19 688 avec) ; vraie cascade (cases 0x2D, animation de texture 10 images) ; vues 0 et 1 '
                    'regardent la falaise d\'en bas : orientations à arbitrer ; 44 lignes de tête au-delà '
                    'de la marge caméra (inhérent).')],
    88: [('orange', 'Recadrée 198 lignes : 6 lignes de tête perdues.')],
    100: [('orange', 'Recadrée 164 lignes : 16 lignes de tête perdues.')],
}


def _census():
    """The shipped-decision depth of every map (depth_budget.py) and, when the log is there,
    its depth with the underside kept (underside_census.py). Local files, not in git."""
    out = {}
    budget = FFT / 'campaign/x/depth-budget/all-maps.json'
    if not budget.exists():
        return None
    b = json.loads(budget.read_text())
    for k, r in b['maps'].items():
        out[int(k)] = dict(name=r['name'], depth=r['worst'], rows=r['sc_h'], fits=r['fits'],
                           optional=b.get('optional_skipped', {}).get(k))
    log = FFT / 'campaign/x/underside-review/census.log'
    if log.exists():
        import re
        for line in log.read_text().splitlines():
            g = re.match(r'\s*(\d+) .*shipped\s+(\d+)\s+underside\s+(\d+)', line)
            if g and int(g[1]) in out:
                out[int(g[1])]['with_underside'] = int(g[3])
    return out


def inventory():
    """Every map of the depth census with a light: the problem maps at a glance, before they
    are ripped. Red: over a limit with the shipped decisions; orange: fits with a concession
    (crop, props, no underside, thin margin) or a known doubt (falls, orientations)."""
    census = _census()
    if census is None:
        return dict(error='inventaire absent : lancer tools/depth_budget.py --out '
                          'campaign/x/depth-budget/all-maps.json (puis underside_census.py)', maps=[])
    rows = []
    for m, c in sorted(census.items()):
        items = []
        spare = DEPTH_MAX - c['depth']
        if not c['fits'] or spare < 0:
            items.append(('red', 'Ne tient pas : %d octets, %d de trop.' % (c['depth'], -spare)
                          + (' Map optionnelle (%s), hors du rip principal.' % c['optional'] if c['optional'] else '')))
        elif spare < TIGHT:
            items.append(('orange', 'Marge %d octets seulement.' % spare))
        if m in extract.MAP_CROP and m not in KNOWN:
            items.append(('orange', 'Recadrée : %d lignes.' % extract.MAP_CROP[m][0]))
        if m not in extract.KEEP_UNDERSIDE and c.get('with_underside', 0) > DEPTH_MAX and m not in KNOWN:
            items.append(('orange', 'Sans underside (%d avec) : le terrain flotte.' % c['with_underside']))
        items += KNOWN.get(m, [])
        light = max([LIGHTS.index(l) for l, _ in items] + [0])
        rows.append(dict(map=m, name=c['name'], light=LIGHTS[light], spare=spare, rows=c['rows'],
                         ripped=m in SHIPPED, optional=c['optional'],
                         items=[dict(level=l, text=x) for l, x in items]))
    count = {l: sum(r['light'] == l for r in rows) for l in LIGHTS}
    return dict(maps=rows, count=count)


def maps():
    out = []
    for m in SHIPPED:
        try:
            v = verdict(m)
            out.append(dict(map=m, name=v['name'], light=v['light'], spare=v['spare'],
                            problems=sum(p['level'] in LIGHTS for p in v['problems']),
                            open_notes=sum(a['state'] == 'open' for a in record(m)['annotations'])))
        except Exception as e:                      # a missing bank is a red, not a crash
            out.append(dict(map=m, name=SHIPPED[m]['name'], light='red', error=str(e)))
    return out


# ---------------------------------------------------------------- the check

def check(m, threshold=.99):
    """What must hold before the Studio's pictures are trusted: the record agrees with the
    extractor's constants, each view's source coverage matches the shipped bank's depth
    masks (handedness and window), every bank equals the golden."""
    rec = record(m)
    seeded = seed(m)['decisions']
    errors = []
    for key in ('underside', 'crop', 'props_dropped'):
        if rec['decisions'][key].get('applied') and rec['decisions'][key]['value'] != seeded[key]['value']:
            errors.append('%s: record %r, extract.py %r' % (key, rec['decisions'][key]['value'], seeded[key]['value']))
    gold = golden()
    lines = []
    for rot in range(4):
        v = shipped_view(m, rot)
        src = source_view(m, rot)
        cov = src['cover'][window(m, rot, v['rows'])][:, :v['width']]
        match = float((cov == v['cover']).mean())
        g = gold.get(v['path'], {})
        lines.append('view %d: %s %d rows, depth %d, coverage match %.4f, golden %s'
                     % (rot, v['tag'], v['rows'], v['depth'], match,
                        'same' if g.get('sha256') == v['sha256'] else 'DIFFERS'))
        if match < threshold:
            errors.append('view %d coverage match %.4f < %.2f (mirror or window?)' % (rot, match, threshold))
        if g.get('sha256') != v['sha256']:
            errors.append('view %d: %s differs from golden' % (rot, v['path']))
    return lines, errors
