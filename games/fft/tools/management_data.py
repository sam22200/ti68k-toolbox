#!/usr/bin/env python3
"""The management menus' bank (fftmng, campaign/manage.c) from the local FFT disc -> ffmg.bin
(never committed).

usage: management_data.py DISC.cue OUT.bin [preview.png]
Everything the menus show or rule on, by FFT's own ids (campaign/save.h), big-endian:
- "FMG5", then u16 offsets: jobs, items, two reserved entries (names now in ffcj), icons, sprites,
  portrait IDs, font, and the roster's own text (offsets from the bank's start): Remove Unit's
  from WORLD/WORLD.BIN, then the post-battle Brave/Faith notices from EVENT/REQUIRE.OUT;
- 23 jobs of JOB_SIZE bytes: the 20 generic ones (Squire 0x4A .. Mime 0x5D, a unit's career
  row) then Ramza's own Squire (0x01): name, FFT id, skill set, growth and multiplier per raw
  stat (HP MP SP PA MA), Move, Jump, equipment type bits, the job levels each career needs
  (a nibble each, 0 none: SCUS 0x800660c4), who may take it (0 anyone, 1 men, 2 women).
  Its 22 abilities (16 actions, then reactions, supports, movements) and JP costs are
  read from the shared ffcj catalogue, indexed by its skill set / ability id;
- 256 items of ITEM_SIZE bytes: name, slot flags (0x80 weapon, 0x40 shield, 0x20 head, 0x10
  body, 0x08 accessory), type (its equipment bit), level, HP, MP, PA, MA, Speed, Move, Jump,
  icon, WP, then its physical and magical evasion (a weapon's W-EV in the first);
- Ability and skill set names are shared with the battle catalogue in ffcj (FCJ2);
- 8x8 icons (EVENT/ITEM.BIN, 24 bytes: light, dark, mask; 0: empty), 16x26 sprites (one still
  idle frame, white outline, 156 bytes) and 32x29 portraits (348 bytes) per career and sex
  (2 career + 1 for a woman), then Ramza's (index 40), then the story guests' (41: Delita, 42: Algus);
  portraits use IDs into ffcp;
- the menus' pixel font (management_assets.pixel_fonts);
- generic units' names are shared in ffcp: 255 men's, then 255 women's offsets.
Names come from BATTLE.BIN's lists (FFT's text encoding, 0xFE between entries).
"""
from pathlib import Path
import struct
import sys

import numpy as np
from PIL import Image

import battle
import extract
import interface
import management_assets
import units
HERE=Path(__file__).resolve().parents[1]

JOB_NAMES, ITEM_NAMES, ABILITY_NAMES, SET_NAMES = 0xfad41, 0xfb2c3, 0xfcb88, 0xfe93a   # BATTLE.BIN
REQUIRE = 0x800660c4                    # 19 rows of 10 bytes (Chemist .. Mime), a nibble per career
CAREERS = 20
BASE_JOBS = (0x01, 0x04, 0x07)           # Ramza's own Squire, Delita's, Algus's (job_mastery.h jm_record)
SHEETS = 'MINA ITEM KNIGHT YUMI MONK SIRO KURO TOKI SYOU THIEF WAJU ONMYO FUSUI RYU SAMU NINJA SAN GIN ODORI MONO'.split()
GUESTS = ('DILY', 'ARU')
ONLY = {17: 1, 18: 2}                   # Bard: men, Dancer: women
JOB_SIZE, ITEM_SIZE = 32, 16
# FFT's text: digits, capitals, small letters, then a few signs (two-byte ones: page * 208 + byte)
SIGNS = {0x3E: '!', 0x42: '+', 0x93: "'", 0xFA: ' ', 0xB0: '-', 0xB1: "'", 0xB2: '.', 0xFD: ''}   # FD: a break
PAGED = {237: '-', 2054: '.', 2061: ':', 2065: "'", 2062: '(', 2063: ')', 2195: ' ', 2196: ',', 2198: "'",
         234: '!', 2073: '?'}   # both read off EVENT/FONT.BIN's own glyphs
