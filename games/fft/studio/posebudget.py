#!/usr/bin/env python3
"""Sprites by rules (P2 of the rip-tooling review, the user 2026-12-22): which poses a chapter
ships, decided by two rules, each proposal with a confidence so the user settles the doubtful
ones only. Nothing here approves or ships: it writes Claude's proposals.

1. The frame rule, everywhere, scenes included (« on garde le début, la fin et la pose tenue,
   puis une image sur deux pour le reste »): frame_rule(). The Sprite Studio's battle
   middles (spritestudio._middles, S17) and the scene gestures below both call it.
2. Scene poses by budget (« on coupe environ les 3/4 des poses propres aux scènes », the room
   won stays margin): a pose only a chapter's scenes play, that native30 does not ship. Each
   scene gesture is scored on the replayed PS1 traces (x/studio/scenes/S/ps1/cast.json): its
   frames' time on screen, their distance to the nearest battle pose (native30, already in
   the core) and their bytes (the real LZSA1 record). A unique gesture of the speaker, started
   during their line, is always kept; the others by time x distance / bytes until about a
   quarter of the chapter's scene poses are kept. A kept gesture ships its frame-rule frames;
   every other pose is replaced by its nearest battle pose.
3. A confidence per proposal (haute, moyenne, basse) with its reason. Haute goes in a batch on
   the contact sheet; basse are the exceptions the user settles one by one.

The scene pilot (scenepilot.py, the Scene Studio) applies the same rule to one scene; the
trace readers here (actors, tracks, runs, screen_time) are the shared ones.

  posebudget.py CHAPTER [--json OUT] [--propose]   the chapter's numbers, its proposals
"""
import bisect
import json
import math
import sys
from pathlib import Path

import spritestudio as ss

T60 = 60          # cast.json's f counts 60 Hz fields
NEAR = 8          # px: a replacement this close is the same pose to a player (ss.propose)
CLOSE = 32        # px of the 416 in a 16 x 26 cell: a replacement this close reads the same
FAR = 64          # px: beyond, it is another gesture (chapter I: median 127 px to native30)
BRIEF = .5        # s: a pose shown less than this between two trace samples goes unnoticed
LONG = 2.0        # s on screen: a pose held this long and replaced far is an exception
SHARE = 4         # keep about one scene pose in four (the user, 2026-12-22)


# ---------------------------------------------------------------- 1. the frame rule

def frame_rule(seq, waits=None):
    """The frames of one animation that ship: the first, the last, the held one (the longest
    total wait) and one in two of the others (in each run between two of those, the second,
    the fourth...). Returns (kept frames in play order, {dropped: the kept frame before it}).
    An even pace (a cycle, a turn) gets the same rule: the caller flags it."""
    uniq = list(dict.fromkeys(seq))
    if len(uniq) < 3:
        return uniq, {}
    held = None
    if waits and len(set(waits)) > 1:
        tot = {}
        for p, w in zip(seq, waits):
            tot[p] = tot.get(p, 0) + w
        held = max(uniq, key=lambda p: tot[p])
    key = {uniq[0], seq[-1]} | ({held} if held is not None else set())
    kept, sub, run = [], {}, 0
    for p in uniq:
        if p in key or run % 2 == 1:
            kept.append(p)
            run = 0 if p in key else run + 1
        else:
            sub[p] = kept[-1]
            run += 1
    return kept, sub


def even(waits):
    return bool(waits) and len(set(waits)) == 1


# ---------------------------------------------------------------- the PS1 traces

RECORDS = 16      # the PS1 actor table's records (fft_decomp battle.h); past them, other data


def snapshots(sid):
    """The trace's snapshots, one key per person: an id is a record of the actor table, and a
    scene gives it to somebody else once its unit has left (035: id 4 is the thief on the
    chocobo, then Zalbag), so another sheet under an id is another person, id + 16, + 32...
    Records past the table (films recorded before 2026-12-22: Agrias read as a wizard, a
    fallen knight as a wall) and one caught being rewritten (a facing past a turn) are left out."""
    import scenestudio as sc
    first, out = {}, []
    for snap in sc.cast(sid)['cast']:
        units = []
        for u in snap['units']:
            if u['slot'] >= RECORDS or u['facing'] >= 4096:
                continue
            sheets = first.setdefault(u['id'], [])
            if u['sheet'] not in sheets:
                sheets.append(u['sheet'])
            units.append(dict(u, id=u['id'] + RECORDS * sheets.index(u['sheet'])))
        out.append(dict(snap, units=units))
    return out


