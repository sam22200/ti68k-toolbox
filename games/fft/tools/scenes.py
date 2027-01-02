#!/usr/bin/env python3
"""Scene sets for the scene player (campaign/scene.c, campaign/ENGINE.md M2).

usage: scenes.py            ffs0, ffsq, ffs2
       scenes.py chapter    the Academy (ffs1), the scenes between the battles (CHAPTER: ffsa, ffsb), their poses (ffsr)
ffs0 (Orbonne's opening): the title strip (opening/data/ffost.bin, tools/opening_assets.py),
then the chapel (PLAY) from its stage record, tools/scene_stage.py. Layout, big-endian:
  "FSC1", the pose table's variable name (6 bytes, NUL padded: logical -> bank frame),
  u16 step count, steps of 8 bytes: kind, arg, u16 a, b, c
    TITLE  arg 0:  a = title strip (18 columns x 42 bytes: light, dark, ink rows)
    STORY  arg = first camera pan: a = picture (ZX0, 6 planes of b bytes per row x 100 rows:
           colour, colour, depth/mask, depth/mask), c = its beats (u16 count, u16 offsets
           from there; each beat as in ffost: event, actors, hold, pan, actors, speaker, text)
    NARRATE a STORY whose text is white over the shaded picture; arg bit 1: under the picture
           (tools/prologue.py), its lines cut here by '\\n'; bit 3: it comes through white, not black;
           bit 4: its flames move (tools/still_picture.py)
    CARD   a = lines (u8 count; per line x, y, colour, text NUL)
  a step's arg bit 0 on a CARD or a NARRATE: it fades in (the end of the previous program's fade out).
    CHOICE a = FCX1 record; b/c = next step for its first/second answer.
           Previous step is STORY; its final visible beat is the fitted question.
           arg is the forward destination when the record's condition is false
           (0 for an unconditional choice). Resolved choices follow the saved answer.
    BRANCH a = flag1..256; arg = expected0/1; b/c = next step on mismatch/match.
    WATER  a = water record (tools/igros_scene.py): the falls' ropes and the glints of the
           next step, which must be a STORY or a PLAY.
    FLAG   its argument the weather the event leaves (the disc's scenario table), a = flag1..256 set once the scene is over, watched or skipped: the map's `skip_flag`.
    SPLIT  a = from beat << 8 | to beat (excluded), b, c = the left and right halves' cameras, x << 8 | y:
           the next PLAY's screen in two over those beats (FACE_TO_FACE.md); first of what goes with it.
    RAIN   a = the first beat of the next step, a PLAY, on which it rains (rain.inc, the battle's).
    VIEW   arg = a view, a = the letter of a battle's route, b = the first row, c = the first byte
           column: the next PLAY's picture is that window of the battle's own bank (view_window.inc);
           its a is the sky painted where that view is blank (scene_stage.painted), 0: none. Never a second copy of a battle's map in the archive.
           arg bit 2: packed as the PLAY after it, whose picture and poses it shares; then the
           OVERLAYs with arg bit 2 stay over that picture, its people drawn in (their a, b: unused).
    TURN   arg = the first beat of the next PLAY (on a VIEW) that shows its map turning, one picture a beat, drawn live
           (campaign/scene_turn.inc: the fields); the PLAY after it opens without a fade. Before all else that goes with its PLAY.
    BLAST  a = the explosions over the next PLAY, when everything shakes, when the scenery darkens
           (tools/blast_assets.py); before its RAIN and its VIEW.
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
TITLE, STORY, CARD, NARRATE, OVERLAY, CHOICE, BRANCH, WATER, PLAY, FLAG, RAIN, VIEW, SPLIT, TURN, BLAST = 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15


def beats(story):
    """ffost's beats: (event, raw bytes) in order."""
    count = struct.unpack_from('>H', story, 0)[0]
    offs = struct.unpack_from('>%dH' % count, story, 2) + (len(story),)
    # (to the next one: a map beat has its staging behind its two texts, tools/event_staging.py)
    return [(story[a], story[a:b]) for a, b in zip(offs, offs[1:])]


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


