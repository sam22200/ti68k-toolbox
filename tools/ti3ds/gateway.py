#!/usr/bin/env python3
"""ti3ds bug-report gateway (PC side of FFT68k_3DS_SamWhispers_Bug_Reporting_v2.pdf).

The paired 3DS posts its voice notes and bug reports here; voice goes to SamWhispers' whisper-server
(`POST /inference`, multipart `file`, `response_format=json`, `language`), reports land in
<bugs root>/<report_id>/ (report.json, screenshot.png, states, replays), deduplicated by id,
exported to <bugs root>/REPORT.md. The bugs root lives outside git and worktrees so that no
branch or clean-up deletes it: $TI3DS_BUGS, else ti-bugs/ next to the main checkout
(~/workspace/ti-bugs). Per report, triage.json (status open|fixed|test, severity, notes) is ours.

  gateway.py [--port 8790] [--dir DIR] [--whisper URL]
  GET  /health                -> {"ok", "whisper": "up"|"down", "whisper_url"}
  POST /v1/transcriptions     WAV (multipart `audio`, or the raw body), ?language=auto|fr|en -> {"text"}
  POST /v1/bug-reports        multipart `metadata` (JSON) + `screenshot` (PNG, optional)
                              -> 201 {report_id} new, 200 same report again, 409 same id other content
  PUT  /v1/bug-reports/ID/NAME  one more attachment of a report already received (the console sends
                           its states after the light report): 201 new, 200 same bytes, 409 other
GET  /v1/bug-reports        -> the reports' metadata
POST /v1/verify/ID          the tester's verdict on a fix (the console's verify/ID/verdict.txt lines:
                            verdict=ok|ko, note, at, build) -> triage.json `verified`; 404 no such report
Every request but /health carries X-TI3DS-Token = the pairing token (~/.config/ti3ds/pairing.json).
Whisper URL: --whisper, $WHISPER_URL, else SamWhispers' config.toml [whisper] server_url (8178);
English goes to --whisper-en / $WHISPER_URL_EN (8179, an English-only model) when it answers.
--start-whisper runs SamWhispers' whisper-server on both: ggml-small.bin (FR, multilingual) and
ggml-small.en.bin (EN), found in SamWhispers/tools/whisper.cpp.
"""
import argparse
import calendar
import subprocess
import email.parser
import email.policy
import io
import json
import os
import re
import shutil
import struct
import sys
import threading
import time
import urllib.error
import urllib.request
import uuid
import wave
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HERE = os.path.dirname(os.path.abspath(__file__))
PAIRING = os.path.expanduser('~/.config/ti3ds/pairing.json')
SAMWHISPERS = os.path.expanduser('~/workspace/SAMPLES/SamWhispers/config.toml')
WHISPER_CPP = os.path.expanduser('~/workspace/SAMPLES/SamWhispers/tools/whisper.cpp')
MAX_BODY = 32 << 20
ATTACHMENTS = ('screenshot.png', 'screenshot-raw.png', 'state.t3s', 'pre.t3s', 'pre-inputs.log',
               'start.t3s', 'inputs.log')
IMAGE = os.environ.get('TI3DS_IMAGE', os.path.expanduser('~/workspace/ti/tools/tiemu/89t/.tiemu/images/TI89Titanium_OS.img'))
PC_HOST = os.path.join(HERE, 'build/ti3ds-pc')
MAX_AUDIO_S = 90
LOCK = threading.Lock()


def whisper_url(language='auto'):
    if language == 'en' and os.environ.get('WHISPER_URL_EN', 'http://127.0.0.1:8179'):
        en = os.environ.get('WHISPER_URL_EN', 'http://127.0.0.1:8179').rstrip('/')
        if whisper_up(en):
            return en
    if os.environ.get('WHISPER_URL'):
        return os.environ['WHISPER_URL'].rstrip('/')
    try:
        m = re.search(r'^server_url\s*=\s*"([^"]+)"', open(SAMWHISPERS).read(), re.M)
        if m:
            return m.group(1).rstrip('/')
    except OSError:
        pass
    return 'http://127.0.0.1:8080'


def token():
    try:
        return json.load(open(PAIRING)).get('token', '')
    except (OSError, ValueError):
        return ''


