"""A story scene of the package from its stage record (manifest/scenes/stages/SID.json): what the
scene pilot worked out from the PS1's own run (studio/scenepilot_ti.py SID record), numbers only.
The record holds no asset and no text: the picture, the poses and the lines come from the disc.

  view, trim, outline, window {x, y, w, h}: the picture (studio/scenestudio.scene_picture)
  water {tone}: the map's reviewed greys and moving water instead (tools/igros_scene.py): a WATER step
  poses: [sheet, pose, mirrored], a beat's actors name them by their index; a fourth field, 1: the
         body alone, a piece cut off from it dropped (a seated man's foot, under his chair on the PS1)
         [sheet, pose, mirrored, false, [[x, y, grey]...]]: cells redrawn, from its feet (an event pose's lost eye)
         or ["together", [sheet, pose, mirrored, x, y]...]: people holding each other as one picture, one
         outline (studio/scenegroups.py), back to front, x, y each one's offset from the first in source
         pixels; an actor in a slot of its own, its feet at the first one's + the picture's strip.
         ['together', N, ...]: its strip N, for a picture wider or taller than one 16 x 26 strip (an actor
         a strip); a body's sixth field [x0, y0, x1, y1]: its sword's blade redrawn white, from its feet
         ['half', H, sheet, pose, mirrored]: a monster's left (0) or right (1) half, a slot each
  speakers {name of the disc, or a message's number: name shown}: whose portrait it is ('Knight ', common_portraits.py)
  narration: how many of the first beats are said over the darkened picture (007: scenes.py's packed NARRATE)
  rain: the first beat under the rain; snow: 1 or 2, the battle's snow falls instead, calm or blown aside (snow.inc)
  bolts [[x, y, dx, dy]...]: a shot in flight (bolt.inc) over each beat whose second field has bit 2, from there, so far
  split {from, to, left, right}: the screen in two halves from that beat to the other (excluded), each at
         its own camera [x, 8-row step down] in the picture (campaign/FACE_TO_FACE.md): a SPLIT step
  turn {from, view, pivot, pictures [[step, [x, y]]...]}: its beats from that one on show the map turning to
         the next shot's view as the battle's rotation, one picture a beat, turned `step` of 32 from the
         view around the tile `pivot`, at x, y on the screen: a TURN step
  beats: [hold, bit 7, window x, 8-row step down, [[slot and group, face, x, y, pose]...], line]
         line: null, or [message, first character, last]: a page of the disc's line

A scene on a map that is fought on has a record a shot, one per view of the original's camera:
'003@6.0', '003@6.1'... (event 6 of scene 003, studio/scenepilot.py views).

ffs0 (Orbonne's chapel, tools/scenes.py) is made here, with ffsq, the poses the common banks
(ffca..ffcd) do not hold."""
import json
import math
import re
import struct
import sys
from pathlib import Path

import numpy as np
from scipy import ndimage

HERE = Path(__file__).resolve().parents[1]
STAGES = HERE / 'manifest/scenes/stages'
ASCII = {'…': '...', '’': "'", '‘': "'", '“': '"', '”': '"', '—': '-'}


def ascii_text(s):
    for a, b in ASCII.items():
        s = s.replace(a, b)
    return ''.join(c if 32 <= ord(c) < 127 else '?' for c in s)


def bank_frames(name):
    """The 208-byte records of a bank (u16 count, u16 offsets from the end of the table)."""
    import extract
    raw = (HERE / 'campaign/data' / (name + '.bin')).read_bytes()
    n = struct.unpack_from('>H', raw)[0]
    offs = list(struct.unpack_from('>%dH' % n, raw, 2)) + [len(raw) - 2 - 2 * n]
    base = 2 + 2 * n
    return [extract.unlzsa1(raw[base + offs[k]:base + offs[k + 1]])[:208] for k in range(n)]


def battle_frames():
    """The battle's frames, numbered across its banks (tools/common_actors.py)."""
    return [f for v in ('ffca', 'ffcb', 'ffcc', 'ffcd') for f in bank_frames(v)]


def beat(event, hold, pan, vstep, actors, speaker='', text=''):
    """A beat's bytes (tools/opening_assets.py's layout; the window as scene.c's beat_vpan)."""
    assert len(actors) <= 13 and vstep < 128
    r = bytearray((event, len(actors) | vstep >> 3 << 4, hold, pan | vstep & 7))
    for g, face, x, y, pose in actors:
        r += struct.pack('>BBhhH', g, face, x, y, pose)
    return bytes(r + speaker.encode('ascii') + b'\0' + text.encode('ascii') + b'\0')


