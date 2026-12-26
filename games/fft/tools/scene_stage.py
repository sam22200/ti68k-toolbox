"""A story scene of the package from its stage record (manifest/scenes/stages/SID.json): what the
scene pilot worked out from the PS1's own run (studio/scenepilot_ti.py SID record), numbers only.
The record holds no asset and no text: the picture, the poses and the lines come from the disc.

  view, trim, outline, window {x, y, w, h}: the picture (studio/scenestudio.scene_picture)
  water {tone}: the map's reviewed greys and moving water instead (tools/igros_scene.py): a WATER step
  poses: [sheet, pose, mirrored], a beat's actors name them by their index; a fourth field, 1: the
         body alone, a piece cut off from it dropped (a seated man's foot, under his chair on the PS1)
         or ["together", [sheet, pose, mirrored, x, y]...]: people holding each other as one picture, one
         outline (studio/scenegroups.py), back to front, x, y each one's offset from the first in source
         pixels; an actor in a slot of its own, its feet at the first one's + the picture's strip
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
    for sheet, pose, flip, *body in record(sid)['poses']:
        if sheet == 'together':
            import scenegroups
            strip, = scenegroups.strips(scenegroups.picture([
                dict(cid=k, body=tuple(b[:3]), at=b[3:], ot=-k, slot=0, mount=0, mate=None, arms=[])
                for k, b in enumerate([pose, flip, *body])], 0))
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
        r, mirrored = units.frame_record(s), units.frame_record(s[:, ::-1])
        if r not in known and mirrored in known:
            r, flip = mirrored, not flip
        if r not in known:
            known[r] = len(old) + len(new)
            new.append(r)
        table.append((known[r], flip))
    return new, table, len(old)


def compiled(sid, event, lines, bank, pool=None):
    """The record's PLAY step over the pose bank `bank`: (the first beat's pan, its fields, the
    bank's bytes, the record of the WATER step before it or None). lines: {message: (speaker, text)} from the disc. pool: the scene_pack.PoseBank
    of all the scenes that share the bank; none: this scene is alone in it."""
    new, table, old = poses(sid)
    import scene_pack
    import scene_picture
    import scenes
    import scenestudio
    rec = record(sid)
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
    for hold, top, x, vstep, actors, line in rec['beats']:
        speaker, text = lines[line[0]] if line else ('', '')
        blob.append(beat(event | (0x80 if top else 0), hold, x, vstep, actors, ascii_text(speaker),
                         ascii_text(text)[line[1]:line[2]] if line else ''))
    script = scene_pack.script(scenes.beat_block(blob), keys, bank if new else '', chunks, len(planes))
    stride = w['w'] // 8 | (w['h'] - 100) // 8 << 8 | (w['sky'] // 8 & 7) << 13 | (w['sky'] // 8 >> 3) << 6
    return rec['beats'][0][2] | rec['beats'][0][3] & 7, [scene_pack.picture(planes, w['w'] // 8, w['h']), stride, script], pool.pack() if new else b'', water
