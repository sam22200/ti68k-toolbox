"""The effects stacked on the real map, drawn by the engine (user 2026-12-14: "quand on empile
les effets il faudrait voir l'effet final empilé sur la vraie carte du jeu", and on leaving
the Effets page "il faut avoir le rendu final aussi").

The REAL calculator draws it (user 2026-12-16: the PC build's preview "marche très rarement",
its wet plane was never cut on Gariland or Orbonne), and on the 3DS the console's own emulator
films it ("via l'émulateur qu'on a déjà codé sur 3DS", no PC round trip per choice):

- Once per map (route(), ~45 s cold, kept while the map's decisions other than its effects
  and the core stay the same): its Studio route (trial.route: views, tiles, descriptor, prefix
  z) packed as a one-battle chapter against the built core, installed and walked on ti3ds-pc
  to the player's first menu; the menu closed, every unit put off the map (vis: x >= MAP_W),
  Design "the map's own set" -- x/fxprev/NNN/ti/ready.t3s. Then the plan: per kept view the
  160x100 windows covering its picture, each one's camera measured, the battle's idle loop.
- A film (tools/ti3ds/src/fxfilm.c, the same code on the PC host and the console): the choice
  written as the descriptor's SURF_FX block straight into the archive (PAD bytes kept for it),
  State.dbg_zone flipped so the layer is set up again from it, the battle frozen on its
  KO-to-loot pause (State.morph_mask: no HUD, no cursor, the camera on unit 0, hidden), the
  windows the choice can draw in filmed one after the other (FRAMES pictures each, one a game
  frame), laid where they stand in the view; elsewhere and on the Studio's own units, its
  picture. The PC asks ti3ds-pc (/fxfilm, the web client and the tests); the console films
  itself from studio/fxprev/NNN/ (plan.txt, ready.t3s: push()).

Square-derived frames and states: x/ only.
"""
import hashlib
import json
import struct
import threading
import time
import urllib.request
from pathlib import Path

import numpy as np

import mapstudio as ms

FFT = Path(__file__).resolve().parent.parent
CAMPAIGN = FFT / 'campaign'
CACHE = FFT / 'x/fxprev'
FRAMES = 60                      # pictures a window: one a game frame (~70 ms on the console: ~4 s loop)
SETTLE = (4, 10)                 # game frames a window waits (the layer set up again), the first one
                                 # more: a turned view composes its scene over ~8 (measured on 77)
PAD = 12288                      # the descriptor's room for SURF_FX (a falls block: 9 KB on Zirekile)
MARGIN = 12                      # a tile counts in a window this far outside it (an effect stands up)
GAP = 1000                       # a band left uncovered gets a window of its own from this many pixels
                                 # (a seam a few pixels wide shows the picture: not worth 64 game frames)
LOCK = threading.Lock()          # one route made at a time
PLAN_VERSION = 4                 # bump when meta.json's plan changes shape


def _tools():
    import sys
    for d in (FFT / 'tools', CAMPAIGN):
        if str(d) not in sys.path:
            sys.path.insert(0, str(d))


def _key(m):
    """What the route depends on: every decision in force but the effects, the units, the
    core the battle runs (a rebuilt engine films again) and the look's code (its views)."""
    import look
    import trial
    rec = ms.record(m)
    d = {k: ms.decision(m, k) for k in rec['decisions'] if k not in ('fx_water', 'fx_weather', 'fx_base')}
    core = hashlib.sha1(trial.CORE.read_bytes()).hexdigest() if trial.CORE.exists() else ''
    return hashlib.sha1(json.dumps([d, rec.get('units'), core, PLAN_VERSION, look._code()], sort_keys=True,
                                   default=str).encode()).hexdigest()[:12]


def _pad(data):
    """The route's descriptor with SURF_FX pointing at PAD empty bytes (no effect: n 0), the
    room a film's block is written into."""
    import trial
    _tools()
    import chapter_desc
    import surface_data
    body, surface = surface_data.detach_descriptor((data / 'ffzd.bin').read_bytes())
    body = bytearray(body)
    at = 4 + 2 * chapter_desc.FIELDS.index('SURF_FX')
    old = struct.unpack_from('>H', body, at)[0]
    if old:
        del body[old:]                   # the block is the descriptor body's last part (trial.descriptor)
    body += bytes(len(body) & 1)
    struct.pack_into('>H', body, at, len(body))
    body += bytes(PAD)
    trial.to_89y(data, 'ffzd', surface_data.attach_descriptor(bytes(body), surface))
    return bytes(body[:16])              # its head: found in the archive by these bytes


