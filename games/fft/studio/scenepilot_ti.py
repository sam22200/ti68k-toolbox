"""The scene pilot's data for the real scene player (2026-12-22, the user: « D'abord le vrai
lecteur »): 00d played by campaign/scene.c (fftscn), the chapel's format B0 unchanged
(tools/scenes.py FSC1, beats as tools/opening_assets.py writes them). A trial: the files are
written under x/studio/scenes/S/ti-real/, never into a package, and nothing here is approved.

- ffs3: one PLAY step (tools/scene_pack.py: a STORY packed, 2026-12-23): the picture (the view the pilot found, its default crop: 160 x 100,
  ZX0, sp.window) and its beats. Silent beats (hold = TI frames, 32 a second) where the trace
  changes with no line open; one dialogue beat per line, its actors as at the line's middle.
  Every beat carries one event (opening_find, advance: a beat of another event ends the step).
  Its script carries the pose table (logical -> frame key, bit 15 mirrored).
- ffsq: the frames the chapter's banks (ffca..ffcd) do not hold: this scene's alone here, the
  whole chapter's in one bank once `pooled` has built it (each pose once).
- ffcp: the core's portraits with the speakers' added from their sheets (common_portraits),
  for this trial only.

B0 grew a vertical scroll over a tall picture with a blank sky above it (scene.c PIC_ROWS,
PIC_SKY, beat_vpan) and the box's side per line (bit 7 of a beat's event). What it cannot say
(the user's decision whether to extend it): a gesture inside a line (one pose per actor per beat), walking frames for actors
outside the chapel's sprite groups (gfx >= 11 slide without a walk cycle)."""
import json
import math
import pickle
import struct
import sys
from pathlib import Path

import numpy as np

import scenestudio as sc
from lookposes import SEEN
import spritestudio as ss
import scenepilot as sp

FFT = sc.FFT
sys.path.insert(0, str(FFT / 'tools'))
import blast_assets  # noqa: E402
import scene_pack  # noqa: E402
import scene_stage  # noqa: E402
import scenes  # noqa: E402
import still_picture  # noqa: E402
from scene_stage import ascii_text, battle_frames  # noqa: E402

TI_HZ = 32
EVENT = 14
BOLT = 10                               # a shot's way to its target, in ticks (the original: 8 units a frame)
FLASH = 0x40                            # a beat that opens on a flash (scene.c)
SET, BANK = 'ffs3', 'ffsq'
GFX0 = 12                                    # gfx 12: a glide over the beat's hold, no walk cycle (beats.inc)
SLOTS = 13                                   # scene.c's ACTOR_SLOTS (NUNIT + 2)



# Event-only persons speak with a face of EVENT/EVTFACE.BIN (OBSERVED: 8 blocks of 8192 bytes,
# each 8 faces of 32 x 48 at 4 bits, low nibble left, then 8 palettes of 16 BGR555 colours at
# 6144; empty slots repeat face 0). Face 0 is Balbanes (00d's PS1 frame 1390: white hair tied
# back, gold collar); the index per person is read off the films, not yet off the scripts.
EVTFACE = {'balbanes': 0}
# Speakers the replay's cast does not name (no key: a generic body or off stage), by the name
# on their box, each matched on a PS1 frame: Algus (025 frame 1760) has his battle sheet's
# portrait (ARU); the Fencer of the Death Corps (025 frames 1069, 1925) is EVTFACE face 48.
# Matched the same way on 2026-12-22 (face_match: each line's PS1 picture against every
# EVTFACE face and BATTLE/*.SPR portrait, mirrored too): Alma EVTFACE 29 (01c), Teta 1 (035),
# Dycedarg 3 (037), Wiegraf his sheet WIGU (02a, 046). Golagros (035, 04e), Miluda (033, 03d)
# and Gustav (02a) speak with no face on the PS1's boxes; their unit portrait is their
# Knight sheet's (KNIGHT_W, KNIGHT_M) under palettes[ENTD palette + 8]
# (battle_gfx_tint_unit_palette_for_weather_and_tile.c): their ENTD records (name ids 74-76)
# carry palette 3, hence 11, as the user's pictures show. A third field is that palette.
BY_NAME = {'algus': ('spr', 'ARU'), 'fencer': ('evt', 48), 'fencer of death corps': ('evt', 48),
           'alma': ('evt', 29), 'teta': ('evt', 1), 'dycedarg': ('evt', 3), 'wiegraf': ('spr', 'WIGU'),
           'golagros': ('spr', 'KNIGHT_M', 11), 'miluda': ('spr', 'KNIGHT_W', 11),
           'gustav': ('spr', 'KNIGHT_M', 11)}


def portrait_source(st, speaker):
    """Where a speaker's portrait comes from: ('spr', NAME) for a person with a battle sheet,
    ('evt', K) for an event-only person (EVTFACE), None when unknown (name only, reported)."""
    if (speaker or '').lower().strip() in BY_NAME:
        return BY_NAME[speaker.lower().strip()]
    cid = st.speaker_of(dict(speaker=speaker))
    if cid is None:
        return None
    w = st.who[cid]
    if w['key'] in EVTFACE:
        return ('evt', EVTFACE[w['key']])
    try:
        sh = ss.sheet(w['sheet'])
    except (KeyError, ValueError):
        return None
    if sh.get('evt'):
        return None
    return ('spr', sh['name'])


def portraits(speakers):
    """ffcp with the speakers' portraits added (FCP2, identity_pool.h): aliases first, the
    three ID directories, the five meta words, the portraits, the generic names."""
    import extract
    import common_portraits as cp
    raw = bytearray((FFT / 'campaign/data/ffcp.bin').read_bytes())
    pofs = struct.unpack_from('>H', raw, 4)[0]
    meta = list(struct.unpack_from('>5H', raw, pofs - 10))
    n_alias, at = raw[6], 7
    aliases = []
    for _ in range(n_alias):
        e = raw.index(0, at + 1)
        aliases.append((raw[at], raw[at + 1:e].decode()))
        at = e + 1
    dirs = bytes(raw[meta[0]:pofs - 10])               # the three directories (and padding)
    faces = [bytes(raw[pofs + 348 * k:pofs + 348 * (k + 1)]) for k in range(meta[4])]
    names = bytes(raw[meta[3]:])
    disc, files = extract.disc_files(sc.disc_path())
    added, missing = [], []
    have = {a for _, a in aliases}
    for name, spr in speakers:
        if name in have:
            continue
        if spr is None:
            missing.append(name)
            continue
        raw = cp.evtface(disc, files, spr[1]) if spr[0] == 'evt' else cp.portrait(disc, files, *spr[1:2], palette=(spr + (8,))[2])
        if raw not in faces:
            faces.append(raw)
        aliases.append((faces.index(raw), name))
        added.append(name)
    head = bytearray(b'FCP2') + bytes(2) + bytes([len(aliases)])
    for i, a in aliases:
        head += bytes([i]) + a.encode('ascii') + b'\0'
    d0 = len(head)
    head += dirs
    if len(head) & 1:
        head.append(0)
    m = len(head)
    head += bytes(10)
    struct.pack_into('>H', head, 4, len(head))
    shift = d0 - meta[0]
    out = head + b''.join(faces)
    names_at = len(out)
    out += names
    struct.pack_into('>5H', out, m, meta[0] + shift, meta[1] + shift, meta[2] + shift, names_at, len(faces))
    return bytes(out), added, missing


def pages(text, rows):
    """A line cut at word boundaries into parts of at most `rows` box rows (scenepilot.CHARS
    characters a row, the pilot's estimate of beats.inc's layout)."""
    if not rows:
        return [text]
    out, cur = [], ''
    for w in text.split(' '):
        nxt = (cur + ' ' + w) if cur else w
        if cur and math.ceil(len(nxt) / sp.CHARS) > rows:
            out.append(cur)
            cur = w
        else:
            cur = nxt
    return out + [cur]


def box_hides(states, parts, top):
    """The share of actor pixels a line's box hides, summed over its pages and the actors'
    states while it is open: the player's box (beats.inc: 6 + 7 px a row, its name tab 11
    more, at the top or the bottom) against each actor's 16 x 26 rectangle (feet at y)."""
    out = 0.
    for x in parts:
        h = 6 + 7 * max(1, math.ceil(len(x) / sp.CHARS))
        y0, y1 = (0, h + 10) if top else (100 - h - 11, 100)
        for acts in states:
            for a in acts:
                out += max(0, min(a[3] + 5, y1) - max(a[3] - 21, y0)) / 26
    return out


PAN_X, PAN_Y = 160, 352    # the player's reach: a picture 320 wide at most (PIC_STRIDE_MAX),
                           # 348 rows tall and 248 rows of sky above it (scene.c PIC_ROWS, PIC_SKY):
                           # the PS1 camera's openings in the sky and returns to it (035: 260 rows)
ROWS_MAX, SKY_MAX = 348, 248
PICTURE_MAX = 0xFFF0       # its six planes, one malloc block (scene.c game_scenario): 268 rows at 320 wide
FOCUS = .1                 # a window 8 px off the action's centre (movers, speaker) costs this:
                           # the action first, then the PS1 camera (the user, 2026-12-22, 01c)
CAM = .05                  # a window 8 px off the PS1 camera's framing costs this
                           # (an actor out of frame 2, a box hide up to 1), each a second
CARD = 1.                  # the same under a narration card: it opens where the PS1's does (035: in the
                           # sky, then the camera comes down on the garden)
SHOT = 8                   # a move of the camera: as an actor out of frame for four seconds
TALK_SHOT = 4              # more when it would come as a line opens after a silence
NUDGE = 24                 # px: a shorter move is never made
SHOT_MIN = 2.              # s between two moves at least
MOVE = .02                 # and 8 px of it cost this
FLIP = .15                 # a box changes side to hide this much less of the actors
ENTER = 6                       # an entrance out of frame, per second (02C: Larg came in headless)


def outside(acts, wx, wy):
    """The share of the actors' 16 x 26 rectangles (feet at x, y) outside the window."""
    out = 0.
    for a in acts:
        iw = max(0, min(a[2] + 8, wx + 160) - max(a[2] - 8, wx))
        ih = max(0, min(a[3] + 5, wy + 100) - max(a[3] - 21, wy))
        out += 1 - iw * ih / 416.
    return out


def action(b):
    """Where a beat's action is, in its actors' coordinates (body middle, feet - 13): the
    actors that move during it (feet 4 px or more from start to end) and, for a line, its
    speaker; None when nothing moves and nobody speaks. The movers' slots go in b['movers']."""
    a0 = {a[0] >> 4: a for a in b['ends'][0]} if b.get('ends') else {}
    a1 = {a[0] >> 4: a for a in b['ends'][1]} if b.get('ends') else {}
    movers = {k for k in a0.keys() & a1.keys() if abs(a0[k][2] - a1[k][2]) + abs(a0[k][3] - a1[k][3]) >= 4}
    # only what the PS1 shows is the action (035: its camera in the sky while the guards walk
    # below, unseen; the window went down 8 s before the PS1's)
    if b.get('seen'):
        movers &= {a[0] >> 4 for a, v in zip(b['actors'], b['seen']) if v}
    b['movers'] = movers
    pts = [((a0[k][2] + a1[k][2]) / 2, (a0[k][3] + a1[k][3]) / 2 - 13) for k in movers]
    if b.get('who') is not None:
        pts += [(a[2], a[3] - 13) for a in b['actors'] if a[0] >> 4 == b['who']][:1]
    if not pts:
        return None
    return sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts)


