#!/usr/bin/env python3
"""gateway.py checks (make test): a fake whisper-server answers /inference; a WAV at the 3DS's
16364 Hz is resampled to 16 kHz mono and transcribed; bug reports are created (201), repeated (200),
refused when the id is reused with other content (409), stored with their PNG and exported to
Markdown; the pairing token is enforced; a fix verdict from the 3DS lands in triage.json."""
import io
import json
import os
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.request
import wave
from http.server import BaseHTTPRequestHandler, HTTPServer

HERE = os.path.dirname(os.path.abspath(__file__))
GATEWAY = os.path.join(os.path.dirname(HERE), 'gateway.py')
fails = 0
seen = {}


def check(name, ok, detail=''):
    global fails
    print(f"{'ok  ' if ok else 'FAIL'} {name}{(': ' + str(detail)) if detail else ''}")
    fails += not ok


class FakeWhisper(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        self.send_response(200); self.end_headers(); self.wfile.write(b'whisper')

    def do_POST(self):
        body = self.rfile.read(int(self.headers.get('Content-Length') or 0))
        if b'RIFF' not in body:
            self.send_response(400); self.end_headers(); return
        w = wave.open(io.BytesIO(body[body.index(b'RIFF'):]))
        seen['rate'], seen['ch'] = w.getframerate(), w.getnchannels()
        out = json.dumps({'text': ' hello\n from the 3DS '}).encode()
        self.send_response(200); self.send_header('Content-Length', str(len(out))); self.end_headers()
        self.wfile.write(out)


def port():
    s = socket.socket(); s.bind(('127.0.0.1', 0)); p = s.getsockname()[1]; s.close(); return p


def call(gp, method, path, body=None, ctype=None, token=None):
    r = urllib.request.Request(f'http://127.0.0.1:{gp}{path}', data=body, method=method)
    if ctype:
        r.add_header('Content-Type', ctype)
    if token:
        r.add_header('X-TI3DS-Token', token)
    try:
        with urllib.request.urlopen(r, timeout=30) as f:
            return f.status, json.loads(f.read() or b'{}')
    except urllib.error.HTTPError as e:
        return e.code, json.loads(e.read() or b'{}')


def multipart(meta, png=None):
    b = 'XyZ'
    out = (f'--{b}\r\nContent-Disposition: form-data; name="metadata"\r\n\r\n').encode() + json.dumps(meta).encode()
    if png:
        out += (f'\r\n--{b}\r\nContent-Disposition: form-data; name="screenshot"; filename="s.png"\r\n'
                'Content-Type: image/png\r\n\r\n').encode() + png
    return out + f'\r\n--{b}--\r\n'.encode(), f'multipart/form-data; boundary={b}'


def main():
    wp, gp = port(), port()
    threading.Thread(target=HTTPServer(('127.0.0.1', wp), FakeWhisper).serve_forever, daemon=True).start()
    tmp = tempfile.mkdtemp(prefix='ti3ds-gw-')
    home = os.path.join(tmp, 'home')
    os.makedirs(os.path.join(home, '.config/ti3ds'))
    json.dump({'token': 'tok123'}, open(os.path.join(home, '.config/ti3ds/pairing.json'), 'w'))
    env = dict(os.environ, HOME=home, WHISPER_URL=f'http://127.0.0.1:{wp}', WHISPER_URL_EN=f'http://127.0.0.1:{wp}')
    gw = subprocess.Popen([sys.executable, GATEWAY, '--port', str(gp), '--dir', os.path.join(tmp, 'reports')],
                          env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        for _ in range(50):
            try:
                call(gp, 'GET', '/health'); break
            except OSError:
                time.sleep(0.1)
        st, h = call(gp, 'GET', '/health')
        check('/health sees whisper', st == 200 and h.get('whisper') == 'up', h)
        buf = io.BytesIO()
        with wave.open(buf, 'wb') as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(16364)
            w.writeframes(struct.pack('<16364h', *([1000, -1000] * 8182)))
        st, r = call(gp, 'POST', '/v1/transcriptions?language=en', buf.getvalue(), 'audio/wav')
        check('no token refused', st == 401)
        st, r = call(gp, 'POST', '/v1/transcriptions?language=en', buf.getvalue(), 'audio/wav', 'tok123')
        check('transcription: 16364 Hz -> 16 kHz mono, text normalised', st == 200 and r.get('text') == 'hello from the 3DS'
              and seen.get('rate') == 16000, (st, r, seen))
        st, r = call(gp, 'POST', '/v1/transcriptions', b'', 'audio/wav', 'tok123')
        check('empty audio: explicit error', st == 400, r)
        png = b'\x89PNG\r\n\x1a\n' + b'\0' * 32
        meta = {'report_id': 'abcdef12', 'title': 'fft_03-12_KQZ_01', 'description': 'Ramza bloqué', 'created_at': '2026-12-03T10:00:00'}
        body, ct = multipart(meta, png)
        st1, _ = call(gp, 'POST', '/v1/bug-reports', body, ct, 'tok123')
        st2, _ = call(gp, 'POST', '/v1/bug-reports', body, ct, 'tok123')
        body3, ct3 = multipart(dict(meta, description='autre'), png)
        st3, _ = call(gp, 'POST', '/v1/bug-reports', body3, ct3, 'tok123')
        check('bug report 201, retry 200, other content 409', (st1, st2, st3) == (201, 200, 409), (st1, st2, st3))
        d = os.path.join(tmp, 'reports', 'abcdef12')
        md = open(os.path.join(tmp, 'reports', 'REPORT.md'), encoding='utf-8').read()
        time.sleep(0.5)
        check('stored with its PNG, Markdown export', os.path.exists(os.path.join(d, 'screenshot.png'))
              and 'Ramza bloqué' in md and 'abcdef12/screenshot.png' in md)
        st_ = b'T3S1' + b'\0' * 60
        def put(name, data, tok='tok123'):
            r = urllib.request.Request(f'http://127.0.0.1:{gp}/v1/bug-reports/abcdef12/{name}', data=data, method='PUT')
            r.add_header('X-TI3DS-Token', tok)
            try:
                return urllib.request.urlopen(r, timeout=30).status
            except urllib.error.HTTPError as e:
                return e.code
        codes = (put('state.t3s', st_), put('state.t3s', st_), put('state.t3s', st_ + b'x'), put('evil.sh', b'x'))
        check('state attached later: 201, same 200, other 409, unknown name 400', codes == (201, 200, 409, 400)
              and os.path.exists(os.path.join(d, 'state.t3s')), codes)
        verdict = 'verdict=ko\nnote=toujours bloqué\nat=2026-12-04T10:00:00\nbuild=fix-1\n'.encode()
        v1 = call(gp, 'POST', '/v1/verify/abcdef12', verdict, 'text/plain', 'tok123')[0]
        v2 = call(gp, 'POST', '/v1/verify/abcdef12', verdict, 'text/plain', 'tok123')[0]
        v3 = call(gp, 'POST', '/v1/verify/nosuch99', verdict, 'text/plain', 'tok123')
        v4 = call(gp, 'POST', '/v1/verify/abcdef12', verdict, 'text/plain')[0]
        t = json.load(open(os.path.join(d, 'triage.json'), encoding='utf-8'))
        md = open(os.path.join(tmp, 'reports', 'REPORT.md'), encoding='utf-8').read()
        check('fix verdict: 200, resent once in the history, unknown 404 "no such report", token, REPORT.md',
              (v1, v2, v3[0], v4) == (200, 200, 404, 401) and v3[1].get('error') == 'no such report'
              and t.get('verified') == 'ko' and t.get('verified_note') == 'toujours bloqué' and len(t['verifications']) == 1
              and '| KO |' in md and 'Checked on the 3DS**: KO' in md, (v1, v2, v3, v4, t))
    finally:
        gw.kill()
    print('all passed' if not fails else f'{fails} failed')
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
