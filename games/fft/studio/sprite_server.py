"""The Sprite Studio's server (studio/SPRITE_STUDIO.md): spritestudio.py over HTTP for the
user's web client (web/sprites.html) on the LAN; Claude uses the same functions through
`tools/bin/fft-sprites`. Its own port (8096 by default) and process: it never touches the map
Studio's server. JSON in and out, PNG for pictures, stdlib only.

  GET  /                                   the page
  GET  /api/stamp                          change counter (the event log's size)
  GET  /api/catalogue                      every character: chapters, family, verdicts, notes
  GET  /api/characters/KEY                 the character page (spritestudio.character)
  GET  /api/characters/KEY/ps1/POSE.png    the PS1 pose (reconstruction), ?pal=N
  GET  /api/characters/KEY/ti/POSE.png     the TI pose (16 x 26, LCD greys, alpha)
  GET  /api/thumbs/SHEET.png               a sheet's idle frame
  GET  /api/events?tail=50                 the last events
  GET  /api/characters/KEY/look            the knobs, the look in force and its record
  GET  /api/characters/KEY/look.png        many poses under a look: ?poses=9,10&look=JSON
                                           &sweep=KNOB&zoom=3&bg=0..2; X-Look-Info header (JSON)
  GET  /api/characters/KEY/look/cost       measured bytes under a look: ?poses=&look=
  POST /api/characters/KEY/look            {look}: the user's look (approved)
  POST /api/characters/KEY/verdict         {pose, verdict: kept|dropped|null, costume?, note?}
  POST /api/characters/KEY/approve         {pose, costume?}
  POST /api/characters/KEY/shift           {pose, dx, dy}: the user's shift of a pose in its cell (S7)
  POST /api/characters/KEY/notes           {text, pose?, anim?}
  POST /api/characters/KEY/notes/ID        {text?, done?}
  POST /api/characters/KEY/ask             {what: note|notes, note?}: a request to Claude
  POST /api/characters/KEY/undo | redo     the last change undone / done again
"""
import json
import re
import traceback
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, unquote, urlparse

import items
import spritestudio as ss

