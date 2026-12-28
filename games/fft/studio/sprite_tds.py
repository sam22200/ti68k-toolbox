"""The Sprite Studio on the 3DS (S3, SPRITE_STUDIO.md): what the PC pushes to the console's
"Studio sprites" (tools/ti3ds/src/studio_spr.inc) and what it takes back.

Pushed under studio/spr/ through the console's HTTP API (tds.req, `PUT /fs/...`), only what
changed (an index.txt of shas per folder):
  list.txt        one character a line, TAB-separated: key, name, chapters, body family,
                  kept, dropped, approved verdicts, look state ('-' none), open notes
  sheet.txt, sheet.spp  the walk of every character whose look is decided (sheet_files)
  KEY/poses.txt   one pose a line (the order of the two films): id, its animations' names,
                  flags (C combat, S scene, N shipped native30), times it appears in scenes,
                  verdict (kept|dropped|-), its state (approved|proposed|-), by whom, the
                  verdict's note, measured bytes ('-'), the converter's warning
  KEY/ps1.spp     the PS1 reconstructions, KEY/ti.spp the TI frames (format below)
  KEY/anims.txt   one animation and facing a line: id, name, facing, then pose:wait steps
                  (pose = the line in poses.txt, -1 a frame not shown)
  KEY/info.txt    name, the look's state and its knobs, the budget lines, the notes
SPP1: "SPP1", u16 n, ncol, w, h, ncol RGB565 colours (index 0 transparent), n u32 offsets,
then each pose's w*h palette indices run-length coded as FXA1 (a byte c < 128: c+1
literal bytes follow; else c-126 zeros).

The console writes one JSON file per request in its one outbox, studio/out/ ("studio":
"sprites"; studio/spr/out/ before S5b, still read), and its open character in
studio/spr/open.txt; a pull applies the requests as the user's and deletes them:
  verdict {key, pose, value kept|dropped}   approve {key, pose}   note {key, pose?, text}
  look {key} (the look in force approved as it is)   open {key} (push that character)
Only Chapter I's characters the Studio opens are listed (user 2026-12-19: Chapter I from
the start to Dorter, from the 3DS)."""
import json
import struct

import numpy as np
from PIL import Image

import reports
import spritestudio as ss
import tds

CHAPTER = 1
DIR = '/fs/studio/spr'


def characters():
    """The console's list (user 2026-12-20): every generic job, main character and monster
    (S14, 2026-12-21), whatever the chapter, then Chapter I's secondary characters, in the
    Studio's groups (spritestudio.GROUPS)."""
    out = [c for c in ss.catalogue() if c['group'] in 'CJMX' or CHAPTER in (c['chapters'] or [])]
    return sorted(out, key=ss.group_order)


def _flat(t):
    """One line, and only glyphs the console's fonts have (gen-font.py)."""
    t = str(t or '').replace('\t', ' ').replace('≤', '<=').replace('≥', '>=').replace('→', '->').replace('œ', 'oe')
    return ' '.join(t.split())


def shown(c):
    """The poses the console lists: the ones a battle or a scene plays, or the shipped set,
    that the converter can make (one cut by the 16 x 26 frame is listed, with its warning);
    none of an animation the TI never plays (lookposes.use)."""
    live = {x for a in c['anims'] if a['use'] != 'useless' for x in a['poses']}
    return [q for q in c['poses'] if (q['combat'] or q['scene'] or q['native30']) and not q.get('err')
            and (q['native30'] or q['pose'] in live)]


def _rle(idx):
    out, flat, i, n = bytearray(), idx.tobytes(), 0, idx.size
    while i < n:
        if flat[i] == 0:
            j = i
            while j < n and flat[j] == 0 and j - i < 129:
                j += 1
            if j - i >= 2:
                out.append(126 + j - i); i = j; continue
        j = i
        while j < n and j - i < 128 and not (flat[j] == 0 and j + 1 < n and flat[j + 1] == 0):
            j += 1
        j = max(j, i + 1)
        out.append(j - i - 1); out += flat[i:j]; i = j
    return bytes(out)


def spp(frames, palette):
    """frames: h x w arrays of palette indices (0 transparent); palette: RGB565 list."""
    h, w = frames[0].shape
    body = [_rle(np.ascontiguousarray(f, np.uint8)) for f in frames]
    head = b'SPP1' + struct.pack('<HHHH', len(frames), len(palette), w, h) + struct.pack('<%dH' % len(palette), *palette)
    at, offs = len(head) + 4 * len(frames), []
    for b in body:
        offs.append(at); at += len(b)
    return head + struct.pack('<%dI' % len(offs), *offs) + b''.join(body)


def _565(rgb):
    rgb = np.asarray(rgb, np.uint16)
    return (rgb[..., 0] >> 3) << 11 | (rgb[..., 1] >> 2) << 5 | rgb[..., 2] >> 3


def ps1_spp(i, pids, box):
    x0, y0, x1, y1 = box
    crops = [ss.ps1_rgba(i, p)[y0:y1, x0:x1] for p in pids]
    c565 = [np.where(c[..., 3] > 0, _565(c[..., :3]).astype(np.int32), -1) for c in crops]
    colours = sorted({int(v) for c in c565 for v in np.unique(c) if v >= 0})
    if len(colours) > 255:                              # never seen on a human sheet: keep the most used
        count = {}
        for c in c565:
            for v, k in zip(*np.unique(c[c >= 0], return_counts=True)):
                count[int(v)] = count.get(int(v), 0) + int(k)
        colours = sorted(sorted(count, key=lambda v: -count[v])[:255])
    pal = np.array(colours, np.int32)
    frames = []
    for c in c565:
        idx = np.zeros(c.shape, np.uint8)
        m = c >= 0
        if m.any():
            idx[m] = 1 + np.abs(c[m][:, None] - pal[None, :]).argmin(1)
        frames.append(idx)
    return spp(frames, [0] + colours)


