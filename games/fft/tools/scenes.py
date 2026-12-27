#!/usr/bin/env python3
"""Scene sets for the scene player (campaign/scene.c, campaign/ENGINE.md M2).

usage: scenes.py            ffs0, ffsq, ffs1, ffs2
       scenes.py chapter    the scenes between the battles (CHAPTER): ffsa, ffsr
ffs0 (Orbonne's opening): the title strip (opening/data/ffost.bin, tools/opening_assets.py),
then the chapel (PLAY) from its stage record, tools/scene_stage.py. Layout, big-endian:
  "FSC1", the pose table's variable name (6 bytes, NUL padded: logical -> bank frame),
  u16 step count, steps of 8 bytes: kind, arg, u16 a, b, c
    TITLE  arg 0:  a = title strip (18 columns x 42 bytes: light, dark, ink rows)
    STORY  arg = first camera pan: a = picture (ZX0, 6 planes of b bytes per row x 100 rows:
           colour, colour, depth/mask, depth/mask), c = its beats (u16 count, u16 offsets
           from there; each beat as in ffost: event, actors, hold, pan, actors, speaker, text)
    NARRATE a STORY whose text is white over the shaded picture; arg bit 1: under the picture
           (tools/prologue.py), its lines cut here by '\\n'
    CARD   a = lines (u8 count; per line x, y, colour, text NUL)
  a step's arg bit 0 on a CARD or a NARRATE: it fades in (the end of the previous program's fade out).
    CHOICE a = FCX1 record; b/c = next step for its first/second answer.
           Previous step is STORY; its final visible beat is the fitted question.
           arg is the forward destination when the record's condition is false
           (0 for an unconditional choice). Resolved choices follow the saved answer.
    BRANCH a = flag1..256; arg = expected0/1; b/c = next step on mismatch/match.
    WATER  a = water record (tools/igros_scene.py): the falls' ropes and the glints of the
           next step, which must be a STORY or a PLAY.
    FLAG   a = flag1..256 set once the scene is over, watched or skipped: the map's `skip_flag`.
    RAIN   a = the first beat of the next step, a PLAY, on which it rains (rain.inc, the battle's).
    VIEW   arg = a view, a = the letter of a battle's route, b = the first row, c = the first byte
           column: the next PLAY's picture is that window of the battle's own bank (view_window.inc);
           its a is not read. Never a second copy of a battle's map in the archive.
    PLAY   a STORY packed (tools/scene_pack.py): a = its picture by columns, c = its script,
           with its own pose table and poses (no table: the set's). Not before a CHOICE.
All branch destinations move forward; step count denotes the end. Records,
questions and pictures use the usual shared scene pool at the shipping boundary.
The pose table's name is empty when no step draws actors.
Offsets count from the start of the variable.
"""
from pathlib import Path
import re
import struct

HERE = Path(__file__).resolve().parents[1]
TITLE, STORY, CARD, NARRATE, OVERLAY, CHOICE, BRANCH, WATER, PLAY, FLAG, RAIN, VIEW = 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12


def beats(story):
    """ffost's beats: (event, raw bytes) in order."""
    count = struct.unpack_from('>H', story, 0)[0]
    offs = struct.unpack_from('>%dH' % count, story, 2) + (None,)
    out = []
    for i in range(count):
        a = offs[i]
        n = story[a + 1]
        end = a + 4 + 8 * n
        end = story.index(b'\0', end) + 1
        end = story.index(b'\0', end) + 1
        out.append((story[a], story[a:end]))
    return out


def beat_block(items):
    data = bytearray(2 + 2 * len(items))
    struct.pack_into('>H', data, 0, len(items))
    for i, raw in enumerate(items):
        if len(data) & 1:
            data.append(0)
        struct.pack_into('>H', data, 2 + 2 * i, len(data))
        data += raw
    return bytes(data)