def record(sid):
    return json.loads((STAGES / (sid + '.json')).read_text())


def whole(sid):
    """The census scene a record belongs to: '003@6.2' -> '003'."""
    return sid.partition('@')[0]


# A scene that goes on from a battle: its first shots are played on the battle map itself, where the
# fight left everyone (chapter_desc.SCRIPT, MS_AFTER): records kept, not in the scene's set.
ON_BATTLE = {'003@6': 1}


def shots(sid):
    """The records of a scene the player shows, in order: itself, or one a shot."""
    n = 0
    while (STAGES / ('%s.%d.json' % (sid, n))).exists():
        n += 1
    return ['%s.%d' % (sid, k) for k in range(ON_BATTLE.get(sid, 0), n)] or [sid]


WALK = 0x8000                       # a beat's pose word: the first of a walk's five pictures (scene.c)
STROLL = 0x4000                     # with WALK: the slow walk, its cycle twice as long
POSE = 0x3FFF                       # the pose itself
PACE, RUNS = 1.1, .9                # px a tick: the most a walker does, the least a runner does


def walking(rec):
    """The record with its walkers on the battle's own walk (user 2026-12-28: the Academy's knight
    slid away): a beat that moves an actor who wears a picture of the walk (9-13 from the front,
    14-18 from behind) names the five pictures' first one, and the player plays the cycle.
    People walk slowly in the scenes (the user, 2026-12-29: 02C's Larg « semble marcher super excité »):
    the original's TYPE1.SEQ 0x1C takes 56 ticks at 60 Hz a cycle, the walk on the idle (6, 7) 64, where
    the battle's 0x18 takes 28. So the slow cycle, and a beat too short for the way is held longer; only
    the sheets the record names in 'run' (who wears 0x18-0x1B in the PS1 trace) run when they go fast.
    Who goes away keeps the nearer of his two tiles' depths on the way, as in the battle (fft.c): with the
    farther one from the first step, the floor he still stood on hid his legs, a white outline left (the
    user, 2027-01-01, on 001's Agrias and 007's knight)."""
    rec = json.loads(json.dumps(rec))
    five, at, near, walks, on, run = {}, {}, {}, [], {}, rec.get('run', [])
    for b in rec['beats'][:rec['turn']['from'] if 'turn' in rec else None]:
        now = {a[0] >> 4: (a[2], a[3], rec['poses'][a[4]][0]) for a in b[4]}
        hold = b[0]
        was, on = on, {}
        for a in b[4]:
            sheet, pose, flip, *body = rec['poses'][a[4]]
            near[a[0] >> 4], back = a[1], near.get(a[0] >> 4, 0)
            x, y, who = at.get(a[0] >> 4, now[a[0] >> 4])
            if hold > 1 and who == sheet and back >> 2 > a[1] >> 2 and (x, y) != (a[2], a[3]):
                a[1] = back & ~3 | a[1] & 3
            x, y, who = at.get(a[0] >> 4, now[a[0] >> 4])
            if hold < 2 or who != sheet or body or not str(pose).isdigit() or not 9 <= int(pose) <= 18 or abs(a[2] - x) + abs(a[3] - y) < 3:
                continue
            key = sheet, int(pose) < 14, flip
            if key not in five:
                five[key] = len(rec['poses'])
                rec['poses'] += [[sheet, str(p + (9 if key[1] else 14)), flip] for p in range(5)]
            a[4] = WALK | five[key]
            far = max(abs(a[2] - x), abs(a[3] - y))
            if sheet not in run:
                a[4] |= STROLL
                b[0] = max(b[0], math.ceil(far / PACE))
                continue
            on[a[0] >> 4] = walk = was.get(a[0] >> 4) or [0, 0, []]
            walks += [walk] if not walk[2] else []
            walk[0] += hold
            walk[1] += far
            walk[2].append(a)
        at = now
    for ticks, far, actors in walks:
        if far < RUNS * ticks:
            for a in actors:
                a[4] |= STROLL
    return standing(rec)


STAND = {**dict.fromkeys(range(9, 14), 11), **dict.fromkeys(range(14, 19), 16)}


