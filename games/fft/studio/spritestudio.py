"""The Sprite Studio's model (studio/SPRITE_STUDIO.md, STUDIO_PLAN.md P3): FFT's unit sheets,
their animations played from the original SEQ scripts, each frame on the PS1 side (the
sheet's own colours, an unlit reconstruction) and on the TI side (the shipped converter,
units.sprite), what a pose costs in the archive, and the user's verdicts and notes. Shared by
the server (studio/sprite_server.py, the web client) and the CLI (tools/bin/fft-sprites).

What it reuses rather than rewrites:
  - tools/chapter_census.Census: the sheet table of BATTLE.BIN (file, SHP and SEQ ids);
  - tools/units.py: shp_frames (the SHP), sprite (the TI frame: 0.6, black line, face, white
    outline), frame_record (the 208-byte record), NATIVE30 (the shipped pose profile);
  - tools/extract.lzsa1pack: the serializer common_actors stores every frame with.

SEQ (OBSERVED, sources/fft_decomp battle_gfx_run_unit_seq_script.c): a u16 pair header, 256
s32 offsets from 4, a u16 payload size at 0x404, the payload at 0x406; animation `anim`
facing `f` (0 the camera, 1 away) is script `anim * 2 + f`. A script is (frame, wait) pairs
and 0xff escapes (OPS below); a wait counts down one per tick, `g_main_system_animation_speed`
ticks per game frame. TIMING (INTERPRETATION): 60 ticks a second (units.py's idle).
"""
import hashlib
import json
import os
import re
import struct
import sys
import threading
from pathlib import Path

import numpy as np
from scipy import ndimage

FFT = Path(__file__).resolve().parents[1]
ROOT = FFT.parents[1]
sys.path.insert(0, str(FFT / 'tools'))
sys.path.append(str(Path(__file__).resolve().parent))
import core                # noqa: E402
import extract             # noqa: E402
import units               # noqa: E402

DISC = os.environ.get('FFT_DISC', str(ROOT / 'roms/ps1/Final Fantasy Tactics (USA)'
                                      / 'Final Fantasy Tactics (USA).cue'))
RECORDS = FFT / 'manifest/sprites'
WORK = FFT / 'x/sprite-studio'
SANDBOX = os.environ.get('FFT_SPRITE_SANDBOX')      # tests: records and events under DIR
if SANDBOX:
    RECORDS = Path(SANDBOX) / 'sprites'
    WORK = Path(SANDBOX) / 'work'
EVENTS = WORK / 'events.jsonl'
SCHEMA = 'FFT_STUDIO_SPRITE_1'
TICKS = 60                                          # ticks a second (INTERPRETATION, above)
SHP_NAMES = {0: 'TYPE1', 1: 'TYPE2', 2: 'CYOKO', 3: 'MON', 4: 'OTHER', 6: 'ARUTE', 7: 'KANZEN'}
SEQ_NAMES = {0: 'TYPE1', 1: 'TYPE3', 2: 'CYOKO', 3: 'MON', 4: 'OTHER', 5: 'RUKA', 6: 'ARUTE',
             7: 'KANZEN'}                           # battle.h battle_shp_type_e / battle_seq_type_e
OPEN_SHP = (0, 1)                                   # S1: the human bodies (units.sprite is human-only)
SHEETS_N = 0x9f                                     # BATTLE_SPRITESHEET_ID_COUNT
SHEET_TABLE = 0x80094748 - 0x80067000               # BATTLE.BIN: shp, seq, flags, height per id
VERDICTS = ('kept', 'dropped')
_lock = threading.Lock()

# 0xff escapes: operand bytes (battle_gfx_run_unit_seq_script.c, case by case)
OPS = {}
for _op in (0xbe, 0xbf, 0xc2, 0xc3, 0xc5, 0xcb, 0xcc, 0xcd, 0xce, 0xcf, 0xd0, 0xd1, 0xd2, 0xd5,
            0xdc, 0xde, 0xdf, 0xe0, 0xe1, 0xeb, 0xec, 0xfe, 0xff):
    OPS[_op] = 0
for _op in (0xc0, 0xc6, 0xca, 0xd3, 0xd4, 0xd6, 0xd7, 0xd8, 0xdb, 0xdd, 0xe2, 0xe3, 0xe4, 0xe9,
            0xed, 0xee, 0xef, 0xf0, 0xf3, 0xf4, 0xf5, 0xf6, 0xfd):
    OPS[_op] = 1
for _op in (0xc1, 0xc4, 0xc7, 0xc8, 0xc9, 0xd9, 0xe5, 0xe6, 0xe7, 0xe8, 0xea, 0xf1, 0xf2, 0xf8,
            0xf9, 0xfb, 0xfc):
    OPS[_op] = 2
for _op in (0xf7, 0xfa):
    OPS[_op] = 3
MOVES = {0xcb: (0, -2, 0), 0xcc: (0, -1, 0), 0xcd: (0, 0, -2), 0xce: (0, 0, -1), 0xcf: (0, 2, 0),
         0xd0: (0, 1, 0), 0xd1: (0, 0, 2), 0xd2: (0, 0, 1)}     # (right, down, forward)


now = core.now


def event(kind, **fields):
    """Every change is an event: the web client polls the stamp, Claude reads the log."""
    with _lock:
        core.event(EVENTS, 'sprites', kind, **fields)


def stamp():
    return core.stamp(EVENTS)


def events(tail=50):
    return core.events(EVENTS, tail)


# ---------------------------------------------------------------- disc

_c = {}


def census():
    if 'census' not in _c:
        import chapter_census
        _c['census'] = chapter_census.Census(DISC)
    return _c['census']


def read(name):
    c = census()
    return c.disc.read(*c.files[name])


def disc_hash():
    """The disc's identity as golden.py records it (first MB is enough to tell discs apart)."""
    if 'hash' not in _c:
        c = census()
        _c['hash'] = hashlib.sha256(c.disc.read(*c.files['BATTLE.BIN'])).hexdigest()[:16]
    return _c['hash']


def converter_hash():
    """The TI side's code: units.py's and monster_eyes.py's bytes (a converter change shows as a new hash)."""
    return hashlib.sha256((FFT / 'tools/units.py').read_bytes() + (FFT / 'tools/monster_eyes.py').read_bytes()).hexdigest()[:16]


def _cast():
    """sheet id -> census label and the chapters that use it (campaign/census/chapter-0N.json)."""
    if 'cast' not in _c:
        out = {}
        for n in range(1, 5):
            f = FFT / ('campaign/census/chapter-%02d.json' % n)
            if not f.exists():
                continue
            for x in json.loads(f.read_text())['cast']:
                e = out.setdefault(x['sheet'], dict(label=x.get('label'), chapters=[]))
                e['label'] = e['label'] or x.get('label')
                e['chapters'].append(n)
        _c['cast'] = out
    return _c['cast']


def sheets():
    """Every sheet id of BATTLE.BIN: its file, SHP and SEQ families, census label, chapters."""
    if 'sheets' in _c:
        return _c['sheets']
    c, cast, out, seen = census(), _cast(), [], {}
    for i in range(1, SHEETS_N):
        f = c.sheet_file(i)
        if not f.endswith('.SPR'):
            continue
        shp, seq = c.bat[SHEET_TABLE + 4 * i], c.bat[SHEET_TABLE + 4 * i + 1]
        name = f.split('/')[-1][:-4]
        e = cast.get(i, {})
        out.append(dict(id=i, name=name, file=f, shp=SHP_NAMES.get(shp, str(shp)),
                        seq=SEQ_NAMES.get(seq, str(seq)), label=e.get('label'),
                        chapters=e.get('chapters', []), same_as=seen.get(name),
                        opens=shp in OPEN_SHP and seq in SEQ_NAMES))
        seen.setdefault(name, i)
    for x in out:                                   # S2: a monster family the battle draws FMB1
        if x['id'] in _fmb_jobs() and not x['same_as']:
            x['opens'], x['fmb'] = True, _fmb_jobs()[x['id']]
    out += _event_sheets({x['id']: x for x in out})
    _c['sheets'] = out
    return out


# Named people a scene draws whole from an EVTCHR bank on another unit's body (extra()):
# they have no sheet of their own, so each gets a virtual one (EVT_SHEET + n) on the body
# the scene borrows, its colours the bank CLUT the scene gives it (user 2026-12-21: « il
# manque le père de Ramza »). Identified from the scenes' dialogue (Chapter I).
EVENT_PERSONS = [('balbanes', 'Balbanes', 3, 0),           # 00D: his deathbed, on Alma's body
                 # 045, the windmill shed: Wiegraf's men (ENTD 10D units 130 and 131, no name;
                 # the scene's text calls them « Soldier »), on a monk's body. An archer's and
                 # a squire's design (user 2026-12-21): kept for their own scene poses only,
                 # bank 26 frames 217/226 and 211/227, never the job's battle sheet
                 ('soldat_moulin_1', 'Soldat du moulin (archer)', 26, 2),
                 ('soldat_moulin_2', 'Soldat du moulin (écuyer)', 26, 3),
                 # 035: Golagros carrying Teta off (bank 14 CLUT 1, on a thief's body), his one
                 # pose of his own: in battle he is a knight recoloured, not ripped
                 ('golagros', 'Golagros', 14, 1)]
EVT_SHEET = 1000
# A known person's scene poses a scene draws the same way, kept on that person's page in the
# bank's colours: Dycedarg wounded in bed (037, on Alma's body), Teta held at the windmill
# (045, unit 129, on a monk's).
EVENT_POSES = {'dycedarg': [(25, 0)], 'teta': [(26, 4)]}
# One version of a design, never a colour swap (user 2026-12-21: « on ne gérera pas les color
# swap (sprites, portrait), on rip qu'une version »): the people the ENTD draws on a job's
# body in a palette of their own (Gustav, Miluda, Golagros: a knight recoloured, the
# knight's face as portrait) have no page; only their own scene poses do.


def _event_sheets(real):
    out = []
    for n, (key, _, bank, clut) in enumerate(EVENT_PERSONS):
        us = [u for u in _scene_uses() if extra(u) and (u.get('clut_bank'), u.get('clut')) == (bank, clut)]
        if not us:
            continue
        b = real[us[0]['sheet']]
        out.append(dict(b, id=EVT_SHEET + n, label=key, same_as=None, opens=True, evt=(bank, clut),
                        chapters=sorted({u['chapter'] for u in us})))
    return out


def evt_of(i):
    """(bank, clut) of a virtual event sheet, else None."""
    return sheet(i).get('evt')


def sheet(i):
    s = next((x for x in sheets() if x['id'] == int(i)), None)
    if s is None:
        raise KeyError('no sheet %s' % i)
    return s


def _spr(name):
    if ('spr', name) not in _c:
        _c[('spr', name)] = read('BATTLE/%s.SPR' % name)
    return _c[('spr', name)]


def shp(name, low=False):
    if ('shp', name, low) not in _c:
        _c[('shp', name, low)] = units.shp_frames(read('BATTLE/%s.SHP' % name), low)
    return _c[('shp', name, low)]


def _seq(name):
    if ('seq', name) not in _c and str(name).startswith('E'):
        import scene_poses
        e = scene_poses.evtchr(int(name[1:]))
        _c[('seq', name)] = (list(e['offs']), bytes(e['payload']))
    if ('seq', name) not in _c:
        d = read('BATTLE/%s.SEQ' % name)
        offs = [struct.unpack_from('<i', d, 4 + 4 * i)[0] for i in range(256)]
        size = struct.unpack_from('<H', d, 0x404)[0]
        _c[('seq', name)] = (offs, d[0x406:0x406 + size])
    return _c[('seq', name)]


def anim_names():
    """battle.h's battle_unit_animation_e: the animations the code picks by number."""
    if 'names' not in _c:
        out = {}
        h = ROOT / 'sources/fft_decomp/include/fft/battle.h'
        if h.exists():
            m = re.search(r'typedef enum battle_unit_animation \{(.*?)\}', h.read_text(), re.S)
            for name, v in re.findall(r'BATTLE_UNIT_ANIMATION_(\w+)\s*=\s*(0x[0-9a-f]+|\d+)', m[1] if m else ''):
                out[int(v, 0)] = name.lower().replace('_', ' ')
        _c['names'] = out
    return _c['names']