def linked(scenes):
    """The sets of several scenes (their steps), one after the other in one variable, and their
    offsets there. A picture a later scene shows too is stored in that one only: the earlier
    set's offset runs past its own end (044 and 04c, the same mill before and after the battle)."""
    even = lambda b: b + bytes(len(b) & 1)                                                         # noqa: E731
    shown = lambda s: s[0] in (PLAY, NARRATE) and isinstance(s[2][0], bytes)                                   # noqa: E731
    last = {s[2][0]: (i, j) for i, steps in enumerate(scenes) for j, s in enumerate(steps) if shown(s)}
    away = {(i, j): last[s[2][0]] for i, steps in enumerate(scenes) for j, s in enumerate(steps)
            if shown(s) and last[s[2][0]][0] != i}
    build = lambda at: [even(scene_set('', [(k, a, [at.get((i, j), 0)] + list(f[1:]) if (i, j) in away else f)    # noqa: E731
                                            for j, (k, a, f) in enumerate(steps)])) for i, steps in enumerate(scenes)]
    sets = build({})
    head, at = 6 + 2 * (len(sets) + 1), [0]
    for s in sets:
        at.append(at[-1] + len(s))
    where = {k: at[i] + struct.unpack_from('>H', sets[i], 12 + 8 * j + 2)[0] - at[k[0]] for k, (i, j) in away.items()}
    return build(where), [head + a for a in at]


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


# The names the original writes in white over the darkened picture once the narration is read: the
# place's (SHOW_MAP_TITLE, event op 0x91: EVENT/MAPTITLE.BIN's picture of the map; in chapter I events
# 008 and 00E only), the chapter's before it (SHOW_GRAPHIC 1, 008). Per scene, its OVERLAY steps:
# (title of shared_font_assets.py TEXTS, its row) each.
PLACES = {'007': [[(5, 29), (6, 49)], [(7, 36), (8, 53)]], '00d': [[(17, 36), (18, 53)]]}


def named(sid, event, lines, pool):
    """A scene that opens on a narration (its record's `narration`: how many beats): the steps of the
    narration over the darkened picture and of the names over the same one, then scene_stage.compiled of the rest."""
    import scene_stage
    n = scene_stage.record(sid)['narration']
    first, last = (scene_stage.compiled(sid, event, lines, 'ffsr', pool, part) for part in (slice(0, n), slice(n, None)))
    return [(NARRATE, 5, first[1])] + [(OVERLAY, 4, [0, 0, bytes([len(t)] + [v for p in t for v in p])]) for t in PLACES[sid]], last


def academy(pool):
    """ffs1, the Academy (event 8), from its stage record; its poses in ffsr."""
    import scenestudio
    lines = {m: scenestudio.line_text(8, m) for m in range(15)}
    steps, last = named('007', 8, lines, pool)
    out = scene_set('', steps + [(PLAY, *last[:2])])
    (HERE / 'campaign/data/ffs1.bin').write_bytes(out)
    print('ffs1', len(out), 'bytes')


def extract_pack(raw):
    import sys
    sys.path.insert(0, str(HERE / 'tools'))
    import extract
    return extract.zx0pack.pack(raw)


def card():
    """ffs2: Gariland's name."""
    # User-requested black title background; no world-map texture on this card.
    planes=bytes([255])*4000+bytes(8000)
    out=scene_set('',[(OVERLAY,0,[extract_pack(planes),20,bytes((1,9,42))])])
    (HERE/'campaign/data/ffs2.bin').write_bytes(out);print('ffs2',len(out),'bytes')


