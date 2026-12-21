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
sync(): pull, and push what changed, every few seconds: the web client and the console read
the same records (manifest/scenes/S.json).
"""
import hashlib
import importlib.util
import json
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
    return _flat(json.dumps(v, ensure_ascii=False))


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
    for key in ('view', 'trim', 'frame', 'staging', 'weather'):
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
                                  hmax=int(o['hmax']) or None, caps=True)) if int(o.get('cut', 1)) else None
    return trim, sc._valid('frame', dict(x=o['x'], y=o['y'], w=o.get('w', 160)))


def crop_files(sid, seq, o):
    """S.crop.fxc, S.crop.fxa and S.crop.txt: the preview of the crop the console asked for."""
    import fxstudio
    import fxtiles
    try:
        trim, frame = crop_of(sid, o)
        p = _crop().preview(sid, trim, frame)
    except (ValueError, KeyError, TypeError) as x:
        return {sid + '.crop.txt': ('V\t%d\nE\t%s\n' % (seq, _flat(x))).encode('utf-8')}
    w = trim['walls'] if trim else [0, 0]
    w = w if isinstance(w, list) else [w, w]
    rows = ['V\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d' % (seq, 1 if trim else 0, w[0], w[1], (trim or {}).get('hmax') or 0,
                                                    frame['x'], frame['y'], frame['w'])]
    rows += ['I\t' + _flat(t) for t in p['info']]
    return {sid + '.crop.fxc': fxstudio.fxc([p['ps1']], 1000), sid + '.crop.fxa': fxtiles.encode([p['ti']], 1000, at=(0, 0)),
            sid + '.crop.txt': ('\n'.join(rows) + '\n').encode('utf-8')}


def apply(o):
    """One file the console wrote: a note, a decision or a crop, the user's own; a crop's
    preview asked for (answered by pull)."""
    sid = '%03x' % int(o['scene'], 16)
    if o['type'] == 'crop':
        CROPS.append((sid, int(o.get('seq', 0)), o))
        return 'crop preview %s' % sid
    if o['type'] == 'set':                      # the crop set on the console: trim and frame together
        trim, frame = crop_of(sid, o)
        sc.decide(sid, 'trim', trim, 'user', note='3DS : recadrage réglé sur la console')
        sc.decide(sid, 'frame', frame, 'user', note='3DS : recadrage réglé sur la console')
        return 'crop set on %s' % sid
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
        if o['key'] not in ('view', 'trim', 'frame', 'staging') or o['state'] not in ('approved', 'rejected'):
            raise ValueError('decision %r %r' % (o['key'], o['state']))
        d = sc.record(sid)['decisions'][o['key']]
        if o['state'] == 'approved' and d.get('author') == 'default':
            if d.get('value') is None:           # a guess with nothing in it: chosen in the web client's map step
                raise ValueError('%s: no value to approve yet' % o['key'])
            sc.decide(sid, o['key'], d['value'], 'user', note='3DS : la valeur par défaut, choisie')
        elif o['state'] == 'rejected' and d.get('state') != 'proposed':
            raise ValueError('%s: nothing proposed to refuse' % o['key'])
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

    def one(o):
        r = apply(o)
        scenes.add('%03x' % int(o['scene'], 16))
        return r
    del CROPS[:]
    done, errors = tds.pull_outbox('studio', one, host, token, studio='scenes')
    d, e = tds.pull_outbox(DIR[4:], one, host, token)          # an app before S5b
    done += d; errors += e
    last = {}
    for sid, seq, o in CROPS:                   # the last request of each scene, answered now
        last[sid] = (seq, o)
    for sid, (seq, o) in last.items():
        tds.push_index(DIR[4:], crop_files(sid, seq, o), host, token)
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
        pushed = push(host=host, log=log)
        STAMP[host] = now
    return dict(pulled=r, pushed=pushed)


def sync(host=None, interval=3.0, log=print):
    """`fft-scenes sync-3ds`: the one loop (sync3ds.py), this Studio alone."""
    import sync3ds
    sync3ds.loop(host, interval, log, only=('scenes',))
