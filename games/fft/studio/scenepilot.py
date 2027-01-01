"""The scene pilot (2026-12-22, the user: « Oui, lance le pilote »): a story scene transcribed
from the replayed PS1 RAM (cast.json: every actor's tile, x/y/z, facing, frame and animation at
each line and every 0.5 s) instead of placed by hand, to measure what is still left to do by
hand. A trial on the PC: nothing here ships, no record is written.

1. Placement: each actor on its point through the shared projection (scenecrop.screen, the
   engine's FFT_SOURCE_CAMERA scene_x / scene_y), one view of the map: the view the script's
   camera looks from (view_of_camera), its default crop (scenecrop.measure).
2. Camera: the window pans to the script's CAMERA points (scenecam), and is reframed so that
   the speaker of the open line stays on screen, above the dialogue box.
3. Pose budget, from the trace: each pose's time on screen, its distance to the nearest battle
   pose (native30, already in the core) and its bytes (the real LZSA1 record). The speaker's
   unique gesture is kept; the rest ranked by time x distance / bytes up to a quarter of the
   scene's poses; a kept animated gesture keeps its first and last frames, its held pose and
   every other frame between; every other pose is replaced by its nearest battle pose.
4. Checks with numbers, no capture: each actor in the frame, not hidden by the scenery (the
   view's depth, as the cover masks), not under the dialogue box, and the PS1 trace against
   the TI one (same tile, same facing on screen, an equivalent pose).
5. A TI GIF and a PS1 / TI GIF side by side (the PS1 side is the film of the replayed original;
   the TI side is this pilot's reconstruction, composed in Python, not the shipped player).

View from the camera (INTERPRETATION, checked on the chapel): the event CAMERA's yaw Y looks
from TI view (1 - (Y - 512) / 1024) mod 4. effect_anim.camera's measured matrix with the yaw
negated gives screen x = x - z and depth x + z at Y = 3584, which is scenecrop.screen's view 2,
the shipped chapel's (Y 3584, view 2)."""
import bisect
import json
import math
import time
from pathlib import Path

import numpy as np

import posebudget as pb
import scenestudio as sc
import spritestudio as ss

T60 = 60                       # cast.json's f counts 60 Hz fields
PS1_VIEW = (85, 80)            # half the PS1 screen (256 x 240) around its camera, canvas pixels:
                               # ~1.5 PS1 pixels a canvas one (01c: Zalbag 120 px off at 98 s unseen)
FPS = 10                       # the pilot's render rate
NEAR = 8                       # px: a replacement this close is the same pose to a player (ss.propose)
DIRECTION = ((2, 1, 0, 3), (0, 3, 1, 2), (1, 2, 3, 0), (3, 0, 2, 1))   # opening_assets.dialogue
FACE = (3, 1, 2, 0)            # battle.FACE
FACE_X = 22                    # the portrait's frame and gap (dialogue_box.inc DLG_FACE_W + 2)
CHARS, ROWS = 31, 6            # a box row: 124 px of the ~4 px font (beats.inc: 146 - 22); 6 rows a page
LCD = ss.LCD


def view_of_camera(sid):
    """The TI view the script's camera looks from: its yaws weighted by their frames."""
    import scenecam
    scenecam.sc = sc
    votes = {}
    for k in scenecam.keyframes(sid):
        if k['yaw'] is not None:
            r = (1 - int(round((k['yaw'] - 512) / 1024))) % 4
            votes[r] = votes.get(r, 0) + max(1, k['frames'])
    return max(votes, key=votes.get) if votes else None


def ps1_rot(yaw):
    return (1 - int(round((yaw - 512) / 1024))) % 4


def yaw_of(rot):
    """The PS1 camera's yaw that shows view rot (ps1_rot's inverse)."""
    return 512 + 1024 * (1 - rot) & 4095


def view_kept(sid):
    """The view a scene is drawn from: the user's own decision, else the script's camera's
    (view_of_camera); a part's, the one the PS1 holds the longest in it (the recorded yaws)."""
    whole, ev = part(sid)
    if shot_of(sid):
        return shot_of(sid)[0]
    if ev is None:
        d = sc.record(whole)['decisions'].get('view') or {} if (sc.RECORDS / (whole + '.json')).exists() else {}
        if d.get('author') == 'user' and d.get('state') in ('approved', 'locked'):
            return d['value']
        return view_of_camera(whole)
    clk, held = clock(sid), {}
    snaps = [(clk(s['f'] / T60), s['yaw']) for s in sc.cast(whole)['cast'] if 'yaw' in s]
    snaps = [s for s in snaps if s[0] is not None]
    for (a, y), (b, _) in zip(snaps, snaps[1:]):
        held[ps1_rot(y)] = held.get(ps1_rot(y), 0) + b - a
    return max(held, key=held.get)


def film_crop(sid):
    """{view, trim, frame} the real player's film of sid shows (scenepilot_ti.py's build): its
    view, the walls cut there, the opening window, and all the camera reaches (frame.span)."""
    st = Stage(sid)
    built = json.loads((sc.WORK / sid / 'ti-real' / 'build.json').read_text())
    if built['view'] != st.rot:
        raise ValueError('%s: the film was built on view %d, the scene is on view %d now' % (sid, built['view'], st.rot))
    w = built['window']
    x, y, wide, high = w['x'], w['y'], w['w'], w['h']         # (the white sky above it is not the map's)
    frame = dict(x=int(np.clip(st.frame['x'], x, x + wide - 160)), y=int(np.clip(st.frame['y'], y, y + high - 100)), w=160)
    if (wide, high) != (160, 100):
        frame['span'] = [x, y, wide, high]
    return dict(view=st.rot, trim=None if sc.battle_map(sid) else st.trim, frame=frame)


def propose_crop(sid):
    """Claude proposes the film's crop in the scene's record; what the user decided stays.
    Returns the keys written."""
    out = []
    for key, v in film_crop(sid).items():
        d = sc.record(sid)['decisions'].get(key) or {}
        if d.get('author') == 'user' or (key == 'trim' and sc.battle_map(sid)) or d.get('value') == sc._valid(key, v):
            continue
        sc.decide(sid, key, v, author='claude', note='le cadrage du film final')
        out.append(key)
    return out


