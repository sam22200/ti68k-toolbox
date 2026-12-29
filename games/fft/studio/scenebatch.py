#!/usr/bin/env python3
"""The scene placement extractor (M2b) and the PS1/TI comparison robot (M4), on the real scene
player, for every scene of a chapter that has a PS1 trace (P4 of the rip-tooling review, the
user 2026-12-22). Nothing here approves, ships or writes a Studio record: it writes Claude's
proposals and the numbers under x/studio/scenes/placement/.

Per scene:
- the view: the script camera's rule (scenepilot.view_of_camera); one that differs from the
  record's view in force is a proposal, with its proof (the camera's yaws and a picture: PS1 |
  TI in the record's view | TI in the rule's view);
- the placement: scenepilot.Stage (the shared projection, the chapel's mirroring, the default
  crop), the poses replaced by the chapter's budget (posebudget.budget: one implementation,
  the Sprite Studio's), fed to the real player as a B0 set (scenepilot_ti.build) and played
  (fftscn_pc; the 68000 under ti-cycles: cycles, PC = TI checksums);
- the robot: scenepilot_ti.compare (the player's own trace against the pilot's and the PS1's)
  and scenepilot.checks (in frame, hidden, under the box, tile / facing / pose against the PS1);
- a confidence (haute, moyenne, basse) and the points to settle by hand. Haute scenes are the
  batch the user reviews on a sample (the decision journal's batch approval, studio/batch.py,
  takes them: not built here).

The records are read from a copy (RECORDS), never from or into the Studio server's tree.

  scenebatch.py [CHAPTER] [--records DIR] [--scenes S,S] [--no-cycles] [--all-groups]
(a scene S or one event of it, 003@6; --all-groups: glued bodies not approved yet, to review)
"""
import json
import shutil
import sys
import time
from pathlib import Path

import numpy as np

import scenestudio as sc
import spritestudio as ss
from lookposes import SEEN, allowed, swapped
import scenepilot as sp
import scenepilot_ti as spt

SERVER = Path(__file__).resolve().parents[4] / 'fft-studio-server/games/fft/manifest/scenes'
OUT = sc.WORK / 'placement'
PEAK = 418000                  # a scene frame's ceiling (the user, 2026-12-22: 00d's box under 418k,
                               # the accepted combat-effect peak); the shipped chapel's is 473610
BUDGET = 360000
MARGIN = 96                    # a yaw this close (1/4096 turns) to a view's boundary: an unsure view


def records(src=SERVER):
    """A read-only copy of the Studio's scene records (the server's tree is never written)."""
    dst = OUT / 'records'
    shutil.rmtree(dst, ignore_errors=True)
    dst.mkdir(parents=True)
    for f in sorted(Path(src).glob('*.json')):
        shutil.copy2(f, dst / f.name)
    sc.RECORDS = dst
    return dst


def view_proof(sid, st=None):
    """The view the script camera holds while the lines are read: each line's dwell goes to the
    yaw of the last camera move issued before it opened (scenecam.keyframes' `after`: the
    message last opened before the move). A keyframe's `frames` is its move's length, not how
    long it is held (the chapel turns 3074 -> 4656 after its dialogue: by frames, view 1; by
    the lines, view 2, the shipped one). No line: the moves' lengths. A yaw on a view's
    boundary (an axis-aligned camera, under MARGIN) votes only when nothing else does.
    Returns (view, votes {view: seconds}, margin of the view's yaws, yaws)."""
    import scenecam
    scenecam.sc = sc
    ks = [k for k in scenecam.keyframes(sid) if k['yaw'] is not None]
    if not ks:
        return None, {}, None, []
    st = st or sp.Stage(sid)
    order = {(ln.get('event'), ln['message']): n for n, ln in enumerate(st.lines)}
    margin = lambda y: abs(512 - (y - 512) % 1024)          # noqa: E731
    weight = []                                               # (yaw, seconds)
    for n, ln in enumerate(st.lines):
        before = [k for k in ks if k['after'] is None or order.get(tuple(k['after']), 10 ** 6) < n]
        if before:
            weight.append((before[-1]['yaw'], st.line_close(n) - ln['t']))
    if not weight:
        weight = [(k['yaw'], max(1, k['frames'])) for k in ks]
    sure = [w for w in weight if margin(w[0]) >= MARGIN] or weight
    votes = {}
    for y, sec in sure:
        r = sp.ps1_rot(y)
        votes[r] = round(votes.get(r, 0) + sec, 2)
    best = max(votes, key=votes.get)
    return best, votes, min(margin(y) for y, _ in sure if sp.ps1_rot(y) == best), sorted({k['yaw'] for k in ks})