def baked(m, water):
    """The pattern a preview of map m with these water effects must have baked, None for the map's
    own: another one only when an effect needs it (effects.NEEDS)."""
    import effects
    own = ms.decision(m, 'water_pattern')
    return next((effects.NEEDS[i][0] for i in water or () if not effects.suits(i, own)), None)


def folder(m, pattern=None):
    """The route's folder; `pattern`: another baked water than the map's (baked), a route of its
    own, build.PATTERN forced while it is made."""
    return CACHE / ('%03d' % m) / ('ti-' + pattern if pattern else 'ti')


def route(m, pattern=None):
    """x/fxprev/NNN/ti: map m's battle on ti3ds-pc ready to film (ready.t3s) and meta.json: the
    descriptor's Flash address, SURF_FX's offset, State's fields, the views and their windows,
    the idle loop."""
    import trial
    import build
    out = folder(m, pattern)
    key = _key(m) + ('-' + pattern if pattern else '')
    with LOCK:
        meta = out / 'meta.json'
        if meta.exists():
            d = json.loads(meta.read_text())
            if d['key'] == key and (out / 'ready.t3s').exists():
                return d
        out.mkdir(parents=True, exist_ok=True)
        for f in out.rglob('*'):
            if f.is_file():
                f.unlink()
        data = out / 'data'
        data.mkdir(exist_ok=True)
        with trial.LOCK:
            build.PATTERN = pattern
            try:
                trial.route(m, data, 'claude', prefix=trial.PREFIX, record=False)
            finally:
                build.PATTERN = None
        head = _pad(data)
        keep = trial.kept(m)
        chapter, _ = trial.package(m, out, keep)
        d = _battle(m, out, chapter, head, keep)
        d['key'] = key
        meta.write_text(json.dumps(d))
        return d


def _battle(m, out, chapter, head, keep):
    """Installed, walked to the battle, then to the player's first menu, closed; the units off
    the map, Design 1 (the map's own set): ready.t3s; then the plan measured on it."""
    import trial
    _tools()
    import chapter_desc
    import ti3ds_fft as t3
    import ti3ds_ram
    installed = out / 'installed.t3s'
    t3.install(str(trial.CORE), str(chapter), installed)
    starts, events, last = ti3ds_ram.walk(installed, ti3ds_ram.battles(json.loads((out / 'trial.json').read_text())),
                                          out, 'fxprev')
    if not starts:
        raise RuntimeError('map %d: the battle never started (%d bytes free, largest block %d) %s'
                           % (m, last['free'], last['max_block'], events[-3:]))
    emu = t3.Emu.start(str(starts[0][0]))
    try:
        flash = emu.mem(0x800000, 0x400000)
        i = flash.find(head)
        if i < 0 or flash.find(head, i + 1) >= 0:
            raise RuntimeError('map %d: the descriptor is not once in the archive' % m)
        surf = struct.unpack_from('>H', flash, i + 4 + 2 * chapter_desc.FIELDS.index('SURF_FX'))[0]
        if emu.find_state() is None:
            raise RuntimeError('map %d: no battle State' % m)
        emu.watch_fft()
        emu.until('banner', 'eq', 0, max=900)
        for _ in range(1200):            # the first menu the PLAYER drives (the AI's turns first)
            if emu.read('mode') == t3.mode('MENU') and emu.read('ai') == t3.ai('OFF'):
                break
            emu.frames(10)
        else:
            raise RuntimeError('map %d: no player menu' % m)
        sc = emu.read('scenery')
        emu.post('/mem?addr=%d' % emu.addr('scenery'), bytes([(sc & 0x1F) | 1 << 5]))   # Design: the map's own
        emu.post('/mem?addr=%d' % emu.addr('fx_opt'), bytes([0]))
        for _ in range(10):              # the menu closed (M_BROWSE): one ESC was lost on 056/022,
            emu.keys('ESC', gap=10)      # the route then filmed an open menu and no effect at all
            emu.frames(10)
            if emu.read('mode') == t3.mode('BROWSE'):
                break
        else:
            raise RuntimeError('map %d: the menu never closed' % m)
        L = emu.L
        for u in range(L['UNITS']):      # off the map: never drawn (fft.c vis), the Studio's own stay
            emu.post('/mem?addr=%d' % (emu.addr('unit') + u * L['Unit'] + L['Unit__x']), b'\xff')
        emu.frames(20)
        emu.save(out / 'ready.t3s')
        d = dict(desc=0x800000 + i, surf=surf, pad=PAD, keep=keep, fields=_fields(emu),
                 idle=_idle(emu), views={})
        for rot in keep:
            d['views'][str(rot)] = _windows(m, rot, emu, d['fields'])
    finally:
        emu.stop()
    for f in [installed] + [s for s, _ in starts]:
        Path(f).unlink(missing_ok=True)
    return d