def standing(rec):
    """Who does not move stands on both feet (the user, 2027-01-01: « ils ont un pied levé »), as the source's
    STAND (UNIT_ANIM 2: pictures 2 and 8, ours 11 and 16 at this size), never on a step of the walk."""
    poses = rec['poses']
    for b in rec['beats']:
        for a in b[4]:
            if a[4] & (WALK | STROLL):
                continue
            sheet, pose, flip, *body = poses[a[4]]
            if body or not str(pose).isdigit() or STAND.get(int(pose), int(pose)) == int(pose):
                continue
            still = [sheet, str(STAND[int(pose)]), flip]
            if still not in poses:
                poses.append(still)
            a[4] = poses.index(still)
    return rec


BOLT = 13                           # scene.c ACTOR_BOLT


def shooting(rec):
    """The record's beats, those with a shot with the bolt as one more actor, in a slot nobody has."""
    shots_ = iter(rec.get('bolts', []))
    out = []
    for hold, top, x, vstep, actors, line in rec['beats']:
        if top & 4:
            free = next(k for k in range(13) if k not in {a[0] >> 4 for a in actors})
            bx, by, dx, dy = next(shots_)
            assert max(abs(dx), abs(dy)) < 128, 'a shot too long'
            actors = [*actors, [free << 4 | BOLT, 0, bx, by, (dx & 255) << 8 | dy & 255]]
        out.append([hold, top, x, vstep, actors, line])
    return out


HIDDEN, CLEAR = .15, .8             # the share of a body the scenery leaves in view


def in_view(planes, x, y, depth, body):
    """The share of a body's cells (its white outline left out) no scenery stands before, as the
    player tests it (beats.inc: two depth layers, each with its mask); x, y: its feet in the planes."""
    import units
    rows, cols = planes.shape[1], planes.shape[2] * 8
    cy, cx = np.nonzero(body)
    cy, cx = cy + y - units.FOOT, cx + x - units.W // 2
    ok = (cy >= 0) & (cy < rows) & (cx >= 0) & (cx < cols)
    cy, cx = cy[ok], cx[ok]
    behind = np.zeros(len(cy), bool)
    for k in (2, 4):
        behind |= (planes[k, cy, cx >> 3] > depth) & (planes[k + 1, cy, cx >> 3] & 0x80 >> (cx & 7) > 0)
    return 1 - behind.sum() / max(1, body.sum())


def waiting(beats, planes, frame):
    """Who waits in another room is not drawn (the user, 2026-12-28, on 02C's Larg: « ça casse l'effet de
    surprise »). The TI cuts the far walls lower than the PS1 and draws a hidden body's white outline, so
    he was seen before he came in. Left out: whoever the scenery hides (under HIDDEN in view); before he first comes into
    the clear, all that precedes the last time he is hidden; after the last time he is in the clear, all that
    follows the first time he is hidden. Whoever walks on behind a tree between two beats in the clear stays, his white
    outline with him (the user, 2026-12-29, 039's cypress: « on le voit plus, ça fait une coupure »). The beats in which he comes out or goes hide his outline too (bit 0 of
    the depth byte). beats: each one's actors [slot and group, face, x, y, pose], x and y in the planes;
    frame(pose): its 208-byte record and whether it is mirrored. Returns the beats' actors."""
    import units
    runs, last = [], {}
    for n, actors in enumerate(beats):
        for a in actors:
            slot = a[0] >> 4
            rec, flip = frame(a[4])
            body = np.unpackbits(np.frombuffer(rec, np.uint8)).reshape(4, units.H, units.W)[3] > 0
            seen = in_view(planes, a[2], a[3], a[1] >> 2, body[:, ::-1] if flip else body)
            if slot not in last or last[slot][-1][0] != n - 1:
                last[slot] = []
                runs.append((slot, last[slot]))
            last[slot].append((n, seen, None if a[1] & 1 else a[2:4]))      # None: his record hides him whole
    gone, whole = set(), set()
    for slot, run in runs:
        clear = [n for n, v, _ in run if v >= CLEAR]
        # hidden while he walks from one place in the clear to another: passing
        at = {n: (v, p) for n, v, p in run}
        passing = set()
        for n, v, p in run:
            a, b = n - 1, n + 1
            while a in at and at[a][0] < HIDDEN and at[a][1] != at[a + 1][1]:
                a -= 1
            while b in at and at[b][0] < HIDDEN and at[b][1] != at[b - 1][1]:
                b += 1
            if v < HIDDEN and p and a in at and b in at and min(at[a][0], at[b][0]) >= HIDDEN \
                    and at[a][1] != at[a + 1][1] and at[b][1] != at[b - 1][1] and clear and clear[0] < n < clear[-1]:
                passing.add(n)
        run = [(n, 1 if n in passing else v) for n, v, _ in run]
        hidden = [n for n, v in run if v < HIDDEN]
        if not hidden:
            continue
        first, end = (clear[0], clear[-1]) if clear else (run[-1][0] + 1, -1)
        lo = max([n for n in hidden if n < first], default=-1)
        hi = min([n for n in hidden if n > end], default=len(beats))
        gone |= {(n, slot) for n, v in run if n <= lo or n >= hi or v < HIDDEN}
        whole |= {(n, slot) for n, v in run if v < 1}
    return [[[a[0], a[1] | ((n, a[0] >> 4) in whole and a[0] & 15 == 12), *a[2:]] for a in actors if (n, a[0] >> 4) not in gone]
            for n, actors in enumerate(beats)]


