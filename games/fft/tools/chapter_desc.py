#!/usr/bin/env python3
"""A chapter's descriptor (campaign/ENGINE.md, M1): the per-chapter numbers the engine used to
take from generated headers, as one small archived variable read at load.

usage: chapter_desc.py opening|campaign ...
Reads <chapter>/data/{battle,interface,map}.h and the actor offsets (opening/data/units.h,
campaign/data/actors.h); writes <chapter>/data/<ffod|ffgd>.bin and the shared layout
chapter.h (CD_* word indices, identical for every chapter). Layout: "FCD5", then u16
fields (FIELDS), then the small tables (u8 rows; zodiac_days u16), each at a field's
byte offset from the start of the descriptor (0: the chapter has none).
"""
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

import scene_staging

HERE = Path(__file__).resolve().parents[1]
# The view tags this reads: ragged R4/R5 and the banded R6-RD the same views
# become (tools/band_views.py, extract.BANDED_VIEWS). The second tag of each
# pair is the 44-byte rows, the first the 40-byte rows.
VIEW_TAGS = (b'R4', b'R5', b'R6', b'R7', b'R8', b'R9', b'RA', b'RB', b'RC', b'RD')
WIDE_VIEWS = (b'R5', b'R7', b'R9', b'RB', b'RD')
# Numbers: header #define name (None: computed here)
NUMBERS = [('NABIL', 'NABIL'), ('NSET', 'NSET'),
           ('SET_BASIC', 'SET_BASIC'), ('NRSM_PRE', 'NRSM_PRE'), ('DEFEND_JP', 'DEFEND_JP'),
           ('DEFEND_RATE', 'DEFEND_RATE'), ('NBAG', 'NBAG'), ('MAP_H', 'MAP_H'), ('MAP_W', 'MAP_W'),
           ('ACTOR_ARMED', 'ACTOR_ARMED'), ('ACTOR_OBJECTS', 'ACTOR_OBJECTS'),
           ('SC_H', None), ('SC_TOP', None)]
# Rows cut above the scenery of every view (tools/campaign_assets.py TOP); SC_H is measured
# on the views themselves (Orbonne's are cut at the bottom by tools/opening_assets.py).
SC_TOP = {'opening': 0, 'campaign': 16}
VIEW = {'opening': 'ffov1', 'campaign': 'ffgv1'}
# Interface offsets; PORTRAITS instead selects its ID directory in shared FCP2.
IGFX = [('ABILITIES', 'abilities'), ('SKILL_SETS', 'skill_sets'),
        ('UNIT_DEFS', 'unit_defs'), ('PORTRAITS', 'UI_PORTRAITS'), ('MALE', 'UI_MALE'),
        ('FEMALE', 'UI_FEMALE'), ('TILES', 'UI_TILES'), ('UNIT_RAW', 'OPENING_RAW'),
        ('UNIT_NAMES', 'OPENING_NAMES')]
# Small tables stored in the descriptor: field, header array, element type
TABLES = [('RSM_PRE', 'rsm_pre', 'B'), ('BAG_INIT', 'bag_init', 'B'), ('GEN_BASE', 'gen_base', 'B'),
          ('GEN_VAR', 'gen_var', 'B'), ('ZODIAC_DAYS', 'zodiac_days', 'H'),
          ('ZODIAC_COMPAT', 'zodiac_compat', 'B'), ('UNIT_ZODIAC', 'opening_zodiac', 'B'),
          ('CHARGE_TICKS', 'opening_charge_ticks', 'B'),
          ('SET_POS', 'set_pos', 'B'), ('SET_ID', 'set_ids', 'B'), ('BAG_ITEM', 'bag_items', 'B'), ('RSM_POS', 'rsm_pos', 'B')]