# The chapter's scenes from their stage records, in the story's order: (scene, the event whose
# lines it speaks, the story flag + 1 it sets, 0 none). The k-th is fftscn(16 + k): its set is in `ffsa`, the 17th's in `ffsb`
# ("FSCN", u16 count, count + 1 u16 offsets, the sets), their poses together in `ffsr`. One variable
# for all: AMS keeps a folder's entries by tens, 140 bytes a battle would lose (2026-12-26).
CHAPTER = [('00d', 14, 4), ('018', 25, 5), ('01a', 27, 6), ('01c', 29, 7), ('021', 34, 0), ('025', 38, 10), ('003@6', 6, 0),
           ('044', 69, 0), ('04c', 77, 12), ('02a', 43, 14), ('02c', 45, 15), ('033', 52, 17),
           ('035', 54, 18), ('037', 56, 19), ('039', 58, 20), ('03b', 60, 21), ('04e@79', 79, 0), ('059', 90, 25)]


def chapter():
    """ffsa, ffsb and ffsr: the story scenes between the battles (tools/scene_stage.py)."""
    import sys
    import blast_assets
    import scene_stage
    sys.path.insert(0, str(HERE / 'studio'))
    import chapter_census
    import core_audit
    import scene_pack
    import scenestudio
    import still_picture
    pool = scene_pack.PoseBank({sid: scene_stage.poses(sid)[0] for sid in ['007'] + [s for c in CHAPTER for s in scene_stage.shots(c[0])]})
    sets, pictures = [], {}
    weather = {e: s['weather'] for e, s in chapter_census.Census(str(core_audit.DEFAULT_DISC)).rows.items()}
    for sid, event, flag in CHAPTER:
        steps = []
        for shot in scene_stage.shots(sid):
            ids = {b[5][0] for b in scene_stage.record(shot)['beats'] if b[5]}
            lines, names = {m: scenestudio.line_text(event, m) for m in ids}, []
            if shot in PLACES:
                names, (pan, fields, poses, water) = named(shot, event, lines, pool)
            else:
                pan, fields, poses, water = scene_stage.compiled(shot, event, lines, 'ffsr', pool)
            blast = blast_assets.step(shot)
            rain, view = scene_stage.record(shot).get('rain'), scene_stage.battle_view(shot)
            if not view:                        # one map, one view: one picture (the user, 2026-12-28)
                where = scenestudio.scene(scene_stage.whole(shot))['map'], scene_stage.record(shot)['view']
                other, picture = pictures.setdefault(where, (shot, fields[0]))
                assert picture == fields[0], ('scenes %s and %s store two pictures of map %d, view %d: give them the same trim, '
                                              'outline and window (fft-scenes owned %s)' % (other, shot, *where, shot))
            steps += (names + scene_stage.turn(shot) + scene_stage.split(shot) + ([(WATER, 0, [water])] if water else []) +
                      ([(BLAST, 0, [blast])] if blast else []) + ([(RAIN, scene_stage.record(shot).get('snow', 0), [rain])] if rain is not None else []) + ([(VIEW, view[0], view[1:])] if view else []) + [(PLAY, pan, fields)])
        sets.append(steps + still_picture.step(sid) + ([(FLAG, weather[event], [flag])] if flag else []))
    academy(pool)
    for v, few in zip('ab', (sets[:16], sets[16:])):       # sixteen a variable: a TI variable ends at 65,517 bytes
        few, at = linked(few)
        for (sid, *_), s in zip(CHAPTER['ab'.index(v) * 16:], few):
            print('scene', sid, len(s), 'bytes')
        out = b'FSCN' + struct.pack('>%dH' % (len(at) + 1), len(few), *at) + b''.join(few)
        assert len(out) <= 65517, 'ffs%s: %d bytes' % (v, len(out))
        (HERE / 'campaign/data' / ('ffs%s.bin' % v)).write_bytes(out)
        print('ffs' + v, len(out), 'bytes')
    (HERE / 'campaign/data/ffsr.bin').write_bytes(poses)
    print('ffsr', len(poses), 'bytes')


if __name__ == '__main__':
    import sys
    if sys.argv[1:] == ['chapter']:
        chapter()
        sys.exit()
    opening()
    card()
