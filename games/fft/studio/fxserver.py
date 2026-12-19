"""The Effects Studio's server (EFFECT_STUDIO.md): fxstudio.py over HTTP for the web client
(web/effects.html), on the LAN, port 8095 by default (map Studio 8091, scenes 8093, sprites
8096). JSON in and out, stdlib only, like the map Studio's server.

  GET  /                                the page
  GET  /api/catalogue                   {rows, summary, categories}
  GET  /api/effects/ID/reel.gif         PS1 | TI side by side at x1 (x/, local only)
  GET  /api/effects/ID/thumb.png        the PS1 film's busiest frame
  GET  /api/jobs/ID                     a job's state
  POST /api/effects/ID/film             -> {job}: both sides filmed again
  POST /api/3ds/push                    {ids?, host?} -> {job}: list and films to the console
  GET  /api/batch                       the batch's progress (batch.json) and its log's tail
  POST /api/batch                       {retry?} -> {job}: every stageable asset filmed (E2)
  GET  /api/groups                      the measured look-alike groups (groups.json)
"""
import json
import re
import threading
import traceback
import uuid
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlparse

import fxstudio as F

WEB = Path(__file__).resolve().parent / 'web'
JOBS = {}
FILM_LOCK = threading.Lock()          # one film at a time: the carrier and the PS1 core are heavy


def job(fn, *args, **kw):
    jid = uuid.uuid4().hex[:8]
    JOBS[jid] = dict(id=jid, state='running', result=None, error=None)

    def run():
        try:
            JOBS[jid]['result'] = fn(*args, **kw)
            JOBS[jid]['state'] = 'done'
        except Exception as e:
            traceback.print_exc()
            JOBS[jid].update(state='failed', error='%s: %s' % (type(e).__name__, e))
    threading.Thread(target=run, daemon=True).start()
    return JOBS[jid]


def batch_state():
    """batch.json (written by fxstudio.batch, from this server or the CLI) and the log."""
    import time
    f = F.OUT / 'batch.json'
    try:
        st = json.loads(f.read_text()) if f.exists() else {}
    except ValueError:                   # written at this very moment
        st = {}
    st['running'] = bool(st) and st.get('current') is not None and time.time() - f.stat().st_mtime < 900
    log = F.OUT / 'batch.log'
    st['log'] = [l for l in log.read_text(errors='replace').splitlines()
                 if 'LUT' not in l and 'sub-par' not in l][-6:] if log.exists() else []
    return st


def thumb(key):
    """The PS1 film's frame farthest from its first one: where the effect is."""
    d = F.film_dir(key) / 'ps1'
    t = F.film_dir(key) / 'thumb.png'
    if t.exists() or not d.exists():
        return t
    import numpy as np
    from PIL import Image
    fr = sorted(d.glob('p*.png'))
    if not fr:
        return t
    a0 = np.asarray(Image.open(fr[0]).convert('L'), dtype=np.int16)
    best = max(fr[::4], key=lambda f: np.abs(np.asarray(Image.open(f).convert('L'), dtype=np.int16) - a0).mean())
    im = Image.open(best).convert('RGB')
    im.resize((im.width // 2, im.height // 2)).save(t)
    return t


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def send(self, code, body, ctype='application/json'):
        if not isinstance(body, bytes):
            body = json.dumps(body, ensure_ascii=False).encode()
        self.send_response(code)
        self.send_header('Content-Type', ctype)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        self.wfile.write(body)

    def body(self):
        n = int(self.headers.get('Content-Length') or 0)
        return json.loads(self.rfile.read(n) or b'{}')

    def route(self, method):
        p = urlparse(self.path).path.rstrip('/') or '/'
        if method == 'GET':
            if p == '/':
                return self.send(200, (WEB / 'effects.html').read_bytes(), 'text/html; charset=utf-8')
            if p == '/api/catalogue':
                rows = F.catalogue()
                return self.send(200, dict(rows=rows, summary=F.summary(rows), rate=F.RATE,
                                           categories={k: v[0] for k, v in F.CATEGORIES.items()},
                                           tiers=F.TIERS))
            m = re.fullmatch(r'/api/effects/([\w-]+)/(reel\.gif|thumb\.png)', p)
            if m:
                f = thumb(m[1]) if m[2] == 'thumb.png' else F.film_dir(m[1]) / m[2]
                ctype = 'image/gif' if m[2].endswith('gif') else 'image/png'
                return self.send(200, f.read_bytes(), ctype) if f.exists() else self.send(404, dict(error='not filmed'))
            if p == '/api/batch':
                return self.send(200, batch_state())
            if p == '/api/groups':
                return self.send(200, F.groups())
            m = re.fullmatch(r'/api/jobs/(\w+)', p)
            if m:
                return self.send(200 if m[1] in JOBS else 404, JOBS.get(m[1], {}))
            return self.send(404, dict(error='no route ' + p))
        b = self.body()
        m = re.fullmatch(r'/api/effects/([\w-]+)/film', p)
        if m:
            def run(key=m[1]):
                with FILM_LOCK:
                    return F.film(key)
            return self.send(200, job(run))
        if p == '/api/batch':
            if batch_state()['running']:
                return self.send(409, dict(error='un lot tourne déjà'))

            def run_batch(retry=bool(b.get('retry'))):
                with FILM_LOCK:
                    with open(F.OUT / 'batch.log', 'a') as log:
                        return F.batch(retry=retry, log=lambda m: print(m, file=log, flush=True))
            return self.send(200, job(run_batch))
        if p == '/api/3ds/push':
            return self.send(200, job(F.push_3ds, b.get('ids'), b.get('host')))
        return self.send(404, dict(error='no route ' + p))

    def do_GET(self):
        self._safe('GET')

    def do_POST(self):
        self._safe('POST')

    def _safe(self, method):
        try:
            self.route(method)
        except Exception as e:
            traceback.print_exc()
            self.send(500, dict(error='%s: %s' % (type(e).__name__, e)))


def serve(port=8095, host='0.0.0.0'):
    srv = ThreadingHTTPServer((host, port), Handler)
    print('Effects Studio: http://%s:%d/' % (host, port), flush=True)
    srv.serve_forever()