def actors(sid):
    """cast id (snapshots) -> sheet, Sprite Studio person key, EVTCHR bank per animation
    (banks; bank: any of them): an event extra on a borrowed body (Balbanes on Alma's sheet)
    is the Sprite Studio's virtual sheet, a known person on one (037's Dycedarg in bed, on
    Alma's) is that person's own."""
    uses = [u for u in ss._scene_uses() if u['scenario'].lower() == sid]
    extra, banks = {}, {}
    for u in uses:
        if ss.extra(u):
            extra.setdefault((u['sheet'], u['clut_bank'], u['clut']), set()).add(u['anim'])
        if u['bank'] is not None:              # 035's Alma: 5xx from bank 14, 6xx from bank 15
            banks.setdefault(u['sheet'], {})[u['anim']] = u['bank']
    virt = {s['evt']: s['id'] for s in ss.sheets() if s.get('evt')}
    virt.update({ev: ss.person(k)['canonical'] for k, evs in ss.EVENT_POSES.items() for ev in evs})
    anims, sheet_of = {}, {}
    for snap in snapshots(sid):
        for u in snap['units']:
            anims.setdefault(u['id'], set()).add(u['anim'])
            sheet_of[u['id']] = u['sheet']
    out = {}
    for cid, an in anims.items():
        i = sheet = sheet_of[cid]
        for (s, cb, cl), ea in extra.items():
            if s == sheet and len(an & ea) * 2 > len({a for a in an if a >= 600}) and (cb, cl) in virt:
                i = virt[(cb, cl)]
        b = banks.get(sheet, {})
        out[cid] = dict(sheet=i, key=ss._owner(i), banks=b, bank=next(reversed(b.values()), None))
    return out


AWAY = .6                       # s: an actor missing from the trace longer than this has left the stage


def leaves(samples, times):
    """Marks each actor's last sample before it leaves with `end`, the first snapshot (times,
    sorted) without it. 01c: the ring of Algus's stone, gone 0.1 s later, counted for the 10 s
    until Zalbag, under the same id, came on stage."""
    for v in samples.values():
        for k, s in enumerate(v):
            after = v[k + 1]['t'] if k + 1 < len(v) else float('inf')
            n = bisect.bisect_right(times, s['t'])
            if after - s['t'] > AWAY and n < len(times) and times[n] < after:
                s['end'] = min(times[n], s['t'] + AWAY)
    return samples


def bank_of(who, anim):
    return who['banks'].get(anim, who['bank'])


def tracks(sid):
    """Per cast id, the samples in time order: t (s), x, y, z, facing, frame, anim, line."""
    out, snaps = {}, snapshots(sid)
    for snap in snaps:
        for u in snap['units']:
            out.setdefault(u['id'], []).append(dict(u, t=snap['f'] / T60, line=snap['line']))
    return leaves(out, [s['f'] / T60 for s in snaps])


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


def gesture(who, anim):
    """An EVTCHR gesture's steps [(frame, seconds)]; None for a sheet animation (its frames
    are the samples')."""
    if anim < 500 or bank_of(who, anim) is None:
        return None
    tl = ss.timeline('E%d' % bank_of(who, anim), anim - (500 if anim < 600 else 600))
    return [(st['frame'], st['wait'] / ss.TICKS) for st in tl['steps']] or None


