#!/usr/bin/env python3
"""Shared FCP2 identity bank: exact dialogue/battle/management portraits and names.

usage: common_portraits.py DISC.cue
The seven-byte prefix retains u16 portrait offset and the speaker-alias count;
alias records remain (u8 portrait ID, NUL-terminated speaker name). Three byte
ID directories select Gariland, Orbonne and management pictures. Five u16 words
immediately before the even-aligned portrait data hold those three offsets,
the510-entry generic-name directory offset and the unique portrait count.
Portraits remain unchanged32x29 light/dark/mask records (348 bytes). Generic
name offsets are relative to their own directory. Records stay in Flash.
Written identically into opening/data and campaign/data. A portrait conversion the user
approved in the Sprite Studio (manifest/sprites/<person>.json `portrait`) applies to every
sheet of that person; none approved, the neutral conversion.
"""
from pathlib import Path
import sys,struct

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE / 'tools'))
import extract    # noqa: E402
import interface  # noqa: E402

PORTRAITS = [('Ramza', 'RAMUZA2'), ('Delita', 'DILY2'), ('Agrias', 'AGURI'),
             ('Gafgarion', 'H61'), ('Ovelia', 'HIME'), ('Simon', 'SIMON'),
             ('Algus', 'ARU')]
# Script names of the same characters (Orbonne's chapel names them before they introduce
# themselves; the priest at Orbonne is Simon).
ALIASES = {'Princess Ovelia': 'Ovelia', 'Female Knight 1': 'Agrias', 'Black knight': 'Gafgarion',
           'Priest': 'Simon'}


def convert(source, pal, look=None):
    """The dialogue portrait (29 x 32, greys 0-3, -1 transparent) of the turned 48 x 32
    strip `source` in palette `pal`, under a Sprite Studio portrait decision: plight shifts
    the three luminance cuts (+ = lighter), pcontrast pulls the outer two apart, pskin
    lightens the face's colours 13-15. None or all zero: interface.greys' cuts unchanged."""
    lk = look or {}
    lt, ct = lk.get('plight', 0), lk.get('pcontrast', 0)
    scaled = np.array(Image.fromarray(source).resize((17, 27), Image.Resampling.NEAREST))
    lum = (pal & 31) * .299 + (pal >> 5 & 31) * .587 + (pal >> 10 & 31) * .114
    b, d, l = 7 - lt + ct, 16 - lt, 22 - lt - ct
    g = np.where(lum <= b, 3, np.where(lum <= d, 2, np.where(lum <= l, 1, 0)))
    if lk.get('pskin'):
        g[13:16] = np.maximum(g[13:16] - 1, 0)
    im = np.full((29, 32), -1, dtype=int)
    im[1:28, 1:18] = np.where(scaled == 0, -1, g[scaled])
    return interface.outline(im)


_approved = {}


def approved(spr_name):
    """The portrait conversion the user approved in the Sprite Studio for the person a sheet
    (BATTLE/<spr_name>.SPR) belongs to (its record's `portrait`, by the record's `sheets`),
    or None. A proposal is not shipped. FFT_SPRITE_RECORDS: another folder (tests)."""
    import json
    import os
    import decision_rule
    folder = Path(os.environ.get('FFT_SPRITE_RECORDS') or HERE / 'manifest/sprites')
    if folder not in _approved:
        out = {}
        for f in sorted(folder.glob('*.json')) if folder.is_dir() else []:
            rec = json.loads(f.read_text())
            v = decision_rule.value(rec.get('portrait'))
            for name in rec.get('sheets') or [] if v else []:
                out[name] = dict(v)
        _approved[folder] = out
    return _approved[folder].get(spr_name)


