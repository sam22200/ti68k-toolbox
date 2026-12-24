#!/usr/bin/env python3
"""Which unit animations FFT's story events play, and the EVENT/EVTCHR.BIN banks behind them.

usage: scene_poses.py [CHAPTER ...]     prints a summary (uses per chapter, banks, sheets)

Library for the Sprite Studio (studio/spritestudio.py): `uses()` lists every animation an
event script plays, per story scene / battle of chapters 1-4; `evtchr(bank)` decodes one
EVTCHR bank into the same shapes as a battle SEQ (offs, payload) and SHP (units.shp_frames
tuples), so one interpreter and one compositor serve both. Facts come from the byte-exact
decompilation (sources/fft_decomp); each is labelled OBSERVED (read in the code or on the
disc) or INTERPRETATION.

EVENT OPCODES (OBSERVED, include/fft/script.h, battle_script_unit_anim.c):
- UnitAnim 0x11 (unit u16, anim u16, facing-lock flag); WalkToAnim 0x79 (unit u16, anim u16);
  UnitAnimRotate 0x8c (unit u16, rotation, anim u16 at +3). A unit id above 0xff names a
  group (the op runs over every unit the group filter matches), and unit id 0 is every unit
  that exists (battle_unit_try_get_misc_data_by_unit_id.c: id 0 gives filter mode 1).
- LoadEvtchr 0x58 (slot, bank u16): the bank is 0x7800 bytes at bank * 0x7800 of
  EVENT/EVTCHR.BIN (battle_gfx_load_evtchr_thread.c: 15 sectors per bank).
- EvtchrPalette 0x7f (unit u16, slot, CLUT index): see THE PALETTE below.

ANIMATION IDS (OBSERVED, battle_gfx_update_and_animate_unit_wep_eff.c,
battle_gfx_run_unit_seq_script.c): anim < 500 is the body's own SEQ, script anim * 2 + facing
(0 camera, 1 away); 500..599 is script anim - 500 of EVTCHR slot 0, 600.. script anim - 600 of
slot 1, with no facing added (the event chooses front or back by animation id).

EVTCHR BANK LAYOUT (OBSERVED, battle_gfx_unpack_evtchr_file_to_vram_slot.c, battle.h
battle_gfx_vram_slot_t), offsets in the 0x7800-byte bank:
  0x000  64 s32 SEQ script offsets into the SEQ data (-1: absent)
  0x100  0x400 bytes of SEQ data (same opcodes as a battle SEQ payload)
  0x500  40 s32 SHP frame offsets into the frame data (-1: absent)
  0x5a0  0x1e0 bytes of frame data (the battle SHP frame record: byte 0 bits 0-2 tiles - 1,
         bits 3-7 rotation, byte 1 flags, then per tile s8 x, s8 y, u16 attributes)
  0x780  16 CLUTs of 16 BGR555 colours
  0x980  0x6400-byte image: 256 x 200 pixels, 4 bits (low nibble left), uploaded at VRAM
         (0x100 or 0x140, 0) for slot 0 or 1 (battle_gfx_reset_unit_graphics_load_state.c)

THE FRAME ID (OBSERVED, battle_gfx_select_unit_shp_frame.c,
battle_gfx_load_trap_and_unit_frame_parts.c, battle_gfx_load_unit_frame_parts.c):
- frame >= 0xd2: bank frame `frames[frame - 0xd2]` of the slot the animation id names (the
  selector reads header + frame * 4 - 0x340 = frames[frame - 0xd2]; in deep water the
  submerged copy, the same bytes). Its tiles read the bank image: u = (tile & 31) * 8,
  v = (tile >> 5) * 8, no special-graphic y offset.
- frame < 0xd2 inside an EVTCHR animation: the unit's OWN sheet, frame `frame` of its SHP
  (units.shp_frames(...)[frame]), exactly as in a battle animation. `resolve()` says which.
- Tiles reaching below row 200 read VRAM the bank does not fill (OBSERVED: rows 200+ of the
  slot receive a unit's 64x32 block only when the slot holds a unit's own sheet,
  battle_gfx_load_unit_into_evtchr_slot.c); `compose()` leaves them out and counts them.

THE PALETTE (OBSERVED, load_unit_frame_parts: display->clut = unit->vram_palette_id;
battle_gfx_set_evtchr_palette_by_misc_id.c): a bank frame is drawn with the UNIT's own CLUT
(the row battle_unit_init_misc_data.c makes with GetClut(id << 4, 0x1e3)), i.e. the bank
image's indices are read through the body's sheet palette. The bank's 16 CLUTs are used only
when the script runs EvtchrPalette: it copies the slot's cluts[i] over that unit's palette
row (and cluts[i + 8] into the second units palette bank). `uses()` reports it per use
(clut_bank, clut); `evtchr_palette()` returns the colours. INTERPRETATION: the event's unit
id is the misc id whose row GetClut addresses (one numbering for both).

SLOT STATE (INTERPRETATION): a slot's bank is followed within one event, as the census did;
an EVTCHR animation before any LoadEvtchr of its event takes the bank the scenario's previous
events left in that slot (VRAM keeps it; `bank_from` says 'previous event'), else None.

CHECKED (2026-12-19): Chapter I gives 26 banks, 617 bank frames shown and 601 distinct
(mirror-pooled), the per-body counts of campaign/CHAPTER1_EVENT_POSES_FX.md, when units
absent from the event's ENTD are left out as that census did; with them 618 / 602 (event 04F,
unit 1, anim 509, bank 20). The linear frame scan and spritestudio.timeline agree.
"""
import json
import struct
import sys
from collections import OrderedDict
from pathlib import Path

