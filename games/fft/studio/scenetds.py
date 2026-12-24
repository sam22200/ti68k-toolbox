"""The Scene Studio on the 3DS, PC side (SCENE_STUDIO.md M3): what the console's "Studio
scènes" (tools/ti3ds/src/studio_scn.inc) plays, and what it writes back.

push(sids): studio/scn/ on the console's SD, only the files that changed (index.txt of shas):
  list.txt   one scene a line, TAB-separated: scene, kind (scene|battle), chapter, map, name,
             PS1 film (1/0), TI film (1/0), the gates in one line, open notes, proposals waiting,
             the weather badge in the console's font (☂ ⚡ ❄, empty: none; mapstudio FORCED_BADGE)
  S.fxc      the PS1 film (FXC1, fxstudio.fxc): every STEP-th picture and each line's finished
             picture (the one before the A press that closes it), at most MAX_SAMPLES
  S.fxa      the TI film itself at its own rate (FXA1), every stride-th frame so that at most
             TI_MAX go (4 KB each in the console's RAM), when filmed: the console picks the
             frame from its clock through the anchors, not from the nearest PS1 sample
  S.txt      TAB-separated records, one a line:
               F  fps of the PS1 film, number of samples
               S  the samples' PS1 picture indices, comma-separated (the console's clock)
               A  the TI stride, then the anchors (scenes.timeline): PS1 index, TI frame, ...
               L  sample, PS1 index, speaker, text, TI state (same|diff|none)
               D  key, state, value, author (the map step's decisions: view, trim, frame, the
                  dialogues' staging and the weather; author "default" is a first guess nobody
                  chose, "disc" the weather the disc forces)
               G  the gates: view, characters, poses (ok/missing counts)
               W  why there is no TI film yet and what comes next (scenes.ti_why), when none
               N  note id, sample (-1: the whole scene), side, state, text, last reply
pull(): every file the console wrote for this Studio in its one outbox, studio/out/ ("studio":
"scenes"; studio/scn/out/ before S5b, still read), applied to the records as the user's
own words (a note, a decision's approval or refusal, a crop set on the console), then
deleted from the SD.
The console's « Recadrage » page (scenecrop.py) asks for a crop's preview ("type": "crop",
"seq", and "cut", "walls", "hmax", "x", "y", or none of them: the crop it opens on); pull()
answers at once with S.crop.fxc (the source colours around the frame, 400 x 240, one
picture), S.crop.fxa (the TI window) and S.crop.txt:
  V  seq, cut (1/0), walls left, walls right, hmax (0: none), frame x, y, w
  I  a line of words: the actors, what the default crop measured, what it proposed
  E  why the crop was refused
"type": "set" records the trim and the frame together, the user's.
Prerendered (the user, 2026-12-21: the waits and the HTTP exchanges, not the rendering, were
most of the 0.2-4.4 s): "type": "warm", sent when a scene's page opens, renders its crop
before the « Recadrage » page asks; while that page is open (HOT) the loop turns this Studio
every 0.25 s, and a thread renders the neighbours of the crop shown (each setting one step
either way, as the console would ask them) into PREVIEWS, so most steps are answered without
rendering. A burst honours its last request only: the console asks 0.25 s after the last
press, its requests are named *-crop.json and the older ones of a scene are deleted unread;
an answer is three PUTs (the pictures only when they changed, S.crop.txt last), no index.
sync(): pull, and push what changed, every few seconds: the web client and the console read
the same records (manifest/scenes/S.json).
"""
import hashlib
import importlib.util
import json
import threading
import time
from collections import OrderedDict
from pathlib import Path

HERE = Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location('scstudio', HERE / 'scenestudio.py')
sc = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(sc)
_spec = importlib.util.spec_from_file_location('streports', HERE / 'reports.py')
reports = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(reports)