# WORLD/WORLD.BIN holds the world menus' own text. Remove Unit's two beats and the labels
# the management screens needed are taken from it by offset, each checked on its decoded text.
WORLD_TEXT = (('check', 0xb039e), ('menu', 0xab7b1), ('best', 0xab778), ('assigned', 0xb0455),
              ('ramza', 0xb10ad), ('bye0', 0xb0829), ('bye1', 0xb085f), ('bye2', 0xb08a2),
              ('bye3', 0xb08dc), ('bye4', 0xb091d), ('bye5', 0xb0960), ('bye6', 0xb0995),
              ('bye7', 0xb0b1b))
WORLD_EXPECT = {'check': 'Remove', 'menu': 'Remove\nQuit', 'best': 'Equip to the maximum',
                'assigned': 'Cannot be removed', 'ramza': 'Remove me? No way.',
                'bye0': 'more help', 'bye7': "don't\nwant to leave"}
# EVENT/REQUIRE.OUT's post-battle Brave/Faith text (brave_faith.h), appended to the same
# section after WORLD_TEXT: its section offsets sit at g_require_text_section_offsets
# (0x801cbe70, the file loads at 0x801bf000), the text 0x80 bytes after them. Section 1 holds
# the warnings, section 2 the departures; in each, entries 0..11 are Brave's for a generic
# man, woman and monster (four variants each, picked by battle slot & 3), 12..23 Faith's, then
# one entry per formation sprite group for Brave (24 + group) and Faith (0x62 + group)
# (require_apply_permanent_brave_faith_changes_and_collect_warnings.c,
# require_party_find_low_brave_high_faith_departures.c). The four notices in brave_faith.h's
# order: Brave warning, Faith warning, Brave departure, Faith departure.
REQUIRE_TEXT = 0x801cbe70 - 0x801bf000
BF_NOTICES = ((1, 0, 24), (1, 12, 0x62), (2, 0, 24), (2, 12, 0x62))   # section, generic, story
BF_GROUPS = 0x49
BF_MONSTER_GROUPS = {72}                # Reis as the Holy Dragon: her lines are a monster's
BF_EXPECT = {(0, 0): "I'm afraid of dying!", (1, 10): 'creator', (2, 'Mustadio'): 'Anything I do',
             (3, 'Reis'): 'too bad'}    # (notice, generic entry or story name): text


def world_text(b, at):
    """One WORLD.BIN entry as plain text: the speaker/name codes that open a line are
    dropped, F8 ends a line, and the entry ends at FE."""
    end = b.index(0xFE, at)
    t, i, s = b[at:end], 0, ''
    while i < len(t):
        c = t[i]; i += 1
        if c < 10: s += chr(48 + c)
        elif c < 36: s += chr(55 + c)
        elif c < 62: s += chr(c - 36 + 97)
        elif c == 0xF8: s += '\n'
        elif c in SIGNS: s += SIGNS[c]
        elif 0xD0 <= c <= 0xDF and i < len(t):
            g = (c & 15) * 208 + t[i]; i += 1
            if g not in PAGED: raise ValueError('world glyph %d at %x' % (g, at))
            s += PAGED[g]
        elif 0xE0 <= c <= 0xEF: i += 2          # a speaker/name reference: two argument bytes
        else: raise ValueError('world byte %02X at %x' % (c, at))
    return s.strip('\n').rstrip()



def require_entry(t):
    """One REQUIRE.OUT entry: (speaker, text). The speaker line is E3 08 .. E3 00: a name, or
    E1, the unit's own name (a generic unit's lines); F8 ends a line. One entry (Faith's
    departure for the fourth monster) opens with two spaces and a line break first."""
    t = t.lstrip(b'\xfa\xf8')
    if not t.startswith(b'\xe3\x08'): return None, world_text(t + b'\xfe', 0)
    end = t.index(b'\xe3\x00')
    name = t[2:end]
    # the source pads and indents its lines for its own box: the TI box wraps them anew
    text = '\n'.join(' '.join(line.split()) for line in world_text(t[end + 2:] + b'\xfe', 0).split('\n'))
    return ('' if name == b'\xe1' else decode(name)), text