def portrait(disc, files, spr_name, look=None, palette=8):
    """The shipped portrait record (planes) of a sheet: its approved conversion unless
    `look` is given. Palettes 8-12 are the portrait's, 8 the generic one; 11 (battle
    palette 3 + 8) dresses the named Death Corps knights (Miluda, Gustav, Golagros)."""
    spr = disc.read(*files['BATTLE/%s.SPR' % spr_name])
    pal = np.frombuffer(spr[palette * 32:(palette + 1) * 32], '<u2').astype(int)
    packed = np.frombuffer(spr[0x8200:0x9200], np.uint8).reshape(32, 128)
    sheet = np.empty((32, 256), np.uint8)
    sheet[:, ::2] = packed & 15; sheet[:, 1::2] = packed >> 4
    source = np.ascontiguousarray(np.rot90(sheet[:, 80:128]))
    return bytes(interface.planes(convert(source, pal, approved(spr_name) if look is None else look), 32))


# People the story's scenes show with a face of EVENT/EVTFACE.BIN (the original's message window
# names it) or whose battle sheet no battle shipped so far needs.
EVENT_FACES = [('Alma', 29), ('Balbanes', 0), ('Dycedarg', 3), ('Fencer', 48), ('Teta', 1)]
# ('Knight ', with a space: Wiegraf while the event only calls him a knight; a stage record's `speakers`)
# ('Knight  ', two spaces: the one who takes Ovelia away from Orbonne, Delita grown up, not named yet)
# Two people the event calls by one name are numbered (no bubble points at who speaks here), each with his own face:
# the Academy's two cadets, a boy then a girl; Mandalia's two thieves, one a squire by his job; Orbonne's knights, 1 is Agrias.
# ('Thief ': Gariland's leader, a squire by his body; the only one there)
SCENE_PORTRAITS = [('Zalbag', 'ZARU'), ('Knight ', 'WIGU'), ('Cadet 1', 'MINA_M'), ('Cadet 2', 'MINA_W'),
                   ('Hokuten Knight', 'KNIGHT_M'), ('Thief ', 'MINA_M'), ('Thief 1', 'THIEF_M'), ('Thief 2', 'MINA_M'),
                   ('Female Knight 2', 'KNIGHT_W'), ('Goltana Knight', 'KNIGHT_M'), ('Knight  ', 'DILY2'),
                   ('Wiegraf', 'WIGU'), ('Golagros', 'KNIGHT_M', 11),
                   ('Gustav', 'KNIGHT_M', 11), ('Elmdor', 'ERU'),
                   ('Larg', 'RAGU'), ('A well dressed man', 'RAGU'),   # (his voice alone, before he comes in: no face, as on the PS1)
                   # the yard of the Cellar of Sand Mouse, by the job of who speaks (event 40)
                   ('Death Corps Knight', 'KNIGHT_M', 11), ('Knight', 'KNIGHT_M', 11), ('Guard', 'KNIGHT_M', 11),
                   ('Archer', 'YUMI_M'), ('Soldier', 'MONK_M'), ('Soldier ', 'MONK_W'),
                   # the Thieves' Fort (event 02F)
                   ('Miluda', 'KNIGHT_W', 11), ('Death Corps Priest', 'SIRO_W'), ('Priest', 'SIRO_W'),
                   ('Death Corps Guard', 'THIEF_M'),
                   ('Death Corps Soldier', 'KNIGHT_W', 11)]        # (Lenalia Plateau, event 03E; 11: portrait())
EVENT_ALIASES = {'Lord Dycedarg': 'Dycedarg', 'Fencer of Death Corps': 'Fencer'}


