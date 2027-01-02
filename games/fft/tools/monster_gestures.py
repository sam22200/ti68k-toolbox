#!/usr/bin/env python3
"""The gestures of the monsters' own techniques, packed into the FMG1 bank `ffme`.

monster_body_assets.py ships one attack a family, SEQ animation 0x3e: right for the plain
Attack and for the techniques that strike "with the weapon" (Choco Attack, Bite, Eye Gouge,
Tentacle, Beak, Shake Off, Tail Swing). Every other technique has its own animation in the
disc's ability table (action_anims.py). This converts them with the same scale, palette and
approved look. A picture the family's body already ships is a reference into its bank
(ffmb..ffmd, so build those first); a new one is stored once, as an LZSA1 stream. Of the new
ones only those worth their bytes are kept (`thin`): the others show the family's closest picture.
Before any technique the original also plays its charge set's start
(battle_state_enter_pre_attack_animation, SEQ 0x2a: the Chocobo's wing beat). PREPARE gives it
back to a family from frames its gestures already ship, so it costs slots and no picture.

Read from the disc besides the ordinary sheet:
  - frames past the SHP header's second start come from the family's SP2 file
    (g_battle_gfx_sp2_files 0x800951cc, sector and size per sheet: a raw 256 x 256 page);
  - the script's own shifts (MOVE_UNIT_*: a jump, a lunge) become each slot's feet: 28 source
    units a tile = 12 x 6 TI pixels forward, the height at the family's scale;
  - its slides (0xc1, "distortion") to the target are drawn half a tile, the target's own tile
    being the engine's to know.
Format and clock: campaign/MONSTER_BODY.md, "Gestures".

    monster_gestures.py -o games/fft/campaign/data/ffme.bin
"""
import argparse
import json
from pathlib import Path
import struct

import numpy as np
from PIL import Image

import action_anims
import battle
import core_audit
import extract
import monster_body_assets as body
import monster_body_bank as bank
import monster_eyes
import monster_ko_review as source
from monster_animation_oracle import Timeline
from monster_appearance import REPRESENTATIVE_JOBS, approved_look
from monster_combat_review import attack_pixels
from monster_formation_review import thumbnail

ATTACK = 0x3e
SP2_FILES = 0x800951cc
FIRST, LAST = 0x109, 0x155                      # the monsters' abilities
HEADER, ROW = 196, 10                           # the bank's: before the gesture rows, a row
SIZE, FEET = (96, 80), (48, 56)
TILE, RISE = 28, 36                             # source units; the rise: -0x24000 in 20.12
AHEAD, HOME = (2, 4, 6, 13), (3, 5, 7)          # the slides to the target, and back (battle_unit_dispatch_distortion_animation)
WORTH = 10                                      # thin(): the user's pick, 2026-12-25 (53 KB to 35; 0 keeps all)
PREPARE = {94: (((32, 2), (91, 3), (32, 1), (93, 4)),     # job: (front, back), (SHP frame, game ticks)
                ((35, 2), (97, 3), (35, 1), (36, 4)))}
MUST = {94: (93, 36)}                           # kept whatever they weigh: the wing's blow ends at the
                                                # bottom (the user saw it missing, 2027-01-01)
# The user's own gesture for a technique, in place of the disc's: (job, animation) -> front and
# back (SHP frame, source ticks, source units forward), the ticks of the blow and of the strike.
# Goblin Punch on the disc spins on its tile then strikes there; the user wants it to run at its
# victim (2027-01-02). Tackle is the disc's dash with a start: an effect cannot begin before ten ticks.
LUNGE = {(97, 125): (((92, 4, 0), (93, 8, -2), (92, 2, 3), (92, 2, 7), (97, 2, 10), (98, 2, 13),
                      (99, 16, 15), (98, 2, 11), (97, 2, 7), (92, 2, 3), (92, 2, 0)),
                     ((141, 4, 0), (142, 8, -2), (141, 2, 3), (141, 2, 7), (146, 2, 10), (147, 2, 13),
                      (148, 16, 15), (147, 2, 11), (146, 2, 7), (141, 2, 3), (141, 2, 0)), 20, 34),
         (97, 106): (((92, 2, 0), (93, 8, -2), (92, 2, 3), (92, 2, 6), (92, 2, 8), (92, 2, 11), (92, 2, 14),
                      (100, 10, 14), (100, 2, 10), (100, 2, 7), (100, 2, 3), (100, 2, 0)),
                     ((141, 2, 0), (142, 8, -2), (141, 2, 3), (141, 2, 6), (141, 2, 8), (141, 2, 11), (141, 2, 14),
                      (149, 10, 14), (149, 2, 10), (149, 2, 7), (149, 2, 3), (149, 2, 0)), 20, 28)}