def multipart(ctype, body):
    """{name: (bytes, filename)} of a multipart/form-data body."""
    msg = email.parser.BytesParser(policy=email.policy.HTTP).parsebytes(
        b'Content-Type: ' + ctype.encode() + b'\r\n\r\n' + body)
    out = {}
    for part in msg.iter_parts():
        name = part.get_param('name', header='content-disposition')
        if name:
            out[name] = (part.get_payload(decode=True) or b'', part.get_filename())
    return out


def to_16k_mono(wav_bytes):
    """WAV 16-bit PCM at any rate/channels -> 16 kHz mono (linear resampling), as whisper wants."""
    with wave.open(io.BytesIO(wav_bytes)) as w:
        ch, width, rate, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        if width != 2:
            raise ValueError('16-bit PCM WAV expected')
        if n == 0:
            raise ValueError('empty audio')
        if n / rate > MAX_AUDIO_S:
            raise ValueError(f'audio longer than {MAX_AUDIO_S} s')
        raw = w.readframes(n)
    s = struct.unpack(f'<{n * ch}h', raw)
    if ch > 1:
        s = [sum(s[i:i + ch]) // ch for i in range(0, len(s), ch)]
    if rate != 16000:
        m = int(len(s) * 16000 / rate)
        step = rate / 16000
        out = []
        for i in range(m):
            p = i * step
            k = int(p)
            f = p - k
            a = s[k]
            b = s[k + 1] if k + 1 < len(s) else a
            out.append(int(a + (b - a) * f))
        s = out
    buf = io.BytesIO()
    with wave.open(buf, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(16000)
        w.writeframes(struct.pack(f'<{len(s)}h', *s))
    return buf.getvalue()


def bugs_root():
    """$TI3DS_BUGS, else ti-bugs/ next to the main checkout (not inside a worktree)."""
    if os.environ.get('TI3DS_BUGS'):
        return os.path.expanduser(os.environ['TI3DS_BUGS'])
    try:
        common = subprocess.run(['git', '-C', HERE, 'rev-parse', '--path-format=absolute', '--git-common-dir'],
                                capture_output=True, text=True, timeout=10).stdout.strip()
        if common:
            return os.path.join(os.path.dirname(os.path.dirname(common)), 'ti-bugs')
    except OSError:
        pass
    return os.path.expanduser('~/ti-bugs')


SEVERITIES = ('urgent', 'important', 'moyen', 'mineur')


def triage(d, meta=None):
    """triage.json of a report (ours, never sent by the console); severity guessed from the
    description's first words when not set (the tester says "bug urgent", "bug moyen"...)."""
    p = os.path.join(d, 'triage.json')
    t = json.load(open(p, encoding='utf-8')) if os.path.exists(p) else {}
    if not t.get('severity') and meta is not None:
        words = (meta.get('description') or '').lower()[:80]
        t['severity'] = next((w for w in SEVERITIES if w in words), '')
    t.setdefault('status', 'open')
    return t


def audio_ctx(wav16):
    """Whisper's encoder sized to the clip (1500 = 30 s, 50 per second) instead of always 30 s: a
    4.5 s French note 8.3 s -> 2.8 s with ggml-small on this PC (2026-12-03), same or better
    text. Never under 512: at 320 the text went wrong and the fallbacks made it slower."""
    try:
        w = wave.open(io.BytesIO(wav16))
        seconds = w.getnframes() / float(w.getframerate())
    except (wave.Error, EOFError):
        return 0
    ctx = int(seconds * 50) + 128
    return min(1500, max(512, (ctx + 63) // 64 * 64))


def transcribe(wav16, language):
    boundary = uuid.uuid4().hex
    fields = {'temperature': '0.0', 'response_format': 'json', 'language': language or 'auto'}
    if audio_ctx(wav16):
        fields['audio_ctx'] = str(audio_ctx(wav16))
    body = b''.join(f'--{boundary}\r\nContent-Disposition: form-data; name="{k}"\r\n\r\n{v}\r\n'.encode()
                    for k, v in fields.items())
    body += (f'--{boundary}\r\nContent-Disposition: form-data; name="file"; filename="audio.wav"\r\n'
             f'Content-Type: audio/wav\r\n\r\n').encode() + wav16 + f'\r\n--{boundary}--\r\n'.encode()
    r = urllib.request.Request(whisper_url(language) + '/inference', data=body, method='POST',
                               headers={'Content-Type': f'multipart/form-data; boundary={boundary}'})
    with urllib.request.urlopen(r, timeout=120) as f:
        d = json.loads(f.read())
    text = ' '.join((d.get('text') or '').split())
    return '' if text in ('[BLANK_AUDIO]', '[ Silence ]') else text


def whisper_up(url=None):
    url = url or whisper_url()
    try:
        urllib.request.urlopen(url + '/', timeout=2).read(64)
        r = urllib.request.Request(url + '/inference', data=b'', method='POST')
        try:
            urllib.request.urlopen(r, timeout=2)
        except urllib.error.HTTPError as e:
            return e.code in (400, 422)                 # it is a whisper-server refusing no audio
        return True
    except (OSError, ValueError):
        return False


def write_report(root, meta, files):
    """Atomic write and dedupe by report_id; files = {attachment name: bytes}; returns the status."""
    rid = str(meta.get('report_id', ''))
    if not re.fullmatch(r'[A-Za-z0-9_-]{6,64}', rid):
        raise ValueError('report_id: 6-64 letters, digits, - or _')
    for name, data in files.items():
        if name not in ATTACHMENTS:
            raise ValueError(f'attachment {name!r} not allowed')
        if name.endswith('.png') and data[:8] != b'\x89PNG\r\n\x1a\n':
            raise ValueError(f'{name} is not a PNG')
        if name.endswith('.t3s') and data[:4] != b'T3S1':
            raise ValueError(f'{name} is not a ti3ds state')
    final = os.path.join(root, rid)
    blob = json.dumps(meta, sort_keys=True, ensure_ascii=False).encode()
    with LOCK:
        if os.path.isdir(final):
            old_meta = json.load(open(os.path.join(final, 'report.json'), encoding='utf-8'))
            old_meta.pop('received_at', None)
            same = json.dumps(old_meta, sort_keys=True, ensure_ascii=False).encode() == blob
            have = {n for n in ATTACHMENTS if os.path.exists(os.path.join(final, n))}
            return 200 if same and have == set(files) else 409
        tmp = os.path.join(root, '.tmp-' + rid)
        shutil.rmtree(tmp, ignore_errors=True)
        os.makedirs(tmp)
        for name, data in files.items():
            open(os.path.join(tmp, name), 'wb').write(data)
        meta = dict(meta, received_at=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()))
        open(os.path.join(tmp, 'report.json'), 'w', encoding='utf-8').write(
            json.dumps(meta, indent=1, ensure_ascii=False))
        os.rename(tmp, final)
    return 201


def parse_kv(text):
    """key=value lines (the console's info.txt / verdict.txt) -> dict."""
    return dict(l.split('=', 1) for l in text.splitlines() if '=' in l)


def apply_verdict(root, rid, v):
    """A verdict from the 3DS verification menu into <root>/<rid>/triage.json: `verified` ok|ko,
    its note, the console's time and the build checked, and every verdict in `verifications` (the
    same verdict sent twice is kept once). 404 when the report is unknown, 400 for a bad verdict."""
    d = os.path.join(root, rid)
    if not re.fullmatch(r'[A-Za-z0-9_-]{1,64}', rid) or not os.path.isdir(d):
        return 404
    if v.get('verdict') not in ('ok', 'ko'):
        return 400
    entry = {k: v.get(k, '') for k in ('verdict', 'note', 'at', 'build')}
    p = os.path.join(d, 'triage.json')
    with LOCK:
        t = json.load(open(p, encoding='utf-8')) if os.path.exists(p) else {}
        hist = t.setdefault('verifications', [])
        if not any({k: h.get(k, '') for k in entry} == entry for h in hist):
            hist.append(dict(entry, received_at=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())))
        t.update(verified=entry['verdict'], verified_note=entry['note'], verified_at=entry['at'],
                 verified_build=entry['build'])
        open(p + '.tmp', 'w', encoding='utf-8').write(json.dumps(t, indent=1, ensure_ascii=False))
        os.replace(p + '.tmp', p)
    return 200


VERIFIED = {'ok': 'OK', 'ko': 'KO', 'pending': 'to check'}


def _fnv(b):
    h = 2166136261
    for x in b:
        h = ((h ^ x) * 16777619) & 0xffffffff
    return h


def _blocks_at(t):
    """Offset of the Flash block count in a T3S1 (src/state.c t3s_blocks_at)."""
    at = 20 + 22 * 4
    for _ in range(3):
        at += 4 + struct.unpack_from('<I', t, at)[0]
    at += struct.unpack_from('<I', t, 16)[0] + (5 + 64 + 4 + 5) * 4
    return at


def base_state(root, name, fnv):
    """The pushed build a T3SD was made against: cached by hash, fetched once from the console."""
    cache = os.path.join(root, '.bases', f'{fnv:08x}.t3s')
    if os.path.exists(cache):
        return open(cache, 'rb').read()
    pair = json.load(open(PAIRING))
    r = urllib.request.Request(f"http://{pair['host']}/fs/{name}", headers={'X-TI3DS-Token': pair.get('token', '')})
    data = urllib.request.urlopen(r, timeout=120).read()
    if _fnv(data) != fnv:
        raise ValueError(f'base {name} on the console changed since the report')
    os.makedirs(os.path.dirname(cache), exist_ok=True)
    open(cache + '.tmp', 'wb').write(data)
    os.rename(cache + '.tmp', cache)
    return data


def rebuild_t3sd(root, d):
    """T3SD (a report's state: Flash blocks equal to the pushed build only marked) -> the T3S1."""
    fnv, nl = struct.unpack_from('<IH', d, 4)
    name = d[10:10 + nl].decode()
    t = b'T3S1' + d[10 + nl:]
    base = base_state(root, name, fnv)
    ba = _blocks_at(base)
    bblk, at = {}, ba + 4
    for i in range(struct.unpack_from('<I', base, ba)[0]):
        if struct.unpack_from('<I', base, at)[0]:
            bblk[i] = base[at + 4:at + 4 + 65536]
            at += 65536
        at += 4
    sa = _blocks_at(t)
    out, at = [t[:sa + 4]], sa + 4
    for i in range(struct.unpack_from('<I', t, sa)[0]):
        f = struct.unpack_from('<I', t, at)[0]
        at += 4
        if f == 2:
            out.append(struct.pack('<I', 1) + bblk[i])
        elif f == 1:
            out.append(t[at - 4:at + 65536])
            at += 65536
        else:
            out.append(struct.pack('<I', 0))
    out.append(t[at:])
    return b''.join(out)


def attach(root, rid, name, data):
    """A state sent after its report: written once (atomic), the same bytes again are fine."""
    if not re.fullmatch(r'[A-Za-z0-9_-]{6,64}', rid) or name not in ATTACHMENTS:
        raise ValueError(f'attachment {name!r} not allowed')
    if name.endswith('.t3s') and data[:4] == b'T3SD':
        data = rebuild_t3sd(root, data)                   # stored whole: every tool reads T3S1
    if name.endswith('.t3s') and data[:4] != b'T3S1':
        raise ValueError(f'{name} is not a ti3ds state')
    d = os.path.join(root, rid)
    with LOCK:
        if not os.path.isdir(d):
            return 404
        path = os.path.join(d, name)
        if os.path.exists(path):
            return 200 if open(path, 'rb').read() == data else 409
        open(path + '.tmp', 'wb').write(data)
        os.rename(path + '.tmp', path)
    return 201


def replay(d, start, inputs, gif):
    """Replays a recording with the PC host: exact (RAM hash) or not, and an animated GIF."""
    if not (os.path.exists(os.path.join(d, start)) and os.path.exists(os.path.join(d, inputs))):
        return None
    if not (os.path.exists(PC_HOST) and os.path.exists(IMAGE)):
        return {'match': None, 'error': f'no PC host ({PC_HOST}) or image ({IMAGE})'}
    frames = os.path.join(d, '.frames-' + gif)
    shutil.rmtree(frames, ignore_errors=True)
    os.makedirs(frames)
    save = []                                           # a snapshot sends no state.t3s: its pre-roll ends there
    if start == 'pre.t3s' and not os.path.exists(os.path.join(d, 'state.t3s')):
        save = ['--save', os.path.join(d, 'state.t3s')]
    r = subprocess.run([PC_HOST, IMAGE, '--load', os.path.join(d, start), '--replay', os.path.join(d, inputs),
                        '--png-dir', frames, '--every', '4', *save], capture_output=True, text=True, timeout=600)
    line = next((l for l in r.stdout.splitlines() if l.startswith('replay')), r.stderr.strip()[-200:])
    pngs = sorted(os.listdir(frames))
    if pngs:
        subprocess.run(['convert', '-delay', '7', '-loop', '0', *[os.path.join(frames, p) for p in pngs],
                        os.path.join(d, gif)], capture_output=True)
    shutil.rmtree(frames, ignore_errors=True)
    return {'match': 'MATCH' in line and 'MISMATCH' not in line, 'result': line,
            'gif': gif if os.path.exists(os.path.join(d, gif)) else None}


def analyse(root, rid):
    """After a new report: replay what it recorded, write replay.json, refresh the Markdown."""
    d = os.path.join(root, rid)
    out = {}
    for key, start, inputs, gif in (('timeline', 'start.t3s', 'inputs.log', 'timeline.gif'),
                                    ('pre_roll', 'pre.t3s', 'pre-inputs.log', 'preroll.gif')):
        res = replay(d, start, inputs, gif)
        if res:
            out[key] = res
    if out:
        json.dump(out, open(os.path.join(d, 'replay.json'), 'w'), indent=1)
    markdown(root, os.path.join(root, 'REPORT.md'))


def reports(root):
    out = []
    for d in sorted(os.listdir(root)) if os.path.isdir(root) else []:
        p = os.path.join(root, d, 'report.json')
        if not d.startswith('.') and os.path.exists(p):
            m = json.load(open(p, encoding='utf-8'))
            m['_dir'] = os.path.join(root, d)
            out.append(m)
    return sorted(out, key=lambda m: m.get('created_at', ''))


def markdown(root, out):
    """All reports as one Markdown file in the bugs root: an index table (open bugs first, by
    severity), then one section per report grouped by session; tests listed last."""
    base = os.path.dirname(os.path.abspath(out))
    rel = lambda p: os.path.relpath(p, base)
    rank = {w: i for i, w in enumerate(SEVERITIES)}
    items = []
    for m in reports(root):
        t = triage(m['_dir'], m)
        rp = {}
        if os.path.exists(os.path.join(m['_dir'], 'replay.json')):
            rp = json.load(open(os.path.join(m['_dir'], 'replay.json')))
        items.append((m, t, rp))
    real = [x for x in items if x[1]['status'] != 'test']
    tests = [x for x in items if x[1]['status'] == 'test']
    real.sort(key=lambda x: (x[1]['status'] != 'open', rank.get(x[1]['severity'], 9), x[0].get('created_at', '')))
    def local(m):                                       # received_at is UTC: the PC's local time reads better
        r = m.get('received_at')
        if not r:
            return m.get('created_at', '?')
        try:
            return time.strftime('%Y-%m-%d %H:%M', time.localtime(calendar.timegm(time.strptime(r, '%Y-%m-%dT%H:%M:%SZ'))))
        except ValueError:
            return r
    verdict = lambda rp: ', '.join(f"{'rejeu' if k == 'timeline' else 'avant'} {'exact' if v.get('match') else 'DIVERGE' if v.get('match') is False else '?'}"
                                   for k, v in rp.items()) or '-'
    lines = ['# FFT 68k: bugs reported from the 3DS', '',
             f'{len(real)} reports ({sum(1 for x in real if x[1]["status"] == "open")} open), {len(tests)} tests. '
             'Triage in each `<id>/triage.json`; regenerate with `ti-3ds bugs report`.', '',
             '| # | When | Severity | Status | 3DS check | Summary | Replay | Id |', '|---|---|---|---|---|---|---|---|']
    for n, (m, t, rp) in enumerate(real, 1):
        summ = ' '.join((m.get('description') or m.get('title') or '').split())[:90].replace('|', '/')
        lines.append(f"| {n} | {local(m)} | {t['severity'] or '-'} | {t['status']} | {VERIFIED.get(t.get('verified'), '-')} | "
                     f"{summ} | {verdict(rp)} | [`{m['report_id']}`](#{m['report_id']}) |")
    lines.append('')
    session = None
    for m, t, rp in sorted(real, key=lambda x: x[0].get('received_at', x[0].get('created_at', ''))):
        parts = (m.get('title') or '').split('_')
        s_ = parts[2] if len(parts) >= 4 else '-'
        if s_ != session:
            session = s_
            lines += [f'## Session {session}', '']
        d = m['_dir']
        lines += [f'<a id="{m["report_id"]}"></a>', f"### {m.get('title') or m['report_id']}", '',
                  f"- **Severity / status**: {t['severity'] or '-'} / {t['status']}" + (f" - {t['notes']}" if t.get('notes') else ''),
                  *([f"- **Checked on the 3DS**: {VERIFIED.get(t['verified'], t['verified'])}"
                     + (f" ({t['verified_at']}, build {t.get('verified_build') or '?'})" if t.get('verified_at') else
                        f" (build {t['verify_build']})" if t.get('verify_build') else '')
                     + (f" - {t['verified_note']}" if t.get('verified_note') else '')] if t.get('verified') else []),
                  f"- **Mode**: {m.get('mode', 'snapshot')}" + (f" ({m.get('timeline_frames')} frames)" if m.get('mode') == 'timeline' else ''),
                  f"- **When**: {local(m)} (console clock {m.get('created_at', '?')})",
                  f"- **Build**: {m.get('game_build') or '?'} - emulator {m.get('emulator_build') or '?'} - program {m.get('program') or '?'}",
                  f"- **Id**: `{m['report_id']}`"]
        for key, label in (('timeline', 'Replay'), ('pre_roll', 'Before the bug (10-20 s)')):
            if key in rp:
                v = rp[key]
                ok = {True: 'exact', False: 'DIVERGES', None: 'not run'}[v.get('match')]
                lines.append(f"- **{label}**: {ok}" + (f" - {v.get('error')}" if v.get('error') else ''))
        att = [a for a in ATTACHMENTS if os.path.exists(os.path.join(d, a))]
        if att:
            lines.append('- **Files**: ' + ', '.join(f'[{a}]({rel(os.path.join(d, a))})' for a in att))
        lines += ['', '> ' + ' '.join((m.get('description') or '(no description)').split()), '']
        if m.get('journal'):                            # the game's last events before it (ti3ds journal.c)
            lines += ['Just before:', '', '```', *m['journal'][-12:], '```', '']
        for name in ('screenshot.png', 'timeline.gif', 'preroll.gif'):
            if os.path.exists(os.path.join(d, name)):
                lines += [f"![{name}]({rel(os.path.join(d, name))})", '']
        lines += [f"Reproduce: `ti-3ds bugs load {m['report_id']}`" + (' (`--pre` for the moments before)' if 'pre.t3s' in att else ''), '']
    if tests:
        lines += ['## Tests (not bugs)', ''] + [f"- `{m['report_id']}` {m.get('title')}: {' '.join((m.get('description') or '').split())[:60]}" for m, t, rp in tests] + ['']
    open(out, 'w', encoding='utf-8').write('\n'.join(lines))
    return out


def collect(root):
    """Every report on the paired console's SD that the bugs root lacks (or lacks states of):
    the light part, then the states (T3SD rebuilt), then the replay; REPORT.md regenerated."""
    pair = json.load(open(PAIRING))
    def api(path):
        r = urllib.request.Request(f"http://{pair['host']}{path}", headers={'X-TI3DS-Token': pair.get('token', '')})
        return urllib.request.urlopen(r, timeout=120).read()
    def get(path, raw=True):
        d = api('/fs/' + path)
        return d if raw else json.loads(d)
    new = states = 0
    for e in get('bug-reports/', False)['entries']:
        rid = e['name']
        if not e['dir'] or rid.startswith('.'):
            continue
        names = {f['name'] for f in get(f'bug-reports/{rid}/', False)['entries']}
        if 'report.json' not in names:
            continue
        d = os.path.join(root, rid)
        if not os.path.isdir(d):
            meta = json.loads(get(f'bug-reports/{rid}/report.json'))
            light = {n: get(f'bug-reports/{rid}/{n}') for n in names if n in ATTACHMENTS and not n.endswith('.t3s')}
            write_report(root, meta, light)
            new += 1
        for n in sorted(names):
            if n.endswith('.t3s') and n in ATTACHMENTS and not os.path.exists(os.path.join(d, n)):
                attach(root, rid, n, get(f'bug-reports/{rid}/{n}'))
                states += 1
        if not os.path.exists(os.path.join(d, 'replay.json')):
            analyse(root, rid)
    pull_verdicts(root, api)
    markdown(root, os.path.join(root, 'REPORT.md'))
    return new, states


def pull_verdicts(root, api):
    """The verification menu's verdicts kept on the console (GET /verify through api(path)), in
    case the gateway was away when they were given; returns [(id, verdict, note)] applied."""
    out = []
    try:
        items = json.loads(api('/verify'))['items']
    except (OSError, ValueError, KeyError):
        return out                                      # an older app: no verification menu
    for it in items:
        if it.get('verdict') and apply_verdict(root, it['id'], it) == 200:
            out.append((it['id'], it['verdict'], it.get('note', '')))
    return out


def start_whisper(threads):
    """whisper-server for French/auto (multilingual model) and English (English-only model)."""
    exe = os.path.join(WHISPER_CPP, 'build/bin/whisper-server')
    for model, url in (('ggml-small.bin', whisper_url()), ('ggml-small.en.bin', os.environ.get('WHISPER_URL_EN', 'http://127.0.0.1:8179'))):
        path = os.path.join(WHISPER_CPP, 'models', model)
        if whisper_up(url.rstrip('/')) or not os.path.exists(path):
            continue
        port = url.rstrip('/').rsplit(':', 1)[1]
        libs = ':'.join(os.path.join(WHISPER_CPP, 'build', d) for d in ('src', 'ggml/src'))
        env = dict(os.environ, LD_LIBRARY_PATH=libs + ':' + os.environ.get('LD_LIBRARY_PATH', ''))
        subprocess.Popen([exe, '-m', path, '--host', '127.0.0.1', '--port', port, '-t', str(threads)],
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True, env=env)
        for _ in range(120):
            if whisper_up(url.rstrip('/')):
                break
            time.sleep(0.5)
        print(f'whisper-server {model} on :{port}: {"up" if whisper_up(url.rstrip("/")) else "DOWN"}', flush=True)


class Handler(BaseHTTPRequestHandler):
    root = ''

    def reply(self, status, obj):
        b = json.dumps(obj, ensure_ascii=False).encode()
        self.send_response(status)
        self.send_header('Content-Type', 'application/json; charset=utf-8')
        self.send_header('Content-Length', str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def log_message(self, fmt, *a):
        sys.stderr.write('gateway: %s %s\n' % (self.client_address[0], fmt % a))

    def authed(self):
        t = token()
        if t and self.headers.get('X-TI3DS-Token') != t:
            self.reply(401, {'error': 'missing or wrong X-TI3DS-Token (pair first: ti-3ds pair)'})
            return False
        return True

    def body(self):
        n = int(self.headers.get('Content-Length') or 0)
        if n > MAX_BODY:
            raise ValueError('body too large')
        return self.rfile.read(n)

    def do_GET(self):
        path = self.path.split('?')[0]
        if path == '/health':
            return self.reply(200, {'ok': True, 'whisper': 'up' if whisper_up() else 'down',
                                    'whisper_url': whisper_url(), 'whisper_en_url': whisper_url('en')})
        if not self.authed():
            return
        if path == '/v1/bug-reports':
            return self.reply(200, [{k: v for k, v in m.items() if k != '_dir'} for m in reports(self.root)])
        self.reply(404, {'error': 'unknown endpoint'})

    def do_PUT(self):
        path = self.path.split('?')[0]
        if not self.authed():
            return
        m = re.fullmatch(r'/v1/bug-reports/([A-Za-z0-9_-]+)/([A-Za-z0-9_.-]+)', path)
        if not m:
            return self.reply(404, {'error': 'unknown endpoint'})
        try:
            st = attach(self.root, m.group(1), m.group(2), self.body())
        except ValueError as e:
            return self.reply(400, {'error': str(e)})
        if st == 201:                                   # the replay may now have what it needs
            threading.Thread(target=analyse, args=(self.root, m.group(1)), daemon=True).start()
        return self.reply(st, {'report_id': m.group(1), 'attachment': m.group(2)} if st < 400 else
                          {'error': 'no such report' if st == 404 else 'other content already there'})

    def do_POST(self):
        path, _, query = self.path.partition('?')
        if not self.authed():
            return
        try:
            body, ctype = self.body(), self.headers.get('Content-Type', '')
            if path == '/v1/transcriptions':
                lang = re.search(r'language=([a-z]+)', query)
                lang = lang.group(1) if lang else 'auto'
                if ctype.startswith('multipart/'):
                    parts = multipart(ctype, body)
                    audio = parts.get('audio', parts.get('file', (b'', None)))[0]
                    if 'language' in parts:
                        lang = parts['language'][0].decode() or lang
                else:
                    audio = body
                try:
                    wav16 = to_16k_mono(audio)
                except (ValueError, EOFError, wave.Error, struct.error) as e:
                    return self.reply(400, {'error': f'audio: {e}'})
                try:
                    text = transcribe(wav16, lang)
                except (OSError, ValueError) as e:
                    return self.reply(503, {'error': f'Whisper unavailable at {whisper_url()}: {e}'})
                return self.reply(200, {'text': text})
            m = re.fullmatch(r'/v1/verify/([A-Za-z0-9_-]+)', path)
            if m:
                st = apply_verdict(self.root, m.group(1), parse_kv(body.decode('utf-8', 'replace')))
                if st == 200:
                    markdown(self.root, os.path.join(self.root, 'REPORT.md'))
                return self.reply(st, {'report_id': m.group(1)} if st == 200 else
                                  {'error': 'no such report' if st == 404 else 'verdict=ok|ko'})
            if path == '/v1/bug-reports':
                files = {}
                if ctype.startswith('multipart/'):
                    parts = multipart(ctype, body)
                    meta = json.loads(parts['metadata'][0].decode('utf-8'))
                    for name, (data, fname) in parts.items():
                        if name == 'metadata' or not data:
                            continue
                        files['screenshot.png' if name == 'screenshot' else (fname or name)] = data
                else:
                    meta = json.loads(body.decode('utf-8'))
                st = write_report(self.root, meta, files)
                if st == 409:
                    return self.reply(409, {'error': 'report_id reused with other content'})
                if st == 201:
                    threading.Thread(target=analyse, args=(self.root, meta['report_id']), daemon=True).start()
                return self.reply(st, {'report_id': meta['report_id']})
            self.reply(404, {'error': 'unknown endpoint'})
        except (ValueError, KeyError) as e:
            self.reply(400, {'error': str(e)})


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--port', type=int, default=8790)
    ap.add_argument('--dir', default=None, help='the bugs root (default: $TI3DS_BUGS or ti-bugs/ next to the main checkout)')
    ap.add_argument('--whisper')
    ap.add_argument('--whisper-en')
    ap.add_argument('--start-whisper', action='store_true', help="run SamWhispers' whisper-server (FR + EN)")
    ap.add_argument('--threads', type=int, default=8)
    ap.add_argument('--markdown', metavar='OUT', help='write the Markdown report and exit')
    ap.add_argument('--replay', metavar='ID', help='replay a stored report (GIF, verdict) and exit')
    ap.add_argument('--collect', action='store_true', help='pull the reports the console has and the root lacks, then exit')
    a = ap.parse_args()
    if a.whisper:
        os.environ['WHISPER_URL'] = a.whisper
    if a.whisper_en:
        os.environ['WHISPER_URL_EN'] = a.whisper_en
    if a.start_whisper:
        start_whisper(a.threads)
    a.dir = a.dir or bugs_root()
    os.makedirs(a.dir, exist_ok=True)
    if a.collect:
        n, st = collect(a.dir); print(f'{n} new reports, {st} states, index {os.path.join(a.dir, "REPORT.md")}'); return
    if a.markdown:
        print(markdown(a.dir, a.markdown)); return
    if a.replay:
        analyse(a.dir, a.replay); print(open(os.path.join(a.dir, a.replay, 'replay.json')).read()); return
    Handler.root = a.dir
    srv = ThreadingHTTPServer(('0.0.0.0', a.port), Handler)
    print(f'gateway on :{a.port}, reports in {a.dir}, whisper {whisper_url()} '
          f'({"up" if whisper_up() else "down"})', flush=True)
    srv.serve_forever()


if __name__ == '__main__':
    main()
