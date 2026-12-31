"""`fft-studio trial N`: a validated map ripped for real and played on the calculator, in
an isolated trial package -- never a shipped bank, never the chapter packages.

The route a chapter plays a battle from is seven variables, ff{p}v0..3 ff{p}a ff{p}i ff{p}d
(tools/chapter_packages.py). The trial makes them for map N under the prefix 'z':

- the views the map keeps (decision orientations: a view not kept is not shipped, the
  engine's camera skips it, fft.c view_next) from the record's decisions (build.apply: RA,
  LZSA1 bands and depth);
- the actors, Gariland's (ffga): the trial's roster is Gariland's units;
- the interface, Gariland's (ffgi) with map N's tile table appended: corners, walk and
  stand height from the disc's terrain, each side's grey the mean of the look's pixels;
- the descriptor, Gariland's (ffgd) re-pointed at map N (size, scene window, tiles, the
  disc's surface and Move-Find identity) with SIX AGAINST SIX: Gariland's eleven units
  plus a twelfth enemy, the players at one end of the walkable tiles, the enemies at the
  other. A diagnostic roster, as campaign/check_zeklaus.py's: not the map's own encounter.

Then a one-battle chapter (id 1, 'trial' in its title) packed against the installed core
(chapter_packages.py --reuse-core, the core of `make -C campaign packages`), installed and
played headless on ti3ds-pc, the real AMS (tools/ti3ds_ram.py's walk and play):

- the battle starts (no "Not enough RAM"), its heap at the first frame;
- twelve units in State, six a side;
- the kept orientations: [F1] (the 3DS's L) turns the camera (after the opening banner) to
  the next kept view, State's rot must visit each and come back, every view decoded
  without an AMS error;
- the AI on both sides for SECONDS emulated: turns pass (rounds), no stalled turn, the
  lowest heap block, fps and dropped frames, AMS errors.

And the sizes: what the map costs in the archive against what PACK1_INVENTORY.md estimated
for it (section 2's four R4 views, scaled by section 9's measured RA ratio; section 7's
per-map data).

The result is the record's `trial`; a pass moves a map still 'todo'/'wip' to 'ripped'."""
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

import numpy as np

import build
import look
import mapstudio as ms

FFT = ms.FFT
CAMPAIGN = FFT / 'campaign'
OUT = ms.WORK / 'trial'
CORE = CAMPAIGN / 'x/build-packages/fft-core.89g'
INVENTORY = CAMPAIGN / 'PACK1_INVENTORY.md'
PREFIX = 'z'                     # free in the core and every chapter's data ('t' is ffti's)
SECONDS = 20                     # the AI's play, emulated (ti3ds_ram's default)
FLOOR = 128                      # ti3ds_ram.FLOOR: the largest free block a battle may reach
DISC = ms.DISC
LOCK = threading.Lock()          # one trial at a time: the route's variables and ti3ds-pc are shared


def _tools():
    if str(FFT / 'tools') not in sys.path:
        sys.path.insert(0, str(FFT / 'tools'))


# ---------------------------------------------------------------- the route's files

def terrain(m):
    """(the disc's 4096 terrain bytes, width, height) of map m (surface_data.terrain)."""
    _tools()
    import surface_data
    disc, files = ms._disc_files()
    raw, meta, _ = surface_data.terrain(disc, files, m)
    return raw, meta['width'], meta['height']


def greys(m, params, n):
    """Each of map m's n tiles' five rotation shades (Tile.look: top, then the four walls):
    the mean of the look's pixels over the four views, 2 for a side no view shows."""
    shades = [[[] for _ in range(5)] for _ in range(n)]
    for rot in range(4):
        v = look.view(m, rot, params)
        face = np.fliplr(look.base(m, rot)['face'])[v['top']:v['top'] + v['rows']]
        g = v['grey']
        for f in np.unique(face[face >= 0]):
            cell, side = divmod(int(f), 5)
            if cell < n:
                shades[cell][side].extend(g[face == f].tolist())
    return [[int(round(sum(s) / len(s))) if s else 2 for s in t] for t in shades]


def tiles(m, params, raw, nx, nz):
    """Map m's Tile table (fft.h: c[4], look[5], walk, stand, water): the disc's corners and
    heights, each side's grey from greys()."""
    shade = greys(m, params, nx * nz)
    out = bytearray()
    for cell in range(nx * nz):
        b = raw[cell * 8:cell * 8 + 8]
        corners = ms.extract.corners(b[2], b[3] & 31, b[4] if b[3] & 31 else 0)
        grey = shade[cell]
        walk = 0 if b[6] & 1 or ms.extract.deep_pool(b) else 2 if b[6] & 2 else 1
        out.extend([*corners, *grey, walk, *ms.extract.stand_water(b, walk)])   # extract.py's water
    return bytes(out)


def ends(raw, nx, nz, enemies=6):
    """Six walkable tiles for the players and `enemies` for the enemies, as far apart as the
    map allows (the free tiles sorted along the map's longer axis)."""
    free = [(x, z) for z in range(nz) for x in range(nx) if not raw[8 * (z * nx + x) + 6] & 3]
    if len(free) < 6 + enemies:
        raise ValueError('map has %d walkable tiles, %d units need as many' % (len(free), 6 + enemies))
    key = (lambda p: (p[0], p[1])) if nx >= nz else (lambda p: (p[1], p[0]))
    free.sort(key=key)
    return free[:6], free[-enemies:][::-1]