def screen_time(sid, who=None, tr=None):
    """{(person key, pose): seconds on screen} over one scene's trace, and the runs of each
    EVTCHR gesture [(cid, gesture key, t0)]."""
    who = who or actors(sid)
    tr = tr or tracks(sid)
    tm, played = {}, []
    for cid, samples in tr.items():
        w = who[cid]

        for run in runs(samples):
            bank = bank_of(w, run[0])

            def add(f, d):
                k = (w['key'], ss.pose_id(f, bank))
                tm[k] = tm.get(k, 0) + max(0., d)
            steps = gesture(w, run[0])
            if steps:
                played.append((cid, 'E%d:%d' % (bank, run[0]), run[1]))
                at = run[1]
                for k, (f, d) in enumerate(steps):
                    d = min(d if k < len(steps) - 1 else run[2] - at, run[2] - at)
                    add(f, d)
                    at += max(0., d)
            else:
                for k, f in enumerate(run[3]):
                    add(f, (run[4][k + 1] if k + 1 < len(run[4]) else run[2]) - run[4][k])
    return tm, played


def speaker_of(who, ln):
    """The cast id of a line's speaker (its name against the person keys), or None."""
    name = (ln.get('speaker') or '').lower().replace('lord ', '').strip()
    if not name:
        return None
    for cid, w in who.items():
        if (w['key'] or '').split('_')[0] == name.split()[0]:
            return cid
    return None


def speaker_gestures(sid, who, tr, played):
    """{gesture key: line} for each speaker's longest gesture started during one of their
    lines, of a gesture only they play in the scene (the rule's « geste unique »)."""
    import scenestudio as sc
    track = sc.track(sid, 'ps1') or {}
    lines = [dict(ln, t=ln['f'] / T60) for ln in track.get('lines', [])]
    by = {}
    for cid, g, _ in played:
        by.setdefault(g, set()).add(who[cid]['key'])
    best = {}
    for n, ln in enumerate(lines):
        cid = speaker_of(who, ln)
        if cid is None:
            continue
        t0, t1 = ln['t'], lines[n + 1]['t'] if n + 1 < len(lines) else 1e9
        for c, g, at in played:
            if c == cid and t0 - .5 <= at < t1 and len(by[g]) == 1:
                d = sum(s[1] for s in gesture(who[cid], int(g.split(':')[1])) or ())
                if d > best.get(cid, (-1,))[0]:
                    best[cid] = (d, g, '%s, réplique %d' % (sid, ln['message']))
    return {g: why for _, g, why in best.values()}


# ---------------------------------------------------------------- 2. the chapter's scene poses

def chapter_poses(chapter):
    """The poses only the chapter's scenes play first (no battle animation, not native30),
    and their gestures: ({(person, pose): q}, [gesture])."""
    poses, gests = {}, []
    for p in ss.persons():
        if not p.get('opens', True):
            continue
        ch = ss.character(p['key'])
        if ch.get('fmb'):
            continue
        i = p['canonical']
        own = {}
        for q in ch['poses']:
            first = min((s['chapter'] for s in q['scenes']), default=None)
            if first == chapter and not q['combat'] and not q['native30']:
                own[q['pose']] = dict(person=p['key'], sheet=i, pose=q['pose'], bytes=q['bytes'],
                                      err=q['err'], verdict=q['verdict'], t=0., gestures=[])
        if not own:
            continue
        nat = [str(f) for f in ss.native_frames(i)]
        keys, d = ss.distances(i, list(own) + nat)
        idx = {k: n for n, k in enumerate(keys)}
        for pid, q in own.items():
            row = [(int(d[idx[pid], idx[n]]), n) for n in nat if n in idx] if pid in idx else []
            q['dist'], q['near'] = min(row) if row else (None, None)
            poses[(p['key'], pid)] = q
        for a in ch['anims']:
            if a['actions'] or not a['facings']:
                continue
            st = [s for s in a['facings'][0]['steps'] if s.get('pose')]
            seq = [s['pose'] for s in st]
            if not any(x in own for x in seq):
                continue
            g = dict(person=p['key'], sheet=i, key=a['key'], seq=seq, waits=[s['wait'] for s in st],
                     scenes=sorted({u['scenario'].lower() for u in a['scenes']}))
            g['kept'], g['sub'] = frame_rule(seq, g['waits'])
            gests.append(g)
            for x in set(seq):
                if x in own:
                    own[x]['gestures'].append(a['key'])
    return poses, gests


def chapter_scenes(chapter):
    import scenestudio as sc
    return [x['scene'] for x in sc.catalogue() if x['chapter'] == chapter]


