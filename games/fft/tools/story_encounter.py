#!/usr/bin/env python3
"""A story battle after Gariland: the descriptor of its route, from the disc's own encounter.

manifest/encounters.json holds what is authored per battle: its door and route, the encounter (ENTD)
of the disc (its deployment zones, one or two, are read there too: squads()), where a unit the event places stands, the slots the
event removes before the battle ("left"), the unit the
beats watch, the view the scene and the battle open on (nobody hidden: fft-studio visibility; a sequence may have its own), and the sequences of the disc's messages played around and during the battle.
Everything else is the disc's: jobs, levels, equipment, abilities, tiles, spoils, texts.

The map's banks are the shipped route's of the same map (tools/chapter_packages.py packs a
byte-identical bank once): only the descriptor ff{route}d differs, from ff{map_route}d with

- UNIT_DEFS: the guests and enemies in ENTD order, then the player's slots (Ramza first), drawn
  at the battle's start as Gariland's are (unit_setup.inc battle_units);
- GEN_BASE/GEN_VAR with a fourth row, the monsters' (UnitDef.type 3);
- MAP_SCRIPT, the sequences (mapbeats.inc); PARTY 7 (the save's party, deployed, beats in
  ffflow's Q_STAGED: tools/flow_assets.py calls beats() here), WON, LOCATION.

A map's surface block holds its Studio set and the pool the engine draws from at each battle's
start; "own_effects" ships the set alone: that battle always plays it.

Its "fields" are the random battles of a place of the world map, from the disc's own table: one
descriptor for the formations of its roads (field()), a door each (band * 100 + 1, 2, 3; + 10: its second).

usage: story_encounter.py DISC [--data campaign/data]
"""
import argparse
import json
import shutil
import struct
from pathlib import Path

import battle
import chapter_desc
import core_audit
import extract
import scene_staging
import sky_openings
import story_text
import chapter_census
import surface_data
import unit_draws
import units

HERE = Path(__file__).resolve().parents[1]
MANIFEST = HERE / 'manifest/encounters.json'
VIEWS = ('v0', 'v1', 'v2', 'v3', 'a', 'i')     # the map's banks, as its shipped route holds them
# mapbeats.inc MS_*, and the conditions in a sequence's rot byte
MS_AFTER, MS_FADE, MS_FACE, MS_CHOICE, MS_CUE, MS_LOOK = 1, 2, 16, 32, 64, 128
MS_SKY = 128                     # (there too, the first one before the battle: down from the sky, sky_openings.py)
MS_TURNS = 128                   # (there too: everyone standing turns to the unit the camera is on)
MS_FALLS = 64                    # (in the fourth byte, with the view: map_cue.inc)
ANSWER = {None: 0, 0: 1 << 2, 1: 2 << 2}
WATCHED = {None: 0, 'up': 1 << 4, 'down': 2 << 4}
FIRST_STAGE = 16                                # st.open_stage of the first sequence
NAMED = {4: 'DELITA', 7: 'ALGUS', 0x20: 'WIEGRAF'}      # ENTD id: his body (units.CHARS, units.EXTRAS)
TYPE_MONSTER = 3
FIELD_MAX = 7                                   # fft.c: the tiles of a random formation, the field's largest for all of its
WLD_BASE, RANDOM_PTR = 0x80067000, 0x80096a40   # WLDCORE.BIN, its random battles' table
STOCKS = range(1, 6)                            # the shops' stock levels of Chapter I, which its table goes by
GEAR_DRAWN = 0xFE                               # UnitDef.eq of a field's people: drawn at their level (field_gear)
DRAWN = 0xFFFF                                  # UnitDef.learned: its abilities are drawn, with 100 JP
JOB_NEEDS, JP_LEVELS = 0x800660c4, 0x80066182   # job levels each job asks for (nibbles); JP of a job level


ANSWER_INDENT = ' ' * 9                         # the glove's place before an answer (mapcold.inc map_choice_draw)


def encounters():
    data = json.loads(MANIFEST.read_text())
    assert data['schema'] == 'FFT_ENCOUNTERS_1'
    return data['encounters']