DRY = struct.pack('>4H', 8, 8, 8, 8) + bytes(8)     # four views of four empty phases


def kept(m):
    """The views map m ships (decision orientations), sorted."""
    return sorted(ms.decision(m, 'orientations') or (0, 1, 2, 3))


def engine_glints(data, keep=(0, 1, 2, 3), prefix=PREFIX):
    """The descriptor's WATER block computed by the engine itself (campaign/water_dump.c,
    fft.c make_glints from the tiles' water byte): run on a copy of Gariland's data where
    data's trial files stand in for ffgd, ffgi and ffgv0..3. Returns (block, glints per
    view and phase), and the map's MOVE_SEEN table. A view not kept is stood in for by the
    first kept one (water_dump reads four; the engine never shows the stand-in's glints,
    nor turns the Move camera to a view not shipped)."""
    exe = CAMPAIGN / 'x/water_dump'
    # the engine's sources too: a stale binary built against another contour.h finds no
    # Work (CONTOUR_BYTES) and exits 1 without a word (2026-12-14)
    deps = [CAMPAIGN / 'water_dump.c', CAMPAIGN.parent / 'fft.c', CAMPAIGN.parent / 'contour.h']
    if not exe.exists() or exe.stat().st_mtime < max(d.stat().st_mtime for d in deps):
        built = exe.with_name('water_dump.%d' % os.getpid())
        subprocess.run(
            ['cc', '-std=gnu99', '-O1', '-w', '-o', built, CAMPAIGN / 'water_dump.c',
             ms.ROOT / 'runtime/core/rt_core.c', ms.ROOT / 'runtime/platform-sw/rt_sw.c'], check=True)
        os.replace(built, exe)     # atomic: the gate's map trials build and run it at once
    with tempfile.TemporaryDirectory(prefix='glints-') as tmp:
        tmp = Path(tmp)
        for f in (CAMPAIGN / 'data').iterdir():
            (tmp / f.name).symlink_to(f.resolve())
        _tools()
        import chapter_resources
        _, tail = chapter_resources.contour_tail((CAMPAIGN / 'data/ffgv0.bin').read_bytes())
        for g, z in [('ffgd', 'ff%sd' % prefix), ('ffgi', 'ff%si' % prefix)] + \
                [('ffgv%d' % r, 'ff%sv%d' % (prefix, r)) for r in range(4)]:
            (tmp / (g + '.bin')).unlink()
            if g.startswith('ffgv') and int(g[-1]) not in keep:
                z = 'ff%sv%d' % (prefix, keep[0])
            raw = (data / (z + '.bin')).read_bytes()
            if g == 'ffgv0':          # the shared contour art the PC finds on view 0 (the core's ffcu on the TI)
                at = (len(raw) + 1) & ~1
                raw += bytes(at - len(raw)) + tail + b'FC02' + struct.pack('>3H', len(raw), at, len(tail))
            (tmp / (g + '.bin')).write_bytes(raw)
        (tmp / 'water.bin').unlink(missing_ok=True)
        r = subprocess.run([str(exe)], cwd=tmp, capture_output=True, text=True)
        if r.returncode:
            raise ValueError('water_dump: exit %d %s' % (r.returncode, r.stdout + r.stderr))
        block = (tmp / 'water.bin').read_bytes()
        seen = (tmp / 'seen.bin').read_bytes()     # the Move camera's table (water_dump.c)
    counts = []
    for rot in range(4):
        p, n = struct.unpack_from('>H', block, 2 * rot)[0], []
        for _ in range(4):
            n.append(struct.unpack_from('>H', block, p)[0])
            p += 2 + 2 * n[-1]
        counts.append(n)
    return block, counts, seen


def weather_code(m):
    """SOURCE_MAP's high byte (rain.inc RAIN_ON: 2 and up): the weather decision's code."""
    w = ms.decision(m, 'weather') or 'none'
    return {v: k for k, v in ms.WEATHER_OF.items()}.get(w, 0)


