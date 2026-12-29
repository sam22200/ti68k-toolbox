"""The scene maps' default crop (SCENE_STUDIO.md, "The default crop of the scene maps"): what
it measured on a scene, and a preview of any crop, for the console's « Recadrage » page
(scenetds.py, tools/ti3ds/src/studio_scn.inc), where the user corrects the proposal.

- the actors: the PS1 film's tiles (cast.json) when the scene is filmed, else the event's ENTD
  start tiles (units present: team & 0xC0, x at +0x19, y at +0x1a, the upper level when
  +0x1b & 0x80) at that level's standing height (the tile record, never a roof above it);
- inside or out: an actor is hidden when the uncut view draws, 10 rows above its tile, a view
  diagonal nearer than its own; a map is inside when most of its first scene's actors are
  (catalog.scene_maps order: its other scenes follow it), and then the trim cuts the camera-side
  walls in front of them (walls = [NU - their front u edge, NW - front w edge], at least 1)
  and everything above their highest floor + HTOP; outside, no cut. A few maps were classed by
  hand (FORCED), the test missing them;
- the frame: 160 x 100 centred on the actors, 12 rows above their feet, on the canvas the trim
  gives.
preview() draws a crop for the console: the source colours around the frame at 2x (actors
ringed, the frame outlined) and the TI window, with the measures in words."""
import json

import numpy as np

import scenestudio as sc

HTOP = 6                          # the cut: the actors' highest floor + 6 height units
FORCED = {94: True, 14: True, 8: True, 95: True, 18: True, 115: False}   # map -> inside, by hand
_geo, _census, _measured, _levels = {}, [], {}, {}