def chapter_sub(chapter):
    """posebudget's chapter proposals: {(person, pose): (substitute, distance, confidence)} for
    the dropped poses, and the chapter's numbers."""
    import posebudget
    cache = OUT / ('posebudget-%d.json' % chapter)          # minutes: kept while its inputs stand
    # its inputs: the traces, the rule, the converter (LZSA1 bytes, distances: spritestudio,
    # units) and the Sprite Studio's records (looks, verdicts)
    key = [str(p.stat().st_mtime_ns) for p in sorted(sc.WORK.glob('*/ps1/cast.json'))] + \
        [str(p.stat().st_mtime_ns) for p in (Path(posebudget.__file__), Path(ss.__file__),
                                              sc.FFT / 'tools/units.py')] + \
        [str(p.stat().st_mtime_ns) for p in sorted((sc.FFT / 'manifest/sprites').glob('*.json'))]
    if cache.exists() and json.loads(cache.read_text())['key'] == key:
        props, nums = json.loads(cache.read_text())['value']
    else:
        props, nums = posebudget.budget(chapter)
        cache.write_text(json.dumps(dict(key=key, value=[props, nums]), default=str))
    sub = {(p['person'], p['pose']): (p['substitute'], p['dist'], p['confidence'])
           for p in props if p['value'] == 'dropped'}
    return sub, props, nums


def scene_bud(st, csub):
    """The pilot's budget shape from the chapter's: sub {(sheet, pose): substitute} for this
    scene's persons, poses {(sheet, pose): near, dist} for scenepilot.checks."""
    sub, poses = {}, {}
    for cid, w in st.who.items():
        ok = allowed(w['sheet'])                 # what the user approved is drawn, whatever the budget says
        for (key, pid), (s, d, c) in csub.items():
            if key == w['key'] and pid not in ok:
                k = (w['sheet'], pid)
                if s is not None:
                    sub[k] = s
                poses[k] = dict(near=s, dist=d, confidence=c)
        for pid, s in swapped(w['sheet']).items():         # the user's own replacement, over the budget's
            sub[(w['sheet'], pid)] = s
            poses.setdefault((w['sheet'], pid), dict(near=s, dist=None, confidence='haute'))
    return dict(sub=sub, poses=poses)


def hold(st, bud):
    """No event pose the user has not seen (SEEN): each one this scene would draw is replaced by
    its nearest battle pose, or left out for a body that has none (035: Teta over the rider's
    shoulder, her sheet is that one pose). {'person sheet:pose': (what is drawn, px)}."""
    seen = json.loads(SEEN.read_text())
    bud.setdefault('groups', set(seen.get('groups', ())))      # glued bodies' pictures, by id (scenegroups.pic_id)
    held = {}
    for cid, w in st.who.items():
        i, played = w['sheet'], set()
        for run in st.runs.get(cid, ()):
            frames = [f for f, _ in sp.gesture(w, run[0]) or ()] + run[3]
            played |= {sp.pose_of(w, f, run[0]) for f in frames}
        nat = [str(f) for f in ss.native_frames(i)]
        shown = {p: str(bud['sub'].get((i, p), p)) for p in played}
        if not nat:                        # its other frames are drawn as its idle pose, an event's
            shown = {p: q if q.startswith('E') else ss.idle_pose(i) for p, q in shown.items()}
        ok = allowed(i)
        new = {p for p, q in shown.items() if q.startswith('E') and q not in ok}
        if not new:
            continue
        keys, d = ss.distances(i, sorted(new) + nat)
        idx = {k: n for n, k in enumerate(keys)}
        for p in sorted(new):
            near = min(((int(d[idx[p], idx[n]]), n) for n in nat if n in idx), default=(None, None)) \
                if p in idx else (None, ss.idle_pose(i) if nat else None)
            bud['sub'][(i, p)] = near[1]
            bud['poses'][(i, p)] = dict(near=near[1], dist=near[0], confidence='basse')
            held['%s %d:%s' % (w['key'], i, p)] = (near[1], near[0])
    return held