def descriptor(raw, nx, nz, scene, tiles_at, water, m=None, units=12, seen=b''):
    """Gariland's descriptor (campaign/data/ffgd.bin) re-pointed at the trial map m, six
    against six (`units` 13: a seventh enemy, the engine's FFT_CORE_UNIT_MAX)."""
    _tools()
    import chapter_desc
    import surface_data
    body, _ = surface_data.detach_descriptor((CAMPAIGN / 'data/ffgd.bin').read_bytes())
    body = bytearray(body)
    at = {n: 4 + 2 * i for i, n in enumerate(chapter_desc.FIELDS)}

    def get(n):
        return struct.unpack_from('>H', body, at[n])[0]

    def put(n, v):
        struct.pack_into('>H', body, at[n], v)
    n = units
    count, defs, rewards = get('UNIT_COUNT'), get('UNIT_DEFS'), get('UNIT_REWARDS')
    units = [bytearray(body[defs + 28 * i:defs + 28 * i + 28]) for i in range(count)]
    pay = [body[rewards + 2 * i:rewards + 2 * i + 2] for i in range(count)]
    enemy = next(i for i, u in enumerate(units) if u[11] == 1)
    while len(units) < n:                                     # the sixth enemy (and seventh)
        units.append(bytearray(units[enemy]))
        pay.append(pay[enemy])
    players, enemies = ends(raw, nx, nz, n - 6)
    mine, theirs = iter(players), iter(enemies)
    side = {0: mine, 2: mine, 1: theirs}
    for u in units:
        u[8], u[9] = next(side[u[11]])
    if len(body) & 1:
        body.append(0)
    put('UNIT_DEFS', len(body))
    for u in units:
        body += u
    put('UNIT_REWARDS', len(body))
    for p in pay:
        body += p
    put('UNIT_COUNT', len(units))
    put('WATER', len(body))                       # the map's own glints (glints())
    body += water
    # NODE_XZ: every tile's x, then its z (chapter_desc.py), the battle's TILE_X/TILE_Z.
    # Gariland's (10 wide) left in place put every other map's cursor and units on the
    # wrong tiles: Fovoham's (9 wide) AI cursor glided round a loop forever.
    body += bytes(len(body) & 1)
    put('NODE_XZ', len(body))
    body += bytes(i % nx for i in range(nx * nz)) + bytes(i // nx for i in range(nx * nz))
    # MOVE_SEEN: the map's own Move camera table (engine_glints); Gariland's would turn the
    # camera by another map's tiles, so none (0: the camera keeps still) until it is made
    put('MOVE_SEEN', 0)
    if len(seen) == (nx * nz + 1) // 2:
        put('MOVE_SEEN', len(body))
        body += seen
    # SURF_FX: the map's own surface block -- its Studio set and the battle-start draw's
    # candidates, placed on ITS tiles (tools/surface_fx.py); Gariland's left in place drew
    # Gariland's cells and zones on another map
    import surface_fx
    surf = surface_fx.block(m, nx, nz) if m is not None else b''   # (a test's made-up map: none)
    put('SURF_FX', 0)
    if surf:
        body += bytes(len(body) & 1)
        put('SURF_FX', len(body))
        body += surf
    # SC_TOP is negative on a tall map (Zirekile 83: -24, its window starts above the
    # engine's frame): stored as a u16, read back as s16 (chapter_files.inc)
    for n, v in dict(MAP_W=nx, MAP_H=nz, SC_H=scene['sc_h'], SC_TOP=scene['sc_top'] & 0xFFFF, TILES=tiles_at,
                     START=0, PARTY=0, WON=0, LOCATION=0, MAP_SCRIPT=0, UNIT_RAW=0).items():
        put(n, v)
    return bytes(body), [dict(x=u[8], z=u[9], team=('P', 'E', 'G')[u[11]]) for u in units]


def source_map(body, m):
    """SOURCE_MAP: the map's own terrain/Move-Find identity (0..127), its weather above."""
    _tools()
    import chapter_desc
    body = bytearray(body)
    struct.pack_into('>H', body, 4 + 2 * chapter_desc.FIELDS.index('SOURCE_MAP'), m | weather_code(m) << 8)
    return bytes(body)


def to_89y(folder, name, data):
    """name.bin and its archived name.89y (campaign/Makefile's data/%.89y rule)."""
    (folder / (name + '.bin')).write_bytes(data)
    subprocess.run([str(ms.ROOT / 'tools/gcc4ti-bin/bin/ttbin2oth'), '-89', 'dat', name + '.bin', name],
                   cwd=folder, check=True, capture_output=True)
    p = folder / (name + '.89y')
    b = bytearray(p.read_bytes())
    b[0x49] = 3
    p.write_bytes(b)


def stale():
    """The bytes of Gariland's descriptor that descriptor() leaves behind unused: its unit
    table and rewards, glints, NODE_XZ, Move camera table and surface block, replaced by the map's own appended
    after them (pointers moved, the old blocks kept). A shipped map carries none of them."""
    _tools()
    import chapter_desc
    import surface_data
    body, _ = surface_data.detach_descriptor((CAMPAIGN / 'data/ffgd.bin').read_bytes())
    head = 4 + 2 * len(chapter_desc.FIELDS)
    get = {n: struct.unpack_from('>H', body, 4 + 2 * i)[0] for i, n in enumerate(chapter_desc.FIELDS)}
    count = get['UNIT_COUNT']
    starts = sorted({v for v in get.values() if head <= v < len(body)} | {len(body)})
    end = lambda v: next(e for e in starts if e > v)
    out = 28 * count + 2 * count + 2 * get['MAP_W'] * get['MAP_H']   # units, rewards, NODE_XZ
    if get['MOVE_SEEN']:
        out += (get['MAP_W'] * get['MAP_H'] + 1) // 2
    if get['WATER']:                     # the glints: four views of four lists (count, u16 each)
        at, w = get['WATER'], 8
        for rot in range(4):
            q = struct.unpack_from('>H', body, at + 2 * rot)[0]
            for _ in range(4):
                q += 2 + 2 * struct.unpack_from('>H', body, at + q)[0]
            w = max(w, q)
        out += w
    if get['SURF_FX']:
        out += end(get['SURF_FX']) - get['SURF_FX']
    return out


def route(m, data, author='claude', prefix=PREFIX, record=True, units=12):
    """The route files of map m in the folder data (ff{prefix}v.. a i d, .bin and .89y), from
    its record's decisions: the trial's (prefix z, a folder of its own) and a shipped map's
    (studio/ship.py: its own prefix, campaign/data; record False leaves the record alone).
    `units` 13 fills the engine's unit table (check_fx_limits.py)."""
    _tools()
    import surface_data
    if m > 127:
        raise ValueError('map %d: SOURCE_MAP is 0..127' % m)
    info = build.apply(m, author, record)
    params = look.normal(ms.decision(m, 'look'))
    raw, nx, nz = terrain(m)
    keep = kept(m)
    for rot in keep:                                   # a view not kept is not shipped
        to_89y(data, 'ff%sv%d' % (prefix, rot), (build.OUT / ('%03d' % m) / ('v%d.bin' % rot)).read_bytes())
    to_89y(data, 'ff%sa' % prefix, (CAMPAIGN / 'data/ffga.bin').read_bytes())
    interface = (CAMPAIGN / 'data/ffgi.bin').read_bytes()
    interface += bytes(len(interface) & 1)
    table = tiles(m, params, raw, nx, nz)
    to_89y(data, 'ff%si' % prefix, interface + table)
    surface = surface_data.encode(raw, nx, nz, True)
    body, roster = descriptor(raw, nx, nz, info['scene'], len(interface), DRY, m, units)
    to_89y(data, 'ff%sd' % prefix, surface_data.attach_descriptor(source_map(body, m), surface))
    water, counts, seen = engine_glints(data, keep, prefix)  # the engine's glints over the route's files
    if ms.decision(m, 'fx_base') is False:             # the Eau menu's 'base' off: no glints at all
        water, counts = DRY, [[0] * 4 for _ in range(4)]
    body, roster = descriptor(raw, nx, nz, info['scene'], len(interface), water, m, units, seen)
    body = surface_data.attach_descriptor(source_map(body, m), surface)
    to_89y(data, 'ff%sd' % prefix, body)
    return dict(build=info, nx=nx, nz=nz, roster=roster, glints=counts, weather=ms.decision(m, 'weather') or 'none',
                keep=keep, bytes=dict(views=[len((data / ('ff%sv%d.bin' % (prefix, r))).read_bytes()) for r in keep],
                           tiles=len(table), descriptor=len(body), stale=stale()))


# ---------------------------------------------------------------- the package

def spec(m, keep=(0, 1, 2, 3)):
    return dict(schema='FFT_CHAPTER_SPEC_1', id=1, title='Studio trial: map %03d, six against six' % m,
                complete=False, requires_flag=0, completion_flag=1, previous=65535, next=65535,
                world_map=False, routes=[dict(band=1, prefix=PREFIX)],
                steps=[dict(program='battle', argument=100)],
                variables=['ffca', 'ffcb'] + ['ff%s%s' % (PREFIX, s) for s in ['v%d' % r for r in keep] + ['a', 'i', 'd']]
                + ['ffsv'], service_events=[])


def package(m, out, keep=(0, 1, 2, 3)):
    """The trial chapter against the installed core: out/pkg/chapter-01.89g."""
    if not CORE.exists():
        raise ValueError('no installed core (%s): make -C games/fft/campaign packages' % CORE)
    (out / 'trial.json').write_text(json.dumps(spec(m, keep), indent=1) + '\n')
    pkg = out / 'pkg'
    shutil.rmtree(pkg, ignore_errors=True)
    r = subprocess.run([sys.executable, str(FFT / 'tools/chapter_packages.py'), '--reuse-core', str(CORE),
                        '--data-dir', str(out / 'data'), '--data-dir', str(CAMPAIGN / 'data'),
                        '--data-dir', str(FFT / 'opening/data'), '--chapter', str(out / 'trial.json'),
                        '--out', str(pkg), '--budget', '2700000', '--reserve', '131072'],
                       cwd=CAMPAIGN, capture_output=True, text=True)
    if r.returncode:
        raise ValueError('packaging: ' + (r.stderr or r.stdout).strip().splitlines()[-1])
    report = json.loads((pkg / 'packages.json').read_text())['chapters'][0]
    return pkg / 'chapter-01.89g', dict(chapter_bytes=report['bytes'],
                                        installed_archive_bytes=report['installed_archive_bytes'],
                                        headroom=report['budget_headroom_after_reserve'])


# ---------------------------------------------------------------- the calculator

def rotations(state, out, keep=(0, 1, 2, 3)):
    """The battle's first frame: its units, then [F1] once per kept view, rot read each time
    (each press: the next kept view, fft.c view_next)."""
    _tools()
    import ti3ds_fft as t3
    emu = t3.Emu.start(state)
    try:
        if emu.find_state() is None:
            out['error'] = 'no battle State'
            return
        st = emu.snapshot()
        out['units'] = [dict(team=u['team'], x=u['x'], z=u['z']) for u in st['units']]
        for _ in range(40):                       # the opening banner holds the camera: skip it
            if not emu.read('banner'):
                break
            emu.keys('ENTER', gap=15)
        def still():                              # rot settled: no turn running (State.turn; the
            r = emu.read('rot')                   # player's or an AI unit's view; a heavy map's
            for _ in range(20):                   # turn outlasts 30 frames: Zirekile 75-135)
                emu.frames(30)
                n = emu.read('rot')
                if n == r and not emu.read('turn'):
                    return r
                r = n
            return r
        # [F1] only on the player's turn, idle: during an AI's turn a press can be lost (a thinking
        # frame outlasts it) or undone (the next AI unit turns to the view it wants, fft.c st.want),
        # which made the result hang on the map's turn order (map 34, 2026-12-22: rot [0, 0, 1, 2, 3]).
        # Since 8e9f3921 an AI unit that only walks turns the camera too. Nobody plays this
        # emulator's player units: their turn waits on its menu, and only [F1] turns the view.
        emu.watch_fft()
        waiting = (t3.mode('MENU'), t3.mode('BROWSE'))
        def idle():
            for _ in range(40):
                emu.until('ai', 'eq', 0, max=1200)
                if not emu.read('ai') and emu.read('mode') in waiting and not emu.read('turn'):
                    return True
                emu.frames(30)
            return False
        if not idle():
            out['error'] = "the player's turn never came (ai %d, mode %d)" % (emu.read('ai'), emu.read('mode'))
            return
        out['rot'] = [still()]
        for _ in range(len(keep)):                # [F1]: +1, to the next kept view (fft.c, TURN_FRAMES)
            # Held 6 frames, a quick finger: /keys' tap lasts 3, and one long game frame after a turn
            # hides it (map 91, 2026-12-23: 2 of 120 press times lost before the views by columns, 3
            # after; none of 120 at 6 frames, either build).
            emu.post('/script', b'0 F1\n6\n'); emu.post('/wait'); emu.frames(10)
            out['rot'].append(still())
        out['events'] = [e['text'] for e in emu.events()]
    finally:
        emu.stop()


def play(chapter, spec_path, keep, views=(0, 1, 2, 3)):
    """ti3ds_ram's walk to the battle, then the AI's play and the orientations, in parallel."""
    _tools()
    import hashlib
    import ti3ds_fft as t3
    import ti3ds_ram
    from ti3ds_check import scenario_auto
    key = hashlib.sha1(CORE.read_bytes() + Path(chapter).read_bytes()).hexdigest()[:12]
    installed = keep / ('installed-%s.t3s' % key)
    if not installed.exists():
        t3.install(str(CORE), str(chapter), installed)
    expected = ti3ds_ram.battles(json.loads(Path(spec_path).read_text()))
    starts, events, last = ti3ds_ram.walk(installed, expected, keep, key)
    res = dict(walk_events=[e for e in events if e.startswith(('AMS ', 'hardware protection'))])
    if not starts:
        res['error'] = ('the battle never started ("Not enough RAM"?): %d bytes free, largest block %d'
                        % (last['free'], last['max_block']))
        return res
    state, heap = starts[0]
    res['start'] = dict(free=heap['free'], max_block=heap['max_block'])
    res['state'] = str(state)
    p, r = {}, {}
    th = [threading.Thread(target=scenario_auto, args=(state, SECONDS, p)),
          threading.Thread(target=rotations, args=(state, r, views))]
    for t in th:
        t.start()
    for t in th:
        t.join()
    res['play'], res['rotations'] = p, r
    return res


def natives(m, made):
    """The battle's native animations this map gets (fft.c draw_glints, rain.inc), read back
    from the descriptor the package installs, and the Studio's that the battle cannot play
    yet (user 2026-12-10: rapid water and the falls ropes exist only in the Studio's preview
    and, for the falls, the scene player; the surface's tone is baked into the banks)."""
    water, tone, weather = ms.decision(m, 'water') or 'none', ms.decision(m, 'water_tone') or 'light', made['weather']
    glints = [sum(made['glints'][r]) for r in made['keep']]      # the views shipped
    out = dict(water=water, tone=tone, weather=weather, glints=glints, rain=weather_code(m) >= 2,
               has_water=ms.water_tiles(m) > 0)
    out['missing'] = [x for x in (
        'eau %s' % ('rapide' if water == 'rapid' else 'en cascade') if water in ('rapid', 'falls') else None,
        'météo %s' % weather if weather in ('snow',) else None) if x]
    out['fails'] = []
    if out['has_water'] and water in ('still', 'rapid') and 0 in glints and ms.decision(m, 'fx_base') is not False:
        out['fails'].append('reflets : %s par vue gardée, une vue sans reflet' % glints)
    if weather in ('rain', 'storm', 'strong-storm') and not out['rain']:
        out['fails'].append('pluie décidée mais absente du descripteur')
    return out


def verdict(res, keep=(0, 1, 2, 3)):
    """The failures, in French (the user reads them on the console and the web)."""
    fails = ['marche : %s' % e for e in res.get('walk_events', [])]
    if 'error' in res:
        return fails + ['la bataille ne démarre pas : ' + res['error']]
    p, r = res['play'], res['rotations']
    if 'error' in p:
        fails.append('jeu : ' + p['error'])
    if 'error' in r:
        fails.append('orientations : ' + r['error'])
    for e in p.get('events', []) + r.get('events', []):
        if e.startswith(('AMS ', 'hardware protection')):
            fails.append('erreur AMS : ' + e)
    teams = [u['team'] for u in r.get('units', [])]
    if len(teams) != 12 or teams.count('E') != 6:
        fails.append('%d unités en jeu (%d ennemies), attendu 6 contre 6' % (len(teams), teams.count('E')))
    rots, n = r.get('rot', []), len(keep)
    if len(rots) != n + 1 or sorted(set(rots[:n])) != list(keep) or rots[n] != rots[0]:
        fails.append('orientations : rot %s, attendu les vues %s puis le retour'
                     % (rots, ', '.join(map(str, keep))))
    low = p.get('heap', {}).get('min_max_block')
    if low is not None and low < FLOOR:
        fails.append('tas : plus grand bloc libre %d octets en jeu, sous %d' % (low, FLOOR))
    if p.get('stalled_turns'):
        fails.append('%d tour(s) bloqué(s)' % p['stalled_turns'])
    return fails


# ---------------------------------------------------------------- the estimate

def estimate(m):
    """What PACK1_INVENTORY.md planned for map m: section 2's four R4 views (section 8's
    re-measure when the map has one), section 9's measured RC/R4 ratio, section 7's per-map
    data. None for a map outside Chapter I's inventory."""
    text = INVENTORY.read_text()
    r4 = None
    for line in text.splitlines():
        g = re.match(r'\|\s*0*%d\s*\|[^|]+\|\s*([\d,]+)\s*\|\s*\d+\s*\|$' % m, line)        # section 2
        if g:
            r4 = int(g[1].replace(',', ''))
        g = re.match(r'\|\s*0*%d [^|]+\|(?:[^|]+\|){3}\s*[\d,]+\s*\|\s*([\d,]+)\s*\|\s*[+-][\d,]+\s*\|$' % m, line)
        if g:                                                                              # section 8
            r4 = int(g[1].replace(',', ''))
    if r4 is None:
        return None
    g = re.search(r'four RC views \|\s*([\d,]+)\s*\|\s*\*\*Measured\*\*: ([\d,]+) as R4', text)
    ratio = int(g[1].replace(',', '')) / int(g[2].replace(',', ''))
    g = re.search(r'Per-map data, 12 x ([\d,]+)', text)
    per_map = int(g[1].replace(',', ''))
    return dict(r4_views=r4, view_ratio=round(ratio, 4), views=round(r4 * ratio), map_data=per_map,
                total=round(r4 * ratio) + per_map, source='games/fft/campaign/PACK1_INVENTORY.md')


def sizes(m, made):
    """The map's archive bytes, ripped, against the inventory's estimate (its four views
    scaled to the views kept)."""
    b = made['bytes']
    real = dict(views=sum(b['views']), map_data=b['tiles'] + b['descriptor'], kept=len(made['keep']))
    real['total'] = real['views'] + real['map_data']
    # on the TI (user 2026-12-16 "combien de place la map prendra sur la TI à la fin"): what a
    # shipped map adds to its chapter's archive -- its views, its tile table and its descriptor,
    # without the trial's leftovers (Gariland's replaced blocks, stale()); the interface tiles
    # and the animation file the trial copies from Gariland are the chapter's, shared
    real['ti'] = real['views'] + b['tiles'] + b['descriptor'] - b.get('stale', 0)
    real['ti_descriptor'] = b['descriptor'] - b.get('stale', 0)
    est = estimate(m)
    if est and len(made['keep']) < 4:
        est = dict(est, views=round(est['views'] * len(made['keep']) / 4), kept=len(made['keep']))
        est['total'] = est['views'] + est['map_data']
    return compared(dict(real=real, estimate=est, codec='RC'))


def compared(out):
    real, est = out['real'], out['estimate']
    if est:
        out['delta'] = {k: real[k] - est[k] for k in ('views', 'map_data', 'total')}
        out['delta_pct'] = round(100 * (real['total'] - est['total']) / est['total'], 1)
    return out


def scaled(res):
    """A result recorded before the views went by columns (2026-12-23), its views at today's size;
    any other as it is."""
    s = res.get('sizes')
    if not s or s.get('codec') == 'RC' or 'views' not in s['real']:
        return res
    def part(p):
        if not p:
            return p
        cut = p['views'] - round(p['views'] * ms.RC_RA)
        return dict(p, **{k: p[k] - cut for k in ('views', 'total', 'ti') if k in p})
    return dict(res, sizes=compared(dict(s, real=part(s['real']), estimate=part(s.get('estimate')), scaled=True)))


# ---------------------------------------------------------------- the whole trial

def trial(m, author='claude', run=True, record=True):
    """Rip map m into the trial route, pack it, play it on ti3ds-pc; record the result
    (record False: the record, its build mark and the rip state untouched, ledger.prepare)."""
    t0 = time.time()
    out = OUT / ('%03d' % m)
    out.mkdir(parents=True, exist_ok=True)
    ms.event('trial-start', map=m, author=author)
    res = dict(at=ms.now(), author=author, dir=str(out.relative_to(ms.ROOT)) if out.is_relative_to(ms.ROOT) else str(out))
    try:
        if ms.scene_views(m):
            raise ValueError('carte de scène, sans combat : son look va directement à ses scènes')
        shutil.rmtree(out / 'data', ignore_errors=True)
        (out / 'data').mkdir(parents=True)
        made = route(m, out / 'data', author, record=record)
        res.update(roster=made['roster'], tiles=[made['nx'], made['nz']], depth=made['build']['depth'],
                   sizes=sizes(m, made), natives=natives(m, made))
        res['keep'] = made['keep']
        chapter, packed = package(m, out, made['keep'])
        res['package'] = packed
        if run:
            keep = out / 'ti3ds'
            keep.mkdir(exist_ok=True)
            res['ti3ds'] = play(chapter, out / 'trial.json', keep, made['keep'])
            res['fails'] = verdict(res['ti3ds'], made['keep']) + res['natives']['fails']
        else:
            res['fails'] = None
    except Exception as e:                                     # the record says what broke
        res['fails'] = ['%s : %s' % (type(e).__name__, e)]
    res['seconds'] = round(time.time() - t0)
    res['passed'] = res['fails'] == []
    res['lines'] = summary(res)                              # what the web and the console show
    res['headline'] = headline(res)
    (out / 'trial.json.result').write_text(json.dumps(res, indent=1, ensure_ascii=False) + '\n')
    if not record:
        return res
    with ms._lock:
        rec = ms.record(m)
        rec['trial'] = res
        ms.save(rec)
    if res['passed']:
        import catalog
        if catalog.progress().get(str(m), {}).get('state', 'todo') in ('todo', 'wip'):
            catalog.set_progress(m, 'ripped', author, 'essai TI 6 contre 6 passé')
    ms.event('trial', map=m, author=author, passed=res['passed'], fails=res['fails'],
             total=res.get('sizes', {}).get('real', {}).get('total'))
    return res


def headline(res):
    """One line for the console's Décisions page (studio/trial.txt)."""
    if res.get('fails'):
        return '✗ ' + res['fails'][0][:100]
    if not res.get('passed'):
        return 'rippée, pas jouée'
    res = scaled(res)
    s, rot = res.get('sizes', {}), (res.get('ti3ds') or {}).get('rotations', {}).get('rot') or []
    e = s.get('estimate')
    ti = s['real'].get('ti')
    if ti is None:                       # (a result from before the TI figure)
        return '✓ %d s · %.1f Ko%s · %d orientations' % (
            res['seconds'], s['real']['total'] / 1024, ' (%+.0f %%)' % s['delta_pct'] if e else '', len(set(rot)))
    return '✓ %d s · %.1f Ko sur la TI%s · %d orientations' % (
        res['seconds'], ti / 1024, ' (%+.0f %% / PACK1)' % (100 * (ti - e['total']) / e['total']) if e else '', len(set(rot)))


def summary(res):
    """A few French lines for the CLI, the web and the console."""
    out = []
    res = scaled(res)
    s = res.get('sizes')
    if s:
        r, e = s['real'], s['estimate']
        if 'ti' in r:
            out.append('sur la TI : %d o (vues %d + tuiles %d + descripteur %d), ce que la carte livrée ajoute au chapitre'
                       % (r['ti'], r['views'], r['ti'] - r['views'] - r['ti_descriptor'], r['ti_descriptor']))
        out.append('taille de l\'essai : %d o (vues %d + données %d)' % (r['total'], r['views'], r['map_data'])
                   + (' ; estimée %d o (vues %d + données %d), %+d o (%+.1f %%)'
                      % (e['total'], e['views'], e['map_data'], s['delta']['total'], s['delta_pct']) if e
                      else ' ; pas d\'estimation (hors inventaire du chapitre I)'))
    t = res.get('ti3ds') or {}
    if t.get('start'):
        p = t.get('play', {})
        ld = p.get('load', {})
        out.append('tas : %d libres au départ (bloc %d), plus petit bloc en jeu %s'
                   % (t['start']['free'], t['start']['max_block'], p.get('heap', {}).get('min_max_block')))
        out.append('jeu : %s s, %s, %s fps, %s images perdues ; orientations %s'
                   % (p.get('emulated_s'), p.get('end') or 'en cours', ld.get('fps'), ld.get('dropped'),
                      t.get('rotations', {}).get('rot')))
    n = res.get('natives')
    if n:
        out.append('animations natives : %s%s' % (
            ', '.join(x for x in ('reflets %s (%s par vue)' % (n['water'], '/'.join(map(str, n['glints'])))
                                  if n['has_water'] else None, 'pluie' if n['rain'] else None) if x) or 'aucune (carte sèche, sans pluie)',
            ' ; pas encore jouées par le combat TI : ' + ', '.join(n['missing']) if n['missing'] else ''))
    if res.get('fails'):
        out += ['ÉCHEC ' + f for f in res['fails']]
    elif res.get('passed'):
        out.append('essai réussi en %d s' % res['seconds'])
    return out


def _o(n):
    """Bytes the French way: 49 386 o."""
    return '{:,} o'.format(n).replace(',', ' ')


WATER_FR = dict(still='lente', rapid='rapide', falls='cascade', static='figée', none='aucune')
TONE_FR = {'light': 'eau gris clair', 'dark': 'eau gris foncé', 'scales-light': 'eau à écailles claires',
           'scales-dark': 'eau à écailles foncées', 'texture': 'eau texturée (livrée)'}


def report(res):
    """The trial's result as rows [{level, label, value}] (level ok / warn / bad / info): the
    web's and the console's Résultat page, one place for both (user 2026-12-10: "un endroit
    où on lise le résultat réel")."""
    rows, res = [], scaled(res)
    add = lambda level, label, value: rows.append(dict(level=level, label=label, value=value))
    fails = res.get('fails')
    if fails:
        add('bad', 'Verdict', 'échec : ' + ' ; '.join(fails))
    elif res.get('passed'):
        add('ok', 'Verdict', 'réussi : 6 contre 6 joué, %d orientations' % len(res.get('keep') or range(4)))
    else:
        add('info', 'Verdict', 'rippée, pas jouée')
    s = res.get('sizes')
    if s:
        r, e = s['real'], s.get('estimate')
        if 'ti' in r:
            add('info', 'Sur la TI', '%s : vues %s + tuiles %s + descripteur %s (ce que la carte livrée ajoute au chapitre)'
                % (_o(r['ti']), _o(r['views']), _o(r['ti'] - r['views'] - r['ti_descriptor']), _o(r['ti_descriptor'])))
            add('info', 'Taille de l\'essai', '%s (vues %s + données %s, restes de Gariland compris)' % (_o(r['total']), _o(r['views']), _o(r['map_data'])))
        else:                            # (a result from before the TI figure)
            add('info', 'Taille réelle', '%s (vues %s + données %s)' % (_o(r['total']), _o(r['views']), _o(r['map_data'])))
        if e:
            add('warn' if s['delta_pct'] > 10 else 'ok', 'Estimation PACK1',
                '%s, écart %s%s (%s %%)' % (_o(e['total']), '+' if s['delta']['total'] >= 0 else '−', _o(abs(s['delta']['total'])),
                                            ('%+.1f' % s['delta_pct']).replace('.', ',')))
        else:
            add('info', 'Estimation PACK1', 'aucune (hors inventaire du chapitre I)')
    if s and s.get('scaled'):
        add('info', 'Tailles', 'essai d\'avant le 23/12 : vues ramenées au rangement par colonnes (−27 %), à refaire pour le chiffre exact')
    d = res.get('depth')
    if d:
        add('warn' if ms.DEPTH_MAX - max(d) < ms.TIGHT else 'ok', 'Profondeur par vue',
            '%s ; plafond %s' % (' · '.join(_o(x)[:-2] for x in d), _o(ms.DEPTH_MAX)))
    t = res.get('ti3ds') or {}
    if t.get('start'):
        p = t.get('play', {})
        low = p.get('heap', {}).get('min_max_block')
        add('bad' if low is not None and low < FLOOR else 'ok', 'Mémoire (tas)',
            '%s libres au départ, plus grand bloc en jeu %s (plancher %s)'
            % (_o(t['start']['free']), _o(low) if low is not None else '?', _o(FLOOR)))
        ld = p.get('load', {})
        if ld.get('frames'):
            add('info', 'Combat joué', ('%g s émulées, %.1f images/s, %d perdues%s'
                % (p.get('emulated_s'), ld.get('fps') or 0, ld.get('dropped') or 0,
                   ', fin : ' + p['end'] if p.get('end') else '')).replace('.', ','))
        rot, nk = t.get('rotations', {}).get('rot') or [], len(res.get('keep') or range(4))
        add('ok' if len(set(rot[:nk])) == nk else 'bad', 'Orientations',
            ' → '.join(map(str, rot)) + ' (%d sur %d gardées)' % (len(set(rot[:nk])), nk) if rot else 'non lues')
    n = res.get('natives')
    if n:
        played = []
        if n['has_water']:
            played.append('reflets blancs, %s (%s par vue)' % (TONE_FR.get(n['tone'], n['tone']),
                                                     '/'.join(map(str, n['glints']))))
        if n['rain']:
            played.append('pluie 24 gouttes')
        add('ok', 'Animations natives', ', '.join(played) or 'aucune (carte sèche, sans pluie)')
        if n['has_water']:
            add('info', 'Eau décidée', '%s, %s' % (TONE_FR.get(n['tone'], n['tone']), WATER_FR.get(n['water'], n['water'])))
        if n['missing']:
            add('warn', 'Pas jouées en combat', ', '.join(n['missing']))
    k = res.get('package')
    if k:
        add('info', 'Paquet', 'chapitre %s ; archive installée %s, reste %s'
            % (_o(k['chapter_bytes']), _o(k['installed_archive_bytes']), _o(k['headroom'])))
    if res.get('seconds') is not None:
        add('info', 'Essai', '%d s · %s · %s' % (res['seconds'], 'toi' if res.get('author') == 'user' else res.get('author', ''), (res.get('at') or '')[:16].replace('T', ' ')))
    return rows


if __name__ == '__main__':
    print('\n'.join(summary(trial(int(sys.argv[1])))))