# WATER: the map's water glints per view (fft.c make_glints): Orbonne's from its ffoi,
# Gariland's computed by the engine itself (campaign/water_dump.c).
# MAP_SCRIPT: the beats played on the battle map (fft.c mapbeats.inc): the unit a cue waits
# for (slot + 1), the count, then per sequence its stage, the beats' event, MS_* flags (1 after,
# 2 fades in, 4 actors placed by the beats, 8 camera set, 16 face to face: from the scene's
# Studio record, scene_staging.py; 64 a cue, 128 the camera on a unit: map_cue.inc), rot, s16
# camx (a unit's slot; a cue: << 8, map_cue.inc's fifth byte: Ramza's turn, any HP), camy (a cue: the slots that must stand)
MS_AFTER, MS_FADE, MS_PLACED, MS_CAMERA, MS_CUE, MS_LOOK, STANDING = 1, 2, 4, 8, 64, 128, 16
MS_TURNS = 128                                  # in the rot byte, after: everyone turns (map_cue.inc)
MS_SKY = 128                                    # in the rot byte: down from the sky first (sky_openings.py)
# Orbonne's rot 2: the source's view from its first line to its last (yaw 0xE00; the tower's picture is that view's)
SCRIPT = {'opening': [(3, 4, MS_LOOK | MS_FADE, 2, 0, 1),                     # the gate, from the scene (its lines: event_staging.py)
                      (6, 5, MS_LOOK, 2, 0, 2),                     # on from it: the banter
                      # won: on from the battle's picture, the abduction's first lines (event 6), where the
                      # fight left everyone; then all turn to the chapel's back door, +z (ROTATE_UNIT 8)
                      (4, 6, MS_AFTER | MS_LOOK, MS_TURNS, 1, 3 << 12)],
          # Gariland's three moments, as the disc's: the thief's line before the battle (event 10), the
          # quarrel at Ramza's first turn, Delita and the thief standing (11), Ramza's word after it (12)
          'campaign': [(3, 10, MS_FADE | MS_LOOK, 1, 1, 0), (6, 11, MS_CUE | MS_LOOK, STANDING, (4 << 5 | 6) - 256 << 8 | 1, 0b1000011),
                       (4, 12, MS_AFTER | MS_LOOK, 0, 1 << 8 | 6, 0)]}
SKY_ART = {'opening': 'sky_art.bin'}            # Orbonne's tower (opening/Makefile)
WATCH = {'opening': 0, 'campaign': 7}           # the unit a cue waits for (map_cue.inc): its slot + 1
# Per chapter (campaign/ENGINE.md M4): Ramza's unit, a unit's frame cost (k cycles: Orbonne's
# dry shader, Gariland's water check); per sprite (units.h UG_*) its portrait (0: the same
# index) and whether it is a Chemist's body (armed frames, Status)
RAMZA = {'opening': 0, 'campaign': 6}
# The source's ids (ENTD byte 32) of the people its after-battle events move, and their slots here
UNIT_IDS = {'opening': {2: 0, 52: 1, 23: 2}, 'campaign': {1: 6, 4: 0}}
UNIT_K = {'opening': 16, 'campaign': 20}
START = {'opening': 1, 'campaign': 0}           # 1: a story start (opening.inc), 0: the battle at once
# The campaign save (campaign/save.h): PARTY bit 1, the player's units are the campaign's party
# (written at the victory; Orbonne's are not: the flashback starts a new party), bit 2 they come
# from the save (the battles after Gariland, which creates it), bit 4 a staged battle: deployed by
# the player, its beats in ffflow (campaign/flow.h Q_STAGED, tools/story_encounter.py); WON, the story
# flag + 1 its victory sets (0 none). SET_POS, BAG_ITEM, DEFEND_ID, EQUIP_CHANGE_ID: FFT's ids of
# the chapter's skill sets (SET_ID) and their entries (their learned bit), bag slots and supports (a unit's job and
# equipment are FFT ids, the shared tables ffcj);
# RSM_POS, EQUIP_CHANGE_POS: the learned bits of the reactions and supports a unit draws.
PARTY = {'opening': 0, 'campaign': 1 | 4}
LOCATION = {'opening': 19, 'campaign': 7}       # its world map location: FFT id + 1 (Orbonne, Gariland)
SOURCE_MAP = {'opening': 56, 'campaign': 22}   # original terrain/Move-Find identity, independent of world location
# SOURCE_MAP's high byte: the scenario's weather, ATTACK.OUT byte 3 & 7 (FFT's
# attack_load_scenario_conditionals: 0/1 none, 2 rain, 3 storm, 4 strong storm; a map's snow
# flag turns 2..4 into snow, none here). The battle draws rain from it (rain.inc); readers of
# the source map take the low byte. ENTD: the encounter whose scenario rows hold it.
ENTD = {'opening': 387, 'campaign': 388}
WON = {'opening': 1, 'campaign': 2}
SAVE_IDS = ('DEFEND_ID', 'EQUIP_CHANGE_ID', 'EQUIP_CHANGE_POS')
FIELDS = [f for f, _ in NUMBERS] + [f for f, _ in IGFX] + [f for f, _, _ in TABLES] + \
    ['WATER', 'MAP_SCRIPT', 'RAMZA', 'UNIT_K', 'GFX_PORTRAIT', 'GFX_CHEMIST', 'START',
     'PARTY', 'WON', 'LOCATION'] + list(SAVE_IDS) + ['DRAW_BASIC', 'UNIT_COUNT', 'UNIT_REWARDS', 'SOURCE_MAP',
     'NODE_XZ', 'SURF_FX', 'MOVE_SEEN']