import numpy as np

FFT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(FFT / 'tools'))
import chapter_census as cc   # noqa: E402
import core_audit             # noqa: E402
import units                  # noqa: E402

BANK = 0x7800
FIRST = 0xd2                                    # first bank frame id
UNIT_ANIM, WALK_TO_ANIM, UNIT_ANIM_ROTATE = 0x11, 0x79, 0x8c
LOAD_EVTCHR, EVTCHR_PALETTE = 0x58, 0x7f
KINDS = (('scenes', 'scene'), ('story_battles', 'battle'), ('optional', 'optional'))

_c = {}


def census():
    if 'census' not in _c:
        _c['census'] = cc.Census(str(core_audit.DEFAULT_DISC))
    return _c['census']


def _file():
    if 'file' not in _c:
        c = census()
        _c['file'] = c.disc.read(*c.files['EVENT/EVTCHR.BIN'])
    return _c['file']


def banks():
    """Number of banks in EVENT/EVTCHR.BIN."""
    return len(_file()) // BANK


# ---------------------------------------------------------------- the banks

def evtchr(bank):
    """One EVTCHR bank: offs (64 SEQ script offsets, -1 absent) and payload (the 0x400 SEQ
    bytes) as spritestudio._seq gives a battle SEQ; frames (40 entries, units.shp_frames
    tuples (sx, sy, sheet_x, sheet_y, w, h, flipx, flipy), drawn last to first, anchor at the
    feet; None where the offset is -1 or points outside the frame data); pixels (200 x 256 palette indices); cluts (16 x 16
    BGR555)."""
    key = ('bank', bank)
    if key in _c:
        return _c[key]
    if not 0 <= bank < banks():
        raise KeyError('no EVTCHR bank %d' % bank)
    b = _file()[bank * BANK:(bank + 1) * BANK]
    offs = [struct.unpack_from('<i', b, 4 * i)[0] for i in range(0x40)]
    payload = bytes(b[0x100:0x500])
    data = b[0x5a0:0x780]
    frames = []
    for i in range(0x28):
        p = struct.unpack_from('<i', b, 0x500 + 4 * i)[0]
        if not 0 <= p < len(data) or p + 2 + 4 * ((data[p] & 7) + 1) > len(data):
            frames.append(None)          # -1, or not a record (bank 16 from frame 17: image bytes)
            continue
        tiles = []
        for j in range((data[p] & 7) + 1):
            sx, sy, fl = struct.unpack_from('<bbH', data, p + 2 + 4 * j)
            w, h = units.SIZES[fl >> 10 & 15]
            tiles.append((sx, sy, (fl & 31) * 8, (fl >> 5 & 31) * 8, w, h, fl >> 14 & 1, fl >> 15 & 1))
        frames.append(tiles)
    cluts = np.frombuffer(b[0x780:0x980], '<u2').reshape(16, 16).copy()
    raw = np.frombuffer(b[0x980:0x980 + 0x6400], np.uint8).reshape(200, 128)
    pixels = np.empty((200, 256), np.uint8)
    pixels[:, 0::2] = raw & 15
    pixels[:, 1::2] = raw >> 4
    out = dict(bank=bank, offs=offs, payload=payload, frames=frames, pixels=pixels, cluts=cluts)
    _c[key] = out
    return out