TOUCH = {(97, 103): 18}                         # a blow the script does not mark: Turn Punch's first
SHOWN = 24                                      # source ticks a loop only the effect ends is played before it
OPERANDS = {0xc0: 1, 0xc1: 2, 0xc4: 2, 0xc6: 1, 0xc7: 2, 0xc8: 2, 0xc9: 2, 0xca: 1, 0xd3: 1, 0xd4: 1,
            0xd6: 1, 0xd7: 1, 0xd8: 1, 0xd9: 2, 0xdb: 1, 0xdd: 1, 0xe2: 1, 0xe3: 1, 0xe4: 1, 0xe5: 2,
            0xe6: 2, 0xe7: 2, 0xe8: 2, 0xe9: 1, 0xea: 2, 0xed: 1, 0xee: 1, 0xef: 1, 0xf0: 1, 0xf1: 2,
            0xf2: 2, 0xf3: 1, 0xf4: 1, 0xf5: 1, 0xf6: 1, 0xf7: 3, 0xf8: 2, 0xf9: 2, 0xfa: 3, 0xfb: 2,
            0xfc: 2, 0xfd: 1}
MOVES = {0xcb: ('down', -2), 0xcc: ('down', -1), 0xcf: ('down', 2), 0xd0: ('down', 1),
         0xcd: ('fore', -2), 0xce: ('fore', -1), 0xd1: ('fore', 2), 0xd2: ('fore', 1)}


def signed(v):
    return v-256 if v > 127 else v


def script(seq, index):
    offset = struct.unpack_from('<I', seq, 4+4*index)[0]
    if offset == 0xffffffff:
        raise ValueError('missing SEQ animation %02x' % index)
    return 0x406+offset


def timeline(seq, index, shown=0, limit=400):
    """([(frame, wait, flip, forward, down)], hit tick or None, strike tick): the script player
    (battle_gfx_run_unit_seq_script) with nothing to wait for, 60 ticks a second. The strike is
    where the script waits for the effect (WEAPON_SHEATHE_CHECK_2, or a frame without a wait),
    else its end. shown: play a waiting loop at least that long, for one the effect alone ends.
    Checked against the retail player: check()."""
    pos = script(seq, index)
    base = {'fore': 0, 'down': 0}
    bias = slow = flags = loops = clock = 0
    slide = hit = strike = None
    steps = []

    def place(t):
        """The body's shift at t, its slide included: forward ends half a tile on, back at home."""
        f, d = base['fore'], base['down']
        if slide:
            kind, length, begun, f0, d0 = slide
            part = min(1.0, (t-begun)/length)
            f += f0+((TILE/2 if kind in AHEAD else 0 if kind in HOME else f0)-f0)*part
            d += d0+((-RISE if kind == 0 else 0 if kind == 1 or kind in HOME else d0)-d0)*part
            if kind in (4, 5):                   # an arc
                d -= RISE*4*part*(1-part)
        return f, d
    while len(steps) < limit:
        if seq[pos] != 0xff:
            wait = seq[pos+1]+slow if seq[pos+1] else 0
            steps.append(((seq[pos]+bias) & 255, wait, flags & 6) + place(clock+wait))
            clock += wait
            pos += 2
            if not wait:
                return steps, hit, clock if strike is None else strike
            continue
        op, arg, start = seq[pos+1], seq[pos+2:pos+5], pos
        pos += 2+OPERANDS.get(op, 0)
        if op == 0xd5 and clock < shown:
            pos = script(seq, index)
        elif op in (0xfe, 0xff, 0xd5):
            return steps, hit, clock if strike is None else strike
        elif op in MOVES:
            axis, by = MOVES[op]
            base[axis] += by
        elif op == 0xee:
            base['fore'] += signed(arg[0])
        elif op == 0xef:
            base['down'] += signed(arg[0])
        elif op == 0xfa:
            base['down'] += signed(arg[1])
            base['fore'] += signed(arg[2])
        elif op == 0xec:
            flags ^= 2
        elif op == 0xeb:
            flags ^= 4
        elif op == 0xd8:
            bias = signed(arg[0])
        elif op == 0xdb:
            slow = signed(arg[0])
        elif op == 0xde and hit is None:
            hit = clock
        elif op in (0xd3, 0xd6):                 # back while the effect plays
            if signed(arg[0]) < -2 and clock < shown:
                pos = start+signed(arg[0])
            elif strike is None and op == 0xd6:
                strike = clock
        elif op == 0xc1:
            f, d = place(clock)
            slide = (arg[0], max(1, arg[1]), clock, f-base['fore'], d-base['down'])
        elif op == 0xc0 and slide and clock-slide[2] < slide[1]:
            pos = start+signed(arg[0])           # until the slide is over
        elif op == 0xfc:
            loops = loops-1 if loops else arg[1]
            if loops:
                pos = start+signed(arg[0])
    raise ValueError('timeline exceeds %d steps' % limit)