NAMES = {'opening': 'ffod', 'campaign': 'ffgd'}


def unzx0(stream):
    with tempfile.TemporaryDirectory() as d:
        src = Path(d) / 'i'; dst = Path(d) / 'o'; src.write_bytes(stream)
        subprocess.run([HERE.parents[1] / 'tools/bin/dzx0', '-f', src, dst], check=True, capture_output=True)
        return dst.read_bytes()


def numbers(text, values):
    """Evaluate #define name <expr> for simple numeric expressions (NUNIT-sized tables)."""
    for name, expr in re.findall(r'#define (\w+) ([^\n/]+)', text):
        expr = expr.strip().rstrip('UL')
        try:
            values[name] = int(eval(expr.replace('UL', ''), {}, dict(values)))
        except Exception:
            pass
    return values


def table(text, name, values):
    m = re.search(r'\b' + name + r'((?:\[[^]]*\])+)(?:\s*__attribute__\(\(unused\)\))?\s*=\s*\{', text)
    if not m:
        return None
    depth, at = 0, m.end() - 1                 # the balanced initializer (several per line)
    for end in range(at, len(text)):
        depth += text[end] == '{'
        depth -= text[end] == '}'
        if not depth:
            break
    init = text[at:end + 1]
    dims = [int(eval(d, {}, dict(values))) for d in re.findall(r'\[([^]]*)\]', m[1])]
    count = 1
    for d in dims:
        count *= d

    def flat(s):
        """Nested braces, zero-padded per row (C initializer rules for these tables)."""
        s = s.strip()
        if not s.startswith('{'):
            return [int(s, 0)]
        inner, depth, parts, at = s[1:-1], 0, [], 0
        for i, c in enumerate(inner):
            depth += c == '{'
            depth -= c == '}'
            if c == ',' and depth == 0:
                parts.append(inner[at:i]); at = i + 1
        parts.append(inner[at:])
        return [x for p in parts if p.strip() for x in flat(p)]

    def shaped(s, dims):
        s = s.strip()
        if len(dims) == 1:
            row = flat(s)
            return row + [0] * (dims[0] - len(row))
        inner = s[1:-1]
        depth, parts, at = 0, [], 0
        for i, c in enumerate(inner):
            depth += c == '{'
            depth -= c == '}'
            if c == ',' and depth == 0:
                parts.append(inner[at:i]); at = i + 1
        parts.append(inner[at:])
        rows = [shaped(p, dims[1:]) for p in parts if p.strip()]
        size = 1
        for d in dims[1:]:
            size *= d
        out = [x for r in rows for x in r]
        return out + [0] * (dims[0] * size - len(out))

    out = shaped(init, dims)
    assert len(out) == count, (name, dims, len(out))
    return out