def resolve(frame):
    """Where a frame id met in an EVTCHR animation is drawn from: ('evtchr', k) for the
    bank's frames[k], ('sheet', frame) for the unit's own SHP frame."""
    return ('evtchr', frame - FIRST) if frame >= FIRST else ('sheet', frame)


def compose(bank, k, size=160, ox=80, oy=120):
    """Bank frame k's palette indices on a size x size canvas, feet anchor at (ox, oy), as
    spritestudio.compose draws a sheet frame. Returns (canvas, tiles left out below row 200)."""
    e = evtchr(bank)
    tiles = e['frames'][k]
    if tiles is None:
        raise KeyError('bank %d has no frame %d' % (bank, k))
    px, cv, lost = e['pixels'], np.zeros((size, size), np.uint8), 0
    for sx, sy, x, y, w, h, fx, fy in reversed(tiles):
        if y + h > px.shape[0]:
            lost += 1
            continue
        t = px[y:y + h, x:x + w]
        t = t[:, ::-1] if fx else t
        t = t[::-1] if fy else t
        y0, x0 = oy + sy, ox + sx
        r = cv[max(y0, 0):y0 + h, max(x0, 0):x0 + w]
        t = t[max(-y0, 0):, max(-x0, 0):][:r.shape[0], :r.shape[1]]
        r[t > 0] = t[t > 0]
    return cv, lost


def _rgb(c):
    c = np.asarray(c, int)
    return np.stack([(c & 31), (c >> 5 & 31), (c >> 10 & 31)], -1) * 255 // 31


def evtchr_palette(bank, sheet, clut=None, pal=0):
    """The 16 RGB colours a bank frame is drawn with for `sheet`: by default the unit's own
    palette (its sheet's SPR palette `pal`, the ENTD palette the unit was given), or, after an
    EvtchrPalette op (a use's `clut`), the bank's cluts[clut]."""
    if clut is not None:
        return _rgb(evtchr(bank)['cluts'][clut])
    c = census()
    spr = c.disc.read(*c.files[c.sheet_file(sheet)])
    return _rgb(np.frombuffer(spr[32 * pal:32 * pal + 32], '<u2'))


# ---------------------------------------------------------------- the event scripts

def _chapter_json(n):
    return json.loads((FFT / ('campaign/census/chapter-%02d.json' % n)).read_text())


def _events(g):
    """A census entry's event ids; optional entries name only their scenario (the head of a
    Census.groups() group)."""
    if 'events' in g:
        return [int(x, 16) for x in g['events']]
    if 'groups' not in _c:
        _c['groups'] = {x['head']: x['events'] for x in census().groups()}
    return _c['groups'][int(g['scenario'], 16)]