def proof_png(sid, st, rec_view, path):
    """PS1 | TI in the record's view | TI in the rule's view, each TI at the default crop."""
    from PIL import Image, ImageDraw, ImageFont
    import scenecrop
    font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 11)
    frames = sorted((sc.WORK / sid / 'ps1' / 'frames').glob('*.jpg'))
    first = st.lines[0]['t'] if st.lines else st.end / 2
    ps1 = Image.open(frames[min(len(frames) - 1, int(first * st.track['fps']))]).convert('RGB') \
        if frames else Image.new('RGB', (256, 240))
    panels = [(ps1, 'PS1 (%.0f s)' % first)]
    for rot, name in ((rec_view, 'fiche : vue %s' % rec_view), (st.rot, 'caméra : vue %d' % st.rot)):
        if rot is None:
            continue
        c = scenecrop.measure(sid, rot)
        p = sc.scene_picture(sid, rot, trim=c['trim'])
        fr = c['frame']
        # the map in the source's colours (the reconstruction, unlit): the PS1 frame's own
        # colours, so the eye matches landmarks across the views
        rgb = p['rgb']
        g = np.full((100, 160, 3), 255, np.uint8)
        ya, xa = max(0, fr['y']), max(0, fr['x'])
        part = rgb[ya:fr['y'] + 100, xa:fr['x'] + 160]
        g[ya - fr['y']:ya - fr['y'] + part.shape[0], xa - fr['x']:xa - fr['x'] + part.shape[1]] = part
        panels.append((Image.fromarray(np.kron(g, np.ones((2, 2, 1), np.uint8))), name + ' (reconstruction)'))
    W = sum(im.width for im, _ in panels) + 8 * (len(panels) - 1)
    out = Image.new('RGB', (W, 254), (20, 20, 20))
    x = 0
    d = ImageDraw.Draw(out)
    for im, name in panels:
        out.paste(im, (x, 14))
        d.text((x + 2, 0), name, fill=(230, 230, 230), font=font)
        x += im.width + 8
    out.save(path)
    return path


HIDES = .25                    # an object over this share of an actor hides it (the box's rule)
BROKEN = .6                    # an object the crop leaves under this share of its pixels is broken


