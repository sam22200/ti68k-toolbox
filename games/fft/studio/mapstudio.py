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
preview units. Any of the 109 maps opens: a shipped map's TI side is its bank, any other's is
the preview of its decisions (studio/look.py, the shipped C2 recipe as a function). P1.1:
the extractor reads the geometry decisions from the record (extract.decision); a seed
mirrors extract.py's legacy constants, so a map without a record ships as before.
"""
import contextlib
import contextvars
import hashlib
import json
import os
import re
import struct
import subprocess
import sys
import threading
from pathlib import Path

import numpy as np

FFT = Path(__file__).resolve().parents[1]
ROOT = FFT.parents[1]
sys.path.insert(0, str(FFT / 'tools'))
sys.path.append(str(Path(__file__).resolve().parent))
import core                # noqa: E402
import decision_rule       # noqa: E402
import extract             # noqa: E402
import map_budget          # noqa: E402

DISC = os.environ.get('FFT_DISC', str(ROOT / 'roms/ps1/Final Fantasy Tactics (USA)'
                                      / 'Final Fantasy Tactics (USA).cue'))
RECORDS = FFT / 'manifest/maps'
WORK = FFT / 'x/studio'
EVENTS = WORK / 'events.jsonl'
# FFT_STUDIO_SANDBOX=DIR: records, rip progress and the event log under DIR (copied from the
# real ones on first use), for QA that must not touch the committed records. The extractor
# follows, so an apply in the sandbox reads the sandbox's decisions.
SANDBOX = os.environ.get('FFT_STUDIO_SANDBOX')
if SANDBOX:
    import shutil
    _real = RECORDS
    RECORDS = Path(SANDBOX) / 'maps'
    WORK = Path(SANDBOX) / 'work'
    EVENTS = WORK / 'events.jsonl'
    if not RECORDS.exists():
        RECORDS.mkdir(parents=True)
        for f in _real.glob('[0-9][0-9][0-9].json'):
            shutil.copy(f, RECORDS / f.name)
        if (_real / 'progress.json').exists():
            shutil.copy(_real / 'progress.json', RECORDS / 'progress.json')
        if (_real.parent / 'ledger.jsonl').exists():           # the decision ledger, read and written there
            shutil.copy(_real.parent / 'ledger.jsonl', Path(SANDBOX) / 'ledger.jsonl')
    extract.RECORDS = str(RECORDS)
SCHEMA = 'FFT_STUDIO_MAP_1'
DEPTH_MAX = map_budget.DEPTH_MAX           # core_limits.h FFT_CORE_DEPTH_MAX, a RAM cap
SC_HMAX = map_budget.SC_HMAX               # chapters.h
TIGHT = 512                                # under this many spare depth bytes: orange
RC_RA = 327146 / 448281                    # a view by columns over the same by rows, twelve maps
                                           # (PACK1_INVENTORY.md section 9): sizes recorded before 2026-12-23
GREYS = np.array([255, 170, 85, 0], np.uint8)

# The maps that ship today: their banks, the window the bank keeps (first rendered row) and
# where their decisions come from. Pack I's other maps join as they are ripped (P4).
SHIPPED = {
    56: dict(name='Orbonne Monastery', banks='opening/data/ffov{}.bin', top=0, rows=192,
             role='battle (opening, ENTD 387)', entd=0x183, water='still', water_palettes=[5],
             water_source='opening_assets.py: still water, palette 5 asserted',
             concessions=['Recadrée aux 192 premières lignes : les tours décoratives du haut sont '
                          'coupées, tout le terrain jouable est là (opening_assets.py).'],
             crop_source='opening_assets.py: the first 192 rows of its MAXH-10 views; the '
                         'decorative towers above are cut, the walkable terrain is whole'),
    22: dict(name='Magic City Gariland', banks='campaign/data/ffgv{}.bin', top=16, rows=202,
             role='battle (Gariland, ENTD 388)', entd=0x184, water='still',
             water_source='canal tiles (surface 0x0E); slow glints shipped'),
}
WATER = extract.STILL_WATER + extract.FALLS   # every wet surface: marshes, water plants and falls too
LIGHTS = ('green', 'orange', 'red')
LIGHT_FR = dict(green='VERT', orange='ORANGE', red='ROUGE')
_lock = threading.Lock()      # records and the event log
# ledger.prepare: the proposals' values in force (a build and trial of what Claude proposes,
# apart from the approved build); everywhere else a proposal changes nothing until approved
PROPOSED = contextvars.ContextVar('proposed_in_force', default=False)
_render = threading.RLock()   # extract.py's module globals (MAP, SOURCE_CAMERA, KEEP_UNDERSIDE)


now = core.now


def event(kind, **fields):
    """Every change is an event: the web client polls the stamp, Claude reads the log."""
    with _lock:
        core.event(EVENTS, 'maps', kind, **fields)


def stamp():
    return core.stamp(EVENTS)


# ---------------------------------------------------------------- the scene maps
# A map only the story's scenes use opens here like any other (the user, 2026-12-24:
# « J'aimerais pouvoir ripper la map / vue de la scène »): shown cut as its scenes show it, on
# their view(s). The look set here is the scenes' own (scenestudio.scene_picture).

SCENES_BY = 'Studio scènes'        # the author of a decision that follows the scenes' records


def scene_trim(m):
    """The cut (and the objects taken out) of the first scene on scene map m, None otherwise."""
    import scenestudio
    return scenestudio.map_scenes(m)[1]


def scene_views(m):
    """The views the scenes on scene map m are seen from, [] for a map fought on."""
    import scenestudio
    return scenestudio.map_scenes(m)[0]


extract.SCENE_TRIM = scene_trim


# ---------------------------------------------------------------- disc and geometry

_disc = None
_geo = {}


def disc():
    global _disc
    if _disc is None:
        _disc = extract.disc_files(DISC)
    return _disc


def geometry(m):
    """mesh, size, texture and palette of map m, and its polygon set under the geometry
    decisions in force (re-made when one of them changes)."""
    k = (m, json.dumps([extract.decision(m, 'underside'), extract.decision(m, 'props_dropped'),
                        extract.decision(m, 'trim')]))
    if k not in _geo:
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
            trim = extract.decision(m, 'trim') or {}

            def gone(polys, keys):              # a scene's objects taken out (scene_picture.render)
                import scene_picture
                return {i for o in scene_picture.furniture(polys, tex, pal, extract.terrain(mesh, nx, nz)[1], nx, nz)
                        if o['key'] in keys for i in o['polys']} if keys else set()
            if trim.get('remove'):
                out = gone(polys, trim['remove'])
                polys = [q for i, q in enumerate(polys) if i not in out]
            p = struct.unpack_from('<I', mesh, 0x68)[0]
            cells = [mesh[p + 2 + 8 * i:p + 10 + 8 * i] for i in range(nx * nz)]
            # The canvas: the game's own (extract.frame: every view whole, the underside
            # included; Mandalia used to lose its front corner, user 2026-12-09)
            oy, sc_h = extract.frame(mesh, nx, nz, maxh, m)
            # a scene map: what each view loses (what all its scenes cut and take out) and the
            # part of the picture they show, on this canvas
            cut, shown = {}, {}
            for rot, scenes in (trim.get('views') or {}).items():
                import scene_picture
                drops, boxes = [], []
                for c in scenes:
                    drop = extract.trimmed(polys, nx, nz, c)
                    keep = [i for i in range(len(polys)) if i not in drop]
                    drop |= {keep[i] for i in gone([polys[i] for i in keep], (c or {}).get('remove'))}
                    drops.append(drop)
                    if (c or {}).get('frame'):
                        x, y, w, h = c['frame']
                        y += oy - scene_picture.canvas_rows([q for i, q in enumerate(polys) if i not in drop], rot, nx, nz)[0]
                        boxes.append((x - SHOWN_EDGE, y - SHOWN_EDGE, x + w + SHOWN_EDGE, y + h + SHOWN_EDGE))
                cut[rot] = set.intersection(*drops)
                if len(boxes) == len(scenes):
                    b = np.array(boxes)
                    shown[rot] = tuple(int(v) for v in (*np.maximum(b[:, :2].min(0), 0), *b[:, 2:].max(0)))
        _geo[k] = dict(mesh=mesh, nx=nx, nz=nz, maxh=maxh, tex=tex, pal=pal, polys=polys, parts=extract.still_parts(mesh, m),
                       cells=cells, sc_h=sc_h, oy=oy, cut=cut, shown=shown)
    return _geo[k]


SHOWN_EDGE = 8          # pixels kept around what a scene map's scenes show


def view_polys(g, rot):
    """The polygons view rot draws, at their indices in g['polys']: what its scenes cut is
    shrunk to a point, which extract.render skips."""
    cut = g['cut'].get(rot)
    return [(q[0] * 0, *q[1:]) if i in cut else q for i, q in enumerate(g['polys'])] if cut else g['polys']


def unshown(g, rot, k=1, source=True):
    """The mask, k samples a pixel, of what no scene of view rot shows; None: all is shown.
    source False: base()'s mirrored canvas."""
    if rot not in g['shown']:
        return None
    x0, y0, x1, y1 = (v * k for v in g['shown'][rot])
    out = np.ones((g['sc_h'] * k, extract.SC_W * k), bool)
    out[y0:y1, x0:x1] = False
    return out if source else np.fliplr(out)