def budget(chapter):
    """The proposals: [dict(person, pose, value kept|dropped, substitute, confidence, why, t,
    dist, bytes)] and the numbers."""
    import scenestudio as sc
    poses, gests = chapter_poses(chapter)
    speak, traced = {}, []
    for sid in chapter_scenes(chapter):
        if not sc.cast(sid)['cast']:
            continue
        traced.append(sid)
        who, tr = actors(sid), tracks(sid)
        tm, played = screen_time(sid, who, tr)
        for (key, pid), t in tm.items():
            if (key, pid) in poses:
                poses[(key, pid)]['t'] += t
        for g, why in speaker_gestures(sid, who, tr, played).items():
            speak.setdefault(g, why)
    for g in gests:                                # a gesture between two samples: its own waits, < BRIEF
        for x, w in zip(g['seq'], g['waits']):
            q = poses.get((g['person'], x))
            if q is not None and not q['t']:
                q['brief'] = True
                q['est'] = q.get('est', 0) + w / ss.TICKS
    for q in poses.values():
        if q.get('brief'):
            q['t'] = min(q.pop('est', 0), BRIEF)
    target = math.ceil(len(poses) / SHARE)
    gk = lambda g: (g['person'], g['key'])                       # noqa: E731
    ship = lambda g: [x for x in g['kept'] if (g['person'], x) in poses]   # noqa: E731

    def score(g):
        fr = ship(g)
        b = sum(poses[(g['person'], x)]['bytes'] or 0 for x in fr)
        return sum(poses[(g['person'], x)]['t'] * min(poses[(g['person'], x)]['dist'] or 64, 64)
                   for x in fr) / max(b, 1)
    chosen, why, order = {}, {}, []
    for g in gests:
        if g['key'] in speak and ship(g):
            chosen[gk(g)] = g
            why[gk(g)] = ('haute', 'geste unique de %s pendant sa réplique (%s)' % (g['person'], speak[g['key']]))
    kept = {(g['person'], x) for g in chosen.values() for x in ship(g)}
    rest = sorted((g for g in gests if gk(g) not in chosen and ship(g)), key=score, reverse=True)
    for g in rest:
        fr = [x for x in ship(g) if (g['person'], x) not in kept]
        far = [x for x in fr if (poses[(g['person'], x)]['dist'] or 99) > NEAR and poses[(g['person'], x)]['bytes']]
        if not far or len(kept) + len(fr) > target:
            continue
        chosen[gk(g)] = g
        order.append(gk(g))
        kept |= {(g['person'], x) for x in fr}
    edge = set(order[-max(1, len(order) // 4):]) if order else set()     # the last picks: near the cut line
    for k in order:
        g = chosen[k]
        why[k] = ('moyenne' if k in edge else 'haute',
                  'geste %s : %.1f s à l\'écran, %s px de la pose de combat la plus proche%s' % (
                      g['key'], sum(poses[(g['person'], x)]['t'] for x in ship(g)),
                      max(poses[(g['person'], x)]['dist'] or 0 for x in ship(g)),
                      ', près de la ligne de coupe' if k in edge else ''))
    cut = {gk(g) for g in rest if gk(g) not in chosen}
    best_cut = set(sorted(cut, key=lambda k: -score(next(g for g in rest if gk(g) == k)))[:max(1, len(order) // 4)]) if cut else set()
    out = []
    for (key, pid), q in sorted(poses.items(), key=lambda kv: (kv[0][0], ss._order(kv[0][1]))):
        base = dict(person=key, pose=pid, t=round(q['t'], 2), brief=bool(q.get('brief')), dist=q['dist'],
                    bytes=q['bytes'], gestures=q['gestures'])
        if q['bytes'] is None:
            out.append(dict(base, value='dropped', substitute=None, confidence='haute',
                            why='pas d\'image TI : %s' % q['err']))
            continue
        if (key, pid) in kept:
            g = next(chosen[(key, a)] for a in q['gestures'] if (key, a) in chosen and pid in chosen[(key, a)]['kept'])
            c, w = why[gk(g)]
            if even(g['waits']) and len(set(g['seq'])) > 2:
                c, w = 'moyenne', w + ' ; rythme régulier (cycle ou tour) : une image sur deux le rend saccadé'
            out.append(dict(base, value='kept', substitute=None, confidence=c, why=w))
            continue
        g = next((chosen[(key, a)] for a in q['gestures'] if (key, a) in chosen and pid in chosen[(key, a)]['sub']), None)
        if g is not None:                       # a kept gesture's middle frame (the frame rule)
            sub = g['sub'][pid]
            dd = _dist(q['sheet'], pid, sub)
            c = 'haute' if dd <= FAR or q['t'] < BRIEF else 'moyenne'
            out.append(dict(base, value='dropped', substitute=sub, confidence=c, dist=dd,
                            why='image du milieu du geste %s : %s la remplace (%d px ; début, fin, tenue et une '
                                'image sur deux gardés)' % (g['key'], sub, dd)))
            continue
        c, w = replaced(q, any((key, a) in best_cut for a in q['gestures']))
        out.append(dict(base, value='dropped', substitute=q['near'], confidence=c, why=w))
    by_sheet = {}
    for (key, pid), q in poses.items():
        by_sheet.setdefault(q['sheet'], [[], []])[0].append(pid)
        if (key, pid) in kept:
            by_sheet[q['sheet']][1].append(pid)
    nums = dict(chapter=chapter, scenes=len(chapter_scenes(chapter)), traced=len(traced), poses=len(poses),
                target=target, kept=len(kept), replaced=len(poses) - len(kept),
                bytes_before=sum(ss.set_cost(i, a) for i, (a, _) in by_sheet.items()),
                bytes_after=sum(ss.set_cost(i, b) for i, (_, b) in by_sheet.items()),
                gestures=len(gests), gestures_kept=len(chosen), speaker=sum(1 for k in chosen if k[1] in speak),
                confidence={c: sum(1 for x in out if x['confidence'] == c) for c in ('haute', 'moyenne', 'basse')},
                brief=sum(1 for q in poses.values() if q.get('brief')))
    return out, nums


def replaced(q, near_cut=False):
    """The confidence of replacing a scene pose by its nearest battle pose, and why."""
    d, t, n = q['dist'], q['t'], q['near']
    seen = ('brève (moins de %.1f s, entre deux relevés de la trace)' % BRIEF if q.get('brief') else
            '%.1f s à l\'écran' % t)
    if d is None:
        return 'basse', 'aucune pose de combat à comparer'
    if d <= NEAR:
        return 'haute', 'indiscernable de la pose de combat %s (%d px)' % (n, d)
    if d > FAR and t >= LONG:
        return 'basse', '%s, et la pose de combat %s en diffère de %d px' % (seen, n, d)
    if near_cut:
        return 'moyenne', 'geste juste sous la ligne de coupe ; pose de combat %s à %d px, %s' % (n, d, seen)
    if d <= CLOSE or t < BRIEF:
        return 'haute', 'pose de combat %s à %d px, %s' % (n, d, seen)
    return 'moyenne', 'pose de combat %s à %d px, %s' % (n, d, seen)


def _dist(i, a, b):
    keys, d = ss.distances(i, [a, b])
    return int(d[0, 1]) if len(keys) == 2 else 99


def propose(proposals):
    """Claude's proposals into the Sprite Studio records (never over an approved verdict)."""
    n = 0
    for x in proposals:
        v = (ss.record(x['person'])['poses'].get(x['pose']) or {}).get('verdict')
        if v and v.get('state') == 'approved':
            continue
        ss.decide(x['person'], x['pose'], x['value'], by='claude', substitute=x['substitute'],
                  note='[%s] %s' % (x['confidence'], x['why']), confidence=x['confidence'])
        n += 1
    return n


def main(argv):
    import argparse
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('chapter', type=int)
    ap.add_argument('--json')
    ap.add_argument('--propose', action='store_true')
    a = ap.parse_args(argv)
    out, nums = budget(a.chapter)
    if a.json:
        Path(a.json).write_text(json.dumps(dict(numbers=nums, proposals=out), indent=1, ensure_ascii=False) + '\n')
    print(json.dumps(nums, ensure_ascii=False))
    if a.propose:
        print('proposals written:', propose(out))


if __name__ == '__main__':
    main(sys.argv[1:])