def check(oracle, seq, index, sheet):
    """The retail player draws the same bodies for the same waits, up to the first wait on a slide."""
    ours = timeline(seq, index)[0]
    try:
        retail = [(s['frame'], s['wait'], s['flags'] & 6)
                  for s in oracle.trace(seq, index, sheet, limit=400)['steps'] if s['wait']]
    except ValueError as why:
        if 'unexpected retail dependency' in str(why):
            return 0
        raise
    mine = [(f, w, k) for f, w, k, _, _ in ours if w]
    n = 0
    for a, b in zip(retail, mine):
        if a != b:
            break
        n += 1
    if n < len(retail) and b'\xff\xc1' not in seq[script(seq, index):script(seq, index)+60]:
        raise ValueError('animation %02x: step %d is %s in the original, %s here'
                         % (index, n, retail[n:n+1], mine[n:n+1]))
    return n


def ticks(steps):
    """Source waits (60 a second) to the game's (30): the running clock is rounded, not each wait."""
    out, clock, given = [], 0, 0
    for step in steps:
        clock += step[1]
        n = max(0, (clock+1)//2-given)
        given += n
        out.append(n)
    return out


class Family:
    """A family's sheets and approved conversion, as monster_body_assets.family_poses reads them."""
    def __init__(self, bd, disc, files, oracle, job, selection):
        self.job, self.oracle = job, oracle
        self.sheet, self.palette = bd.at(battle.JOBS+48*job, 48)[45:47]
        shp_id, seq_id = bd.bat[0x80094748-battle.BAT+4*self.sheet:][:2]
        extents = {v[0]: k for k, v in files.items()}
        path = extents[struct.unpack_from('<I', bd.bat, 0x80094cd4-battle.BAT+8*self.sheet)[0]]
        self.spr, self.shp, self.seq = [disc.read(*files[p]) for p in (
            path, f'BATTLE/{source.SHP[shp_id]}.SHP', f'BATTLE/{source.SEQ[seq_id]}.SEQ')]
        self.attack, self.sp2 = struct.unpack_from('<HH', self.shp, 4)
        self.attack_page = self.spr[:512]+attack_pixels(self.spr)+self.spr[0x8200:0x9200]+bytes(24*128)
        lba = struct.unpack_from('<I', bd.bat, SP2_FILES-battle.BAT+8*self.sheet)[0]
        self.sp2_page = self.spr[:512]+disc.read(*files[extents[lba]]) if lba else None
        self.scale = selection['scale_milli']
        self.look, self.heads = approved_look(path), monster_eyes.Heads(path, self.spr, self.shp)

    def picture(self, frame, flip):
        page = self.spr if frame < self.attack else self.attack_page if frame < self.sp2 else self.sp2_page
        if page is None:
            raise ValueError('frame %d needs an SP2 file' % frame)
        canvas = source.compose(page, source.shape(self.shp, frame))
        if flip & 2:
            canvas = np.roll(canvas[:, ::-1], 1, 1)     # around column 64, the feet
        if flip & 4:
            raise ValueError('a body upside down')
        return thumbnail(canvas, self.spr, self.palette, scale_milli=self.scale, width=SIZE[0], height=SIZE[1],
                         feet=FEET, outline=False, look=self.look, heads=self.heads)[0]

    def encoded(self, frame, out):
        """A frame's picture as thin() compares it: its bytes without the feet."""
        body.png(self.picture(frame, 0), out/f'{self.job}-must-{frame}.png')
        p = bank.encode(*bank.body(Image.open(out/f'{self.job}-must-{frame}.png'), FEET))
        return p[:2]+p[4:]

    def prepare(self, side, out, stem):
        """The family's preparation (PREPARE) as gesture() gives its slots: [] without one."""
        slots = []
        for frame, wait in PREPARE[self.job][side] if self.job in PREPARE else ():
            name = f'{stem}-{frame}-0.png'
            if not (out/name).exists():
                body.png(self.picture(frame, 0), out/name)
            slots.append([name, 0, 0, wait])
        return slots

    def gesture(self, index, out, stem):
        """One facing: [(PNG name, feet row and column shifts, wait)] and the strike, in game ticks."""
        steps, hit, strike = timeline(self.seq, index, SHOWN)
        if (self.job, index >> 1) in LUNGE:
            *sides, hit, strike = LUNGE[self.job, index >> 1]
            steps = [(f, w, 0, ahead, 0) for f, w, ahead in sides[index & 1]]
        self.hit = (hit or TOUCH.get((self.job, index >> 1), strike))//2
        waits, back = ticks(steps), index & 1
        if not steps[-1][1]:
            waits[-1] = 4                        # held: the engine stays on the last picture
        slots = []
        for (frame, _, flip, fore, down), wait in zip(steps, waits):
            if not wait:
                continue
            if not frame:                        # no body at all (blown up, or a blink): the last one stays
                if slots:
                    slots[-1][3] += wait
                continue
            name = f'{stem}-{frame}-{flip}.png'
            if not (out/name).exists():
                body.png(self.picture(frame, flip), out/name)
            # forward is down-left on a front view, up-left on a back one (the engine mirrors)
            up = -round(fore*6/TILE)*(-1 if back else 1)-round(down*self.scale/1000)
            slot = [name, up, round(fore*12/TILE), wait]
            if slots and slots[-1][:3] == slot[:3] and slots[-1][3]+wait < 256:
                slots[-1][3] += wait
            else:
                slots.append(slot)
        return slots, max(1, min((strike+1)//2, sum(s[3] for s in slots)))


def techniques():
    """{ability: animation} of the monsters' techniques."""
    return {r['id']: r['action'][0] if len(r['action']) == 1 else ATTACK
            for r in action_anims.abilities() if FIRST <= r['id'] <= LAST}


def shipped(folder):
    """{job: {picture bytes without its feet: (offset in the job's body bank, picture)}}."""
    out = {}
    for name in ('ffmb', 'ffmc', 'ffmd'):
        raw = (folder/(name+'.bin')).read_bytes()
        bank.validate(raw)
        fams, slots = struct.unpack_from('>HH', raw, 4)
        base = bank.HEADER+4*fams+4*bank.ANIMS*fams
        at = {o: raw[o:o+4+4*raw[o]*raw[o+1]] for o in struct.unpack_from(f'>{slots}H', raw, base)}
        for k, f in enumerate(raw[8:8+bank.JOBS]):
            if f != 255:
                out[bank.JOB0+k] = {p[:2]+p[4:]: (o, p) for o, p in at.items()}
    return out


def pixels(p):
    """A picture's values around its feet on a common canvas: 0 nothing, 1..4 its greys, 5 outline."""
    h, w = p[0], p[1]
    planes = np.frombuffer(p[4:4+4*h*w], np.uint8).reshape(4, w//2, h, 2)
    a, b, clear, inside = [np.unpackbits(x.transpose(1, 0, 2).reshape(h, w), axis=1) for x in planes]
    v = np.where(inside, 1+a+2*b, np.where(clear, 0, 5)).astype(np.uint8)
    out, y, x = np.zeros((100, 130), np.uint8), 70-p[2], 65-p[3]
    top, left = max(0, y), max(0, x)
    v = v[top-y:100-y, left-x:130-x]
    out[top:top+v.shape[0], left:left+v.shape[1]] = v
    return out


def thin(gestures, uses, have, ready=0, must=()):
    """A family's gestures with the new pictures that are worth it. A picture's gain is the share
    of the body it corrects, times the ticks it shows (and the root of the techniques that share
    the gesture), over what the pictures already there show in its place; the best gain a KB is
    kept until it falls under WORTH. A facing that moves in the original keeps two pictures.
    gestures: (front, back, strike) as pack() takes them; uses: techniques a gesture;
    ready: each facing's first slots, the preparation, which ask for no picture of their own; must: pictures kept first."""
    raws = {('body', o): p for o, p in have.values()}
    body_keys, weight, size = list(raws), {}, {}
    def key(slot):
        return ('body', slot[0]) if slot[0] is not None else ('new', slot[1][:2]+slot[1][4:])
    sides = [(side, n) for g, n in zip(gestures, uses) for side in g[:2]]
    for side, n in sides:
        for i, slot in enumerate(side):
            k = key(slot)
            if k[0] == 'new':
                raws.setdefault(k, slot[1])
                if i < ready:
                    continue
                weight[k] = weight.get(k, 0)+slot[2]*n**.5
                size.setdefault(k, len(extract.lzsa1pack(slot[1]))/1000)
    view = {k: pixels(p) for k, p in raws.items()}
    area = {k: max(1, int((v > 0).sum())) for k, v in view.items()}
    memo = {}
    def off(p, q):                               # the share of p's body that q shows wrong
        if (p, q) not in memo:
            memo[p, q] = int((view[p] != view[q]).sum())/area[p]
        return memo[p, q]
    kept = [k for k in weight if k[1] in must]
    best = {p: min(off(p, b) for b in body_keys+kept) for p in weight}
    def frozen():
        out = set()
        for side, _ in sides:
            shown = {key(s) for s in side[ready:]}
            if len(shown) > 1 and len({min(body_keys+kept, key=lambda a: off(p, a)) for p in shown}) < 2:
                out |= {p for p in shown if p in weight and p not in kept}
        return out
    while len(kept) < len(weight):
        gain = {c: sum(weight[p]*max(0, best[p]-off(p, c)) for p in weight)/size[c] for c in weight if c not in kept}
        if max(gain.values()) < WORTH:
            gain = {c: v for c, v in gain.items() if c in frozen()}
            if not gain:
                break
        kept.append(max(gain, key=gain.get))
        best = {p: min(v, off(p, kept[-1])) for p, v in best.items()}
    def swap(slot):
        k = key(slot)
        to = min(body_keys+kept, key=lambda a: (off(k, a), a != k))
        old, new = raws[k], raws[to]             # the feet stay where they were
        return [to[1] if to[0] == 'body' else None, new, slot[2], slot[3]-old[2]+new[2], slot[4]-old[3]+new[3]]
    out = []
    for g in gestures:
        both = []
        for side in g[:2]:
            row = []
            for s in map(swap, side):
                if row and row[-1][:2]+row[-1][3:] == s[:2]+s[3:]:
                    row[-1][2] += s[2]
                else:
                    row.append(s)
            both.append(row)
        out.append((*both, g[2]))
    return out


def pack(index, lands, own, gestures, begins):
    """index: ability -> gesture + 1; gestures: [(front slots, back slots, strike)], a slot being
    (body bank offset or None, picture, wait, rows above the feet, columns left of them)."""
    refs, rows, timing, stream, seen, tables = [], b'', bytearray(), bytearray(), {}, []
    for front, back, strike in gestures:
        for side in (front, back):
            total = sum(s[2] for s in side)
            if not 1 <= total <= 255 or any(not 1 <= s[3] <= 127 or not -128 <= s[4] <= 127 for s in side):
                raise ValueError(f'a gesture of {total} ticks, or feet out of range')
            rows += struct.pack('>HBB', len(tables), len(side), total)
            tables += side
        rows += bytes((strike, 0))
    count = len(tables)
    store = HEADER+ROW*len(gestures)+2*count+3*count+(count & 1)
    for offset, picture, *_ in tables:
        if offset is not None:
            refs.append(offset)
            continue
        if picture not in seen:
            seen[picture] = store+len(stream)
            packed = extract.lzsa1pack(picture)
            stream += packed+bytes(len(packed) & 1)
        refs.append(seen[picture] | 1)           # odd: a stream of this bank, offsets being even
    raw = b'FMG1'+struct.pack('>HBB', count, len(gestures), 0)
    raw += bytes(index.get(a, 0) for a in range(FIRST, LAST+1))+b'\0'+bytes(lands)+bytes(own)
    raw += bytes(begins.get(a, 0) for a in range(FIRST, LAST+1))+b'\0'+rows
    raw += struct.pack(f'>{count}H', *refs)+bytes(t[2] for t in tables)+bytes(t[3] for t in tables)
    raw += bytes(t[4] & 255 for t in tables)+bytes(count & 1)
    assert len(raw) == store
    raw += stream
    if len(raw) > 65512:
        raise ValueError(f'FMG1 is {len(raw)} bytes: one archive variable holds 65512')
    validate(raw)
    return raw, dict(gestures=len(gestures), slots=count, new=len(seen), bytes=len(raw))


def validate(raw):
    """The cold C gate (monster_gesture_valid), and each stream unpacked."""
    count, n = struct.unpack_from('>HB', raw, 4)
    if raw[:4] != b'FMG1' or not n or not count or any(v > n for v in raw[8:8+LAST-FIRST+1]):
        raise ValueError('Invalid FMG1 bank: header')
    base = HEADER+ROW*n
    waits, store = base+2*count, base+5*count+(count & 1)
    for g in range(2*n):
        start, k, total = struct.unpack_from('>HBB', raw, HEADER+ROW*(g//2)+4*(g & 1))
        if not k or start+k > count or not total or sum(raw[waits+start:waits+start+k]) != total:
            raise ValueError('Invalid FMG1 bank: sequence')
    for ref in struct.unpack_from(f'>{count}H', raw, base):
        if ref & 1:
            if not store <= ref-1 < len(raw):
                raise ValueError('Invalid FMG1 bank: offset')
            p = extract.unlzsa1(raw[ref-1:])
            if not 1 <= p[0] <= bank.ROWS or p[1] not in (2, 4, 6) or len(p) < 4+4*p[0]*p[1]:
                raise ValueError('Invalid FMG1 bank: picture')


def effect_leads():
    """ability -> ticks from the start of its effect to its first picture, -1: on the blow (campaign/effects.json).
    A technique playing another's bank keeps the lead of its own file when its row names it (Scratch);
    `begin` is the tick read on the PS1 film of the real monster, when the file's lead is not it (Small Bomb)."""
    rows = json.loads((body.HERE/'campaign/effects.json').read_text())['effects']
    own = {e['ability']: e.get('begin', e['lead']) for e in rows if 'lead' in e}
    return {int(e['ability'], 16): -1 if e.get('at_hit') else own.get(e['ability'], own[e.get('of', e['ability'])])
            for e in rows if e.get('of', e['ability']) in own}


def build(args):
    disc, files = extract.disc_files(str(args.disc))
    bd, own = battle.Disc(str(args.disc)), techniques()
    oracle, have = Timeline(bd), shipped(args.out.parent)
    approved = json.loads((args.approved/'results.json').read_text())['rows']
    sets = action_anims._disc()['sets']
    args.poses.mkdir(parents=True, exist_ok=True)
    for old in args.poses.glob('*.png'):
        old.unlink()
    index, lands, strikes, gestures, report = {}, [], [], [], []
    begins, leads = {}, effect_leads()
    for f, job in enumerate(REPRESENTATIVE_JOBS):
        fam = Family(bd, disc, files, oracle, job, approved[f])
        _, hit, strike = timeline(fam.seq, 2*ATTACK)
        lands.append((hit+1)//2)
        strikes.append((strike+1)//2)
        seen, first = {}, len(gestures)

        def begin(ab, ready, strike, hit):
            # The original starts the effect with the animation, and its first picture comes
            # `lead` ticks later: never after the strike, where the gesture would stand waiting.
            if ab in leads:
                # No effect starts before the action's own ten ticks (ACT_WIND to ACT_HIT - 1): named
                # earlier (the skeletons' gesture strikes on 6), the map went dark, lit again, dark.
                begins[ab] = max(10, min(ready+(hit if leads[ab] < 0 else leads[ab]), strike))
        for ab in (a for k in range(3*f, 3*f+3) for a in sets[action_anims.HUMAN_SET_COUNT+k] if a in own):
            anim = own[ab]
            if anim == ATTACK and job not in PREPARE:
                begin(ab, 0, strikes[-1], lands[-1])
                continue                         # the family's attack, as its body bank plays it
            if anim not in seen:
                sides = []
                for side in (0, 1):
                    check(oracle, fam.seq, 2*anim+side, fam.sheet)
                    slots, tick = fam.gesture(2*anim+side, args.poses, f'{job}-{side}')
                    ready = fam.prepare(side, args.poses, f'{job}-{side}')
                    slots = ready+slots
                    strike = strike if side else tick+sum(s[3] for s in ready)
                    row = []
                    for name, up, ahead, wait in slots:
                        p = bank.encode(*bank.body(Image.open(args.poses/name), FEET))
                        row.append((have[job].get(p[:2]+p[4:], (None,))[0], p, wait, p[2]+up, p[3]+ahead))
                    sides.append(row)
                gestures.append((*sides, strike))
                seen[anim] = len(gestures)
                report.append(dict(job=job, animation=anim, strike=strike, hit=fam.hit,
                                   ticks=[sum(s[2] for s in side) for side in sides]))
            begin(ab, sum(w for _, w in PREPARE.get(job, ((),))[0]), report[seen[anim]-1]['strike'], report[seen[anim]-1]['hit'])
            if index.setdefault(ab, seen[anim]) != seen[anim]:
                raise ValueError('ability %x: two families, two gestures' % ab)
        count = list(index.values())
        gestures[first:] = thin(gestures[first:], [count.count(g+1) for g in range(first, len(gestures))], have[job],
                                len(PREPARE[job][0]) if job in PREPARE else 0,
                                [fam.encoded(n, args.poses) for n in MUST.get(job, ())])
    raw, info = pack(index, lands, strikes, gestures, begins)
    args.out.write_bytes(raw)
    (args.poses/'gestures.json').write_text(json.dumps(dict(
        abilities={hex(a): v for a, v in sorted(index.items())}, lands=lands, strikes=strikes,
        begins={hex(a): v for a, v in sorted(begins.items())}, gestures=report), indent=1)+'\n')
    print(args.out.name+': '+json.dumps(info))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    here = body.HERE/'campaign'
    ap.add_argument('--disc', type=Path, default=core_audit.DEFAULT_DISC)
    ap.add_argument('--approved', type=Path, default=here/'x/monster-family-review')
    ap.add_argument('-o', '--out', type=Path, default=here/'data/ffme.bin')
    ap.add_argument('--poses', type=Path, default=here/'x/monster-gestures')
    build(ap.parse_args())


if __name__ == '__main__':
    main()
