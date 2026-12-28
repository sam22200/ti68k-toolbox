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
  speakers {name of the disc, or a message's number: name shown}: whose portrait it is ('Knight ', common_portraits.py)
  narration: how many of the first beats are said over the darkened picture (007: scenes.py's packed NARRATE)
  rain: the first beat under the rain
  split {from, to, left, right}: the screen in two halves from that beat to the other (excluded), each at
         its own camera [x, 8-row step down] in the picture (campaign/FACE_TO_FACE.md): a SPLIT step
  beats: [hold, bit 7, window x, 8-row step down, [[slot and group, face, x, y, pose]...], line]
         line: null, or [message, first character, last]: a page of the disc's line

ffs0 (Orbonne's chapel, tools/scenes.py) is made here, with ffsq, the poses the common banks
(ffca, ffcb) do not hold."""
import json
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


def beat(event, hold, pan, vstep, actors, speaker='', text=''):
    """A beat's bytes (tools/opening_assets.py's layout; the window as scene.c's beat_vpan)."""
    assert len(actors) <= 13 and vstep < 128
    r = bytearray((event, len(actors) | vstep >> 3 << 4, hold, pan | vstep & 7))
    for g, face, x, y, pose in actors:
        r += struct.pack('>BBhhH', g, face, x, y, pose)
    return bytes(r + speaker.encode('ascii') + b'\0' + text.encode('ascii') + b'\0')


def record(sid):
    return json.loads((STAGES / (sid + '.json')).read_text())


WALK = 0x8000                       # a beat's pose word: the first of a walk's five pictures (scene.c)


def walking(rec):
    """The record with its walkers on the battle's own walk (user 2026-12-28: the Academy's knight
    slid away): a beat that moves an actor who wears a picture of the walk (9-13 from the front,
    14-18 from behind) names the five pictures' first one, and the player plays the cycle."""
    rec = json.loads(json.dumps(rec))
    five, at = {}, {}
    for b in rec['beats']:
        now = {a[0] >> 4: (a[2], a[3]) for a in b[4]}
        for a in b[4]:
            sheet, pose, flip, *body = rec['poses'][a[4]]
            x, y = at.get(a[0] >> 4, now[a[0] >> 4])
            if b[0] < 2 or body or not str(pose).isdigit() or not 9 <= int(pose) <= 18 or abs(a[2] - x) + abs(a[3] - y) < 3:
                continue
            key = sheet, int(pose) < 14, flip
            if key not in five:
                five[key] = len(rec['poses'])
                rec['poses'] += [[sheet, str(p + (9 if key[1] else 14)), flip] for p in range(5)]
            a[4] = WALK | five[key]
        at = now
    return rec


def poses(sid):
    """The record's poses: (those the common banks do not hold, the pose table as (picture,
    mirrored), how many pictures the common banks hold)."""
    sys.path[:0] = [str(HERE / 'studio'), str(HERE / 'tools')]
    import spritestudio
    import units
    old = bank_frames('ffca') + bank_frames('ffcb')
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


def battle_view(sid):
    """(view, route letter, first row, first byte column): the scene's window in the bank of the
    battle fought on its map, or None when no battle of the chapter is fought there. The scene
    player reads it there (scenes.py VIEW). A bank that does not show the same greys stops the
    build: a second copy of a map never goes in a package (user 2026-12-27)."""
    import band_views
    import scene_picture
    import scenestudio
    rec, m = record(sid), scenestudio.battle_map(sid)
    route = next((s['prefix'] for s in json.loads((HERE / 'campaign/packages/shipped.json').read_text())['maps']
                  if s['map'] == m), None)
    route = route or {56: 'o', 22: 'g'}.get(m)         # (the first two, shipped before shipped.json)
    if not route:
        return None
    w = rec['window']
    cols, rows = w['w'] // 8, w['h']
    want = scene_picture.window(scenestudio.scene_picture(sid, rec['view'], trim=rec['trim'], outline=rec['outline'])['planes'][:2],
                                w['x'], w['y'], w['w'], rows)
    stride, planes, _ = band_views.read_view((HERE / ('campaign/data/ff%sv%d.bin' % (route, rec['view']))).read_bytes())
    x = w['x'] // 8
    y = next((y for y in range(planes.shape[1] - rows + 1) if stride == 40 and w['sky'] == 0 and x + cols <= 40
              and (planes[:, y:y + rows, x:x + cols] == want).all()), None)
    assert y is not None, 'scene %s: map %d is fought on, and view %d of ff%s does not hold its window %s' % (sid, m, rec['view'], route, w)
    return rec['view'], ord(route), y, x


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
                                                 for k in (range(a[4] & ~WALK, (a[4] & ~WALK) + 5) if a[4] & WALK else [a[4]])}))}
        table = [table[k] for k in pose]
        kept = sorted({k for k, _ in table if k >= old})
        table = [(k if k < old else old + kept.index(k), flip) for k, flip in table]
        new = [new[k - old] for k in kept]
    w = rec['window']
    p = scenestudio.scene_picture(sid, rec['view'], trim=rec['trim'], outline=rec['outline'])
    water = None
    if rec.get('water'):
        import igros_scene
        m = scenestudio.scene(sid)['map']
        cut = np.s_[w['y']:w['y'] + w['h'], w['x']:w['x'] + w['w']]
        still, fall = (a[cut] for a in igros_scene.scene_water(p, m, rec['water']))
        assert still.shape == (w['h'], w['w']), 'the window leaves the canvas'
        water = igros_scene.water_record(fall, igros_scene.glints(still, p['grey'][cut]), igros_scene.SPEED[m])[0]
    planes = scene_picture.window(p['planes'], w['x'], w['y'], w['w'], w['h']).tobytes()
    pool = pool or scene_pack.PoseBank({sid: new})
    chunks, number = pool.pick(new) if new else ([], {})
    keys = [(0x8000 if flip else 0) | (k if k < old else scene_pack.OWN | number[new[k - old]]) for k, flip in table]

    blob = []
    for hold, top, x, vstep, actors, line in beats:
        speaker, text = lines[line[0]] if line else ('', '')
        shown = rec.get('speakers', {})
        speaker = shown.get(str(line[0]), shown.get(speaker, speaker)) if line else ''
        actors = [a[:4] + [a[4] & WALK | pose[a[4] & ~WALK]] for a in actors] if part else actors
        blob.append(beat(event | (0x80 if top else 0), hold, x, vstep, actors, ascii_text(speaker),
                         ascii_text(text)[line[1]:line[2]] if line else ''))
    script = scene_pack.script(scenes.beat_block(blob), keys, bank if new else '', chunks, len(planes))
    stride = w['w'] // 8 | (w['h'] - 100) // 8 << 8 | (w['sky'] // 8 & 7) << 13 | (w['sky'] // 8 >> 3) << 6
    picture = 0 if battle_view(sid) else scene_pack.picture(planes, w['w'] // 8, w['h'])
    return beats[0][2] | beats[0][3] & 7, [picture, stride, script], pool.pack() if new else b'', water