def uses(chapters=(1, 2, 3, 4)):
    """One dict per (event, sheet, animation, bank, EvtchrPalette in force) an event script plays: chapter, scenario,
    event, map, map_name, kind ('scene' / 'battle' / 'optional'), units (the script's unit
    ids), sheet (None for a group op above 0xff or a unit absent from the event's ENTD; such
    uses stay one per unit id), everyone (True when only ops on unit 0, every unit there is,
    played it: one use per unit of the ENTD, which may hold units the scene never shows), anim, source
    ('sheet' / 'evtchr'), bank (None for 'sheet'), bank_from ('event' / 'previous event' /
    None), clut_bank and clut (the EvtchrPalette in force for that unit when it plays, else None:
    the same sheet can stand for two people, e.g. event 00E's unit 0x80 on Alma's sheet with
    bank 3's CLUT 0), ops (the
    opcodes that played it), count (times this event plays it)."""
    c = census()
    out = []
    for n in chapters:
        cj = _chapter_json(n)
        for field, kind in KINDS:
            for g in cj.get(field, []):
                slots = {0: None, 1: None}           # carried across the scenario's events
                for e in _events(g):
                    row = c.rows[e]
                    sheets = {u['unit_id']: u['sheet'] for u in c.units(row['entd'])}
                    loaded, pals, recs = set(), {}, OrderedDict()
                    for op, a in c.scripts[e]['ops']:
                        if op == LOAD_EVTCHR:
                            slots[a[0]] = cc.u16(a, 1)
                            loaded.add(a[0])
                            continue
                        if op == EVTCHR_PALETTE:
                            pals[cc.u16(a, 0)] = (slots.get(a[2]), a[3])
                            continue
                        if op in (UNIT_ANIM, WALK_TO_ANIM):
                            uid, anim = cc.u16(a, 0), cc.u16(a, 2)
                        elif op == UNIT_ANIM_ROTATE:
                            uid, anim = cc.u16(a, 0), cc.u16(a, 3)
                        else:
                            continue
                        if anim >= 500:
                            slot = 0 if anim < 600 else 1
                            bank, src = slots[slot], 'evtchr'
                            frm = None if bank is None else ('event' if slot in loaded else 'previous event')
                        else:
                            bank, src, frm = None, 'sheet', None
                        everyone = uid == 0 and bool(sheets)
                        for uid in sheets if everyone else (uid,):
                            sheet = sheets.get(uid) if uid <= 0xff else None
                            cb, cl = pals.get(uid, (None, None))
                            k = (sheet if sheet is not None else ('unit', uid), anim, bank, cb, cl)
                            r = recs.get(k)
                            if r is None:
                                r = recs[k] = dict(chapter=n, scenario=g['scenario'], event='%03X' % e,
                                                   map=g['map'], map_name=g.get('map_name'), kind=kind,
                                                   units=[], sheet=sheet, everyone=everyone, anim=anim,
                                                   source=src, bank=bank, bank_from=frm, clut_bank=cb,
                                                   clut=cl, ops=[], count=0)
                            r['everyone'] = r['everyone'] and everyone
                            r['count'] += 1
                            if uid not in r['units']:
                                r['units'].append(uid)
                            if op not in r['ops']:
                                r['ops'].append(op)
                    out.extend(recs.values())
    return out


def main(argv):
    chapters = tuple(int(x) for x in argv) or (1, 2, 3, 4)
    us = uses(chapters)
    for n in chapters:
        u = [x for x in us if x['chapter'] == n]
        ev = [x for x in u if x['source'] == 'evtchr']
        bk = sorted({x['bank'] for x in ev if x['bank'] is not None})
        print('chapter %d: %d uses in %d events, %d from EVTCHR (%d banks: %s), %d without a bank,'
              ' %d group/unresolved units, %d with an EvtchrPalette' % (
                  n, len(u), len({x['event'] for x in u}), len(ev), len(bk), bk,
                  sum(1 for x in ev if x['bank'] is None), sum(1 for x in u if x['sheet'] is None),
                  sum(1 for x in u if x['clut'] is not None)))


if __name__ == '__main__':
    main(sys.argv[1:])
