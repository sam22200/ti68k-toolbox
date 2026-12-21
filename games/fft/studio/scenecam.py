"""The scene camera, read from the disc's event scripts instead of filmed (the user,
2026-12-21: « y a pas moyen d'aller plus vite ? »).

OBSERVED (fft_decomp): the event instruction CAMERA (0x19, battle_script_execute_event.c,
battle_camera_thread.c) gives x, z, y, tilt, yaw, roll, zoom and a frame count (s16 each,
10000 keeps a component); the thread leaves the position variables at target << 10, which
battle_state_run_game_loop.c turns into the camera's integer coordinates (/ 4096, negated)
and battle_camera_update_matrices puts that world point at the screen's centre. So the point
the PS1 looks at is (x, y, z) / 4 world units: tile x = x / 112, tile y = y / 112, height
level = -z / 48 (a tile is 28 units, a level 12, up negative).
FOCUS (0x1f) aims the next CAMERA at a unit and RELATIVE_CAMERA (0x73) moves it by deltas:
64 of the 65 story scenes use neither (battles follow their units with FOCUS: the map
Studio frames those); a FOCUS is reported, not resolved.
INTERPRETATION: projected with the TI scene's own camera (scenecrop.screen), those points
are where the TI window has to look: 01c's first point lands on the bridge group, its second
halfway to Alma's, 001's last ones go from the altar to the left pews, as the PS1 films show.
"""
import struct

CAMERA, FOCUS, RELATIVE, MESSAGE = 0x19, 0x1f, 0x73, 0x10
KEEP = 10000

sc = None                       # the Scene Studio module, set by the caller (scenecrop does)
_census = []


def _scripts():
    if not _census:
        import chapter_census
        _census.append(chapter_census.Census(sc.disc_path()))
    return _census[0].scripts


def keyframes(sid):
    """The scene's camera instructions in script order: event, the point (x, y, z /4 world
    units, None when kept), tilt, yaw, zoom, frames, the message last opened before it
    (event, message number) and whether a FOCUS aimed it."""
    out, cur = [], [None] * 7
    for e in sc.scene(sid)['events']:
        said, focus = None, False
        for op, b in _scripts()[e]['ops']:
            if op == MESSAGE:
                said = (e, b[2] | b[3] << 8)
            elif op == FOCUS:
                focus = True
            elif op == CAMERA:
                v = struct.unpack('<8h', b[:16])
                cur = [c if t == KEEP else t for c, t in zip(cur, v[:7])]
                out.append(dict(event=e, x=cur[0], z=cur[1], y=cur[2], tilt=cur[3], yaw=cur[4],
                                zoom=cur[6], frames=v[7], after=said, focus=focus))
                focus = False
    return out


def on_screen(sid, rot, nx, nz, oy):
    """keyframes with sx, sy: the point each looks at on the TI scene's canvas."""
    import scenecrop
    out = []
    for k in keyframes(sid):
        if None not in (k['x'], k['y'], k['z']) and not k['focus']:   # a FOCUS's x, y, z are placeholders
            k['sx'], k['sy'] = scenecrop.screen((k['x'] / 112 - .5, k['y'] / 112 - .5), -k['z'] / 48, rot, nx, nz, oy)
        out.append(k)
    return out


def summary(keys):
    """What the camera asks of the TI window. The TI only scrolls (the user, 2026-12-21: no
    zoom, no tilt; up, down, left or right as needed, a rotation rarely): every shot's point
    is a scroll target, whatever its zoom; the zooms and tilts are dropped; a turn of the yaw
    is reported, for the rare rotation. moves: shots whose point moves; across/down: how far
    the window travels; xs/ys: its span on the canvas."""
    pts = [(k['sx'], k['sy']) for k in keys if 'sx' in k]
    moves = sum(abs(a[0] - b[0]) > 4 or abs(a[1] - b[1]) > 4 for a, b in zip(pts, pts[1:]))
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    yaws = [k['yaw'] % 4096 for k in keys if k['yaw'] is not None]
    turn = max((min(abs(a - b), 4096 - abs(a - b)) for a in yaws for b in yaws), default=0) * 360 // 4096
    return dict(moves=moves, across=int(max(xs) - min(xs)) if xs else 0, down=int(max(ys) - min(ys)) if ys else 0,
                turn=turn, focus=sum(k['focus'] for k in keys),
                xs=(int(min(xs)), int(max(xs))) if xs else None, ys=(int(min(ys)), int(max(ys))) if ys else None)


def words(r):
    """One line for the console and the web (the crop page's information)."""
    if not r['moves']:
        w = 'Caméra : fixe'
    else:
        w = 'Caméra : %d défilement%s, %d px en large, %d en hauteur' % (
            r['moves'], 's' if r['moves'] > 1 else '', r['across'], r['down'])
    if r['turn'] > 10:
        w += ', tourne de %d°' % r['turn']
    if r['focus']:
        w += ', %d visée%s sur un personnage' % (r['focus'], 's' if r['focus'] > 1 else '')
    return w


def track(sid):
    """The scene's camera on the view a crop is measured on (scenecrop.view_of), uncut canvas:
    its keyframes with their points and the summary."""
    import scenecrop
    scenecrop.sc = sc
    rot = scenecrop.view_of(sid)
    nx, nz, _ = scenecrop._geometry(sc.scene(sid)['map'])
    oy, _ = sc.scene_picture(sid, rot, trim=None)['canvas']
    keys = on_screen(sid, rot, nx, nz, oy)
    return dict(view=rot, keys=keys, summary=summary(keys))