# ---------------------------------------------------------------- persons

PERSON_SUFFIX = re.compile(r'(_chapter_\w+|_guest|_join|_enemy|_events|_battle|_zombie|_2c|_12|_[0-9a-f]{2})$')


def _person_key(s):
    if s['label']:
        return PERSON_SUFFIX.sub('', s['label'])
    return s['name'].lower()


def persons():
    """One entry per character: the canonical body (one canonical body per person, user
    2026-11-24: actor_storage_study.NORMAL_CHOICES) and its other sheets, costume changes
    (proposed dropped by default). Sheets that reuse another id's file fold into it."""
    if 'persons' in _c:
        return _c['persons']
    import actor_storage_study as st
    canon = {k.lower(): v for k, v in st.NORMAL_CHOICES.items()}
    out = {}
    for s in sheets():
        if s['same_as']:
            continue
        k = _person_key(s)
        p = out.setdefault(k, dict(key=k, name=k.replace('_', ' ').title(), sheets=[], chapters=set()))
        p['sheets'].append(s['id'])
        p['chapters'] |= set(s['chapters'])
    for k, p in out.items():
        p['canonical'] = canon.get(k, p['sheets'][0])
        if p['canonical'] not in p['sheets']:
            p['canonical'] = p['sheets'][0]
        p['costumes'] = [i for i in p['sheets'] if i != p['canonical']]
        p['twins'] = [s['id'] for s in sheets() if s['same_as'] in p['sheets']]   # the same file under another id
        p['chapters'] = sorted(p['chapters'])
        p['opens'] = sheet(p['canonical'])['opens']
        p['named'] = not k.startswith(('fixed_', 'generic_'))
    for key, name, *_ in EVENT_PERSONS:
        if key in out:
            out[key]['name'] = name
    _c['persons'] = sorted(out.values(), key=lambda p: (not p['named'], p['chapters'][:1] or [9], p['canonical']))
    return _c['persons']


def person(key):
    p = next((x for x in persons() if x['key'] == key or str(x['canonical']) == str(key)), None)
    if p is None:
        raise KeyError('no person %s' % key)
    return p


# ---------------------------------------------------------------- the SEQ interpreter

def timeline(seq_name, index, limit=400):
    """One script played as the original runs it: steps {frame, wait, flip, move, at} and
    `loop` (the step it returns to, None when it ends on a held frame), `end` (why it stops)
    and `ops` (the control codes met). Branches that wait on the battle (input, weapon
    sheathe, distortion) are taken as satisfied; a counted jump (0xfc) loops its count."""
    offs, pay = _seq(seq_name)
    if not 0 <= index < len(offs) or offs[index] < 0 or offs[index] >= len(pay):
        return dict(steps=[], loop=None, end='absent', ops=[])
    cur, pos, fbias, wbias, loops, saved = index, 0, 0, 0, 0, None
    flip, move, steps, seen, ops = 0, [0, 0, 0], [], {}, []
    script = lambda: pay[offs[cur]:]      # noqa: E731
    end = 'limit'
    for _ in range(limit * 4):
        s = script()
        if pos >= len(s):
            end = 'overrun'
            break
        if s[pos] != 0xff:
            if pos + 1 >= len(s):
                end = 'overrun'
                break
            key = (cur, pos, loops)
            if key in seen:
                return dict(steps=steps, loop=seen[key], end='loop', ops=ops)
            seen[key] = len(steps)
            wait = s[pos + 1] + wbias
            wait = 1 if wait > 0x100 else wait
            steps.append(dict(frame=(fbias + s[pos]) & 0xffff, wait=wait, flip=flip, move=list(move)))
            pos += 2
            if wait == 0:                 # the countdown never runs: the pose is held
                return dict(steps=steps, loop=None, end='hold', ops=ops)
            if len(steps) >= limit:
                break
            continue
        op = s[pos + 1]
        arg = s[pos + 2:pos + 2 + OPS.get(op, 0)]
        ops.append(op)
        if op not in OPS:
            end = 'opcode %02x' % op
            break
        if op in (0xfe, 0xff):
            end = 'end'
            break
        if op == 0xd5:                    # restart
            pos = 0
            continue
        if op == 0xfd:                    # hold the weapon: jumps back on itself forever
            end = 'hold'
            break
        if op == 0xfc:                    # counted jump back by a signed offset
            off = struct.unpack('b', bytes([arg[0]]))[0]
            if loops:
                loops -= 1
                pos = pos + 4 + off - 4 if loops else pos + 4
            else:
                loops = arg[1]
                pos = pos + 4 + off - 4
            continue
        if op == 0xdd:                    # play another animation, 0xdc returns
            saved = (cur, pos + 3)
            cur, pos = arg[0], 0
            if offs[cur] < 0:
                end = 'absent sub-animation %d' % arg[0]
                break
            continue
        if op == 0xdc and saved:
            cur, pos = saved
            saved = None
            continue
        if op == 0xd8:
            fbias = struct.unpack('b', bytes([arg[0]]))[0]
        elif op == 0xdb:
            wbias = struct.unpack('b', bytes([arg[0]]))[0]
        elif op == 0xec:
            flip ^= 1
        elif op == 0xeb:
            flip ^= 2
        elif op in MOVES:
            move = [a + b for a, b in zip(move, MOVES[op])]
        elif op in (0xf0, 0xef, 0xee):
            v = struct.unpack('b', bytes([arg[0]]))[0]
            move[{0xf0: 0, 0xef: 1, 0xee: 2}[op]] += v
        elif op == 0xfa:
            move = [a + struct.unpack('b', bytes([b]))[0] for a, b in zip(move, arg)]
        pos += 2 + len(arg)
    return dict(steps=steps, loop=None, end=end, ops=ops)


def anims(i):
    """Every animation of a sheet's SEQ that shows a frame, both facings: id, name, its two
    timelines, its distinct frames, the frames it adds beyond native30."""
    s = sheet(i)
    offs, _ = _seq(s['seq'])
    names, nf, nat = anim_names(), len(shp(s["shp"])), native_frames(i)
    out = []
    for a in range(128):
        if offs[2 * a] < 0 and offs[2 * a + 1] < 0:
            continue
        tl = [timeline(s['seq'], 2 * a + f) for f in (0, 1)]
        frames = sorted({st['frame'] for t in tl for st in t['steps']})
        if not frames:
            continue
        alias = next((b['id'] for b in out if b['offs'] == (offs[2 * a], offs[2 * a + 1])), None)
        out.append(dict(id=a, name=names.get(a), facings=tl, frames=frames,
                        offs=(offs[2 * a], offs[2 * a + 1]), alias=alias,
                        missing=[f for f in frames if f >= nf],
                        extra=[f for f in frames if f not in nat and f < nf]))
    return out


# ---------------------------------------------------------------- pictures

CANVAS, OX, OY = 160, 80, 120                       # PS1 canvas, the feet anchor
EVT_FIRST = 0xd2                                    # SEQ frame ids from here come from the EVTCHR bank


def pose_id(frame, bank=None):
    """A pose's stable id: the battle sheet's SHP frame number, or 'E<bank>:<frame>' for a
    frame of an EVTCHR bank (a special scene pose)."""
    return str(frame) if bank is None or frame < EVT_FIRST else 'E%d:%d' % (bank, frame)


def _split(pid):
    pid = str(pid)
    if pid.startswith('E'):
        b, f = pid[1:].split(':')
        return int(b), int(f)
    if pid.startswith('M'):                       # M76: frame 76 in the saddle (SHP's second table)
        return None, int(pid[1:])
    return None, int(pid)


def _unpack(packed, rows):
    sh = np.zeros((256, 256), np.uint8)
    px = np.frombuffer(packed[:128 * rows], np.uint8).reshape(rows, 128)
    sh[:rows, 0::2] = px & 15
    sh[:rows, 1::2] = px >> 4
    return sh


def source(i, pid):
    """(spr bytes as units.sprite reads them, SHP tiles, 256 x 256 palette indices) of a pose.
    An EVTCHR pose gets a synthetic sheet: the bank's CLUT as palette 0, its image as rows."""
    key = ('src', int(i), str(pid))
    if key in _c:
        return _c[key]
    bank, f = _split(pid)
    s = sheet(i)
    if bank is None and s.get('evt'):
        raise KeyError('%s has no battle frame: a scene draws it from EVTCHR bank %d' % (s['label'], s['evt'][0]))
    if bank is None:
        frames = shp(s['shp'], low=str(pid).startswith('M'))
        if f >= len(frames):
            raise KeyError('frame %d absent from %s.SHP' % (f, s['shp']))
        attack, sp2 = shp_starts(s['shp'])
        if f >= sp2:
            raise KeyError('frame %d is in an SP2 file, not read yet' % f)
        if f >= attack:                       # from the sheet's compressed attack half
            try:
                spr = _attack_spr(s['name'])
            except ValueError:                  # FURAIA (Teta): one byte past +0x9200, no image
                raise KeyError('frame %d: %s.SPR has no attack half' % (f, s['name']))
            out = (spr, frames[f], _unpack(spr[512:], 256))
        else:
            spr = _spr(s['name'])
            out = (spr, frames[f], _sheet_px(s['name']))
    else:
        import scene_poses
        e = scene_poses.evtchr(bank)
        k = f - EVT_FIRST
        if not 0 <= k < len(e['frames']) or not e['frames'][k]:
            raise KeyError('frame %d absent from EVTCHR bank %d' % (f, bank))
        # drawn with the unit's own palette (scene_poses.evtchr_palette's default; an
        # EvtchrPalette op swaps in a bank CLUT for one unit, not shown here yet)
        pix = np.asarray(e['pixels'], np.uint8)
        packed = (pix[:, 0::2] | (pix[:, 1::2] << 4)).astype(np.uint8).tobytes()
        spr = _spr(s['name'])[:512] + packed + bytes(128 * (256 - len(pix)))
        clut = s['evt'][1] if s.get('evt') else \
            next((c for b, c in EVENT_POSES.get(_owner(i) or '', ()) if b == bank), None)
        if clut is not None:                    # the bank CLUT the scene gives this person
            spr = np.asarray(e['cluts'][clut], '<u2').tobytes() + spr[32:]
        out = (spr, e['frames'][k], _unpack(spr[512:], 256))
    if s.get('fmb') and bank is None and s['fmb'][1]:     # the family's palette as palette 0
        out = (out[0][32 * s['fmb'][1]:32 * s['fmb'][1] + 32] + out[0][32:],) + out[1:]
    _c[key] = out
    return out


def shp_starts(name):
    """SHP header bytes 4-7: the first frame drawn from the sheet's attack half and the first
    from an SP2 file (battle_gfx_unpack_unit_shp_data.c; TYPE1 84, TYPE2 76, none 255)."""
    return struct.unpack_from('<HH', read('BATTLE/%s.SHP' % name), 4)


# ---------------------------------------------------------------- S2: monster bodies (FMB1)

FMB_POSES = ((3, 12), 62, 25, 26)                  # idle, walk | attack, hurt, dead (monster_combat_review.POSES)
FMB_BOSS = 44                                      # RUKA, ARUTE, KANZEN: every ability (battle_unit_animation_e)
FMB_FLYING = (6, 18)                               # a flying family hovers and flies instead
FMB_SIZE, FMB_FEET = (64, 64), (32, 44)            # monster_combat_review: the conversion canvas


def _fmb_jobs():
    """{sheet id: (job, palette)} of the sixteen ordinary monster families, each through its
    representative job (monster_appearance: the user's choice, 2026-11-14), read on the disc's
    job table as monster_body_assets does; then the demons and bosses (monster_appearance.BOSSES),
    job None, their own first palette."""
    if 'fmb_jobs' not in _c:
        import battle
        from monster_appearance import BOSSES, REPRESENTATIVE_JOBS
        d = census().d
        _c['fmb_jobs'] = {d.at(battle.JOBS + 48 * j, 48)[45]: (j, d.at(battle.JOBS + 48 * j, 48)[46])
                          for j in REPRESENTATIVE_JOBS}
        c = census()
        _c['fmb_jobs'].update({i: (None, 0) for i in range(1, SHEETS_N)
                               if c.sheet_file(i).split('/')[-1][:-4] in BOSSES})
    return _c['fmb_jobs']