def scene_set(mapping, steps):
    """steps: (kind, arg, [blobs or ints]): blobs are appended, ints kept."""
    head = bytearray(b'FSC1' + mapping.encode('ascii').ljust(6, b'\0'))
    head += struct.pack('>H', len(steps))
    table = len(head)
    head += bytes(8 * len(steps))
    body = bytearray(head)
    shared={}
    for i, (kind, arg, fields) in enumerate(steps):
        values = []
        for f in fields:
            if isinstance(f, int):
                values.append(f)
            else:
                if f in shared:
                    values.append(shared[f]);continue
                if len(body) & 1:
                    body.append(0)
                values.append(len(body));shared[f]=len(body);body += f
        values += [0] * (3 - len(values))
        struct.pack_into('>BB3H', body, table + 8 * i, kind, arg, *values)
    return bytes(body)


def opening():
    """ffs0: the title strip, then the chapel from its stage record (scene_stage.py), its poses
    in ffsq; ffost, full, keeps only the beats played on the battle map."""
    import json
    import scene_stage
    data = HERE / 'opening/data'
    raw = (data / 'ffost.bin').read_bytes()
    header = (data / 'story.h').read_text()
    full = 'CHAPEL_STRIDE' in header
    if full:
        chapel_at = struct.unpack_from('>H', raw, 0)[0]
        at = chapel_at + int(re.search(r'#define OPENING_CHAPEL_BYTES (\d+)', header)[1])
        title = raw[at:at + 18 * 42]
    else:                                      # ffost split already: the title is ffs0's
        old = (data / 'ffs0.bin').read_bytes()
        at = struct.unpack_from('>H', old, 14)[0]
        title = old[at:at + 18 * 42]
    assert len(title) == 18 * 42
    lines = {b['message']: (b['speaker'], b['text']) for b in json.loads((data / 'story.json').read_text()) if b['event'] == 2}
    pan, fields, poses, _ = scene_stage.compiled('001', 2, lines, 'ffsq')
    out = scene_set('', [(TITLE, 0, [title]), (PLAY, pan, fields)])
    (data / 'ffs0.bin').write_bytes(out)
    (data / 'ffsq.bin').write_bytes(poses)
    print('ffs0', len(out), 'bytes, ffsq', len(poses), 'bytes')
    if not full:
        return
    rest = beat_block([b for e, b in beats(raw[2:chapel_at]) if e != 2])
    (data / 'ffost.bin').write_bytes(struct.pack('>H', len(rest) + 2) + rest)
    count = struct.unpack_from('>H', rest)[0]
    (data / 'story.h').write_text('// Generated by tools/opening_assets.py, split by tools/scenes.py.\n'
                                  '#define OPENING_BEATS %d\n' % count)
    print('ffost', len(rest) + 2, 'bytes,', count, 'map beats')


def academy():
    """The Academy bridge (campaign_assets.py: ffac): its fixed picture with the eight
    actors drawn in (they never move), then its messages as beats."""
    data = HERE / 'campaign/data'
    bank = (data / 'ffac.bin').read_bytes()
    h = dict(re.findall(r'#define (AC_\w+) (\d+)', (data / 'academy.h').read_text()))
    h = {k: int(v) for k, v in h.items()}
    be = lambda a: struct.unpack_from('>H', bank, a)[0]
    planes = [bytearray(bank[h['AC_BG']:h['AC_BG'] + 2000]), bytearray(bank[h['AC_BG'] + 2000:h['AC_BG'] + 4000])]
    for i in range(h['AC_NACTORS']):      # academy.c: draw_sprite, pixel = data | (mask & old)
        a = h['AC_ACTORS'] + 160 * i
        x, y = struct.unpack_from('>hh', bank, a)
        light, dark, mask = ([be(a + 4 + 52 * k + 2 * r) for r in range(26)] for k in range(3))
        for plane, bits in ((planes[0], light), (planes[1], dark)):
            for r in range(26):
                for c in range(16):
                    px, py, bit = x + c, y + r, 0x8000 >> c
                    if not (0 <= px < 160 and 0 <= py < 100):
                        continue
                    at, b = py * 20 + px // 8, 0x80 >> (px & 7)
                    on = bool(bits[r] & bit) or (bool(mask[r] & bit) and bool(plane[at] & b))
                    plane[at] = plane[at] | b if on else plane[at] & ~b
    picture = extract_pack(bytes(planes[0]) + bytes(planes[1]) + bytes(4 * 2000))
    beats = []
    for i in range(h['AC_NMESSAGES']):
        a = be(h['AC_MESSAGES'] + 2 * i)
        name = bank[a:bank.index(b'\0', a)]
        body = bank[a + len(name) + 1:bank.index(b'\0', a + len(name) + 1)]
        beats.append(bytes((7, 0, 0, 0)) + name + b'\0' + body + b'\0')
    return picture, beat_block(beats)