def shots(groups, wins, near=None):
    """The window of each group: the cheapest sequence of fixed shots over the whole scene, the
    camera still through a conversation and its silences (the user, 2026-12-23: « il faut que
    ce soit fixe [...] ça fait trop de micro-mouvements »; one group at a time, it went up for
    each box and back down after it). A window costs its seconds of actors out of frame or under
    the box and of distance to the action; a move costs SHOT, more as a line opens, and one
    shorter than NUDGE is never made (near: the reach's first pass, moves of any size alike)."""
    wx, wy = np.array([w[0] for w in wins], float), np.array([w[1] for w in wins], float)
    ys = sorted({w[1] for w in wins})
    row = np.array([ys.index(w[1]) for w in wins])

    def out_of(acts):
        o = np.zeros(len(wins))
        for a in acts:
            iw = np.clip(np.minimum(a[2] + 8, wx + 160) - np.maximum(a[2] - 8, wx), 0, None)
            ih = np.clip(np.minimum(a[3] + 5, wy + 100) - np.maximum(a[3] - 21, wy), 0, None)
            o += 1 - iw * ih / 416.
        return o
    costs, sides, lasts = [], [], []
    for g in groups:
        talk, c = bool(g[0]['text']), np.zeros(len(wins))
        for b in g:
            seen = [a for a, v in zip(b['actors'], b.get('seen') or [True] * len(b['actors'])) if v]
            movers = b.get('movers')
            # an actor out of frame is lost for the beat, one under the box only while the line
            # is open: twice the weight (02c: Larg scrolled out for a free box)
            c += 2 * out_of([a for a in seen if not movers or a[0] >> 4 in movers])
            c += .5 * out_of([a for a in seen if movers and a[0] >> 4 not in movers])
            c += ENTER * out_of([a for a in seen if a[0] >> 4 in b.get('enters', ())])
            if b.get('cam'):
                c += (CARD if talk and not b.get('speaker') else CAM) * (abs(wx - b['cam'][0] + 80) + abs(wy - b['cam'][1] + 50)) / 8
            if b.get('focus') and not talk:
                c += FOCUS * (abs(wx + 80 - b['focus'][0]) + abs(wy + 50 - b['focus'][1])) / 8
        side = None
        if talk:
            side = np.array([[box_hides([[tuple(a[:3] + (a[3] - y,) + a[4:]) for a in b['actors']] for b in g],
                                        [b['text'] for b in g], top) for y in ys] for top in (False, True)])[:, row]
            c += side.min(0)
        secs = max(.5, sum(b.get('hold') or b.get('dwell') or TI_HZ for b in g) / TI_HZ)
        costs.append(c / len(g) * secs)
        lasts.append(secs)
        sides.append(side)
    move = None
    if near is None:
        far = np.maximum(abs(wx[:, None] - wx), abs(wy[:, None] - wy))
        move = SHOT + MOVE * (abs(wx[:, None] - wx) + abs(wy[:, None] - wy)) / 8
        move[far < NUDGE] = np.inf
        np.fill_diagonal(move, 0)
    at = path(groups, costs, move)
    # a shot too short to be looked at joins the next one: two moves in a row are a jitter too
    joined = set()
    while move is not None:
        cuts = [0] + [k for k in range(1, len(at)) if at[k] != at[k - 1]] + [len(at)]
        k = next((b for a, b in zip(cuts, cuts[1:-1]) if sum(lasts[a:b]) < SHOT_MIN), None)
        if k is None:
            break
        joined.add(k)
        at = path(groups, costs, move, joined)
    # a line's box keeps the side of the one before it, unless it hides more there
    tops, top = [], False
    for k, side in zip(at, sides):
        if side is not None and side[int(top), k] > side[int(not top), k] + FLIP:
            top = not top
        tops.append(top)
    return [wins[k] for k in at], tops


def path(groups, costs, move, joined=()):
    """The cheapest window of each group (shots): costs a group's per window, move a move's
    per pair of windows (None: SHOT whatever its length); no move into a joined group."""
    total, back, same = costs[0], [], np.arange(len(costs[0]))
    for k, c in enumerate(costs[1:], 1):
        if k in joined:
            back.append(same)
            total = total + c
            continue
        late = TALK_SHOT if groups[k][0]['text'] and not groups[k - 1][0]['text'] else 0
        if move is None:
            m = int(total.argmin())
            stay = total <= total[m] + SHOT + late
            back.append(np.where(stay, same, m))
            total = np.where(stay, total, total[m] + SHOT + late) + c
        else:
            t = total[:, None] + move + late * (move > 0)
            back.append(t.argmin(0))
            total = t.min(0) + c
    at = [int(total.argmin())]
    for b in reversed(back):
        at.append(int(b[at[-1]]))
    return at[::-1]


def settles(st, t, within=6., still=.5):
    """When the PS1's camera comes to rest after its next move past t; None if it stands."""
    at = [(u, st.cam_at(u)) for u in np.arange(t, min(st.end, t + within), .1)]
    at = [(u, c) for u, c in at if c]
    far = lambda a, b: abs(a[0] - b[0]) + abs(a[1] - b[1])                                               # noqa: E731
    if not at or max(far(c, at[0][1]) for _, c in at) < NUDGE:
        return None
    gone = next(k for k, (_, c) in enumerate(at) if far(c, at[0][1]) >= NUDGE)
    return next((u for k, (u, c) in enumerate(at) if k >= gone and
                 all(far(c, d) < 8 for v, d in at[k:] if v <= u + still)), at[-1][0])