def build(chapter):
    folder = HERE / chapter / 'data'
    maps = folder / 'map.h'                    # Gariland's is the root map.h
    texts = [(folder / n).read_text() for n in ('battle.h', 'interface.h')]
    texts.append((maps if maps.exists() else HERE / 'map.h').read_text())
    actors = folder / ('units.h' if chapter == 'opening' else 'actors.h')
    texts.append(actors.read_text())
    values = {'SET_N': 6}                    # legacy extractor records; converted below
    for t in texts:
        numbers(t, values)
    offsets = {}
    for t in texts:
        offsets.update({k: int(v) for k, v in re.findall(r'#define (\w+) \(\(const \w+ \*\)\(igfx \+ (\d+)UL\)\)', t)})
        offsets.update({k: int(v) for k, v in re.findall(r'#define ((?:UI|OPENING)_\w+) (\d+)UL', t)})
    unit_count=values['NUNIT']
    limit=int(re.search(r'^#define FFT_CORE_UNIT_MAX (\d+)',(HERE/'core_limits.h').read_text(),re.M)[1])
    if not 1<=unit_count<=limit:
        raise ValueError(f'{chapter}: {unit_count} actors exceed the accepted1..{limit} envelope')
    head = b'FCD5' + bytes(2 * len(FIELDS))
    body = bytearray(head)
    fields = {}
    fields['UNIT_COUNT']=unit_count
    values['SC_TOP'] = SC_TOP[chapter]
    # RAGGED R4/R5 OR BANDED R6-R9, because the descriptor is rebuilt from views
    # that `tools/view_split.py` has already converted IN PLACE. This asked for a
    # ragged view and nothing else, so any later touch of `core_limits.h` -- a
    # dependency of this rule -- failed with "ffgv1 is not a ragged view" on a
    # tree that was perfectly correct (2026-12-02). The two numbers read here are
    # the same in both forms: word 1 stays the RAW colour length and word 3 the
    # ragged depth (`view_format.h`, `tools/band_views.py`), and the tag carries
    # the row width -- R5/R7/R9/RB/RD are the 44-byte rows.
    view = (folder / (VIEW[chapter] + '.bin')).read_bytes()
    if view[:2] not in VIEW_TAGS:
        raise ValueError(f'{chapter}: {VIEW[chapter]} is neither a ragged R4/R5 view '
                         f'nor a banded R6-RD one (tools/view_split.py)')
    values['SC_H'] = int.from_bytes(view[2:4], 'big') // (88 if view[:2] in WIDE_VIEWS else 80)
    depth_max=int(re.search(r'^#define FFT_CORE_DEPTH_MAX (\d+)',(HERE/'core_limits.h').read_text(),re.M)[1])
    for rot in range(4):
        v=(folder / (VIEW[chapter][:-1] + str(rot) + '.bin')).read_bytes()
        if v[:2]!=view[:2] or int.from_bytes(v[6:8],'big')>depth_max:
            raise ValueError(f'{chapter}: view {rot} depth {int.from_bytes(v[6:8],"big")} exceeds the core\'s {depth_max} bytes')
    for f, name in NUMBERS:
        fields[f] = values[name or f]
    for f, name in IGFX:
        fields[f] = offsets.get(name, 0)
    text = '\n'.join(texts)
    for f, name, typ in TABLES:
        rows = table(text, name, values)
        if rows is None:
            fields[f] = 0; continue
        if len(body) & 1:
            body.append(0)
        fields[f] = len(body)
        body += struct.pack('>%d%s' % (len(rows), typ), *rows)
    water = water_block(chapter, folder, offsets)
    if water:
        if len(body) & 1:
            body.append(0)
        fields['WATER'] = len(body); body += water
    else:
        fields['WATER'] = 0
    fields['MAP_SCRIPT'] = 0
    if chapter in SCRIPT:
        if len(body) & 1:
            body.append(0)
        fields['MAP_SCRIPT'] = len(body)
        body += struct.pack('>2B', WATCH[chapter], len(SCRIPT[chapter]))
        faces = scene_staging.face_events()
        import sky_openings
        import story_encounter
        disc = str(sky_openings.core_audit.DEFAULT_DISC)
        skies, gone, ends = sky_openings.sky_events(), story_encounter.leaves(disc), story_encounter.endings(disc)
        for i, seq in enumerate(SCRIPT[chapter]):   # MS_FACE (16): the scene record's staging (scene_staging.py)
            if seq[2] & MS_AFTER:               # (the fifth byte: story_encounter.leaves, pause)
                seq = seq[:4] + (struct.unpack('>h', bytes((gone.get(seq[1], -1) + 1 | ends[seq[1]][4] << 4, seq[4] & 255)))[0],) + seq[5:]
            body += struct.pack('>4B2h', seq[0], seq[1], seq[2] if story_encounter.follows(seq[2]) else scene_staging.flags(seq[1], seq[2], faces),
                                seq[3] | (MS_SKY if not i and seq[1] in skies else 0), *seq[4:])
        body += b''.join(story_encounter.ending(seq[1], UNIT_IDS[chapter], ends) if seq[2] & MS_AFTER else bytes(4)
                         for seq in SCRIPT[chapter])
        if SKY_ART.get(chapter):                # what stands above the view's window (sky_art.py), seen in the fall
            body[fields['MAP_SCRIPT'] + 2 + 4] = 1      # the first sequence's fifth byte: it follows the script
            body += (HERE / chapter / 'data' / SKY_ART[chapter]).read_bytes()
    # NODE_XZ: every tile's x, then every tile's z (MAP_N bytes each), read in place as the
    # battle's TILE_X/TILE_Z (fft.c chapter_grid): 512 bytes of Work the descriptor holds instead.
    if len(body) & 1:
        body.append(0)
    fields['NODE_XZ'] = len(body)
    w, h = fields['MAP_W'], fields['MAP_H']
    body += bytes(i % w for i in range(w * h)) + bytes(i // w for i in range(w * h))
    # MOVE_SEEN: which views show each tile's Move dot, a nibble a tile (a dialogue's view,
    # mapcold.inc map_view), computed by the engine itself with the descriptor and views
    # just written (campaign/water_dump.c, seen.bin); 0 until then: the camera keeps still.
    seen = folder / 'seen.bin'
    fields['MOVE_SEEN'] = 0
    if seen.exists() and seen.stat().st_size == (w * h + 1) // 2:
        fields['MOVE_SEEN'] = len(body); body += seen.read_bytes()
    # SURF_FX: the map's water and terrain effects as the Studio's record chose them
    # (tools/surface_fx.py, campaign/SURFACE_FX.md); 0: none, the battle reserves nothing.
    import surface_fx
    surface = surface_fx.block(SOURCE_MAP[chapter], w, h)
    text = surface_fx.set_header(surface)
    if not (folder / 'surface_set.h').exists() or (folder / 'surface_set.h').read_text() != text:
        (folder / 'surface_set.h').write_text(text)
    fields['SURF_FX'] = 0
    if surface:
        if len(body) & 1:
            body.append(0)
        fields['SURF_FX'] = len(body); body += surface
    fields['RAMZA'], fields['UNIT_K'] = RAMZA[chapter], UNIT_K[chapter]
    fields['START'] = START[chapter]
    fields['PARTY'], fields['WON'], fields['LOCATION'] = PARTY[chapter], WON[chapter], LOCATION[chapter]
    fields['SOURCE_MAP'] = SOURCE_MAP[chapter]
    for f in SAVE_IDS:
        fields[f] = values.get(f, 0)
    convert_units(chapter, folder, offsets, values, fields, body)
    # Per-actor result data belongs to the encounter, not the two-chapter flow
    # table. This also prevents a13-actor encounter from reading11-row rewards.
    if len(body)&1:body.append(0)
    fields['UNIT_REWARDS']=len(body)
    rewards=bytearray(2*unit_count)
    if chapter=='campaign':
        import battle
        source=battle.Disc(str(HERE.parents[1]/'roms/ps1/Final Fantasy Tactics (USA)/Final Fantasy Tactics (USA).cue'))
        if len(battle.UNITS)!=unit_count:raise ValueError('Encounter/reward definitions disagree')
        for i,definition in enumerate(battle.UNITS):
            if isinstance(definition[0],int):
                record=source.entd(*definition);rewards[2*i:2*i+2]=record[0x1E:0x20]
    body.extend(rewards)
    gfx = sprites((folder / 'units.h' if chapter == 'opening' else HERE / 'units.h').read_text())
    if chapter == 'campaign':
        import units
        gfx += ['UG_' + n for n, _, _ in units.EXTRAS]
    # the blade's family (weapon_x, WEP1 / WEP2) follows the body's: a mage swings as a chemist does
    second = ({'UG_' + n for n, _, t in units.CHARS + units.EXTRAS if t == 'TYPE2'} if chapter == 'campaign'
              else {g for g in gfx if 'CHEMIST' in g})
    portrait = [g if g <= 1 else g - 1 for g in range(len(gfx))] if chapter == 'opening' else None
    for f, rows in (('GFX_PORTRAIT', portrait), ('GFX_CHEMIST', [int(g in second) for g in gfx])):
        fields[f] = 0
        if rows:                               # (opening: its portrait table has no Delita)
            if len(body) & 1:
                body.append(0)
            fields[f] = len(body); body += bytes(rows)
    struct.pack_into('>%dH' % len(FIELDS), body, 4, *(fields[f] for f in FIELDS))
    import surface_data
    disc,files=surface_data.extract.disc_files(str(HERE.parents[1]/'roms/ps1/Final Fantasy Tactics (USA)/Final Fantasy Tactics (USA).cue'))
    raw,geometry,_=surface_data.terrain(disc,files,SOURCE_MAP[chapter])
    import core_audit
    weathers={bytes.fromhex(r['raw'])[3]&7 for r in core_audit.scenarios(disc.read(*files['EVENT/ATTACK.OUT']))
              if r['entd']==ENTD[chapter] and r['map']==SOURCE_MAP[chapter]}
    if len(weathers)!=1:raise ValueError(f'{chapter}: scenario weather {sorted(weathers)} is not one value')
    struct.pack_into('>H',body,4+2*FIELDS.index('SOURCE_MAP'),SOURCE_MAP[chapter]|weathers.pop()<<8)
    body=surface_data.attach_descriptor(body,surface_data.encode(raw,geometry['width'],geometry['height'],with_terrain=True))
    (folder / (NAMES[chapter] + '.bin')).write_bytes(bytes(body))
    print(NAMES[chapter], len(body), 'bytes')


def convert_units(chapter, folder, offsets, values, fields, body):
    """Initial encounter data, converted once offline to source IDs/action positions.

    Original extraction controls retain their six-entry records. Their production
    descriptor contains only native 28-byte UnitDefs, with no runtime remapping.
    Draw masks preserve the exact former generation RNG calls independently of
    which formula families the common interpreter later gains.
    """
    bank = (folder / ('ffoi.bin' if chapter == 'opening' else 'ffgi.bin')).read_bytes()
    common = (HERE / 'campaign/data/ffcj.bin').read_bytes()
    assert common[:4] == b'FCJI', 'rebuild ffcj before the chapter descriptors'
    sections = struct.unpack_from('>14H', common, 4)
    names = {}
    for a in range(512):
        at = struct.unpack_from('>H', common, sections[10] + 2 * a)[0]
        if at:
            name = common[at:common.index(0, at)].decode('ascii')[:12]
            names.setdefault(name.replace(' ', ''), []).append(a)
    old_ids = []
    for a in range(values['NABIL']):
        at = offsets['abilities'] + 24 * a
        name = bank[at:at + 13].split(b'\0')[0].decode('ascii')
        old_ids.append(names[name.replace(' ', '')])

    # Older fixed encounters did not need a bag-ID map. Give every production
    # descriptor one: the shared runtime indexes Potion..Phoenix Down uniformly.
    bag = [None] * values['NBAG']
    for a in range(values['NABIL']):
        at = offsets['abilities'] + 24 * a
        if bank[at + 17] & 4:
            ids = [i for i in old_ids[a] if 0x170 <= i < 0x17E]
            assert len(ids) == 1, (a, ids)
            bag[bank[at + 18]] = ids[0] - 0x170 + 0xF0
    assert None not in bag
    if fields['BAG_ITEM']:
        assert list(body[fields['BAG_ITEM']:fields['BAG_ITEM'] + len(bag)]) == bag
    else:
        fields['BAG_ITEM'] = len(body); body.extend(bag)

    def actions(set_id):
        at = sections[8] + 25 * set_id
        p = common[at:at + 25]
        return [p[3 + k] | (0x100 if p[k >> 3] & (0x80 >> (k & 7)) else 0) for k in range(16)]

    def positions(old_set, source_set):
        at = offsets['skill_sets'] + old_set * 18 + 12
        source = actions(source_set)
        out = []
        for a in bank[at:at + 6]:
            if a == 255: continue
            matches = [k for k, ability in enumerate(source) if ability in old_ids[a]]
            assert len(matches) == 1, (old_set, source_set, old_ids[a], matches)
            out.append(matches[0])
        return out

    # UnitDef.reaction (the record's former pad byte): the ENTD reaction of each campaign unit
    # (battle.reaction_code). The opening's fixed units draw no R/S/M: 0, their job's innate
    # reaction only (Orbonne's ENTD 0x183 has no fixed reaction).
    reactions = [0] * values['NUNIT']
    if chapter == 'campaign':
        import battle
        source = battle.Disc(str(HERE.parents[1] / 'roms/ps1/Final Fantasy Tactics (USA)/Final Fantasy Tactics (USA).cue'))
        if len(battle.UNITS) != values['NUNIT']:
            raise ValueError('Encounter/unit definitions disagree')
        for i, u in enumerate(battle.UNITS):
            if battle.unit_entd(u):
                reactions[i] = battle.reaction_code(source.entd(*battle.unit_entd(u)))
    fields['DRAW_BASIC'] = sum(1 << p for p in positions(values['SET_BASIC'], 5))
    if len(body) & 1: body.append(0)
    fields['UNIT_DEFS'] = len(body)            # now an offset in the descriptor, not igfx
    for i in range(values['NUNIT']):
        at = offsets['unit_defs'] + 24 * i
        rec = bank[at:at + 24]
        set_id = common[sections[2] + rec[1]]
        pos = positions(rec[22], set_id)
        mask = sum(1 << p for p in pos)
        learned = 0xFFFF if rec[23] == 255 else sum(1 << p for k, p in enumerate(pos) if rec[23] & (1 << k))
        body.extend(rec[:22] + bytes([set_id, reactions[i]]) + struct.pack('>2H', learned, mask))


def sprites(text):
    """units.h's UG_* names in order (UNIT_GFX_N ends them)."""
    m = re.search(r'enum\s*\{\s*(UG_RAMZA[^}]*)\}', text)
    names = [n.strip() for n in m[1].split(',')]
    return [n for n in names[:names.index('UNIT_GFX_N')]]


def water_block(chapter, folder, offsets):
    if chapter == 'opening':
        bank = (folder / 'ffoi.bin').read_bytes(); at = offsets['OPENING_WATER']
        end = 8
        for rot in range(4):
            p = struct.unpack_from('>H', bank, at + 2 * rot)[0]
            for _ in range(4):
                p += 2 + 2 * struct.unpack_from('>H', bank, at + p)[0]
            end = max(end, p)
        return bank[at:at + end]
    path = folder / 'water.bin'
    return path.read_bytes() if path.exists() else b''


DOOR = {'opening': 101, 'campaign': 61}      # water_dump.c's battle of each chapter


def dump_water(chapter='campaign'):
    """Gariland's glints and every chapter's MOVE_SEEN table (seen.bin), computed by the
    engine with the descriptor just written."""
    exe = HERE / 'campaign/x/water_dump'
    exe.parent.mkdir(exist_ok=True)
    root = HERE.parents[1]
    subprocess.run(['cc', '-std=gnu99', '-O1', '-w', '-o', exe, HERE / 'campaign/water_dump.c',
                    root / 'runtime/core/rt_core.c', root / 'runtime/platform-sw/rt_sw.c'], check=True)
    subprocess.run([exe, str(DOOR[chapter])], cwd=HERE / chapter / 'data', check=True)


def upgrade_descriptor(raw, source_map):
    """Lossless metadata-only FCD4 migration, without extracting unchanged art/data.

    The caller must supply the encounter's source map (255 explicitly means no
    Move-Find data); a world-map location cannot identify repeated encounters.
    Offsets into igfx remain unchanged. Descriptor-owned spans move by two bytes.
    """
    if type(source_map) is not int or not (0<=source_map<=127 or source_map==255):
        raise ValueError('source_map: expected0..127 or255')
    if raw[:4]==b'FCD5':
        if len(raw)<106:raise ValueError('Truncated FCD5 descriptor')
        out=bytearray(raw);struct.pack_into('>H',out,104,source_map);return bytes(out)
    if raw[:4]!=b'FCD4' or len(raw)<112 or raw[-8:-4]!=b'SGE1':
        raise ValueError('Expected a complete FCD4 descriptor with geometry')
    if len(raw)>65510:raise ValueError('Descriptor exceeds one resource variable after migration')
    out=bytearray(b'FCD5'+raw[4:104]+struct.pack('>H',source_map)+raw[104:])
    owned=[f for f,_,_ in TABLES]+['UNIT_DEFS','UNIT_REWARDS','WATER','MAP_SCRIPT','GFX_PORTRAIT','GFX_CHEMIST']
    for name in owned:
        at=4+2*FIELDS.index(name);value=struct.unpack_from('>H',out,at)[0]
        if value:
            if not 104<=value<len(raw)-8:raise ValueError(f'{name}: invalid descriptor offset')
            struct.pack_into('>H',out,at,value+2)
    off,size=struct.unpack_from('>HH',raw,len(raw)-4)
    if off<104 or off+size!=len(raw)-8:raise ValueError('Invalid geometry footer')
    struct.pack_into('>H',out,len(out)-4,off+2)
    return bytes(out)


def header():
    lines = ['// Generated by tools/chapter_desc.py: a chapter descriptor\'s layout (campaign/ENGINE.md).',
             '#define CD_MAGIC 0x46434435UL   // "FCD5"',
             '#define CD_HEADER_BYTES %dU' % (4+2*len(FIELDS))]
    lines += ['#define CD_%s %d' % (f, 2 + i) for i, f in enumerate(FIELDS)]   # u16 word index
    path = HERE / 'chapter.h'
    text = '\n'.join(lines) + '\n'
    if not path.exists() or path.read_text() != text:
        path.write_text(text)
    import surface_fx                     # ...and the surface effects' numbers it refers to
    for name, make in (('surface_ids.h', surface_fx.ids_header), ('surface_data.h', surface_fx.data_header),
                       ('surface_pick.h', surface_fx.pick_header)):
        path, text = HERE / name, make()
        if not path.exists() or path.read_text() != text:
            path.write_text(text)


def maxima():
    """chapters.h: the largest map and scene of every chapter's descriptor (fft.h: the
    battle engine's buffers, one program for all of them, campaign/ENGINE.md M4)."""
    index = {f: 2 + i for i, f in enumerate(FIELDS)}
    top = {'MAP_W': 0, 'MAP_H': 0, 'SC_H': 0}
    for chapter, name in NAMES.items():
        path = HERE / chapter / 'data' / (name + '.bin')
        if path.exists():
            desc = path.read_bytes()
            for f in top:
                top[f] = max(top[f], struct.unpack_from('>H', desc, 2 * index[f])[0])
    text = ('// Generated by tools/chapter_desc.py: the largest map and scene of the chapters.\n'
            '#define MAP_WMAX %d\n#define MAP_HMAX %d\n#define SC_HMAX %d\n' % (top['MAP_W'], top['MAP_H'], top['SC_H']))
    path = HERE / 'chapters.h'
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


if __name__ == '__main__':
    # --no-move-seen: the opening's descriptor without its MOVE_SEEN table, as opening_assets.py
    # writes it: the dump compiles the campaign's engine, whose generated headers (data/
    # slot_icons.h...) do not exist yet in an empty tree (make from-iso, 2026-12-20). The
    # opening's data/ffod.bin rule writes it again with the table once they do.
    later = '--no-move-seen' in sys.argv
    header()
    for chapter in [a for a in sys.argv[1:] if not a.startswith('--')]:
        if later and chapter == 'opening':
            (HERE / chapter / 'data/seen.bin').unlink(missing_ok=True)   # (no stale table)
            build(chapter)
            continue
        build(chapter)
        # the water dump is compiled against chapters.h: refresh it with the descriptor
        # just built, or a tree where it is new compiles too small a map (2026-12-04)
        maxima(); dump_water(chapter); build(chapter)
    maxima()