@contextlib.contextmanager
def canvas(g, source_camera=False):
    """extract.render()'s module globals for map g's canvas: its own SC_OY (geometry()), the
    TI's handedness or the source camera's; restored after, under the render lock."""
    with _render:
        saved = extract.SOURCE_CAMERA, extract.SC_OY
        extract.SOURCE_CAMERA, extract.SC_OY = source_camera, g['oy']
        try:
            yield
        finally:
            extract.SOURCE_CAMERA, extract.SC_OY = saved


def tile(m, x, z):
    """A tile's standing height (height units, slope midpoint), walkability and water."""
    g = geometry(m)
    b = g['cells'][z * g['nx'] + x]
    st = b[3] & 0x1F
    c = extract.corners(b[2], st, b[4] if st else 0)
    return dict(h=sum(c) / 4, walk=0 if b[6] & 1 else 2 if b[6] & 2 else 1,
                water=(b[0] & 0x3F) in WATER)


def water_tiles(m):
    g = geometry(m)
    return sum((b[0] & 0x3F) in WATER for b in g['cells'])


def water_seed(m):
    """The water decision a map starts with: still (the battle's slow glints, Igros' and
    Gariland's) as soon as it has a wet tile -- FFT's water is nearly always still (user
    2026-12-09); a map with falls says so in the note, the falls' ropes are a choice."""
    g = geometry(m)
    surf = [b[0] & 0x3F for b in g['cells']]
    wet = sum(s in WATER for s in surf)
    if not wet:
        return 'none', 'no wet tile on the disc'
    falls = sum(s in extract.FALLS for s in surf)
    note = 'seeded: still water on %d wet tiles (marshes and water plants included)' % wet
    pals = water_palettes(m)
    if pals:
        note += ', the disc animates palette%s %s' % ('s' if len(pals) > 1 else '', ', '.join(map(str, pals)))
    if falls:
        note += '; %d waterfall tiles: falls (ropes) to choose (WATERFALL.md)' % falls
    return 'still', note