def extract_pack(raw):
    import sys
    sys.path.insert(0, str(HERE / 'tools'))
    import extract
    return extract.zx0pack.pack(raw)


def card():
    """Source order: dark narration, chapter/location titles, normal Academy dialogue."""
    picture, raw = academy();rows=beats(raw)
    narration=beat_block([rows[0][1]])
    dialogue=beat_block([row for _,row in rows[1:]])
    chapter=bytes((2,5,29,6,49));location=bytes((2,7,36,8,53))
    out = scene_set('', [(NARRATE,1,[picture,20,narration]),
                         (OVERLAY,0,[picture,20,chapter]),
                         (OVERLAY,0,[picture,20,location]),
                         (STORY,0,[picture,20,dialogue])])
    (HERE / 'campaign/data/ffs1.bin').write_bytes(out)
    print('ffs1', len(out), 'bytes')
    # User-requested black title background; no world-map texture on this card.
    planes=bytes([255])*4000+bytes(8000)
    out=scene_set('',[(OVERLAY,0,[extract_pack(planes),20,bytes((1,9,42))])])
    (HERE/'campaign/data/ffs2.bin').write_bytes(out);print('ffs2',len(out),'bytes')


# The chapter's scenes from their stage records, in the story's order: (scene, the event whose
# lines it speaks, the story flag + 1 it sets). The k-th is fftscn(16 + k): its set is in `ffsa`
# ("FSCN", u16 count, count + 1 u16 offsets, the sets), their poses together in `ffsr`. One variable
# for all: AMS keeps a folder's entries by tens, 140 bytes a battle would lose (2026-12-26).
CHAPTER = [('00d', 14, 4), ('018', 25, 5), ('01a', 27, 6), ('01c', 29, 7), ('021', 34, 0), ('025', 38, 10)]


def chapter():
    """ffsa and ffsr: the story scenes between the battles (tools/scene_stage.py)."""
    import sys
    import scene_stage
    sys.path.insert(0, str(HERE / 'studio'))
    import scene_pack
    import scenestudio
    pool = scene_pack.PoseBank({sid: scene_stage.poses(sid)[0] for sid, _, _ in CHAPTER})
    sets = []
    for sid, event, flag in CHAPTER:
        ids = {b[5][0] for b in scene_stage.record(sid)['beats'] if b[5]}
        pan, fields, poses, water = scene_stage.compiled(sid, event, {m: scenestudio.line_text(event, m) for m in ids}, 'ffsr', pool)
        rain, view = scene_stage.record(sid).get('rain'), scene_stage.battle_view(sid)
        out = scene_set('', ([(WATER, 0, [water])] if water else []) + ([(RAIN, 0, [rain])] if rain else []) +
                        ([(VIEW, view[0], view[1:])] if view else []) + [(PLAY, pan, fields)] + ([(FLAG, 0, [flag])] if flag else []))
        sets.append(out + bytes(len(out) & 1))
        print('scene', sid, len(out), 'bytes')
    assert len(sets) <= 16, 'a second variable: ffsb'
    at = [6 + 2 * (len(sets) + 1)]
    for s in sets:
        at.append(at[-1] + len(s))
    out = b'FSCN' + struct.pack('>%dH' % (len(at) + 1), len(sets), *at) + b''.join(sets)
    (HERE / 'campaign/data/ffsa.bin').write_bytes(out)
    (HERE / 'campaign/data/ffsr.bin').write_bytes(poses)
    print('ffsa', len(out), 'bytes, ffsr', len(poses), 'bytes')


if __name__ == '__main__':
    import sys
    if sys.argv[1:] == ['chapter']:
        chapter()
        sys.exit()
    opening()
    card()
