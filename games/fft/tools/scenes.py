#!/usr/bin/env python3
"""Scene sets for the scene player (campaign/scene.c, campaign/ENGINE.md M2).

usage: scenes.py
ffs0 (Orbonne's opening): the title strip, then the chapel with its event-2 beats (PLAY), all
taken from opening/data/ffost.bin (tools/opening_assets.py). Layout, big-endian:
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
           next step, which must be a STORY.
    PLAY   a STORY packed (tools/scene_pack.py): a = its picture by columns, c = its script,
           with its own pose table and poses (no table: the set's). Not before a CHOICE, nor after a WATER.
All branch destinations move forward; step count denotes the end. Records,
questions and pictures use the usual shared scene pool at the shipping boundary.
The pose table's name is empty when no step draws actors.
Offsets count from the start of the variable.
"""
from pathlib import Path
import re
import struct

HERE = Path(__file__).resolve().parents[1]
TITLE, STORY, CARD, NARRATE, OVERLAY, CHOICE, BRANCH, WATER, PLAY = 1, 2, 3, 4, 5, 6, 7, 8, 9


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


def opening_set(title, chapel, stride, story):
    import scene_pack
    return scene_set('ffoa', [(TITLE, 0, [title]),
                              (PLAY, 48, [scene_pack.picture(scene_pack.unpack(chapel), stride, 100), stride,
                                          scene_pack.script(story, [])])])


def opening():
    """ffs0 from the full ffost, then ffost keeps only the beats played on the battle map."""
    data = HERE / 'opening/data'
    raw = (data / 'ffost.bin').read_bytes()
    header = (data / 'story.h').read_text()
    if 'CHAPEL_STRIDE' not in header:
        out = (data / 'ffs0.bin').read_bytes()
        title, chapel = (struct.unpack_from('>BB3H', out, 12 + 8 * i) for i in (0, 1))
        if chapel[0] == PLAY:
            print('ffost already split; ffs0 kept'); return
        # an ffs0 of before the packed step: its STORY packed in place (ffoch: its picture)
        (data / 'ffs0.bin').write_bytes(opening_set(out[title[2]:title[2] + 18 * 42], (data / 'ffoch.bin').read_bytes(),
                                                    chapel[3], out[chapel[4]:]))
        return
    chapel_bytes = int(re.search(r'#define OPENING_CHAPEL_BYTES (\d+)', header)[1])
    stride = int(re.search(r'#define CHAPEL_STRIDE (\d+)', header)[1])
    chapel_at = struct.unpack_from('>H', raw, 0)[0]
    story = raw[2:chapel_at]
    chapel = raw[chapel_at:chapel_at + chapel_bytes]
    title = raw[chapel_at + chapel_bytes:chapel_at + chapel_bytes + 18 * 42]
    assert len(title) == 18 * 42
    chapel_beats = [b for e, b in beats(story) if e == 2]
    out = opening_set(title, chapel, stride, beat_block(chapel_beats))
    (data / 'ffs0.bin').write_bytes(out)
    print('ffs0', len(out), 'bytes,', len(chapel_beats), 'chapel beats')
    rest = beat_block([b for e, b in beats(story) if e != 2])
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


if __name__ == '__main__':
    opening()
    card()