def fmb_of(i):
    """(job, palette, scale_milli, flying) of a sheet the battle draws as an FMB1 body, else None.
    The scale is the family's approved one (monster_formation_review: the largest that fits the
    standing frame in the 32 x 26 formation box), recomputed here from the disc."""
    s = sheet(i)
    if not s.get('fmb'):
        return None
    key = ('fmb', s['id'])
    if key not in _c:
        import monster_ko_review as mk
        from monster_appearance import BOSSES
        from monster_formation_review import thumbnail
        job, pal = s['fmb']
        scale = BOSSES.get(s['name'])
        if scale is None:
            seq = read('BATTLE/%s.SEQ' % s['seq'])
            frame, _ = mk.first_frame(seq, 6)
            spr = _spr(s['name'])
            canvas = mk.compose(spr, mk.shape(read('BATTLE/%s.SHP' % s['shp']), frame))
            scale = thumbnail(canvas, spr, pal)[2]
        flying = census().bat[SHEET_TABLE + 4 * s["id"] + 2]          # monster_body_assets: hover and fly
        _c[key] = (job, pal, scale, bool(flying))
    return _c[key]


def native_frames(i):
    """The frames the game ships for a sheet: units.native30 for a human body; for an FMB1
    monster, every frame of its five body poses, front and back (monster_body_assets)."""
    f = fmb_of(i)
    if f is None:
        return units.native30(sheet(i)['shp'])
    anims_ = [a for a in FMB_POSES if not isinstance(a, tuple)] + list(FMB_FLYING if f[3] else FMB_POSES[0])
    anims_ += [FMB_BOSS] if sheet(i)['seq'] in ('RUKA', 'ARUTE', 'KANZEN') else []
    return sorted({st['frame'] for a in anims_ for side in (0, 1)
                   for st in timeline(sheet(i)['seq'], 2 * a + side)['steps']})


def fmb_heads(i):
    """The family's eyes and materials (monster_eyes.Heads), its drawings under the family's palette."""
    s = sheet(i)
    if ('heads', s['id']) not in _c:
        import monster_eyes
        _c[('heads', s['id'])] = monster_eyes.Heads(s['name'], _spr(s['name']), read('BATTLE/%s.SHP' % s['shp']))
    return _c[('heads', s['id'])]


def fmb_canvas(i, pid):
    """One pose as monster_ko_review.compose gives it: 128 x 128, the feet anchor at (64, fmb_foot)."""
    return compose(i, pid)[OY - fmb_foot(i):][:128, OX - 64:OX + 64]


def fmb_foot(i):
    """The canvas row of the feet: 96, lower for Altima's second form, 116 source pixels tall."""
    return 120 if sheet(i)['shp'] == 'KANZEN' else 96


def _fmb_gray(i, pid, look):
    """The FMB1 body of one pose under a look, before its outline: monster_body_assets'
    conversion (the family's scale and palette, the 64 x 64 canvas, feet at (32, 44)), greys
    0-3, -1 empty."""
    from monster_formation_review import thumbnail
    _, _, scale, _ = fmb_of(i)
    spr = source(i, pid)[0]
    cv = fmb_canvas(i, pid)
    if not cv.any():
        raise KeyError('empty pose')
    g = thumbnail(cv, spr, 0, scale_milli=scale, width=FMB_SIZE[0], height=FMB_SIZE[1],
                  feet=FMB_FEET, outline=False, look=look, heads=fmb_heads(i), foot=fmb_foot(i))[0]
    if not (g >= 0).any():
        raise KeyError('pose too thin: nothing left at the family scale')
    return g


def fmb_box(i, pids):
    """(x0, y0, x1, y1): the part of the 64 x 64 canvas these poses can reach under any look,
    outline included (from the source drawings, so that a knob never moves the picture)."""
    scale, box = fmb_of(i)[2], [64, 64, 0, 0]
    for p in pids:
        try:
            ys, xs = np.nonzero(compose(i, p))
        except KeyError:
            continue
        if len(ys):
            x, y = (np.floor((v + .5) * scale / 1000).astype(int) + f for v, f in ((xs - OX, FMB_FEET[0]), (ys - OY, FMB_FEET[1])))
            box = [min(box[0], x.min() - 1), min(box[1], y.min() - 1), max(box[2], x.max() + 2), max(box[3], y.max() + 2)]
    box = [int(min(64, max(0, v))) for v in box]
    return box if box[2] > box[0] else [0, 0, 64, 64]


def _fmb_record(gray):
    import monster_body_bank as mb
    return mb.encode(np.clip(gray, 0, 3), gray >= 0, FMB_FEET)


def _attack_spr(name):
    """The SPR as the original uploads it for attack frames: the nibble-RLE image at +0x9200
    (200 rows, battle_gfx_decompress_attack_spritesheet.c) then the 32-row strip at +0x8200,
    in units.sprite's layout (palettes, 256 rows of 4bpp)."""
    if ('atk', name) not in _c:
        _c[('atk', name)] = units.attack_page(_spr(name))
    return _c[('atk', name)]