def brave_faith_texts(raw):
    """The Brave/Faith notices' strings, in section 8's order after WORLD_TEXT: for each
    notice, its twelve generic entries (man, woman, monster x 4 variants), then for each
    notice the story characters' entries in one fixed order, each "Name\ntext". A name kept by several groups (an identity per chapter) keeps the first group
    whose four entries all hold text, as the source has one per identity."""
    offs = struct.unpack_from('<32I', raw, REQUIRE_TEXT)
    data = REQUIRE_TEXT + 0x80
    sec = {k: raw[data + offs[k]:data + offs[k + 1]].split(b'\xfe') for k in (1, 2)}
    out = []
    for n, (k, generic, _) in enumerate(BF_NOTICES):
        for j in range(12):
            who, text = require_entry(sec[k][generic + j])
            assert who == '' and text, (n, j, who, text)
            out.append(text)
    story = {}
    for g in range(BF_GROUPS):
        lines = [require_entry(sec[k][first + g]) for k, _, first in BF_NOTICES]
        if not all(who for who, _ in lines): continue     # a placeholder (no speaker)
        names = {who for who, _ in lines}
        assert len(names) == 1, (g, names)
        if g in BF_MONSTER_GROUPS:      # a monster unit is named by its job on the TI: the
            assert all(t.startswith('(') for _, t in lines), g    # generic monster lines
            continue
        story.setdefault(names.pop(), [t for _, t in lines])
    for n in range(len(BF_NOTICES)):
        for name, texts in story.items():
            out.append(name + '\n' + texts[n])
    for key, want in BF_EXPECT.items():
        n, j = key
        at = n * 12 + j if type(j) is int else 48 + n * len(story) + list(story).index(j)
        assert want in out[at], (key, out[at])
    return out


def decode(t):
    s, i = '', 0
    while i < len(t):
        c = t[i]; i += 1
        if c < 10: s += chr(48 + c)
        elif c < 36: s += chr(55 + c)
        elif c < 62: s += chr(c - 36 + 97)
        elif c in SIGNS: s += SIGNS[c]
        elif 0xD0 <= c <= 0xDF and i < len(t):
            g = (c & 15) * 208 + t[i]; i += 1
            if g not in PAGED: raise ValueError('name glyph %d' % g)
            s += PAGED[g]
        else: raise ValueError('name byte %02X' % c)
    return ' '.join(s.split())


def names(bat, at, n):
    out = []
    for _ in range(n):
        end = bat.index(0xFE, at)
        out.append(decode(bat[at:end])); at = end + 1
    return out