def scenarios(attack):
    """(event, map, ENTD, first zone, second zone) of the disc's scenarios (ATTACK.OUT) that deploy a squad."""
    from chapter_census import ATTACK_BASE, SCENARIO_TABLE
    for o in range(SCENARIO_TABLE - ATTACK_BASE, len(attack) - 23, 24):
        row = struct.unpack_from('<HB4x3H', attack, o)
        if not row[0]:
            return
        if row[3]:
            yield row


def squads(attack, e):
    """The deployment zones of encounter e, read in the disc's scenario table (the second field is 0 with one zone):
    nobody writes in the manifest how many there are."""
    assert not {'squad', 'squads'} & set(e), (e['name'], 'its zones are the disc\'s: nothing to write')
    found = {(source, one, two) for _, source, entd, one, two in scenarios(attack) if entd == e['entd']}
    assert len(found) == 1, (e['name'], 'scenario records', found)
    source, one, two = found.pop()
    assert source == source_map(e), (e['name'], "another map's zones", source)
    return [one, two] if two else [one]


def print_zones(attack, wanted):
    """Every scenario's zones (or the wanted events'): their tiles, their limits, two sides or one."""
    from flow_assets import deploy_cells
    for event, source, entd, one, two in scenarios(attack):
        if wanted and event not in wanted:
            continue
        zones = []
        for k in filter(None, (one, two)):
            raw = attack[battle.SQUADS + 12 * k:][:12]
            c = deploy_cells(raw)[1]
            zones.append(f"{k}: {raw[8]} units on {' '.join(f'{x},{z}' for on, x, z in zip(*[iter(c)] * 3) if on)}")
        print(f'{event:03X} map {source:03d} ENTD {entd:3d}  {len(zones)} zone{"s"[:len(zones) - 1]}  ' + '  |  '.join(zones))


def fields(disc=None, files=None):
    """The manifest's fields; with the disc, each with its formations: per road to the place, its
    door (the band's 1, 2, 3), road, chance, ENTD and squad, the ENTD of the first tier; then, at
    door + 10, the second one a later tier adds, met one time in three from that stock level on ("since")."""
    out = json.loads(MANIFEST.read_text())['fields']
    if disc is None:
        return out
    world = disc.read(*files['WORLD/WLDCORE.BIN'])
    at = struct.unpack_from('<I', world, RANDOM_PTR - WLD_BASE)[0] - WLD_BASE
    for f in out:
        rows = [world[at + 72 * (f['location'] - 1 - 24) + 24 * k:][:24] for k in range(3)]
        rows = {r[0]: r for r in rows}
        f['formations'] = []
        for n, road in enumerate(f['roads']):
            r = rows[road]
            assert r[22] == source_map(f)
            tiers = [next(r[2 + 3 * t:][:3] for t in range(4) if r[2 + 3 * t] >= level) for level in STOCKS]
            assert {(t[1], t[2]) for t in tiers} <= {(r[3], 0xC0), (r[3], 0xE0)} and r[14] == r[15]    # (high bit first)
            one = dict(door=100 * f['band'] + 1 + n, road=road, chance=r[3], entd=r[14], squad=r[1] + 0x200, since=0)
            f['formations'].append(one)
            since = next((level for level, t in zip(STOCKS, tiers) if t[2] == 0xE0), 0)
            if since:
                f['formations'].append(dict(one, door=one['door'] + 10, entd=r[16], since=since))
    return out


def source_map(e):
    """The map of encounter e: the source map its map's route was shipped with."""
    raw = (HERE / f"campaign/data/ff{e['map_route']}d.bin").read_bytes()
    return raw[4 + 2 * chapter_desc.FIELDS.index('SOURCE_MAP') + 1]


def before_flags(s):
    """The MS_* flags of a sequence before the battle (never MS_FADE: no event fades between its lines, story_faithful.py)."""
    return scene_staging.flags(s['event'], MS_LOOK | (MS_CHOICE if 'choice' in s else 0) | (MS_FACE if s.get('split') else 0))


def follows(flags):
    """A sequence before a battle on the original's own camera (map_cue.inc MS_ON): one at a time, never split."""
    return flags & ~(MS_CHOICE | MS_FADE) == MS_LOOK


def is_staged(s):
    """Its lines follow the original's camera and ways (map_cue.inc MS_ON, tools/event_staging.py)."""
    return s['when'] == 'before' and follows(before_flags(s))