def object_proposals(st, bud):
    """Objects (Détourage's P/S/C/V/D/M/L/T) to take out or to ring, Claude's proposals:
    « retirer » an object that hides an actor (over HIDES of its pixels, at a PS1 sample) or
    that the crop breaks (under BROKEN of its pixels left against the uncut view); « rehausser »
    (a ring, Détourage's style) a main object (P) the crop breaks, rather than taking it out.
    A main object hiding an actor is a point for the user (basse): it is often the scene's
    furniture (00d's bed)."""
    p = sc.scene_picture(st.sid, st.rot, trim=st.trim, outline=st.outline)
    labels, objs = p['found'][:2]
    decided = (st.outline or {}).get('objects', {})       # ringed or taken out: nothing to propose
    K = st.K
    hides = {}
    st.win = None
    for t in sorted({smp['t'] for v in st.tr.values() for smp in v}):
        img, acts, ln = st.shot(t, bud['sub'])
        wx, wy = st.win
        for a in acts:
            cy, cx = a['py'] + wy, a['px'] + wx
            ok = (cy >= 0) & (cy < st.rows) & (cx >= 0) & (cx < labels.shape[1])
            cy, cx = cy[ok], cx[ok]
            if not len(cy):
                continue
            d = st.diag[np.clip(cy * K + K // 2, 0, st.diag.shape[0] - 1), np.clip(cx * K + K // 2, 0, st.diag.shape[1] - 1)]
            hid = d > a['dep']
            for k in set(labels[cy[hid], cx[hid]].tolist()) - {-1}:
                share = float((labels[cy[hid], cx[hid]] == k).sum()) / len(cy)
                if share > HIDES:
                    who = st.who[a['cid']]['key'] or 'id%d' % a['cid']
                    h = hides.setdefault(k, {})
                    h[who] = max(h.get(who, 0), round(share, 2))
    base = sc.scene_picture(st.sid, st.rot, trim=dict(view=st.rot))       # the uncut view, same objects found
    bl, bo = base['found'][:2]
    full = {o['key']: int((bl == k).sum()) for k, o in enumerate(bo)}
    out = []
    for k, o in enumerate(objs):
        if o['key'] in decided:
            continue
        name, cat = o.get('name') or o['key'], (o.get('name') or '?')[0]
        left = int((labels == k).sum())
        broken = full.get(o['key']) and left < BROKEN * full[o['key']]
        if k in hides:
            who = ', '.join('%s %d %%' % (w, 100 * v) for w, v in sorted(hides[k].items()))
            out.append(dict(key=o['key'], name=name, action='retirer', why='cache %s' % who,
                            confidence='basse' if cat == 'P' else 'moyenne'))
        elif broken:
            out.append(dict(key=o['key'], name=name, action='rehausser' if cat == 'P' else 'retirer',
                            why='le recadrage n\'en laisse que %d %%' % (100 * left // full[o['key']]),
                            confidence='moyenne'))
    return out


def confidence(r):
    """haute, moyenne or basse, and the points to settle by hand."""
    low, mid = [], []
    if not r['played']:
        low.append('le lecteur ne finit pas la scène')
    if r.get('pc_ti_same') is False:
        low.append('écrans PC et 68000 différents')
    if r['compare']['stats']['missing'] or r['compare']['stats']['extra']:
        low.append('acteurs manquants ou en trop sur le lecteur')
    if r['view']['margin'] is not None and r['view']['margin'] < MARGIN:
        low.append('caméra à %d de la limite entre deux vues' % r['view']['margin'])
    if r['unsupported']:
        low.append('corps que B0 ne dessine pas (monstre large ou feuille inconnue) : %s' % ', '.join(
            '%s (feuille %s)' % (u['key'] or 'id' + c, u['sheet']) for c, u in sorted(r['unsupported'].items())))
    v = r['view']['votes']
    if len(v) > 1 and sorted(v.values())[-2] > .2 * sum(v.values()):
        mid.append('la caméra tourne pendant les répliques : %s' % ', '.join('vue %s %.0f s' % (k, x) for k, x in sorted(v.items())))
    if r['view'].get('shipped') and r['view']['rule'] != r['view']['record']:
        mid.append('la fiche est livrée en vue %s : la règle (%s) ne la remplace pas' % (r['view']['record'], r['view']['rule']))
    if r.get('tail_cut'):
        mid.append('la reconstruction PS1 reste figée %.0f s après la dernière réplique (plafond du rejeu) : fin coupée' % r['tail_cut'])
    if r['view']['rule'] is None:
        low.append('aucun angle de caméra dans la trace')
    if r['checks']['hidden']:
        mid.append('acteur caché par le décor (%d moments)%s' % (r['checks']['hidden'], ' : objets proposés' if r['objects'] else ''))
    for o in r['objects']:
        mid.append('objet %s %s : %s (%s)' % (o['name'], o['action'], o['why'], o['confidence']))
    if r['battle_map']:
        mid.append('carte de combat %d : le rendu de la carte ripée (%s), pas la recette des scènes' % (r['map'], r['battle_map']))
    # in frame: on the calculator's own screen (its windows), not the pilot's
    out = sum(1 for m in r['compare']['moments'] if m[3] == 'hors cadre')
    if out:
        low.append('acteur hors cadre sur la TI (%d moments)' % out)
    if r['view']['proposal']:
        mid.append('vue %s proposée au lieu de %s (preuve %s)' % (r['view']['rule'], r['view']['record'],
                                                               Path(r['view']['proof']).name))
    if r['compare']['box_hides']:
        mid.append('la boîte cache > 25 %% d\'un acteur : %d cas' % len(r['compare']['box_hides']))
    if r['cycles'] and r['cycles']['render']['max'] > PEAK:
        mid.append('pic de rendu %d > %d (image %d)' % (r['cycles']['render']['max'], PEAK, r['cycles']['render']['at']))
    if r['checks']['robot']:
        mid.append('écarts PS1/TI (case, orientation, pose > 8 px) : %d moments' % r['checks']['robot'])
    if r['poses_held']:
        mid.append("poses d'événement en attente de l'OK (pose de combat à la place) : %s" % ', '.join(r['poses_held']))
    if r['no_frame']:
        mid.append('poses sans image TI (pose de repos) : %s' % ', '.join(sorted(r['no_frame'])))
    if r['portraits_missing']:
        mid.append('portraits manquants : %s' % ', '.join(r['portraits_missing']))
    return ('basse' if low else 'moyenne' if mid else 'haute'), low + mid


def run_scene(sid, csub, cycles=True, log=print, groups=None):
    """groups='all': glued bodies' pictures the user has not approved yet are drawn too (a film
    to approve them from); None: only those of manifest/scene_poses.json."""
    t0 = time.time()
    whole, event = sp.part(sid)
    st = sp.Stage(sid)
    # a part keeps the view the PS1 holds in it (scenepilot.view_kept), the record's is the whole's
    rule, votes, margin, yaws = view_proof(sid, st) if event is None else (None, {}, None, [])
    rec = sc.value(whole, 'view') if event is None and (sc.RECORDS / ('%s.json' % whole)).exists() else None
    bud = scene_bud(st, csub)
    if groups:
        bud['groups'] = groups
    held = hold(st, bud)
    info = spt.build(sid, st=st, bud=bud, log=lambda *a: None)
    px, err, keys = spt.play(sid, log=lambda *a: None)
    played = 'scene done' in err
    m = spt.measure(sid, log=lambda *a: None) if cycles and played else None
    st.win = None
    c = spt.compare(sid, st=st, bud=bud, log=lambda *a: None)
    st.win = None
    g = sp.checks(st, bud)
    objs = object_proposals(st, bud)
    battle = None
    if (sc.FFT / ('manifest/maps/%03d.json' % st.s['map'])).exists():
        battle = 'fiche de carte %03d' % st.s['map']
    proof = None
    shipped = rec is not None and (sc.record(whole)['decisions'].get('view') or {}).get('author') == 'shipped'
    if rule is not None and rec is not None and rule != rec and not shipped:
        proof = str(proof_png(sid, st, rec, OUT / ('%s-vue.png' % sid)))
    r = dict(scene=sid, map=st.s['map'], name=st.s.get('name'), seconds_ps1=c['ps1_seconds'],
             seconds_ti=c['ti_seconds'], played=played,
             unsupported=info.get('unsupported', {}),
             view=dict(rule=rule, record=rec, votes=votes, margin=margin, yaws=yaws, shipped=shipped,
                       proposal=bool(proof), proof=proof),
             tail_cut=st.tail_cut, crop=dict(trim=st.trim, frame=st.frame), off_map=st.off, objects=objs, battle_map=battle,
             actors=len(st.tr), lines=len(st.lines), beats=info['beats'],
             bytes=dict(info['bytes'], pack_added=info['pack_added']), new_frames=info['new_frames'],
             poses_held=held, groups=info['groups'], groups_left_out=info['groups_left_out'],
             portraits_missing=info['portraits_missing'], no_frame=info['no_frame'],
             compare={k: c[k] for k in ('stats', 'moments', 'box_hides', 'box_top_wanted', 'window_rows', 'late_max')},
             checks={k: len(sp.grouped(v)) for k, v in g.items()},
             checks_moments={k: [[w, round(a, 1), round(b, 1), str(v), n] for w, a, b, v, n in sp.grouped(v)]
                             for k, v in g.items()},
             cycles=dict(render=m['render'], update=m['update'], frame_peak=m['frame_peak'],
                         frame_avg=m['frame_avg']) if m else None,
             pc_ti_same=m['pc_ti_same'] if m else None, compute_s=round(time.time() - t0, 1))
    r['confidence'], r['points'] = confidence(r)
    (OUT / ('%s.json' % sid)).write_text(json.dumps(r, indent=1, default=str) + '\n')
    log('%s : %s, vue règle %s fiche %s, %.0f/%.0f s, pic %s, %s' % (
        sid, r['confidence'], rule, rec, r['seconds_ti'], r['seconds_ps1'],
        m['render']['max'] if m else '-', '; '.join(r['points'][:3])))
    return r


def chapter(ch=1, scenes=None, cycles=True, src=SERVER, log=print, groups=None):
    t0 = time.time()
    OUT.mkdir(parents=True, exist_ok=True)
    records(src)
    csub, props, nums = chapter_sub(ch)
    t1 = time.time()
    # a 'battle' entry is a battle: its lines run during the fight, played by the battle
    # engine's map scenes (mapbeats), not by the scene player: counted, not placed here
    battles = [x['scene'] for x in sc.catalogue() if x['chapter'] == ch and x['kind'] == 'battle']
    sids = scenes or [s for s in spt_chapter_scenes(ch) if s not in battles and sc.cast(s)['cast']]
    res, failed = [], {}
    for sid in sids:
        try:
            res.append(run_scene(sid, csub, cycles, log, groups))
        except Exception as e:                    # one scene's failure is a point, not the batch's end
            import traceback
            failed[sid] = '%s: %s' % (type(e).__name__, e)
            (OUT / ('%s.error' % sid)).write_text(traceback.format_exc())
            log('%s : ÉCHEC %s' % (sid, failed[sid]))
    by = lambda c: [r['scene'] for r in res if r['confidence'] == c]      # noqa: E731
    summary = dict(chapter=ch, scenes=len(spt_chapter_scenes(ch)), battles=battles, traced=len(sids), run=len(res),
                   failed=failed,
                   poses=nums, confidence={c: by(c) for c in ('haute', 'moyenne', 'basse')},
                   view_proposals={r['scene']: [r['view']['record'], r['view']['rule']] for r in res if r['view']['proposal']},
                   checks={k: sum(r['checks'][k] for r in res) for k in ('frame', 'hidden', 'box', 'robot')},
                   player={k: sum(r['compare']['stats'].get(k, 0) for r in res)
                           for k in ('samples', 'frame', 'position', 'pose', 'flip', 'drawn', 'missing', 'extra', 'transition')},
                   box_hides=sum(len(r['compare']['box_hides']) for r in res),
                   over_budget=[r['scene'] for r in res if r['cycles'] and r['cycles']['render']['max'] > BUDGET],
                   over_peak=[r['scene'] for r in res if r['cycles'] and r['cycles']['render']['max'] > PEAK],
                   pack_added=sum(r['bytes']['pack_added'] for r in res),
                   points={r['scene']: r['points'] for r in res},
                   seconds=dict(budget=round(t1 - t0, 1), scenes=round(time.time() - t1, 1)))
    (OUT / ('chapter-%d.json' % ch)).write_text(json.dumps(summary, indent=1, default=str) + '\n')
    log('chapitre %d : %d scènes jouées (%d échecs) en %.0f s ; haute %d, moyenne %d, basse %d'
        % (ch, len(res), len(failed), time.time() - t0, len(by('haute')), len(by('moyenne')), len(by('basse'))))
    return summary


def spt_chapter_scenes(ch):
    return [x['scene'] for x in sc.catalogue() if x['chapter'] == ch]


if __name__ == '__main__':
    args = sys.argv[1:]
    ch = int(args[0]) if args and args[0].isdigit() else 1
    src = Path(args[args.index('--records') + 1]) if '--records' in args else SERVER
    scenes = args[args.index('--scenes') + 1].split(',') if '--scenes' in args else None
    chapter(ch, scenes, '--no-cycles' not in args, src, groups='all' if '--all-groups' in args else None)