def mirror(rot, facing):
    return bool((DIRECTION[rot][FACE[(facing // 1024) & 3]] ^ 2) & 2)


# ---------------------------------------------------------------- who is who

def persons(sid):
    """cast id -> (sprite sheet for the TI frame, person key, EVTCHR banks): posebudget.actors,
    the budget's own reading."""
    return pb.actors(sid)


def pose_of(who, frame, anim):
    return ss.pose_id(frame, pb.bank_of(who, anim))


# ---------------------------------------------------------------- the trace, played

WALK = (6, 7)              # the sheets' walk cycles, facing the camera and away (frames 9-13, 14-18)


PART_LEAD = 2.                 # s a part starts before its first line
CUT_KEEP = 1.                  # s of a cut fight kept on each side
STILL = 2.                     # s: a longer silence where the PS1's screen shows nothing new is cut...
STILL_KEEP = .6                # ...to this much on each side
CARD_KEEP = .1                 # ...and to this after a narration card: read, the scene goes on


def part(sid):
    """'003@6' -> ('003', 6): one event of a scene as a scene of its own (a story battle's end,
    the PS1 looking from another view than at its opening), or (sid, None)."""
    sid, _, ev = str(sid).partition('@')
    return sid, int(ev.partition('.')[0]) if ev else None


VIEW_MIN = 1.5                 # s: a view the PS1's camera only turns through is no shot
VIEW_REST = 200                # of a turn's 4096: this close to where it stops, the camera has turned


def views(sid):
    """The shots of a part on a battle map, whose four views are ripped (the user, 2026-12-28: a
    scene there turns as the original does): [(view, from, to)] in the part's seconds, one per
    view the PS1's camera rests on; the time it spends turning between two is no shot's."""
    whole = sid.partition('.')[0]
    clk = clock(whole)
    ys = [(clk(s['f'] / T60), s['yaw']) for s in sc.cast(part(sid)[0])['cast'] if s.get('yaw') is not None]
    ys = [y for y in ys if y[0] is not None]
    held = []
    for t, y in ys:
        if held and held[-1][0] == ps1_rot(y):
            held[-1][1].append((t, y))
        else:
            held.append((ps1_rot(y), [(t, y)]))
    out = []
    for k, (view, at) in enumerate(held):
        end = held[k + 1][1][0][0] if k + 1 < len(held) else None
        rest = sorted(y % 4096 for _, y in at)[len(at) // 2]
        near = [t for t, y in at if abs((y - rest + 2048) % 4096 - 2048) < VIEW_REST]
        if (end or ys[-1][0]) - at[0][0] >= VIEW_MIN:
            out.append((view, near[0], end and min(end, next((t for t, _ in at if t > near[-1]), end))))
    return out


def shot_of(sid):
    """'003@6.2' -> (view, from, to): its shot 2 (views), a stage of its own; None for a whole part."""
    n = str(sid).partition('.')[2]
    return views(sid)[int(n)] if n else None


def cuts(sid):
    """A story battle's fights, cut out of its stage: [(a, b)] PS1 seconds. Each lapse of the
    PS1 film (the battle running, no box for 2 s: track.json lapses, in pictures) between two
    events' lines or after the last line, less CUT_KEEP on each side. A silence inside one
    event is its cinematic and stays (003: 328 s of fight between events 5 and 6, its 9 lines
    after it past the TI film's end; 03d: four fights between events 63 and 67)."""
    sid = part(sid)[0]
    if sc.scene(sid).get('kind') != 'battle':
        return stills(sid)
    if CUT.get(sid, {}).get('fights'):              # said by hand: the recorder's lapse began before the scene's end
        return list(CUT[sid]['fights'])
    tr = sc.track(sid, 'ps1') or {}
    lines = tr.get('lines', [])
    fi = sorted({(s['i'], s['f']) for s in sc.cast(sid)['cast']})
    if not lines or len(fi) < 2:
        return []
    at = lambda n: float(np.interp(n, [i for i, _ in fi], [f / T60 for _, f in fi]))  # noqa: E731
    out = []
    for n0, n1 in tr.get('lapses', []):
        a, b = at(n0), at(n1)
        before = [ln for ln in lines if ln['f'] / T60 <= a]
        after = [ln for ln in lines if ln['f'] / T60 >= b]
        if before and (not after or after[0]['event'] != before[-1]['event']) and b - a > 2 * CUT_KEEP:
            out.append((a + CUT_KEEP, b - CUT_KEEP))
    return out


def stills(sid):
    """A scene's dead times: [(a, b)] PS1 seconds, less STILL_KEEP on each side: the black before
    its first picture, and each silence longer than STILL where the PS1's camera stands and
    nobody on its screen moves or changes gesture (035, « Meanwhile, at Igros »: read in 2 s,
    then 13 s of empty sky while the guards walk below it; the user, 2026-12-23: « une fois que
    tu as validé le dialogue, ça scrolle vers le bas »)."""
    snaps, track = sc.cast(sid)['cast'], sc.track(sid, 'ps1') or {}
    lines = [(ln['f'] / T60, ln['f'] / T60 + .75 + len(ln['text']) / 45, not ln.get('speaker')) for ln in track.get('lines', [])]
    if len(snaps) < 2 or not lines:
        return []

    def shows(s):
        on = [u for u in s['units'] if 'sx' in u and 128 - 12 <= u['sx'] <= 384 + 12 and 0 <= u['sy'] - 13 <= 240]
        return (tuple(s.get('cam') or ()), s.get('yaw'), s.get('zoom'),
                tuple((u['id'], u['sx'], u['sy'], u['anim'], u['frame'] if u['anim'] >= 500 else 0) for u in on))
    dark = dark_until(sid)
    still, out = [], []
    t, shown = [s['f'] / T60 for s in snaps], [shows(s) for s in snaps]
    if not any('sx' in u for s in snaps for u in s['units']):       # a trace from before 2026-12-23
        return []
    a = 0.
    for k in range(1, len(snaps)):
        if shown[k] != shown[k - 1] and t[k] > dark:
            still.append((a, t[k - 1]))
            a = t[k]
    still.append((a, t[-1]))
    for a, b in still:
        # the lines open inside a still stretch part it: their own time stays
        keep = STILL_KEEP
        for la, lb, card in [ln for ln in lines if ln[0] < b and ln[1] > a] + [(b, b, False)]:
            if la - a > STILL:
                out.append((0. if a == 0 else a + keep, la - min(keep, STILL_KEEP)))
            a, keep = max(a, lb), CARD_KEEP if card else STILL_KEEP
    return out


def dark_until(sid, level=4):
    """PS1 seconds when its picture first lights up (lit_time's rule), 0 without pictures."""
    from PIL import Image
    ps = sorted((sc.WORK / sid / 'ps1' / 'frames').glob('*.jpg'))
    fi = sorted({(s['i'], s['f'] / T60) for s in sc.cast(sid)['cast']})
    for n in range(0, len(ps), 3):
        if np.asarray(Image.open(ps[n]).convert('L')).mean() > level:
            return float(np.interp(n, [i for i, _ in fi], [t for _, t in fi]))
    return 0.


def cut_list(sid, cs):
    """The cuts for the files: seconds and the PS1 film's pictures (track.json lines[].i), a
    reader skips from_i to to_i on the PS1 side."""
    fi = sorted({(s['f'] / T60, s['i']) for s in sc.cast(sid)['cast']})
    at = lambda t: int(round(float(np.interp(t, [f for f, _ in fi], [i for _, i in fi]))))  # noqa: E731
    return [dict(a=round(a, 2), b=round(b, 2), from_i=at(a), to_i=at(b)) for a, b in cs]


def span(sid):
    """The stage seconds a part plays: from its event's first line, less PART_LEAD, to the next
    event's first line; (0, None) for a whole scene."""
    cut = shot_of(sid)
    if cut:
        start = span(sid.partition('.')[0])[0]
        return start + cut[1], None if cut[2] is None else start + cut[2]
    sid, ev = part(sid)
    if ev is None:
        return 0, None
    whole, lines = clock(sid), sc.track(sid, 'ps1')['lines']
    t0 = [ln['f'] / T60 for ln in lines if ln['event'] == ev]
    after = [ln['f'] / T60 for ln in lines if ln['f'] / T60 > t0[-1] and ln['event'] != ev]
    before = [ln['f'] / T60 for ln in lines if ln['f'] / T60 < t0[0]]
    start = max([0, whole(t0[0]) - PART_LEAD] + [whole(b) for b in before[-1:]])
    return start, whole(after[0]) if after else None


def clock(sid):
    """PS1 seconds -> the stage's (the fights cut: cuts; a part from its own start), None inside
    a cut or outside the part."""
    cs = cuts(sid)
    a0, a1 = span(sid) if part(sid)[1] is not None else (0, None)

    def t(sec):
        for a, b in cs:
            if a < sec < b:
                return None
        v = sec - sum(b - a for a, b in cs if b <= sec)
        return v - a0 if v >= a0 and (a1 is None or v < a1) else None
    return t


def unclock(cs, t):
    """The stage's t (cuts cs) -> PS1 seconds."""
    for a, b in cs:
        if t >= a:
            t += b - a
    return t


def tracks(sid):
    """Per cast id, the samples in time order: t (s), x, y, z, facing, frame, anim, line.
    A walk cycle on the spot shows the pose the actor stands in next (035: everyone steps in
    place from 10 to 26.5 s, unseen on the PS1, its camera in the sky)."""
    clk = clock(sid)
    snaps = [dict(s, t=clk(s['f'] / T60)) for s in pb.snapshots(part(sid)[0])]
    snaps = [s for s in snaps if s['t'] is not None]
    out = {}
    for snap in snaps:
        for u in snap['units']:
            out.setdefault(u['id'], []).append(dict(u, t=snap['t'], line=snap['line'], yaw=snap.get('yaw'),
                                                    zoom=snap.get('zoom') or 4096, between=snap.get('between', False)))
    for v in out.values():
        for k, s in enumerate(v):
            if s['anim'] not in WALK:
                continue
            j = k
            while j < len(v) and v[j]['anim'] in WALK and (v[j]['x'], v[j]['z']) == (s['x'], s['z']):
                j += 1
            if j < len(v) and (v[j]['x'], v[j]['z']) == (s['x'], s['z']) and v[j]['anim'] not in WALK:
                s['anim'], s['frame'] = v[j]['anim'], v[j]['frame']
    return pb.leaves(out, [s['t'] for s in snaps])


# which script the game plays for a unit seen from the camera (fft_decomp
# battle_gfx_update_and_animate_unit_wep_eff.c): its facing + the camera's yaw, by sixteenth of
# a turn for a unit that stands (scripts 1-5, from its front to its back), else by quadrant
# (an animation's even script faces the camera, its odd one is seen from behind)
STAND_BY_SIXTEENTH = (1, 2, 2, 3, 3, 4, 4, 5, 5, 4, 4, 3, 3, 2, 2, 1)
AWAY_BY_QUADRANT = (0, 1, 1, 0)
# ...and whether it mirrors the sprite (the same function): checked on 120 849 recorded sprites
# of chapter I, 260 off (bodies on the ground, which stop turning, and units caught turning)
# where the rule guessed before (mirror) was 2344 off
FLIP_BY_SIXTEENTH = (0,) * 9 + (1,) * 6 + (0,)
FLIP_BY_QUADRANT = (0, 0, 1, 1)


def flipped(yaw, facing, anim):
    d = yaw + facing & 4095
    return FLIP_BY_SIXTEENTH[d // 256] if anim < 6 else FLIP_BY_QUADRANT[d // 1024]


def seen_from(rot, samples, seq):
    """The samples as the game would draw them from view rot. The trace holds what the PS1's
    camera saw: 001's turns to view 1 while the TI keeps view 2, so three sprites in five
    showed their back for their front, and Ramza's turn to Gafgarion did not show. An event
    gesture (500 and over) has one side only. Each sample says whether the PS1 looked from that
    view then (same) and whether its sprite is mirrored (mir): as recorded then, else by the
    game's own rule from this view and the mirror its facing does not explain (own)."""
    out = []
    for s in samples:
        if s.get('yaw') is not None and 'flip' in s:
            same = ps1_rot(s['yaw']) == rot
            mir = s['flip'] if same else flipped(yaw_of(rot), s['facing'], s['anim']) ^ s['own']
            s = dict(s, same=same, mir=bool(mir))
            if same:
                out.append(s)
                continue
        if s['anim'] < 500:
            d = yaw_of(rot) + s['facing'] & 4095
            to = STAND_BY_SIXTEENTH[d // 256] if s['anim'] < 6 else s['anim'] & ~1 | AWAY_BY_QUADRANT[d // 1024]
            was, now = ([st['frame'] for st in ss.timeline(seq, k)['steps']] for k in (s['anim'], to))
            if to != s['anim'] and s['frame'] in was and was.index(s['frame']) < len(now):
                s = dict(s, anim=to, frame=now[was.index(s['frame'])])
        out.append(s)
    return out


def lit_time(st, level=4):
    """When the PS1 picture first lights up (a frame's mean grey over level), from the film's
    pictures and their (i, f) pairs (black reads 0-1.1, 00d and 001's dim interiors 3 to 6 as they
    light up); the first sample's time without pictures."""
    from PIL import Image
    first = min(s['t'] for v in st.tr.values() for s in v)
    if part(st.part)[1] is not None:               # inside a scene: lit from its start
        return first
    root = sc.WORK / st.sid / 'ps1'
    ps = sorted((root / 'frames').glob('*.jpg'))
    clk = clock(st.sid)
    fi = {(snap['i'], clk(snap['f'] / T60)) for snap in sc.cast(st.sid)['cast']}
    fi = sorted((i, t) for i, t in fi if t is not None)
    if not ps or len(fi) < 2:
        return first
    for n in range(0, len(ps), 3):
        if np.asarray(Image.open(ps[n]).convert('L')).mean() > level:
            return float(np.interp(n, [i for i, _ in fi], [t for _, t in fi]))
    return first


def runs(samples):
    """An actor's animation runs: [anim, t0, t1, frames sampled, their times]."""
    out = []
    for k, s in enumerate(samples):
        t1 = s.get('end') or (samples[k + 1]['t'] if k + 1 < len(samples) else s['t'] + .5)
        if out and out[-1][0] == s['anim'] and abs(out[-1][2] - s['t']) < .6:
            out[-1][2] = t1
            out[-1][3].append(s['frame'])
            out[-1][4].append(s['t'])
        else:
            out.append([s['anim'], s['t'], t1, [s['frame']], [s['t']]])
    return out


gesture = pb.gesture       # an EVTCHR gesture's steps [(frame, seconds)], None for a sheet animation


def frame_at(who, run, t):
    """The frame an actor shows at t inside one of its runs."""
    steps = gesture(who, run[0])
    if not steps:
        return run[3][max([0] + [k for k, at in enumerate(run[4]) if at <= t + 1e-6])]
    at = run[1]
    for f, d in steps:
        if t < at + d:
            return f
        at += d
    return steps[-1][0]


def screen_time(sid, who, tr):
    """{(cid, pose): seconds on screen} and each gesture's poses in play order."""
    tm, gest = {}, {}
    for cid, samples in tr.items():
        w = who[cid]
        for run in runs(samples):
            steps = gesture(w, run[0])
            if steps:
                gest.setdefault((cid, run[0]), [pose_of(w, f, run[0]) for f, _ in steps])
                at = run[1]
                for k, (f, d) in enumerate(steps):
                    d = max(0., min(d if k < len(steps) - 1 else run[2] - at, run[2] - at))
                    tm[(cid, pose_of(w, f, run[0]))] = tm.get((cid, pose_of(w, f, run[0])), 0) + d
                    at += d
            else:
                for k, f in enumerate(run[3]):
                    d = (run[4][k + 1] if k + 1 < len(run[4]) else run[2]) - run[4][k]
                    tm[(cid, pose_of(w, f, run[0]))] = tm.get((cid, pose_of(w, f, run[0])), 0) + d
    return tm, gest


# ---------------------------------------------------------------- the pose budget

def budget(sid, who, tr, lines, speaker_of):
    tm, gest = screen_time(sid, who, tr)
    per = {}                                       # sheet -> its poses (the TI frame, cost, nearest)
    for (cid, pid), t in tm.items():
        per.setdefault(who[cid]['sheet'], {}).setdefault(pid, 0)
        per[who[cid]['sheet']][pid] += t
    poses = {}
    for i, pt in per.items():
        nat = [str(f) for f in ss.native_frames(i)]
        keys, d = ss.distances(i, list(pt) + nat)
        idx = {k: n for n, k in enumerate(keys)}
        for pid, t in pt.items():
            c = ss.cost(i, pid)
            q = dict(sheet=i, pose=pid, t=t, native=pid in nat, bytes=c['bytes'] if c else None,
                     record=c['record'] if c else None, mirror=c['mirror'] if c else None,
                     near=None, dist=None, err=ss.ti_frame(i, pid)[1])
            if pid in idx and not q['native']:
                row = [(d[idx[pid], idx[n]], n) for n in nat if n in idx]
                if row:
                    q['dist'], q['near'] = (int(min(row)[0]), min(row)[1])
            poses[(i, pid)] = q
    scene = [q for q in poses.values() if not q['native']]
    target = max(1, math.ceil(len(poses) / 4))
    kept, why = set(), {}
    # the speaker's unique gesture: a gesture only the speaker plays, started during their line
    plays = {}
    for (cid, anim) in gest:
        plays.setdefault(anim, set()).add(who[cid]['key'])
    best = {}                                      # speaker -> (time, pose, line) of their longest unique gesture
    for n, ln in enumerate(lines):
        cid = speaker_of(ln)
        if cid is None:
            continue
        t0, t1 = ln['t'], lines[n + 1]['t'] if n + 1 < len(lines) else 1e9
        for run in runs(tr[cid]):
            if t0 - .5 <= run[1] < t1 and (cid, run[0]) in gest and len(plays[run[0]]) == 1:
                i = who[cid]['sheet']
                held = max(set(gest[(cid, run[0])]), key=lambda p: poses[(i, p)]['t'] if (i, p) in poses else 0)
                q = poses.get((i, held))
                if q and not q['native'] and q['bytes'] and q['t'] > best.get(cid, (-1,))[0]:
                    best[cid] = (q['t'], (i, held), ln['message'])
    for cid, (t, k, msg) in best.items():
        kept.add(k)
        why[k] = 'geste unique de %s (réplique %d), le plus long' % (who[cid]['key'], msg)
    # then by time x distance / bytes, up to a quarter of the scene's poses
    def score(q):
        return q['t'] * min(q['dist'] if q['dist'] is not None else 64, 64) / max(q['bytes'] or 1, 1)
    for q in sorted(scene, key=score, reverse=True):
        k = (q['sheet'], q['pose'])
        if len(kept) >= target:
            break
        if q['bytes'] is None or (q['dist'] is not None and q['dist'] <= NEAR):
            continue
        if k not in kept:
            kept.add(k)
            why[k] = 'temps %.1f s, %s px de la pose de combat, %d o' % (q['t'], q['dist'], q['bytes'])
    own = CUT.get(sid, {})                         # a scene whose poses were chosen by hand
    for k in own.get('keep', ()):
        kept.add(k)
        why[k] = 'choisie à la main'
    ranked = set(kept)
    # a kept animated gesture: first, last, held, every other frame
    for (cid, anim), seq in gest.items():
        i = who[cid]['sheet']
        uniq = list(dict.fromkeys(seq))
        if len(uniq) < 3 or not any((i, p) in ranked for p in uniq):
            continue
        held = max(uniq, key=lambda p: poses[(i, p)]['t'] if (i, p) in poses else 0)
        for n, p in enumerate(uniq):
            k = (i, p)
            if k in poses and not poses[k]['native'] and k not in kept and \
                    (n in (0, len(uniq) - 1) or p == held or n % 2 == 0):
                kept.add(k)
                why[k] = 'geste animé %d de %s : début, fin, tenue ou une image sur deux' % (anim, who[cid]['key'])
    kept -= set(own.get('sub', ()))
    # what replaces the others: the gesture's previous kept frame, else the nearest battle pose
    sub = {}
    for q in scene:
        k = (q['sheet'], q['pose'])
        if k in kept:
            continue
        prev = None
        for (cid, anim), seq in gest.items():
            if who[cid]['sheet'] == q['sheet'] and q['pose'] in seq:
                before = [p for p in seq[:seq.index(q['pose'])] if (q['sheet'], p) in kept]
                prev = before[-1] if before else prev
        sub[k] = own.get('sub', {}).get(k) or prev or q['near'] or ss.idle_pose(q['sheet'])
        if sub[k] != q['near'] or q['dist'] is None:      # the distance to what really replaces it
            keys, d = ss.distances(q['sheet'], [q['pose'], sub[k]])
            q['near'], q['dist'] = sub[k], int(d[0, 1]) if len(keys) == 2 else None
    total = sum(q['t'] for q in poses.values())
    stored = lambda ks: sum(ss.set_cost(i, [p for (j, p) in ks if j == i]) for i in {j for j, _ in ks})  # noqa: E731
    hand = own.get('sub', {})                      # (a battle pose too, and what the rules above chose)
    sub = {**{k: hand.get((k[0], v), v) for k, v in sub.items()}, **hand}
    return dict(poses=poses, kept=kept, why=why, sub=sub, target=target, ranked=len(ranked),
                bytes_before=stored({(q['sheet'], q['pose']) for q in scene if q['bytes']}),
                bytes_after=stored(kept),
                time_total=total,
                time_kept=sum(q['t'] for k, q in poses.items() if q['native'] or k in kept),
                time_near=sum(q['t'] for k, q in poses.items()
                              if not q['native'] and k not in kept and q['dist'] is not None and q['dist'] <= NEAR))


# ---------------------------------------------------------------- the stage, frame by frame

def box(ln):
    """The dialogue box as beats.inc sizes it: h = 6 + 7 rows, w = the longest row + 8, centred
    beside the portrait; the name tab ~4 px a letter + 8."""
    n = min(ROWS, max(1, math.ceil(len(ln['text']) / CHARS)))
    w = min(132, len(ln['text']) * 4 + 8) if n == 1 else 132
    return 6 + 7 * n, w, FACE_X + (160 - FACE_X - w) // 2, min(156, len(ln.get('speaker') or '') * 4 + 8)


# What the user chose for a scene's picture, over its record. 02A (2026-12-28, « A »): edges alone, no ringed
# object; the slab in the middle of the room (5.3) is not on the PS1's film.
CUT = {'035': dict(outline=dict(tone='light', objects={'c2.5': 'remove', 'c3.2': 'remove'},          # (they hid Alma, and the thief's fall)
                               mix=dict(                                         # the user, 2026-12-29: « base C1 avec le
           tone='contrast', objects=['c5.2', 'c6.5'],                                           # gate de B1 et arbres B1 »
           areas=[[[155, 143], [155, 124], [158, 116], [164, 110], [172, 107], [180, 113], [180, 133], [167, 139]]])),
           hide=(8, 9, 48, 100, 101, 114, 134, 1003), rain=0,                                   # behind the cypresses; the event's storm
           flash=(16.45,),                                                                       # Zalbag's sword kills the thief
           same={'104b7b0690': 'a64f41a4d7', '67230a7d79': 'a0ba561585', '2875cb8f3a': '3d401f2e88'}),   # glued pictures next to equal
       # the user, 2026-12-29: « E3 »
       '037': dict(outline=dict(edges=1, tone='relief', objects={**dict.fromkeys(('3.4', '3.7', '6.1', '6.2', '6.3', 'm2.8', 'm5.8'), 'white'), 't3.3': 'light'}),
                   keep={(9, 'E25:211')},                 # Dycedarg, his eyes shut
                   rooted=(4, 48)),                       # the PS1 nudges them by a few pixels, without a step
       # the user, 2026-12-29: « E2 » with « l'herbe et les dalles de B1 » (the castle's flat roof, level 19, stays E2)
       '039': dict(outline=dict(edges=1, objects={}, tone='relief', mix=dict(ground=12, tone='contrast'), sky=[[-92, 3], [-68, 2], [74, 2], [123, 1], [172, 0]]),
                   # Delita leaves past the picture's left edge, on the grass: straight on, the terrace ends inside it
                   walk_on={4: (-53, -67, 2., 59.1)},
                   # on the ground Ramza coughs, his head up and down twice, before and after he says so (the user,
                   # 2026-12-29: « bouger un peu la tête pour voir qu'il cough »; the PS1's is one pixel, once)
                   play={1: [[(t, n, 290 + n) for t, n in zip(ts, (235, 234, 235, 234, 233, 235, 234, 235, 234, 233))]
                             for ts in ((16.8, 17., 17.2, 17.4, 17.7, 18., 18.2, 18.4, 18.6, 18.9), (22.7, 22.9, 23.1, 23.3, 23.6))]},
                   # Delita takes Ramza by the throat, lets go; strikes Algus down; Ramza holds him, is thrown off;
                   # Algus rises and points. The pictures between them are left out
                   keep={(1, 'E17:%d' % n) for n in (231, 233, 234, 235, 236, 238, 239)} |
                        {(4, 'E17:%d' % n) for n in (242, 214, 217, 244, 221, 225, 227, 230)} |
                        {(7, 'E18:%d' % n) for n in (211, 212, 219, 221)},
                   sub={**{(sheet, 'E17:%d' % n): 'E17:%d' % to for sheet, to, ns in (
                            (1, 233, (232,)), (1, 238, (237,)), (1, 239, (240,)),
                            (4, 242, (210, 211)), (4, 214, (212, 213)), (4, 217, (215, 216)), (4, 244, (243,)),
                            (4, 221, (218, 219, 220, 222, 223)), (4, 225, (224,)), (4, 227, (226,)), (4, 230, (228, 229))) for n in ns},
                        **{(7, 'E18:%d' % n): to for to, ns in (
                            ('E18:211', (210,)), ('E18:212', (213, 214)), ('89', (215, 216)), ('E18:219', (217, 218, 220)),
                            ('E18:221', (222, 223))) for n in ns}}),
       # the last scene of Chapter I (the user's brief, 2026-12-31): Ramza, Delita and Teta alone; a far blast, one that
       # throws Ramza down, he rises and shouts, then the one that takes the bridge. Everything shakes by a pixel, the
       # scenery darker while it burns; the view climbs after it, and the burning fort follows (tools/scenes.py)
       '059': dict(snow=2, rain=0, climb=True, boxes={3: True}, until=29.1, camera_rests=26.3, leave=(29.1, 31.5, -16), flash=(29.1,),
                   blast={20.97: dict(effect=457, at=[182, -42, 71], bias=-5, frames=list(range(18, 74, 4)), end=74, over=0),
                          26.7: dict(effect=458, at=[210, -26, 70], bias=-7, frames=list(range(26, 94, 4)), end=95, over=1)},
                   quake=((14.57, 15.5), (20.97, 23.5), (26.43, 28.95)), dark=((20.8, 22.9), (26.43, 99.)),
                   gone={1: 26.85, 4: 26.85, 28: 26.85},         # (Ramza, blown out of the frame)
                   keep={(1, 'E24:%d' % n) for n in (233, 235, 237, 238, 240)} | {(4, 'E24:%d' % n) for n in (211, 212, 214, 217, 222)} |
                        {(28, 'E24:%d' % n) for n in (225, 230, 232)},
                   sub={(sheet, 'E24:%d' % n): 'E24:%d' % to for sheet, to, ns in (
                            (1, 233, (234,)), (1, 237, (236,)), (1, 240, (239,)),
                            (4, 211, (210,)), (4, 214, (213, 215, 216)), (4, 217, (218, 219, 220)), (4, 222, (221,)),
                            (28, 225, (224, 226)), (28, 230, (227, 228, 229, 231))) for n in ns}),
       # Ramza and Delita sit in the grass at sunset; both play a reed. They stand low in the frame, the box in the sky
       # above them, as on the PS1. Few pictures: sit, turn the head, bow it, reach for the grass, play
       # the sky: a big sun low behind the rocks, clouds around it, its halo twinkling (the user, 2026-12-29: « F avec le ciel en E »)
       '03b': dict(outline=dict(sky=[[-78, 3], [-56, 2], [26, 2], [58, 1.25], [90, .9]], over=dict(sun=[222, 99, 25, 64], clouds=[
                       [118, 42, 26, 2.2], [138, 45, 20, 1.6], [206, 37, 30, 2.4], [236, 41, 22, 1.8], [172, 54, 24, 1.8], [243, 60, 17, 1.6],
                       [196, 63, 15, 1.3], [108, 64, 16, 1.5], [150, 18, 34, 2.6], [232, 8, 30, 2.4], [110, -6, 26, 2.2], [190, -22, 36, 2.6]])), above=24,
                   keep={(1, 'E23:%d' % n) for n in (210, 211, 212, 216, 242, 244)} |
                        {(4, 'E23:%d' % n) for n in (219, 224, 227, 229, 235, 239)},
                   sub={(sheet, 'E23:%d' % n): 'E23:%d' % to for sheet, to, ns in (
                       (1, 212, (213, 214, 237)), (1, 216, (215,)), (1, 242, (240, 241)), (1, 244, (243,)),
                       (4, 219, (217, 218)), (4, 224, (222, 223)), (4, 227, (225, 226)),
                       (4, 229, (228, 230, 231)), (4, 235, (220, 221, 232, 233, 234)), (4, 239, (236, 238))) for n in ns}),
       # the snow of the battle, its own (48c); whoever speaks from the bridge has the box under them, and so have the short lines, the bridge in sight; the PS1 turns to the battle's
       # view once the last line is said (111-116 s), the soldiers come in before it
       '04e': dict(fights=((117.3, 168.),), rain=0, snow=2, stay=True, boxes=dict.fromkeys((0, 3, 4, 5, 6, 7, 8, 9, 10, 13, 14), False)),
       '04e@79.0': dict(sub={**{(k, '8'): '16' for k in (4, 7, 100)}, **{(k, '2'): '11' for k in (1, 4, 7)}},      # (pictures of the walk)
                        bolt=((27.6, 7, 0), (34.95, 7, 1)), flash=(28.,)),             # its first shot: Algus shoots Teta, then Golagros
       '02c': dict(outline=dict(edges=1, objects={}, tone='light')),                             # the user, 2026-12-28: « prend le C2 tel quel »
       '02a': dict(trim=dict(remove=['5.3']), outline=dict(edges=1, own=True, objects={}, tone='relief'),   # the user, 2026-12-28: « go e2 »
                   # Wiegraf into the passage behind the pillar, hidden by it (the PS1 fades him there); Delita comes from behind it
                   hide=(32, 4), walk_on={32: (-26, 0, .34)},
                   # Gustav raises his sword, leaps, charges, is run through and falls; Wiegraf's own poses, his sword
                   # drawn (manifest/scene_blades.json); Elmdor lies wounded. The poses between them are left out
                   keep={(100, 'E12:%d' % n) for n in (210, 213, 215, 219, 222, 227, 229, 231)} | {(27, 'E13:214')},
                   sub={(sheet, '%s:%d' % (bank, n)): '%s:%d' % (bank, to) for sheet, bank, to, ns in (
                       (100, 'E12', 210, (211,)), (100, 'E12', 213, (212, 214)), (100, 'E12', 215, (216, 217)),
                       (100, 'E12', 219, (218, 220)), (100, 'E12', 222, (221, 223, 224)), (100, 'E12', 227, (225, 226, 228)),
                       (100, 'E12', 229, (230,)), (32, 'E13', 217, (218,)), (32, 'E13', 221, (220,)), (32, 'E13', 223, (222,)),
                       (32, 'E13', 226, (225,)), (32, 'E13', 228, (227, 229)), (32, 'E13', 234, (233, 235))) for n in ns},
                   front=(100,),                   # as deep as Wiegraf, before him on the PS1's film
                   flash=(13.17,)),                # s: the PS1's screen lights up as the sword goes in
       # Miluda rises in two pictures, turns and walks off, spent; Delita holds his arm out over his line, then shakes his
       # head; Algus throws his arm and turns his back. The pictures between them are left out
       '033': dict(climb=True,
                   keep={(101, 'E22:%d' % n) for n in (226, 229, 231)} |
                        {(4, 'E22:%d' % n) for n in (213, 214, 238, 239, 241)} | {(7, 'E22:%d' % n) for n in (220, 222, 237, 244)},
                   sub={(sheet, 'E22:%d' % n): 'E22:%d' % to for sheet, to, ns in (
                       (101, 226, (223, 224, 225, 227)), (101, 229, (228,)), (101, 231, (230,)),
                       (4, 213, (210, 211)), (4, 241, (212,)), (4, 214, (215,)), (4, 239, (218, 219, 240)), (4, 238, (217,)),
                       (7, 244, (236,)), (7, 222, (221,))) for n in ns} |
                       {(101, 'E22:%d' % n): '11' for n in (232, 233, 234, 235)})}       # the battle's own walk: 0 byte

# A scene the PS1 opens with its camera coming down from the vault, zoomed and turning (001:
# film pictures 440-690, 8 s): the TI has no zoom, so its picture is taller, walls whole up to
# the vault, and the window comes down it, a row every `ticks` TI frames, before the first
# line (beats.inc's glide). trim: over the record's, `tops` takes out the near walls' cornice.
OPENING = {'001': dict(rows=80, ticks=3, still=16, ps1=(440, 690), trim=dict(hmax=40, tops=8.5)),
           # the mill, from the white over the whole map (free: PIC_SKY) down to its floor, and back up
           # out of sight at the end (user 2026-12-28: « démarrer au-dessus de la map »)
           '044': dict(rows=184, ticks=1, still=8, ps1=(0, 60), trim=dict(hmax=40)),
           # (on 044's frame, 5 rows lower than its own: one picture for both)
           '04c': dict(rows=184, ticks=1, still=8, ps1=(0, 60), trim=dict(hmax=40), frame=dict(y=86)),
           # Dycedarg's room, whole as the PS1 shows it, from the black above it down to the bed
           # (dx: 8 pixels right of the PS1's centre, or its right wall is cut)
           '037': dict(rows=168, dx=8, ticks=1, still=8, ps1=(0, 48), trim=dict(walls=[2, 0], hmax=40, lids=True)),
           # the residence, from the white above its roofs down to the terrace
           '039': dict(rows=208, ticks=1, still=8, ps1=(0, 38)),
           # from the evening sky down to the grass, and back up (the PS1's own moves, longer)
           '03b': dict(rows=112, ticks=1, still=16, ps1=(0, 46)),
           # from the white above the fort down to its bridge
           '04e@79.0': dict(rows=120, ticks=1, still=8, ps1=(150, 198))}


class Stage:
    def __init__(self, sid, rot=None):
        import extract
        import scenecam
        import scenecrop
        scenecrop.sc = scenecam.sc = sc
        self.part, (sid, ev) = sid, part(sid)
        self.sid, self.s = sid, sc.scene(sid)
        self.rot = view_kept(self.part) if rot is None else rot
        self.crop = scenecrop.measure(sid, self.rot)
        self.trim, self.frame = self.crop['trim'], self.crop['frame']
        cut = sc.value(sid, 'trim')                 # the record's own (001), over the measured one
        if cut and cut['view'] == self.rot:
            cut = dict(cut, **OPENING.get(sid, {}).get('trim', {}), **CUT.get(sid, {}).get('trim', {}))
            self.trim, self.frame = cut, dict(scenecrop.frame_on(sid, cut, self.rot), **OPENING.get(sid, {}).get('frame', {}))
        self.nx, self.nz, _ = scenecrop._geometry(self.s['map'])
        self.outline = {**(sc.value(sid, 'outline') or {}), **CUT.get(sid, {}).get('outline', {})} or None     # the objects ringed or taken out (035's cypress)
        p = sc.scene_picture(sid, self.rot, trim=self.trim, outline=self.outline)
        self.grey, (self.oy, self.rows), self.diag = p['grey'], p['canvas'], p['diag']
        self.K = extract.K
        self.cam = [(k['sx'], k['sy']) for k in scenecam.on_screen(sid, self.rot, self.nx, self.nz, self.oy) if 'sx' in k]
        # the PS1 camera's centre on the canvas over time, from the film's snapshots (cam:
        # g_battle_camera_integer_coords = -(x, z, y) / 4 of the script's point; [0, 0, 0]
        # before the scene sets it); empty for a film recorded before it was read
        self.ps1_cam = []
        clk = self.clock = clock(self.part)
        self.cuts = cuts(sid)
        for snap in sc.cast(sid)['cast']:
            c = snap.get('cam')
            if c and any(c) and clk(snap['f'] / T60) is not None:
                x, z, y = -4 * c[0], -4 * c[1], -4 * c[2]
                sx, sy = scenecrop.screen((x / 112 - .5, y / 112 - .5), -z / 48, self.rot, self.nx, self.nz, self.oy)
                self.ps1_cam.append((clk(snap['f'] / T60), sx, sy))
        self.yaws = [k['yaw'] for k in scenecam.keyframes(sid) if k['yaw'] is not None]
        self.track = sc.track(sid, 'ps1')
        self.tr = tracks(self.part)
        # never on the map: not an actor (an overlay the event draws). One that comes from or
        # leaves past the edge stays (035: people run in from behind the door; 003's chocobo)
        on = lambda u: 0 <= u['tile'][0] < self.nx and 0 <= u['tile'][1] < self.nz   # noqa: E731
        self.off = sorted({v[0]['sheet'] for v in self.tr.values() if not any(map(on, v))})
        self.tr = {cid: v for cid, v in self.tr.items() if any(map(on, v))}
        self.side = {}
        self.missing = {}
        self.who = persons(sid)
        over = CUT.get(sid, {}).get('until')        # the map's part of the scene ends there (059: a picture follows), its camera's moves earlier
        self.tr = {c: [s for s in v if s['t'] <= over] or v[:1] for c, v in self.tr.items()} if over else self.tr
        rest = CUT.get(sid, {}).get('camera_rests')
        self.ps1_cam = [c for c in self.ps1_cam if c[0] <= rest] if rest else self.ps1_cam
        for v in self.tr.values():                  # gone in the blast
            t = CUT.get(sid, {}).get('gone', {}).get(v[0]['sheet'])
            if t:
                v[:] = [s for s in v if s['t'] < t]
                v[-1]['end'] = t
        front = {c for c, w in self.who.items() if w['sheet'] in CUT.get(sid, {}).get('front', ())}
        self.tr = {c: [dict(s, ot=s['ot'] - 1) if c in front and 'ot' in s else s for s in v] for c, v in self.tr.items()}
        seqs = {i['id']: i['seq'] for i in ss.sheets()}
        self.tr = {cid: seen_from(self.rot, v, seqs[self.who[cid]['sheet']]) if self.who[cid]['sheet'] in seqs else v
                   for cid, v in self.tr.items()}
        for cid, v in self.tr.items():
            if self.who[cid]['sheet'] in CUT.get(sid, {}).get('rooted', ()):
                for a in v:
                    a.update({k: v[0][k] for k in ('x', 'z')})
        for v in self.tr.values():              # movements the TI plays for the PS1's: [(seconds, frame, animation), ...] each
            for move in CUT.get(sid, {}).get('play', {}).get(v[0]['sheet'], ()):
                k, n = (bisect.bisect_left([s['t'] for s in v], move[at][0]) for at in (0, -1))
                times = sorted({m[0] for m in move} | {s['t'] for s in v[k:n] if not s['between']})
                was = [next(s for s in reversed(v) if s['t'] <= t) for t in times]
                v[k:n] = [dict(s, t=t, between=False, **dict(zip(('frame', 'anim'), [m for m in move if m[0] <= t][-1][1:]))) for t, s in zip(times, was)]
        self.lines = [dict(ln, t=clk(ln['f'] / T60)) for ln in self.track['lines'] if ev is None or ln['event'] == ev]
        self.lines = [ln for ln in self.lines if ln['t'] is not None or not shot_of(self.part)]
        self.lines = [ln for ln in self.lines if ln['t'] <= over] if over else self.lines
        for v in self.tr.values():              # one who fades out on the PS1 walks on until hidden: (dx, dz, seconds)
            more = CUT.get(sid, {}).get('walk_on', {}).get(v[0]['sheet'])
            if more and more[3:]:               # ...from there on, instead of the way the PS1 shows
                v[:] = [s for s in v if s['t'] <= more[3]]
                v[-1]['end'] = v[-1]['t']
            if more and 'end' in v[-1]:
                a, n = dict(v[-1]), max(1, round(more[2] * 2))     # a sample every half second, as the recording's
                del v[-1]['end']
                v += [dict({k: x for k, x in a.items() if k != 'end'}, x=round(a['x'] + more[0] * i / n), z=round(a['z'] + more[1] * i / n),
                           t=a['end'] + more[2] * i / n) for i in range(1, n + 1)]
                v[-1]['end'] = v[-1]['t'] + .05
        self.end = max(s['t'] for v in self.tr.values() for s in v)
        # a replay that ran into its frame cap (059: 40000 frames, the scene over at 52 s)
        # leaves a last sample long after anything moved: the scene ends a second after the
        # last change (and after the last line), the tail is cut and said
        # A 'battle' entry's trace runs on into the battle: its event ends with its last line.
        # Any trace may also sit still long after the scene (the replay's cap): the scene ends a
        # second after the last change, if that is more than 20 s before the trace's end.
        sig = lambda u: tuple((k, json.dumps(v, sort_keys=True)) for k, v in sorted(u.items()) if k != 't')  # noqa: E731
        moved = [v[0]['t'] for v in self.tr.values()]
        for v in self.tr.values():
            moved += [b['t'] for a, b in zip(v, v[1:]) if sig(a) != sig(b)]
        n = len(self.lines)
        last_line = self.line_close(n - 1) if n else 0
        stop = max(max(moved), last_line) + 1
        if self.s.get('kind') == 'battle' and n and not CUT.get(sid, {}).get('fights'):
            stop = min(stop, last_line + 2)
        self.tail_cut = None
        if self.end - stop > (0 if self.s.get('kind') == 'battle' else 20):
            self.tail_cut = round(self.end - stop, 1)
            self.end = stop
            self.tr = {cid: [u for u in v if u['t'] <= self.end] or v[:1] for cid, v in self.tr.items()}
        self.runs = {cid: runs(v) for cid, v in self.tr.items()}
        self.win = None

    def speaker_of(self, ln):
        name = (ln.get('speaker') or '').lower().replace('lord ', '').strip()
        for cid, w in self.who.items():
            if name and (w['key'] or '').split('_')[0] == name.split()[0]:
                return cid
        return None

    def line_close(self, n):
        """When line n's box closes: the trace has the openings only; the recorder pressed
        every 0.5 s once a line was written out, at ~45 characters a second (00d: 24
        characters, 1.25 s to the next line; 137, 3.25 s), so 0.75 s + its text, or the
        next line's opening if sooner."""
        ln = self.lines[n]
        nxt = self.lines[n + 1]['t'] if n + 1 < len(self.lines) else self.end
        return min(nxt, ln['t'] + .75 + len(ln['text']) / 45)

    def line_at(self, t):
        cur = None
        for n, ln in enumerate(self.lines):
            if ln['t'] <= t:
                cur = n
        if cur is None:
            return None
        return self.lines[cur] if t < self.line_close(cur) else None

    def actor(self, cid, t):
        """(x, y, z, facing, frame) at t, or None when not on stage."""
        v = self.tr[cid]
        k = max((n for n, s in enumerate(v) if s['t'] <= t), default=None)
        if k is None or t - v[k]['t'] > pb.AWAY or t >= v[k].get('end', t + 1):
            return None
        a, b = v[k], v[k + 1] if k + 1 < len(v) else None
        f = (t - a['t']) / (b['t'] - a['t']) if b and b['t'] > a['t'] else 0
        if b is None or abs(b['x'] - a['x']) + abs(b['z'] - a['z']) > 56 or b['t'] - a['t'] > .6:
            f = 0
        run = next(r for r in self.runs[cid] if r[1] <= t + 1e-6 and t < r[2] + 1e-6 or r is self.runs[cid][-1])
        return (a['x'] + f * (b['x'] - a['x']) if b else a['x'], a['y'] + f * (b['y'] - a['y']) if b else a['y'],
                a['z'] + f * (b['z'] - a['z']) if b else a['z'], a['facing'], frame_at(self.who[cid], run, t), a)

    def place(self, x, y, z):
        """A point's canvas position (its feet) and depth, the shared projection."""
        import scenecrop
        t = (x / 28 - .5, z / 28 - .5)
        sx, sy = scenecrop.screen(t, -y / 12, self.rot, self.nx, self.nz, self.oy)
        u, w = scenecrop.uw((int(x // 28), int(z // 28)), self.rot, self.nx, self.nz)
        return sx, sy, int(math.floor(u)) + int(math.floor(w))

    def mirrored(self, smp):
        """Whether an actor's sprite is mirrored at a sample (seen_from; a trace recorded before
        2026-12-23 holds no mirror: the facing's quadrant alone)."""
        return smp['mir'] if 'mir' in smp else mirror(self.rot, smp['facing'])

    def near(self, a):
        """Back to front: the PS1's own order from its view (its ordering table; at one depth
        the later record first, a rider after its mount), else by depth, nearer drawn later."""
        x, y, z, _, _, smp = a
        if smp.get('same'):
            return -smp['ot'], smp['mount'] == 1, -smp['slot']
        return self.place(x, y, z)[2], smp.get('mount') == 1, -smp['slot']

    def sprite(self, cid, pid, flip):
        """The TI frame; a pose the body has no frame for (Balbanes's battle frames: his
        body is an EVTCHR bank) takes its idle pose, counted in self.missing."""
        i = self.who[cid]['sheet']
        try:
            s, err = ss.ti_frame(i, pid)
        except (KeyError, ValueError) as e:        # an unknown sheet (id 0): not drawn
            self.missing[(i, pid)] = str(e)
            return None
        if s is None:
            self.missing[(i, pid)] = err
            s, _ = ss.ti_frame(i, ss.idle_pose(i))
        return (s[:, ::-1] if flip else s) if s is not None else None

    def cam_at(self, t):
        """The PS1 camera's centre (canvas pixels) at t: the last snapshot at or before it,
        None without a recorded camera."""
        c = None
        for tc, sx, sy in self.ps1_cam:
            if tc > t + 1e-6:
                break
            c = (sx, sy)
        return c if c is not None else (self.ps1_cam[0][1:] if self.ps1_cam else None)

    def rise(self, t):
        """Rows the closing shot shows higher at t: a camera that pulls back after the last
        line (001: zoom 4096 -> 2656, tilted up to the chapel's vault) lifts the PS1's top edge
        by what it adds to its view; the TI has no zoom, its window goes up instead."""
        import scenecam
        scenecam.sc = sc
        ks = [k for k in scenecam.keyframes(self.sid) if k['zoom']]
        if len(ks) < 2 or not self.lines or ks[-1]['zoom'] >= ks[-2]['zoom'] or not self.ps1_cam:
            return 0
        close = self.line_close(len(self.lines) - 1)
        rest = [c for c in self.ps1_cam if c[0] >= close]
        moved = [b[0] for a, b in zip(rest, rest[1:]) if a[1:] != b[1:]]
        if not moved or t < moved[0]:
            return 0
        k = min(1, (t - moved[0]) * T60 / max(1, ks[-1]['frames']))
        return PS1_VIEW[1] * (ks[-2]['zoom'] / ks[-1]['zoom'] - 1) * k

    def leaves(self):
        """The PS1 camera's way out after the last line, as (start, end, rows, <0 up): a climb to
        the sky (035), a zoom out (001: rise), a way down (037). It ends where the picture has
        lost three quarters of its light, the fade the TI makes on its own after its last beat.
        None: the camera stays."""
        if CUT.get(self.sid, {}).get('leave'):
            return CUT[self.sid]['leave']
        if not self.lines or not self.ps1_cam:
            return None
        close = self.line_close(len(self.lines) - 1)
        way = [(c[0], c[2] - self.rise(c[0])) for c in self.ps1_cam if c[0] >= close]
        go = next((k for k in range(len(way) - 1) if way[k][1] != way[k + 1][1]), None)
        if go is None:
            return None
        to = next((k for k in range(go + 1, len(way) - 1) if way[k][1] == way[k + 1][1]), len(way) - 1)
        ts, ys = zip(*way[go:to + 1])
        light = self.light(np.arange(ts[0], ts[-1], .1))
        dark = next((ts[0] + .1 * k for k, v in enumerate(light) if v < light[0] / 4), ts[-1])
        rows = round((float(np.interp(dark, ts, ys)) - ys[0]) / 8) * 8
        # a camera that pulls back tilts down as it widens (001): the TI has no zoom, it climbs
        # (the user, 2026-12-25)
        rows = min(rows, -round(self.rise(ts[-1]) / 8) * 8 or rows)
        return (ts[0], dark, rows) if abs(rows) >= 16 else None

    def light(self, times):
        """The mean light of the PS1 film's pictures at the stage's times."""
        from PIL import Image
        snaps = [(self.clock(s['f'] / T60), s['i']) for s in sc.cast(self.sid)['cast']]
        ts, pics = zip(*[s for s in snaps if s[0] is not None])
        ps = sorted((sc.WORK / self.sid / 'ps1' / 'frames').glob('*.jpg'))
        return [np.asarray(Image.open(ps[min(len(ps) - 1, round(float(i)))]).convert('L')).mean()
                for i in np.interp(times, ts, pics)]

    def ps1_sees(self, t, sx, sy, view=None):
        """Whether feet at (sx, sy) on the canvas are on the PS1's screen at t: the body's
        middle (13 px above the feet) within its view around the camera's centre (PS1_VIEW,
        canvas pixels; view: another half size), True without a camera. A head peeping in at
        the screen's foot is not seen (035: three guards under the sky at 14-31 s, counted
        out of the TI's frame while the PS1 showed only the towers)."""
        c = self.cam_at(t)
        vx, vy = view or PS1_VIEW
        return c is None or (abs(sx - c[0]) <= vx and -vy <= sy - 13 - c[1] <= vy)

    def window(self, t, boxes):
        """The window's top-left: the script camera's last point, moved as little as needed
        to keep the speaker above the box; panned at most 4 px a frame."""
        import units
        fx, fy = self.frame['x'], self.frame['y']
        if len(self.cam) > 1:
            fx, fy = int(self.cam[-1][0] - 80), int(self.cam[-1][1] - 50)
        want = [fx, fy]
        ln = self.line_at(t)
        cid = self.speaker_of(ln) if ln else None
        if cid is not None and boxes.get(cid):
            x0, y0, x1, y1 = boxes[cid]
            h = box(ln)[0] + 11
            if self.side.get((ln['event'], ln['message'])):
                want[1] = max(min(want[1], y0 - h - 2), y1 - 100 + 2)
            else:
                want[1] = min(max(want[1], y1 - (100 - h) + 2), y0 - 2)
        want[0] = int(np.clip(want[0], -64, self.grey.shape[1] - 96))
        want[1] = int(np.clip(want[1], -20, self.rows - 80))
        if self.win is None:
            self.win = want
        else:
            self.win = [w + int(np.clip(v - w, -4, 4)) for w, v in zip(self.win, want)]
        del units
        return self.win

    def shot(self, t, sub=None):
        """The TI picture at t (160 x 100, greys 0-3) and what each actor measured."""
        acts, boxes = [], {}
        for cid in self.tr:
            a = self.actor(cid, t)
            if a is None:
                continue
            x, y, z, facing, frame, smp = a
            pid = pose_of(self.who[cid], frame, smp['anim'])
            shown = sub.get((self.who[cid]['sheet'], pid), pid) if sub else pid
            if shown is None:              # a part of a held composite (scenebatch.hold)
                continue
            sx, sy, dep = self.place(x, y, z)
            flip = self.mirrored(smp)
            spr = self.sprite(cid, shown, flip)
            if spr is None:
                continue
            import units
            ox, oy = int(round(sx)) - units.W // 2, int(round(sy)) - units.FOOT
            boxes[cid] = (ox, oy, ox + spr.shape[1], oy + spr.shape[0])
            acts.append(dict(cid=cid, pid=pid, shown=shown, spr=spr, ox=ox, oy=oy, dep=dep, flip=flip, near=self.near(a),
                             facing=facing, tile=(int(x // 28), int(z // 28)), sample=smp))
        wx, wy = self.window(t, boxes)
        img = np.full((100, 160), 0, np.int8)
        ya, yb, xa, xb = max(0, wy), min(self.rows, wy + 100), max(0, wx), min(self.grey.shape[1], wx + 160)
        img[ya - wy:yb - wy, xa - wx:xb - wx] = self.grey[ya:yb, xa:xb]
        K = self.K
        for a in sorted(acts, key=lambda a: a['near']):
            h, w = a['spr'].shape
            ys, xs = np.nonzero(a['spr'] >= 0)
            cy, cx = ys + a['oy'], xs + a['ox']
            inside = (cy >= 0) & (cy < self.rows) & (cx >= 0) & (cx < self.grey.shape[1])
            d = np.full(len(ys), -1)
            d[inside] = self.diag[np.clip(cy[inside] * K + K // 2, 0, self.diag.shape[0] - 1),
                                  np.clip(cx[inside] * K + K // 2, 0, self.diag.shape[1] - 1)]
            seen = d <= a['dep']
            a['visible'] = float(seen.mean()) if len(ys) else 0.
            px, py = cx - wx, cy - wy
            on = (px >= 0) & (px < 160) & (py >= 0) & (py < 100)
            a['in_frame'] = float(on.mean()) if len(ys) else 0.
            m = on & seen
            img[py[m], px[m]] = a['spr'][ys[m], xs[m]]
            a['px'], a['py'], a['on'] = px, py, on
        ln = self.line_at(t)
        under = {}
        if ln:
            h, bw, bx, nw = box(ln)

            def parts(top_):
                if top_:                           # the box at the top, its name tab under it (beats.inc)
                    return ((0, h, bx, bx + bw), (h - 1, h + 10, bx, bx + nw), (0, 31, 0, FACE_X - 1))
                return ((100 - h, 100, bx, bx + bw), (100 - h - 11, 100 - h + 1, bx, bx + nw), (69, 100, 0, FACE_X - 1))

            def covered(a, top_):
                c = np.zeros(len(a['px']), bool)
                for y0, y1, x0, x1 in parts(top_):
                    c |= (a['py'] >= y0) & (a['py'] < y1) & (a['px'] >= x0) & (a['px'] < x1)
                return c
            key = (ln['event'], ln['message'])
            if key not in self.side:               # the side that hides the fewest pixels, the speaker x4
                spk = self.speaker_of(ln)
                cost = [sum(int((covered(a, k) & a['on']).sum()) * (4 if a['cid'] == spk else 1) for a in acts)
                        for k in (0, 1)]
                self.side[key] = int(cost[1] < cost[0])
            top_ = self.side[key]
            for y0, y1, x0, x1 in parts(top_):
                img[y0:y1, x0:x1] = 0                 # the reviewed look: white frame, black box
                img[y0 + 1:y1 - 1, x0 + 1:x1 - 1] = 3
            for a in acts:
                under[a['cid']] = float((covered(a, top_) & a['on']).mean()) if len(a['on']) else 0.
        for a in acts:
            a['under'] = under.get(a['cid'], 0.)
        return img, acts, ln


# ---------------------------------------------------------------- the checks

def checks(st, bud):
    """Every cast sample: the four checks, each with its gaps grouped by actor and moment."""
    out = dict(frame=[], hidden=[], box=[], robot=[])
    sub = bud['sub']
    times = sorted({s['t'] for v in st.tr.values() for s in v})
    st.win = None
    t_prev = None
    for t in times:
        if t_prev is not None:                       # the window's pan between samples
            for k in range(1, int((t - t_prev) * FPS)):
                st.shot(t_prev + k / FPS, sub)
        t_prev = t
        img, acts, ln = st.shot(t, sub)
        for a in acts:
            who = st.who[a['cid']]['key']
            if a['in_frame'] < .9:
                out['frame'].append((t, who, round(a['in_frame'], 2)))
            if a['visible'] < .5:
                out['hidden'].append((t, who, round(a['visible'], 2)))
            if a['under'] > .25:
                out['box'].append((t, who, round(a['under'], 2)))
            smp = a['sample']
            bad = []
            if a['tile'] != tuple(smp['tile']):
                bad.append('case %s / %s' % (a['tile'], tuple(smp['tile'])))
            if smp.get('same') and smp['flip'] != a['flip']:      # seen from the PS1's own view
                bad.append('orientation')
            if a['shown'] != a['pid']:
                q = bud['poses'].get((st.who[a['cid']]['sheet'], a['pid']))
                d = q['dist'] if q and q['near'] == a['shown'] else None
                if d is None or d > NEAR:
                    bad.append('pose %s -> %s (%s px)' % (a['pid'], a['shown'], d if d is not None else '?'))
            if bad:
                out['robot'].append((t, who, ', '.join(bad)))
    return out


def grouped(gaps):
    """(who, what) runs: [who, t0, t1, worst, n]."""
    runs_ = {}
    for t, who, v in gaps:
        k = (who, v if isinstance(v, str) else None)
        r = runs_.get(k)
        if r and t - r[-1][2] <= 1.01:
            r[-1][2] = t
            r[-1][3] = min(r[-1][3], v) if not isinstance(v, str) else v
            r[-1][4] += 1
        else:
            runs_.setdefault(k, []).append([who, t, t, v, 1])
    return sorted((x for v in runs_.values() for x in v), key=lambda r: r[1])


# ---------------------------------------------------------------- the GIFs

def ti_rgb(img, scale=2):
    return np.kron(LCD[np.clip(img, 0, 3)], np.ones((scale, scale, 1), np.uint8))


def render(st, bud, out, fps=FPS, side_fps=5):
    from PIL import Image, ImageDraw
    out.mkdir(parents=True, exist_ok=True)
    st.win = None
    ti, side = [], []
    from PIL import ImageFont
    font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 11)
    frames = sorted((out.parent / 'ps1' / 'frames').glob('*.jpg'))
    n = int(st.end * fps)
    for k in range(n):
        t = k / fps
        img, acts, ln = st.shot(t, bud['sub'])
        rgb = ti_rgb(img)
        ti.append(Image.fromarray(rgb))
        if k % (fps // side_fps) == 0:
            j = min(len(frames) - 1, int(t * st.track['fps']))
            ps1 = Image.open(frames[j]).convert('RGB') if frames else Image.new('RGB', (256, 240))
            c = Image.new('RGB', (256 + 8 + 320, 240 + 14), (20, 20, 20))
            c.paste(ps1, (0, 14))
            c.paste(Image.fromarray(rgb), (264, 14 + 20))
            d = ImageDraw.Draw(c)
            d.text((2, 0), 'PS1 : le jeu rejoué', fill=(230, 230, 230), font=font)
            d.text((266, 0), 'TI : reconstruction (pilote)  %5.1f s' % t, fill=(230, 230, 230), font=font)
            if ln:
                d.text((266, 236), ('%s : %s' % (ln['speaker'], ln['text']))[:56], fill=(255, 220, 120), font=font)
            side.append(c)
    ti[0].save(out / 'ti.gif', save_all=True, append_images=ti[1:], duration=1000 // fps, loop=0, optimize=True)
    side[0].save(out / 'side.gif', save_all=True, append_images=side[1:], duration=1000 // side_fps, loop=0,
                 optimize=True)
    return out / 'ti.gif', out / 'side.gif'


def picture_bytes(st, wins):
    """The scene picture as the player would store it: its six planes over every column and row
    the window visits, ZX0-packed (sc.rip's recipe)."""
    import extract
    import scene_picture as sp
    p = sc.scene_picture(st.sid, st.rot, trim=st.trim, outline=st.outline)
    x0, x1 = min(w[0] for w in wins) // 8 * 8, max(w[0] for w in wins) + 160
    y0, y1 = min(w[1] for w in wins), max(w[1] for w in wins) + 100
    w, ya, yb = (x1 - x0 + 7) // 8 * 8, max(0, y0), min(y1, st.rows)
    pl = np.concatenate([sp.window(p['planes'], x0, y, w, around=p['around']) for y in range(ya, yb, 100)], 1)[:, :yb - ya]
    return dict(w=w, h=yb - ya, raw=pl.nbytes, packed=len(extract.zx0pack.pack(pl.tobytes())))


def pilot(sid, rot=None, gifs=True, log=print):
    t0 = time.time()
    st = Stage(sid, rot)
    log('scène %s, carte %d, vue %d (caméra du script), recadrage %s, cadre %s' % (sid, st.s['map'], st.rot, st.trim, st.frame))
    bud = budget(sid, st.who, st.tr, st.lines, st.speaker_of)
    t1 = time.time()
    wins = []
    st.win = None
    for k in range(int(st.end * FPS)):
        st.shot(k / FPS, bud['sub'])
        wins.append(tuple(st.win))
    bud['picture'] = picture_bytes(st, wins)
    bud['pan'] = (min(w[0] for w in wins), max(w[0] for w in wins), min(w[1] for w in wins), max(w[1] for w in wins))
    gaps = checks(st, bud)
    t2 = time.time()
    paths = render(st, bud, sc.WORK / sid / 'pilot') if gifs else None
    t3 = time.time()
    return st, bud, gaps, paths, dict(stage_budget=t1 - t0, checks=t2 - t1, gifs=t3 - t2)


if __name__ == '__main__':
    import sys
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    sid = args[0] if args else '00d'
    rot = int(args[1]) if len(args) > 1 else None
    st, bud, gaps, paths, secs = pilot(sid, rot, gifs='--no-gif' not in sys.argv)
    P = bud['poses']
    scene_ = [q for q in P.values() if not q['native']]
    print('poses montrées : %d (combat %d, scène %d) ; cible un quart : %d' % (
        len(P), len(P) - len(scene_), len(scene_), bud['target']))
    print('gardées : %d (dont %d par le classement), remplacées : %d' % (len(bud['kept']), bud['ranked'], len(bud['sub'])))
    print('octets de poses de scène : %d avant, %d après' % (bud['bytes_before'], bud['bytes_after']))
    print('temps couvert : %.0f %% par les poses gardées ou de combat, %.0f %% de plus à ≤ %d px' % (
        100 * bud['time_kept'] / bud['time_total'], 100 * bud['time_near'] / bud['time_total'], NEAR))
    for k in sorted(bud['kept']):
        print('  garde %s %s : %s' % (k[0], k[1], bud['why'][k]))
    for k, v in sorted(bud['sub'].items()):
        q = P[k]
        print('  remplace %s %s (%.1f s, %s o) par %s, %s px' % (k[0], k[1], q['t'], q['bytes'], v, q['dist']))
    for name, g in gaps.items():
        r = grouped(g)
        print('%s : %d écarts, %d moments' % (name, len(g), len(r)))
        for x in r[:40]:
            print('   %-10s %6.1f-%6.1f s  %s  (%d)' % tuple(x))
    print('image : fenêtre parcourue x %d..%d, y %d..%d ; %s' % (bud['pan'] + (bud['picture'],)))
    print('poses sans image TI (pose de repos à la place) :', st.missing)
    print('hors carte (ignorés) : feuilles', st.off, '; boîte en haut pour', sum(st.side.values()), 'répliques sur', len(st.side))
    print('temps de calcul :', {k: round(v, 1) for k, v in secs.items()})
    if paths:
        print('GIF :', *paths)