def _geometry(m):
    """nx, nz and the map's shipped polygons, uncut."""
    if m not in _geo:
        import extract
        disc, files = extract.disc_files(sc.disc_path())
        saved = extract.MAP
        extract.MAP = m
        try:
            mesh = extract.mesh_blob(disc, files)
        finally:
            extract.MAP = saved
        at = int.from_bytes(mesh[0x68:0x6c], 'little')
        nx, nz = mesh[at], mesh[at + 1]
        _geo[m] = nx, nz, extract.shipped_polygons(mesh, nx, nz, m)
        p0, n, lv = int.from_bytes(mesh[0x68:0x6c], 'little'), nx * nz, {}
        for level in (0, 1):                    # the tile records' standing heights (extract.terrain)
            for i in range(n):
                b = mesh[p0 + 2 + 8 * n * level + 8 * i:p0 + 2 + 8 * n * level + 8 * i + 8]
                if any(b):
                    lv.setdefault((i % nx, i // nx), [None, None])[level] = \
                        max(extract.corners(b[2], b[3] & 0x1F, b[4] if (b[3] & 0x1F) else 0))
        _levels[m] = lv
    return _geo[m]


def entd_tiles(sid):
    """The tiles where the scene's events place their units (the ENTD), present ones only."""
    if not _census:
        import chapter_census
        _census.append(chapter_census.Census(sc.disc_path()))
    c = _census[0]
    out = []
    for e in sc.scene(sid)['events']:
        entd = c.rows[e]['entd']
        for slot in range(16 if entd else 0):
            b = c.d.entd(entd, slot)
            t = (b[0x19], b[0x1a], 1 if b[0x1b] & 0x80 else 0)
            if b[0] and b[0x18] & 0xc0 and t not in out:
                out.append(t)
    return out


def actors(sid):
    """({tile: height}, 'film PS1' | 'ENTD' | None)."""
    nx, nz, polys = _geometry(sc.scene(sid)['map'])
    out = {}
    for s in sc.cast(sid)['cast']:
        for u in s['units']:
            t = tuple(u['tile'])
            if 0 <= t[0] < nx and 0 <= t[1] < nz:
                out[t] = max(out.get(t, 0), -u['y'] / 12)
    if out:
        return out, 'film PS1'
    lv = _levels[sc.scene(sid)['map']]
    for x, z, level in entd_tiles(sid):
        if 0 <= x < nx and 0 <= z < nz:
            h = lv.get((x, z), [None, None])
            h = h[level] if h[level] is not None else h[0] if h[0] is not None else 0
            out[(x, z)] = max(out.get((x, z), 0), h)
    return out, 'ENTD' if out else None


def uw(t, rot, nx, nz):
    x, z = t[0] + .5, t[1] + .5
    return ((x, z), (nz - z, x), (nx - x, nz - z), (z, nx - x))[rot]


def screen(t, h, rot, nx, nz, oy):
    """A tile's centre on the canvas (TI pixels), the source camera's projection."""
    u, w = uw(t, rot, nx, nz)
    return 320 - (u - w + (nx if rot & 1 else nz)) * 12, oy + (u + w) * 6 - h * 6


def first_scene(m):
    """The scene that classes map m inside or out: its first in the Scènes menu."""
    import catalog
    for r in catalog.scene_maps():
        if r['map'] == m and r['scenes']:
            return r['scenes'][0]['scene']
    return None


def measure(sid, rot=None):
    """What the default crop measured on scene sid, view rot (the one in force): its actors,
    how many the uncut view hides, inside or out (and whether by hand), and the crop it
    proposes from them (trim None outside; frame None without actors)."""
    rot = view_of(sid) if rot is None else rot
    key = (sid, rot)
    if key in _measured:
        return _measured[key]
    import extract
    m = sc.scene(sid)['map']
    nx, nz, _ = _geometry(m)
    act, src = actors(sid)
    r = dict(view=rot, actors=act, source=src, hidden=0, inside=False, forced=m in FORCED, by=first_scene(m),
             trim=None, frame=None)
    if act:
        p = sc.scene_picture(sid, rot, trim=None)
        oy, _ = p['canvas']
        diag, K = sc._renders[(m, rot, 'null', None)][1], extract.K
        for t, h in act.items():
            u, w = uw(t, rot, nx, nz)
            sx, sy = screen(t, h, rot, nx, nz, oy)
            px = diag[int(np.clip((sy - 10) * K, 0, diag.shape[0] - 1)), int(np.clip(sx * K, 0, diag.shape[1] - 1))]
            r['hidden'] += int(px > int(np.floor(u)) + int(np.floor(w)))
        r['inside'] = not sc.battle_map(sid) and FORCED.get(m, r['hidden'] * 2 >= len(act) if r['by'] in (None, sid) else measure(r['by'])['inside'])
        if r['inside']:
            NU, NW = (nx, nz) if rot in (0, 2) else (nz, nx)
            pos = [uw(t, rot, nx, nz) for t in act]
            walls = [min(8, max(1, int(round(NU - (max(a for a, _ in pos) + .5))))),
                     min(8, max(1, int(round(NW - (max(b for _, b in pos) + .5)))))]
            r['trim'] = sc._valid('trim', dict(view=rot, walls=walls, hmax=max(act.values()) + HTOP, caps=True))
        r['frame'] = frame_on(sid, r['trim'], rot)
    _measured[key] = r
    return r


def frame_on(sid, trim, rot):
    """160 x 100 centred on the actors, 12 rows above their feet, on the canvas trim gives."""
    nx, nz, _ = _geometry(sc.scene(sid)['map'])
    act, _ = actors(sid)
    if not act:
        return None
    oy, rows = sc.scene_picture(sid, rot, trim=trim)['canvas']
    pts = [screen(t, h, rot, nx, nz, oy) for t, h in act.items()]
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2 - 12
    return sc._valid('frame', dict(x=int(np.clip(cx - 80, 0, 160)) // 8 * 8, y=int(np.clip(cy - 50, 0, rows - 100)), w=160))


def _pick(sid, key):
    """A decision's proposal waiting, else its value in force."""
    d = sc.record(sid)['decisions'].get(key, {})
    return d['value'] if d.get('state') == 'proposed' else sc.value(sid, key)


def view_of(sid):
    """The view a crop is measured on: the candidate trim's, else the view proposed or in force."""
    t = _pick(sid, 'trim')
    return t['view'] if t else _pick(sid, 'view')


def outline_state(sid, trim, o=None):
    """The furniture outline a crop page shows, over the objects found under this trim:
    {on, objects: {key: style or None}, found: [objects]}. The decision proposed or in force;
    with none, the outline off and the styles proposed (scene_picture.PROPOSED); then the
    console's settings (o: outline 0/1, styles 'key:n,...', n 0 none, 1.. STYLES[n - 1])."""
    import scene_picture as sp
    rot = trim['view'] if trim else view_of(sid)
    objs = sc.scene_picture(sid, rot, trim=trim)['found'][1]
    d = _pick(sid, 'outline') if objs else None
    st = dict(on=bool(d), found=objs,
              objects={x['key']: d['objects'].get(x['key']) if d else sp.PROPOSED[x['level']] for x in objs})
    if o and 'outline' in o:
        st['on'] = bool(int(o['outline']))
        for part in str(o.get('styles') or '').split(','):
            k, _, n = part.partition(':')
            if k in st['objects'] and n.isdigit() and int(n) <= len(sp.STYLES):
                st['objects'][k] = sp.STYLES[int(n) - 1] if int(n) else None
    return st


def outline_value(state):
    """The outline decision a state records: None when off."""
    if not state or not state['on']:
        return None
    return sc._valid('outline', dict(objects=state['objects']))


def candidate(sid):
    """The crop the console opens on: each of trim and frame, the proposal waiting, else the
    value in force; a frame never chosen is the actors' (or the scene's default)."""
    trim, frame = None if sc.battle_map(sid) else _pick(sid, 'trim'), _pick(sid, 'frame')
    rot = view_of(sid)
    if frame is None:
        frame = frame_on(sid, trim, rot) or sc.default_frame(sid)
    return trim, frame


def preview(sid, trim, frame, outline=None, sel=None):
    """The console's « Recadrage » for this crop: ps1 (400 x 240 RGB, the source colours of the
    200 x 120 TI pixels around the frame at 2x, actors ringed, frame outlined, the outlined
    furniture tinted red, every object's name, the selected one boxed in yellow), ti (160 x 100
    of 0..3, the window, outlined), info (lines of words: the actors and what the default crop
    measured), objects (every object found, P1.. S1.. L1..: key, name, style, at = where its
    name goes in the window, TI pixels, or None) and the outline state shown."""
    import extract
    from PIL import Image, ImageDraw
    rot = trim['view'] if trim else view_of(sid)
    m = sc.scene(sid)['map']
    nx, nz, _ = _geometry(m)
    outline = outline or outline_state(sid, trim)
    p = sc.scene_picture(sid, rot, trim=trim, outline=outline_value(outline))
    oy, rows = p['canvas']
    x, y, w = frame['x'], frame['y'], frame['w']
    K = extract.K
    r = sc._renders[(m, rot, json.dumps(trim, sort_keys=True), None)]
    cidx, pal = r[2], r[3]
    labels, objs = p['found'][:2]
    x0, y0 = x + w // 2 - 100, y - 10                   # 200 x 120 TI pixels, the frame inside
    big = np.full((120 * K, 200 * K, 3), 255, np.uint8)
    ya, yb, xa, xb = max(0, y0 * K), min(cidx.shape[0], (y0 + 120) * K), max(0, x0 * K), min(cidx.shape[1], (x0 + 200) * K)
    if ya < yb and xa < xb:
        c = cidx[ya:yb, xa:xb]
        col = pal.reshape(-1)[np.maximum(c, 0)].astype(int)
        rgb = (np.stack([col & 31, col >> 5 & 31, col >> 10 & 31], -1) * 255 // 31).astype(np.uint8)
        rgb[c < 0] = 255
        big[ya - y0 * K:yb - y0 * K, xa - x0 * K:xb - x0 * K] = rgb
    lab = np.full((120, 200), -1, np.int16)               # the furniture under the same 200 x 120
    ya, yb, xa, xb = max(0, y0), min(labels.shape[0], y0 + 120), max(0, x0), min(labels.shape[1], x0 + 200)
    if ya < yb and xa < xb:
        lab[ya - y0:yb - y0, xa - x0:xb - x0] = labels[ya:yb, xa:xb]
    lab = np.kron(lab, np.ones((K, K), np.int16))
    for k, o in enumerate(objs):                          # outlined: tinted red
        if outline['objects'].get(o['key']):
            mk = lab == k
            big[mk] = (big[mk] * .45 + np.array((255, 40, 60)) * .55).astype(np.uint8)
    im = Image.fromarray(big).resize((400, 240), Image.LANCZOS)
    d = ImageDraw.Draw(im)
    for k, o in enumerate(objs):                          # the object selected on the console, the names
        if o['key'] == sel:
            ys_, xs_ = np.nonzero(lab == k)
            if len(xs_):
                bx = xs_ * 400 // (200 * K); by = ys_ * 240 // (120 * K)
                d.rectangle([bx.min() - 3, by.min() - 3, bx.max() + 3, by.max() + 3], outline=(255, 230, 0), width=2)
        if o.get('at'):
            tx, ty = (o['at'][0] - x0) * 2, (o['at'][1] - y0) * 2
            if 0 <= tx < 400 and 0 <= ty < 240:
                w_ = d.textlength(o['name'])
                d.rectangle([tx - w_ / 2 - 2, ty - 6, tx + w_ / 2 + 2, ty + 6], fill=(255, 230, 0) if o['key'] == sel else (0, 0, 0))
                d.text((tx - w_ / 2, ty - 5), o['name'], fill=(0, 0, 0) if o['key'] == sel else (255, 255, 255))
    act, src = actors(sid)
    for t, h in act.items():
        sx, sy = screen(t, h, rot, nx, nz, oy)
        sx, sy = (sx - x0) * 2, (sy - y0) * 2
        d.ellipse([sx - 6, sy - 4, sx + 6, sy + 4], outline=(255, 40, 40), width=2)
    d.rectangle([(x - x0) * 2 - 1, (y - y0) * 2 - 1, (x - x0 + w) * 2, (y - y0 + 100) * 2], outline=(0, 200, 255), width=2)
    import scenecam                                     # the script's camera: its targets, in yellow
    scenecam.sc = sc
    cam = scenecam.on_screen(sid, rot, nx, nz, oy)
    path = [((k['sx'] - x0) * 2, (k['sy'] - y0) * 2) for k in cam if 'sx' in k]
    if len(path) > 1:
        d.line(path, fill=(255, 210, 0), width=1)
    for px, py in path:
        d.rectangle([px - 2, py - 2, px + 2, py + 2], outline=(255, 210, 0))
    win = p['grey'][y:y + 100, x:x + 160] if 0 <= y and y + 100 <= rows else \
        np.pad(p['grey'], ((100, 100), (0, 0)))[y + 100:y + 200, x:x + 160]
    mz = measure(sid, rot)
    info = [sc.map_text(sid)] if sc.battle_map(sid) else []
    info += ['Acteurs : %s, %d case%s' % (src or 'aucun', len(act), 's' if len(act) > 1 else '') if src else
            'Acteurs : aucun trouvé (ni film PS1 ni ENTD)']
    if act:
        verdict = 'intérieur : murs coupés devant eux' if mz['inside'] else 'extérieur : cadre seul, pas de coupe'
        info.append('Cachés par un mur : %d/%d, donc %s%s' % (mz['hidden'], len(act), verdict,
                    ' (classée à la main)' if mz['forced'] else ' (classée par la scène %s)' % mz['by']
                    if mz['by'] not in (None, sid) else ''))
        t = mz['trim']
        info.append('Proposé : %s · cadre x %d, y %d' % (
            'murs %d g / %d d, hauteur %d' % (t['walls'][0], t['walls'][1], t['hmax']) if t else 'pas de coupe',
            mz['frame']['x'], mz['frame']['y']))
    info.append(scenecam.words(scenecam.summary(cam)))
    order = sorted(objs, key=lambda o: ('PSCVDTML'.index(o['name'][0]), int(o['name'][1:])))
    shown = [dict(key=o['key'], name=o['name'], style=outline['objects'].get(o['key']),
                  at=(o['at'][0] - x, o['at'][1] - y) if o.get('at') else None) for o in order]
    return dict(ps1=im, ti=win, info=info, objects=shown, outline=outline)