def _fields(emu):
    """State's address, the fields a film touches, the unit table."""
    L = emu.L
    st = emu.addr('tick') - L['State__tick']
    f = {k: L['State__' + k] for k in ('tick', 'camx', 'rot', 'dbg_zone', 'morph_mask', 'morph_t', 'unit')}
    return dict(state=st, f=f, units=[L['UNITS'], L['Unit'], L['Unit__x'], L['Unit__z'], L['Unit__status_flags']])


def _freeze(emu, F, rot, ax, az):
    """The KO-to-loot pause on unit 0 at tile (ax, az), hidden (airborne), view rot."""
    st, f = F['state'], F['f']
    u = st + f['unit']
    put = lambda a, b: emu.post('/mem?addr=%d' % a, bytes(b))
    put(st + f['rot'], [rot])
    put(u + F['units'][2], [ax]); put(u + F['units'][3], [az])
    fl = emu.mem(u + F['units'][4], 1)[0]
    put(u + F['units'][4], [fl | 128])
    put(st + f['morph_mask'], [0, 1]); put(st + f['morph_t'], [0])


def _camera(emu, F, rot, ax, az):
    """Where the camera settles with the pause's unit on tile (ax, az) of view rot. It eases in
    steps that hold 12 frames (Gariland, 2026-12-18): a value has to hold 24 frames, or a
    measure stops mid-glide (072's hilltop read y 70 or 10 where the camera settles at 4)."""
    _freeze(emu, F, rot, ax, az)
    at = F['state'] + F['f']['camx']
    c0, still = None, 0
    for _ in range(150):
        emu.frames(4)
        emu.post('/mem?addr=%d' % (F['state'] + F['f']['morph_t']), b'\x00')
        c = struct.unpack('>hh', emu.mem(at, 4))
        still = still + 1 if c == c0 else 0
        if still == 6:
            return c
        c0 = c
    raise RuntimeError('the camera never settles (tile %d,%d view %d)' % (ax, az, rot))


def _quantised(m, rot, units=True):
    """The Studio's TI picture of the view, as 0..3 (0 white)."""
    img = ms.picture(m, 'ti', rot, units)
    g = (img if img.ndim == 2 else img[..., 0]).astype(np.int16)
    return np.abs(g[..., None] - np.array([255, 170, 85, 0])).argmin(-1).astype(np.uint8)


def _tiles(m):
    g = ms.geometry(m)
    return g['nx'], g['nz'], [(x, z) for z in range(g['nz']) for x in range(g['nx'])]


