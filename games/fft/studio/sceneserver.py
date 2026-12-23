"""The Scene Studio's server (SCENE_STUDIO.md): studio/scenestudio.py over HTTP for the user's web
client (web/scenes.html), on the LAN, port 8093 (the map Studio keeps 8091). Claude uses the
same functions through `tools/bin/fft-scenes`; both see each other's changes through
x/studio/scenes/events.jsonl, whose size the page polls. Stdlib only, like server.py.

  GET  /api/stamp                       change counter
  GET  /api/scenes                      the catalogue: every census scene, what exists
  GET  /api/scenes/S                    record + timeline (the films' lines and anchors)
  GET  /api/scenes/S/view/ps1|ti/R.png  the scene map's view R (?trim={json} a preview)
  GET  /api/scenes/S/gates              the three preconditions of a scene rip (view, characters, poses)
  GET  /api/scenes/S/frame              the TI window in force (decision or default)
  GET  /api/scenes/S/rip.png            the ripped picture (after POST rip)
  GET  /api/scenes/S/ps1/N.jpg          PS1 picture N of the film
  GET  /api/scenes/S/ti/N.png           TI frame N of the film
  GET  /api/jobs/ID                     a job's state
  POST /api/scenes/S/decisions          {key: view|trim|frame|staging, value}  (the user's: approved)
  POST /api/scenes/S/decisions/KEY      {state: approved|locked|rejected}
  POST /api/scenes/S/notes              {text, t?, side: ps1|ti|both|map, x?, y?, line?}
  POST /api/scenes/S/notes/ID           {text?, state?}
  POST /api/scenes/S/ask                {what: note|notes, note?}: a request to Claude
  POST /api/scenes/S/undo | redo        the last decision change undone / done again
  POST /api/scenes/S/record             -> {job}: both films again (PS1 ~15 s, TI ~40 s)
  POST /api/scenes/S/rip                -> {job}: the one-view rip, measured
"""
import json
import re
import threading
import traceback
import uuid
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

import items
import scenestudio as sc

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
            traceback.print_exc()
            JOBS[jid].update(state='failed', error='%s: %s' % (type(e).__name__, e))
            sc.event('job-failed', job=jid, error=str(e))
    threading.Thread(target=run, daemon=True).start()
    return JOBS[jid]