def _sheet_px(name):
    if ('px', name) not in _c:
        spr = _spr(name)
        _c[('px', name)] = _unpack(spr[512:], min(256, (len(spr) - 512) // 128))
    return _c[('px', name)]


def compose(i, pid):
    """A pose's palette indices on a CANVAS square, the feet anchor at (OX, OY)."""
    _, tiles, sh = source(i, pid)
    cv = np.zeros((CANVAS, CANVAS), np.uint8)
    for sx, sy, x, y, w, h, fx, fy in reversed(tiles):
        t = sh[y:y + h, x:x + w]
        t = t[:, ::-1] if fx else t
        t = t[::-1] if fy else t
        y0, x0 = OY + sy, OX + sx
        r = cv[max(y0, 0):y0 + h, max(x0, 0):x0 + w]
        t = t[max(-y0, 0):, max(-x0, 0):][:r.shape[0], :r.shape[1]]
        r[t > 0] = t[t > 0]
    return cv


def palette(i, pid, pal=0):
    spr = source(i, pid)[0]
    c = np.frombuffer(spr[32 * pal:32 * pal + 32], '<u2').astype(int)
    return np.stack([(c & 31), (c >> 5 & 31), (c >> 10 & 31)], 1) * 255 // 31


def ps1_rgba(i, pid, pal=0):
    out = np.zeros((CANVAS, CANVAS, 4), np.uint8)
    try:
        cv = compose(i, pid)
    except KeyError:
        return out
    rgb = palette(i, pid, pal if _split(pid)[0] is None else 0)
    m = cv > 0
    out[m, :3] = rgb[cv[m]]
    out[m, 3] = 255
    return out


# ---------------------------------------------------------------- the look (per character)

# The converter's knobs as the page shows them; units.LOOK is the shipped look.
LOOK_KNOBS = [
    dict(key='scale', label='Échelle', values=[.5, .55, .6, .65, .7],
         help='hauteur du personnage ; plus grand = plus de détails mais plus de pixels coupés à 16 colonnes'),
    dict(key='light', label='Lumière', values=[-3, -2, -1, 0, 1, 2, 3],
         help='décale les trois seuils de gris ; + = plus clair'),
    dict(key='contrast', label='Contraste', values=[-2, -1, 0, 1, 2],
         help='+ = plus de noir et de blanc, moins de gris'),
    dict(key='fill', label='Remplissage', values=[.34, .5, .67], names=['généreux', 'moitié', 'strict'],
         help='part de pixels source opaques pour qu\'un pixel TI soit plein ; généreux garde les mains et cheveux fins'),
    dict(key='vote', label='Vote des gris', values=['majority', 'dark', 'mean'],
         names=['majorité', 'détails sombres', 'moyenne'],
         help='comment les pixels source d\'une case choisissent son gris'),
    dict(key='line', label='Trait noir', values=[True, False], names=['oui', 'non'],
         help='un trait noir sur le bord de la silhouette, sous le contour blanc'),
    dict(key='ffline', label='Trait FFT noir', values=[True, False], names=['oui', 'non'],
         help='la couleur de trait de FFT (couleur 1) forcée en noir et hors du vote'),
    dict(key='skin', label='Visage éclairci', values=[0, 1, 2], names=['non', '1 gris', '2 gris'],
         help='la peau du visage éclaircie de N gris'),
    # S7, S6 (user 2026-12-21): the head lighter, the clothes darker, the materials marked
    dict(key='hair', label='Tête éclaircie', values=[0, 1, 2], names=['non', '1 gris', '2 gris'],
         help='cheveux et coiffe (au-dessus du menton) plus clairs de N gris, la peau à part'),
    dict(key='clothes', label='Vêtements foncés', values=[0, 1, 2], names=['non', '1 gris', '2 gris'],
         help='tout le corps sous le menton plus foncé de N gris'),
    dict(key='materials', label='Matières marquées', values=[0, 1, 2], names=['non', '1 gris', '2 gris'],
         help='là où deux matières se touchent (tissu, cuir, métal, cheveux), la case foncée de N gris'),
    dict(key='inks', label='Cape blanche, rouge noir', values=[0, 1, 2], names=['non', 'oui', 'oui, mèches claires'],
         help='pour un mage blanc : sa cape en blanc et son rouge en noir, au lieu des gris que donnent les seuils'),
    dict(key='wide', label='Corps élargi', values=[0, 2, 3, 4], names=['non', '+2', '+3', '+4'],
         help='le corps sous le menton plus large de N pixels PS1 (moins si une main sortait de la case)'),
    # the « Yeux » list (S8, S9, S10; gathered 2026-12-23): `adv` knobs are the eyes'
    dict(key='eyes', label='Yeux replacés', values=[True, False], names=['oui', 'non'], adv=True,
         help='les yeux redessinés un par un (la réduction les fond en barre)'),
    dict(key='eye_guard', label='Yeux protégés', values=[True, False], names=['oui', 'non'], adv=True,
         help='droits, fixes sur la tête, tournés comme le visage, aucun noir collé à côté, aucun œil sur un dos'),
    dict(key='eye_mid', label='Entre les yeux', values=[0, 1, 2, 3], names=['blanc', 'gris clair', 'gris foncé', 'libre'], adv=True,
         help='le gris le plus foncé permis entre les deux yeux (un blanc du dessin reste blanc) ; yeux protégés seulement'),
    dict(key='eye_dx', label='Position X des yeux', values=[-1, 0, 1], names=['-1 avant', '0', '+1 nuque'], adv=True,
         help='un visage tourné : -1 vers où il regarde, +1 vers la nuque ; de face rien ne bouge ; les gris autour suivent'),
    dict(key='eye_dy', label='Position Y des yeux', values=[-1, 0, 1], names=['-1 haut', '0', '+1 bas'], adv=True,
         help='les yeux une ligne plus haut (-1) ou plus bas (+1) ; les gris autour suivent'),
    dict(key='eye_h', label='Hauteur des yeux', values=[1, 2, 3], names=['1 px', '2 px', '3 px'], adv=True,
         help='la hauteur des yeux redessinés, en lignes'),
    dict(key='eye_gap', label='Écart des yeux', values=[2, 3], names=['2 colonnes', '3 colonnes'], adv=True,
         help='l\'écart minimal entre les deux yeux (une case de peau entre eux à 2)'),
    dict(key='glint', label='Reflet blanc des yeux', values=[False, True], names=['gardé', 'peau'], adv=True,
         help='le pixel blanc que FFT met à côté des yeux pour les télés CRT, remplacé par la peau'),
]


# What a monster's wide body knows of them (monster_formation_review.thumbnail): its scale is its
# family's, fixed by the formation cell, and the rest looks for a human's face and clothes.
# A TI pixel covers 1, 2 or 4 of its source pixels, so .34 would draw what .5 does: .25 instead.
FMB_KNOBS = [dict(k, values=[.25, .5, .67]) if k['key'] == 'fill' else k
             for k in LOOK_KNOBS if k['key'] in ('light', 'contrast', 'fill', 'vote', 'line', 'ffline')]

# Its materials (user 2026-12-25), a knob each, labelled for the family (monster_eyes.GROUPS)
FMB_MATS = [dict(key='mat%d' % n, label='Matière %d' % n, values=[-2, -1, 0, 1, 2],
                 help='cette matière seule, plus claire (-) ou plus foncée (+) de N gris') for n in (1, 2, 3)]
# Its eyes (user 2026-12-25), found by monster_eyes.py: a family with an eye drawn has them
FMB_EYES = [
    dict(key='m_eyes', label='Yeux redessinés', values=[False, True], names=['non', 'oui'], adv=True,
         help='l\'œil retrouvé dans chaque pose et redessiné ; la tête ne change plus pendant la marche'),
    dict(key='m_style', label='Dessin de l\'œil', values=['own', 'droit', 'noir', 'gris'], adv=True,
         names=['celui du monstre', 'droit', 'biais noir', 'biais gris'],
         help='celui du monstre : dessiné pour sa tête et choisi par toi ; les autres sont communs à tous'),
    dict(key='m_ring', label='Autour de l\'œil', values=[-1, 0, 1, 3], names=['auto', 'blanc', 'gris clair', 'libre'], adv=True,
         help='dessins communs seulement : le gris le plus foncé permis autour de l\'œil ; auto : blanc sur un visage clair, gris clair ailleurs'),
    dict(key='m_dx', label='Position X de l\'œil', values=[-2, -1, 0, 1, 2], adv=True, help='- vers l\'avant, + vers la nuque'),
    dict(key='m_dy', label='Position Y de l\'œil', values=[-2, -1, 0, 1, 2], adv=True, help='- plus haut, + plus bas'),
]
MONSTER_KNOBS = FMB_KNOBS + FMB_MATS + FMB_EYES


def knobs(key):
    """The look's knobs of a person."""
    i = person(key)['canonical']
    if not fmb_of(i):
        return LOOK_KNOBS
    import monster_eyes as me
    name = sheet(i)['name']
    return FMB_KNOBS + [dict(k, label=g[0]) for k, g in zip(FMB_MATS, me.GROUPS.get(name, ()))] \
        + (FMB_EYES if name in me.VIEWS else [])


def _knob(d, v):
    if isinstance(d, bool):
        return v in (True, 1, '1', 'true', 'oui')
    if isinstance(d, float):
        return float(v)
    if isinstance(d, int):
        return int(v)
    return str(v)


def look_norm(look):
    """A complete look: the shipped one with `look`'s known knobs, each cast to its type."""
    out = dict(units.LOOK)
    for k in LOOK_KNOBS + FMB_MATS + FMB_EYES:
        if look and k['key'] in look:
            out[k['key']] = _knob(units.LOOK[k['key']], look[k['key']])
    return out


def _look_key(look):
    return tuple(sorted(look_norm(look).items()))


def look_id(look):
    """A short name of a look, for picture URLs (the browser caches them)."""
    return hashlib.sha1(repr(_look_key(look)).encode()).hexdigest()[:8]


def look_cost(key, pids, look=None):
    """Measured bytes of a set of poses under a look, as common_actors stores them, beside
    the shipped look's: {bytes, shipped, poses, failed}."""
    i = person(key)['canonical']
    lk = look_norm(look_of(key) if look is None else look)
    pids = [str(p) for p in pids]
    bad = sum(1 for p in pids if ti_frame(i, p, lk)[0] is None)
    return dict(bytes=set_cost(i, pids, lk), shipped=set_cost(i, pids, units.LOOK),
                poses=len(pids), failed=bad)


def look_record(key, rec=None, field='look'):
    """A person's look record, None when it does not apply: on a monster, only one tuned on its
    wide body counts (`body`); the Skeleton's was approved on the human converter."""
    rec = (record(key) if path(key).exists() else {}) if rec is None else rec
    lk = rec.get(field)
    return lk if lk and lk.get('body') == _body(key) else None


def _body(key):
    from monster_appearance import BODY
    return BODY if fmb_of(person(key)['canonical']) else None


def _look_rec(key, look, **more):
    v, body = look_norm(look), _body(key)
    known = {k['key'] for k in knobs(key)}
    return dict(value={k: v[k] for k in v if v[k] != units.LOOK[k] and k in known}, **more,
                **({'body': body} if body else {}))


def look_of(key):
    """The look in force for a person: its record's (proposed or approved), else the shipped."""
    f = path(key)
    mt = f.stat().st_mtime_ns if f.exists() else 0
    c = _c.get(('look', key))
    if not c or c[0] != mt:
        v = (look_record(key) or {}).get('value') if mt else None
        c = _c[('look', key)] = (mt, look_norm(v))
    return c[1]


def _owner(i):
    if 'owner' not in _c:
        _c['owner'] = {s: p['key'] for p in persons() for s in p['sheets'] + p['twins']}
    return _c['owner'].get(int(i))


def sheet_look(i):
    o = _owner(i)
    return look_of(o) if o else dict(units.LOOK)


UNDO_ROOTS = [('poses', True), ('costumes', True), ('anims', True), ('look', False)]   # what undo restores


AFTER_LOOK = None                # the live Studio's: called with the key when the user approves a look (lookposes)


def set_look(key, look, by='claude', note=None):
    """A person's look: Claude's is proposed, the user's approved; Claude never replaces an
    approved look: his then waits apart in `look_claude` (S3), for the console to try and the
    user to validate. Returns the look in force. On a monster, a look one of its shipped
    poses cannot hold (the bank's 48 x 40 body) is refused: the game's build would fail."""
    key = person(key)['key']
    i = person(key)['canonical']
    if fmb_of(i):
        lk = _look_rec(key, look)['value']
        bad = {str(p): e for p in native_frames(i) for g, e in [ti_frame(i, p, lk)] if g is None}
        if bad:
            raise ValueError('look refusé, %d poses livrées ne tiennent plus : %s' % (len(bad), next(iter(bad.values()))))
    with _lock:
        rec = record(key)
        cur = look_record(key, rec)
        apart = by != 'user' and cur and cur.get('state') == 'approved'
        if apart:
            rec['look_claude'] = _look_rec(key, look, by=by, at=now(), note=note)
            save(key, rec)
    if apart:
        ask_done(key, 'look')                   # outside the lock: ask_done takes it
        return look_of(key)
    with _lock:
        rec = record(key)
        cur = rec.get('look')
        if by == 'user':
            rec.pop('look_claude', None)
        before = core.parts(rec, UNDO_ROOTS)
        rec['look'] = _look_rec(key, look, state='approved' if by == 'user' else 'proposed', by=by, at=now(), note=note)
        core.push_change(rec, before, UNDO_ROOTS, 'look')
        save(key, rec)
    event('look', person=key, look=rec['look']['value'], by=by)
    if by != 'user':
        ask_done(key, 'look')                   # S3: the console's « Claude » request answered
    if by == 'user':
        import ledger as lg
        lg.safe(lg.write, 'sprites', key, 'look', 'set', dict(value=rec['look']['value']),
                previous={k: (cur or {}).get(k) for k in ('value', 'state', 'by')} if cur else None, words=note)
        if AFTER_LOOK:
            AFTER_LOOK(key)
    return look_of(key)


SHIFT_MAX = 4                                       # TI pixels a pose may move in its cell


# ---------------------------------------------------------------- S11: the portrait

# The dialogue portrait's conversion (common_portraits.portrait: the sheet's 32-row strip at
# +0x8200, palette 8, turned, 17 x 27 nearest, interface.greys' luminance thresholds, outline).
# Neutral = shipped. The user's approved conversion is read by common_portraits.approved
# (by the record's sheets) and ships at the next build of ffcp.bin; a proposal does not.
PORTRAIT_KNOBS = [
    dict(key='plight', label='Portrait : clarté', values=[-3, -2, -1, 0, 1, 2, 3],
         help='décale les trois seuils de gris : + éclaircit tout le portrait'),
    dict(key='pcontrast', label='Portrait : contraste', values=[0, 1, 2, 3],
         help='pousse les gris les plus sombres vers le noir et les plus clairs vers le blanc'),
    dict(key='pskin', label='Portrait : visage éclairci', values=[0, 1], names=['non', 'oui'],
         help="le visage (couleurs 13 à 15 de la palette) d'un gris plus clair"),
]
PORTRAIT = dict(plight=0, pcontrast=0, pskin=0)



def reject_look(key, note=None):
    """The user turns down Claude's look proposal (the batch's reject): the one waiting apart
    (`look_claude`) goes, or a proposed look in force goes back to the shipped one."""
    key = person(key)['key']
    with _lock:
        rec = record(key)
        cur = rec.get('look_claude') or rec.get('look')
        if 'look_claude' in rec:
            del rec['look_claude']
        elif (rec.get('look') or {}).get('state') == 'proposed':
            before = core.parts(rec, UNDO_ROOTS)
            del rec['look']
            core.push_change(rec, before, UNDO_ROOTS, 'look rejected')
        else:
            raise ValueError('%s: no look proposal to turn down' % key)
        save(key, rec)
    event('look-rejected', person=key)
    import ledger as lg
    lg.safe(lg.write, 'sprites', key, 'look', 'reject', None,
            offered=[dict(value=(cur or {}).get('value'), source='proposal', author=(cur or {}).get('by'))],
            rejected=[0], words=note)
    return look_of(key)


def portrait_norm(look):
    out = dict(PORTRAIT)
    for k in PORTRAIT_KNOBS:
        if look and k['key'] in look:
            out[k['key']] = int(look[k['key']])
    return out


def portrait_of(key):
    """The portrait conversion in force for a person: its record's, else the shipped."""
    return portrait_norm((record(key).get('portrait') or {}).get('value')) if path(key).exists() else dict(PORTRAIT)


def portrait_src(i):
    """The PS1 portrait as the converter reads it: (indices 48 x 32 turned, 0 transparent;
    the 16 RGB colours of palette 8)."""
    spr = _spr(sheet(i)['name'])
    pal = np.frombuffer(spr[8 * 32:9 * 32], '<u2').astype(int)
    packed = np.frombuffer(spr[0x8200:0x9200], np.uint8).reshape(32, 128)
    px = np.empty((32, 256), np.uint8)
    px[:, ::2] = packed & 15; px[:, 1::2] = packed >> 4
    rgb = np.stack([(pal & 31) << 3, (pal >> 5 & 31) << 3, (pal >> 10 & 31) << 3], -1).astype(np.uint8)
    return np.ascontiguousarray(np.rot90(px[:, 80:128])), rgb, pal


def portrait_ti(i, look=None):
    """The TI portrait (29 x 32, greys 0-3, -1 transparent) under a portrait conversion:
    common_portraits.convert, the shipped converter (neutral, its bytes: test_portrait)."""
    import common_portraits
    src, _, pal = portrait_src(i)
    return common_portraits.convert(src, pal, portrait_norm(look))


def set_portrait(key, look, by='claude', note=None):
    """A person's portrait conversion: the user's approved, Claude's proposed (never over an
    approved one)."""
    key = person(key)['key']
    with _lock:
        rec = record(key)
        cur = rec.get('portrait')
        if by != 'user' and cur and cur.get('state') == 'approved':
            return portrait_of(key)
        v = portrait_norm(look)
        rec['portrait'] = dict(value={k: v[k] for k in v if v[k] != PORTRAIT[k]},
                               state='approved' if by == 'user' else 'proposed', by=by, at=now(), note=note)
        save(key, rec)
    event('portrait', person=key, look=rec['portrait']['value'], by=by)
    if by == 'user':
        import ledger as lg
        lg.safe(lg.write, 'sprites', key, 'portrait', 'set', dict(value=rec['portrait']['value']),
                previous={k: (cur or {}).get(k) for k in ('value', 'state', 'by')} if cur else None, words=note)
    return portrait_of(key)


def shifts_of(key):
    """{pose id: (dx, dy)} in force for a person (proposed or approved), cached per record."""
    f = path(key)
    mt = f.stat().st_mtime_ns if f.exists() else 0
    c = _c.get(('shift', key))
    if not c or c[0] != mt:
        poses = record(key).get('poses', {}) if mt else {}
        c = _c[('shift', key)] = (mt, {p: tuple(s['shift']['value']) for p, s in poses.items() if s.get('shift')})
    return c[1]


def shift_of(i, pid):
    o = _owner(i)
    return shifts_of(o).get(str(pid), (0, 0)) if o else (0, 0)


def pixels_of(i, pid):
    """A pose's touch-up in force (proposed or approved; units.retouched), or {}."""
    o = _owner(i)
    s = (record(o).get('poses', {}).get(str(pid), {}) if o and path(o).exists() else {}).get('pixels')
    return s['value'] if s else {}


def set_pixels(key, pid, look, px, by='claude', note=None):
    """A pose's touch-up: its pixels [[row, column, grey], ...] of the 16 x 26 cell (grey -1:
    transparent), under the look they were drawn on (units.retouched). Claude's is proposed, the
    user's approved; Claude never replaces an approved one; none removes it."""
    if any(not (0 <= y < units.H and 0 <= x < units.W and -1 <= g <= 3) for y, x, g in px):
        raise ValueError('pixels: row 0-%d, column 0-%d, grey -1 to 3' % (units.H - 1, units.W - 1))
    key = person(key)['key']
    with _lock:
        rec = record(key)
        before = core.parts(rec, UNDO_ROOTS)
        slot = rec['poses'].setdefault(str(pid), {})
        if by != 'user' and (slot.get('pixels') or {}).get('state') == 'approved':
            return rec
        slot.pop('pixels', None)
        if px:
            own = {k: v for k, v in look_norm(look).items() if v != units.LOOK[k]}
            slot['pixels'] = dict(value=dict(look=own, px=[list(map(int, p)) for p in px]),
                                  state='approved' if by == 'user' else 'proposed', by=by, at=now(), note=note)
        core.push_change(rec, before, UNDO_ROOTS, 'pixels %s' % pid)
        save(key, rec)
    event('pixels', person=key, pose=str(pid), value=len(px), by=by)
    return rec


def set_shift(key, pid, dx, dy, by='claude', note=None):
    """S7: a pose moved inside its 16 x 26 cell (dx right, dy down, TI pixels), to bring back
    the hand or the hair the cell cuts. Claude's is proposed, the user's approved; Claude never
    replaces an approved one; (0, 0) removes it."""
    dx, dy = int(dx), int(dy)
    if max(abs(dx), abs(dy)) > SHIFT_MAX:
        raise ValueError('shift: at most %d TI pixels each way' % SHIFT_MAX)
    key = person(key)['key']
    with _lock:
        rec = record(key)
        before = core.parts(rec, UNDO_ROOTS)
        slot = rec['poses'].setdefault(str(pid), {})
        prev = slot.get('shift')
        if by != 'user' and prev and prev['state'] == 'approved':
            return rec
        if (dx, dy) == (0, 0):
            slot.pop('shift', None)
        else:
            slot['shift'] = dict(value=[dx, dy], state='approved' if by == 'user' else 'proposed',
                                 by=by, at=now(), note=note)
        core.push_change(rec, before, UNDO_ROOTS, 'shift %s' % pid)
        save(key, rec)
    event('shift', person=key, pose=str(pid), value=[dx, dy], by=by)
    if by == 'user':
        import ledger as lg
        lg.safe(lg.write, 'sprites', '%s/%s' % (key, pid), 'shift', 'set', dict(value=[dx, dy]),
                previous={k: (prev or {}).get(k) for k in ('value', 'state', 'by')} if prev else None, words=note)
    return rec


def look_sheet(key, pids, look=None, sweep=None, zoom=3, cols=12, bg=0):
    """Many poses of one character under a look, as one PNG for the page: the PS1
    reconstruction on top of each, then the TI frame on the LCD's greys at `zoom` over the
    background grey `bg` (1 or 2 show the white outline as a map would); with
    `sweep` (a knob), one row per value of that knob, the rest of the look unchanged.
    Returns (png bytes, info: per row the look, frames that fail and why, source pixels cut)."""
    from PIL import Image, ImageDraw, ImageFont
    try:                                           # accents (« détails sombres »)
        font = ImageFont.truetype('DejaVuSans.ttf', 11)
    except OSError:
        font = ImageFont.load_default()
    i = person(key)['canonical']
    base = look_norm(look_of(key) if look is None else look)
    knob = next((k for k in knobs(key) if k['key'] == sweep), None)
    rows = [dict(base, **{sweep: v}) for v in knob['values']] if knob else [base]
    pids = [str(p) for p in pids]
    x0, y0, x1, y1 = fmb_box(i, pids) if fmb_of(i) else (0, 0, units.W, units.H)   # a TI frame's part shown
    W, H = x1 - x0, y1 - y0
    cw, ch, ph, lab = W * zoom + 6, H * zoom + 4, H * zoom, 100 if knob else 0
    if not knob:                                   # wrapped: one PS1 + TI pair per cell
        nrow = (len(pids) + cols - 1) // cols
        W_, H_ = min(len(pids), cols) * cw + 8, nrow * (ph + ch + 14) + 8
    else:
        W_, H_ = lab + len(pids) * cw + 8, ph + 14 + len(rows) * ch + 8
    im = Image.new('RGB', (max(W_, 80), max(H_, 40)), (60, 60, 66))
    d = ImageDraw.Draw(im)
    info = dict(rows=[], poses=pids)

    def ps1(pid, x, y):
        try:
            a = ps1_rgba(i, pid)
        except KeyError:
            return
        ys, xs = np.nonzero(a[..., 3])
        if not len(ys):
            return
        c = a[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
        s = min(ph / c.shape[0], (cw - 6) / c.shape[1], zoom * units.SCALE * 1.0)
        pic = Image.fromarray(c).resize((max(1, int(c.shape[1] * s)), max(1, int(c.shape[0] * s))), Image.NEAREST)
        im.paste(pic, (x + (cw - 6 - pic.width) // 2, y + ph - pic.height), pic)

    def ti(pid, lk, x, y, row):
        s, err = ti_frame(i, pid, lk)
        if s is None:
            row['fail'][pid] = err
            d.rectangle([x, y, x + W * zoom - 1, y + ph - 1], outline=(200, 80, 80))
            d.text((x + 3, y + ph // 2 - 6), 'X', fill=(220, 90, 90), font=font)
            return
        a = LCD[np.where(s < 0, bg, s)[y0:y1, x0:x1]]
        pic = Image.fromarray(a).resize((W * zoom, H * zoom), Image.NEAREST)
        im.paste(pic, (x, y))
        c = cut(i, pid, lk)
        if c:
            row['cut'][pid] = c

    for r, lk in enumerate(rows):
        row = dict(look=lk, fail={}, cut={})
        info['rows'].append(row)
        if knob:
            y = 4 + ph + 14 + r * ch
            v = knob['values'][r]
            name = (knob.get('names') or [str(x) for x in knob['values']])[r]
            d.text((4, y + ph // 2 - 6), name + (' *' if v == base[sweep] else ''), fill=(230, 230, 230), font=font)
            for n, pid in enumerate(pids):
                if r == 0:
                    ps1(pid, lab + 4 + n * cw, 4)
                    d.text((lab + 4 + n * cw, 4 + ph), pid, fill=(170, 170, 180), font=font)
                ti(pid, lk, lab + 4 + n * cw, y, row)
        else:
            for n, pid in enumerate(pids):
                x, y = 4 + (n % cols) * cw, 4 + (n // cols) * (ph + ch + 14)
                ps1(pid, x, y)
                d.text((x, y + ph), pid, fill=(170, 170, 180), font=font)
                ti(pid, lk, x, y + ph + 14, row)
    return png(np.asarray(im)), info


LYING = -22                                         # source rows from the feet: a body whose top is lower lies


def lift_of(i, pid):
    """(rows a pose is drawn higher, whether what still falls below its cell is cut). A scene's pose
    has no entry in units.LIFT: one that goes below the cell is lifted like the knocked-out frames when
    it lies (02A's Elmdor), else its low part, a sword on the floor, is cut (02A's Gustav)."""
    bank, f = _split(pid)
    if bank is None:
        return units.LIFT.get(f, 0), False
    rows = np.nonzero((compose(i, pid) > 0).sum(1) > 0)[0]
    if not len(rows) or np.floor((rows[-1] - OY + .5) * units.SCALE) + units.FOOT < units.H - 1:
        return 0, False
    return (units.LIFT[23], False) if rows[0] - OY > LYING else (0, True)


def ti_frame(i, pid, look=None, shift=None, pixels=None):
    """The TI frame (H x W, greys 0-3, -1 transparent) by the shipped converter under a look
    (default: the look in force for the sheet's person), the pose's shift and its touch-up (default:
    the ones in force), or the reason it cannot make one."""
    if fmb_of(i):                                   # S2: the game's FMB1 body
        lk = look_norm(sheet_look(i) if look is None else look)
        key = ('ti', int(i), str(pid), _look_key(lk))
        if key not in _c:
            try:
                g = _fmb_gray(i, pid, lk)
                _fmb_record(g)                      # the bank's limits (48 x 40, feet)
                m = g >= 0
                g = g.copy()
                g[ndimage.binary_dilation(m, structure=np.array([[0, 1, 0], [1, 1, 1], [0, 1, 0]])) & ~m] = 0
                _c[key] = (g, None)
            except KeyError as e:
                _c[key] = (None, str(e).strip("'"))
            except (ValueError, AssertionError) as e:
                _c[key] = (None, 'FMB1 : %s' % (e or 'le corps sort de son cadre'))
        return _c[key]
    lk = look_norm(sheet_look(i) if look is None else look)
    sh = tuple(shift_of(i, pid) if shift is None else shift)
    px = pixels_of(i, pid) if pixels is None else pixels
    key = ('ti', int(i), str(pid), _look_key(lk), sh, json.dumps(px))
    if key not in _c:
        try:
            spr, tiles, _ = source(i, pid)
            lift, low = lift_of(i, pid)
            _c[key] = (units.sprite(spr, tiles, lift, dict(lk, shift=sh, pixels=px, cut=low)), None)
        except KeyError as e:
            _c[key] = (None, str(e).strip("'"))
        except AssertionError as e:
            _c[key] = (None, str(e))
        except (IndexError, ValueError) as e:
            _c[key] = (None, 'converter failed: %s' % e)
    return _c[key]


LCD = np.array([[208, 214, 190], [150, 158, 135], [90, 96, 80], [30, 34, 28]], np.uint8)


def ti_rgba(i, pid):
    s, _ = ti_frame(i, pid)
    out = np.zeros((units.H, units.W, 4) if s is None else s.shape + (4,), np.uint8)
    if s is not None:
        m = s >= 0
        out[m, :3] = LCD[s[m]]
        out[m, 3] = 255
    return out


def cut(i, pid, look=None):
    """Source pixels the 16 x 26 record cannot hold (units.sprite's mapping at the look's scale)."""
    if fmb_of(i):
        return 0                                    # an FMB1 body: its own box (ti_frame's error)
    try:
        o = compose(i, pid) > 0
    except KeyError:
        return 0
    scale = look_norm(sheet_look(i) if look is None else look)['scale']
    dx, dy = shift_of(i, pid)
    ys, xs = np.nonzero(o)
    ty = np.floor((ys + .5 - OY) * scale).astype(int) + units.FOOT + dy
    tx = np.floor((xs + .5 - OX) * scale).astype(int) + units.W // 2 + dx
    bad = (ty < 1) | (ty >= units.H) | (tx < 1) | (tx >= units.W - 1)
    return int(bad.sum())


def bbox(i, pids):
    """The PS1 box (x0, y0, x1, y1) on the canvas that holds every pose of an animation."""
    m = np.zeros((CANVAS, CANVAS), bool)
    for p in pids:
        try:
            m |= compose(i, p) > 0
        except KeyError:
            pass
    ys, xs = np.nonzero(m)
    if not len(ys):
        return [OX - 16, OY - 48, OX + 16, OY + 8]
    return [int(xs.min()) - 1, int(ys.min()) - 1, int(xs.max()) + 2, int(ys.max()) + 2]


def png(arr):
    import io
    from PIL import Image
    b = io.BytesIO()
    Image.fromarray(arr, 'RGBA' if arr.shape[-1] == 4 else 'RGB').save(b, 'PNG')
    return b.getvalue()


def idle_pose(i):
    """The pose that shows who it is: frame 9 (idle, facing the camera), or for a scene's
    person on a borrowed body the first pose its first scene gesture plays."""
    ev = evt_of(i)
    u = next((u for u in _scene_uses() if extra(u) and (u.get('clut_bank'), u.get('clut')) == ev), None) if ev else None
    if u is None:
        return '9'
    st = timeline('E%d' % u['bank'], u['anim'] - (500 if u['anim'] < 600 else 600))['steps']
    return pose_id(st[0]['frame'], u['bank']) if st else '9'


def thumb(i):
    """Frame 9 (idle, facing the camera) on a 48 x 64 box, cached under x/; a monster not
    opened yet shows its PS1 picture too (thumbs2: the old cache held them empty)."""
    f = WORK / ('thumbs2/%03d.png' % int(i))
    if not f.exists():
        a = ps1_rgba(i, idle_pose(i))
        f.parent.mkdir(parents=True, exist_ok=True)
        f.write_bytes(png(a[OY - 56:OY + 8, OX - 24:OX + 24]))
    return f.read_bytes()


FACE_W, FACE_H = 28, 26                             # a list row's picture


def face(i, whole=False):
    """Who it is, for the lists: frame 9 (idle, facing the camera) as RGBA FACE_H x FACE_W,
    the head and shoulders of a human, a monster's whole body halved if it does not fit."""
    from PIL import Image
    a = ps1_rgba(i, idle_pose(i))
    ys, xs = np.nonzero(a[..., 3])
    out = np.zeros((FACE_H, FACE_W, 4), np.uint8)
    if not len(ys):
        return out
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    if whole and (y1 - y0 > FACE_H or x1 - x0 > FACE_W):
        im = Image.fromarray(a[y0:y1, x0:x1])
        k = min(FACE_W / (x1 - x0), FACE_H / (y1 - y0))
        im = im.resize((max(1, int((x1 - x0) * k)), max(1, int((y1 - y0) * k))), Image.NEAREST)
        b = np.asarray(im)
        h, w = b.shape[:2]
        out[FACE_H - h:, (FACE_W - w) // 2:(FACE_W - w) // 2 + w] = b
        return out
    cx = (x0 + x1) // 2
    c = a[y0:y0 + FACE_H, max(cx - FACE_W // 2, 0):cx + FACE_W - FACE_W // 2]
    out[:c.shape[0], :c.shape[1]] = c
    return out


def distances(i, pids):
    """(poses with a TI frame, matrix of pixels that differ between each two at TI resolution,
    the mirror counted as the same: the engine flips for free)."""
    keys = [p for p in pids if ti_frame(i, p)[0] is not None]
    if not keys:
        return keys, np.zeros((0, 0), int)
    f = np.stack([ti_frame(i, p)[0] for p in keys]).reshape(len(keys), -1).astype(np.int8)
    m = np.stack([ti_frame(i, p)[0][:, ::-1] for p in keys]).reshape(len(keys), -1).astype(np.int8)
    d = np.empty((len(keys), len(keys)), np.int32)
    for s in range(0, len(keys), 64):
        d[s:s + 64] = np.minimum((f[s:s + 64, None] != f[None]).sum(2), (f[s:s + 64, None] != m[None]).sum(2))
    return keys, d


def near(i, pids):
    """Each pose's nearest other pose at TI resolution: {pid: (other, pixels that differ)}."""
    keys, d = distances(i, pids)
    if len(keys) < 2:
        return {}
    d = d.copy()
    np.fill_diagonal(d, 1 << 30)
    return {k: (keys[int(r.argmin())], int(r.min())) for k, r in zip(keys, d)}


def clusters(i, poses_, threshold):
    """Poses a player cannot tell apart on the TI (within `threshold` pixels of the group's
    representative, mirror counted), greedy: representatives by priority (native30, then
    battle use, then appearances in scenes). {pid: representative}."""
    keys, d = distances(i, [q['pose'] for q in poses_])
    by = {q['pose']: q for q in poses_}
    idx = {k: n for n, k in enumerate(keys)}
    order = sorted(keys, key=lambda k: (not by[k]['native30'], not by[k]['combat'], -by[k]['appear'], _order(k)))
    rep = {}
    for k in order:
        if k in rep:
            continue
        rep[k] = k
        for o in keys:
            if o not in rep and d[idx[k], idx[o]] <= threshold:
                rep[o] = k
    return rep


# ---------------------------------------------------------------- cost

def cost(i, pid, look=None):
    """The measured archive bytes of one pose: its 208-byte record through the real LZSA1
    serializer (common_actors), plus its 2-byte stream offset; None when no TI frame."""
    s, _ = ti_frame(i, pid, look)
    if s is None:
        return None
    if fmb_of(i):                                   # its FMB1 frame and a 2-byte offset
        g = _fmb_gray(i, pid, look_norm(sheet_look(i) if look is None else look))
        rec = _fmb_record(g)
        key = ('cost', rec)
        if key not in _c:
            _c[key] = dict(record=rec, mirror=_fmb_record(g[:, ::-1]), bytes=len(rec) + 2)
        return _c[key]
    rec = units.frame_record(s)
    key = ('cost', rec)
    if key not in _c:
        _c[key] = dict(record=rec, mirror=units.frame_record(s[:, ::-1]),
                       bytes=len(extract.lzsa1pack(rec)) + 2)
    return _c[key]


def set_cost(i, pids, look=None):
    """A set of poses stored as common_actors stores them: one stream per distinct record, a
    record that is another one mirrored is free (mapping bit 15)."""
    seen, total = set(), 0
    for p in sorted(map(str, pids)):
        c = cost(i, p, look)
        if c is None or c['record'] in seen or c['mirror'] in seen:
            continue
        seen.add(c['record'])
        total += c['bytes']
    return total


# ---------------------------------------------------------------- records (one per person)

def path(key):
    return RECORDS / ('%s.json' % person(key)['key'])


def record(key):
    p = path(key)
    if p.exists():
        return json.loads(p.read_text())
    return dict(schema=SCHEMA, person=person(key)['key'], disc=None, converter=None,
                poses={}, costumes={}, notes=[])


def save(key, rec):
    rec['disc'], rec['converter'] = disc_hash(), converter_hash()
    rec['sheets'] = [('EVT%d_%d' % evt_of(i)) if evt_of(i) else sheet(i)['name']
                     for i in person(key)['sheets']]   # units.approved_look reads it: never the job's
    core.write_json(path(key), rec)       # whole or not at all


def _verdict(value, by, note=None, substitute=None, confidence=None):
    v = dict(value=value, state='approved' if by == 'user' else 'proposed', by=by, at=now(),
             note=note, substitute=substitute)
    if confidence and by != 'user':                 # posebudget: haute, moyenne or basse (P2)
        v['confidence'] = confidence
    return v


def decide(key, pid, verdict, by='claude', note=None, substitute=None, costume=False, confidence=None):
    """A pose's (or a costume sheet's) verdict: Claude's is proposed, the user's approved.
    Claude never overrides a verdict the user approved."""
    if verdict not in VERDICTS + (None,):
        raise ValueError('verdict: kept, dropped or none')
    key = person(key)['key']
    with _lock:
        rec = record(key)
        before = core.parts(rec, UNDO_ROOTS)
        slot = rec['costumes'].setdefault(str(pid), {}) if costume else rec['poses'].setdefault(str(pid), {})
        prev = slot.get('verdict')
        if by != 'user' and prev and prev['state'] == 'approved':
            return rec
        if verdict is None:
            slot.pop('verdict', None)
        else:
            slot['verdict'] = _verdict(verdict, by, note, substitute, confidence)
        core.push_change(rec, before, UNDO_ROOTS, 'verdict %s' % pid)
        save(key, rec)
    event('verdict', person=key, pose=str(pid), costume=costume, value=verdict, by=by,
          prev=prev and prev['value'])
    if by == 'user':
        import ledger as lg
        lg.safe(lg.sprite_verdict, key, pid, verdict, prev, costume, note, substitute)
    return rec


def approve(key, pid, by='user', costume=False):
    key = person(key)['key']
    with _lock:
        rec = record(key)
        parts = core.parts(rec, UNDO_ROOTS)
        v = (rec['costumes'] if costume else rec['poses']).get(str(pid), {}).get('verdict')
        if not v:
            raise ValueError('no verdict to approve')
        before = dict(v)
        v.update(state='approved', by=by, at=now())
        core.push_change(rec, parts, UNDO_ROOTS, 'approve %s' % pid)
        save(key, rec)
    event('verdict-approved', person=key, pose=str(pid), value=v['value'])
    if by == 'user' and before.get('state') != 'approved':
        import ledger as lg
        lg.safe(lg.sprite_verdict, key, pid, v['value'], before, costume, None, before.get('substitute'), act='approve')
    return rec


def decide_anim(key, akey, value, poses, elsewhere=(), by='user', note=None):
    """An animation's verdict (user 2026-12-20: « travailler par animations »), written down
    to its poses so sprite_kept and the generators read poses as before. poses: [(pid,
    native30)] the animation plays; elsewhere: poses another kept animation plays.
    kept: its poses kept, except a drop with a substitute (proposed: now approved, the
    substitute plays instead) or one the user dropped; native30 always kept.
    dropped: its poses dropped, except native30, the ones in `elsewhere` and the ones the
    user kept. Claude's is a proposal and touches no pose. None removes it."""
    if value not in VERDICTS + (None,):
        raise ValueError('verdict: kept, dropped or none')
    key = person(key)['key']
    akey = str(akey)
    with _lock:
        rec = record(key)
        before = core.parts(rec, UNDO_ROOTS)
        slot = rec.setdefault('anims', {})
        prev = slot.get(akey)
        if by != 'user' and prev and prev['state'] == 'approved':
            return rec
        if value is None:
            slot.pop(akey, None)
        else:
            slot[akey] = _verdict(value, by, note)
        changed = []
        for pid, nat in (poses if by == 'user' and value else ()):
            q = rec['poses'].setdefault(str(pid), {})
            v = q.get('verdict') or {}
            mine = v.get('state') == 'approved'
            why = 'animation %s %s' % (akey, 'gardée' if value == 'kept' else 'écartée')
            if value == 'kept':
                if nat or not v or (v.get('value') == 'kept' and not mine):
                    q['verdict'] = _verdict('kept', 'user', why)
                elif v.get('value') == 'dropped' and v.get('substitute') and not mine:
                    v.update(state='approved', by='user', at=now())
                else:
                    continue
            else:
                if nat or str(pid) in elsewhere or mine:
                    continue
                q['verdict'] = _verdict('dropped', 'user', why, v.get('substitute'))
            changed.append(str(pid))
        core.push_change(rec, before, UNDO_ROOTS, 'anim %s' % akey)
        save(key, rec)
    event('anim-verdict', person=key, anim=akey, value=value, by=by, poses=changed)
    if by == 'user':
        import ledger as lg
        lg.safe(lg.write, 'sprites', '%s/anim:%s' % (key, akey), 'anim', 'set', dict(value=value, poses=changed),
                previous={k: (prev or {}).get(k) for k in ('value', 'state', 'by')} if prev else None, words=note)
    return rec


def annotate(key, text, pose=None, anim=None, by='user', report=None):
    """A note on a pose, an animation, or the whole character. report: the shared reporter's
    kind, side, point and region (studio/reports.py), when it came from one."""
    key = person(key)['key']
    with _lock:
        rec = record(key)
        nid = max([n['id'] for n in rec['notes']] + [0]) + 1
        rec['notes'].append(dict(id=nid, pose=pose, anim=anim, text=text, author=by, at=now(),
                                 state='open' if by == 'user' else 'answered', replies=[],
                                 **(dict(report=report) if report else {})))
        save(key, rec)
    event('note', person=key, id=nid, pose=pose, anim=anim, by=by, text=text)
    if by == 'user':
        import ledger as lg
        lg.safe(lg.write, 'sprites', key if pose is None else '%s/%s' % (key, pose), 'note', 'note', None, words=text,
                context=dict(anim=anim, id=nid, **(dict(report=report) if report else {})))
    return nid


def reply(key, nid, text, by='claude', done=False):
    key = person(key)['key']
    with _lock:
        rec = record(key)
        n = next(n for n in rec['notes'] if n['id'] == int(nid))
        if text:
            n['replies'].append(dict(text=text, author=by, at=now()))
        n['state'] = core.next_state(by, 'done' if done else None)
        save(key, rec)
    event('reply', person=key, id=int(nid), author=by, text=text, state=n['state'])
    if by != 'user' or done:
        ask_done(key, 'note', int(nid), author=by)
        if not any(x['state'] == 'open' for x in record(key)['notes']):
            ask_done(key, 'notes', author=by)
    return n


def undo(key, which='undo', by='user'):
    """The person's last change undone ('undo') or done again ('redo'): every verdict, shift,
    animation or look it touched."""
    key = person(key)['key']
    with _lock:
        rec = record(key)
        s = core.step(rec, which)
        if s is None:
            raise ValueError('nothing to %s on %s' % (which, key))
        save(key, rec)
    event(which, person=key, what=s['what'], by=by)
    return s


ASKS = ('note', 'notes', 'look')        # look: S3, Claude proposes the person's base look


def ask(key, what, note=None, author='user'):
    """A button's request to Claude (as the map Studio's, mapstudio.ask): 'note' (one note,
    its id), 'notes' (every open note of the person) or 'look' (S3: a base look proposed,
    closed by set_look(..., by='claude')). It waits in the record's `asks` until
    Claude answers (reply) or `ask_done`; `fft-studio asks --watch` lists it."""
    if what not in ASKS:
        raise ValueError('ask %r: one of %s' % (what, ', '.join(ASKS)))
    key = person(key)['key']
    note = int(note) if what == 'note' else None
    with _lock:
        rec = record(key)
        if note is not None and not any(n['id'] == note for n in rec['notes']):
            raise ValueError('no note #%d on %s' % (note, key))
        x, added = core.ask_add(rec.setdefault('asks', []), what, note, author)
        if added:
            save(key, rec)
    if added:
        event('ask', person=key, id=x['id'], what=what, note=note, author=author)
    return x


def ask_done(key, what=None, note=None, ident=None, author='claude'):
    with _lock:
        rec = record(key)
        n = core.ask_close(rec.get('asks', []), what, note, ident, author)
        if n:
            save(key, rec)
    if n:
        event('ask-done', person=key, what=what, note=note, id=ident, author=author)
    return n


def asks(pending=True):
    """Every request to Claude over the sprite records: [(person, ask)], oldest first."""
    out = []
    for p in sorted(RECORDS.glob('*.json')) if RECORDS.exists() else ():
        rec = json.loads(p.read_text())
        out += [(rec['person'], x) for x in rec.get('asks', []) if not pending or x['state'] == 'pending']
    return sorted(out, key=lambda r: r[1]['at'])


def open_notes():
    out = []
    if RECORDS.exists():
        for p in sorted(RECORDS.glob('*.json')):
            rec = json.loads(p.read_text())
            out += [dict(n, person=rec['person']) for n in rec['notes'] if n['state'] == 'open']
    return out


# ---------------------------------------------------------------- uses: battle actions, scenes

def _actions():
    """anim id -> battle uses (tools/action_anims.by_anim), {} until it exists."""
    if 'actions' not in _c:
        try:
            import action_anims
            _c['actions'] = {int(k): v for k, v in action_anims.by_anim().items()}
        except ImportError:
            _c['actions'] = {}
    return _c['actions']


def _scene_uses():
    if 'uses' not in _c:
        try:
            import scene_poses
            _c['uses'] = scene_poses.uses()
        except ImportError:
            _c['uses'] = []
    return _c['uses']


def extra(u):
    """An event extra on a borrowed body: event-only units (ids 0x80 and up) under an
    EvtchrPalette take both their image and their colours from the EVTCHR bank, so the
    sheet the ENTD gave them (e.g. Ramza's, event 0A5's units 129-133 at Goug) is only a
    support. Such uses are not the sheet's person (516 of 3,982 uses, chapters 1-4)."""
    return bool(u.get('units')) and min(u['units']) >= 0x80 and u.get('clut') is not None


SCENE_STUDIO = os.environ.get('FFT_SCENE_STUDIO_URL', '')   # overrides the page's link; the Scene Studio's own: http://host:8091/scenes/?scene={scenario} (lowercase hex)


def _scene_link(u):
    return SCENE_STUDIO.format(**u) if SCENE_STUDIO else None


# ---------------------------------------------------------------- what a client shows

def _anim_entry(i, a, seq_name=None, bank=None):
    tl = a['facings']
    for f in tl:
        for st in f['steps']:
            st['pose'] = pose_id(st['frame'], bank)
    poses_ = sorted({st['pose'] for f in tl for st in f['steps']}, key=_order)
    return dict(a, poses=poses_, box=bbox(i, poses_))


def _order(pid):
    b, f = _split(pid)
    return (b is not None, b or 0, f)


def character(key):
    """A character's page: its battle and scene animations, every pose with where it is used
    (battle actions, scenes and how often), its cost, its nearest pose at TI resolution, the
    verdicts and notes, the budget, its costume sheets."""
    p = person(key)
    i = p['canonical']
    rec = record(p['key'])
    acts = _actions()
    ev = evt_of(i)
    lent = set(EVENT_POSES.get(p['key'], ()))
    uses = [u for u in _scene_uses()
            if ((extra(u) and (u.get('clut_bank'), u.get('clut')) == ev) if ev else
                (u.get('sheet') in p['sheets'] + p['twins'] and not extra(u)) or
                (extra(u) and (u.get('clut_bank'), u.get('clut')) in lent))]
    by_anim = {}
    for u in uses:
        k = u['anim'] if u['source'] == 'sheet' else 'E%d:%d' % (u['bank'], u['anim'])
        by_anim.setdefault(k, []).append(u)
    out_anims = []
    for a in [] if ev else anims(i):
        a = dict(a)
        a.pop('offs', None)
        e = _anim_entry(i, a)
        e['key'] = str(a['id'])
        e['actions'] = (acts.get(a['id']) or {}).get('uses', [])
        e['scenes'] = by_anim.get(a['id'], [])
        if a['id'] in DANCE and not (p['key'] in DANCERS or sheet(i)['name'].endswith('_W')):
            e['actions'] = [u for u in e['actions'] if not u.startswith('Dance')]
            own = not sheet(i)['seq'].startswith('TYPE') or (p['key'], a['id']) == ('ika', 0x29)
            if not own and not e['actions'] and not e['scenes']:
                continue                            # own: a monster's gesture of the same number
        e['kind'] = ('combat' if e['actions'] else '') + ('+' if e['actions'] and e['scenes'] else '') + ('scene' if e['scenes'] else '')
        e['verdict'] = rec.get('anims', {}).get(e['key'])
        out_anims.append(e)
    for k, us in sorted((k, v) for k, v in by_anim.items() if isinstance(k, str)):
        bank, anim = (int(x) for x in k[1:].split(':'))
        idx = anim - (500 if anim < 600 else 600)
        tl = timeline('E%d' % bank, idx)
        e = _anim_entry(i, dict(id=k, name='geste %d' % anim, facings=[tl],
                                frames=sorted({s['frame'] for s in tl['steps']})), bank=bank)
        e.update(key=k, actions=[], scenes=us, kind='scene', bank=bank, verdict=rec.get('anims', {}).get(k))
        out_anims.append(e)
    poses_ = {}
    for e in out_anims:
        for pid in e['poses']:
            q = poses_.setdefault(pid, dict(pose=pid, anims=[], actions=set(), scenes={}, appear=0))
            q['anims'].append(e['key'])
            q['actions'] |= set(e['actions'])
            for u in e['scenes']:
                s = q['scenes'].setdefault(u['scenario'], dict(scenario=u['scenario'], chapter=u['chapter'],
                                                              map=u.get('map'), map_name=u.get('map_name'),
                                                              kind=u.get('kind'), events=set(), count=0,
                                                              link=_scene_link(u)))
                s['events'].add(u['event'])
                s['count'] += u.get('count', 1)
                q['appear'] += u.get('count', 1)
    nat = native_frames(i)
    native = [pid for pid in poses_ if _split(pid)[0] is None and int(pid) in nat]
    nr = near(i, list(poses_))
    for pid, q in poses_.items():
        q['actions'] = sorted(q['actions'])
        q['scenes'] = sorted(({**s, 'events': sorted(s['events'])} for s in q['scenes'].values()),
                             key=lambda s: (s['chapter'], s['scenario']))
        q['n_scenes'] = len(q['scenes'])
        q['combat'] = bool(q['actions'])
        q['scene'] = bool(q['scenes'])
        q['evtchr'] = _split(pid)[0] is not None
        q['native30'] = pid in native
        s, err = ti_frame(i, pid)
        c = cost(i, pid)
        q['bytes'] = c['bytes'] if c else None
        q['cut'] = cut(i, pid)
        q['err'] = err
        q['warn'] = err or ('%d px source hors du cadre 16 x 26' % q['cut'] if q['cut'] else None)
        q['near'] = list(nr[pid]) if pid in nr else None
        q['verdict'] = rec['poses'].get(pid, {}).get('verdict')
        q['shift'] = rec['poses'].get(pid, {}).get('shift')
    import lookposes
    mine = lookposes.drawn(p['key'])
    for q in poses_.values():
        q['use'] = lookposes.use(p['key'], q, mine)
    for e in out_anims:              # an animation is worth what its poses beyond the shipped ones are
        us = {poses_[x]['use'] for x in e['poses'] if not poses_[x]['native30']} or {'useful'}
        e['use'] = next(u for u in ('useful', 'later', 'useless') if u in us)
    ps = [poses_[k] for k in sorted(poses_, key=_order)]
    kept = [q['pose'] for q in ps if (q['verdict'] or {}).get('value') == 'kept']
    undecided = [q['pose'] for q in ps if not q['verdict']]
    plan = [q['pose'] for q in ps if (q['verdict'] or {}).get('value') != 'dropped']
    costumes = [dict(sheet=sheet(c), verdict=rec['costumes'].get(str(c), {}).get('verdict')) for c in p['costumes']]
    lk = look_of(p['key'])
    return dict(person=p, sheet=sheet(i), fmb=fmb_of(i), anims=out_anims, poses=ps, ticks=TICKS, notes=rec['notes'], asks=rec.get('asks', []),
                undo=len(rec.get('undo', [])), redo=len(rec.get('redo', [])),
                look=lk, look_record=look_record(p['key'], rec), look_id=look_id(lk),
                box=bbox(i, [q['pose'] for q in ps]),
                costumes=costumes, scene_studio=bool(SCENE_STUDIO),
                budget=dict(native30=set_cost(i, native), native30_n=len(native),
                            kept=set_cost(i, kept), kept_n=len(kept),
                            undecided=set_cost(i, undecided), undecided_n=len(undecided),
                            plan=set_cost(i, plan), plan_n=len(plan),
                            combat=set_cost(i, [q['pose'] for q in ps if q['combat']]),
                            scene=set_cost(i, [q['pose'] for q in ps if q['scene']]),
                            all=set_cost(i, [q['pose'] for q in ps]), all_n=len(ps)))


# ---------------------------------------------------------------- groups (the user's, 2026-12-20)

# The 20 generic jobs by their sheet's stem (MINA_M, MINA_W...): open from Chapter I on,
# whatever chapter the census first meets them in (user 2026-12-20: « dès le chapitre 1 on a
# accès à tous les métiers »). Names as the French release of the PSP version gives them.
JOBS = [('MINA', 'Écuyer'), ('ITEM', 'Chimiste'), ('KNIGHT', 'Chevalier'), ('YUMI', 'Archer'),
        ('MONK', 'Moine'), ('SIRO', 'Mage blanc'), ('KURO', 'Mage noir'), ('TOKI', 'Chronomancien'),
        ('SYOU', 'Invocateur'), ('THIEF', 'Voleur'), ('WAJU', 'Orateur'), ('ONMYO', 'Mystique'),
        ('FUSUI', 'Géomancien'), ('RYU', 'Chevalier dragon'), ('SAMU', 'Samouraï'), ('NINJA', 'Ninja'),
        ('SAN', 'Arithmancien'), ('GIN', 'Barde'), ('ODORI', 'Danseuse'), ('MONO', 'Mime')]
MAIN = ('ramza', 'delita', 'orlandu')                # seen often (user 2026-12-20)
# S12 (user 2026-12-21): people a battle's ENTD loads but who never act there. Their ENTD flags
# cannot tell them apart: Teta at Zeakden (ENTD 191) is 0x84, always present and immortal, like
# Delita, who fights. Their battle animations are not listed (sprite_tds.anim_rows).
STAGED = ('teta',)
MONSTER_FAMILIES = ('MON', 'CYOKO', 'ARUTE', 'KANZEN')
# The Dance's two animations (the full turn one way then the other), listed for the women who can
# be a Dancer only: the original refuses the job to a man (main_unit_calculate_abilities.c) and a
# monster has no job (user 2026-12-25). A generic woman's sheet ends in _W; these are the named ones.
DANCE = (0x29, 0x6f)
DANCERS = ('agrias', 'rafa', 'meliadoul', 'reze')
MONSTER_SHEETS = ('GOB', 'IKA', 'SUKERU')            # goblin, piscodaemon, skeleton: monsters on a human SHP
# S14 (user 2026-12-21): every monster on the disc, whatever its chapter. The sixteen ordinary
# families are sheets 134-149 in job order (monster_appearance.REPRESENTATIVE_JOBS: DORA2 is the
# Hydra, met in Chapter IV's random battles); the special ones follow under their own names.
MONSTER_NAMES = dict(cyoko='Chocobo', bom='Bombo', hyou='Panthère rouge', arli='Ahriman',
                     tori='Cocatoris', minota='Minotaure', mol='Morbol', dora1='Dragon',
                     gob='Gobelin', ika='Piscodaemon', sukeru='Squelette', yurei='Goule',
                     uri='Uribo', ki='Homme-arbre', behi='Béhémoth', dora2='Hydre',
                     biburos='Byblos', tetsu="Géant d'acier", demon='Démon', reze_d='Dragon (Reis)',
                     queklain='Queklain', velius='Velius', zalera='Zalera', hashmalum='Hashmalum',
                     adramelk='Adramelk', hebi='Serpentarius', altima_first_form='Altima (1re forme)',
                     altima_second_form='Altima (2e forme)', dami='Mire de test')
# C Chapter I's monsters, J jobs, M main, B secondary (battle and scenes), S secondary
# (scenes only), X the other monsters
# C first (user 2026-12-21: « groupe d'abord », a titled group at the top): the monsters
# Chapter I's census meets, the rest under X
GROUPS = [('C', 'Monstres du chapitre 1'), ('J', 'Métiers génériques'), ('M', 'Personnages principaux'),
          ('B', 'Secondaires : combat et scènes'), ('S', 'Secondaires : scènes seules'), ('X', 'Monstres')]


def _job(name):
    """(job index, display name) of a generic job sheet (MINA_W -> Écuyer, femme), or None."""
    stem, _, sex = name.rpartition('_')
    for k, (st, label) in enumerate(JOBS):
        if stem == st and sex in ('M', 'W'):
            return k, '%s, %s' % (label, 'homme' if sex == 'M' else 'femme')
    return None


def fights(chapter):
    """Sheet names a chapter's census puts in a battle: a story battle's ENTD or a random one
    (a proposal: an ENTD that only stages a unit counts too)."""
    key = ('fights', chapter)
    if key not in _c:
        f = FFT / ('campaign/census/chapter-%02d.json' % chapter)
        out = set()
        if f.exists():
            d = json.loads(f.read_text())
            bat = {'ENTD ' + b['entd'].upper() for b in d['story_battles'] if b.get('entd')}
            for x in d['cast']:
                if any(src in bat or src.endswith('(random)') for src in x.get('sources', [])):
                    out.add(x['file'].split('/')[-1][:-4])
        _c[key] = out
    return _c[key]


def group(p, chapter=1):
    """A person's group (GROUPS) and display name, for the lists."""
    s = sheet(p['canonical'])
    if s.get('evt'):                                # a scene's person on a borrowed body
        return 'S', p['name']
    j = _job(s['name'])
    if j:
        return 'J', j[1]
    if p['key'] in MAIN:
        return 'M', p['name']
    if s['shp'] in MONSTER_FAMILIES or s['name'] in MONSTER_SHEETS:
        return ('C' if chapter in p['chapters'] else 'X'), MONSTER_NAMES.get(p['key'], p['name'])
    names = {sheet(i)['name'] for i in p['sheets']}
    return ('B' if names & fights(chapter) and p['key'] not in STAGED else 'S'), p['name']


def group_order(c):
    """Sort key of a catalogue entry: its group, then the job's order or the chapter it comes in."""
    j = _job(c['file']) if c['group'] == 'J' else None     # a scene's person may borrow a job's body
    return ([g for g, _ in GROUPS].index(c['group']), j[0] if j else 0, c['file'].endswith('_W'),
            c['chapters'][:1] or [9], c['canonical'])


def catalogue():
    """Every character: chapters, family, costumes, pose counts and verdicts so far."""
    out = []
    for p in persons():
        rec = record(p['key']) if path(p['key']).exists() else None
        v = [x.get('verdict') for x in (rec or {}).get('poses', {}).values() if x.get('verdict')]
        s = sheet(p['canonical'])
        out.append(dict(key=p['key'], name=p['name'], canonical=p['canonical'],
                        file=('scène, EVTCHR %d' % s['evt'][0]) if s.get('evt') else s['name'],
                        family='FMB1' if s.get('fmb') else s['shp'], chapters=p['chapters'], costumes=len(p['costumes']),
                        opens=p['opens'], named=p['named'],
                        group=group(p)[0], label=group(p)[1],
                        kept=sum(1 for x in v if x['value'] == 'kept'),
                        dropped=sum(1 for x in v if x['value'] == 'dropped'),
                        proposed=sum(1 for x in v if x['state'] == 'proposed'),
                        notes=sum(1 for n in (rec or {}).get('notes', []) if n['state'] == 'open')))
    for n, c in enumerate(sorted(out, key=group_order)):     # the console's order, for the web's groups
        c['order'], c['group_name'] = n, dict(GROUPS)[c['group']]
    return out


def _middles(ch, taken):
    """S17 + P2 (user 2026-12-21: « les plus importantes sont celles du début et de la fin »;
    2026-12-22: « une image sur deux pour le reste », everywhere): a battle animation ships the
    frames of posebudget.frame_rule (first, last, held, one in two of the others); a pose no
    battle animation showing it keeps is proposed dropped, the kept frame before it in its
    first animation as substitute. Scene gestures: posebudget's chapter budget. Returns
    (pose, 'dropped', note, substitute, confidence)."""
    import posebudget
    seqs = []
    for a in ch['anims']:
        st = [s for s in (a['facings'][0]['steps'] if a['facings'] else ()) if s.get('pose')]
        if a.get('alias') is None and a['actions'] and st:
            seq, w = [s['pose'] for s in st], [s['wait'] for s in st]
            seqs.append((a['key'], seq, w) + posebudget.frame_rule(seq, w))
    key_ = set().union(*(set(k) for *_, k, _ in seqs)) if seqs else set()
    byp = {q['pose']: q for q in ch['poses']}
    out = []
    for q in ch['poses']:
        p = q['pose']
        if p in key_ or p in taken or q['native30'] or q['bytes'] is None or \
                (q['verdict'] and q['verdict']['state'] == 'approved'):
            continue
        a = next(((k, w, sub) for k, seq, w, _, sub in seqs if p in sub), None)
        if a is None or a[2][p] not in byp:
            continue
        k, w, sub = a
        cycle = posebudget.even(w)
        out.append((p, 'dropped', 'image du milieu de l\'animation %s : %s la remplace (début, fin, pose tenue et '
                    'une image sur deux gardés)%s' % (k, sub[p], ' ; rythme régulier (cycle ou tour) : une image '
                                                     'sur deux le rend saccadé' if cycle else ''),
                    sub[p], 'moyenne' if cycle else 'haute'))
    return out


def propose(key, threshold=8):
    """Claude's arbitration, as proposals (the user approves): native30 kept; a pose the
    converter cannot make dropped with its reason; a pose a player cannot tell from its
    group's representative on the TI (clusters) dropped with it as substitute; costume sheets
    dropped (one canonical body per person). The representatives outside native30 are left
    to the user. Returns what it proposed."""
    ch = character(key)
    k = ch['person']['key']
    rep = clusters(ch['person']['canonical'], ch['poses'], threshold)
    done = []
    for q in ch['poses']:
        if q['verdict'] and q['verdict']['state'] == 'approved':
            continue
        r = rep.get(q['pose'])
        if q['native30']:
            done.append((q['pose'], 'kept', 'profil livré native30', None, 'haute'))
        elif q['bytes'] is None:
            done.append((q['pose'], 'dropped', q['warn'], None, 'haute'))
        elif r and r != q['pose']:
            done.append((q['pose'], 'dropped', 'indiscernable de %s sur TI (≤ %d px, miroir compris) : réutiliser %s'
                         % (r, threshold, r), r, 'haute'))
    done += _middles(ch, {d[0] for d in done})
    for pid, v, note, sub, conf in done:
        decide(k, pid, v, by='claude', note=note, substitute=sub, confidence=conf)
    for c in ch['costumes']:
        if not (c['verdict'] and c['verdict']['state'] == 'approved'):
            decide(k, c['sheet']['id'], 'dropped', by='claude', costume=True,
                   note='changement d\'habit : un seul corps par personnage (décision 2026-11-24)')
    return done


# ---------------------------------------------------------------- GIF (CLI, review)

def gif(key, anim, out, facing=0, scale=3, speed=1.0):
    """PS1 (2x) | TI (1:1) | TI (3x) of one animation, the original's waits, as a GIF."""
    from PIL import Image, ImageDraw
    ch = character(key)
    i = ch['person']['canonical']
    a = next(x for x in ch['anims'] if x['key'] == str(anim))
    tl = a['facings'][min(facing, len(a['facings']) - 1)]
    x0, y0, x1, y1 = a['box']
    pw, ph = (x1 - x0) * 2, (y1 - y0) * 2
    tw, th = units.W * scale, units.H * scale
    W_, H_ = pw + units.W + tw + 48, max(ph, th) + 28
    frames, durations = [], []
    for st in tl['steps']:
        im = Image.new('RGB', (W_, H_), (60, 60, 66))
        d = ImageDraw.Draw(im)
        ps = Image.fromarray(ps1_rgba(i, st['pose'])[y0:y1, x0:x1])
        ti = Image.fromarray(ti_rgba(i, st['pose']))
        if st['flip'] & 1:
            ps, ti = ps.transpose(Image.FLIP_LEFT_RIGHT), ti.transpose(Image.FLIP_LEFT_RIGHT)
        ps = ps.resize((pw, ph), Image.NEAREST)
        im.paste(ps, (8, 20), ps)
        lcd = Image.new('RGB', (units.W, units.H), tuple(int(v) for v in LCD[0]))
        lcd.paste(ti, (0, 0), ti)
        im.paste(lcd, (pw + 20, 20))
        im.paste(lcd.resize((tw, th), Image.NEAREST), (pw + units.W + 32, 20))
        d.text((8, 4), 'PS1 (reconstruction) %s %s  pose %s' % (ch['person']['name'], anim, st['pose']),
               fill=(230, 230, 230))
        frames.append(im)
        durations.append(max(20, int(1000 * st['wait'] / TICKS / speed)))
    if not frames:
        raise ValueError('animation %s shows no frame' % anim)
    frames[0].save(out, save_all=True, append_images=frames[1:], duration=durations, loop=0)
    return out