STEP = 5                          # one PS1 picture in five (6 a second at 30), sparser when long
MAX_SAMPLES = 400                 # the console decodes the film whole: 400 x 61 KB
STAGING_TEXT = dict(normal='normale', face='face à face')   # the console maps them back
TI_MAX = 1200                     # st_fx_decode's scene bound (studio_fx.inc): 4.8 MB of RAM
DIR = '/fs/studio/scn'


def _flat(s):
    return ' '.join(str(s or '').replace('\t', ' ').split())


def samples(sid):
    """The PS1 pictures the console gets, and each line's own picture among them."""
    a = sc.track(sid, 'ps1')
    if not a:
        return [], []
    n = a['n']
    presses = sorted(a.get('presses') or [])
    shown = []
    lines = a['lines']
    for k, x in enumerate(lines):              # presses are picture indices, as the lines' i: the
        end = lines[k + 1]['i'] if k + 1 < len(lines) else n   # last one before the next line closes it
        last = [q for q in presses if x['i'] < q <= end]
        i = min(n - 1, last[-1] - 1 if last else x['i'] + 30)
        shown.append(max(x['i'], i))
    step = max(STEP, -(-n // (MAX_SAMPLES - len(shown))))
    idx = sorted(set(range(0, n, step)) | set(shown))
    return idx, [idx.index(i) for i in shown]


def _gates(sid):
    try:
        g = sc.gates(sid)
    except Exception as x:                    # the gates read the Sprite Studio: said, not fatal
        return 'portes illisibles : %s' % x
    v = 'vue ok' if g['view']['ok'] else 'vue à faire'
    def part(name, x):
        if isinstance(x, str) or 'items' not in x:
            return '%s : indisponible' % name
        return '%s %d/%d' % (name, sum(i['ok'] for i in x['items']), len(x['items']))
    return '%s · %s · %s' % (v, part('persos', g['characters']), part('poses', g['poses']))


def list_text():
    out = []
    for x in sc.catalogue():
        rec = sc.record(x['scene']) if x['record'] else None
        notes = sum(1 for n in (rec or {}).get('notes', []) if n['state'] == 'open')
        waiting = sum(1 for d in (rec or {}).get('decisions', {}).values() if isinstance(d, dict) and d.get('state') == 'proposed')
        w = rec['decisions']['weather'].get('value') if rec else sc.scene_weather(x)
        out.append('\t'.join([x['scene'], x['kind'], str(x['chapter']), str(x['map']), _flat(x['name']),
                              '1' if x['ps1'] else '0', '1' if x['ti'] else '0', _gates(x['scene']),
                              str(notes), str(waiting), sc.weather_badge(w)]))
    return ('\n'.join(out) + '\n').encode('utf-8')


def _value_text(key, v):
    if v is None:
        return '-'
    if key == 'view':
        return 'vue %s' % v
    if key == 'trim':
        w = v.get('walls')
        return 'murs %s, hauteur %s' % ('%s g / %s d' % tuple(w) if isinstance(w, list) else w, v.get('hmax'))
    if key == 'frame':
        return 'cadre x %s, y %s, %s px' % (v.get('x'), v.get('y'), v.get('w'))
    if key == 'staging':
        return STAGING_TEXT.get(v, v)
    if key == 'weather':
        return sc.weather_text(v)
    if key == 'outline':
        n = list(v.get('objects', {}).values())
        return '%d objets : %s' % (len(n), ', '.join('%d %s' % (n.count(st), STYLE_TEXT.get(st, st))
                                                    for st in sorted(set(n), key=n.index)))
    return _flat(json.dumps(v, ensure_ascii=False))


STYLE_TEXT = dict(white='blanc', light='gris clair', dark='gris foncé', black='noir', inverse='inverse',
                  soft='inverse doux', dotted='pointillé', under='dessous', right='côté droit', remove='retiré')   # studio_scn.inc's names


def ti_frames(sid):
    """The TI frames the console gets: every stride-th one of the film, at most TI_MAX."""
    b = sc.track(sid, 'ti')
    if not b:
        return [], 1
    stride = -(-b['n'] // TI_MAX)
    return list(range(0, b['n'], stride)), stride


def scene_text(sid, idx, at_line):
    a = sc.track(sid, 'ps1')
    tl = sc.timeline(sid)
    rec = sc.record(sid)
    out = ['F\t%s\t%d' % (a['fps'] if a else 30, len(idx)), 'S\t' + ','.join(map(str, idx))]
    keep, stride = ti_frames(sid)
    if keep:
        out.append('A\t%d\t%s' % (stride, ','.join('%d,%d' % (p, t) for p, t in tl['anchors'])))
    for k, row in enumerate(tl['lines']):
        ti = 'none' if row['ti'] is None else ('same' if _flat(row['ti_text']) == _flat(row['text']) else 'diff')
        out.append('\t'.join(['L', str(at_line[k] if k < len(at_line) else 0), str(row['ps1']), _flat(row['speaker']),
                              _flat(row['text']), ti]))
    for key in ('view', 'trim', 'frame', 'staging', 'weather', 'outline'):
        d = rec.get('decisions', {}).get(key)
        if isinstance(d, dict):
            out.append('\t'.join(['D', key, d.get('state') or '-', _value_text(key, d.get('value')),
                                  d.get('author') or '-']))
    out.append('G\t' + _gates(sid))
    roster = sc.roster_text(sc.scene(sid)['roster'])
    if roster:
        out.append('R\t' + _flat(roster))
    why = sc.ti_why(sid)
    if why:
        out.append('W\t' + _flat(why))

    def sample_of(t):
        if t is None:
            return -1
        return max(0, sum(1 for i in idx if i <= t) - 1)
    for n in rec.get('notes', []):
        last = n['replies'][-1]['text'] if n.get('replies') else ''
        out.append('\t'.join(['N', str(n['id']), str(sample_of(n.get('t'))), n.get('side') or 'both',
                              n['state'], _flat(n['text']), _flat(last)]))
    return ('\n'.join(out) + '\n').encode('utf-8')


def _cache(sid):
    return sc.WORK / sid / 'console'


def films(sid, idx):
    """S.fxc and S.fxa, cached under x/studio/scenes/S/console/ until the films change."""
    import fxstudio
    import fxtiles
    from PIL import Image
    d = _cache(sid)
    d.mkdir(parents=True, exist_ok=True)
    key = hashlib.sha256(json.dumps([3, idx, (sc.WORK / sid / 'ps1' / 'track.json').stat().st_mtime,
                                     [(sc.WORK / sid / 'ti' / 'track.json').stat().st_mtime]
                                     if sc.track(sid, 'ti') else []]).encode()).hexdigest()[:16]
    stamp = d / 'key.txt'
    if not (stamp.exists() and stamp.read_text() == key and (d / 'ps1.fxc').exists()):
        a = sc.track(sid, 'ps1')
        ps = [Image.open(sc.frame_path(sid, 'ps1', i)).convert('RGB') for i in idx]
        size = max(set(im.size for im in ps), key=[im.size for im in ps].count)
        ps = [im if im.size == size else im.resize(size) for im in ps]   # the PS1 switched
        # video mode (009: 91 frames at 320x240, then 256x240); one size a film
        (d / 'ps1.fxc').write_bytes(fxstudio.fxc(ps, max(10, round(1000 * STEP / a['fps']))))
        (d / 'ti.fxa').unlink(missing_ok=True)
        keep, _ = ti_frames(sid)
        if keep:
            ti = [fxstudio.ti_levels(Image.open(sc.frame_path(sid, 'ti', f))) for f in keep]
            (d / 'ti.fxa').write_bytes(fxtiles.encode(ti, 33, at=(0, 0)))
        stamp.write_text(key)
    out = {sid + '.fxc': (d / 'ps1.fxc').read_bytes()}
    if (d / 'ti.fxa').exists():
        out[sid + '.fxa'] = (d / 'ti.fxa').read_bytes()
    return out


def payload(sids=None, log=print):
    files = {'list.txt': list_text()}
    for x in sc.catalogue():
        sid = x['scene']
        if not x['ps1'] or (sids and sid not in sids):
            continue
        idx, at_line = samples(sid)
        if not idx:
            continue
        files.update(films(sid, idx))
        files[sid + '.txt'] = scene_text(sid, idx, at_line)
    return files


def push(sids=None, host=None, log=print):
    import tds
    host, token = tds.target(host)
    files = payload(sids, log)
    sent, n = tds.push_index(DIR[4:], files, host, token)
    log('3DS %s: studio/scn, %d files, %d bytes sent' % (host, len(files), n))
    return n


CROPS = []                        # the previews the console asked for during a pull
WARM = []                         # the scenes whose page opened during a pull
PREVIEWS = OrderedDict()          # (scene, trim, frame) -> V fields, I lines, fxc, fxa: the last 64
_LOCK = threading.Lock()          # PREVIEWS and SHOWN, between the loop and the prerendering thread
_ANSWERED = {}                    # (host, file) -> sha of what the console holds
_ASKED = threading.Event()        # a request being answered: the thread waits before its next render
SHOWN = {}                        # 'at': (scene, trim, frame), the crop the console shows
HOT = [0.0]                       # until when a « Recadrage » page counts as open
STEPS = ((0, 1, 1), (0, 8, 1), (0, 8, 1), (0, 40, 1), (0, 160, 8), (0, 400, 4))   # studio_scn.inc's


def _crop():
    import scenecrop
    scenecrop.sc = sc                     # this module's Scene Studio (loaded as 'scstudio'), not a second copy
    return scenecrop


def crop_of(sid, o):
    """The trim and the frame a console request names (scenecrop.candidate when it names none)."""
    cr = _crop()
    if 'x' not in o:
        return cr.candidate(sid)
    trim = sc._valid('trim', dict(view=cr.view_of(sid), walls=[int(k) for k in o['walls']],
                                  hmax=int(o['hmax']) or None, caps=True)) \
        if int(o.get('cut', 1)) and not sc.battle_map(sid) else None      # a battle map has no cut
    return trim, sc._valid('frame', dict(x=o['x'], y=o['y'], w=o.get('w', 160)))


def _values(trim, frame):
    """The console's six settings for a crop: cut, walls left, right, hmax (0: none), x, y."""
    w = trim['walls'] if trim else [0, 0]
    w = w if isinstance(w, list) else [w, w]
    return [1 if trim else 0, w[0], w[1], (trim or {}).get('hmax') or 0, frame['x'], frame['y']]


def _key(sid, trim, frame, ol=None, sel=None):
    ol = ol and dict(on=ol['on'], objects=ol['objects'])
    return (sid, json.dumps(trim, sort_keys=True), json.dumps(frame, sort_keys=True),
            json.dumps(ol, sort_keys=True), sel, sc.map_key(sid))


def outline_of(sid, trim, ol):
    """The outline state ol (another crop's) carried to this trim: its switch and styles, the
    levels of the objects both share, the others as found."""
    st = _crop().outline_state(sid, trim)
    if ol:
        st['on'] = ol['on']
        st['objects'] = {k: ol['objects'].get(k, n) for k, n in st['objects'].items()}
    return st


def _o_line(p):
    """The console's outline line: O, on, then every object as key:name:style:x:y (style 0
    none, n STYLES[n - 1]; x, y where its name goes in the window, -999 hidden)."""
    import scene_picture as sp
    return 'O\t%d\t%s' % (p['outline']['on'], ','.join(
        '%s:%s:%d:%d:%d' % (o['key'], o['name'], sp.STYLES.index(o['style']) + 1 if o['style'] else 0,
                            *(o['at'] or (-999, -999))) for o in p['objects']))


def _preview(sid, trim, frame, ol=None, sel=None):
    """A crop's preview, rendered once: (V fields after seq, I and O lines, fxc, fxa)."""
    import fxstudio
    import fxtiles
    ol = ol or _crop().outline_state(sid, trim)
    key = _key(sid, trim, frame, ol, sel)
    with _LOCK:
        if key in PREVIEWS:
            PREVIEWS.move_to_end(key)
            return PREVIEWS[key]
    p = _crop().preview(sid, trim, frame, outline=ol, sel=sel)
    v = ('\t'.join(str(v) for v in _values(trim, frame) + [frame['w']]),
         ['I\t' + _flat(t) for t in p['info']] + [_o_line(p)],
         fxstudio.fxc([p['ps1']], 1000), fxtiles.encode([p['ti']], 1000, at=(0, 0)))
    with _LOCK:
        PREVIEWS[key] = v
        while len(PREVIEWS) > 64:
            PREVIEWS.popitem(last=False)
    return v


def crop_files(sid, seq, o):
    """S.crop.fxc, S.crop.fxa and S.crop.txt: the preview of the crop the console asked for."""
    try:
        trim, frame = crop_of(sid, o)
        if 'x' not in o:                        # the proposal as the console will send it back (caps on):
            v = _values(trim, frame)            # the same objects, the same names, from the first answer
            trim, frame = crop_of(sid, dict(cut=v[0], walls=v[1:3], hmax=v[3], x=v[4], y=v[5], w=frame['w']))
        ol = _crop().outline_state(sid, trim, o if 'x' in o else None)
        sel = str(o['sel']) if o.get('sel') not in (None, '') else None
        v, info, fxc, fxa = _preview(sid, trim, frame, ol, sel)
    except (ValueError, KeyError, TypeError) as x:
        return {sid + '.crop.txt': ('V\t%d\nE\t%s\n' % (seq, _flat(x))).encode('utf-8')}
    with _LOCK:
        was = SHOWN.get('at')
        if was and was[0] == sid:               # the step just taken: the same one next, likely
            a, b = _values(*was[1:]), _values(trim, frame)
            moved = [(k, 1 if b[k] > a[k] else -1) for k in range(6) if a[k] != b[k]]
            SHOWN['step'] = moved[0] if len(moved) == 1 else None
        SHOWN['at'] = (sid, trim, frame)
        SHOWN['ol'] = (ol, sel)
    return {sid + '.crop.fxc': fxc, sid + '.crop.fxa': fxa,
            sid + '.crop.txt': ('\n'.join(['V\t%d\t%s' % (seq, v)] + info) + '\n').encode('utf-8')}


def neighbours(sid, trim, frame, step=None):
    """The crops one console step away from this one, as the console would ask them: step
    (k, ±1), the one just taken, again first, then the frame's (no new render), then the
    walls, the height and the cut."""
    v, out = _values(trim, frame), []
    order = [(k, d) for k in (4, 5, 1, 2, 3, 0) for d in (1, -1)]
    if step in order:
        order.remove(step)
        order.insert(0, step)
    for k, d in order:
        lo, hi, st = STEPS[k]
        n = list(v)
        n[k] = min(hi, max(lo, v[k] + d * st))
        if n != v:
            c = crop_of(sid, dict(cut=n[0], walls=n[1:3], hmax=n[3], x=n[4], y=n[5], w=frame['w']))
            if c not in out and c != (trim, frame):
                out.append(c)
    return out


def prerender(budget=0.8):
    """Between requests, while a « Recadrage » page is open: render the crop shown and its
    neighbours that are not ready, for about `budget` seconds. The number rendered."""
    with _LOCK:
        at, step, (ol, sel) = SHOWN.get('at'), SHOWN.get('step'), SHOWN.get('ol', (None, None))
    if not at or time.time() > HOT[0]:
        return 0
    sid, trim, frame = at
    t0, n = time.time(), 0
    for t, f in [(trim, frame)] + neighbours(sid, trim, frame, step):     # itself first (a warmed scene)
        try:
            o2 = outline_of(sid, t, ol)
        except (ValueError, KeyError, TypeError):
            continue
        if _key(sid, t, f, o2, sel) in PREVIEWS:
            continue
        while _ASKED.is_set():                 # the console's request first
            time.sleep(0.02)
        try:
            _preview(sid, t, f, o2, sel)
        except (ValueError, KeyError, TypeError):
            continue
        n += 1
        if time.time() - t0 > budget or SHOWN.get('at') != at:
            break
    return n


_WORKER = []


def _prerendering():
    """The thread: while a crop page is open, the neighbours of the crop shown, then a nap."""
    while True:
        try:
            n = prerender()
        except Exception:                       # a render that fails is the request's to say
            n = 0
        if not n:
            time.sleep(0.1 if time.time() < HOT[0] else 1.0)


def _start_prerendering():
    if not _WORKER:
        _WORKER.append(threading.Thread(target=_prerendering, name='scene-crop-prerender', daemon=True))
        _WORKER[0].start()


def _stale(names):
    """A burst of crop requests: each scene's last one only (scn-ID-ms-n-crop.json)."""
    last = {}
    for n in names:
        if n.endswith('-crop.json'):
            last[n.split('-')[1]] = n
    return {n for n in names if n.endswith('-crop.json') and last[n.split('-')[1]] != n}


def answer(host, token, files):
    """A preview into studio/scn: its pictures when the console does not hold them already,
    S.crop.txt last (the console reads the pictures when it changes); no index."""
    for name in sorted(files, key=lambda k: k.endswith('.txt')):
        h = hashlib.sha256(files[name]).hexdigest()
        if name.endswith('.txt') or _ANSWERED.get((host, name)) != h:
            st, b = tds_req(host, token, 'PUT', '/fs/%s/%s' % (DIR[4:], name), files[name])
            if st != 200:
                _ANSWERED.pop((host, name), None)
                raise RuntimeError('PUT %s: HTTP %d %s' % (name, st, b[:200]))
            _ANSWERED[(host, name)] = h


def tds_req(*a):
    import tds
    return tds.req(*a)


def apply(o):
    """One file the console wrote: a note, a decision or a crop, the user's own; a crop's
    preview asked for (answered by pull)."""
    sid = '%03x' % int(o['scene'], 16)
    if o['type'] == 'crop':
        CROPS.append((sid, int(o.get('seq', 0)), o))
        return 'crop preview %s' % sid
    if o['type'] == 'warm':                     # the scene's page opened: its crop rendered before it is asked
        WARM.append(sid)
        return 'crop warm %s' % sid
    if o['type'] == 'set':                      # the crop set on the console: trim and frame together
        trim, frame = crop_of(sid, o)
        sc.decide(sid, 'trim', trim, 'user', note='3DS : recadrage réglé sur la console')
        sc.decide(sid, 'frame', frame, 'user', note='3DS : recadrage réglé sur la console')
        return 'crop set on %s' % sid
    if o['type'] == 'outline':                  # the « Détourage » page: one style per object
        trim, _ = crop_of(sid, o)
        cr = _crop()
        sc.decide(sid, 'outline', cr.outline_value(cr.outline_state(sid, trim, o)), 'user',
                  note='3DS : détourage réglé sur la console')
        return 'outline set on %s' % sid
    if o['type'] == 'note':
        t = o.get('t')
        rep = reports.read(dict(o, side=o.get('side') or 'both'), 'scenes', subject=('scene',))
        note = sc.annotate(sid, rep['text'], t=int(t) if t not in (None, '', -1, '-1') else None,
                           side=rep['side'], author='user',
                           line=int(o['line']) if o.get('line') not in (None, '', -1, '-1') else None,
                           report=dict(kind=rep['kind'], x=rep['x'], y=rep['y'], region=rep['region'])
                           if 'kind' in o else None)
        return 'note #%d on %s' % (note['id'], sid)
    if o['type'] == 'decision' and o.get('value') is not None:     # a staging chosen on the console
        if o['key'] != 'staging':
            raise ValueError('only the staging is chosen on the console, not %r' % o['key'])
        sc.decide(sid, 'staging', o['value'], 'user', note='3DS')
        return 'staging %s on %s' % (o['value'], sid)
    if o['type'] == 'decision':
        if o['key'] not in ('view', 'trim', 'frame', 'staging', 'outline') or o['state'] not in ('approved', 'rejected'):
            raise ValueError('decision %r %r' % (o['key'], o['state']))
        d = sc.record(sid)['decisions'][o['key']]
        # what cannot be answered is dropped, said: raised, it stayed on the console, tried again
        # every round (2026-12-24: an outline refused twice)
        if o['state'] == 'approved' and d.get('author') == 'default':
            if d.get('value') is None:           # a guess with nothing in it: chosen in the web client's map step
                return '%s: no value to approve yet on %s' % (o['key'], sid)
            sc.decide(sid, o['key'], d['value'], 'user', note='3DS : la valeur par défaut, choisie')
        elif o['state'] == 'rejected' and d.get('state') != 'proposed':
            return '%s: nothing proposed to refuse on %s' % (o['key'], sid)
        else:
            sc.set_state(sid, o['key'], o['state'], 'user')
        return '%s %s on %s' % (o['key'], o['state'], sid)
    raise ValueError('unknown type %r' % o['type'])


def pull(host=None):
    import tds
    import ledger
    ledger.VIA.set('3ds')                 # the decision ledger's `via`
    host, token = tds.target(host)
    scenes = set()

    answered = set()

    def one(o):
        r = apply(o)
        scenes.add('%03x' % int(o['scene'], 16))
        if o['type'] == 'crop':                 # answered before its file is deleted
            sid, seq, o = CROPS.pop()
            _ASKED.set()
            try:
                answer(host, token, crop_files(sid, seq, o))
            finally:
                _ASKED.clear()
            answered.add(sid)
        return r
    del CROPS[:], WARM[:]
    hot = time.time() < HOT[0]
    done, errors = tds.pull_outbox('studio', one, host, token, studio='scenes', stale=_stale)
    if not hot:                                 # an app before S5b; not on the fast turns
        d, e = tds.pull_outbox(DIR[4:], one, host, token)
        done += d; errors += e
    if answered or WARM:
        HOT[0] = time.time() + 120
        _start_prerendering()
    for sid in WARM[-1:]:
        if sid not in answered:
            try:
                at = (sid,) + crop_of(sid, {})
                with _LOCK:
                    SHOWN['at'] = at           # the thread renders it, then its neighbours
            except (ValueError, KeyError, TypeError):
                pass
    if done:
        sc.event('pull-3ds', host=host, applied=done)
    return dict(applied=len(done), done=done, errors=errors, scenes=sorted(scenes))


def _records_stamp():
    return tuple(sorted((p.name, p.stat().st_mtime) for p in sc.RECORDS.glob('*.json')))


STAMP = {}           # host -> the records' stamp when the console was last brought up to date


def sync_once(host=None, log=print):
    """One round: the console's requests into the records, then a push when a record changed
    (a note from the web client, a reply, a decision) or on the first round."""
    import tds
    host, _ = tds.target(host)
    r = pull(host)
    now = _records_stamp()
    pushed = None
    if STAMP.get(host) != now:
        if host in STAMP:
            with _LOCK:
                PREVIEWS.clear()                 # their words name the crop in force
        pushed = push(host=host, log=log)
        STAMP[host] = now
    return dict(pulled=r, pushed=pushed)


def sync(host=None, interval=3.0, log=print):
    """`fft-scenes sync-3ds`: the one loop (sync3ds.py), this Studio alone."""
    import sync3ds
    sync3ds.loop(host, interval, log, only=('scenes',))
