"""The Sprite Studio on the 3DS (S3, SPRITE_STUDIO.md): what the PC pushes to the console's
"Studio sprites" (tools/ti3ds/src/studio_spr.inc) and what it takes back.

Pushed under studio/spr/ through the console's HTTP API (tds.req, `PUT /fs/...`), only what
changed (an index.txt of shas per folder):
  list.txt        one character a line, TAB-separated: key, name, chapters, body family,
                  kept, dropped, approved verdicts, look state ('-' none), open notes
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

The console writes one JSON file per request in studio/spr/out/ and its open character in
studio/spr/open.txt; a pull applies the requests as the user's and deletes them:
  verdict {key, pose, value kept|dropped}   approve {key, pose}   note {key, pose?, text}
  look {key} (the look in force approved as it is)   open {key} (push that character)
Only Chapter I's characters the Studio opens are listed (user 2026-12-19: Chapter I from
the start to Dorter, from the 3DS)."""
import hashlib
import json
import struct
import time

import numpy as np

import spritestudio as ss
import tds

CHAPTER = 1
DIR = '/fs/studio/spr'


def characters():
    return [c for c in ss.catalogue() if CHAPTER in (c['chapters'] or []) and c['opens']]


def _flat(t):
    """One line, and only glyphs the console's fonts have (gen-font.py)."""
    t = str(t or '').replace('\t', ' ').replace('≤', '<=').replace('≥', '>=').replace('→', '->')
    return ' '.join(t.split())


def shown(c):
    """The poses the console lists: the ones a battle or a scene plays, or the shipped set,
    that the converter can make."""
    return [q for q in c['poses'] if (q['combat'] or q['scene'] or q['native30']) and not q.get('warn')]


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


def list_text():
    """Cheap (the records only): one line per character, its verdict counts and states."""
    rows = []
    for c in characters():
        rec = ss.record(c['key']) if ss.path(c['key']).exists() else {}
        v = [x['verdict'] for x in rec.get('poses', {}).values() if x.get('verdict')]
        rows.append('\t'.join(map(str, [
            c['key'], _flat(c['name']), ','.join(map(str, c['chapters'])), c['family'],
            sum(x['value'] == 'kept' for x in v), sum(x['value'] == 'dropped' for x in v),
            sum(x['state'] == 'approved' for x in v), (rec.get('look') or {}).get('state') or '-',
            c['notes']])))
    return ('\n'.join(rows) + '\n').encode()


_files = {}          # key -> (record mtime, files): a character's pictures are made once per change


def character_files(key):
    f = ss.path(key)
    mt = f.stat().st_mtime_ns if f.exists() else 0
    if key in _files and _files[key][0] == mt:
        return _files[key][1]
    ch = ss.character(key)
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
    pre = key + '/'
    out = {pre + 'poses.txt': ('\n'.join(lines) + '\n').encode(),
            pre + 'anims.txt': ('\n'.join(anims) + '\n').encode(),
            pre + 'info.txt': ('\n'.join(info) + '\n').encode(),
            pre + 'ps1.spp': ps1_spp(i, pids, ch['box']),
            pre + 'ti.spp': ti_spp(i, pids)}
    _files[key] = (mt, out)
    return out


SENT = {}            # host -> {path: sha} the console holds (its index.txt, read once)


def _sha(b):
    return hashlib.sha256(b).hexdigest()[:16]


def push(files, host=None):
    """Only what changed; studio/spr/index.txt last."""
    host, token = tds.target(host)
    if host not in SENT:
        st, body = tds.req(host, token, 'GET', DIR + '/index.txt')
        SENT[host] = dict(l.split('\t', 1) for l in body.decode(errors='replace').splitlines() if '\t' in l) \
            if st == 200 else {}
    held, sent = SENT[host], []
    for k, v in files.items():
        h = _sha(v)
        if held.get(k) != h:
            st, b = tds.req(host, token, 'PUT', '%s/%s' % (DIR, k), v)
            if st != 200:
                raise RuntimeError('PUT studio/spr/%s: HTTP %d %s' % (k, st, b[:200]))
            held[k] = h; sent.append(k)
    if sent:
        tds.req(host, token, 'PUT', DIR + '/index.txt', ''.join('%s\t%s\n' % kv for kv in sorted(held.items())).encode())
    return sent


def pull(host=None):
    """Apply and delete every request the console wrote in studio/spr/out/."""
    import ledger
    ledger.VIA.set('3ds')                 # the decision ledger's `via`
    host, token = tds.target(host)
    st, body = tds.req(host, token, 'GET', DIR + '/out')
    if st != 200:
        return dict(done=[], errors=[], want=None)
    done, errors, want = [], [], None
    for e in sorted(json.loads(body).get('entries', []), key=lambda e: e['name']):
        if e.get('dir'):
            continue
        st, raw = tds.req(host, token, 'GET', '%s/out/%s' % (DIR, e['name']))
        try:
            o = json.loads(raw)
            key, t = o['key'], o['type']
            if t == 'verdict':
                ss.decide(key, o['pose'], o['value'], 'user')
                done.append('%s %s %s' % (key, o['pose'], o['value']))
            elif t == 'approve':
                ss.approve(key, o['pose'], 'user')
                done.append('%s %s approved' % (key, o['pose']))
            elif t == 'note':
                nid = ss.annotate(key, o['text'], pose=o.get('pose') or None, by='user')
                done.append('%s note #%d' % (key, nid))
            elif t == 'look':
                ss.set_look(key, ss.look_of(key), 'user', note='3DS : look approuvé tel quel')
                done.append('%s look approved' % key)
            elif t == 'open':
                want = key
                done.append('%s asked for' % key)
            else:
                raise ValueError('unknown type %r' % t)
        except Exception as x:                         # kept on the console, said here
            errors.append('%s: %s' % (e['name'], x))
            continue
        tds.req(host, token, 'DELETE', '%s/out/%s' % (DIR, e['name']))
    if done:
        ss.event('pull-3ds', host=host, applied=done)
    return dict(done=done, errors=errors, want=want)


def sync_once(host=None):
    """One round: the console's requests into the records, then the list and the character
    open on the console (or asked for) brought up to date."""
    host, token = tds.target(host)
    p = pull(host)
    st, body = tds.req(host, token, 'GET', DIR + '/open.txt')
    key = p['want'] or (body.decode(errors='replace').strip() if st == 200 else '')
    files = {'list.txt': list_text()}
    if key:
        files.update(character_files(key))
    return dict(pulled=p, pushed=push(files, host), key=key)


def sync(host=None, interval=2.0, log=print):
    """The loop (`fft-sprites sync`, `serve --3ds`): a console away or asleep is waited for."""
    host, _ = tds.target(host)
    down = False
    while True:
        try:
            r = sync_once(host)
            if down:
                log('3ds %s: back' % host)
            down = False
            if r['pulled']['done'] or r['pushed'] or r['pulled']['errors']:
                log('3ds %s: %s%s%s' % (host, ', '.join(r['pulled']['done']) or '-',
                                        ' / pushed %s' % ' '.join(r['pushed']) if r['pushed'] else '',
                                        ' / errors %s' % '; '.join(r['pulled']['errors']) if r['pulled']['errors'] else ''))
        except Exception as e:
            if not down:
                log('3ds %s: %s' % (host, e))
            down = True
            SENT.pop(host, None)                       # a console back from sleep: its index read again
            time.sleep(max(interval, 5.0))
        time.sleep(interval)