def _windows(m, rot, emu, F):
    """The 160x100 windows covering view rot's picture: the camera follows the pause's unit and
    stops at the view's edges, so a grid over the picture's drawn part is asked for -- the tile
    whose projection lies nearest each window's middle -- and each one's camera measured. Then
    a tile for any band left uncovered. Per window the tiles it shows (MARGIN): a film skips
    the windows its choice cannot draw in."""
    pic = _quantised(m, rot)
    h, w = pic.shape
    ys, xs = np.nonzero(pic)
    bx0, bx1, by0, by1 = (xs.min(), xs.max() + 1, ys.min(), ys.max() + 1) if len(xs) else (0, w, 0, h)
    nx, nz, tiles = _tiles(m)
    proj = {t: ms.project(m, rot, t[0] + .5, t[1] + .5, ms.tile(m, *t)['h']) for t in tiles}

    def spread(a0, a1, size, total):
        k = max(1, -(-(a1 - a0) // size))
        hi = min(max(a1 - size, a0), total - size)
        return sorted({int(round(a0 + (hi - a0) * i / max(k - 1, 1))) for i in range(k)})
    out, cover = [], np.zeros((h, w), bool)

    def take(px, py):
        best = None
        for t in sorted(tiles, key=lambda t: (proj[t][0] - px) ** 2 + (proj[t][1] - py) ** 2)[:3]:
            cam = _camera(emu, F, rot, *t)
            d = (cam[0] + 80 - px) ** 2 + (cam[1] + 50 - py) ** 2
            if best is None or d < best[0]:
                best = (d, t, cam)
        _, t, cam = best
        if any(c == list(cam) for _, c in out):
            return
        out.append((list(t), list(cam)))
        cover[max(cam[1], 0):max(cam[1] + 100, 0), max(cam[0], 0):max(cam[0] + 160, 0)] = True
    for y in spread(by0, by1, 100, h):
        for x in spread(bx0, bx1, 160, w):
            take(x + 80, y + 50)
    # what the grid left that a camera can reach (it stops short of the view's edges): aim at
    # its middle, while that uncovers something
    cams = np.array([c for _, c in out])
    rx0, ry0 = max(bx0, cams[:, 0].min()), max(by0, cams[:, 1].min())
    rx1, ry1 = min(bx1, cams[:, 0].max() + 160), min(by1, cams[:, 1].max() + 100)
    for _ in range(4):
        miss = np.argwhere(~cover[ry0:ry1, rx0:rx1])
        if len(miss) < GAP:
            break
        cy, cx = miss.mean(0)
        n = len(out)
        before = cover.sum()
        take(cx + rx0, cy + ry0)
        if len(out) == n or cover.sum() - before < GAP:
            if len(out) > n and cover.sum() - before < GAP:
                out.pop()
            break
    wins = []
    for t, cam in out:
        sees = [c for c, (x, z) in enumerate(tiles)
                if cam[0] - MARGIN <= proj[(x, z)][0] < cam[0] + 160 + MARGIN
                and cam[1] - MARGIN <= proj[(x, z)][1] < cam[1] + 100 + MARGIN]
        wins.append(dict(anchor=t, cam=cam, tiles=_bits(sees, nx * nz)))
    keep = pic != _quantised(m, rot, False)  # the Studio's own units stay in front (user 2026-12-15)
    runs = []
    for y in range(h):
        row = np.flatnonzero(keep[y])
        if len(row):
            starts = np.flatnonzero(np.diff(np.r_[-2, row]) > 1)
            ends = np.r_[starts[1:], len(row)]
            runs += [[y, int(row[a]), int(row[b - 1] - row[a] + 1)] for a, b in zip(starts, ends)]
    # the camera's reach: the windows' cameras and those of the view's extreme tiles (072's
    # four windows missed its hilltop: 34 rows greyed where the battle's camera goes to 4)
    ext = set()
    for k in (lambda t: proj[t][1], lambda t: -proj[t][1], lambda t: proj[t][0], lambda t: -proj[t][0]):
        ext.update(sorted(tiles, key=k)[:3])
    cams = np.array([c for _, c in out] + [list(_camera(emu, F, rot, *t)) for t in sorted(ext)])
    box = [int(max(0, cams[:, 0].min())), int(max(0, cams[:, 1].min())),
           int(min(w, cams[:, 0].max() + 160)), int(min(h, cams[:, 1].max() + 100))]
    return dict(w=w, h=h, windows=wins, units=runs, reach=box)


def reach(m, rot):
    """What the battle's camera can show of view rot (user 2026-12-16: the bands outside are
    greyed in the preview, never filmed): the box from the lowest to the highest camera of its
    windows and extreme tiles (_windows), the camera following a tile (cam_target), so every
    camera the battle uses lies within it.
    [x0, y0, x1, y1] in the view's picture."""
    v = route(m)['views'][str(rot)]
    if 'reach' in v:
        return v['reach']
    cams = np.array([x['cam'] for x in v['windows']])
    return [int(max(0, cams[:, 0].min())), int(max(0, cams[:, 1].min())),
            int(min(v['w'], cams[:, 0].max() + 160)), int(min(v['h'], cams[:, 1].max() + 100))]


def _bits(cells, n):
    out = bytearray((n + 7) // 8)
    for c in cells:
        out[c >> 3] |= 0x80 >> (c & 7)
    return out.hex()


def _idle(emu):
    """The battle's idle loop (GrayWaitNSwitches: a counter the grey interrupt bumps, polled):
    the hottest RAM address in a frozen second, inside a short loop closed by a backward Bcc.s.
    [lo, hi, its code] or None."""
    emu.post('/mem?addr=%d' % emu.addr('morph_mask'), b'\x00\x01')
    emu.post('/profile?on=1'); emu.frames(60); emu.post('/profile?on=0')
    d = json.loads(emu.get_raw('/profile'))
    emu.post('/profile?free=1')
    ram = sorted(d['ram'], key=lambda a: -a[1])
    if not ram or ram[0][1] < d['total'] // 20:
        return None
    a = ram[0][0]
    code = emu.mem(a - 16, 48)
    for o in range(16, 32, 2):           # Bcc.s with a negative byte displacement back to <= a
        op, disp = code[o], code[o + 1]
        if op & 0xF0 == 0x60 and op != 0x61 and disp >= 0x80 and disp != 0xFF:
            target = a - 16 + o + 2 - (256 - disp)
            if a - 12 <= target <= a:
                lo, hi = target, a - 16 + o
                return [lo, hi, code[lo - (a - 16):hi + 2 - (a - 16)].hex()]
    return None


def _cat():
    """The catalogue: id, number, a glintless water effect (takes the glints off), a falls effect."""
    _tools()
    import surface_fx
    import tds
    import effects as fx
    water = {i[0] for i in fx.WATER}
    return [(i, k, int(i in water and tds.no_glints(i)), int(i in surface_fx.FALLS))
            for k, i in enumerate(surface_fx.catalogue())]


def effect_lines(m, spots=None, keep=None):
    """The plan's lines that make the effects block (fxfilm.c fxfilm_block, the same bytes as
    surface_fx.effects_block): the catalogue, the zones' and the water's tile bits, the spot
    effects' cells (`spots` {id: [cell...]}, default: where the Studio places each), the falls."""
    import effects as fx
    _tools()
    import surface_fx
    nx, nz, tiles = _tiles(m)
    hs, wet, lo, hi = fx.heights(m)
    L = ['grid %d %d' % (nx, nz)] + ['cat %s %d %d %d' % c for c in _cat()]
    L += ['zone 1 ' + _bits([c for c in range(nx * nz) if hs[c] <= lo], nx * nz),
          'zone 2 ' + _bits([c for c in range(nx * nz) if hs[c] >= hi], nx * nz),
          'wet ' + _bits([c for c in range(nx * nz) if wet[c]], nx * nz)]
    if spots is None:
        spots = {}
        for i, e in fx.BY_ID['fx_weather'].items():
            if e['kind'] == 'spot':
                p = fx._placed(m, i)
                if p:
                    spots[i] = [z * nx + x for x, z in p['tiles']]
    L += ['spot %s %s' % (i, ' '.join(map(str, c))) for i, c in spots.items() if c]
    fb = surface_fx.falls_block(m, keep or ms.decision(m, 'orientations') or [0, 1, 2, 3])
    if fb:
        L.append('falls ' + fb.hex())
    return L


def plan(m, spots=None, pattern=None):
    """fxfilm.c's plan text for map m (route() made): `spots` {id: [cell...]} for the spot
    effects (default: each one's tiles as the Studio places it); `pattern` that route's."""
    d = route(m, pattern)
    F = d['fields']
    L = ['FXP1', 'key %s' % d['key'], 'state studio/fxprev/%03d/ready.t3s' % m,
         'desc %d %d %d' % (d['desc'], d['surf'], d['pad']), 'field state %d' % F['state']]
    L += ['field %s %d' % kv for kv in F['f'].items()]
    L += ['units %d %d %d %d %d' % tuple(F['units']), 'settle %d %d' % SETTLE]
    L += effect_lines(m, spots, d['keep'])
    if d['idle']:
        L.append('idle %d %d %s' % tuple(d['idle']))
    for rot in d['keep']:
        v = d['views'][str(rot)]
        L.append('view %d %d %d' % (rot, v['w'], v['h']))
        L.append('reach %d %d %d %d %d' % (rot, *reach(m, rot)))
        for x in v['windows']:
            L.append('win %d %d %d %d %d %d %d %s' % (rot, *x['anchor'], *x['cam'], *x['cam'], x['tiles']))
        L += ['unit %d %d %d %d' % (rot, *r) for r in v['units']]
    return '\n'.join(L) + '\n'


_FNV = {}


def _fnv(path):
    """FNV-1a of a file (the console's ?hash=1), kept per path and mtime (~2 s for a state)."""
    k = (str(path), path.stat().st_mtime_ns)
    if k not in _FNV:
        h = 0x811C9DC5
        for c in path.read_bytes():
            h = (h ^ c) * 0x01000193 & 0xFFFFFFFF
        _FNV[k] = h
    return _FNV[k]


def push(m, host, token):
    """The console films map m's choices itself from now on: its battle (ready.t3s) and plan
    (plan.txt, last) in studio/fxprev/NNN/, each sent only when the console's differs. Bytes
    sent."""
    import tds
    d = route(m)
    text = plan(m).encode()
    base = '/fs/studio/fxprev/%03d/' % m
    st, body = tds.req(host, token, 'GET', base + 'plan.txt')
    if st == 200 and body == text:
        return 0
    sent = 0
    f = folder(m) / 'ready.t3s'
    st, body = tds.req(host, token, 'GET', base + 'ready.t3s?hash=1')
    have = json.loads(body) if st == 200 else {}
    if have.get('size') != f.stat().st_size or int(have.get('fnv', '0'), 16) != _fnv(f):
        state = f.read_bytes()
        st, body = tds.req(host, token, 'PUT', base + 'ready.t3s', state, timeout=300)
        if st != 200:
            raise RuntimeError('PUT %sready.t3s: HTTP %d %s' % (base, st, body[:200]))
        sent += len(state)
    st, body = tds.req(host, token, 'PUT', base + 'plan.txt', text)
    if st != 200:
        raise RuntimeError('PUT %splan.txt: HTTP %d %s' % (base, st, body[:200]))
    return sent + len(text)


def choice(water, weather):
    """The film's query strings of a choice: water ids ('base': the glints wanted) and weather
    picks ({id, zone} or {id, tiles}: a spot one, its tiles the plan's)."""
    ws = ','.join(str(i) for i in water)
    ts = ','.join(str(e['id']) + (':' + e['zone'] if e.get('zone') and e['zone'] != 'all' else '') for e in weather)
    return ws, ts


class Film:
    """A whole-view film: frames (n x h x w of 0..3, 0 white), cov (h x w, True where the engine
    drew), and what it cost (emulated frames, idle cycles skipped, seconds)."""


def view(m, rot, water, weather, frames=FRAMES, idle=True):
    """Map m's view rot with this choice, filmed by fxfilm.c on ti3ds-pc."""
    _tools()
    import ti3ds_fft as t3
    import effects
    pattern = baked(m, water)
    d = route(m, pattern)
    if rot not in d['keep']:
        raise ValueError('map %d: view %d is not kept' % (m, rot))
    text = plan(m, {e['id']: [z * ms.geometry(m)['nx'] + x for x, z in e['tiles']]
                    for e in weather if 'tiles' in e} or None, pattern)
    if not idle:
        text = '\n'.join(l for l in text.split('\n') if not l.startswith('idle ')) + '\n'
    ws, ts = choice(water, weather)
    emu = t3.Emu.start(str(folder(m, pattern) / 'ready.t3s'))
    try:
        emu.datasheet(False)             # the console's timings (TiEmu's): the same frames
        t = time.time()
        q = '/fxfilm?rot=%d&frames=%d&water=%s&weather=%s' % (rot, frames, urllib.request.quote(ws), urllib.request.quote(ts))
        r = urllib.request.urlopen(urllib.request.Request('http://%s%s' % (emu.host, q), data=text.encode(), method='POST'),
                                   timeout=600)
        raw = r.read()
        took = time.time() - t
    finally:
        emu.stop()
    return decode(raw, took)


def decode(raw, took=0):
    if raw[:4] != b'FXF1':
        raise RuntimeError('fxfilm: %s' % raw[:200])
    w, h, n = struct.unpack_from('<3H', raw, 4)
    fs, cs = n * w * h // 4, (w * h + 7) // 8
    q = np.frombuffer(raw, np.uint8, fs, 10).reshape(n, h, w // 4)
    f = Film()
    f.frames = np.stack([q >> 6, q >> 4 & 3, q >> 2 & 3, q & 3], -1).reshape(n, h, w)
    f.cov = np.unpackbits(np.frombuffer(raw, np.uint8, cs, 10 + fs))[:w * h].reshape(h, w).astype(bool)
    f.emulated, f.idle_mcycles = struct.unpack_from('<2I', raw, 10 + fs + cs + 4)
    f.reach = list(struct.unpack_from('<4h', raw, 10 + fs + cs + 16)) if len(raw) >= 10 + fs + cs + 24 else None
    f.seconds = took
    return f


def overlay(m, rot, water, weather, frames=FRAMES):
    """The choice as it shows on the Studio's TI picture: the engine's pixels where a window
    was filmed (no plate, no cursor, no units of its own), the picture's elsewhere and on its
    units. The frames are the picture's size (four-pixel aligned)."""
    f = view(m, rot, water, weather, frames)
    pic = _quantised(m, rot)
    h, w = f.frames.shape[1:]
    out = np.repeat(pic[None, :h, :w], len(f.frames), 0)
    out[:, f.cov] = f.frames[:, f.cov]
    return out, f


def film(m, rot, water, weather):
    """The FXA1 animation of this choice on map m's whole view rot (fxtiles.encode), and its
    place in the view: (0, 0) and the camera's reach (x0, y0, x1, y1)."""
    import fxtiles
    fr, _ = overlay(m, rot, water, weather)
    return fxtiles.encode(list(fr), 70, (0, 0)), (0, 0, *reach(m, rot))


def key_of(m, rot, water, weather):
    """The preview's key: the console shows a film only for the choice it asked."""
    return '%03d:%d:%s:%s' % (m, rot, *choice(water, weather))


# ---- the duos' and the glints' tiles (fxtiles.OUT), filmed on DUO_MAP's water ----

DUO_MAP, DUO_ROT = 77, 2          # where the water tiles were drawn (fft-studio: combos.py 77 2)


def _framed(m, rot, water, weather):
    """The frames of a 160x100 tile and its crop: the view cropped where the choice differs
    from the same battle with nothing on the water (4, a baked bottom drawing nothing, takes the glints)."""
    import fxtiles
    fr = view(m, rot, water, weather).frames
    base = view(m, rot, ['4'], []).frames
    d = (fr != base).sum(0)
    h, w = d.shape
    if not d.any():
        y, x = (h - 100) // 2, (w - 160) // 2
    else:                                # the 160x100 window of the most change
        c = np.pad(d.cumsum(0).cumsum(1), ((1, 0), (1, 0)))
        s = c[100:, 160:] - c[:-100, 160:] - c[100:, :-160] + c[:-100, :-160]
        y, x = np.unravel_index(int(s.argmax()), s.shape)
    x &= ~3
    tile = [a[y:y + 100, x:x + 160] for a in fr]
    dt = (np.array(tile) != base[:, y:y + 100, x:x + 160]).sum(0)
    return tile, 70, fxtiles.crop_weights(dt) if dt.any() else None


def base_tile():
    """fxtiles.OUT/base.fxa: the map's glints alone (tds.BASE_FX), on DUO_MAP."""
    import fxtiles
    (fxtiles.OUT / 'base.fxa').write_bytes(fxtiles.encode(*_framed(DUO_MAP, DUO_ROT, ['base'], [])))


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
        weather = [] if water else [fx._placed(DUO_MAP, i) or dict(id=i, zone='all') for i in x['ids']]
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
    t = []
    for i in filter(None, (sys.argv[4] if len(sys.argv) > 4 else '').split(',')):
        import effects as fx
        i, _, z = i.partition(':')
        t.append(fx._placed(m, i) if fx.BY_ID['fx_weather'][i]['kind'] == 'spot' else dict(id=i, zone=z or 'all'))
    fr, f = overlay(m, rot, w, t)
    print('%d frames %dx%d, %d emulated frames, %d M idle cycles skipped, %.2f s on the PC'
          % (len(fr), fr.shape[2], fr.shape[1], f.emulated, f.idle_mcycles, f.seconds))
    from PIL import Image
    g = np.array([255, 170, 85, 0], np.uint8)
    imgs = [Image.fromarray(g[a]).resize((a.shape[1] * 3, a.shape[0] * 3), Image.NEAREST) for a in fr]
    out = Path(sys.argv[5] if len(sys.argv) > 5 else CACHE / 'preview.gif')
    imgs[0].save(out, save_all=True, append_images=imgs[1:], duration=70, loop=0, optimize=False)
    print(out)