def beats(e, evt, gone={}, staged={}):
    """Its beats (beats.inc): a sequence's messages share the beat event FIRST_STAGE + index. A
    choice is the last beat of its sequence: in the speaker's mouth, its two answers, a row each. `staged`:
    {(sequence, message): (slot + 1 the camera is on, the bytes behind the text)} (event_staging.py)."""
    out = []
    for i, s in enumerate(e['script']):
        head = bytes((FIRST_STAGE + i, 0, 0, 0))
        for m in s['messages']:
            name, text = story_text.message(evt, s['event'], m)
            name = s.get('speakers', {}).get(str(m), name)
            if name in s.get('who', {}):                # his slot: the cue's camera goes to him (BEAT_WHO)
                head = bytes((FIRST_STAGE + i, s['who'][name] + 1 << 4, 0, 0))
            on, way = staged.get((i, m), (0, b''))
            out.append((bytes((FIRST_STAGE + i, on << 4, 0, 0)) if on else head) + name.encode() + b'\0' + text.encode() + b'\0' + way)
        if s['when'] == 'after' and gone.get(s['event'], 0) >= len(s['messages']):    # the enemies leave after its
            out.append(bytes((FIRST_STAGE + i, 0, 1, 0)) + bytes(2))                   # last line: a beat without a word
        if 'choice' in s:
            name, _ = story_text.message(evt, s['event'], s['choice'])      # (its text: too wide a menu)
            on, way = staged.get((i, s['choice']), (0, b''))
            out.append(bytes((FIRST_STAGE + i, on << 4, 0, 0)) + name.encode() + b'\0' +
                       '\n'.join(ANSWER_INDENT + a for a in s['answers']).encode() + b'\0' + way)
    return out


def turned(disc_path):
    """The events that turn everyone to a unit before their first line, as the disc has it: FACE_UNIT
    (0x53) or FACE_TILE (0x69) on a group (0x100 + battle_script_filter_unit_id_by_mode's mode) instead
    of a unit."""
    out = set()
    for event, s in chapter_census.Census(disc_path).scripts.items():
        for op, a in s['ops']:
            if op == chapter_census.MESSAGE:
                break
            if op == 0x53 and a[3] == 1 or op == 0x69 and a[1] == 1:
                out.add(event)
    return out


def endings(disc_path):
    """{event: (unit ids raised, the id of who kneels to say their line, who the field turns to, who is
    held down on one knee before the first line: UNIT_ANIM 0x24)}, what
    its script does with people before and between the lines (skill fft-story-battle, "The end of
    every battle"), and the pause before the first line (pause): INFLICT_STATUS (0x92) mode 0 raises one who is KO with 1 HP, crouched; UNIT_ANIM
    (0x11) 0x16 on one person is the crouch; FACE_UNIT / FACE_TILE on a group: an id, or a tile (x, z)."""
    out = {}
    for event, s in chapter_census.Census(disc_path).scripts.items():
        raised, kneels, to, low, said = [], None, None, None, 0
        for op, a in s['ops']:
            said += op == chapter_census.MESSAGE
            if op == 0x92 and not a[2]:
                raised.append(a[0])
            elif op == 0x11 and not a[1] and a[2] == 0x16 and not a[3] and said:
                kneels = a[0]
            elif op == 0x11 and not a[1] and a[2] == 0x24 and not a[3] and not said:
                low = a[0]
            elif op == 0x53 and a[3] == 1 and not said:
                to = a[0]
            elif op == 0x69 and a[1] == 1 and not said:
                to = a[2], a[3]
        out[event] = raised, kneels, to, low, pause(s['ops'])
    return out


