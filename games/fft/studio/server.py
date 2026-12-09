"""fft-studio's server: the map module over HTTP, for the user's web client (web/index.html)
on the LAN; Claude uses the same functions through `tools/bin/fft-studio` (mapstudio.py), and
both see each other's changes through the event log (x/studio/events.jsonl, its size is the
stamp the client polls). JSON in and out, PNG for pictures, stdlib only, like ti-view.

  GET  /api/stamp                      change counter
  GET  /api/maps                       every map: light, spare depth, open notes
  GET  /api/inventory                  every map of the census: light and reasons (not ripped yet)
  GET  /api/catalog                    the rip catalogue: every map, packs, progress, next map
  GET  /api/catalog/N/history          this map's events
  GET  /api/thumbs/N.png               the map's thumbnail (404 until `fft-studio catalog --thumbs`)
  GET  /api/maps/N                     record + verdict
  GET  /api/maps/N/img/ps1|ti/R.png    a panel (?units=0 without the preview units)
  GET  /api/events?tail=50             the last events
  GET  /api/jobs/ID                    a job's state and result
  POST /api/maps/N/annotations         {view: 'ti:2', x, y, text, kind}
  POST /api/maps/N/annotations/ID      {text?, state?}  (a reply, done / open)
  POST /api/maps/N/decisions           {key, value, state?, note?}
  POST /api/maps/N/decisions/KEY       {state: approved|locked|rejected}
  POST /api/maps/N/units               {units: [...]}
  POST /api/maps/N/measure             {underside: keep|drop} -> {job}
  POST /api/catalog/N/progress         {state: todo|wip|ripped|approved|shipped, note?}
"""
import json
import re
import threading
import traceback
import uuid
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

import catalog as cat
import mapstudio as ms

WEB = Path(__file__).resolve().parent / 'web'
JOBS = {}


def job(fn, *args, **kw):
    jid = uuid.uuid4().hex[:8]
    JOBS[jid] = dict(id=jid, state='running', result=None, error=None)

    def run():
        try:
            JOBS[jid]['result'] = fn(*args, **kw)
            JOBS[jid]['state'] = 'done'
        except Exception as e:
            JOBS[jid].update(state='failed', error='%s: %s' % (type(e).__name__, e))
            ms.event('job-failed', job=jid, error=str(e))
    threading.Thread(target=run, daemon=True).start()
    return JOBS[jid]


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
        u = urlparse(self.path)
        q = parse_qs(u.query)
        p = u.path.rstrip('/') or '/'
        if method == 'GET':
            if p == '/':
                return self.send(200, (WEB / 'index.html').read_bytes(), 'text/html; charset=utf-8')
            if p == '/api/stamp':
                return self.send(200, dict(stamp=ms.stamp()))
            if p == '/api/maps':
                return self.send(200, ms.maps())
            if p == '/api/inventory':
                return self.send(200, dict(ms.inventory(), depth_max=ms.DEPTH_MAX))
            if p == '/api/catalog':
                return self.send(200, cat.catalog())
            m = re.fullmatch(r'/api/catalog/(\d+)/history', p)
            if m:
                return self.send(200, cat.history(int(m[1])))
            m = re.fullmatch(r'/api/thumbs/(\d+)\.png', p)
            if m:
                t = cat.thumb_path(int(m[1]))
                return self.send(200, t.read_bytes(), 'image/png') if t.exists() else self.send(404, dict(error='no thumbnail'))
            if p == '/api/events':
                n = int(q.get('tail', ['50'])[0])
                try:
                    lines = ms.EVENTS.read_text().splitlines()[-n:]
                except FileNotFoundError:
                    lines = []
                return self.send(200, [json.loads(x) for x in lines])
            m = re.fullmatch(r'/api/jobs/(\w+)', p)
            if m:
                return self.send(200 if m[1] in JOBS else 404, JOBS.get(m[1], {}))
            m = re.fullmatch(r'/api/maps/(\d+)', p)
            if m:
                n = int(m[1])
                return self.send(200, dict(record=ms.record(n), verdict=ms.verdict(n)))
            m = re.fullmatch(r'/api/maps/(\d+)/img/(ps1|ti)/(\d)\.png', p)
            if m:
                units = q.get('units', ['1'])[0] != '0'
                return self.send(200, ms.png(ms.picture(int(m[1]), m[2], int(m[3]), units)), 'image/png')
            return self.send(404, dict(error='no route ' + p))
        b = self.body()
        m = re.fullmatch(r'/api/catalog/(\d+)/progress', p)
        if m:
            return self.send(200, cat.set_progress(int(m[1]), b['state'], b.get('author', 'user'), b.get('note', '')))
        m = re.fullmatch(r'/api/maps/(\d+)/(annotations|decisions|units|measure)(?:/(\w+))?', p)
        if not m:
            return self.send(404, dict(error='no route ' + p))
        n, what, sub = int(m[1]), m[2], m[3]
        if what == 'annotations' and sub is None:
            return self.send(200, ms.annotate(n, b['view'], int(b['x']), int(b['y']), b['text'],
                                              b.get('kind', 'fix'), b.get('author', 'user')))
        if what == 'annotations':
            return self.send(200, ms.reply(n, int(sub), b.get('text', ''), b.get('author', 'user'),
                                           b.get('state')))
        if what == 'decisions' and sub is None:
            return self.send(200, ms.decide(n, b['key'], b['value'], b.get('author', 'user'),
                                            b.get('state'), b.get('note', '')))
        if what == 'decisions':
            ms.set_state(n, sub, b['state'], b.get('author', 'user'))
            return self.send(200, ms.record(n)['decisions'][sub])
        if what == 'units':
            ms.set_units(n, b['units'], b.get('author', 'user'))
            return self.send(200, dict(ok=True))
        if what == 'measure':
            return self.send(200, job(ms.measure, n, b['underside'], b.get('author', 'user')))

    def do_GET(self):
        self.handle_one('GET')

    def do_POST(self):
        self.handle_one('POST')

    def handle_one(self, method):
        try:
            self.route(method)
        except (BrokenPipeError, ConnectionResetError):
            pass                    # the page moved on before the answer: nothing to do
        except (ValueError, KeyError, StopIteration) as e:
            self.send(400, dict(error='%s: %s' % (type(e).__name__, e)))
        except Exception as e:
            traceback.print_exc()
            self.send(500, dict(error='%s: %s' % (type(e).__name__, e)))


def serve(port):
    import socket
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        try:
            s.connect(('10.255.255.255', 1))
            ip = s.getsockname()[0]
        except OSError:
            ip = '127.0.0.1'
    def warm():                     # the renders are cached; the first visit should not wait
        for m in ms.SHIPPED:
            for rot in range(4):
                try:
                    ms.source_view(m, rot)
                except Exception as e:
                    print('warm %d/%d: %s' % (m, rot, e), flush=True)
    threading.Thread(target=warm, daemon=True).start()
    server = ThreadingHTTPServer(('0.0.0.0', port), Handler)
    print('fft-studio: http://%s:%d/' % (ip, port), flush=True)
    server.serve_forever()