def both(sid):
    sc.record_ps1(sid)
    if sid in sc.TI_SCENES:
        sc.film_ti(sid)
    return sc.timeline(sid)


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def send(self, code, body, ctype='application/json', cache=False):
        if not isinstance(body, bytes):
            body = json.dumps(body, ensure_ascii=False).encode()
        self.send_response(code)
        self.send_header('Content-Type', ctype)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'max-age=300' if cache else 'no-store')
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
                return self.send(200, (WEB / 'scenes.html').read_bytes(), 'text/html; charset=utf-8')
            if p == '/api/stamp':
                return self.send(200, dict(stamp=sc.stamp()))
            if p == '/api/items':                    # the common catalogue (items.py, STUDIO_CORE S2)
                return self.send(200, items.api(q['id'][0]))
            if p == '/api/scenes':
                return self.send(200, sc.catalogue())
            m = re.fullmatch(r'/api/jobs/(\w+)', p)
            if m:
                return self.send(200 if m[1] in JOBS else 404, JOBS.get(m[1], {}))
            m = re.fullmatch(r'/api/scenes/(\w+)', p)
            if m:
                s = m[1]
                return self.send(200, dict(scene=sc.scene(s), record=dict(sc.record(s), rip=sc.rip_report(s)), timeline=sc.timeline(s),
                                           ti_source=sc.TI_SCENES.get(s, {}).get('note'), ti_why=sc.ti_why(s), map_text=sc.map_text(s),
                                           weather=sc.weather_text(sc.record(s)['decisions']['weather'].get('value')),
                                           roster=sc.roster_text(sc.scene(s)['roster'])))
            m = re.fullmatch(r'/api/scenes/(\w+)/gates', p)
            if m:
                return self.send(200, sc.gates(m[1]))
            m = re.fullmatch(r'/api/scenes/(\w+)/cast', p)
            if m:
                return self.send(200, sc.cast(m[1]))
            m = re.fullmatch(r'/api/scenes/(\w+)/frame', p)
            if m:
                return self.send(200, sc.frame_value(m[1]))
            m = re.fullmatch(r'/api/scenes/(\w+)/view/(ps1|ti)/(\d)\.png', p)
            if m:
                trim = json.loads(q['trim'][0]) if 'trim' in q else 'record'
                return self.send(200, sc.png(sc.view_picture(m[1], m[2], int(m[3]), trim)), 'image/png')
            m = re.fullmatch(r'/api/scenes/(\w+)/rip\.png', p)
            if m:
                f = sc.WORK / m[1] / 'rip/picture.png'
                return self.send(200, f.read_bytes(), 'image/png') if f.exists() else self.send(404, {})
            m = re.fullmatch(r'/api/scenes/(\w+)/(ps1|ti)/(\d+)\.(jpg|png)', p)
            if m:
                f = sc.frame_path(m[1], m[2], int(m[3]))
                if not f.exists():
                    return self.send(404, dict(error='no frame'))
                return self.send(200, f.read_bytes(), 'image/jpeg' if m[2] == 'ps1' else 'image/png', cache=True)
            return self.send(404, dict(error='no route ' + p))
        b = self.body()
        m = re.fullmatch(r'/api/scenes/(\w+)/decisions', p)
        if m:
            return self.send(200, sc.decide(m[1], b['key'], b.get('value'), b.get('author', 'user'), b.get('note', '')))
        m = re.fullmatch(r'/api/scenes/(\w+)/decisions/(\w+)', p)
        if m:
            sc.set_state(m[1], m[2], b['state'], b.get('author', 'user'))
            return self.send(200, sc.record(m[1])['decisions'][m[2]])
        m = re.fullmatch(r'/api/scenes/(\w+)/notes', p)
        if m:
            return self.send(200, sc.annotate(m[1], b['text'], b.get('t'), b.get('side', 'both'),
                                              b.get('author', 'user'), b.get('x'), b.get('y'), b.get('line')))
        m = re.fullmatch(r'/api/scenes/(\w+)/(undo|redo)', p)
        if m:
            sc.undo(m[1], m[2])
            return self.send(200, sc.record(m[1]))
        m = re.fullmatch(r'/api/scenes/(\w+)/ask', p)
        if m:
            return self.send(200, sc.ask(m[1], b['what'], b.get('note'), b.get('author', 'user')))
        m = re.fullmatch(r'/api/scenes/(\w+)/notes/(\d+)', p)
        if m:
            return self.send(200, sc.reply(m[1], int(m[2]), b.get('text', ''), b.get('author', 'user'), b.get('state')))
        m = re.fullmatch(r'/api/scenes/(\w+)/(record|rip)', p)
        if m:
            return self.send(200, job(both if m[2] == 'record' else sc.rip, m[1]))
        return self.send(404, dict(error='no route ' + p))

    def do_GET(self):
        self.safe('GET')

    def do_POST(self):
        import ledger
        ledger.VIA.set('web')             # the decision ledger's `via`
        self.safe('POST')

    def safe(self, method):
        try:
            self.route(method)
        except (KeyError, ValueError, StopIteration) as e:
            self.send(400, dict(error='%s: %s' % (type(e).__name__, e)))
        except Exception as e:
            traceback.print_exc()
            self.send(500, dict(error='%s: %s' % (type(e).__name__, e)))


def serve(port=sc.PORT):
    import socket
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        try:
            s.connect(('10.255.255.255', 1))
            ip = s.getsockname()[0]
        except OSError:
            ip = '127.0.0.1'
    server = ThreadingHTTPServer(('0.0.0.0', port), Handler)
    print('fft-scenes: http://%s:%d/' % (ip, port), flush=True)
    server.serve_forever()