def water_palettes(m):
    """The palettes the disc cycles (animation table, mode 3/4: water-and-falls.md) whose
    view-0 pixels lie mostly (>= 50 %) on wet tiles: the map's water artwork, sides and
    waterfalls included. Torches and stained glass cycle too, on dry tiles: left out."""
    k = ('wpal', m)
    if k not in _geo:
        import catalog
        import look
        anims = sorted({p for p, mode, _ in catalog.animations(m)['palette'] if mode in (3, 4)})
        out = []
        if anims:
            g = geometry(m)
            wet = np.array([i for i, b in enumerate(g['cells']) if (b[0] & 0x3F) in WATER], int)
            b = look.base(m, 0)
            on = np.isin(b['face'] // 5, wet) & (b['face'] >= 0) & ~b['bg']
            for p in anims:
                sel = (b['pal'] == p) & ~b['bg']
                if sel.any() and (sel & on).sum() * 2 >= sel.sum():
                    out.append(p)
        _geo[k] = out
    return _geo[k]


def info(m):
    """Name, role and first encounter of any map: SHIPPED for the two that ship, else the
    rip catalogue (story battles first, then random fields)."""
    if m in SHIPPED:
        s = SHIPPED[m]
        return dict(name=s['name'], role=s['role'], entd=s['entd'], weather=0, time=0)
    import catalog
    e = next((r for r in catalog.built()['maps'] if r['map'] == m), None)
    if e is None:
        raise ValueError('map %d is not in the catalogue' % m)
    b = (e['battles'] or [None])[0]
    if b:
        role = 'battle (scénario %s, ENTD %s)' % (b['scenario'], b['entd'])
        return dict(name=e['name'], role=role, entd=int(b['entd'], 16) if b.get('entd') else None,
                    weather=b.get('weather', 0), time=b.get('time', 0))
    role = 'random' if e['fields'] else e['kind']
    return dict(name=e['name'], role=role, entd=None, weather=0, time=0)


def top(m):
    import look
    return look.window(m)[0]


# ---------------------------------------------------------------- the shipped TI view

def decode_bank(bank):
    """A shipped RC/RD chapter view (or a bank built before 2026-12-23, RA/RB) -> grey (rows x width, 0..3), coverage mask, the raw
    ragged-depth size (what the engine rebuilds in vbuf: the FFT_CORE_DEPTH_MAX gate)."""
    import band_views
    tag = bank[:2]
    if tag not in (b'RA', b'RB', b'RC', b'RD'):
        raise ValueError('shipped views are LZSA1-banded RC/RD, not %r' % tag)
    rb, (light, dark), depth = band_views.read_view(bank)
    rows = len(light)
    planes = np.frombuffer(extract.unragged_depth(depth, rows, rb), np.uint8).reshape(4, rows, rb)
    cover = (np.unpackbits(planes[1], axis=1) | np.unpackbits(planes[3], axis=1)).astype(bool)
    return dict(grey=np.unpackbits(light, axis=1) + 2 * np.unpackbits(dark, axis=1), cover=cover,
                depth=len(depth), rows=rows, width=8 * rb, tag=tag.decode())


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
    trim = extract.decision(m, 'trim')
    if trim:                                 # a scene map's trim (studio/scenestudio.py)
        key += '|trim' + json.dumps(trim, sort_keys=True)

    def make():
        import cosmetic_prop_review as cpr
        with canvas(g, source_camera=True):
            polys = view_polys(g, rot)
            try:
                if underside is not None:
                    extract.OVERRIDE[(m, 'underside')] = underside
                    polys = extract.shipped_polygons(g['mesh'], g['nx'], g['nz'], m)
                polys = polys + g['parts']
                rgb, _, _ = cpr.colour_view(polys, g['tex'], g['pal'], rot, g['nx'], g['nz'], g['sc_h'])
                _, diag, _ = extract.render(polys, g['tex'], g['pal'], rot, g['nx'], g['nz'], g['sc_h'])
            finally:
                extract.OVERRIDE.pop((m, 'underside'), None)
        K = extract.K
        off = unshown(g, rot, K)
        if off is not None:
            diag[off] = -1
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


def centre_shift(m, rot):
    """How far to slide view rot sideways so the map sits in the middle of its picture
    (TI pixels, + = right): the game anchors every map to the right edge of the 320-pixel
    canvas, so Nelveska's 240 pixels leave 80 white on the left. The clients show it slid
    (user 2026-12-09: a map opens centred); notes keep the picture's own coordinates."""
    cover = source_view(m, rot)['cover'][window(m, rot)]
    cols = np.nonzero(cover.any(0))[0]
    return int((cover.shape[1] - (cols[0] + cols[-1] + 1)) // 2) if len(cols) else 0


def window(m, rot, rows=None):
    """The scene window of view rot (look.window: a shipped map's own, else the crop
    decision or the census's cheapest SC_HMAX window)."""
    import look
    t, n = look.window(m)
    return slice(t, t + (n if rows is None else rows))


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
    if m not in SHIPPED:                      # the preview is the reference: no bank to correct
        return depth_of_variant(m, underside)
    base, var = depth_of_variant(m, None), depth_of_variant(m, underside)
    return [shipped_view(m, r)['depth'] + var[r] - base[r] for r in range(4)]


def depth_of_variant(m, underside):
    """Every view's ragged depth with the underside kept or dropped (None: as shipped), on
    the shipped window, by tools/depth_budget.depth_of's accounting: 4 bytes a row plus four
    planes over each row's even byte span of the two frontmost masks."""
    out = []
    for rot in range(4):
        win = window(m, rot)
        src = source_view(m, rot, underside)
        cov = src['front'][win]
        rows = cov.shape[0]
        # the ragged span of each row (fft.c depth_rows): even bytes around the mask bits
        size = 4 * rows
        for y in range(rows):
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


def _entd(m, e=None):
    """The map's ENTD encounter, 16 records of 40 bytes (BATTLE/ENTDn.ENT)."""
    e = info(m)['entd'] if e is None else e
    if ('entd', e) not in _ps1:
        raw = _read('BATTLE/ENTD%d.ENT' % (e // 0x80 + 1))
        o = (e % 0x80) * 640
        _ps1[('entd', e)] = [raw[o + 40 * s:o + 40 * s + 40] for s in range(16)]
    return _ps1[('entd', e)]


def ps1_look(m, un):
    """(sheet file, SHP file, palette) of one record unit, or None: Orbonne by the opening's
    actor table (opening_assets.CHARS, the gfx the frozen roster carries), Gariland by the
    battle's (units.CHARS, by name); the palette from the encounter's record of the same
    tile (Gariland) or the same sheet (Orbonne, whose units the event script moves). A unit
    seeded from an ENTD carries its own sheet, shape and palette."""
    if un.get('sheet'):
        return un['sheet'], un.get('shp', 'TYPE1'), un.get('pal', 0)
    if m not in (22, 56):
        return None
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
    sy = g['oy'] + (u + w) * 6 - h * 6 - top(m)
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
            try:
                spr = ps1_frame(*look, face & 1)
                op = spr[:, :, 3] > 0
                # a monster sheet (MON.SHP, another layout: fft-assets) decodes as a black
                # blot through the human shape table: show the TI frame instead
                if not op.any() or spr[:, :, :3][op].mean() < 24:
                    look = None
            except Exception:
                look = None
        if look:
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


def ti_view(m, rot, params=None):
    """The TI side of view rot: the look decision's preview (look.view), which for a shipped
    map with its shipped look IS the bank (Gariland's c2 is proven pixel-equal, Orbonne's is
    the 'bank' style)."""
    import look
    return look.view(m, rot, decision(m, 'look') if params is None else params)


def picture(m, kind, rot, units=True, params=None):
    """The PNG-ready array of one panel: kind 'ps1' (source colours, reconstruction), 'ti'
    (the look decision: the shipped bank or the preview of a change) or 'shipped' (the bank
    as shipped), with the record's preview units."""
    src = source_view(m, rot)
    win = window(m, rot)
    diag = src['diag'][win]
    if kind == 'ps1':
        img = src['rgb'][win].copy()
        img[~src['cover'][win]] = 255
        grey = False
    elif kind == 'shipped':
        img = GREYS[shipped_view(m, rot)['grey']]
        grey = True
    else:
        img = GREYS[ti_view(m, rot, params)['grey']]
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


WEATHERS = ('none', 'rain', 'storm', 'strong-storm', 'snow')
WEATHER_OF = {2: 'rain', 3: 'storm', 4: 'strong-storm'}        # ATTACK.OUT byte 3 & 7
# A forced weather's own effect, already coded (user 2026-12-19: "si y'a un effet pluie ou snow
# ou orage forcé, mets-le aussi par défaut dans la map"): the straight rain (rain.inc), the
# slanted storm with its lightning, the fine snow -- what the battle-start draw puts first
# (fxpick.py). The strong storm has no look of its own: it takes the storm's.
FORCED_FX = {'rain': '77', 'storm': '66b', 'strong-storm': '66b', 'snow': '48'}
FORCED_BADGE = {'rain': '🌧', 'storm': '⚡', 'strong-storm': '⚡', 'snow': '❄'}
FORCED_FR = {'rain': 'pluie', 'storm': 'orage', 'strong-storm': 'orage fort', 'snow': 'neige'}
FORCED_PICTO = {'rain': 'W', 'storm': 'O', 'strong-storm': 'O', 'snow': 'N'}   # maps.txt (tds.maps_list)
FORCED_BADGE_3DS = {'🌧': '☂'}  # the console's font (gen-font.py: DejaVu) has no U+1F327
GNS_SET_SNOW = 0x89             # a GNS command record (battle_process_map_gns_record: applied
                                # whatever the state), battle_map_dispatch_gns_resource: SNOW on


def gns_snow(m):
    """True when MAP/MAPnnn.GNS carries a SET_SNOW record: the original then turns the battle's
    weather strength 2-4 into snow (battle_map_get_effective_weather, weather.md). Records are
    20 bytes, the resource type their byte 5."""
    if ('snow', m) not in _ps1:
        try:
            g = _read('MAP/MAP%03d.GNS' % m)
        except KeyError:
            g = b''
        _ps1[('snow', m)] = any(g[i + 5] == GNS_SET_SNOW for i in range(0, len(g) - 19, 20))
    return _ps1[('snow', m)]


def weather_of(strength, snow):
    """The battle's forced weather from the disc: ATTACK.OUT byte 3 & 7 (2 rain, 3 storm, 4
    strong storm, below 2 none), snow when the map's GNS sets SNOW."""
    w = WEATHER_OF.get(strength & 7, 'none')
    return 'snow' if w != 'none' and (snow() if callable(snow) else snow) else w


def forced_weather(m):
    """The weather map m's first battle forces in the original, or 'none'."""
    if m in SHIPPED:
        return 'rain' if m == 56 else 'none'
    return weather_of(info(m).get('weather', 0), lambda: gns_snow(m))


def forced_fx(m, weather=None):
    """The Météo default of a forced weather: its coded effect over the whole map, else []."""
    i = FORCED_FX.get(weather or forced_weather(m))
    return [dict(id=i, zone='all')] if i else []


def entd_units(m, e):
    """Preview units of an ENTD encounter (entd_unit_t): every record with a sprite set, at
    its tile (x 0x19, y 0x1a, facing 0x1b & 3), enemy when its team bits are 1, with the
    original's sheet and palette for the PS1 side."""
    import catalog
    jobs, ident = catalog._enums()
    out = []
    for b in _entd(m, e):
        if not b[0]:
            continue
        name = catalog._label(jobs.get(b[10], 'job %#x' % b[10]) if b[0] >= 0x80
                              else ident.get(b[0], 'unit %#x' % b[0]))
        try:
            sheet = _sheet_file(b)
        except Exception:
            sheet = None
        out.append(dict(name=name, gfx=0 if b[0] == 1 else 2, x=b[0x19], z=b[0x1a], face=b[0x1b] & 3,
                        team=1 if (b[0x18] >> 4 & 3) == 1 else 0, sheet=sheet, shp='TYPE1', pal=b[0x17]))
    return out


def seed(m):
    """A first record from what is already decided: extract.py's legacy constants and the
    frozen rosters for the shipped maps, the C2 default and the disc's weather for the
    others, every decision marked approved by its legacy author."""
    s = SHIPPED.get(m, {})
    meta = info(m)
    legacy = dict(state='approved', author='extract.py', at='2026-11-26')
    art = dict(legacy, author='approved art')
    dec = {
        'underside': dict(value=extract.legacy(m, 'underside'),
                          note='underside_census.py: worst view with the skirt under the cap', **legacy),
        'crop': dict(value=extract.legacy(m, 'crop'),
                     note=s.get('crop_source', 'extract.MAP_CROP (rows, offset below the first lit row)'),
                     **legacy),
        'props_dropped': dict(value=extract.legacy(m, 'props_dropped'),
                              note='extract.PROPS_DROPPED', **legacy),
        'orientations': dict(value=scene_views(m), note='the views its scenes are seen from',
                             **dict(art, author=SCENES_BY)) if scene_views(m) else
                        dict(value=[0, 1, 2, 3], note='all four views ship', **legacy),
        'water': dict(value=s['water'], note=s['water_source'], **art) if s else
                 dict(zip(('value', 'note'), water_seed(m)), **art),
        'water_tone': dict(value='light', note='one flat grey: the water shows only its effects, no PS1 '
                           'texture or scales under them (user 2026-12-18)', **art),
        'look': dict(value={'style': 'bank'} if m == 56 else {},
                     note='Orbonne ships the opening\'s own quantiser (opening_assets)' if m == 56 else
                     'C2, approved 2026-11-23: Gariland\'s recipe (studio/look.py)',
                     **dict(art, author='C2 (2026-11-23)')),
        'weather': dict(value=forced_weather(m),
                        note='ATTACK.OUT byte 3 of its first battle, snow by its GNS SET_SNOW (weather.md)',
                        **dict(legacy, author='disc')),
        'night': dict(value=bool(meta.get('time') == 1), note='ATTACK.OUT byte 4 of its first battle',
                      **dict(legacy, author='disc')),
        'indoor': dict(value=__import__('effects').indoor_guess(meta['name']),
                       note='guessed from its name (effects.INDOOR)', **art),
        'water_pattern': dict(value=None, note='what fx_water carried (effects.pattern_of)', **art),
        'fx_water': dict(value=[], note='no effect: the Eau menu (studio/effects.py)', **art),
        'fx_weather': dict(value=forced_fx(m), note='the forced weather\'s own coded effect (FORCED_FX)'
                           if forced_fx(m) else 'no effect: the Météo menu (studio/effects.py)',
                           **dict(legacy, author='disc') if forced_fx(m) else art),
        'fx_base': dict(value=True, note="the map's glints (fft.c draw_glints) when no water layer replaces them",
                        **art),
    }
    if m in SHIPPED:
        dec['weather']['note'] = 'shipped: rain.inc at Orbonne (scenario byte 2), none at Gariland'
    for d in dec.values():
        d['applied'] = True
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
    elif meta.get('entd') is not None:
        try:
            units = entd_units(m, meta['entd'])
        except Exception:
            units = []
    return dict(schema=SCHEMA, map=m, name=meta['name'], role=meta['role'], decisions=dec,
                annotations=[], units=units, created=now())


_seeds = {}


def seeded(m):
    """seed() is a few disc reads: kept per process."""
    if m not in _seeds:
        _seeds[m] = seed(m)
    return json.loads(json.dumps(_seeds[m]))


def shipped_value(m, key):
    """What the shipped bank was built with (the legacy seed), None for a map not shipped."""
    return seeded(m)['decisions'][key]['value'] if m in SHIPPED else None


def record(m):
    """The map's record, a seed when it has none. Each decision says whether the shipped bank
    has it (`applied`) and whether the last `fft-studio apply` built it (`built`)."""
    p = record_path(m)
    rec = json.loads(p.read_text()) if p.exists() else seeded(m)
    fresh = seeded(m)['decisions']
    built = (rec.get('built') or {}).get('decisions', {})
    for k in DECISIONS:
        if k not in rec['decisions']:            # a decision added after the record was made
            rec['decisions'][k] = fresh[k]
        d = rec['decisions'][k]
        if k in ('water', 'water_tone') and d.get('author') == 'approved art' and (m not in SHIPPED or k == 'water_tone'):
            d.update(value=fresh[k]['value'], note=fresh[k]['note'])   # the seed follows the detection
        if k in ('weather', 'fx_weather') and d.get('author') in ('disc', 'approved art'):
            d.update(value=fresh[k]['value'], note=fresh[k]['note'],   # the disc's forced weather and
                     author=fresh[k]['author'])                        # its effect, until the user picks
        if k == 'orientations' and d.get('author') == SCENES_BY:
            d['value'] = scene_views(m) or [0, 1, 2, 3]      # a scene's view changed in its Studio
        if k == 'water_tone' and d.get('value') not in DECISIONS['water_tone']:   # the texture retired
            d.update(value=fresh[k]['value'], note=fresh[k]['note'])   # (user 2026-12-18: no underlayer)
        d['applied'] = m in SHIPPED and d.get('value') == fresh[k]['value']
        d['built'] = k in built and built[k] == d.get('value')
    return rec


def decision(m, key):
    """The value in force: an approved or locked decision's, a proposal's previous value
    (Claude's proposals change nothing until the user approves them)."""
    d = record(m)['decisions'][key]
    if d.get('state') == 'proposed' and PROPOSED.get():
        v = d.get('value')
    else:
        v = decision_rule.value(d, seeded(m)['decisions'][key]['value'])
    if key in ('fx_water', 'fx_weather') and v:    # a removed effect (29, 29b: 2026-12-18) keeps the
        import effects                             # rest of its set, as the extractor does
        v = [x for x in v if (x['id'] if isinstance(x, dict) else x) in effects.BY_ID[key]]
    if key == 'fx_base' and scales(m):
        return True
    if key == 'water_pattern' and v is None:
        import effects
        return effects.pattern_of(decision(m, 'fx_water'))
    return v


def scales(m):
    """Map m's water is the scales: its glints always play, fx_base False or not (user
    2026-12-27: "sur des écailles il faut toujours qu'il y ait les reflets de base")"""
    return str(decision(m, 'water_tone') or '').startswith('scales')


def save(rec):
    core.write_json(record_path(rec['map']), rec)


SURFACE_NAMES = None


def context(m, view, x, y):
    """What is under a point of a panel, as text Claude can act on without the picture: the
    tile (x, z, height, surface), the face's palette (the material a lighter/darker note
    moves), the PS1 colour and the TI grey there, and the units within two tiles."""
    global SURFACE_NAMES
    if SURFACE_NAMES is None:
        import catalog
        SURFACE_NAMES = catalog.SURFACE
    kind, rot = view.split(':')
    rot = int(rot)
    out = {}
    v = ti_view(m, rot)
    xi, yi = int(x), int(y)
    if 0 <= yi < v['grey'].shape[0] and 0 <= xi < v['grey'].shape[1]:
        out['grey'] = int(v['grey'][yi, xi])
        pal = int(v['pal'][yi, xi])
        out['palette'] = pal if pal >= 0 else None
        src = source_view(m, rot)
        win = window(m, rot)
        rgb = src['rgb'][win][yi, xi]
        out['ps1_rgb'] = '#%02x%02x%02x' % tuple(int(c) for c in rgb) if src['cover'][win][yi, xi] else None
    t = tile_at(m, rot, x, y)
    if t:
        g = geometry(m)
        b = g['cells'][t['z'] * g['nx'] + t['x']]
        tt = tile(m, t['x'], t['z'])
        out['tile'] = [t['x'], t['z']]
        out['height'] = tt['h']
        out['surface'] = SURFACE_NAMES.get(b[0] & 0x3F, '0x%02x' % (b[0] & 0x3F))
        out['units'] = [u['name'] for u in record(m)['units']
                        if abs(u['x'] - t['x']) + abs(u['z'] - t['z']) <= 2]
    return out


def region_context(m, view, pts):
    """What a drawn outline (a lasso on either client) holds: its materials by share (the
    biggest one is what a lighter/darker note moves), the tiles it covers, the units on them."""
    from PIL import Image, ImageDraw
    rot = int(view.split(':')[1])
    v = ti_view(m, rot)
    h, w = v['grey'].shape
    im = Image.new('1', (w, h), 0)
    xy = [(float(x), float(y)) for x, y in pts]
    d = ImageDraw.Draw(im)                   # the stroke is drawn open: what it surrounds, and itself
    d.polygon(xy, fill=1, outline=1)
    d.line(xy, fill=1, width=3)
    mask = np.array(im, bool)
    out = dict(region=True, pixels=int(mask.sum()))
    pal = v['pal'][mask]
    pal = pal[pal >= 0]
    if pal.size:
        ids, n = np.unique(pal, return_counts=True)
        order = np.argsort(-n)
        out['palettes'] = [[int(ids[i]), round(float(n[i]) / pal.size, 2)] for i in order[:5]]
        out['palette'] = int(ids[order[0]])
    ys, xs = np.nonzero(mask)
    step = max(1, len(xs) // 60)
    tiles = set()
    for i in range(0, len(xs), step):
        t = tile_at(m, rot, int(xs[i]), int(ys[i]))
        if t:
            tiles.add((t['x'], t['z']))
    out['tiles'] = sorted([list(t) for t in tiles])[:40]
    out['units'] = [u['name'] for u in record(m)['units'] if (u['x'], u['z']) in tiles]
    return out


def context_text(c):
    if not c:
        return ''
    bits = ['toute la carte'] if c.get('general') else []
    if c.get('region'):
        bits.append('zone de %d case(s)' % len(c.get('tiles', [])))
        if c.get('palettes'):
            bits.append('palettes ' + ', '.join('%d (%d %%)' % (p, round(100 * f)) for p, f in c['palettes'][:3]))
        if c.get('units'):
            bits.append('unités ' + ', '.join(c['units']))
        return ' · '.join(bits)
    if c.get('tile'):
        bits.append('case %d,%d h%g %s' % (c['tile'][0], c['tile'][1], c['height'], c['surface']))
    if c.get('palette') is not None:
        bits.append('palette %d' % c['palette'])
    if 'grey' in c:
        bits.append('gris TI %d' % c['grey'])
    if c.get('ps1_rgb'):
        bits.append('PS1 %s' % c['ps1_rgb'])
    if c.get('units'):
        bits.append('près de ' + ', '.join(c['units']))
    return ' · '.join(bits)


NOTE_KINDS = ('fix', 'question', 'idea', 'darker', 'lighter', 'water', 'keep')
_DARKER = re.compile(r"trop (blanc|blanche|clair|claire|p[aâ]le)|plus (sombre|fonc[ée]|noir|dark)|assombri|fonce[rz]?\b")
_LIGHTER = re.compile(r"trop (sombre|fonc[ée]|noir|noire|dark)|plus (clair|claire|blanc|blanche|l[ée]ger)|[ée]clairci")


def note_kind(text):
    """A spoken or typed note's kind from its words: 'trop blanc' / 'plus sombre' darkens,
    'trop sombre' / 'plus clair' lightens, anything else is a fix (the 3DS has one button)."""
    t = ' '.join(str(text).lower().split())
    d, li = _DARKER.search(t), _LIGHTER.search(t)
    if d and not li:
        return 'darker'
    if li and not d:
        return 'lighter'
    return 'fix'


def annotate(m, view, x, y, text, kind='fix', author='user', region=None):
    """A note pinned on a panel point ('ps1:2', 'ti:0'): to Claude, a task; to the user, a
    question or a proposal. The note keeps its context (tile, material, greys, units).
    x = y = None: a general note, about the whole map as that side shows it (contrast, mood).
    region = [[x, y], ...] (3+ points, image pixels): an outlined area; x, y become its centre
    and the context lists the materials, tiles and units inside.
    Kinds 'darker' / 'lighter' are acted on at once: the material (palette) under the point
    moves one grey step in the look decision, the whole map's brightness one quarter step
    for a general note, and the note says so."""
    if kind not in NOTE_KINDS:
        raise ValueError('note kind %r' % kind)
    if not (view.split(':')[0] in ('ps1', 'ti', 'shipped') and view.split(':')[1] in '0123'):
        raise ValueError('view %r: ps1:N or ti:N' % view)
    if region is not None:
        region = [[int(round(float(p[0]))), int(round(float(p[1])))] for p in region][:64]
        if len(region) < 3:
            raise ValueError('region: at least three points')
        x = int(round(sum(p[0] for p in region) / len(region)))
        y = int(round(sum(p[1] for p in region) / len(region)))
    general = region is None and (x is None or y is None)
    if general:
        x = y = None
        ctx = dict(general=True)
    elif region is not None:
        try:
            ctx = region_context(m, view, region)
        except Exception as e:
            ctx = dict(region=True, error=str(e))
    else:
        try:
            ctx = context(m, view, x, y)
        except Exception as e:
            ctx = dict(error=str(e))
    with _lock:
        rec = record(m)
        n = 1 + max([a['id'] for a in rec['annotations']] + [0])
        a = dict(id=n, view=view, x=x, y=y, tile=dict(x=ctx['tile'][0], z=ctx['tile'][1]) if ctx.get('tile') else None,
                 kind=kind, text=text, state='open', author=author, at=now(), replies=[], context=ctx)
        if region is not None:
            a['region'] = region
        rec['annotations'].append(a)
        save(rec)
    event('annotation', map=m, id=n, author=author, text=text, note=kind)
    if author == 'user':
        import ledger as lg
        lg.safe(lg.write, 'maps', m, 'note', 'note', None, words=text, context=dict(view=view, kind=kind, id=n))
    if kind in ('darker', 'lighter') and general:
        import look
        cur = look.normal(decision(m, 'look'))
        cur['brightness'] = max(-4.0, min(4.0, cur['brightness'] + (-1 if kind == 'darker' else 1)))
        decide(m, 'look', cur, author, note='note #%d: toute la carte %s' % (n, 'plus sombre' if kind == 'darker'
                                                                             else 'plus claire'))
        reply(m, n, 'Toute la carte %s d\'un quart de cran (luminosité %+g, décision look, annulable).'
              % ('assombrie' if kind == 'darker' else 'éclaircie', cur['brightness']), 'studio', 'answered')
        a = next(x for x in record(m)['annotations'] if x['id'] == n)
    elif kind in ('darker', 'lighter') and ctx.get('palette') is not None:
        import look
        cur = look.normal(decision(m, 'look'))
        offs = dict(cur['offsets'])
        k = str(ctx['palette'])
        offs[k] = max(-3, min(3, offs.get(k, 0) + (1 if kind == 'darker' else -1)))
        cur['offsets'] = offs
        decide(m, 'look', cur, author, note='note #%d: palette %s %s' % (n, k, 'plus sombre' if kind == 'darker'
                                                                         else 'plus clair'))
        reply(m, n, 'Palette %s %s d\'un cran (décision look, annulable). Décalage : %+d.'
              % (k, 'assombrie' if kind == 'darker' else 'éclaircie', offs[k]), 'studio', 'answered')
        a = next(x for x in record(m)['annotations'] if x['id'] == n)
    return a


ASKS = ('note', 'notes', 'looks', 'effects')
ASK_FR = dict(note='la note #%s', notes='toutes les notes ouvertes', looks='des looks proposés',
              effects='des effets proposés')


def ask(m, what, note=None, author='user'):
    """A button's request to Claude (user 2026-12-10, "session ouverte"): 'note' (one note,
    its id), 'notes' (every open note of the map), 'looks' (looks proposed for the map, new
    ones replacing those it has: the "↻" button, user 2026-12-10) or 'effects' (five sets of
    water and weather effects within the budget, effects.propose, user 2026-12-11). Nothing runs here: the request waits in the record's `asks`, the open Claude Code
    session watching `fft-studio asks --watch` takes it, on the user's plan. It closes itself
    when Claude answers (reply: its note; the map's last open note: 'notes'; propose: 'looks'
    or 'effects')
    or by `ask_done`. The same request twice while it waits is one."""
    if what not in ASKS:
        raise ValueError('ask %r: one of %s' % (what, ', '.join(ASKS)))
    note = int(note) if what == 'note' else None
    with _lock:
        rec = record(m)
        if note is not None and not any(a['id'] == note for a in rec['annotations']):
            raise ValueError('no note #%d on map %d' % (note, m))
        x, added = core.ask_add(rec.setdefault('asks', []), what, note, author)
        if not added:
            return x
        save(rec)
    event('ask', map=m, id=x['id'], what=what, note=note, author=author)
    return x


def ask_done(m, what=None, note=None, ident=None, author='claude'):
    """Close the waiting requests of map m: by id, or every one of `what` (and `note`).
    Returns how many closed."""
    with _lock:
        rec = record(m)
        n = core.ask_close(rec.get('asks', []), what, note, ident, author)
        if n:
            save(rec)
    if n:
        event('ask-done', map=m, what=what, note=note, id=ident, author=author)
    return n


def asks(pending=True):
    """Every request to Claude over the maps the Studio has: [(map, ask)], oldest first."""
    out = []
    for m in opened():
        for x in record(m).get('asks', []):
            if not pending or x['state'] == 'pending':
                out.append((m, x))
    return sorted(out, key=lambda r: r[1]['at'])


def reply(m, n, text, author='claude', state=None):
    """A reply moves the note along: Claude's makes it 'answered' (the user's turn), the
    user's re-opens it (Claude's turn); 'done' closes it either way. Claude's closes the
    requests about the note, and 'notes' once no note of the map is open."""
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
    if author == 'user' and text:
        import ledger as lg
        lg.safe(lg.write, 'maps', m, 'note', 'reply', None, words=text, context=dict(id=n))
    if author != 'user' or state == 'done':
        ask_done(m, 'note', n, author=author)
        if not any(x['state'] == 'open' for x in record(m)['annotations']):
            ask_done(m, 'notes', author=author)
    return a


DECISIONS = {
    'underside': ('keep', 'drop'),
    'orientations': None,          # a list of kept views
    'water': ('still', 'rapid', 'falls', 'static', 'none'),   # calm, twice as fast, ropes, frozen, none
    'water_tone': ('light', 'dark',        # one flat grey under the water's effects (user 2026-12-18: the
                   'scales-light', 'scales-dark'),   # PS1 texture retired), or the scales, retired the same day
                                       # and back as a choice, never the default (user 2026-12-27, Lenalia)
    'crop': None, 'props_dropped': None,
    'look': None,                  # studio/look.py knobs: style, percentiles, contrast, brightness, offsets
    'weather': WEATHERS,           # the original's forced weather; its effect is fx_weather's default (FORCED_FX)
    'night': (False, True),
    'indoor': (False, True),       # effects.py: an indoor map has no sky (clouds, rain, birds...)
    'water_pattern': (None, 'none', 'mirror', 'mirror-light', 'mirror-dark', 'pebbles', 'depth', 'depth-pebbles'),
                                   # baked into the views (effects.PATTERNS); None: fx_water's own
    'fx_water': None,              # effects.py: the Eau menu, effect ids
    'fx_weather': None,            # effects.py: the Météo menu, {id, zone | tiles}
    'fx_base': (False, True),      # the Eau menu's 'base' (tds.BASE_FX): False ships the map without
                                   # its glints (trial.route: a dry WATER block; user 2026-12-16, Vider),
                                   # but never on the scales (scales())
}
FX = ('fx_water', 'fx_weather')    # not coded on the TI yet: never "not applied"
GEOMETRY = ('underside', 'crop', 'props_dropped')    # what extract.decision() reads (P1.1)


def _valid(m, key, value):
    if key not in DECISIONS:
        raise ValueError('unknown decision %r (one of %s)' % (key, ', '.join(DECISIONS)))
    allowed = DECISIONS[key]
    if allowed and value not in allowed:
        raise ValueError('%s: %r not in %s' % (key, value, allowed))
    if key == 'look':
        import look
        p = look.normal(value)
        if p['style'] == 'bank' and m not in SHIPPED:
            raise ValueError('look: map %d has no shipped bank' % m)
        return {k: v for k, v in p.items() if v != look.DEFAULT[k]}
    if key in FX:
        import effects
        g = geometry(m)
        return effects.valid(key, value, g['nx'], g['nz'])
    if key == 'orientations' and (not value or any(r not in (0, 1, 2, 3) for r in value)):
        raise ValueError('orientations: a non-empty list of 0..3')
    if key == 'crop' and value is not None and (len(value) != 2 or value[0] < 1):
        raise ValueError('crop: [rows, offset] or null')
    if key == 'props_dropped':
        g = geometry(m)
        for t in value:
            if not (0 <= t[0] < g['nx'] and 0 <= t[1] < g['nz']):
                raise ValueError('props_dropped: tile %s outside the %dx%d map' % (t, g['nx'], g['nz']))
    return value


def _snapshot(d):
    return {k: d.get(k) for k in ('value', 'state', 'author', 'at', 'note')}


def decide(m, key, value, author='user', state=None, note='', _history=True, answers=None, ledger=None,
           confidence=None):
    """A change of decision. Claude's land as 'proposed'; the user's as 'approved' unless
    they lock it. A locked decision is never changed by a proposal. Every change is pushed on
    the record's undo stack (`undo` / `redo`). answers: the notes it answers, closed when
    the user approves it (their lassos go, user 2026-12-10). ledger: what the decision
    answers, for the decision ledger ({act, offered, chosen_name}: a duel, an effect set).
    confidence: a proposal's high / medium / low, which batch approval reads (packprep.py)."""
    value = _valid(m, key, value)
    other = None                       # the baked pattern and the effects over it go together
    if author == 'user' and state in (None, 'approved') and key in ('fx_water', 'water_pattern') and value is not None:
        import effects
        old, own = decision(m, 'fx_water') or [], decision(m, 'water_pattern')
        water, pattern = effects.paired(key, value, old, own)
        if key == 'fx_water':
            value, other = water, ('water_pattern', pattern) if pattern != own else None
        else:
            other = ('fx_water', water) if water != old else None
    with _lock:
        rec = record(m)
        cur = rec['decisions'].get(key, {})
        if cur.get('state') == 'locked' and author != 'user':
            raise ValueError('%s is locked by the user' % key)
        state = state or ('proposed' if author != 'user' else 'approved')
        prev = _snapshot(cur)
        rec['decisions'][key] = dict(value=value, state=state, author=author, at=now(), note=note,
                                     previous=decision_rule.previous(cur, prev, state), **(dict(answers=list(answers)) if answers else {}),
                                     **(dict(confidence=confidence) if confidence and state == 'proposed' else {}))
        if _history:
            rec.setdefault('undo', []).append(dict(key=key, before=prev, after=_snapshot(rec['decisions'][key])))
            rec['undo'] = rec['undo'][-50:]
            rec['redo'] = []
        save(rec)
    event('decision', map=m, key=key, value=value, state=state, author=author)
    if author == 'user' and _history:
        import ledger as lg
        lg.safe(lg.map_decided, m, key, value, prev, rec, **(ledger or {}))
    if other:
        decide(m, other[0], other[1], author, note='va avec %s' % key, _history=_history)
    return record(m)['decisions'][key]


def set_state(m, key, state, author='user'):
    with _lock:
        rec = record(m)
        d = rec['decisions'][key]
        before = _snapshot(d)
        if state == 'rejected':
            prev = d.get('previous') or {}
            rec['decisions'][key] = dict(value=prev.get('value'), state=prev.get('state') or 'approved',
                                         author=prev.get('author'), at=prev.get('at') or now(),
                                         note=prev.get('note') or '')
        else:
            d['state'] = state
            d['at'] = now()
        after = _snapshot(rec['decisions'][key])
        rec.setdefault('undo', []).append(dict(key=key, before=before, after=after))
        rec['redo'] = []
        save(rec)
        closes = d.get('answers', []) if state in ('approved', 'locked') else []
    event('decision-state', map=m, key=key, state=state, author=author)
    if author == 'user':
        import ledger as lg
        lg.safe(lg.map_state, m, key, state, before, after)
    for n in closes:                      # the notes this decision answered: done, lassos gone
        reply(m, n, 'Validé (%s).' % key, author, state='done')


def _restore(m, step, which, author):
    with _lock:
        rec = record(m)
        snap = step[which]
        d = dict(snap, previous=_snapshot(rec['decisions'][step['key']]))
        rec['decisions'][step['key']] = d
        (rec.setdefault('redo', []) if which == 'before' else rec.setdefault('undo', [])).append(step)
        save(rec)
    event('undo' if which == 'before' else 'redo', map=m, key=step['key'], value=snap.get('value'),
          author=author)
    if author == 'user':
        import ledger as lg
        lg.safe(lg.map_undo, m, step['key'], snap.get('value'),
                step['after' if which == 'before' else 'before'].get('value'))
    return step


def undo(m, author='user'):
    """The last decision change on this map undone (its value, state and author restored)."""
    with _lock:
        rec = record(m)
        if not rec.get('undo'):
            raise ValueError('nothing to undo on map %d' % m)
        step = rec['undo'].pop()
        save(rec)
    return _restore(m, step, 'before', author)


def redo(m, author='user'):
    with _lock:
        rec = record(m)
        if not rec.get('redo'):
            raise ValueError('nothing to redo on map %d' % m)
        step = rec['redo'].pop()
        save(rec)
    return _restore(m, step, 'after', author)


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
    shipped = m in SHIPPED
    views = [shipped_view(m, r) if shipped else ti_view(m, r) for r in range(4)]
    gold = golden()
    probs = []

    def add(level, code, text, actions=(), **data):
        probs.append(dict(level=level, code=code, text=text, actions=list(actions), **data))

    depths = [v['depth'] for v in views]
    worst = max(range(4), key=lambda r: depths[r])
    # walls almost solid black: turned from the source's light (Mandalia's +x walls 76-86 %;
    # Gariland's worst, approved, 63 %)
    if not shipped:
        import look
        worst_wall = (0.0, 0, '')
        for r, v in enumerate(views):
            if r not in (scene_views(m) or range(4)):      # a scene map: only the views its scenes show
                continue
            t, n = look.window(m)
            face = np.fliplr(look.base(m, r)['face'])[t:t + n]
            for k, side in ((1, '+x'), (2, '-x'), (3, '+z'), (4, '-z')):
                sel = (face >= 0) & (face % 5 == k)
                if sel.sum() > 400:
                    worst_wall = max(worst_wall, (float((v['grey'][sel] == 3).mean()), r, side))
        if worst_wall[0] > .7:
            add('orange', 'shadows-dark', 'Vue %d : les murs %s sont noirs à %d %%, tournés vers l\'ombre. '
                'Look → Ombres + éclaircit les murs seuls.' % (worst_wall[1], worst_wall[2],
                                                               round(100 * worst_wall[0])))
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
    if not shipped:
        add('info', 'preview', 'Pas encore rippée : l\'image TI et la profondeur sont l\'aperçu des décisions '
            '(recette C2 de Gariland, studio/look.py). `fft-studio apply %d` construit les banques.' % m)
    for r, v in enumerate(views):
        if v['rows'] > SC_HMAX:
            add('red', 'rows-over', 'Vue %d : %d lignes de scène, plus que SC_HMAX %d.' % (r, v['rows'], SC_HMAX))
        if not shipped:
            continue
        g = gold.get(v['path'])
        if g is None:
            add('orange', 'golden-missing', 'Vue %d : %s absent du golden.' % (r, v['path']))
        elif g['sha256'] != v['sha256']:
            add('orange', 'golden-differs', 'Vue %d : la banque diffère du golden (%d octets contre %d) : '
                'export à réenregistrer ou extracteur changé.' % (r, v['bytes'], g['bytes']),
                [dict(label='Lancer make from-iso', do='note')], view=r)
    d = rec['decisions']
    water = water_tiles(m)
    if water and d.get('water', {}).get('value') is None:
        add('orange', 'water-open', '%d cases d\'eau sans verdict (eau calme, cascade, rien).' % water,
            [dict(label='Eau calme', do='decide', key='water', value='still'),
             dict(label='Cascade', do='decide', key='water', value='falls')])
    for key, dd in d.items():
        if dd.get('state') == 'proposed':
            add('orange', 'proposed', 'Décision « %s » proposée par %s : %s.' % (key, dd.get('author'), dd.get('value')),
                [dict(label='Approuver', do='state', key=key, state='approved'),
                 dict(label='Rejeter', do='state', key=key, state='rejected')], key=key)
        elif shipped and not dd.get('applied', True) and key not in FX + ('indoor', 'fx_base'):
            how = ('construite par apply le %s (x/studio/build), pas encore livrée : la livraison passe par '
                   'le make de la carte et le guard' % rec['built']['at'][:10]) if dd.get('built') else \
                ('`fft-studio apply %d` la construit' % m)
            add('orange', 'not-applied', 'Décision « %s » = %s approuvée, pas encore dans la banque livrée : %s.'
                % (key, json.dumps(dd.get('value'), ensure_ascii=False), how), key=key)
    w = d.get('weather', {}).get('value')
    if w in FORCED_FX:
        mine = any(str(x.get('id')) == FORCED_FX[w] for x in decision(m, 'fx_weather') or [])
        add('info', 'weather-forced', '%s Météo forcée par le combat d\'origine : %s. Son effet %s est %s.'
            % (FORCED_BADGE[w], FORCED_FR[w], FORCED_FX[w], 'en place dans la Météo (défaut, modifiable)' if mine
               else 'retiré de la Météo ; le tirage de la bataille le met quand même en premier'))
    if d.get('night', {}).get('value'):
        add('orange', 'night-missing', 'Combat de nuit : l\'éclairage de nuit n\'est pas codé (autre état GNS, '
            'autres palettes ; weather.md).')
    fx = None
    if any(decision(m, k) for k in FX):
        import effects
        fx = effects.cost(m, decision(m, 'fx_water'), decision(m, 'fx_weather'),
                          decision(m, 'water') in ('still', 'rapid', 'falls'))
        k = lambda c: '%dk' % round(c / 1000)
        what = ', '.join('%s %s' % (x['name'], k(x['cycles'])) for x in fx['lines'])
        dear = max(fx['lines'], key=lambda x: x['cycles']) if fx['lines'] else None   # none: a water effect
        cut = [dict(label='Retirer %s (%s)' % (dear['name'], k(dear['cycles'])), do='decide', key=dear['menu'],   # on a map
                    value=[x for x in decision(m, dear['menu']) if (x if isinstance(x, str) else x['id']) != dear['id']])] if dear else []   # without water (076)
        if fx['level'] == 'over':
            add('red', 'fx-over', 'Effets eau + météo : ~%s cycles par image en moyenne (%s), plus que les %s libres '
                'en moyenne : tout le combat ralentirait.' % (k(fx['mean']), what, k(fx['mean_free'])), cut)
        elif fx['level'] == 'warning':
            add('orange', 'fx-warning', '⚠ WARNING effets eau + météo : ~%s cycles par image (%s), au-delà des %s '
                'libres au pic du combat : des images sautées pendant les actions.' % (k(fx['total']), what,
                                                                                    k(fx['peak_free'])), cut)
        else:
            add('info', 'fx-cost', 'Effets eau + météo : ~%s cycles par image sur %s libres au pic (%s).'
                % (k(fx['total']), k(fx['peak_free']), what))
        if decision(m, 'water') not in ('still', 'rapid', 'falls') and decision(m, 'fx_water'):
            add('info', 'fx-still', 'Effets d\'eau choisis sur une eau %s : ils ne comptent pas.' % decision(m, 'water'))
        import fxpick
        held = fxpick.parts()
        if held:                         # what the battle copies in (SURFACE_FX.md "Base and parts")
            ids = [x if isinstance(x, str) else x['id'] for k2 in FX for x in decision(m, k2) or []]
            own = {held['fx'][i][0]: held['fx'][i][1] for i in ids if i in held['fx']}
            add('info', 'fx-ti', 'Sur la TI : socle %d o + greffons %d o (%s) copiés au début du combat, '
                'masques en plus ; un effet sans place en RAM est laissé de côté.'
                % (held['base'], sum(own.values()),
                   ', '.join('%s %d o' % (i, held['fx'][i][1]) if i in held['fx'] else '%s cuit' % i for i in ids)))
    for text in SHIPPED.get(m, {}).get('concessions', []):
        add('orange', 'concession', 'Concession : ' + text)
    if d['underside']['value'] == 'drop':
        add('orange', 'concession', 'Concession : sans underside, le terrain flotte sur le fond blanc.')
    if d['props_dropped']['value']:
        tiles = d['props_dropped']['value']
        add('orange', 'concession', 'Concession : décor retiré sur %s %s, pour tenir dans la profondeur '
            '(extract.PROPS_DROPPED).' % ('la case' if len(tiles) == 1 else 'les cases',
                                         ', '.join('(%d, %d)' % tuple(t) for t in tiles)))
    if d['crop']['value']:
        cost = extract.MAP_CROP_COST.get(m) if d['crop']['value'] == list(extract.MAP_CROP.get(m, ())) else None
        add('orange', 'concession', 'Concession : recadrée à %d lignes (décalage %d), pour tenir dans la '
            'profondeur (extract.MAP_CROP)%s.' % (*d['crop']['value'], ' : ' + cost if cost else ''))
    opened = [a for a in rec['annotations'] if a['state'] == 'open']
    if opened:
        add('orange', 'notes-open', '%d note(s) en attente de Claude : %s.'
            % (len(opened), ', '.join('#%d' % a['id'] for a in opened)))
    answered = [a for a in rec['annotations'] if a['state'] == 'answered']
    if answered:
        add('info', 'notes-answered', '%d réponse(s) de Claude à lire : %s.'
            % (len(answered), ', '.join('#%d' % a['id'] for a in answered)))
    if scene_views(m):          # no battle there: neither its depth nor its rows bind, its scenes' own window does
        probs = [p for p in probs if p['code'] in ('proposed', 'notes-open', 'notes-answered', 'shadows-dark')]
        add('info', 'scene-map', 'Carte de scène : le look réglé ici devient celui de ses scènes. Sans réglage, '
            'elles gardent leur image.')
    level = max([LIGHTS.index(p['level']) for p in probs if p['level'] in LIGHTS] + [0])
    built = rec.get('built') or {}
    bytes_ = [v['bytes'] for v in views] if shipped else built.get('bytes')
    old = bool(bytes_) and not shipped and built.get('codec') != 'RC'          # built by rows: scaled
    if old:
        bytes_ = [round(b * RC_RA) for b in bytes_]
    return dict(map=m, name=rec['name'], light=LIGHTS[level], problems=probs,
                result=dict(result(LIGHTS[level], probs, spare), **(dict(headline='Carte de scène, sans combat : '
                            'pas de budget de profondeur.') if scene_views(m) and not level else {})), shipped=shipped,
                depth=depths, depth_max=DEPTH_MAX, spare=spare, worst_view=worst,
                rows=[v['rows'] for v in views], bytes=bytes_,
                archive=sum(bytes_) if bytes_ else None, archive_scaled=old, water_tiles=water,
                width=views[0]['width'], shift=[centre_shift(m, r) for r in range(4)],
                undo=len(rec.get('undo', [])), redo=len(rec.get('redo', [])),
                built=built or None, fx=fx)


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
    js = FFT / 'campaign/x/underside/census.json'     # what underside_census.py writes today
    if js.exists():
        for k, r in json.loads(js.read_text())['maps'].items():
            if int(k) in out and isinstance(r.get('kept', {}).get('depth'), int):
                out[int(k)]['with_underside'] = r['kept']['depth']
    elif log.exists():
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


def opened():
    """The maps the Studio has views for: the shipped ones and every map with a record."""
    have = {int(p.stem) for p in RECORDS.glob('[0-9][0-9][0-9].json')}
    return sorted(set(SHIPPED) | have)


def maps():
    """The maps' list, a row each: the one kept on the disk while nothing it reads changed."""
    return [_kept(m)[0] or keep_row(m) for m in opened()]


# A row is its map's whole verdict, four views read or rendered: 39 s for 25 maps, before
# every map sent to the 3DS (2026-12-27). Kept in WORK/rows/NNN.json with the key of what it
# was made from; the 3DS list takes a stale light (lights) and has it made again beside the
# server (warm_later), never while a map waits.
_ROWS_CODE = [hashlib.sha256(b''.join(p.read_bytes() for p in sorted((FFT / 'studio').glob('*.py'))
                                      if not p.name.startswith('test_'))).hexdigest() + _code_key()]   # as loaded


def _row_key(m):
    """What map m's row is made from: the code, its record, the golden, its shipped banks, the
    scenes' records for a scene map."""
    files = [RECORDS / ('%03d.json' % m), FFT / 'manifest/golden.json']
    if m in SHIPPED:
        files += [FFT / SHIPPED[m]['banks'].format(r) for r in range(4)]
    if scene_views(m):
        files += sorted((FFT / 'manifest/scenes').glob('*.json'))
    h = hashlib.sha256(_ROWS_CODE[0].encode())
    for p in files:
        h.update(p.read_bytes() if p.exists() else b'-')
    return h.hexdigest()


def _kept(m):
    """(map m's row or None when what it was made from changed, the last row known or None)."""
    try:
        d = json.loads((WORK / 'rows' / ('%03d.json' % m)).read_text())
    except (OSError, ValueError):
        return None, None
    return (d['row'] if d['key'] == _row_key(m) else None), d['row']


def keep_row(m):
    """Map m's row, made and kept."""
    key = _row_key(m)                               # before: a change meanwhile leaves it stale
    try:
        v = verdict(m)
        row = dict(map=m, name=v['name'], light=v['light'], spare=v['spare'],
                   problems=sum(p['level'] in LIGHTS for p in v['problems']),
                   open_notes=sum(a['state'] == 'open' for a in record(m)['annotations']))
    except Exception as e:                          # a missing bank is a red, not a crash
        row = dict(map=m, name=info(m)['name'], light='red', error=str(e))
    path = WORK / 'rows' / ('%03d.json' % m)
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name('%s.%d.%d.tmp' % (path.stem, os.getpid(), threading.get_ident()))
    tmp.write_text(json.dumps(dict(key=key, row=row), ensure_ascii=False))
    tmp.replace(path)
    return row


def lights():
    """{map: light} of the rows kept, stale or not, at once; the stale ones made again beside."""
    out, stale = {}, False
    for m in opened():
        fresh, last = _kept(m)
        stale |= fresh is None
        if last:
            out[m] = last['light']
    if stale:
        warm_later()
    return out


WARM = [False, None]          # [the server's: it may start one, the warming process]


def warm_later():
    """warm.py in a process of its own, at the lowest priority: in the server its renders took
    the one Python core from the 3DS sync."""
    with _lock:
        if WARM[0] and (WARM[1] is None or WARM[1].poll() is not None):
            WARM[1] = subprocess.Popen([sys.executable, str(FFT / 'studio/warm.py')])


# ---------------------------------------------------------------- the check

def check(m, threshold=.99):
    """What must hold before the Studio's pictures are trusted: the record agrees with the
    extractor's constants, each view's source coverage matches the shipped bank's depth
    masks (handedness and window), every bank equals the golden."""
    import look
    errors = []
    for key in GEOMETRY:
        mine, theirs, old = decision(m, key), extract.decision(m, key), extract.legacy(m, key)
        if json.dumps(mine) != json.dumps(theirs):
            errors.append('%s: the Studio says %r, extract.decision %r' % (key, mine, theirs))
        if json.dumps(theirs) != json.dumps(old):
            errors.append('%s: the extractor now reads %r, the shipped bank was built with %r: '
                          'rebuild and ship (apply, then the map\'s make and the guard)' % (key, theirs, old))
    gold = golden()
    lines = []
    for rot in range(4):
        v = shipped_view(m, rot)
        src = source_view(m, rot)
        cov = src['cover'][window(m, rot, v['rows'])][:, :v['width']]
        p = look.normal(decision(m, 'look'))
        if p['style'] != 'bank' and p == look.normal(seeded(m)['decisions']['look']['value']):
            same = int((look.view(m, rot, p)['grey'] != v['grey']).sum())
            lines.append('view %d: look %s reproduces the bank: %d pixels differ' % (rot, p['style'], same))
            if same:
                errors.append('view %d: the look engine differs from the bank on %d pixels' % (rot, same))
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


def open_map(m, author='user'):
    """Give a catalogue map its record, so it opens in the Studio's views (seeded from the
    disc: legacy decisions, the C2 look, its first battle's weather and roster)."""
    if record_path(m).exists():
        return record(m)
    rec = record(m)
    with _lock:
        save(rec)
    event('open', map=m, author=author, name=rec['name'])
    return rec