def wide_strip(sheet, pose, flip, half):
    """A monster's left (0) or right (1) 16 x 26 strip, its feet at (32, 44) of the 64 x 64 picture."""
    import spritestudio
    import units
    g = spritestudio.ti_frame(sheet, pose)[0]
    g = g[:, ::-1] if flip else g
    return units.frame_record(np.ascontiguousarray(g[44 - 21:44 + 5, 16 + 16 * half:32 + 16 * half]))


def poses(sid):
    """The record's poses: (those the common banks do not hold, the pose table as (picture,
    mirrored), how many pictures the common banks hold)."""
    sys.path[:0] = [str(HERE / 'studio'), str(HERE / 'tools')]
    import spritestudio
    import units
    old = battle_frames()
    known, new, table = {}, [], []
    for k, r in enumerate(old):
        known.setdefault(r, k)
    for sheet, pose, flip, *body in walking(record(sid))['poses']:
        if sheet == 'together':
            import scenegroups
            n, bodies = (pose, [flip, *body]) if isinstance(pose, int) else (0, [pose, flip, *body])
            cut = scenegroups.strips(scenegroups.together(bodies))
            assert isinstance(pose, int) or len(cut) == 1, (sid, bodies, 'one strip only: name it')
            strip = cut[n]
            if strip[2] not in known:
                known[strip[2]] = len(old) + len(new)
                new.append(strip[2])
            table.append((known[strip[2]], False))
            continue
        if sheet == 'half':
            cut = wide_strip(flip, *body, pose)
            if cut not in known:
                known[cut] = len(old) + len(new)
                new.append(cut)
            table.append((known[cut], False))
            continue
        s, err = spritestudio.ti_frame(sheet, pose)
        assert s is not None, (sid, sheet, pose, err)
        if body and body[0]:
            lab, _ = ndimage.label(s >= 0)
            s = np.where(lab == np.bincount(lab[lab > 0]).argmax(), s, -1).astype(s.dtype)
        if len(body) > 1:                           # its eyes, lost at this size: [x, y, grey] from the feet
            s = s.copy()
            for x, y, v in body[1]:
                s[units.FOOT + y, units.W // 2 + x] = v
        r, mirrored = units.frame_record(s), units.frame_record(s[:, ::-1])
        if r not in known and mirrored in known:
            r, flip = mirrored, not flip
        if r not in known:
            known[r] = len(old) + len(new)
            new.append(r)
        table.append((known[r], flip))
    return new, table, len(old)


def split(sid):
    """The record's face to face as the SPLIT step before the picture's (scenes.py): [] or [the step]."""
    import scenes
    s = record(sid).get('split')
    return [(scenes.SPLIT, 0, [s['from'] << 8 | s['to']] + [x << 8 | 8 * y for x, y in (s['left'], s['right'])])] if s else []


def turn(sid):
    """The record's turn towards the next shot as the TURN step before all that goes with its PLAY
    (scenes.py): [] or [the step]. Nothing is drawn here: the player turns the battle's own tiles."""
    import scenes
    import scenestudio
    t = record(sid).get('turn')
    if not t:
        return []
    m = scenestudio.battle_map(whole(sid))
    route = battle_route(m)
    desc = route_file(route, 'd').read_bytes()
    field = dict(re.findall(r'#define CD_(\w+) (\d+)\b', (HERE / 'chapter.h').read_text()))
    w, h, at = (int.from_bytes(desc[2 * int(field[k]):][:2], 'big') for k in ('MAP_W', 'MAP_H', 'NODE_XZ'))
    nodes = desc[at:at + 2 * w * h]
    assert nodes == bytes([k % w for k in range(w * h)] + [k // w for k in range(w * h)]), 'a map with two levels does not turn yet'
    steps = [s for s, _ in t['pictures']]
    way = 1 if steps[0] > 0 else -1
    assert steps in ([4 * way], [6 * way, 10 * way]), steps
    xy = [v for _, p in t['pictures'] for v in p] + [0, 0]
    assert all(0 <= v < 256 for v in xy) and 0 < t['from'] < 254
    flags = (4 + 8 * t['view'] + steps[0]) % 32 | 32 * (len(steps) - 1) | (64 if way < 0 else 0)
    return [(scenes.TURN, t['from'], [(t['pivot'][1] * w + t['pivot'][0]) << 8 | flags, xy[0] << 8 | xy[1], xy[2] << 8 | xy[3]])]


def battle_route(m):
    """The route letter of the battle fought on map m, or None."""
    route = next((s['prefix'] for s in json.loads((HERE / 'campaign/packages/shipped.json').read_text())['maps']
                  if s['map'] == m), None)
    return route or {56: 'o', 22: 'g'}.get(m)          # (the first two, shipped before shipped.json)


def route_file(route, part):
    """A route's bank before the packages gather them: v0-v3 its views, d its descriptor."""
    return HERE / ('opening' if route == 'o' else 'campaign') / 'data' / ('ff%s%s.bin' % (route, part))


def battle_view(sid):
    """(view, route letter, first row, first byte column): the scene's window in the bank of the
    battle fought on its map, or None when no battle of the chapter is fought there. The scene
    player reads it there (scenes.py VIEW). A bank that does not show the same greys stops the
    build: a second copy of a map never goes in a package (user 2026-12-27)."""
    import band_views
    import scene_picture
    import scenestudio
    rec, m = record(sid), scenestudio.battle_map(whole(sid))
    route = battle_route(m)
    if not route:
        return None
    w = rec['window']
    cols, rows = w['w'] // 8, w['h']
    want = scene_picture.window(scenestudio.scene_picture(whole(sid), rec['view'], trim=rec['trim'], outline=None)['planes'][:2],
                                w['x'], w['y'], w['w'], rows)
    up = int(np.nonzero(want.any((0, 2)))[0][0])       # blank rows on top: the bank may start below them
    want = want[:, up:]
    stride, planes, _ = band_views.read_view(route_file(route, 'v%d' % rec['view']).read_bytes())
    x = w['x'] // 8
    y = next((y for y in range(planes.shape[1] - rows + up + 1) if stride == 40 and x + cols <= 40
              and (planes[:, y:y + rows - up, x:x + cols] == want).all()), None)
    assert y is not None, 'scene %s: map %d is fought on, and view %d of ff%s does not hold its window %s' % (sid, m, rec['view'], route, w)
    return rec['view'], ord(route), (y - up) & 0xFFFF, x


def painted(p, w):
    """The sky the scene player paints over a battle's view (campaign/scene.c paint_sky), where the
    bank draws nothing: its rows from the window's top, then two planes by columns, ZX0."""
    import scene_picture
    import scene_pack
    g = scene_picture.window(p['planes'], w['x'], w['y'], w['w'], w['h'], p['around'])[:2]
    void = scene_picture.window(np.packbits(p['void'], axis=1)[None].repeat(2, 0), w['x'], w['y'], w['w'], w['h'])[0]
    void[:max(0, -w['y'])] = 255
    rows = int(np.nonzero((g & void).any((0, 2)))[0][-1]) + 1
    pack = lambda a: scene_pack.zx0pack.pack(a[:, :rows].transpose(0, 2, 1).tobytes())                # noqa: E731
    return struct.pack('>H', rows) + pack(g & void)



def compiled(sid, event, lines, bank, pool=None, part=None):
    """The record's PLAY step over the pose bank `bank`: (the first beat's pan, its fields, the
    bank's bytes, the record of the WATER step before it or None). lines: {message: (speaker, text)} from the disc. pool: the scene_pack.PoseBank
    of all the scenes that share the bank; none: this scene is alone in it. part: a slice of the
    beats, with the poses these show only."""
    new, table, old = poses(sid)
    import scene_pack
    import scene_picture
    import scenes
    import scenestudio
    rec = walking(record(sid))
    beats, pose = rec['beats'], {}
    if part:
        beats = beats[part]
        pose = {k: n for n, k in enumerate(sorted({k for b in beats for a in b[4]
                                                 for k in (range(a[4] & POSE, (a[4] & POSE) + 5) if a[4] & WALK else [a[4]])}))}
        table = [table[k] for k in pose]
        kept = sorted({k for k, _ in table if k >= old})
        table = [(k if k < old else old + kept.index(k), flip) for k, flip in table]
        new = [new[k - old] for k in kept]
    w = rec['window']
    p = scenestudio.scene_picture(whole(sid), rec['view'], trim=rec['trim'], outline=rec['outline'])
    water = None
    if rec.get('water'):
        import igros_scene
        m = scenestudio.scene(whole(sid))['map']
        cut = np.s_[w['y']:w['y'] + w['h'], w['x']:w['x'] + w['w']]
        still, fall = (a[cut] for a in igros_scene.scene_water(p, m, rec['water']))
        assert still.shape == (w['h'], w['w']), 'the window leaves the canvas'
        water = igros_scene.water_record(fall, igros_scene.glints(still, p['grey'][cut]), igros_scene.SPEED[m])[0]
    sun = ((rec['outline'] or {}).get('over') or {}).get('sun')
    if sun:                                            # its halo twinkles, by the water's glints
        import igros_scene
        assert water is None
        water = igros_scene.water_record(np.zeros((w['h'], w['w']), bool), scene_picture.glitter(p, sun, w['x'], w['y'], w['w'], w['h']), (0, 3))[0]
    planes = scene_picture.window(p['planes'], w['x'], w['y'], w['w'], w['h'], p['around']).tobytes()
    around = planes[0] & planes[w['w'] // 8 * w['h']] == 255        # what scene.c fills the sky with (PIC_AROUND)
    assert not w['sky'] or around == bool(p['around']), 'scene %s: its picture does not start on what is around it' % sid
    pool = pool or scene_pack.PoseBank({sid: new})
    chunks, number = pool.pick(new) if new else ([], {})
    keys = [(0x8000 if flip else 0) | (k if k < old else scene_pack.OWN | number[new[k - old]]) for k, flip in table]

    held = battle_frames() + new
    cells = np.frombuffer(planes, np.uint8).reshape(-1, w['h'], w['w'] // 8)
    def frame(q):
        k, flip = table[pose[q & POSE] if part else q & POSE]
        return held[k], flip
    beats = [[*b[:4], a, b[5]] for b, a in zip(beats, waiting([b[4] for b in beats], cells, frame))]
    assert not (part and rec.get('bolts'))
    beats = beats if part else shooting(dict(rec, beats=beats))
    blob = []
    for hold, top, x, vstep, actors, line in beats:
        speaker, text = lines[line[0]] if line else ('', '')
        shown = rec.get('speakers', {})
        speaker = shown.get(str(line[0]), shown.get(speaker, speaker)) if line else ''
        actors = [a[:4] + [a[4] & ~POSE | pose[a[4] & POSE]] for a in actors] if part else actors
        blob.append(beat(event & 0x3F | top << 7 & 0x80 | (top & 2) << 5, hold, x, vstep, actors, ascii_text(speaker),
                         ascii_text(text)[line[1]:line[2]] if line else ''))
    script = scene_pack.script(scenes.beat_block(blob), keys, bank if new else '', chunks, len(planes))
    stride = w['w'] // 8 | (w['h'] - 100) // 8 << 8 | (w['sky'] // 8 & 7) << 13 | (w['sky'] // 8 >> 3) << 6
    picture = scene_pack.picture(planes, w['w'] // 8, w['h']) if not battle_view(sid) else (
        painted(p, w) if (rec['outline'] or {}).get('sky') else 0)
    return beats[0][2] | beats[0][3] & 7, [picture, stride, script], pool.pack() if new else b'', water