def full(disc, files, spr_name, cuts, mirror=False):
    """A sheet's portrait at the PS1's own size, 32 x 48, opaque on black: light plane, dark plane (384 bytes)."""
    spr = disc.read(*files['BATTLE/%s.SPR' % spr_name])
    pal = np.frombuffer(spr[8 * 32:9 * 32], '<u2').astype(int)
    packed = np.frombuffer(spr[0x8200:0x9200], np.uint8).reshape(32, 128)
    sheet = np.empty((32, 256), np.uint8)
    sheet[:, ::2] = packed & 15; sheet[:, 1::2] = packed >> 4
    a = np.rot90(sheet[:, 80:128])
    lum = ((pal & 31) * 255 // 31) * .299 + ((pal >> 5 & 31) * 255 // 31) * .587 + ((pal >> 10 & 31) * 255 // 31) * .114
    g = np.where(a == 0, 3, 3 - np.searchsorted(cuts, lum)[a])
    return bytes(interface.planes(g[:, ::-1] if mirror else g, 32))[:384]


# The chapter's end (campaign/chapter_end.inc): who waits in the next chapter, turned to one another.
NEXT_FACES = [('RAMUZA2', (72, 122, 178), True), ('DILY2', (58, 108, 163), False)]


def evtface(disc, files, k, look=None):
    """EVTFACE face k as the shipped portrait record (convert's planes)."""
    b = disc.read(*files['EVENT/EVTFACE.BIN'])[k // 8 * 8192:(k // 8 + 1) * 8192]
    f = np.frombuffer(b[k % 8 * 768:(k % 8 + 1) * 768], np.uint8)
    img = np.empty(1536, np.uint8)
    img[::2], img[1::2] = f & 15, f >> 4
    pal = np.frombuffer(b[6144 + k % 8 * 32:6144 + k % 8 * 32 + 32], '<u2').astype(int)
    return bytes(interface.planes(convert(np.ascontiguousarray(img.reshape(48, 32)), pal, look), 32))


def main():
    import units,opening_assets,management_data
    from identity_assets import write_changed
    disc, files = extract.disc_files(sys.argv[1])
    faces = [portrait(disc, files, spr) for _, spr in PORTRAITS]
    def store(spr,palette=8):
        raw=portrait(disc,files,spr,palette=palette)
        if raw not in faces:faces.append(raw)
        return faces.index(raw)
    gariland=[store(spr)for _,spr,_ in units.CHARS+units.EXTRAS]
    orbonne=[store(opening_assets.CHARS[i][1])for i in (0,2,3,4,5,6,7,8)]
    management=[]
    for k in range(management_data.CAREERS+1):
        for gender in ('MW'if k<management_data.CAREERS else ' '):
            spr=management_data.SHEETS[k]+'_'+gender if k<management_data.CAREERS else 'RAMUZA'
            if 'BATTLE/'+spr+'.SPR'not in files:spr=spr.replace('_W','_M')if gender=='W'else spr.replace('_M','_W')
            management.append(store(spr))
    index = {name: i for i, (name, _) in enumerate(PORTRAITS)}
    names = list(index.items()) + [(alias, index[name]) for alias, name in ALIASES.items()]
    scene = {name: store(*spr) for name, *spr in SCENE_PORTRAITS}
    for name, k in EVENT_FACES:
        scene[name] = len(faces)
        faces.append(evtface(disc, files, k))
    names += list(scene.items()) + [(alias, scene[name]) for alias, name in EVENT_ALIASES.items()]
    assert len(faces)<=255
    out = bytearray(b'FCP2') + bytes(2) + bytes([len(names)])
    for name, i in names:
        out += bytes([i]) + name.encode('ascii') + b'\0'
    directories=[]
    for ids in (gariland,orbonne,management):directories.append(len(out));out+=bytes(ids)
    if len(out)&1:out.append(0)
    meta=len(out);out+=bytes(10)
    out[4:6] = len(out).to_bytes(2, 'big')
    out += b''.join(faces)
    directories.append(len(out));names_at=len(out);out+=bytes(1020);canonical={}
    small=disc.read(*files['EVENT/SMALL.OUT'])
    entries=small[0xec+struct.unpack_from('<I',small,0x70)[0]:].replace(b'\xff',b'\xfe').split(b'\xfe')
    people=[interface.decode(raw)for first in (256,512)for raw in entries[first:first+255]]
    for i,name in enumerate(people):
        raw=name.encode('ascii')+b'\0'
        if raw not in canonical:canonical[raw]=len(out)-names_at;out+=raw
        struct.pack_into('>H',out,names_at+2*i,canonical[raw])
    struct.pack_into('>5H',out,meta,*directories,len(faces))
    for chapter in ('opening', 'campaign'):
        write_changed(HERE/chapter/'data/ffcp.bin',out)
        from identity_assets import compact,MARK
        h=HERE/chapter/'data/interface.h'
        if h.exists()and MARK in h.read_text():compact(chapter)
    print('ffcp: %d unique portraits, %d aliases,510 generic names,%d bytes'%(len(faces),len(names),len(out)))


if __name__ == '__main__':
    main()
