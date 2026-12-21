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
  GET  /api/coverage                    the unripped effects and the planned banks that could play them
  GET  /api/forgotten                   unplanned effects no planned bank covers: Claude's suggestions
  GET  /api/effects/ID/detail           E3-E5: record, variants, cycles, covers, E5's plan (nothing written)
  GET  /api/effects/ID/variants/N/ti.gif  a variant's TI film
GET  /api/effects/ID/layers.png       the layers' sheet (a row an emitter, x/)
POST /api/effects/ID/layer            {inst, title, core?}: the user names a layer
POST /api/effects/ID/ai               {state, summary?, family?, head?, ...}: the user's word
                                      on Claude's look (fxai.decide)
  POST /api/effects/ID/decide           {value, variant?, share_with?, note?}: the user's verdict
  POST /api/effects/ID/approve          the user takes Claude's proposal
  POST /api/effects/ID/note             {text}: a note of the user's
  POST /api/effects/ID/variant          {name, args, pool?} -> {job}: recorded and filmed
  POST /api/effects/ID/cycles           {variant?} -> {job}: the 68000's cycles (E4)
  POST /api/effects/ID/ask              {what?}: « Rendus par Claude », a request to the open session
E5 (writing effects.json) is never reachable from here: it takes the user's explicit
request in words (`fft-effects ship ID --apply`).
"""
import json
import re
import threading
import traceback
import uuid
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlparse

import fxdecide as D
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
                rows = D.enrich(F.catalogue())
                return self.send(200, dict(rows=rows, summary=F.summary(rows), rate=F.RATE,
                                           categories=__import__('fxcatalog').labels(),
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
            if p == '/api/coverage':
                f = F.OUT / 'coverage.json'
                return self.send(200, json.loads(f.read_text()) if f.exists() else dict(effects=[]))
            m = re.fullmatch(r'/api/effects/(E\d+)/similar', p)
            if m:
                import fxcatalog
                return self.send(200, dict(ids=fxcatalog.similar(m[1], top=60)))
            if p == '/api/game-effects':
                import fxcatalog
                g = fxcatalog.game_effects()
                return self.send(200, dict(effects=g, labels=fxcatalog.labels(), summary=fxcatalog.summary(g)))
            if p == '/api/forgotten':
                return self.send(200, D.forgotten(25))
            m = re.fullmatch(r'/api/effects/(E\d+)/detail', p)
            if m:
                return self.send(200, D.detail(m[1]))
            m = re.fullmatch(r'/api/effects/(E\d+)/variants/([\w.-]+)/ti\.gif', p)
            if m:
                f = D.variant_dir(m[1], m[2]) / 'ti.gif'
                return self.send(200, f.read_bytes(), 'image/gif') if f.exists() else self.send(404, dict(error='not filmed'))
            m = re.fullmatch(r'/api/effects/(E\d+)/layers\.png', p)
            if m:
                import fxlayers
                f = fxlayers.layers_dir(m[1]) / 'sheet.png'
                return self.send(200, f.read_bytes(), 'image/png') if f.exists() else self.send(404, dict(error='no layers'))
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
        m = re.fullmatch(r'/api/effects/(E\d+)/share', p)
        if m:
            import fxcatalog
            import ledger
            ledger.VIA.set('web')
            played, bank = fxcatalog.share_pick(m[1], b['with'])
            return self.send(200, dict(played=played, bank=bank))
        m = re.fullmatch(r'/api/effects/(E\d+)/category', p)
        if m:
            import fxcatalog
            import ledger
            ledger.VIA.set('web')
            return self.send(200, dict(category=fxcatalog.set_category(m[1], b['value'])))
        m = re.fullmatch(r'/api/effects/(E\d+)/ai', p)
        if m:
            import fxai
            import ledger
            ledger.VIA.set('web')
            st = b.pop('state')
            return self.send(200, fxai.decide(m[1], st, by='user', **{k: v for k, v in b.items()
                                                                     if k in ('shape', 'motion', 'element', 'scale',
                                                                              'summary', 'family', 'head')}))
        m = re.fullmatch(r'/api/effects/(E\d+)/layer', p)
        if m:                          # the user's title for a layer
            import fxlayers
            return self.send(200, fxlayers.set_title(m[1], b['inst'], b['title'], by='user', core=b.get('core')))
        m = re.fullmatch(r'/api/effects/(E\d+)/ask', p)
        if m:                          # « Rendus par Claude »: waits for the open session
            return self.send(200, D.ask(m[1], b.get('what') or 'variants'))
        m = re.fullmatch(r'/api/effects/(E\d+)/(decide|approve|note|variant|cycles)', p)
        if m:
            import ledger
            ledger.VIA.set('web')
            eid, act = m[1], m[2]
            if act == 'decide':
                return self.send(200, D.decide(eid, b['value'], 'user', b.get('variant') or None,
                                               b.get('share_with') or None, b.get('note') or None))
            if act == 'approve':
                return self.send(200, D.approve(eid))
            if act == 'note':
                return self.send(200, dict(id=D.annotate(eid, b['text'])))
            if act == 'variant':
                args = b['args'].split() if isinstance(b['args'], str) else list(b['args'])
                D.add_variant(eid, b['name'], args, b.get('pool') or 'fx', by='user')

                def run_variant(name=b['name']):
                    with FILM_LOCK:
                        return D.film_variant(eid, name)
                return self.send(200, job(run_variant))
            import fxcycles

            def run_cycles(variant=b.get('variant')):
                with FILM_LOCK:
                    return {k: v for k, v in fxcycles.measure(eid, variant).items() if k != 'per_frame'}
            return self.send(200, job(run_cycles))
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