WEB = Path(__file__).resolve().parent / 'web'


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def send(self, code, body, ctype='application/json', headers=None):
        if not isinstance(body, bytes):
            body = json.dumps(body, ensure_ascii=False, default=list).encode()
        self.send_response(code)
        for k, v in (headers or {}).items():
            self.send_header(k, v)
        self.send_header('Content-Type', ctype)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'max-age=600' if ctype == 'image/png' and not headers else 'no-store')
        self.end_headers()
        self.wfile.write(body)

    def body(self):
        n = int(self.headers.get('Content-Length') or 0)
        return json.loads(self.rfile.read(n) or b'{}')

    def route(self, method):
        u = urlparse(self.path)
        q = parse_qs(u.query)
        p = unquote(u.path).rstrip('/') or '/'
        if method == 'GET':
            if p == '/':
                return self.send(200, (WEB / 'sprites.html').read_bytes(), 'text/html; charset=utf-8')
            if p == '/api/stamp':
                return self.send(200, dict(stamp=ss.stamp()))
            if p == '/api/items':                    # the common catalogue (items.py, STUDIO_CORE S2)
                return self.send(200, items.api(q['id'][0]))
            if p == '/api/catalogue':
                return self.send(200, ss.catalogue())
            if p == '/api/events':
                return self.send(200, ss.events(int(q.get('tail', ['50'])[0])))
            m = re.fullmatch(r'/api/thumbs/(\d+)\.png', p)
            if m:
                return self.send(200, ss.thumb(int(m[1])), 'image/png')
            m = re.fullmatch(r'/api/characters/(\w+)', p)
            if m:
                return self.send(200, ss.character(m[1]))
            m = re.fullmatch(r'/api/characters/(\w+)/look(\.png|/cost)?', p)
            if m:
                key = m[1]
                if not m[2]:
                    lk = ss.look_of(key)
                    return self.send(200, dict(knobs=ss.LOOK_KNOBS, shipped=ss.units.LOOK, look=lk,
                                               look_id=ss.look_id(lk), record=ss.record(key).get('look')))
                pids = [x for x in q.get('poses', [''])[0].split(',') if x]
                look = json.loads(q['look'][0]) if q.get('look') else None
                if m[2] == '/cost':
                    return self.send(200, ss.look_cost(key, pids, look))
                img, info = ss.look_sheet(key, pids, look, sweep=q.get('sweep', [None])[0] or None,
                                          zoom=int(q.get('zoom', ['3'])[0]), bg=int(q.get('bg', ['0'])[0]))
                head = dict(rows=[dict(fail=r['fail'], cut=sum(r['cut'].values()), ncut=len(r['cut']))
                                  for r in info['rows']])
                return self.send(200, img, 'image/png', {'X-Look-Info': json.dumps(head)})
            m = re.fullmatch(r'/api/characters/(\w+)/(ps1|ti)/([\w:]+)\.png', p)
            if m:
                i = ss.person(m[1])['canonical']
                if m[2] == 'ps1':
                    a = ss.ps1_rgba(i, m[3], int(q.get('pal', ['0'])[0]))
                    box = q.get('box', [''])[0]
                    x0, y0, x1, y1 = (ss.bbox(i, [m[3]]) if box == 'auto' else [int(v) for v in box.split(',')]
                                      if box else (0, 0, ss.CANVAS, ss.CANVAS))
                    a = a[y0:y1, x0:x1]
                else:
                    a = ss.ti_rgba(i, m[3])
                return self.send(200, ss.png(a), 'image/png')
            return self.send(404, dict(error='no route'))
        b = self.body()
        m = re.fullmatch(r'/api/characters/(\w+)/look', p)
        if m:
            lk = ss.set_look(m[1], b.get('look') or {}, by='user', note=b.get('note'))
            return self.send(200, dict(look=lk, look_id=ss.look_id(lk)))
        m = re.fullmatch(r'/api/characters/(\w+)/shift', p)
        if m:
            ss.set_shift(m[1], b['pose'], b.get('dx', 0), b.get('dy', 0), by='user')
            return self.send(200, dict(ok=True))
        m = re.fullmatch(r'/api/characters/(\w+)/(undo|redo)', p)
        if m:
            ss.undo(m[1], m[2])
            return self.send(200, dict(ok=True))
        m = re.fullmatch(r'/api/characters/(\w+)/ask', p)
        if m:
            return self.send(200, ss.ask(m[1], b['what'], b.get('note'), 'user'))
        m = re.fullmatch(r'/api/characters/(\w+)/(verdict|approve|notes)(?:/(\d+))?', p)
        if not m:
            return self.send(404, dict(error='no route'))
        key, what, nid = m[1], m[2], m[3]
        if what == 'verdict':
            ss.decide(key, b['pose'], b.get('verdict'), by='user', note=b.get('note'),
                      costume=bool(b.get('costume')))
            return self.send(200, dict(ok=True))
        if what == 'approve':
            ss.approve(key, b['pose'], costume=bool(b.get('costume')))
            return self.send(200, dict(ok=True))
        if nid:
            return self.send(200, ss.reply(key, nid, b.get('text', ''), by='user', done=bool(b.get('done'))))
        return self.send(200, dict(id=ss.annotate(key, b['text'], pose=b.get('pose'), anim=b.get('anim'))))

    def do_GET(self):
        self._safe('GET')

    def do_POST(self):
        import ledger
        ledger.VIA.set('web')             # the decision ledger's `via`
        self._safe('POST')

    def _safe(self, method):
        try:
            self.route(method)
        except KeyError as e:
            self.send(404, dict(error=str(e)))
        except (ValueError, StopIteration) as e:
            self.send(400, dict(error=str(e) or type(e).__name__))
        except Exception as e:                       # the page shows it; the server keeps running
            traceback.print_exc()
            self.send(500, dict(error='%s: %s' % (type(e).__name__, e)))


def start(tds_host=None):
    """With tds_host ('' the paired console): the 3DS sync thread."""
    if tds_host is not None:
        import threading
        import sprite_tds
        threading.Thread(target=sprite_tds.sync, args=(tds_host or None,),
                         kwargs=dict(log=lambda m: print(m, flush=True)), daemon=True).start()


def serve(port=8096, host='0.0.0.0', tds_host=None):
    """The web client; with tds_host ('' the paired console) the 3DS sync beside it."""
    start(tds_host)
    httpd = ThreadingHTTPServer((host, port), Handler)
    print('Sprite Studio on http://%s:%d/' % (host, port), flush=True)
    httpd.serve_forever()