def pause(ops):
    """How long the source leaves the field quiet after the battle, by 8 of our steps (map_cue.inc QUIET), 15 at
    most: its script's waits, camera moves and status changes up to the first line, in frames of 60, from the last
    camera move on (the Mandalia of a KO Algus first looks at him twice)."""
    import chapter_census
    t = camera = status = seen = 0
    for op, a in ops:
        if op == chapter_census.MESSAGE:
            return min(15, (t + 8) // 16)
        if op == 0xf1:                                          # WAIT
            t += a[0] | a[1] << 8
        elif op == 0x19:                                        # CAMERA: its last word, the frames it takes
            t = 0 if seen else t
            seen, camera = 1, t + (a[14] | a[15] << 8)
        elif op == 0x92:                                        # INFLICT_STATUS
            status = t + (a[3] | a[4] << 8)
        elif op == 0xe5 and a[0] in (4, 67):                    # wait for the camera, for the status
            t = max(t, camera if a[0] == 4 else status)
    return 0


def ending(event, slots, ends):
    """The 4 bytes an after sequence has behind the script (map_cue.inc MS_MORE); `slots`: unit id -> slot."""
    raised, kneels, to, *_ = ends[event]
    who = sum({1 << slots[i] for i in raised if i in slots}) | (slots[kneels] + 1 << 12 if kneels in slots else 0)
    return struct.pack('>H2B', who, *(to if isinstance(to, tuple) else (slots.get(to, 255), 255)))


def leaves(disc_path):
    """{event: lines said before every enemy leaves the field}: CALL_FUNCTION (0x43) 4, the source's
    battle_script_blue_remove_all_enemy_units. Until then, and in the other events, they stay as the
    battle left them, lying or standing."""
    import chapter_census
    out = {}
    for event, s in chapter_census.Census(disc_path).scripts.items():
        said = 0
        for op, a in s['ops']:
            said += op == chapter_census.MESSAGE
            if op == 0x43 and a[0] == 4:
                out.setdefault(event, said)
    return out


def script(e, turns=(), skies=(), gone={}, slots={}, ends={}, staged={}):
    """MAP_SCRIPT: the watched unit's slot + 1, the count, 8 bytes a sequence, then 4 more each (ending)."""
    out = bytes((e.get('watch', -1) + 1, len(e['script'])))
    cues = []
    for i, s in enumerate(e['script']):
        flags = before_flags(s) if s['when'] != 'during' else MS_CUE | MS_LOOK | (MS_FACE if s.get('split') else 0)   # split: face to face (mapcold.inc)
        flags |= MS_AFTER if s['when'] == 'after' else 0
        view = s.get('view', e['view'])
        if (i, s['messages'][0]) in staged:
            view = staged[i, s['messages'][0]][1][0] & 3
        # a cue's own condition (map_cue.inc): whose turn (the watched unit's), after the cue before it, his share of HP; its
        # speakers stand
        cue = (gone.get(s['event'], -1) + 1 | ends[s['event']][4] << 4 if s['when'] == 'after' else
               (s.get('turn', e['watch']) if s['when'] == 'during' else 0) | s.get('hp', 100) // 25 << 5)
        assert 'who' in s or not s.get('falls'), 'a beaten speaker is hidden after the battle unless told (who)'
        assert s.get('hp', 25) in (25, 50, 75) and (s['when'] == 'during' or not {'turn', 'next', 'after', 'hp'} & set(s))
        follows = 0x8000 if s.get('next') else 0    # the cues it waits for (events), one to four back: bits 15 to 12
        if s['when'] == 'during':
            if s.get('answer') != 1:                # (the second answer's shares the bit of the one before it)
                cues.append(s['event'])
            for ev in s.get('after', ()):
                back = len(cues) - 1 - cues.index(ev)
                assert 1 <= back <= 4, (e['name'], ev)
                follows |= 1 << 16 - back
        out += struct.pack('>6BH', FIRST_STAGE + i, FIRST_STAGE + i, flags,
                           (0 if s['when'] == 'during' else view) | (MS_FALLS if s.get('falls') else 0) |
                           (MS_TURNS if s['when'] == 'after' and s['event'] in turns else 0) |
                           (MS_SKY if not i and s['when'] == 'before' and s['event'] in skies else 0) | ANSWER[s.get('answer')] | WATCHED[s.get('watched')], cue, s['look'],
                           sum(1 << k for k in s.get('who', {}).values()) | follows)
    assert len(cues) <= 7, e['name']                # (st.cue)
    low = [0] * len(e['script'])                    # before the battle: the slot + 1 of who is on one knee until it starts
    for i, s in enumerate(e['script']):
        if s['when'] == 'before':
            low[i] = slots.get(ends[s['event']][3], -1) + 1 or (low[i - 1] if i else 0)
    return out + b''.join(ending(s['event'], slots, ends) if s['when'] == 'after' else struct.pack('>2H', k << 12, 0)
                          for s, k in zip(e['script'], low))


def body_of(rec, names):
    """UnitDef.gfx of an ENTD record: 255 a monster (its job's bank)."""
    if rec[10] >= 94:
        return 255
    name = NAMED.get(rec[0]) or units.job_body(rec[10] - 0x4A, 'M' if rec[1] & 0x80 else 'F')
    return names.index(name)


def candidates(d, rec, level, never=()):
    """Per UnitDef slot, its item, or the two the draw chooses between (255: none);
    `never`: the encounter's "never", which of three candidates goes to the extras (third())."""
    if rec[10] >= 94:                               # a monster wears nothing
        return bytes((255,)) * 10
    out = bytearray()
    for k, cat in enumerate((0x20, 0x10, 0x08, 0x80, 0x40)):
        v = rec[18 + k]
        items = [] if v == battle.NONE else [v]
        if v == battle.RANDOM:
            items = d.candidates(rec[10], level, cat)
            if len(items) > 2:
                items = [i for i in items if i not in never]
            if len(items) > 2:
                raise ValueError(f'{len(items)} candidates for one slot: the draw holds two')
        out += bytes((items + [255, 255])[:2])
    return out


def third(d, rec, never):
    """(slot, item) of the third candidate of the slots the source draws among three."""
    if rec[10] >= 94:
        return []
    out = []
    for k, cat in enumerate((0x20, 0x10, 0x08, 0x80, 0x40)):
        items = d.candidates(rec[10], rec[3], cat) if rec[18 + k] == battle.RANDOM else []
        if len(items) > 2:
            out += [(k, i) for i in items if i in never]
    return out


def drawn_with(d, rec):
    """UnitDef.learned of a unit whose abilities are drawn: DRAWN less its job's JP over 100, in
    fifties (fft.c DEF_DRAW_JP). The JP are those of its level in that job (main_unit_calculate_
    abilities): the record's for the job it unlocks, what that one asks for elsewhere, else 1."""
    own = rec[10] - 0x4A if rec[10] >= 0x4A else 0      # a story character's: the base job's
    top = rec[8]
    if top == own:
        level = rec[9] & 15
    else:
        need = d.at(JOB_NEEDS + 10 * (top - 1), 10)[own // 2] if top else 0
        level = need & 15 if own & 1 else need >> 4
    jp = struct.unpack('<9H', d.at(JP_LEVELS, 18))[max(level, 1)]
    step, rest = divmod(jp - 100, 50)
    assert not rest and step < 64
    return DRAWN - step


def unit(d, rec, names, place, never=()):
    """A guest's or an enemy's 28-byte UnitDef from its ENTD record."""
    job, monster = rec[10], rec[10] >= 94
    drawn = lambda v: 0 if v > 100 else v           # 0: Brave, Faith and birthday are drawn
    day = 0
    if rec[4] not in (0, battle.RANDOM) and rec[5] not in (0, battle.RANDOM):
        day = struct.unpack('<13H', d.at(0x800661ce, 26))[rec[4]] + rec[5]
    job_set = d.job(job)['set'] if rec[0x1d] in (0, battle.NONE) else rec[0x1d]
    known = sum(1 << k for k, a in enumerate(d.skillset(job_set)) if a)
    # a monster knows its own techniques (the first three of its set), nothing is drawn
    learned, draw = (known & 7, 0) if monster else (drawn_with(d, rec), known)
    if not monster and rec[0x1d] not in (0, battle.NONE):
        learned, draw = known, 0    # a set of its own (Wiegraf): known whole (main_unit_calculate_abilities)
        assert known <= DRAWN - 64
    x, z, face = place or (rec[25], rec[26], rec[27] & 3)
    team = battle.TEAM_ENEMY if (rec[24] >> 4 & 3) == 1 else battle.TEAM_GUEST
    kind = TYPE_MONSTER if monster else battle.T_MALE if rec[1] & 0x80 else battle.T_FEMALE
    level = 1 if rec[3] == 254 else rec[3]          # 254: the party's (unit_extra.inc)
    out = bytes((body_of(rec, names), job, kind, level, drawn(rec[6]), drawn(rec[7]))) + struct.pack('>H', day)
    out += bytes((x, z, battle.FACE[face], team)) + candidates(d, rec, level, never) + bytes((job_set, battle.reaction_code(rec)))
    return out + struct.pack('>2H', learned, draw)


def field_tiles(d, entd):
    """An encounter's tiles in its records' order: per tile, the records that may stand there. The
    source draws each record's presence (always, or one time in two) and leaves out one whose
    tile is taken: the first present of a tile's records is the one that fights."""
    tiles = {}
    for s in range(16):
        r = d.entd(entd, s)
        if r[0] and r[24] & 0xC0:
            tiles.setdefault((r[25], r[26]), []).append(r)
    for t, rs in tiles.items():
        assert len(rs) <= 2 and not any(r[24] & 0x80 for r in rs[:-1])
        assert all(r[3] == 254 for r in rs)     # at the party's level
    assert len(tiles) <= FIELD_MAX
    return list(tiles.values())


def field(f, d, names):
    """What follows UNIT_DEFS in a field's descriptor (field_battle.inc field_draw), the units of
    UNIT_DEFS itself, and the records' lists (unit_draws.py), which follow the extras' own block: the
    counts of formations and of records, a formation's door % 100 each (even), per formation a pair a slot
    (record + 1, bit 7: one time in two; 0 nobody), then the records: a UnitDef, its trophy and money, its
    five bytes of extras (the lists' place from the first list) and 0."""
    pool, pairs, lists = [], b'', b''
    drawn = [field_tiles(d, e['entd']) for e in f['formations']]
    slots = max(map(len, drawn))
    for tiles in drawn:
        for rs in tiles + [[]] * (slots - len(tiles)):
            two = []
            for r in rs:
                raw = bytearray(unit(d, r, names, None) + bytes(r[30:32]))
                if r[10] < 94:                      # people: their gear at the level they will have
                    for k in range(5):
                        if r[18 + k] == battle.RANDOM:
                            raw[12 + 2 * k:14 + 2 * k] = GEAR_DRAWN, 255
                    row, look, own = unit_draws.unit(d, r)
                    assert look is None and not row[0] & unit_draws.IMMORTAL
                    if own:
                        if own not in lists:
                            lists += own
                        row = row[:4] + bytes((lists.index(own) // 2 + 1,))
                        assert lists.index(own) % 2 == 0
                    raw += row + b'\0'
                else:
                    raw += bytes(6)
                raw = bytes(raw)
                if raw not in pool:
                    pool.append(raw)
                two.append(pool.index(raw) + 1 | (0 if r[24] & 0x80 else 0x80))
            pairs += bytes((two + [0, 0])[:2])
    assert len(pool) < 127
    first = drawn[0]
    people = [(r[8], r[9], r[1]) for r in pool if r[1] < 94]
    assert len(people) == len(set(people))          # (unit_extra.inc finds a person's record by tile and job)
    tags = bytes(e['door'] % 100 for e in f['formations'])
    head = bytes((len(f['formations']), len(pool))) + tags + bytes(len(tags) & 1)
    return [first[k % len(first)][0] for k in range(slots)], head + pairs + b''.join(pool), lists


def descriptor(e, raw, d, limit, turns=(), skies=(), gone={}, ends={}, staged={}):
    body, _ = surface_data.detach_descriptor(raw)
    body = bytearray(body)
    at = {n: 4 + 2 * i for i, n in enumerate(chapter_desc.FIELDS)}
    get = lambda n: struct.unpack_from('>H', body, at[n])[0]

    def put(name, value):
        if isinstance(value, bytes):
            body.extend(bytes(len(body) & 1))
            value, data = len(body), value
            body.extend(data)
        struct.pack_into('>H', body, at[name], value)

    if e.get('own_effects'):
        assert body[get('SURF_FX')], e['name']
        body[get('SURF_FX') + 1] &= 0x7F            # surface_fx.effects_block: no draw follows
    names = [n for n, _, _ in units.CHARS + units.EXTRAS]
    # the player's slots: the shipped route's Ramza and recruits (Gariland's), any tile: deployed
    old = [bytes(body[get('UNIT_DEFS') + 28 * i:][:28]) for i in range(get('UNIT_COUNT'))]
    ramza = next(u for u in old if u[2] == battle.T_RAMZA)
    recruit = next(u for u in old if u[11] == battle.TEAM_PLAYER and u[2] != battle.T_RAMZA)
    behind = b''
    if 'formations' in e:
        records, behind, lists = field(e, d, names)
    else:
        records = [d.entd(e['entd'], s) for s in range(16)]
    placed = {int(k): v for k, v in e.get('placed', {}).items()}
    source = [(s, r) for s, r in enumerate(records) if r[0] and s not in e.get('left', ())]
    defs = [unit(d, r, names, placed.get(s), e.get('never', ())) for s, r in source]
    spoils = [bytes(r[30:32]) for _, r in source]
    ramza_at = len(defs)
    defs += [ramza] + [recruit] * (limit - 1)
    spoils += [bytes(2)] * limit
    if len(defs) > 13:
        raise ValueError(f"{e['name']}: {len(defs)} units")
    base, var, _ = d.gen(TYPE_MONSTER)
    put('GEN_BASE', bytes(body[get('GEN_BASE'):][:15]) + bytes(base))
    put('GEN_VAR', bytes(body[get('GEN_VAR'):][:15]) + bytes(var))
    put('UNIT_DEFS', b''.join(defs) + behind)
    extra = unit_draws.block(d, [None] * len(defs)) + lists if 'formations' in e else unit_draws.block(
        d, [r for _, r in source] + [None] * limit, ramza_at, [records[s] for s in e.get('left', ())],
        [(i, k, item) for i, (_, r) in enumerate(source) for k, item in third(d, r, e.get('never', ()))])
    put('UNIT_REWARDS', b''.join(spoils) + extra)
    slots = {1: ramza_at, **{r[32]: i for i, (_, r) in enumerate(source)}}
    put('MAP_SCRIPT', script(e, turns, skies, gone, slots, ends, staged) if 'script' in e else 0)
    for name, value in dict(UNIT_COUNT=len(defs), RAMZA=ramza_at, PARTY=1 | 2 | 4 | (8 if behind else 0) | (16 if extra else 0), WON=e.get('won', 0),
                            LOCATION=e['location'], START=0, UNIT_RAW=0, UNIT_NAMES=0).items():
        put(name, value)
    return bytes(body)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('disc', nargs='?', default=str(core_audit.DEFAULT_DISC))
    ap.add_argument('--data', type=Path, default=HERE / 'campaign/data')
    ap.add_argument('--zones', nargs='*', metavar='EVENT', help='only print the deployment zones: these events (hex), or all')
    args = ap.parse_args()
    if args.zones is not None:
        disc, files = extract.disc_files(args.disc)
        return print_zones(disc.read(*files['EVENT/ATTACK.OUT']), {int(v, 16) for v in args.zones})
    d = battle.Disc(args.disc)
    disc, files = extract.disc_files(args.disc)
    attack = disc.read(*files['EVENT/ATTACK.OUT'])
    import event_staging                            # (it reads this module)
    staging = event_staging.Staging()
    turns, skies, gone, ends = turned(args.disc), sky_openings.sky_events(args.disc), leaves(args.disc), endings(args.disc)
    for e in encounters() + fields(disc, files):
        raw = (args.data / f"ff{e['map_route']}d.bin").read_bytes()
        source = source_map(e)
        size = lambda k: attack[battle.SQUADS + 12 * k + 8]
        if 'formations' not in e:                       # one zone, or two, each on its side of the map
            limit = sum(map(size, squads(attack, e)))
            assert limit <= 5
        else:
            limits = {size(x['squad']) for x in e['formations']}
            assert len(limits) == 1
            limit = limits.pop()
        terrain, geometry, _ = surface_data.terrain(disc, files, source)
        body = surface_data.attach_descriptor(descriptor(e, raw, d, limit, turns, skies, gone, ends, staging.staged(e)), surface_data.encode(
            terrain, geometry['width'], geometry['height'], with_terrain=True))
        (args.data / f"ff{e['route']}d.bin").write_bytes(bytes(body))
        for s in VIEWS:                                 # (a map may keep two views of its four)
            if (args.data / f"ff{e['map_route']}{s}.bin").exists():
                shutil.copyfile(args.data / f"ff{e['map_route']}{s}.bin", args.data / f"ff{e['route']}{s}.bin")
        print(f"ff{e['route']}d {len(body)} bytes: {e['name']}, {limit} to deploy")


if __name__ == '__main__':
    main()