def icon(sheet, palettes, rec):
    """An item's 16x16 picture as an 8x8 TI icon (management_assets.equipment_icons' way)."""
    pal_id, sprite = rec[0], rec[1]
    x, y = (sprite % 15) * 16, 32 + (sprite // 15) * 16
    if y + 16 > 256: return None
    px = sheet[y:y + 16, x:x + 16]; pal = palettes[pal_id]
    lum = (pal & 31) * .299 + ((pal >> 5) & 31) * .587 + ((pal >> 10) & 31) * .114
    g = np.zeros((8, 8), np.uint8); opaque = np.zeros((8, 8), bool)
    for yy in range(8):
        for xx in range(8):
            v = px[yy * 2:yy * 2 + 2, xx * 2:xx * 2 + 2]; v = v[v != 0]
            if v.size:
                opaque[yy, xx] = True; m = float(lum[v].mean())
                g[yy, xx] = 3 if m <= 7 else 2 if m <= 16 else 1 if m <= 24 else 0
    if not opaque.any(): return None
    return b''.join(np.packbits(m, axis=1).tobytes() for m in ((g & 1) != 0, (g & 2) != 0, ~opaque))


def portrait(spr):
    """interface.py's portrait: the sheet's single-facing face, 32 x 29, outlined."""
    pal = np.frombuffer(spr[8 * 32:9 * 32], '<u2').astype(int)
    packed = np.frombuffer(spr[0x8200:0x9200], np.uint8).reshape(32, 128)
    sheet = np.empty((32, 256), np.uint8); sheet[:, ::2] = packed & 15; sheet[:, 1::2] = packed >> 4
    scaled = np.array(Image.fromarray(np.rot90(sheet[:, 80:128])).resize((17, 27), Image.Resampling.NEAREST))
    im = np.full((29, 32), -1, dtype=int)
    im[1:28, 1:18] = interface.greys(scaled, pal)
    return interface.outline(im)


def main():
    cue, out = sys.argv[1], Path(sys.argv[2])
    d = battle.Disc(cue)
    disc, files = extract.disc_files(cue)
    world = disc.read(*files['WORLD/WORLD.BIN'])
    bat = d.bat
    jobn, itemn = names(bat, JOB_NAMES, 0xA0), names(bat, ITEM_NAMES, 256)
    abiln, setn = names(bat, ABILITY_NAMES, 512), names(bat, SET_NAMES, 64)
    assert (jobn[0x4A], jobn[0x5D], itemn[0x13], itemn[0xFD], abiln[0x92], abiln[0x1E0], setn[5], setn[0x19]) == \
        ('Squire', 'Mime', 'Broad Sword', 'Phoenix Down', 'Accumulate', 'Equip Change', 'Basic Skill', 'Guts')
    strings = bytearray(); where = {}

    def string(s):
        if not s: return None
        if s not in where:
            where[s] = len(strings); strings.extend(s.encode('ascii') + b'\0')
        return where[s]

    req = d.at(REQUIRE, 19 * 10)
    jobs = []
    for k in range(CAREERS + len(BASE_JOBS)):
        jid = 0x4A + k if k < CAREERS else BASE_JOBS[k - CAREERS]
        j = d.job(jid)
        rows = req[(k - 1) * 10:k * 10] if 0 < k < CAREERS else bytes(10)
        jobs.append((string(jobn[jid]), jid, j['set'], j['growth'], j['mult'], j['move'], j['jump'], j['cats'],
                     rows, ONLY.get(k, 0), j['cev']))
    # The source keeps evasion out of the attribute record: a weapon's W-EV is the sixth byte
    # of its weapon record, a shield's and an accessory's P-EV/M-EV their own two-byte tables,
    # which sit between the weapon and armour tables and right after them (checked on the
    # shields: Buckler 13/3, Escutcheon 75/50).
    SHIELDS, ACCESSORIES = 0x80063eb8, 0x80063f58
    assert d.at(SHIELDS + 2, 2) == bytes((13, 3)) and d.at(SHIELDS + 30, 2) == bytes((75, 50))
    raw = disc.read(*files['EVENT/ITEM.BIN'])
    a = np.frombuffer(raw[:32768], np.uint8).reshape(256, 128)
    sheet = np.empty((256, 256), np.uint8); sheet[:, ::2] = a & 15; sheet[:, 1::2] = a >> 4
    palettes = np.frombuffer(raw[32768:], '<u2').reshape(16, 16).astype(int)
    icons = [bytes(16) + bytes([255] * 8)]; icon_of = {}
    items = []
    for i in range(256):
        b = d.at(battle.ITEMS + 12 * i, 12)
        it = d.item(i)
        wp = d.at(battle.WEAPONS + 8 * i, 8)[4] if b[3] & 0x80 else 0
        k = 0
        if i and (b[0], b[1]) not in icon_of:
            p = icon(sheet, palettes, b)
            if p: icon_of[(b[0], b[1])] = len(icons); icons.append(p)
        if i: k = icon_of.get((b[0], b[1]), 0)
        pev = mev = 0
        if i:
            if b[3] & 0x80: pev = d.at(battle.WEAPONS + 8 * i, 8)[5]      # W-EV
            elif b[3] & 0x40: pev, mev = d.at(SHIELDS + 2 * b[4], 2)      # a shield's two evades
            elif b[3] & 0x08: pev, mev = d.at(ACCESSORIES + 2 * b[4], 2)  # an accessory's
        items.append((string(itemn[i]) if i else None, b[3], b[5], b[2], it['hp'], it['mp'], it['pa'], it['ma'],
                      it['sp'], it['move'], it['jump'], k, wp, pev, mev))
    shp = {t: units.shp_frames(disc.read(*files['BATTLE/%s.SHP' % t])) for t in ('TYPE1', 'TYPE2')}
    sprites, faces, previews = [], [], []
    for k in range(CAREERS + 1):
        for g in ('MW' if k < CAREERS else ' '):
            name = 'BATTLE/%s_%s.SPR' % (SHEETS[k], g) if k < CAREERS else 'BATTLE/RAMUZA.SPR'
            if name not in files:                  # Bard, Dancer: the other sex's
                name = name.replace('_W', '_M') if g == 'W' else name.replace('_M', '_W')
            spr = disc.read(*files[name])
            im = units.sprite(spr, shp['TYPE2' if k == 1 else 'TYPE1'][11], look=units.approved_look(name[7:-4], 11))
            face = portrait(spr)
            sprites.append(interface.planes(im, 16)); faces.append(interface.planes(face, 32))
            previews.append(np.concatenate((np.pad(im, ((3, 0), (0, 16)), constant_values=-1), face), 0))
    # The story guests after Ramza (picture 41 on, GUESTS.md): Delita then Algus, each in his own
    # sheet; their portraits are the battles' (ffcp).
    for name in GUESTS:
        spr = disc.read(*files['BATTLE/%s.SPR' % name])
        im = units.sprite(spr, shp['TYPE1'][11], look=units.approved_look(name, 11))
        face = portrait(spr)
        sprites.append(interface.planes(im, 16)); faces.append(interface.planes(face, 32))
        previews.append(np.concatenate((np.pad(im, ((3, 0), (0, 16)), constant_values=-1), face), 0))
    font = management_assets.pixel_fonts()

    from identity_assets import section as identity_section
    pool=(HERE/'campaign/data/ffcp.bin').read_bytes()
    directory=identity_section(pool,2)
    first=int.from_bytes(pool[4:6],'big')
    ids=list(pool[directory:directory+len(faces)-len(GUESTS)])
    ids+=[next(i for i in range(256) if pool[first+348*i:][:348]==face) for face in faces[len(ids):]]
    for i,face in enumerate(faces):
        at=int.from_bytes(pool[4:6],'big')+ids[i]*348
        assert face==pool[at:at+348],('portrait mismatch',i)
    body = bytearray(b'FMG5' + bytes(18))
    offs = []

    def section():
        if len(body) & 1: body.append(0)
        offs.append(len(body))

    section()
    for (nm, jid, st, gr, mu, mv, jp, cats, rows, only, cev) in jobs:
        rec = struct.pack('>HBB5B5BBB4s10sBB', 0, jid, st, *gr, *mu, mv, jp, bytes(cats), rows, only, cev)
        assert len(rec) == JOB_SIZE, len(rec)
        body += rec
    section()
    for it in items:
        body += struct.pack('>H14B', 0, *it[1:])
    assert ITEM_SIZE == 16
    section()                                  # reserved: ability names moved to ffcj
    section()                                  # reserved: skill set names moved to ffcj
    section()
    for p in icons: body += p
    section()
    for p in sprites: body += p
    section()
    body += bytes(ids)
    section(); body += font
    section()                                  # the roster's text: WORLD.BIN's, then REQUIRE.OUT's
    world_ids = []
    for key, at in WORLD_TEXT:
        t = world_text(world, at)
        want = WORLD_EXPECT.get(key)
        assert want is None or want in t, (key, t)
        world_ids.append(string(t))
    for t in brave_faith_texts(disc.read(*files['EVENT/REQUIRE.OUT'])):
        world_ids.append(string(t))
    world_at = len(body)
    assert len(world_ids) < 256
    body += bytes((len(world_ids), 0)) + bytes(2 * len(world_ids))
    if len(body) & 1: body.append(0)
    text_at = len(body); body += strings
    put = lambda at, s: struct.pack_into('>H', body, at, 0 if s is None else text_at + s)
    for k, j in enumerate(jobs): put(offs[0] + JOB_SIZE * k, j[0])
    for k, it in enumerate(items): put(offs[1] + ITEM_SIZE * k, it[0])
    for k, sid in enumerate(world_ids): put(world_at + 2 + 2 * k, sid)
    body = body[:text_at] + strings                # (the names put last are added here)
    struct.pack_into('>9H', body, 4, *offs)
    assert len(body) < 65000, len(body)
    out.write_bytes(bytes(body))
    if len(sys.argv) > 3:
        a = np.concatenate(previews, 1)
        rgb = np.where(a < 0, 170, np.array([255, 170, 85, 0])[a.clip(0)]).astype(np.uint8)
        Image.fromarray(rgb).resize((a.shape[1] * 3, a.shape[0] * 3), Image.Resampling.NEAREST).save(sys.argv[3])
    print('%s: %d bytes (21 jobs, 256 items, %d icons, 42 sprites and portraits)' % (out.name, len(body), len(icons)))


if __name__ == '__main__':
    main()