def frame_windows(beats, pan_y=PAN_Y, sides={}):
    """A window per beat (a line's pages share theirs and their box's side): its actors in
    frame and clear of the box, in fixed shots (shots), within the player's reach.
    beats' actors are in the scene frame's coordinates; returns the picture's origin and
    size (ox, oy, w, h) in them, each beat with its 'win' and its line's box side."""
    groups = []
    for b in beats:
        if b['line'] is not None and groups and groups[-1][0]['line'] == b['line'] and groups[-1][0]['text']:
            groups[-1].append(b)
        else:
            groups.append([b])

    def span(g):
        acts = [a for b in g for a, v in zip(b['actors'], b.get('seen') or [True] * len(b['actors'])) if v]
        cams = [(int(b['cam'][0] - 80) // 8 * 8, int(b['cam'][1] - 50) // 8 * 8) for b in g if b.get('cam')]
        cams += [(int(b['focus'][0] - 80) // 8 * 8, int(b['focus'][1] - cy) // 8 * 8)
                 for b in g if b.get('focus') for cy in (31, 50, 69)]
        if acts:
            x0, x1 = min(a[2] for a in acts), max(a[2] for a in acts)
            y0, y1 = min(a[3] for a in acts), max(a[3] for a in acts)
            cams += [((x1 + 8 - 160) // 8 * 8, (y1 + 5 - 100) // 8 * 8), ((x0 - 8) // 8 * 8, (y0 - 21) // 8 * 8)]
        return cams or [(0, 0)]
    # 1: where the shots would like to be, then the reach that holds the most of them
    pts = [p for g in groups for p in span(g)]
    grid = lambda lo, hi: range(int(lo), int(hi) + 1, 8)                                                 # noqa: E731
    want, _ = shots(groups, [(x, y) for x in grid(min(p[0] for p in pts), max(p[0] for p in pts))
                             for y in grid(min(p[1] for p in pts), max(p[1] for p in pts))], near=False)

    def reach(vals, width):
        return max(sorted(set(vals)), key=lambda o: sum(o <= v <= o + width for v in vals))
    ox, oy = reach([w[0] for w in want], PAN_X), reach([w[1] for w in want], pan_y)
    # 2: the shots within that reach
    wins, tops = shots(groups, [(x, y) for x in grid(ox, ox + PAN_X) for y in grid(oy, oy + pan_y)])
    for g, w, top in zip(groups, wins, tops):
        for b in g:
            b['win'] = w
            if b['text']:
                b['event'] = b['event'] & 0x7F | (0x80 if sides.get(b['line'], top) else 0)
    xs, ys = [b['win'][0] for b in beats], [b['win'][1] for b in beats]
    return min(xs), min(ys), max(xs) - min(xs) + 160, max(ys) - min(ys) + 100


def far_pairs(st, beats, slot, ox, oy):
    """The lines the TI's window cannot frame with both who speak, though the PS1 shows them
    together: where a face to face (campaign/FACE_TO_FACE.md) is worth proposing. A list for
    the user, who alone decides; [(line, speaker, the one out of frame)]."""
    talk = [b for b in beats if b['text']]
    out, said = {}, [st.speaker_of(dict(speaker=b['speaker'])) for b in talk]
    for n, b in enumerate(talk):
        if said[n] is None:
            continue
        here = {a[0] >> 4: (a, v) for a, v in zip(b['actors'], b['seen'])}
        for other in {said[n], *said[max(0, n - 1):n + 2]} - {None}:
            a, seen = here.get(slot.get(other), (None, False))
            if a is not None and seen and not (0 <= a[2] + ox - b['win'][0] <= 160
                                                          and 13 <= a[3] + oy - b['win'][1] <= 105) \
                    and here.get(slot.get(said[n]), (0, False))[1]:
                out.setdefault((b['line'], st.who[said[n]]['key'], st.who[other]['key']))
    return [list(k) for k in out]


def folder(sid):
    """A scene's trial (x/studio/scenes/S/ti-real), a part's beside it (003@6: ti-real-6)."""
    whole, ev = sp.part(sid)
    return sc.WORK / whole / ('ti-real' if ev is None else 'ti-real-' + sid.partition('@')[2])


def build(sid='00d', rows=3, st=None, bud=None, log=print):
    """rows: the most box rows a beat may show (None: the player's own six and its
    continuation pages); a longer line becomes several beats, its dwell shared by length.
    Three by default: a six-row box opening cold peaked at 502k cycles on 00d, three at 395k
    (the user, 2026-12-22: under 418k). The box's side per line is the pilot's (the side that
    hides fewer actor pixels), bit 7 of the beat's event (scene.c)."""
    import scene_picture as spic
    import units
    st = st or sp.Stage(sid)
    bud = bud or sp.budget(sid, st.who, st.tr, st.lines, st.speaker_of)
    out = folder(sid)
    out.mkdir(parents=True, exist_ok=True)
    fx, fy = st.frame['x'] // 8 * 8, st.frame['y']
    p = sc.scene_picture(st.sid, st.rot, trim=st.trim, outline=st.outline)

    # the poses: logical index per (sheet, shown pose, mirrored); frames reused from ffca..ffcd
    old = battle_frames()
    known = {}
    for k, r in enumerate(old):
        known.setdefault(r, k)
    new, logical, table = [], {}, []

    def picture_of(sheet, pid, flip):
        s, err = ss.ti_frame(sheet, pid)
        if s is None:                      # no frame for this body: its idle pose (st.missing)
            st.missing[(sheet, pid)] = err
            s, err = ss.ti_frame(sheet, ss.idle_pose(sheet))
        rec = units.frame_record(s)
        mir = units.frame_record(s[:, ::-1])
        if rec in known:
            k = known[rec] | (0x8000 if flip else 0)
        elif mir in known:
            k = known[mir] | (0 if flip else 0x8000)
        else:
            known[rec] = len(old) + len(new)
            new.append(rec)
            k = known[rec] | (0x8000 if flip else 0)
        return k

    def key_of(sheet, pid, flip):
        if (sheet, pid, flip) not in logical:
            logical[(sheet, pid, flip)] = len(table)
            table.append(picture_of(sheet, pid, flip))
        return logical[(sheet, pid, flip)]

    def usable(cid):
        """A 16 x 26 body the player draws (a wide monster body, FMB, or an unknown sheet:
        not in B0; listed in info['unsupported'])."""
        try:
            i = st.who[cid]['sheet']
            f, _ = ss.ti_frame(i, ss.idle_pose(i))
            return f is not None and f.shape == (units.H, units.W)
        except (KeyError, ValueError):
            return False
    def wide(cid):
        """A monster body of the game's FMB1 bank (spritestudio.ti_frame: the family's scale,
        64 x 64, feet at (32, 44)) whose every pose here fits two 16 x 26 strips: rows -21..+4
        and columns -16..+15 of the feet. The player draws each strip as an actor at the
        body's depth (its cover is tested per pixel row, so a strip is covered as the body)."""
        i = st.who[cid]['sheet']
        try:
            if not ss.fmb_of(i):
                return False
            for smp in st.tr[cid]:
                g, _ = ss.ti_frame(i, sp.pose_of(st.who[cid], smp['frame'], smp['anim']))
                if g is None:
                    continue
                r, c = np.nonzero(g >= 0)
                if r.min() < 44 - 21 or r.max() > 44 + 4 or c.min() < 32 - 16 or c.max() > 32 + 15:
                    return False
            return True
        except (KeyError, ValueError):
            return False
    cast = [cid for cid in sorted(st.tr) if usable(cid) or wide(cid)]
    halves = {cid for cid in cast if not usable(cid)}           # two strips, two slots
    unsupported = sorted(set(st.tr) - set(cast))
    gfx = {cid: GFX0 for cid in cast}        # every actor >= 11: no walk-in offset, no walk cycle
    # slots by presence: an actor takes the lowest free slot (two for a wide body) and frees it
    # once it has left for good, so actors never on stage together share one (scene.c holds
    # ACTOR_SLOTS = NUNIT + 2 = 13; 035 with its chocobos in two strips needed 14)
    seen_at = {cid: [s_['t'] for s_ in st.tr[cid]] for cid in cast}
    slot, free_at = {}, [-1.] * SLOTS
    for cid in sorted(cast, key=lambda c: (min(seen_at[c]), c)):
        need = 2 if cid in halves else 1
        first = min(seen_at[cid])
        k = next((k for k in range(SLOTS - need + 1) if all(free_at[k + j] < first for j in range(need))), None)
        if k is None:
            raise ValueError('more than %d actors on stage at once' % SLOTS)
        slot[cid] = k
        for j in range(need):
            free_at[k + j] = max(seen_at[cid]) + 1.

    # glued bodies (scenegroups.py): one picture instead of its people, in strips of their own
    # slots: free ones first (nobody there within a second), then the people's
    import scenegroups as sg
    allowed = bud.get('groups') or json.loads(SEEN.read_text())['groups']           # the pictures the user has approved, or 'all'
    glued, left_out = [], []
    owner_at = lambda k, t0, t1: any(slot[c] <= k <= slot[c] + (c in halves) and                     # noqa: E731
                                     any(t0 - 1 <= u <= t1 + 1 for u in seen_at[c]) for c in cast)
    for ep in sg.episodes(st):
        ep['cut'] = {i: sg.strips(ep['pics'][i]) for i in ep['kept']}
        need = max(map(len, ep['cut'].values()))
        # (one drawn in another episode's strips then leaves their own slot empty)
        inside = lambda c: [u for u in seen_at[c] if ep['t0'] <= u < ep['t1']                          # noqa: E731
                            and not any(c in o['cids'] and o['t0'] <= u < o['t1'] for o in glued)]
        busy = {slot[c] + h for c in cast if c not in ep['cids'] and inside(c) for h in range(1 + (c in halves))}
        busy |= {k for o in glued if o['t0'] < ep['t1'] and ep['t0'] < o['t1'] for k in o['slots']}
        free = [k for k in range(SLOTS) if k not in busy]
        free.sort(key=lambda k: (owner_at(k, ep['t0'], ep['t1']), k))
        ep['new'] = [i for i in ep['kept'] if allowed != 'all' and i not in allowed]
        if len(free) < need or ep['new'] or any(c not in cast for c in ep['cids']):
            left_out.append(dict(cids=ep['cids'], t0=ep['t0'], t1=ep['t1'], need=need, free=len(free), pictures=len(ep['kept']),
                                 waiting=ep['new']))
            continue
        ep['slots'] = sorted(free[:need])
        glued.append(ep)
    group_frame, group_pose = {}, {}               # and the stage record's words for each (["together", n, bodies...])

    def group_key(rec, bodies, n):
        if rec not in group_frame:
            if rec not in known:
                known[rec] = len(old) + len(new)
                new.append(rec)
            group_frame[rec] = len(table)
            group_pose[len(table)] = ['together', n, *(bodies or [])]
            table.append(known[rec])
        return group_frame[rec]

    strips = {}

    def strip_of(sheet, pid, flip, half):
        """A wide body's left (0) or right (1) 16 x 26 strip, mirrored before it is cut (the
        strips carry no mirror bit): a logical frame like any pose."""
        k = (sheet, pid, flip, half)
        if k not in strips:
            g, _ = ss.ti_frame(sheet, pid)
            if g is None:
                g, _ = ss.ti_frame(sheet, ss.idle_pose(sheet))
            g = g[:, ::-1] if flip else g
            cut = np.ascontiguousarray(g[44 - 21:44 + 5, 16 + 16 * half:32 + 16 * half])
            rec = units.frame_record(cut)
            if rec not in known:
                known[rec] = len(old) + len(new)
                new.append(rec)
            strips[k] = len(table)
            table.append(known[rec])
        return strips[k]

    # the stage before the PS1 picture lights up is the one it lights up on: every actor the
    # event places in the dark is there from the TI's first image (16 of the 17 chapter I
    # scenes had their actors pop in one by one, the PS1 still black: the user, 035)
    lit = sp.lit_time(st)

    def glued_at(t):
        return [ep for ep in glued if ep['t0'] <= t + 1e-6 < ep['t1']]

    owner = {}                                     # t -> {slot: who stands in it}: a slot that changes
                                                   # hands is placed at once, never glided
    hide = sp.CUT.get(st.sid, {}).get('hide', ())           # hidden whole by what stands in front (beats.inc)

    def state(t, only=None, at=None):
        """The actors at t, back to front (the player draws them in the beat's order: Stage.near).
        only: one episode's strips, in the picture it shows at `at`."""
        acts, who_ = [], {}
        t = max(t, lit)
        now = glued_at(t) if only is None else [only]
        for ep in now:
            i = sg.shown(ep, t if at is None else at)
            here = {c: st.actor(c, t) for c in ep['cids']}
            lead = here[ep['lead']]
            if lead is None:
                continue
            sx, sy, _ = st.place(*lead[:3])
            dep = max(st.place(*a[:3])[2] for a in here.values() if a)
            near = max(st.near(a) for a in here.values() if a)
            for n, (k, (dx, dy, rec)) in enumerate(zip(ep['slots'], ep['cut'][i])):
                who_[k] = (ep['cids'], dx, dy)
                acts.append((near, (k << 4 | GFX0, min(63, max(0, dep)) << 2 | all(st.who[c]['sheet'] in hide for c in ep['cids']), int(round(sx)) - fx + dx,
                                    int(round(sy)) - fy + dy, group_key(rec, ep.get('bodies', {}).get(i), n))))
        if only is not None:
            return tuple(a for _, a in acts)
        gone = {c for ep in now for c in ep['cids']}
        for cid in cast:
            if cid in gone:
                continue
            a = st.actor(cid, t)
            if a is None:
                continue
            x, y, z, facing, frame, smp = a
            pid = sp.pose_of(st.who[cid], frame, smp['anim'])
            shown = bud['sub'].get((st.who[cid]['sheet'], pid), pid)
            if shown is None:              # a part of a held composite (scenebatch.hold)
                continue
            sx, sy, dep = st.place(x, y, z)
            flip, near = st.mirrored(smp), st.near(a)
            if cid in halves:
                for h in (0, 1):
                    who_[slot[cid] + h] = cid
                    acts.append((near, ((slot[cid] + h) << 4 | gfx[cid], min(63, max(0, dep)) << 2 | (st.who[cid]['sheet'] in hide),
                                        int(round(sx)) - fx - 8 + 16 * h, int(round(sy)) - fy,
                                        strip_of(st.who[cid]['sheet'], shown, flip, h))))
                continue
            who_[slot[cid]] = cid
            acts.append((near, (slot[cid] << 4 | gfx[cid], (min(63, max(0, dep)) << 2) | (2 if flip else 0) | (st.who[cid]['sheet'] in hide),
                                int(round(sx)) - fx, int(round(sy)) - fy,
                                key_of(st.who[cid]['sheet'], shown, flip))))
        owner[t] = who_
        return tuple(a for _, a in sorted(acts, key=lambda a: (a[0], a[1][0] >> 4)))

    def owners(t):
        t = max(t, lit)
        if t not in owner:
            state(t)
        return owner[t]

    def line_state(t0, t1, mid):
        """A line shows one stage (a dialogue beat cannot change it): the actors present at
        its middle, where they stand then, each in the pose and facing it holds the longest
        while the line is open (presence by majority traded 7 missing for 16 extra in 007)."""
        inside = [u for u in times if t0 <= u < t1] or [t0]
        cuts = inside[1:] + [t1]
        seen, mine = {}, owners(mid)
        whole = {}                                 # glued bodies: the picture the line holds the longest
        for ep in glued_at(max(mid, lit)):
            held = {}
            for u, v in zip(inside, cuts):
                if ep in glued_at(u):
                    held.setdefault(sg.shown(ep, u), []).append((v - u, u))
            if held:
                u = max(held.values(), key=lambda h: sum(d for d, _ in h))[0][1]
                strips = list(state(mid, ep, u))
                whole.update({k: strips for k in ep['slots']})
        for u, v in zip(inside, cuts):
            theirs = owners(u)
            here = {a[0] >> 4: a for a in states.get(u) or state(u) if theirs.get(a[0] >> 4) == mine.get(a[0] >> 4)}
            for slot_ in set(seen) | set(here):
                w = seen.setdefault(slot_, {})
                key = (here[slot_][1] & 2, here[slot_][4]) if slot_ in here else None
                w[key] = w.get(key, 0) + (v - u)
        out = []
        for a in state(mid):
            if a[0] >> 4 in whole:                 # its strips together, where the first one was
                out += whole[a[0] >> 4]            # (each body at its own depth: 02A, a sword on the floor
                whole[a[0] >> 4].clear()           # came before Wiegraf during the lines alone)
                continue
            w = {k: v for k, v in seen.get(a[0] >> 4, {}).items() if k is not None}
            key = max(w, key=w.get) if w else (a[1] & 2, a[4])
            out.append((a[0], a[1] & ~2 | key[0], a[2], a[3], key[1]))
        return tuple(out)                      # back to front, as state()

    def ends(ta, tb):
        """The stage at both ends, the slots held by the same person or picture only."""
        a, b = owners(ta), owners(tb)
        return tuple(tuple(x for x in state(t) if a.get(x[0] >> 4) == b.get(x[0] >> 4)) for t in (ta, tb))

    def standing(cid, t):
        """The slot a person is seen in at t: their own, or the first strip of their group."""
        return next((ep['slots'][0] for ep in glued_at(max(t, lit)) if cid in ep['cids']), slot.get(cid))

    beats, trace = [], []
    # a sample taken between two for a gesture's frame alone counts where glued bodies change
    turns = {t for ep in glued for t in (ep['t0'], ep['t1'])}
    turns |= {b[0] for ep in glued for a, b in zip(ep['shots'], ep['shots'][1:]) if a[1] != b[1]}
    times = sorted({s['t'] for v in st.tr.values() for s in v if not s['between'] or s['t'] in turns}
                   | {ln['t'] for ln in st.lines} | turns)
    states = {t: state(t) for t in times}
    opened = {t: st.line_at(t) is not None for t in times}
    mortal = sp.CUT.get(st.part, sp.CUT.get(st.sid, {})).get('flash', ())
    shot_at = {t: who for t, *who in sp.CUT.get(st.part, {}).get('bolt', ())}       # (seconds, who shoots, at whom: cast ids)
    cut = sp.CUT.get(st.sid, {})
    during = [(16, t, u) for t, u in cut.get('quake', ())] + [(32, t, u) for t, u in cut.get('dark', ())]     # (beat flags: tools/blast_assets.py)
    bursts = cut.get('blast', {})                          # {seconds: an explosion}
    flashes = tuple(bursts) + tuple(cut.get('gone', {}).values()) + tuple(x for _, *tu in during for x in tu if x < st.end) + tuple(mortal) + tuple(shot_at) + tuple(t + BOLT / TI_HZ for t in shot_at)      # (beats of their own)
    times = sorted(set(times) | {tc for tc, _, _ in st.ps1_cam if times[0] < tc < st.end} | set(flashes))
    for t in times:
        if t not in states:
            states[t], opened[t] = state(t), st.line_at(t) is not None

    def camkey(t):
        c = st.cam_at(t)
        return c and (int(c[0]) // 8, int(c[1]) // 8)
    k = 0

    def flight(t, t0, h):
        """The shot in the air over the beat at t0: [who, at whom (slots), from, to (shares of its way)]."""
        for at, who in shot_at.items():
            a, b = ((x - at) * TI_HZ / BOLT for x in (t0, t0 + h / TI_HZ))
            if -.05 < a < .95:
                return [*(standing(c, t) for c in who), max(a, 0), min(b, 1)]
        return None

    # the TI frames are counted from the PS1's clock (cum: frames emitted), so the time between
    # a line's close and the next sample is not lost
    last, glued_last = owners(times[0]), {id(e) for e in glued_at(times[0])}
    lead = cum = int(round(times[0] * TI_HZ))   # the PS1's opening before the first sample (fade in)
    while lead > 0:
        beats.append(dict(event=EVENT, actors=states[times[0]], hold=min(250, lead), speaker='', text='',
                          t=0, line=None, tc=0))
        lead -= 250
    while k < len(times):
        t = times[k]
        ln = st.line_at(t)
        if ln is not None:
            n = st.lines.index(ln)
            t1 = st.line_close(n)
            mid = (t + t1) / 2
            acts = line_state(t, t1, mid)
            speaker = ascii_text(ln.get('speaker') or '')
            parts = pages(ascii_text(ln['text']), rows)
            ev = EVENT                         # its box's side: frame_windows
            total = sum(len(x) for x in parts)
            span = int(round(t1 * TI_HZ)) - cum
            # each page is a beat of its own: its stage is the line's while that page is read
            # (the line's time shared by length), its trace time the page's start
            done = at = 0
            for x in parts:
                ta, tb = t + (t1 - t) * done / total, t + (t1 - t) * (done + len(x)) / total
                done += len(x)
                beats.append(dict(event=ev, actors=line_state(ta, tb, (ta + tb) / 2) if len(parts) > 1 else acts,
                                  hold=0, speaker=speaker, text=x, t=ta, line=ln['message'],
                                  dwell=int(round(span * len(x) / total)), tc=(ta + tb) / 2, page=(at, at + len(x)),
                                  ends=ends(ta, tb), who=standing(st.speaker_of(ln), (ta + tb) / 2)))
                at += len(x) + 1
            cum += span
            last, glued_last = owners((t + t1) / 2), {id(e) for e in glued_at((t + t1) / 2)}
            k += 1
            while k < len(times) and times[k] < t1 - 1e-6:
                k += 1
            continue
        acts = states[t]
        # a hold ends where the stage changes, a line opens or the PS1 camera moves by a
        # window step (8 px): the TI window pans with the PS1's, not in one jump at its end
        nxt = next((u for u in times[k + 1:] if states[u] != acts or opened[u] or u in flashes or camkey(u) != camkey(t)), st.end)
        frames = max(1, int(round(nxt * TI_HZ)) - cum)
        t0 = cum / TI_HZ
        cum += frames
        first, starts = owners(t), t0
        # a slot that changed hands: one frame's beat puts it there (a longer hold would glide it)
        jump = beats and frames > 1 and any(last.get(k, w) != w for k, w in first.items())
        # glued bodies come or go in slots of their own: the player lets one new actor in per
        # frame, so they enter behind those they replace, still there, then all change at once
        fresh = [a for a in acts if a[0] >> 4 not in last]
        if beats and fresh and {id(e) for e in glued_at(t)} != glued_last \
                and len(fresh) + len(beats[-1]['actors']) <= SLOTS:
            early = max(0, len(fresh) + 1 - frames)        # too short a stage: the hold before gives its last frames
            if beats[-1]['text'] or beats[-1]['hold'] <= early:
                early = 0
            beats[-1]['hold'] -= early
            t0 -= early / TI_HZ
            cum += max(0, len(fresh) + 1 - frames - early)      # none to give: the next hold is that much shorter
            frames = max(frames + early, len(fresh) + 1)
            beats.append(dict(event=EVENT, actors=tuple(fresh) + beats[-1]['actors'], hold=len(fresh), speaker='',
                              text='', t=t, line=None, tc=t0 + len(fresh) / TI_HZ, ends=((), ())))
            t0 += len(fresh) / TI_HZ
            frames -= len(fresh)
        while frames > 0:
            h = 1 if jump else min(250, frames)    # scene.c: st.open_clock stops at 250
            jump = False
            # gfx 12 glides over the hold: the beat aims at where its actors stand at its end
            # (those leaving keep their place, those arriving wait for the next beat)
            t_end = min(st.end, t0 + h / TI_HZ)
            end, then = state(t_end), owners(t_end)
            there = {a[0] >> 4: a for a in end if then.get(a[0] >> 4) == first.get(a[0] >> 4)}
            # as near as the nearer end: the floor he leaves was drawn over whoever goes to the back (02A, Ramza)
            aim = tuple((a[0], max(there[a[0] >> 4][1] & ~3, a[1] & ~3) | a[1] & 3) + there[a[0] >> 4][2:4] + a[4:]
                        if a[0] >> 4 in there else a for a in acts)   # the pose and its flip: the start's
            beats.append(dict(event=EVENT | (FLASH if t in mortal and t0 == starts else 0), actors=aim, hold=h, speaker='', text='', t=t, line=None,
                              tc=t0 + h / TI_HZ, bolt=flight(t, t0, h), ends=ends(max(t, lit), t_end)))
            t0 += h / TI_HZ
            frames -= h
        last, glued_last = first, {id(e) for e in glued_at(t)}
        k += 1
        while k < len(times) and times[k] < nxt - 1e-6:
            k += 1
    # who waits behind the scenery is not on stage: no outline of him, and no window made to hold him
    drawn = scene_stage.waiting([[(g, f, x + fx, y + fy, q) for g, f, x, y, q in b['actors']] for b in beats], p['planes'],
                                lambda q: ((old + new)[table[q] & 0x7FFF], bool(table[q] & 0x8000)))
    for cid in cast:
        off = [b['t'] for b, acts in zip(beats, drawn) if slot[cid] in {a[0] >> 4 for a in b['actors']} - {a[0] >> 4 for a in acts}]
        if off:
            log('%s: %s hidden by the scenery, not drawn, %.1f-%.1f s (%d beats)' % (sid, st.who[cid]['key'], off[0], off[-1], len(off)))
    for b, acts in zip(beats, drawn):
        b['actors'] = tuple((g, f, x - fx, y - fy, q) for g, f, x, y, q in acts)
        here = {a[0] >> 4 for a in acts}
        b['ends'] = tuple(tuple(a for a in e if a[0] >> 4 in here) for e in b['ends']) if b.get('ends') else b.get('ends')
    # the window per beat (its pan byte: 8 px steps across, 3 low bits of 8 rows down) and
    # the picture that holds them all, the actors in its coordinates
    # the PS1 camera at each beat (its end for a hold, a page's middle), in the frame's
    # coordinates, and which actors the PS1 shows then: the windows follow it (its pans
    # too), and an actor off the PS1's screen is not missed when it is off the TI's
    card = None                                    # when the last narration card closed
    for b in beats:
        if b['text'] and not b['speaker']:
            card = b['tc']
        # a card read, the camera goes at once where the PS1's comes to rest (the user,
        # 2026-12-23: « une fois que tu as validé le dialogue, ça scrolle vers le bas »)
        rest = settles(st, card) if card is not None and b['tc'] > card else None
        b['tc'] = max(b['tc'], rest or 0)
        c = st.cam_at(b['tc'])
        b['cam'] = (c[0] - fx, c[1] - fy - st.rise(b['tc'])) if c else None
        # under a narration card only actors in a TI-sized view around the PS1's centre count:
        # nobody on stage speaks it (035's « Meanwhile at Igros » left the PS1's sky for the
        # guards at its screen's foot)
        b['seen'] = tuple(st.ps1_sees(b['tc'], a[2] + fx, a[3] + fy,
                                      (80, 50) if b['text'] and not b['speaker'] else None)
                          for a in b['actors'])
        b['focus'] = action(b)
    # who comes in after the start, until they first stand still: their entrance is the action
    here, coming = {a[0] >> 4 for a in beats[0]['actors']}, set()
    for b in beats:
        now = {a[0] >> 4 for a in b['actors']}
        coming = {k for k in coming if k in b['movers']} | now - here
        b['enters'], here = set(coming), now
    # a still hold keeps the action of the nearest beat that has movers within 3 s (01c: the
    # trio stands at the top, then comes down: the window waits on them, not on the still pair)
    moving = [b for b in beats if b.get('movers')]
    for b in beats:
        if b['focus'] is None and not b['text'] and moving:
            near = min(moving, key=lambda u: abs(u['tc'] - b['tc']))
            if abs(near['tc'] - b['tc']) <= 3:
                here = {a[0] >> 4: a for a in b['actors']}
                ks = [k for k in near['movers'] if k in here]
                if ks:
                    b['movers'] = set(ks)
                    b['focus'] = (sum(here[k][2] for k in ks) / len(ks), sum(here[k][3] - 13 for k in ks) / len(ks))
    # the windows' rows above the scenery's top are sky: white, drawn by the player, not
    # stored (scene.c PIC_SKY, 8 rows a step); the picture starts below it, the actors in its
    # coordinates
    blank = np.flatnonzero(p['planes'].reshape(p['planes'].shape[0], p['planes'].shape[1], -1).any(axis=(0, 2)))
    top = (int(blank[0]) if len(blank) else 0) - fy
    if isinstance(p['around'], np.ndarray):    # a sky of greys goes on over the canvas: all of it stored
        top = -9999
    down = PAN_Y
    while True:
        ox, oy, pw, ph = frame_windows(beats, down, sp.CUT.get(st.sid, {}).get('boxes', {}))
        sky = max(0, min(SKY_MAX, (top - oy) // 8 * 8, ph - 100))
        if pw // 8 * 6 * (ph - sky) <= PICTURE_MAX or ph <= 100:
            break
        down = ph - 108                        # too big a block: a window's step less to go down
    up = sp.CUT.get(st.sid, {}).get('above', 0)     # rows more of sky over one fixed shot, its boxes up there
    if up:
        assert len({b['win'] for b in beats}) == 1, 'above: the camera moves'
        oy -= up
        for b in beats:
            b.update(win=(b['win'][0], b['win'][1] - up), event=b['event'] | 0x80 if b['text'] else b['event'])
    for b in beats:                            # an entrance out of frame: to look at
        x, y = b['win']
        for a in b['actors']:
            if a[0] >> 4 in b['enters'] and not (x <= a[2] - 4 and a[2] + 4 <= x + 160 and y <= a[3] - 18 and a[3] <= y + 100):
                log('%s: slot %d comes in out of frame at %.1f s' % (sid, a[0] >> 4, b['t']))
    # the opening's descent (scenepilot.OPENING): the first stage held at the top of the
    # picture, then the window down to it over the second beat's hold
    dive = sp.OPENING.get(st.part)
    if dive:
        ox += dive.get('dx', 0)
        for b in beats:
            b['win'] = (b['win'][0] + dive.get('dx', 0), b['win'][1])
        x, y = beats[0]['win']
        assert not sky and y == oy, 'the opening comes down on the highest window'
        oy -= dive['rows']
        ph += dive['rows']
        sky = max(0, min(SKY_MAX, (top - oy) // 8 * 8, ph - 100))
        first = dict(beats[0], hold=dive['still'], win=(x, oy), t=0, tc=0)
        while not beats[0]['text']:            # the descent stands for the wait before the first line
            del beats[0]
        beats[:0] = [first, dict(first, hold=dive['rows'] * dive['ticks'], win=(x, y), event=EVENT | 0x80)]
    # the PS1's camera leaves after the last line (Stage.leaves): the window goes with it, its
    # rows spread over each hold (a beat's bit 7), then the scene fades
    out_ = None if sp.CUT.get(st.sid, {}).get('stay') else st.leaves()
    if out_:
        go, gone, rows = out_
        # a row a tick at most, and half as long again as the PS1's at most: no long empty sky
        most = int((gone - go) * TI_HZ * 1.5) // 8 * 8
        rows = max(-most, min(most, rows))
        if dive and rows < 0:
            rows = -dive['rows']               # 001: back up the picture the descent stored (037 goes down, as its PS1's)
        elif sp.CUT.get(st.sid, {}).get('climb'):      # until the map is out of sight (the user, 2026-12-28), further than the PS1's
            rows = -((beats[-1]['win'][1] + 100 - top + 7) // 8 * 8)
        while rows < 0 and (oy - (beats[-1]['win'][1] + rows) + ph > ROWS_MAX + SKY_MAX
                            or beats[-1]['win'][1] + rows < oy and top - beats[-1]['win'][1] - rows > SKY_MAX):
            rows += 8
        last = max(k for k, b in enumerate(beats) if b['text'])
        tail = [b for b in beats[last + 1:] if b['tc'] > go + 1e-6]
        del beats[len(beats) - len(tail):]
        at, (x, y0) = go, beats[-1]['win']
        tail = [b for b in tail if b['tc'] - b['hold'] / TI_HZ < gone] or [dict(beats[-1], text='', speaker='', line=None, tc=gone, event=EVENT)]
        ticks = max(int((gone - go) * TI_HZ), abs(rows), sum(b['hold'] for b in tail))
        short = ticks - sum(b['hold'] for b in tail)
        tail[-1] = dict(tail[-1], hold=tail[-1]['hold'] + short)
        while tail[-1]['hold'] > 240:
            h = tail[-1]['hold']
            tail[-1:] = [dict(tail[-1], hold=240), dict(tail[-1], hold=h - 240)]
        run = 0
        for b in tail:
            run += b['hold']
            b['win'] = (x, y0 + int(rows * run / ticks) // 8 * 8)
            b['event'] = EVENT | 0x80
        if any(abs(t - go) < .1 for t in mortal):      # the climb opens on a flash: the last blast goes out in it (059)
            tail[0]['event'] |= FLASH
        beats += tail
        lo, hi = min(b['win'][1] for b in beats), max(b['win'][1] for b in beats)
        oy, ph = lo, hi - lo + 100
        sky = max(0, min(SKY_MAX, (top - oy) // 8 * 8, ph - 100))
        log('%s: the camera leaves by %d rows in %.1f s (PS1 %.1f s)' % (sid, rows, ticks / TI_HZ, gone - go))
    # a camera that moves just before a line has arrived when its box opens
    for a, b, c in zip(beats, beats[1:], beats[2:]):
        far = max(abs(b['win'][0] - a['win'][0]), abs(b['win'][1] - a['win'][1]))
        if far and not b['text'] and c['text']:
            b['hold'] = min(250, max(b['hold'], far // 2 + 4))     # scene.c: 8 px every 4 ticks
    if ph - sky > ROWS_MAX:
        raise ValueError('%s: a picture of %d rows (scene.c: %d at most)' % (sid, ph - sky, ROWS_MAX))
    for b in beats:                         # the explosions' flags, by the PS1's clock where the beat starts
        t = b['t']
        b['more'] = sum({f for f, t0, t1 in during if t0 - .02 <= t < t1 - .02})
    for t in bursts:
        min((b for b in beats if b['hold']), key=lambda b: abs(b['tc'] - b['hold'] / TI_HZ - t))['more'] |= 8
    for b in beats:
        # a beat's 8-row step from the sky's top: its low 3 bits in the pan byte, its high 4
        # in the actor count's high nibble (scene.c beat_vpan)
        b['vstep'] = (b['win'][1] - oy) >> 3
        b['pan'] = (b['win'][0] - ox) | b['vstep'] & 7
        b['actors'] = tuple((g, f, x - ox, y - oy - sky, q) for g, f, x, y, q in b['actors'])
    # a shot in flight: from the shooter's chest to the target's (bolt.inc), each beat of its way its own stretch
    bolts = []
    for b in beats:
        if b.get('bolt'):
            *who, start, end = b['bolt']
            (ax, ay), (bx, by) = [[(a[2], a[3]) for a in b['actors'] if a[0] >> 4 == k][0] for k in who]
            on = lambda f: (round(ax + (bx - ax) * f), round(ay - 14 + (by - 2 - ay) * f))            # noqa: E731
            bolts.append([*on(start), *(q - p for p, q in zip(on(start), on(end)))])
    splits = far_pairs(st, beats, slot, ox, oy + sky)
    planes = spic.window(p['planes'], fx + ox, fy + oy + sky, pw, ph - sky, p['around']).tobytes()
    stride = pw // 8 | (ph - sky - 100) // 8 << 8 | (sky // 8 & 7) << 13 | (sky // 8 >> 3) << 6
    stage = dict(scene=sid, view=st.rot, trim=st.trim, outline=st.outline,
                 window=dict(x=fx + ox, y=fy + oy + sky, w=pw, h=ph - sky, sky=sky),
                 poses=[p for _, p in sorted([(k, [int(p[0]), ss.idle_pose(p[0]) if p[:2] in st.missing else p[1], bool(p[2])])
                                             for p, k in logical.items()] +
                                             [(k, ['half', p[3], int(p[0]), p[1], bool(p[2])]) for p, k in strips.items()] + list(group_pose.items()))],
                 beats=[[b['hold'], b['event'] >> 7 | (b['event'] & FLASH) >> 5 | bool(b.get('bolt')) << 2 | b['more'], b['pan'] & ~7, b['vstep'], [list(map(int, a)) for a in b['actors']],
                         [b['line'], *b['page']] if b['text'] else None] for b in beats])
    rain = sp.CUT.get(st.sid, {}).get('rain')               # the first beat under the rain
    snow = sp.CUT.get(st.sid, {}).get('snow', 0)            # ...or the snow (1 calm, 2 blown aside)
    stage.update({} if rain is None else {'rain': rain})
    stage.update({'snow': snow} if snow else {})
    stage.update({'bolts': bolts} if bolts else {})
    stage.update({'blasts': [bursts[t] for t in sorted(bursts)]} if bursts else {})
    (out / 'stage.json').write_text(json.dumps(stage))
    # the beats' bank (opening_assets.dialogue's layout), one STORY step: its walkers on the battle's walk, as the package's
    walk = scene_stage.walking(stage)
    assert len(table) == len(stage['poses'])
    table += [picture_of(*p) for p in walk['poses'][len(table):]]
    blob = []
    for b, (hold, _, _, _, actors, _) in zip(beats, scene_stage.shooting(walk)):
        b['hold'] = hold
        blob.append(scene_stage.beat(b['event'], hold, b['pan'] & ~7, b['vstep'], actors, b['speaker'], b['text']))
    parts = dict(still=still_picture.step(st.sid), blast=blast_assets.step(stage), rain=rain, snow=snow, planes=planes, stride=stride, cols=pw // 8, rows=ph - sky, pan=beats[0]['pan'],
                 block=scenes.beat_block(blob), table=table, old=len(old), new=new)
    (out / 'parts.pickle').write_bytes(pickle.dumps(parts))
    pool = scene_pack.PoseBank({sid: new})
    scene, keys, picture = packed(parts, pool)
    bank = pool.pack() if new else b''
    speakers = sorted({b['speaker'] for b in beats if b['speaker']})
    ffcp, added, missing = portraits([(s, portrait_source(st, s)) for s in speakers])
    files = {SET: scene, BANK: bank, 'ffcp': ffcp}
    for name, raw in files.items():
        (out / (name + '.bin')).write_bytes(raw)
    info = dict(scene=sid, view=st.rot, window=dict(x=fx + ox, y=fy + oy + sky, w=pw, h=ph - sky, sky=sky), beats=len(beats),
                dialogue=sum(1 for b in beats if not b['hold']), silent=sum(1 for b in beats if b['hold']),
                logical=len(table), new_frames=len(new), reused_frames=len(table) - len(new),
                bytes={SET: len(scene), BANK: len(bank), 'picture': len(picture),
                       'script': len(scene) - len(picture), 'beats': len(parts['block']), 'ffcp_added': len(ffcp) - (FFT / 'campaign/data/ffcp.bin').stat().st_size},
                table=keys, pack_added=len(scene) + len(bank),
                portraits_added=added, portraits_missing=missing,
                no_frame={'%s:%s' % k: v for k, v in st.missing.items()},
                slots={str(c): dict(slot=slot[c], gfx=gfx[c], key=st.who[c]['key']) for c in cast},
                unsupported={str(c): dict(key=st.who[c]['key'], sheet=st.who[c]['sheet']) for c in unsupported},
                wide={str(c): dict(key=st.who[c]['key'], sheet=st.who[c]['sheet'], slots=[slot[c], slot[c] + 1])
                      for c in sorted(halves)},
                splits=splits,
                trace=[dict(t=b['t'], line=b['line'], hold=b['hold'], speaker=b['speaker'], dwell=b.get('dwell'),
                            win=[b['win'][0] - ox, b['win'][1] - oy], top=bool(b['event'] & 0x80),
                            actors=[dict(slot=a[0] >> 4, gfx=a[0] & 15, depth=a[1] >> 2, flip=bool(a[1] & 2),
                                         x=a[2], y=a[3], pose=a[4]) for a in b['actors']]) for b in beats],
                poses={'%d:%s:%d' % k: v for k, v in logical.items()},
                groups=[dict(cids=list(ep['cids']), keys=[st.who[c]['key'] for c in ep['cids']], t0=ep['t0'], t1=ep['t1'],
                             slots=ep['slots'], pictures=ep['kept'], of=len(ep['pics']), event=ep['gesture']) for ep in glued],
                groups_left_out=left_out,
                cuts=sp.cut_list(st.sid, st.cuts))
    (out / 'build.json').write_text(json.dumps(info, indent=1) + '\n')
    log('ffs3 %d o (image %d, déroulé %d pour %d), ffsq %d o (%d images neuves, %d reprises) ; ffcp +%d o, portraits ajoutés %s, manquants %s'
        % (len(scene), len(picture), info['bytes']['script'], info['bytes']['beats'], len(bank), len(new), info['reused_frames'],
           info['bytes']['ffcp_added'], added, missing))
    log('%d beats : %d répliques, %d silencieux' % (len(beats), info['dialogue'], info['silent']))
    return info


BETWEEN = 8                             # ticks (32 Hz): a picture shown less is between two poses
STEPS = range(9, 19)                    # the battle's walk, from the front (9-13) and from behind (14-18)


def step(pose):
    """A picture of the walk: the battle has it already, and without it a walker slides (the
    user, 2026-12-28, on the Academy's knight): never taken out."""
    return str(pose[1]).isdigit() and int(pose[1]) in STEPS


def thin(r):
    """A stage record without its in-between pictures (the user, 2026-12-26: a movement keeps its
    first and last frames): a pose an actor only ever passes through, BETWEEN ticks at most, gives
    its time to the pose that follows; beats left alike become one. The poses dropped."""
    beats, poses = r['beats'], r['poses']
    runs = {}                                       # slot -> [[pose, first beat, end, ticks]]
    for i, b in enumerate(beats):
        for a in b[4]:
            seq = runs.setdefault(a[0] >> 4, [])
            if seq and seq[-1][0] == a[4] and seq[-1][2] == i:
                seq[-1][2:] = [i + 1, seq[-1][3] + b[0] + (999 if b[5] else 0)]
            else:
                seq.append([a[4], i, i + 1, b[0] + (999 if b[5] else 0)])
    held = {}
    for seq in runs.values():
        for k, (pose, first, end, ticks) in enumerate(seq):
            passing = 0 < k < len(seq) - 1 and ticks <= BETWEEN and seq[k + 1][1] == end
            held[pose] = held.get(pose, False) or not passing
    gone = [p for p in held if not held[p] and not step(poses[p]) and poses[p][0] != 'together']       # (approved one by one)
    whole = lambda q: [q[0], *q[2:]] if q[0] == 'half' else q                          # noqa: E731    a wide body's two strips go together
    gone = [p for p in gone if all(o in gone for o in held if whole(poses[o]) == whole(poses[p]))]
    for slot, seq in runs.items():
        for k in range(len(seq) - 2, -1, -1):
            if seq[k][0] in gone:
                for b in beats[seq[k][1]:seq[k][2]]:
                    for a in b[4]:
                        if a[0] >> 4 == slot:
                            a[4] = seq[k + 1][0]
                seq[k][0] = seq[k + 1][0]
    out = []
    for b in beats:
        if out and not b[5] and not out[-1][5] and b[1:5] == out[-1][1:5] and not b[1] & 12 and b[0] + out[-1][0] <= 250:
            out[-1][0] += b[0]
        else:
            out.append(b)
    kept = sorted({a[4] for b in out for a in b[4]})
    for b in out:
        for a in b[4]:
            a[4] = kept.index(a[4])
    r['beats'], r['poses'] = out, [poses[k] for k in kept]
    return [poses[k] for k in range(len(poses)) if k not in kept]


def turning(sid):
    """A shot's short turn to the next one (the user, 2026-12-28: « la rotation rapide »), both built:
    the map halfway for a quarter turn, at 67 and 112 degrees for a half one, around the tile that stays
    nearest the middle of the screen, everyone where the PS1 has them then. (the record's `turn`, its
    pictures' actors as [slot and group, face, x, y, [sheet, pose, mirrored]]), or None for the last shot."""
    group, _, n = sid.partition('.')
    n, shots_ = int(n or 0), sp.views(group) if '.' in sid else []
    if n + 1 >= len(shots_):
        return None
    ids = [sid, '%s.%d' % (group, n + 1)]
    info = [json.loads((folder(s) / 'build.json').read_text()) for s in ids]
    st = [sp.Stage(group, rot=v) for v, _, _ in shots_[n:n + 2]]           # the whole part: its own clock
    sub = [{**sp.budget(group, t.who, t.tr, t.lines, t.speaker_of)['sub'], **sp.CUT.get(sid, {}).get('sub', {})} for t in st]
    corner = [(b['window']['x'] + w[0], b['window']['y'] + w[1] - b['window']['sky'])
              for b, w in zip(info, (info[0]['trace'][-1]['win'], info[1]['trace'][0]['win']))]
    (a, _, t0), (b, t1, _) = shots_[n:n + 2]
    quarters = (b - a) % 4
    if quarters == 2:                               # which way: the PS1 camera's own
        clk = sp.clock(group)
        yaw = [s['yaw'] for s in sc.cast(sp.part(sid)[0])['cast'] if s.get('yaw') is not None
               and t0 - .5 <= (clk(s['f'] / sp.T60) or -9) <= t1 + .5]
        way = -1 if sum((v - u + 2048) % 4096 - 2048 for u, v in zip(yaw, yaw[1:])) > 0 else 1
    else:
        way = 1 if quarters == 1 else -1

    def at(k, tile):
        x, y, _ = st[k].place((tile[0] + .5) * 28, 0, (tile[1] + .5) * 28)
        return x - corner[k][0], y - corner[k][1]
    pivot = min(((x, z) for x in range(st[0].nx) for z in range(st[0].nz)),
                key=lambda t: (max(abs(x - 80) + 1.4 * abs(y - 50) for x, y in (at(0, t), at(1, t))), t))
    p, q = at(0, pivot), at(1, pivot)
    pictures, beats = [], []
    for step in (6, 10) if quarters == 2 else (4,):    # one picture a quarter turn (the user, 2026-12-28)
        f = step / (8 * (2 if quarters == 2 else 1))
        xy = [round(u + (v - u) * f) for u, v in zip(p, q)]
        k, t, here = f >= .5, t0 + (t1 - t0) * f, []
        angle = 4 + 8 * a + way * step & 31
        s_, c_ = SIN32[angle], SIN32[angle + 8 & 31]
        for cid in st[k].tr:
            act, who = st[k].actor(cid, t), st[k].who[cid]
            if act is None or cid not in info[k]['slots'] and str(cid) not in info[k]['slots']:
                continue
            x, y, z, _, frame, smp = act
            pid = sp.pose_of(who, frame, smp['anim'])
            pid = sub[k].get((who['sheet'], pid), pid)
            if pid is None or st[k].sprite(cid, pid, False).shape != (26, 16):
                continue
            x, z = 2 * (x / 28 - .5 - pivot[0]), 2 * (z / 28 - .5 - pivot[1])
            near = (x * s_ + z * c_) / 512
            slot = info[k]['slots'].get(str(cid)) or info[k]['slots'][cid]
            here.append((near, [slot['slot'] << 4 | slot['gfx'], 63 << 2, round(xy[0] - (x * c_ - z * s_) / 256),
                                round(xy[1] + near + y / 2), [who['sheet'], pid, bool(st[k].mirrored(smp))]]))
        pictures.append([way * step, xy])
        beats.append([TURN_HOLD, 0, 0, 0, [v for _, v in sorted(here, key=lambda h: h[0])], None])
    return dict(view=a, pivot=list(pivot), pictures=pictures), beats


SIN32 = [round(6 * math.sqrt(2) * math.sin(math.radians(11.25 * a)) * 256) for a in range(32)]   # turn_map.inc's
TURN_HOLD = 1                           # tick: drawing the next picture, or unpacking the next view, holds it 0.2 to 0.4 s


def record(sid, log=print):
    """The built scene as the package's stage record (tools/scene_stage.py): approved by the
    user first, it is what the game plays."""
    r = json.loads((folder(sid) / 'stage.json').read_text())
    dropped = thin(r)
    path = scene_stage.STAGES / (sid + '.json')
    cast = sc.WORK / sp.part(sid)[0] / 'ps1/cast.json'
    if cast.exists():                               # who runs on the PS1 (TYPE1.SEQ 0x18-0x1B); the others walk slowly
        run = sorted({u['sheet'] for x in json.loads(cast.read_text()) for u in x['units'] if u['anim'] in range(24, 28)})
        r.update({'run': run} if run else {})
    if path.exists():                               # written by hand, kept
        r.update({k: v for k, v in scene_stage.record(sid).items() if k in ('rain', 'snow', 'speakers', 'run')})
    end = turning(sid)
    if end:
        r['turn'] = dict({'from': len(r['beats'])}, **end[0])
        for b in end[1]:
            for a in b[4]:
                if a[4] not in r['poses']:
                    r['poses'].append(a[4])
                a[4] = r['poses'].index(a[4])
        r['beats'] += end[1]
    w = r['window']                                 # the blank rows on top are sky, never stored: a battle's bank
    p = sc.scene_picture(sp.part(sid)[0], r['view'], trim=r['trim'], outline=r['outline'])                 # starts at its
    up = 0 if isinstance(p['around'], np.ndarray) else max(0, int(np.nonzero(~p['blank'][:, w['x']:w['x'] + w['w']].all(1))[0][0]) - w['y'])      # first drawn row (the end of 003 rises 120 rows)
    if up:                                          # (the camera goes down in 8-row steps: moved by 4 rows at most)
        w.update(y=w['y'] + up, h=w['h'] - (up + 4) // 8 * 8, sky=w['sky'] + (up + 4) // 8 * 8)
    under = w['y'] + w['h'] - int(np.nonzero(~p['blank'].all(1))[0][-1]) - 1        # past the last drawn row: a battle's bank ends there
    if under > 0 and scene_stage.battle_route(sc.battle_map(sp.part(sid)[0])):
        w['h'] -= (under + 7) // 8 * 8
        for b in r['beats']:
            b[3] = min(b[3], (w['h'] + w['sky'] - 100) // 8)
    for b in r['beats']:
        for a in b[4]:
            a[3] -= up
    for s in r.get('bolts', []):
        s[1] -= up
    poses, beats = r.pop('poses'), r.pop('beats')
    r.update(poses=poses, beats=beats)
    log('images de passage retirées : %s' % (', '.join('%s:%s' % (p[0], p[1]) for p in dropped) or 'aucune'))
    line = lambda v: json.dumps(v, ensure_ascii=False, separators=(',', ':'))                       # noqa: E731
    body = ['"%s":%s' % (k, line(v)) for k, v in r.items() if k not in ('poses', 'beats')]
    body += ['"%s":[\n%s\n]' % (k, ',\n'.join(line(v) for v in r[k])) for k in ('poses', 'beats')]
    scene_stage.STAGES.mkdir(exist_ok=True)
    path.write_text('{\n' + ',\n'.join(body) + '\n}\n')
    log('%s : %d beats, %d poses, %d octets' % (path, len(r['beats']), len(r['poses']), path.stat().st_size))


def packed(parts, pool):
    """A trial's set over a pose bank: (its bytes, the pose table's keys, its picture's bytes)."""
    chunks, number = pool.pick(parts['new']) if parts['new'] else ([], {})
    key = lambda k: k if k & 0x7FFF < parts['old'] else (                                           # noqa: E731
        k & 0x8000 | scene_pack.OWN | number[parts['new'][(k & 0x7FFF) - parts['old']]])
    keys = [key(k) for k in parts['table']]
    picture = scene_pack.picture(parts['planes'], parts['cols'], parts['rows'])
    script = scene_pack.script(parts['block'], keys, BANK, chunks, len(parts['planes']))
    rain = [] if parts.get('rain') is None else [(scenes.RAIN, parts.get('snow', 0), [parts['rain']])]
    rain = ([(scenes.BLAST, 0, [parts['blast']])] if parts.get('blast') else []) + rain
    return scenes.scene_set('', rain + [(scenes.PLAY, parts['pan'], [picture, parts['stride'], script])] + parts.get('still', [])), keys, picture


def pooled(sids):
    """The scenes built, over one pose bank: every pose once. Writes each one's set and the
    bank over the trial's own (play and measure then run the chapter's bytes); the sizes."""
    parts = {s: pickle.loads((folder(s) / 'parts.pickle').read_bytes()) for s in sids}
    pool = scene_pack.PoseBank({s: p['new'] for s, p in parts.items()})
    bank, size = pool.pack(), dict(scenes={}, poses=len(pool.order))
    for s, p in parts.items():
        scene, keys, picture = packed(p, pool)
        info = json.loads((folder(s) / 'build.json').read_text())
        info['table'] = keys
        (folder(s) / 'build.json').write_text(json.dumps(info, indent=1) + '\n')
        (folder(s) / (SET + '.bin')).write_bytes(scene)
        (folder(s) / (BANK + '.bin')).write_bytes(bank)
        size['scenes'][s] = dict(set=len(scene), picture=len(picture), script=len(scene) - len(picture))
    size.update(bank=len(bank), sets=sum(x['set'] for x in size['scenes'].values()))
    size['total'] = size['bank'] + size['sets']
    return size


def data_dir(sid):
    """The PC player's data folder: this trial's three files, then the shipped banks."""
    out = folder(sid)
    data = out / 'data'
    import shutil
    shutil.rmtree(data, ignore_errors=True)
    data.mkdir(parents=True)
    for name in (SET, BANK, 'ffcp'):
        (data / (name + '.bin')).write_bytes((out / (name + '.bin')).read_bytes())
    for bank in (FFT / 'opening/data', FFT / 'campaign/data'):
        for f in bank.glob('*.bin'):
            if not (data / f.name).exists():
                (data / f.name).symlink_to(f)
    return data


def play(sid='00d', limit=6000, log=print):
    """00d on the real scene player (fftscn_pc: campaign/scene.c, the calculator's code),
    headless, ENTER pressed 0.5 s after a line is written out, as film_ti does; the film and
    the player's own trace (tilog act/box/dlg, PC only)."""
    import re
    import subprocess
    import os
    subprocess.run(['make', '-s', '-C', str(FFT / 'campaign'), 'fftscn_pc'], check=True, capture_output=True)
    prog = FFT / 'campaign/fftscn_pc'
    data = data_dir(sid)
    out = data.parent
    scenario = int(SET[3])

    def run(keys, film=None):
        kf = out / 'keys.txt'
        kf.write_text(''.join('%d ENTER\n%d\n' % (k, k + 2) for k in keys) or '0\n')
        cmd = [str(prog), '--scenario', str(scenario), '--headless', '--keys', str(kf), '--frames', str(limit)]
        if film:
            cmd += ['--film', str(film)]
        r = subprocess.run(cmd, cwd=data, env=dict(os.environ, TILOG='1'), capture_output=True, text=True, timeout=300)
        return r.stderr
    # ENTER when the PS1 closes the line (its dwell), then every 0.5 s while it stays open
    # (a reveal not finished, a continuation page)
    trace = json.loads((out / 'build.json').read_text())['trace']
    keys = []
    for _ in range(120):
        err = run(keys)
        opens = [(int(m[1]), int(m[2]), len(m[4]) + 96 if not m[3] else 0) for m in re.finditer(r'tilog: dlg (\d+) (\d+) ([^|]*)\|(.*)', err)]
        if 'scene done' in err or not opens:
            break
        last, beat, read = opens[-1]                   # (a narration under its still: a letter a tick, then 3 s)
        after = [k for k in keys if k > last]
        if len(after) >= 8:
            break
        keys.append(after[-1] + 16 if after else last + (read or max(16, trace[beat]['dwell'] or 16)))
    film = out / 'film.raw'
    err = run(keys, film)
    (out / 'player.log').write_text(err)
    import numpy as np
    raw = np.fromfile(film, np.uint8).reshape(-1, 100, 40)
    film.unlink()
    px = np.stack([(raw >> s) & 3 for s in (6, 4, 2, 0)], -1).reshape(-1, 100, 160)
    np.save(out / 'frames.npy', px)
    log('lecteur réel : %d images (%.1f s à 32 Hz), %d appuis, fin %s' % (len(px), len(px) / TI_HZ, len(keys),
        'oui' if 'scene done' in err else 'non'))
    (out / 'keys.json').write_text(json.dumps(keys))
    return px, err, keys


def publish(sid, log=print):
    """The real player's film of a scene (play) as the Studio's TI film (x/studio/scenes/S/ti,
    scenestudio.film_ti's files): the web client and the console show the scene as it will
    ship, beside the PS1. A line spread over several boxes keeps the first one's frame. Each box
    finds its line by its words (the trace's line numbers are the pilot's, not the film's)."""
    import re
    import shutil
    from PIL import Image
    src, out = folder(sid), sc.WORK / sid / 'ti'
    px = np.load(src / 'frames.npy')
    ps1, lines, at = sc.track(sid, 'ps1')['lines'], {}, -1

    def words(s):
        t = ascii_text(s).lower().replace(' ', '')
        return re.sub('[^a-z0-9]', '', t) or t           # « ...... » is a line too
    said = [words(x['text']) for x in ps1]
    for m in re.finditer(r'tilog: dlg (\d+) (\d+) ([^|]*)\|(.*)', (src / 'player.log').read_text()):
        beat = int(m[2])
        w = words(m[4])
        # the rest of this line, else the nearest one not shown yet, a later one first, else this
        # line's box opened again
        again = at >= 0 and w in words(lines[at]['text'])
        k = next((j for j in [at] * (at >= 0 and not again)
                  + sorted((j for j in range(len(ps1)) if j not in lines), key=lambda j: (abs(j - at - 1), j < at))
                  + [at] * again if w in said[j]), None)
        if k is None:
            raise ValueError('%s: no line of the PS1 film says %r' % (sid, m[4]))
        at = k
        if k in lines:
            lines[k]['text'] += '' if again else ' ' + m[4].strip()
        else:
            lines[k] = dict(i=int(m[1]), f=int(m[1]), beat=beat, event=ps1[k]['event'], message=ps1[k]['message'],
                            speaker=m[3], text=m[4].strip())
    shutil.rmtree(out, ignore_errors=True)
    (out / 'frames').mkdir(parents=True)
    for i, fr in enumerate(px):
        Image.fromarray(sc.GREYS[fr]).save(out / 'frames' / ('%05d.png' % i), optimize=True)
    track = dict(side='ti', fps=TI_HZ, n=len(px), frames=len(px), width=160, height=100, lines=list(lines.values()),
                 presses=json.loads((src / 'keys.json').read_text()), hold_s=.5, done=True, made=sc.now(),
                 source='le vrai lecteur de scènes de la TI (scenepilot_ti)')
    (out / 'track.json').write_text(json.dumps(track, indent=1, ensure_ascii=False) + '\n')
    log('film TI %s : %d images, %d répliques' % (sid, len(px), len(lines)))
    return track


def measure(sid='00d', log=print):
    """The calculator's own code on the 68000 (tools/bin/ti-cycles, datasheet timings):
    native_scene.c built as the Makefile builds fftscn, with -DRT_CYCLES instead of -pack
    (the headless loop; ti-cycles runs no packed launcher), the files the player opens as
    archived variables, the PC run's key presses. Cycles per zone, the malloc'd bytes and
    the screen checksum at a few frames against the PC's (fftscn_pc)."""
    import re
    import subprocess
    root = FFT.parents[1]
    out = folder(sid)
    tc = out / 'tc'
    tc.mkdir(exist_ok=True)
    subprocess.run([str(root / 'tools/bin/ti-cc'), '-DRT_CYCLES', '-o', 'scn3', str(FFT / 'campaign/native_scene.c'),
                    str(root / 'runtime/core/rt_core.c'), str(root / 'lib/unpack68k.s'),
                    str(root / 'tools/extgraph/lib/tilemap.a')], cwd=tc, check=True, capture_output=True)
    files = []
    for v in ('ffca', 'ffcb', 'ffcc', 'ffcd', BANK, 'ffcp', 'ffcu', 'ffflow', 'ffov0', SET):
        src = out / 'data' / (v + '.bin')
        if not src.exists():
            continue
        (tc / (v + '.bin')).write_bytes(src.read_bytes())
        subprocess.run([str(root / 'tools/gcc4ti-bin/bin/ttbin2oth'), '-89', 'dat', v + '.bin', v], cwd=tc,
                       check=True, capture_output=True)
        files += ['--file', str(tc / (v + '.89y'))]
    frames = len(np.load(out / 'frames.npy')) + 20

    def cyc(n, png=None):
        cmd = [str(root / 'tools/bin/ti-cycles'), '--arg', SET[3], '--keys', str(out / 'keys.txt'),
               '--frames', str(n), '--max', '3000'] + (['--png', str(png)] if png else []) + files + [str(tc / 'scn3.89z')]
        return subprocess.run(cmd, capture_output=True, text=True).stdout
    txt = cyc(frames)
    (tc / 'cycles.txt').write_text(txt)
    zone = {int(m[1]): dict(calls=int(m[2]), avg=int(m[4])) for m in
            re.finditer(r'^(\d+)\s+\S+\s+(\d+)\s+(\d+)\s+(\d+)$', txt, re.M)}
    for m in re.finditer(r'^max (\d+)\s+\S+\s+(\d+) at call (\d+)', txt, re.M):
        zone.setdefault(int(m[1]), {}).update(max=int(m[2]), at=int(m[3]))
    mallocs = re.search(r'rom a2\s+malloc\s+(\d+)', txt)
    same = []
    for n in (500, 1000, 1500, 2000, 2430, 3000, frames - 90, frames - 45):   # (and its end: a still under a narration)
        if n >= frames - 20:
            continue
        pc = subprocess.run([str(FFT / 'campaign/fftscn_pc'), '--scenario', SET[3], '--headless', '--keys',
                             str(out / 'keys.txt'), '--frames', str(n)], cwd=out / 'data', capture_output=True, text=True).stdout
        ti = re.search(r'shot 0 checksum (\w+)', cyc(n))
        same.append((n, re.search(r'checksum (\w+)', pc)[1], ti[1] if ti else None))
    u, r = zone[1], zone[2]
    res = dict(frames=zone[1]['calls'], update=u, render=r, frame_peak=u['max'] + r['max'],
               frame_avg=u['avg'] + r['avg'], zones=zone, mallocs=int(mallocs[1]) if mallocs else None,
               pc_ti_same=all(a == b for _, a, b in same), checksums=same)
    (out / 'measure.json').write_text(json.dumps(res, indent=1) + '\n')
    log('TI 68000 : %d images ; rendu moyen %d, max %d (image %d) ; mise à jour max %d ; PC = TI : %s'
        % (res['frames'], r['avg'], r['max'], r['at'], u['max'], res['pc_ti_same']))
    return res


def compare(sid='00d', st=None, bud=None, log=print):
    """The real player's trace (player.log: every frame, every actor's feet, face byte, logical
    pose and drawn frame; the box) against the pilot's (scenepilot.Stage.shot, the same
    budget) and the PS1's (cast.json), at the PS1's samples. TI time of a PS1 time: the
    frame its beat started + the time since, at 32 Hz. Gaps (moments, scenepilot.grouped):
    position (feet > 2 px from the pilot's, the canvas's coordinates), pose (another pose
    than the pilot shows), flip, drawn (the drawn frame is not the beat's pose: a walk
    frame or the cache's one decode a frame), missing / extra (an actor the pilot shows
    and the player does not, or the reverse), box (the pilot wanted the box at the top),
    scroll (the pilot's window row is not the player's fixed one), timing (a line opens
    > 0.5 s from the PS1's)."""
    import re
    out = folder(sid)
    info = json.loads((out / 'build.json').read_text())
    keyof = {v: (k.split(':', 1)[0],) + tuple(k.split(':', 1)[1].rsplit(':', 1))
             for k, v in info['poses'].items()}                          # logical -> (sheet, pid, flip)
    log_ = (out / 'player.log').read_text()
    ti = {}
    beat_at = {}
    for m in re.finditer(r'tilog: act (\d+) (\d+) (\d+) (-?\d+) (-?\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (-?\d+)', log_):
        f, beat, slot, x, y, face, lg, walk, drawn, pan, vpan = map(int, m.groups())
        step_ = lg & scene_stage.WALK              # a walk: any of its five pictures, the beat's pose among them
        if step_:
            lg = next(a['pose'] for a in info['trace'][beat]['actors'] if a['slot'] == slot)
            drawn = info['table'][lg]
        ti.setdefault(f, {})[slot] = dict(x=x, y=y, face=face, logical=lg, walk=walk, drawn=drawn, pan=pan,
                                          vpan=vpan)
        beat_at.setdefault(beat, f)
    boxes = {int(m[1]): int(m[2]) for m in re.finditer(r'tilog: box (\d+) (\d+)', log_)}
    opens = [(int(m[1]), int(m[2])) for m in re.finditer(r'tilog: dlg (\d+) (\d+) ', log_)]
    st = st or sp.Stage(sid)
    bud = bud or sp.budget(sid, st.who, st.tr, st.lines, st.speaker_of)
    slot_of = {c: info['slots'][str(c)]['slot'] for c in st.tr if str(c) in info['slots']}
    name_of = {s_: st.who[c]['key'] or 'id%d' % c for c, s_ in slot_of.items()}
    for c, w in info.get('wide', {}).items():
        for s_ in w['slots']:
            name_of[s_] = w['key'] or 'id' + c
    # bodies B0 cannot draw, and wide bodies drawn as two strips (their poses are not the
    # pilot's 16 x 26 ones): not compared, counted apart
    skip = {int(c) for c in info.get('unsupported', {})} | {int(c) for c in info.get('wide', {})}
    skip_slots = {s_ for w in info.get('wide', {}).values() for s_ in w['slots']}
    groups = info.get('groups', [])                # glued bodies: one picture, not its people's poses
    table = info['table']
    fx, fy = info['window']['x'], info['window']['y']
    starts = [(b['t'], k) for k, b in enumerate(info['trace'])]

    def ti_frame(t):
        k = max((k for tb, k in starts if tb <= t + 1e-6 and k in beat_at), default=None)
        if k is None:
            return None
        nxt = min((beat_at[j] for j in beat_at if j > k), default=10 ** 6)
        return min(beat_at[k] + int(round((t - info['trace'][k]['t']) * TI_HZ)), nxt - 1)
    gaps, stats = [], dict(samples=0, position=0, pose=0, flip=0, drawn=0, missing=0, extra=0)
    # from the moment the PS1 picture lights up: before it, the PS1 places its actors in the
    # dark and the TI already shows the stage it lights up on (build's lit_time)
    lit = sp.lit_time(st)
    times = sorted({smp['t'] for v in st.tr.values() for smp in v if smp['t'] >= lit - 1e-6})
    walk_px = []
    for t in times:
        img, acts, ln = st.shot(t, bud['sub'])
        f = ti_frame(t)
        row = ti.get(f, {}) if f is not None else {}
        seen = set()
        # the cause class of this moment's gaps: a line open (the build freezes its stage at
        # the line's middle), a walk, the pose cache (drawn), or none of these
        cause = 'réplique' if ln is not None else 'scène'
        # a second either side: their slots change hands
        near_ = [g for g in groups if g['t0'] - 1 <= t < g['t1'] + 1]
        apart = {c for g in near_ for c in g['cids']}
        for a in acts:
            if a['cid'] in apart:
                stats['grouped'] = stats.get('grouped', 0) + 1
                seen.add(slot_of.get(a['cid']))
                continue
            if a['cid'] in skip:                   # a body B0 cannot draw: counted apart
                k = 'wide' if str(a['cid']) in info.get('wide', {}) else 'unsupported'
                stats[k] = stats.get(k, 0) + 1
                continue
            stats['samples'] += 1
            who = st.who[a['cid']]['key'] or 'id%d' % a['cid']
            r = row.get(slot_of[a['cid']])
            if r is None:
                # actors enter one a frame, each drawn from the frame after it is placed:
                # up to SLOTS + 1 frames after its beat starts
                if f is not None and f - max((v for v in beat_at.values() if v <= f), default=f - 99) <= SLOTS + 1:
                    stats['transition'] = stats.get('transition', 0) + 1
                    continue
                gaps.append((t, who, 'missing', cause))
                stats['missing'] += 1
                continue
            seen.add(slot_of[a['cid']])
            # on the calculator's screen: its 16 x 26 rectangle inside the 160 x 100 window,
            # when the PS1 shows it then (an actor off the PS1's screen may be off the TI's)
            sx, sy = r['x'] - r['pan'], r['y'] - r['vpan']
            if (max(0, min(sx + 8, 160) - max(sx - 8, 0)) * max(0, min(sy + 5, 100) - max(sy - 21, 0))) / 416 < .9 \
                    and st.ps1_sees(t, a['ox'] + 8, a['oy'] + 21):
                gaps.append((t, who, 'hors cadre', cause))
                stats['frame'] = stats.get('frame', 0) + 1
            px, py = a['ox'] + 8, a['oy'] + 21
            d = abs(r['x'] + fx - px) + abs(r['y'] + fy - py)
            if d > 2:
                gaps.append((t, who, 'position %d px%s' % (d, ' (marche)' if r['walk'] else ''), cause))
                stats['position'] += 1
                if r['walk']:
                    walk_px.append(d)
            sheet, pid, flip = keyof[r['logical']]
            if pid != str(a['shown']):
                gaps.append((t, who, 'pose %s au lieu de %s' % (pid, a['shown']), cause))
                stats['pose'] += 1
            if bool(r['face'] & 2) != bool(a['flip']):
                gaps.append((t, who, 'orientation', cause))
                stats['flip'] += 1
            if r['drawn'] != table[r['logical']]:
                # the player decodes one new pose a frame (actor_budget): at a beat's first
                # frames (< 4, 125 ms) the poses it changes come one by one, a transition
                if f - max((v for v in beat_at.values() if v <= f), default=f) < 4:
                    stats['transition'] = stats.get('transition', 0) + 1
                else:
                    gaps.append((t, who, 'image de marche' if r['walk'] else 'image en attente (cache)', cause))
                    stats['drawn'] += 1
        for slot in set(row) - seen - skip_slots - {k for g in near_ for k in g['slots']}:
            who = name_of.get(slot, 'emplacement %d' % slot)
            gaps.append((t, who, 'en trop', cause))
            stats['extra'] += 1
    # per kind of gap, how many fall while a line is open (its stage frozen at the middle)
    causes = {}
    for t, who, v, c in gaps:
        k = 'position' if v.startswith('position') else 'pose' if v.startswith('pose') else v
        causes.setdefault(k, {}).setdefault(c, 0)
        causes[k][c] += 1
    gaps = [g[:3] for g in gaps]
    # the box, the window, the lines' timing
    wins, top = [], []
    for k in range(int(st.end * 10) + 1):
        t = k / 10
        img, acts, ln = st.shot(t, bud['sub'])
        wins.append(st.win[1] if st.win else fy)
        if ln is not None:
            top.append((t, ln['message'], st.side.get((ln.get('event'), ln['message']), 0)))
    want_top = sorted({m for _, m, s_ in top if s_})
    # what the player's box (at the top or the bottom: h rows, its name tab 11 more) hides of each
    # actor's 16 x 26 rectangle, per line: the worst share over the line's frames
    hides = {}
    line_of = {}
    for f, beat in opens:
        line_of[f] = info['trace'][beat]['line']
    cur = None
    for m in re.finditer(r'tilog: box (\d+) (\d+) (\d+) (\d+)', log_):
        f, topb, h, w = map(int, m.groups())
        cur = line_of.get(f, cur)
        y0, y1 = (0, h + 10) if topb else (100 - h - 11, 100)    # the box and its name tab
        for slot, r in ti.get(f, {}).items():
            a0, a1 = r['y'] - r['vpan'] - 21, r['y'] - r['vpan'] + 5
            share = max(0, min(a1, y1) - max(a0, y0)) / 26
            who = name_of.get(slot, 'groupe')
            if share > .25:
                hides[(cur, who)] = max(hides.get((cur, who), 0), round(share, 2))
    timing = []
    for f, beat in opens:
        b = info['trace'][beat]
        # ps1: the PS1 film's own time; at: the stage's, a battle's fights cut (sp.cuts)
        timing.append(dict(line=b['line'], ps1=round(sp.unclock(st.cuts, b['t']), 2), at=round(b['t'], 2),
                           ti=round(f / TI_HZ, 2), late=round(f / TI_HZ - b['t'], 2)))
    res = dict(stats=stats, causes=causes, moments=[[w, round(t0, 1), round(t1, 1), str(v), n] for w, t0, t1, v, n in sp.grouped(gaps)],
               walk_px_max=max(walk_px, default=0), box_top_wanted=want_top, box_ti='côté par réplique (bit 7 de l\'événement)',
               box_hides=[[ln_, who, v] for (ln_, who), v in sorted(hides.items(), key=lambda x: (x[0][0] or 0, x[0][1]))],
               window_rows=dict(pilot=[min(wins), max(wins)], ti=fy), timing=timing,
               late_max=max([abs(x['late']) for x in timing] or [0]),
               ti_seconds=round(max(ti, default=0) / TI_HZ, 1), ps1_seconds=round(st.end, 1),
               cuts=sp.cut_list(st.sid, st.cuts))
    (out / 'compare.json').write_text(json.dumps(res, indent=1) + '\n')
    log('échantillons %(samples)d : position %(position)d, pose %(pose)d, orientation %(flip)d, image tirée %(drawn)d, manquants %(missing)d, en trop %(extra)d' % stats)
    log('la boîte du lecteur (en bas) cache > 25 %% d\'un acteur : %d (réplique, acteur) ; %s' % (len(hides), res['box_hides']))
    log('%d moments ; boîte voulue en haut pour les répliques %s ; fenêtre pilote y %s, TI y %d ; décalage max des répliques %.2f s'
        % (len(res['moments']), want_top, res['window_rows']['pilot'], fy, res['late_max']))
    return res


def gifs(sid='00d', fps=16, side_fps=5, log=print):
    """ti.gif: the real player's film (fftscn_pc, the same screens as the 68000's: measure()'s
    checksums), every other frame (16 fps), x2; side.gif: the PS1 replayed beside it at the
    same time, labelled « reconstruction »."""
    import re
    from PIL import Image, ImageDraw, ImageFont
    out = folder(sid)
    px = np.load(out / 'frames.npy')
    log_ = (out / 'player.log').read_text()
    opens = [(int(m[1]), m[2], m[3]) for m in re.finditer(r'tilog: dlg (\d+) \d+ ([^|]*)\|(.*)', log_)]
    font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 11)
    frames = sorted((sc.WORK / sp.part(sid)[0] / 'ps1' / 'frames').glob('*.jpg'))
    # the film's images are not one per 1/fps from 0: they start late and stall while the
    # game loads; each cast snapshot pairs its image (i) with its 60 Hz field (f)
    clk = sp.clock(sid)
    snaps = [(clk(s_['f'] / sp.T60), s_['i']) for s_ in sc.cast(sp.part(sid)[0])['cast']]
    snaps = [(t_, i) for t_, i in snaps if t_ is not None]
    ti, side = [], []
    dive = sp.OPENING.get(sid)
    down = (dive['still'] + dive['rows'] * dive['ticks']) / TI_HZ if dive else 0
    lead = down - json.loads((out / 'build.json').read_text())['trace'][2]['t'] if dive else 0
    for f in range(0, len(px), TI_HZ // fps):
        ti.append(Image.fromarray(sp.ti_rgb(px[f])))
    for k in range(int(len(px) / TI_HZ * side_fps)):
        t = k / side_fps
        f = min(len(px) - 1, int(round(t * TI_HZ)))
        # the opening's descent: the PS1's own, then the first line where both cameras stand
        j = int(np.interp(t - lead, [u for u, _ in snaps], [i for _, i in snaps]))
        if dive:
            j = max(j, dive['ps1'][1]) if t >= down else int(np.interp(t, (0, down), dive['ps1']))
        j = min(len(frames) - 1, j)
        ps1 = Image.open(frames[j]).convert('RGB') if frames else Image.new('RGB', (256, 240))
        c = Image.new('RGB', (256 + 8 + 320, 240 + 14), (20, 20, 20))
        c.paste(ps1, (0, 14))
        c.paste(Image.fromarray(sp.ti_rgb(px[f])), (264, 14 + 20))
        d = ImageDraw.Draw(c)
        d.text((2, 0), 'PS1 : le jeu rejoué', fill=(230, 230, 230), font=font)
        d.text((266, 0), 'TI : reconstruction (vrai lecteur)  %5.1f s' % t, fill=(230, 230, 230), font=font)
        side.append(c)
    ti[0].save(out / 'ti.gif', save_all=True, append_images=ti[1:], duration=1000 // fps, loop=0, optimize=True)
    pal = side[len(side) // 2].quantize(64)                 # one palette: the GIF stays small
    side = [c.quantize(palette=pal, dither=Image.Dither.NONE) for c in side]
    side[0].save(out / 'side.gif', save_all=True, append_images=side[1:], duration=1000 // side_fps, loop=0,
                 optimize=True)
    log('GIF : %s (%d images), %s (%d images)' % (out / 'ti.gif', len(ti), out / 'side.gif', len(side)))
    return out / 'ti.gif', out / 'side.gif'


if __name__ == '__main__':
    # scenepilot_ti.py SID [--rows N] [--all-groups] [play | measure | compare | gifs | record | publish]
    args = sys.argv[1:]
    sid = args[0] if args else '00d'
    rows = int(args[args.index('--rows') + 1]) if '--rows' in args else 3
    if 'play' in args:
        play(sid)
    elif 'measure' in args:
        measure(sid)
    elif 'compare' in args:
        compare(sid)
    elif 'gifs' in args:
        gifs(sid)
    elif 'record' in args:
        record(sid)
    elif 'publish' in args:
        publish(sid)
    else:
        bud = None
        if '--all-groups' in args:                  # glued bodies and strips not approved yet: a film to approve them from
            st_ = sp.Stage(sid)
            bud = dict(sp.budget(sid, st_.who, st_.tr, st_.lines, st_.speaker_of), groups='all')
        build(sid, rows, bud=bud)