def ti_spp(i, pids):
    frames = []
    for p in pids:
        s, _ = ss.ti_frame(i, p)
        frames.append(np.where(s < 0, 0, s + 1).astype(np.uint8))
    return spp(frames, [0] + [int(v) for v in _565(ss.LCD)])


def list_text(chars=None):
    """Cheap (the records only): one line per character, its verdict counts and states, its
    group and whether it opens (faces.spp holds its picture, same order)."""
    rows = []
    for c in chars or characters():
        rec = ss.record(c['key']) if ss.path(c['key']).exists() else {}
        v = [x['verdict'] for x in rec.get('poses', {}).values() if x.get('verdict')]
        rows.append('\t'.join(map(str, [
            c['key'], _flat(c['label']), ','.join(map(str, c['chapters'])) or '-', c['family'],
            sum(x['value'] == 'kept' for x in v), sum(x['value'] == 'dropped' for x in v),
            sum(x['state'] == 'approved' for x in v), (ss.look_record(c['key'], rec) or {}).get('state') or '-',
            c['notes'], c['group'], int(c['opens'])])))
    return ('\n'.join(rows) + '\n').encode()


_faces = {}


def faces_spp(chars=None):
    """The list's pictures (spritestudio.face), one palette of 255 colours for them all."""
    from PIL import Image
    chars = chars or characters()
    key = tuple(c['key'] for c in chars)
    if key not in _faces:
        fs = [ss.face(c['canonical'], whole=c['group'] in 'CX') for c in chars]
        strip = np.concatenate(fs, 1)
        q = Image.fromarray(strip[..., :3]).quantize(255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        idx = np.asarray(q).astype(np.uint8) + 1
        idx[strip[..., 3] == 0] = 0
        pal = np.array(q.getpalette()[:255 * 3], np.uint8).reshape(-1, 3)
        frames = [idx[:, k * ss.FACE_W:(k + 1) * ss.FACE_W] for k in range(len(fs))]
        _faces[key] = spp(frames, [0] + [int(v) for v in _565(pal)])
    return _faces[key]


_files = {}          # key -> (record mtime, files): a character's pictures are made once per change
_chars = {}          # key -> (record mtime, spritestudio.character)
TRIAL = {}           # key -> the look the console is trying (not saved until it is validated)
PTRIAL = {}          # key -> the portrait conversion the console is trying (S11)
SPR_STEPS = 96                                     # steps of an animation item sent to the console
SPP_FRAMES = 640                                   # pictures in one file (SPR_MAXP on the console)
REPS = ('9', '11', '15', '19', '23')                # the base look's poses: standing, walking, hit, lying


def _mtime(key):
    f = ss.path(key)
    return f.stat().st_mtime_ns if f.exists() else 0


def _character(key):
    mt = _mtime(key)
    if key not in _chars or _chars[key][0] != mt:
        ch = ss.character(key)
        ch['anim_verdicts'] = ss.record(key).get('anims', {})
        _chars[key] = (mt, ch)
    return _chars[key][1]


def native(ch, pids):
    got = {q['pose'] for q in ch['poses'] if q['native30']}
    return [p for p in pids if p in got]


def reps(ch, pids):
    """The base look's poses (REPS and the first armed native30 pose), as they are listed."""
    if ch['fmb']:                                       # a monster: five of the poses the game draws
        nat = native(ch, pids)
        return [nat[k * (len(nat) - 1) // 4] for k in range(5)] if len(nat) >= 5 else nat
    armed = [q['pose'] for q in ch['poses'] if q['native30'] and int(q['pose']) > 33] if ch['poses'] else []
    return [p for p in list(REPS) + armed[:1] if p in pids]


# The decompilation's battle animation names (battle.h BATTLE_UNIT_ANIMATION_*, via
# action_anims) and the action labels, in French for the console; ability names stay the disc's.
FR = [('same pose as Attack with that weapon', "pose de l'attaque à l'arme"), ('unarmed attack blocked', 'coup à mains nues paré'),
      ('unarmed attack', 'coup à mains nues'), ('swing blocked', 'coup de taille paré'), ('thrust blocked', 'estoc paré'),
      ('weapon guard', "parade à l'arme"), ('submerged idle', "attente dans l'eau"), ('idle flying', 'attente en vol'),
      ('jump depart', 'saut : départ'), ('jump land', 'saut : réception'), ('throw item', "lancer d'objet"),
      ('hold item', 'objet en main'), ('found item', 'objet trouvé'), ('raise hands', 'bras levés'),
      ('boss ability', 'capacité de boss'), ('hop alternate', 'sautillement bis'), ('charge hold', 'incantation maintenue'),
      ('cast start', 'début du lancer'), ('swing', 'coup de taille'), ('thrust', 'estoc'), ('stand', 'debout'),
      ('idle', 'attente'), ('treasure', 'trésor'), ('defend', 'défense'), ('dodge', 'esquive'), ('hurt', 'touché'),
      ('dead', 'K.O.'), ('jump', 'saut'), ('fall', 'chute'), ('land', 'atterrissage'), ('climb', 'escalade'),
      ('sleep', 'sommeil'), ('hop', 'sautillement'), ('riding', 'monté'), ('death', 'mort'), ('revive', 'résurrection'),
      ('teleport', 'téléportation'), ('fly', 'vol'), ('haste', 'hâte'), ('slow', 'lenteur'), ('high', 'haut'),
      ('level', 'de face'), ('low', 'bas'), ('action', 'action'), ('all ', 'les ')]


def fr(name):
    """An animation's name for the console, in French (word-boundary replacements, longest first)."""
    import re
    for en, f in FR:
        name = re.sub(r'(?<![A-Za-z])%s(?![A-Za-z])' % re.escape(en.strip()) + (' ' if en.endswith(' ') else ''),
                      f.replace('\\', '\\\\'), name)
    name = re.sub(r'(?<! ):', ' :', name)
    return name[:1].upper() + name[1:]


SCENE_HOLD = 30      # S13: a scene gesture held this long (60ths of a second) before the next one


def _held(a, kind):
    """An animation's steps with a pose; in a scene item (kind 'S') its last step is held
    SCENE_HOLD: a scene's gestures are mostly one held pose each (Teta's 01C: twelve of them,
    2/60 s apiece), which played back to back flickered (S13)."""
    st = [s for s in (a['facings'][0]['steps'] if a['facings'] else ()) if s.get('pose')]
    if kind == 'S' and st:
        st[-1] = dict(st[-1], wait=max(st[-1]['wait'], SCENE_HOLD))
    return st


def _merged(rows):
    """S16: battle animations showing the same poses become one row (one verdict decides them
    all; they play one after another). Its key is the member that already holds a verdict, else
    the first one listed, so a verdict stays put; the others' names are counted."""
    groups = {}
    for r in rows:
        groups.setdefault(frozenset(r['poses']), []).append(r)
    out = []
    for g in groups.values():
        if len(g) == 1:
            out.append(g[0])
            continue
        g.sort(key=lambda r: (not r['verdict'], -r['uses'], -r['appear'], r['key']))
        head = dict(g[0], members=[m for r in g for m in r['members']], uses=sum(r['uses'] for r in g),
                    appear=sum(r['appear'] for r in g), alike=len(g) - 1,
                    steps=[st for r in g for st in r['steps']])         # each one plays in turn
        head['name'] = '%s (+%d semblable%s)' % (g[0]['name'], len(g) - 1, 's' if len(g) > 2 else '')
        out.append(head)
    return out


def scene_only(ch):
    """S12: the person is in the scenes-only group (spritestudio.GROUPS 'S')."""
    return ss.group(ch['person'])[0] == 'S'


def anim_rows(ch, pids, scene_only=False):
    """The animations to rip (user 2026-12-20: « travailler par animations », far fewer items
    than poses), most used first: each battle animation that adds poses beyond native30, then
    one item per Chapter I scene holding the character's gestures there (scn:SSS). Left out,
    and counted by `anim_skipped`: aliases, animations that only show shipped poses, scenes of
    other chapters. new = poses beyond native30, rem = the new ones proposed or decided dropped.
    scene_only (S12, a person of the scenes-only group): no battle item; a battle animation
    their scenes play joins that scene's item."""
    byp = {q['pose']: q for q in ch['poses']}
    shown_ = set(pids)

    def item(key, name, members, uses, appear, kind):
        ps = list(dict.fromkeys(p for a in members for p in a['poses'] if p in shown_))
        new = [p for p in ps if not byp[p]['native30']]
        rem = [p for p in new if (byp[p].get('verdict') or {}).get('value') == 'dropped']
        return dict(key=key, name=name, members=[str(a['key']) for a in members], poses=ps, new=new, rem=rem,
                    uses=uses, appear=appear, kind=kind,
                    steps=[st for a in members for st in _held(a, kind)],
                    bytes=sum(byp[p]['bytes'] or 0 for p in new if p not in rem),
                    verdict=(ch['anim_verdicts'] if 'anim_verdicts' in ch else {}).get(key) or {})

    rows, scenes = [], {}
    for a in ch['anims']:
        if a.get('alias') is not None or a['use'] == 'useless' or not set(a['poses']) & shown_:
            continue
        if a['actions'] and not scene_only:
            name = a['name'] if a['name'] and not a['name'].startswith('animation') else a['actions'][0]
            r = item(str(a['key']), fr(name) if name else 'Animation %s' % a['key'], [a], len(a['actions']),
                     sum(u.get('count', 1) for u in a['scenes']), 'C' + ('S' if a['scenes'] else ''))
            if r['new']:
                rows.append(r)
            continue
        for u in a['scenes']:
            if u['chapter'] == CHAPTER:
                sc = scenes.setdefault(u['scenario'], dict(name=u.get('map_name') or '', members=[], appear=0))
                if a not in sc['members']:
                    sc['members'].append(a)
                sc['appear'] += u.get('count', 1)
    rows = _merged(rows)
    rows.sort(key=lambda r: (-r['uses'], -r['appear'], r['key']))
    for sid, sc in sorted(scenes.items()):
        r = item('scn:' + sid, 'Scène %s%s' % (sid, ' · ' + sc['name'] if sc['name'] else ''), sc['members'], 0,
                 sc['appear'], 'S')
        if r['new']:
            rows.append(r)
    return rows


def character_files(key):
    mt = _mtime(key)
    if key in _files and _files[key][0] == mt:
        return _files[key][1]
    ch = _character(key)
    i = ch['sheet']['id']
    sh = shown(ch)
    pids = [q['pose'] for q in sh]
    at = {p: k for k, p in enumerate(pids)}
    names = {}
    for a in ch['anims']:
        for p in a['poses']:
            if a['name']:
                names.setdefault(p, []).append(a['name'])
    lines = []
    for q in sh:
        v = q.get('verdict') or {}
        flags = ('C' if q['combat'] else '') + ('S' if q['scene'] else '') + ('N' if q['native30'] else '')
        lines.append('\t'.join(map(str, [
            q['pose'], _flat(', '.join(dict.fromkeys(names.get(q['pose'], [])))[:60]), flags or '-',
            q['appear'], v.get('value') or '-', v.get('state') or '-', v.get('by') or '-',
            _flat(v.get('note'))[:80], q['bytes'] if q['bytes'] is not None else '-', _flat(q.get('warn'))])))
    anims = []
    for a in ch['anims']:
        if not set(a['poses']) & set(pids):
            continue
        for f, tl in enumerate(a['facings']):
            steps = ' '.join('%d:%d' % (at.get(s['pose'], -1), s['wait']) for s in tl['steps'] if s.get('pose'))
            if steps:
                anims.append('\t'.join([str(a['id']), _flat(a['name'] or '-'), str(f), steps]))
    look = ch['look_record'] or {}
    b = ch['budget']
    info = [_flat(ch['person']['name']), look.get('state') or 'livré',
            ' '.join('%s=%s' % kv for kv in sorted((look.get('value') or {}).items())) or 'look livré',
            'native30 %s o (%d poses) · gardées %s o (%d) · à décider %d' % (
                b['native30'], b['native30_n'], b['kept'], b['kept_n'], b['undecided_n'])]
    for n in ch['notes']:
        info.append('#%d\t%s\t%s\t%s\t%s' % (n['id'], n.get('pose') or '-', n['state'], _flat(n['text'])[:120],
                                            _flat(n['replies'][-1]['text'])[:160] if n['replies'] else ''))
    alines = []
    for r in anim_rows(ch, pids, scene_only(ch)):
        v = r['verdict']
        alines.append('\t'.join(map(str, [
            r['key'], _flat(r['name'])[:40], r['kind'] or '-', r['uses'], r['appear'], len(r['poses']), len(r['new']),
            len(r['rem']), r['bytes'], v.get('value') or '-', v.get('state') or '-', v.get('by') or '-',
            ','.join(str(at[p]) for p in r['poses']),
            ' '.join('%d:%d%s' % (at.get(st['pose'], -1), st['wait'], ':1' if st.get('flip') else '')
                     for st in r['steps'][:SPR_STEPS])])))
    pre = key + '/'
    out = {pre + 'animlist.txt': ('\n'.join(alines) + '\n').encode(),
           pre + 'poses.txt': ('\n'.join(lines) + '\n').encode(),
            pre + 'anims.txt': ('\n'.join(anims) + '\n').encode(),
            pre + 'info.txt': ('\n'.join(info) + '\n').encode(),
            pre + 'ps1.spp': ps1_spp(i, pids, ch['box']),
            pre + 'ti.spp': ti_spp(i, pids), **all_src(pre, i, pids)}
    _files[key] = (mt, out)
    return out


def look_files(key):
    """The base look page: look.txt (its state, the representative poses as lines of poses.txt,
    then one knob a line: key, label, index of its value, values, help, A if advanced) and tilook.spp (those
    poses under the look being tried, else the look in force)."""
    ch = _character(key)
    pids = [q['pose'] for q in shown(ch)]
    rp = reps(ch, pids)
    rec = ch['look_record'] or {}
    lk = ss.look_norm(TRIAL.get(key) or ss.look_of(key))
    i = ch['sheet']['id']
    cuts = [sum(1 for p in pids if ss.cut(i, p, v)) for v in (lk, ss.look_of(key))]   # 0.7 s
    if ch['fmb']:                                       # those its frame cannot hold: set_look refuses them
        cuts = [sum(1 for p in native(ch, pids) if ss.ti_frame(i, p, v)[0] is None) for v in (lk, ss.look_of(key))]
    lines = ['\t'.join([rec.get('state') or 'livré', rec.get('by') or '-', ','.join(str(pids.index(p)) for p in rp),
                        '1' if key in TRIAL else '0', str(cuts[0]), str(cuts[1]), str(len(pids)),
                        '1' if any(x['what'] == 'look' and x['state'] == 'pending' for x in ch['asks']) else '0',
                        '1' if ss.look_record(key, field='look_claude') else '0',
                        (ss.record(key).get('portrait') or {}).get('state') or 'livré', '1' if key in PTRIAL else '0'])]
    src, meta = look_src(i, rp)
    lines[0] += '\t' + meta
    for k in ss.knobs(key):
        vals = k['values']
        cur = next((n for n, v in enumerate(vals) if v == lk[k['key']]), 0)
        names = k.get('names') or [('%+g' % v if isinstance(v, int) and not isinstance(v, bool) else '%g' % v) for v in vals]
        lines.append('\t'.join([k['key'], _flat(k['label']), str(cur), '|'.join(_flat(n) for n in names),
                               _flat(k['help'])[:150], 'A' if k.get('adv') else '-', raw_values(k)]))
    pk = ss.portrait_norm(PTRIAL.get(key) or ss.portrait_of(key))
    for k in () if ch['fmb'] else ss.PORTRAIT_KNOBS:    # S11: the third list (a monster's portrait has no knob)
        names = k.get('names') or ['%+d' % v for v in k['values']]
        lines.append('\t'.join([k['key'], _flat(k['label']), str(k['values'].index(pk[k['key']])),
                               '|'.join(names), _flat(k['help'])[:150], 'P', raw_values(k)]))
    frames = []
    for p in rp:
        s_, _ = ss.ti_frame(i, p, lk)
        if ch['fmb']:                                   # the part of its frame its poses reach
            x0, y0, x1, y1 = ss.fmb_box(i, rp)
            s_ = (np.full((64, 64), -1) if s_ is None else s_)[y0:y1, x0:x1]
        frames.append(np.where(s_ < 0, 0, s_ + 1).astype(np.uint8))
    out = {key + '/look.txt': ('\n'.join(lines) + '\n').encode()}
    if frames:
        out[key + '/tilook.spp'] = spp(frames, [0] + [int(v) for v in _565(ss.LCD)])
        if not ch['fmb']:
            out.update(ref_files(key, ch, rp, frames[0].shape))
    out[key + '/looksrc.spp'] = src
    if not ch['fmb']:
        out.update(portrait_files(key, i, pk))
        out.update(walk_files(key))
    return out


def raw_values(k):
    """A knob's values as the console's own converter reads them (a word: its index)."""
    return '|'.join('%d' % n if isinstance(v, str) else '%r' % (int(v) if isinstance(v, bool) else v)
                    for n, v in enumerate(k['values']))


FACES = ('own', 'walk', 'face', 'front', 'back')           # studio_sprlook.inc's SF_*


def _face_meta(i, p):
    """A pose's face as the console's converter reads it (spr_face_read)."""
    bank, f = ss._split(p)
    spr, tiles = ss.source(i, p)[:2]
    kind, *how, eyes, edge = ss.units.pose_face(spr, tiles, ss.units.compose(spr, tiles))
    ax, ay = ss.units.AX, ss.units.AY
    return ','.join(['%d' % v for v in (ss.lift_of(i, p)[0], *ss.shift_of(i, p),
                                        FACES.index(kind), *how, len(edge[2]) if edge else 0)]
                    + (['%r' % edge[0], '%d' % edge[1]] + ['%d' % v for v in edge[2]] if edge else [])
                    + ['%r' % float(v) for x, *ys in eyes for v in (x - ax, *(y - ay for y in ys))])


WALK = ('9', '10', '11', '12', '13')                       # the walk seen from the front, there and back
WALKERS = ('ramza', 'delita', 'algus', 'agrias', 'fixed_male_knight', 'fixed_female_archer')


def walk_files(key):
    """The look page's walk (ZR twice): the character and four others side by side, drawn by the
    console under the knobs tried. walk.spp: the source drawings, WALK's five a character, 16
    colours each (BGR555); walk.txt: the anchor 'ox,oy', then a character a line: name, its five
    poses' faces, the values of its look in force in LOOK_KNOBS' order."""
    who = [key] + [k for k in WALKERS if k != key][:4]
    lines, cvs, pal = [], [], []
    for k in who:
        i = ss.person(k)['canonical']
        try:
            got = [ss.compose(i, p) for p in WALK]
            faces = ';'.join(_face_meta(i, p) for p in WALK)
        except KeyError:                                    # a body without the walk's frames
            continue
        cvs += [np.where(c > 0, c + len(pal), 0) for c in got]
        pal += [int(v) for v in np.frombuffer(ss.source(i, WALK[0])[0][:32], '<u2')]
        lk = ss.look_norm(ss.look_of(k))
        vals = '|'.join(raw_values(q).split('|')[q['values'].index(lk[q['key']])] for q in ss.LOOK_KNOBS)
        lines.append('\t'.join([_flat(ss.group(ss.person(k))[1]).replace(', homme', ' H').replace(', femme', ' F')[:20], faces, vals]))
    if not cvs:
        return {}
    ys, xs = np.nonzero(np.any([c > 0 for c in cvs], axis=0))
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    head = '%d,%d' % (ss.OX - x0, ss.OY - y0)
    return {key + '/walk.txt': ('\n'.join([head] + lines) + '\n').encode(),
            key + '/walk.spp': spp([c[y0:y1, x0:x1].astype(np.uint8) for c in cvs], pal)}


_sheet = {}          # key -> (what its cells depend on, its poses' frames); 'files' -> the last sheet


def sheet_files(chars=None):
    """The walk sheet (user 2026-12-25: every walk side by side, is one too black or too grey?):
    the characters whose look is decided, the approved first. sheet.spp: their walk's TI frames
    under the look in force, bodies and monsters on one box, the feet at one place; sheet.txt:
    that box's corner on the 64 x 64 canvas 'x,y', then a character a line: key, short name, look
    state, its poses, the walk's steps 'frame in sheet.spp:wait' (the disc's SEQ, 60 Hz)."""
    rows = []
    for c in chars or characters():
        state = (ss.look_record(c['key']) or {}).get('state')
        if c['opens'] and state in ('approved', 'proposed'):
            rows.append((state != 'approved', c, state))
    rows.sort(key=lambda r: r[0])                           # stable: the list's order in each half
    what = tuple((c['key'], state, _mtime(c['key'])) for _, c, state in rows)
    if _sheet.get('files', (None,))[0] == what:
        return _sheet['files'][1]
    lines, frames = [], []
    for (_, c, state), w in zip(rows, what):
        if _sheet.get(c['key'], (None,))[0] != w:
            _sheet[c['key']] = (w, _walk_cells(c['canonical']))
        steps, cells = _sheet[c['key']][1]
        if not cells or len(frames) + len(cells) > SPP_FRAMES:   # no battle body (a scene's own drawing)
            continue
        at = {p: len(frames) + n for n, p in enumerate(cells)}
        name = _flat(ss.group(ss.person(c['key']))[1]).replace(', homme', ' H').replace(', femme', ' F')
        lines.append('\t'.join([c['key'], name, state, ','.join(cells), ' '.join('%d:%d' % (at[p], n) for p, n in steps)]))
        frames += cells.values()
    files = {}
    if frames:
        ys, xs = np.nonzero(np.any([f > 0 for f in frames], axis=0))
        y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        files = {'sheet.txt': ('\n'.join(['%d,%d' % (x0, y0)] + lines) + '\n').encode(),
                 'sheet.spp': spp([f[y0:y1, x0:x1] for f in frames], [0] + [int(v) for v in _565(ss.LCD)])}
    _sheet['files'] = (what, files)
    return files


def _walk_cells(i):
    """([(pose, wait)], {pose: its TI frame, 0 transparent, on a monster's 64 x 64 canvas}) of a
    sheet's walk facing us (a flying family flies), or ([], {}) without one."""
    fmb = ss.fmb_of(i)
    steps = ss.timeline(ss.sheet(i)['seq'], 2 * (ss.FMB_FLYING[1] if fmb and fmb[3] else ss.FMB_POSES[0][1]))['steps']
    steps, cells = [(str(s['frame']), s['wait']) for s in steps], {}
    for p, _ in steps:
        f, _err = ss.ti_frame(i, p)
        if f is None:
            return [], {}
        if p not in cells:
            cells[p] = np.zeros(ss.FMB_SIZE[::-1], np.uint8)
            y, x = (0, 0) if fmb else (ss.FMB_FEET[1] - ss.units.FOOT, ss.FMB_FEET[0] - ss.units.W // 2)
            cells[p][y:y + f.shape[0], x:x + f.shape[1]] = np.where(f < 0, 0, f + 1)
    return steps, cells


def fam_head(i, ox, oy, bx=0, by=0):
    """A monster's family as the console's converter reads it (spr_fam_read): 'ox,oy,scale in
    thousandths,left,top of the part shown,ring,its materials' palette entries as three masks', then
    '|' a view of its head: a common drawing's number (monster_eyes.STYLES) or 'x,y,greys' a row, '/' between."""
    from monster_eyes import STYLES
    h = ss.fmb_heads(i)
    masks = [sum(1 << c for c in g) for g in h.groups] + [0] * (3 - len(h.groups))
    own = ['%d' % (1 + list(STYLES).index(v['own'])) if isinstance(v['own'], str) else '/'.join('%d,%d,%s' % q for q in v['own'])
           for v in h.views]
    return '|'.join(['%d,%d,%d,%d,%d,%d,%d,%d,%d' % (ox, oy, ss.fmb_of(i)[2], bx, by, h.ring, *masks)] + own)


def fam_pose(i, p):
    """A pose's 'px,py' and 'x2,y2,push,view' an eye (monster_eyes.Heads.at: the console searches nothing)."""
    px, py, eyes = ss.fmb_heads(i).at(ss.fmb_canvas(i, p), ss.fmb_of(i)[2])
    return ','.join('%d' % v for v in (px, py, *(v for e in eyes for v in e)))


def look_src(i, pids):
    """What the console needs to render a look itself (tools/ti3ds/src/studio_sprlook.inc, the C
    twin of units.sprite): the poses' source drawings in palette indices on one box, the palette
    left in BGR555 (looksrc.spp), and their text 'ox,oy' (the feet anchor in the box) then a
    pose's 'lift,dx,dy,kind,turn,low,right,N', of a turned face the walk's middle eye row, its
    edge's first row and N columns, and 'column,top,middle,centre' an eye (units.pose_face:
    the console does not search the walk's face itself), all from the anchor."""
    cvs = [ss.compose(i, p) for p in pids]
    ys, xs = np.nonzero(np.any([c > 0 for c in cvs], axis=0))
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    pals = {ss.source(i, p)[0][:32] for p in pids}
    if len(pals) != 1 or y1 - y0 > 128 or x1 - x0 > 128:
        return b'', '-'                                     # the PC's picture alone, as before
    if ss.fmb_of(i):                                        # a wide body: spr_fam_read's text
        text = ';'.join([fam_head(i, ss.OX - x0, ss.OY - y0, *ss.fmb_box(i, pids)[:2])] + [fam_pose(i, p) for p in pids])
        return spp([c[y0:y1, x0:x1] for c in cvs], [int(v) for v in np.frombuffer(pals.pop(), '<u2')]), text
    meta = ['%d,%d' % (ss.OX - x0, ss.OY - y0)]
    meta += [_face_meta(i, p) for p in pids]
    return spp([c[y0:y1, x0:x1] for c in cvs], [int(v) for v in np.frombuffer(pals.pop(), '<u2')]), ';'.join(meta)


def portrait_files(key, i, tried):
    """S11: pps1.spp (the PS1 portrait, turned, in its own colours) and pti.spp (the TI
    portrait in force, then under the conversion tried)."""
    src, rgb, _ = ss.portrait_src(i)
    ti = [np.where(f < 0, 0, f + 1).astype(np.uint8) for f in (ss.portrait_ti(i, ss.portrait_of(key)), ss.portrait_ti(i, tried))]
    return {key + '/pps1.spp': spp([src], [0] + [int(v) for v in _565(rgb[1:])]),
            key + '/pti.spp': spp(ti, [0] + [int(v) for v in _565(ss.LCD)]),
            key + '/psrc.spp': spp([np.array(Image.fromarray(src).resize((17, 27), Image.Resampling.NEAREST))],
                                   [int(v) for v in ss.portrait_src(i)[2]])}      # the console's own conversion


def try_portrait(key, value):
    """The console's portrait knobs ('plight=4;pcontrast=0', indices) as the conversion tried;
    'reset' drops the trial, 'default' tries the shipped one."""
    if value == 'reset':
        PTRIAL.pop(key, None)
        return ss.portrait_of(key)
    if value == 'default':
        PTRIAL[key] = ss.portrait_norm(None)
        return PTRIAL[key]
    pk = dict(ss.portrait_norm(PTRIAL.get(key) or ss.portrait_of(key)))
    knobs = {k['key']: k for k in ss.PORTRAIT_KNOBS}
    for kv in str(value).split(';'):
        k, _, n = kv.partition('=')
        if k in knobs and n.strip().lstrip('-').isdigit():
            vals = knobs[k]['values']
            pk[k] = vals[max(0, min(len(vals) - 1, int(n)))]
    PTRIAL[key] = pk
    return pk


def ref_files(key, ch, rp, shape):
    """S5: the characters already in the game (units.CHARS), each under its look in force, for
    the look page's comparison (ZR): ref.txt (rows, then the names) and ref.spp, column by
    column, the character's first three poses (only the human bodies open: OPEN_SHP)."""
    rows = list(rp[:3])
    names, frames = [], []
    for _, file, _ in ss.units.CHARS:
        s = next(x for x in ss.sheets() if x['name'] == file and not x['same_as'])
        if s['id'] == ch['sheet']['id']:
            continue
        names.append(_flat(ss.group(ss.person(ss._person_key(s)))[1]).replace(', homme', ' H').replace(', femme', ' F').replace('Chimiste', 'Chim.'))
        for p in rows:
            f, _ = ss.ti_frame(s['id'], p)
            frames.append(np.zeros(shape, np.uint8) if f is None or f.shape != shape
                          else np.where(f < 0, 0, f + 1).astype(np.uint8))
    return {key + '/ref.txt': ('\t'.join([str(len(rows))] + names) + '\n').encode(),
            key + '/ref.spp': spp(frames, [0] + [int(v) for v in _565(ss.LCD)])}


def try_look(key, value):
    """The console's knobs ('scale=2;light=4', indices into LOOK_KNOBS' values) as the look tried;
    'reset' drops the trial, 'default' tries the look shipped today (S2: units.LOOK)."""
    if value == 'reset':
        TRIAL.pop(key, None)
        return ss.look_of(key)
    if value == 'default':
        TRIAL[key] = ss.look_norm(None)
        return TRIAL[key]
    if value == 'claude':                      # S3: Claude's proposal beside an approved look
        TRIAL[key] = ss.look_norm((ss.look_record(key, field='look_claude') or {}).get('value'))
        return TRIAL[key]
    lk = dict(ss.look_norm(TRIAL.get(key) or ss.look_of(key)))
    knobs = {k['key']: k for k in ss.knobs(key)}
    for kv in str(value).split(';'):
        k, _, n = kv.partition('=')
        if k in knobs and n.strip().lstrip('-').isdigit():
            vals = knobs[k]['values']
            lk[k] = vals[max(0, min(len(vals) - 1, int(n)))]
    TRIAL[key] = lk
    return lk


_srcs = {}


def all_src(pre, i, pids):
    """src.spp and src.txt: look_src for every pose, so that the console draws the animations and
    the poses itself the moment a knob moves (ti.spp again took the PC ~10 s, user 2026-12-24).
    src.txt: 'ox,oy' (fam_head for a monster), then a line a pose, its face (fam_pose); '-': a touch-up, a cut, or no source in
    the body's own colours, the PC's picture stays. No look in them: sent once."""
    at = (i, tuple(pids), tuple(tuple(ss.shift_of(i, p)) for p in pids), json.dumps([ss.pixels_of(i, p) for p in pids]))
    if at not in _srcs:
        cvs, meta, pals = [], [], []
        for p in pids:
            try:
                if ss.pixels_of(i, p) or not ss.fmb_of(i) and ss.lift_of(i, p)[1]:
                    raise KeyError(p)                   # touched up by hand, or cut: the PC's picture
                cv, pal = ss.compose(i, p), bytes(ss.source(i, p)[0][:32])
                face = fam_pose(i, p) if ss.fmb_of(i) else _face_meta(i, p)
            except (KeyError, AssertionError, IndexError, ValueError):
                cv, pal, face = None, None, '-'
            cvs.append(cv); pals.append(pal); meta.append(face)
        body = max(set(pals) - {None}, key=pals.count, default=None)
        for k, pal in enumerate(pals):
            if pal != body or body is None:
                cvs[k], meta[k] = None, '-'
        got = [c > 0 for c in cvs if c is not None]
        if not got:
            _srcs[at] = {}
        else:
            ys, xs = np.nonzero(np.any(got, axis=0))
            y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
            none = np.zeros((y1 - y0, x1 - x0), np.uint8)
            head = fam_head(i, ss.OX - x0, ss.OY - y0) if ss.fmb_of(i) else '%d,%d' % (ss.OX - x0, ss.OY - y0)
            _srcs[at] = {'src.txt': ('\n'.join([head] + meta) + '\n').encode(),
                         'src.spp': spp([none if c is None else c[y0:y1, x0:x1].astype(np.uint8) for c in cvs],
                                        [int(v) for v in np.frombuffer(body, '<u2')])}
    return {pre + k: v for k, v in _srcs[at].items()}


def push(files, host=None):
    """Only what changed; studio/spr/index.txt last (tds.push_index)."""
    host, token = tds.target(host)
    return tds.push_index(DIR[4:], files, host, token)[0]


def _apply(o, out):
    """One request the console wrote in studio/spr/out/, applied as the user's own; out takes
    the character asked for (want)."""
    key, t = o.get('key') or o.get('sprite'), o['type']
    if t == 'note' and 'kind' in o:            # the shared reporter (studio_rep.inc)
        rep = reports.read(o, 'sprites', subject=('sprite',))
        ctx = rep['context']
        nid = ss.annotate(key, rep['text'], pose=ctx.get('pose') or None, anim=ctx.get('anim') or None, by='user',
                          report=dict(kind=rep['kind'], side=rep['side'], x=rep['x'], y=rep['y'],
                                      region=rep['region'], page=ctx.get('page')))
        return '%s report #%d %s' % (key, nid, rep['kind'])
    elif t == 'verdict':
        ss.decide(key, o['pose'], o['value'], 'user')
        return '%s %s %s' % (key, o['pose'], o['value'])
    elif t == 'approve':
        ss.approve(key, o['pose'], 'user')
        return '%s %s approved' % (key, o['pose'])
    elif t == 'note':
        nid = ss.annotate(key, o['text'], pose=o.get('pose') or None, by='user')
        return '%s note #%d' % (key, nid)
    elif t == 'look':
        tried = TRIAL.pop(key, None)
        try:
            ss.set_look(key, tried or ss.look_of(key), 'user',
                        note='3DS : réglage de base validé' + ('' if tried else ' tel quel'))
        except ValueError as e:                # a monster's trial out of its frame: dropped, the look in force stays
            return '%s %s' % (key, e)
        return '%s look approved' % key
    elif t == 'looktry':
        try_look(key, o.get('value', ''))
        return '%s look tried %s' % (key, o.get('value'))
    elif t == 'ptry':                          # S11: the portrait page's knobs
        try_portrait(key, o.get('value', ''))
        return '%s portrait tried %s' % (key, o.get('value'))
    elif t == 'portrait':
        tried = PTRIAL.pop(key, None)
        ss.set_portrait(key, tried or ss.portrait_of(key), 'user',
                        note='3DS : portrait validé' + ('' if tried else ' tel quel'))
        return '%s portrait approved' % key
    elif t == 'anim':
        ch = _character(key)
        pids = [q['pose'] for q in shown(ch)]
        rows = anim_rows(ch, pids, scene_only(ch))
        row = next((r for r in rows if r['key'] == str(o['pose'])), None)
        if row is None:
            raise ValueError("l'animation %s n'est plus listée" % o['pose'])
        nat = {q['pose']: q['native30'] for q in ch['poses']}
        elsewhere = {p for r in rows if r['key'] != row['key'] and r['verdict'].get('value') == 'kept' for p in r['poses']}
        ss.decide_anim(key, row['key'], o.get('value') or None, [(p, nat[p]) for p in row['poses']],
                       elsewhere, 'user')
        return '%s anim %s %s' % (key, row['key'], o.get('value'))
    elif t == 'open':
        out['want'] = key
        return '%s asked for' % key
    elif t == 'ask':                           # S3: « Claude » on the look page, for the open session
        x = ss.ask(key, o.get('value') or 'look', o.get('pose'))
        return '%s ask #%d %s' % (key, x['id'], x['what'])
    else:
        raise ValueError('unknown type %r' % t)


def pull(host=None):
    """Apply and delete every request the console wrote for this Studio (studio/out, studio/spr/out)."""
    import ledger
    ledger.VIA.set('3ds')                 # the decision ledger's `via`
    host, token = tds.target(host)
    out = dict(want=None)
    done, errors = tds.pull_outbox('studio', lambda o: _apply(o, out), host, token, studio='sprites')
    d, e = tds.pull_outbox(DIR[4:], lambda o: _apply(o, out), host, token)   # an app before S5b
    done += d; errors += e
    if done:
        ss.event('pull-3ds', host=host, applied=done)
    return dict(done=done, errors=errors, want=out['want'])


def sync_once(host=None):
    """One round: the console's requests into the records, then the list and the character
    open on the console (or asked for) brought up to date."""
    host, token = tds.target(host)
    p = pull(host)
    st, body = tds.req(host, token, 'GET', DIR + '/open.txt')
    key = p['want'] or (body.decode(errors='replace').strip() if st == 200 else '')
    chars = characters()
    files = {'list.txt': list_text(chars), 'faces.spp': faces_spp(chars), **sheet_files(chars)}
    if key:
        files.update(character_files(key))
        files.update(look_files(key))
    return dict(pulled=p, pushed=push(files, host), key=key)


def sync(host=None, interval=2.0, log=print):
    """`fft-sprites sync`: the one loop (sync3ds.py), this Studio alone."""
    import sync3ds
    sync3ds.loop(host, interval, log, only=('sprites',))
