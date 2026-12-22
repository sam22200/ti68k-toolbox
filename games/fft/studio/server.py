"""fft-studio's server: the map module over HTTP, for the user's web client (web/index.html)
on the LAN; Claude uses the same functions through `tools/bin/fft-studio` (mapstudio.py), and
both see each other's changes through the event log (x/studio/events.jsonl, its size is the
stamp the client polls). JSON in and out, PNG for pictures, stdlib only, like ti-view.

  GET  /api/stamp                      change counter
  GET  /api/maps                       every map: light, spare depth, open notes
  GET  /api/inventory                  every map of the census: light and reasons (not ripped yet)
  GET  /api/catalog                    the rip catalogue: every map, packs, progress, next map
  GET  /api/catalog/N/history          this map's events
  GET  /api/scene-maps                 the Scènes menu: the maps only scenes use, with their scenes
  GET  /api/thumbs/N.png               the map's thumbnail (404 until `fft-studio catalog --thumbs`)
  GET  /api/maps/N                     record + verdict
  GET  /api/maps/N/img/ps1|ti|shipped|heat/R.png   a panel (?units=0, ?look={json} a variant)
  GET  /api/maps/N/kit/R.bin           view R's look kit (look.kit_bytes, ?units=0): the page
                                       computes every look from it (web/lookkit.js)
  GET  /api/events?tail=50             the last events
  GET  /api/jobs/ID                    a job's state and result
  POST /api/maps/N/annotations         {view: 'ti:2', x, y, text, kind, region?} (x, y null: the whole
                                       map; region [[x, y], ...]: an outlined area)
  POST /api/maps/N/annotations/ID      {text?, state?}  (a reply, done / open)
  POST /api/maps/N/ask                 {what: note|notes|looks, note?}: a request to Claude (ms.ask)
  POST /api/maps/N/decisions           {key, value, state?, note?, confidence?}
  POST /api/maps/N/decisions/KEY       {state: approved|locked|rejected}
  POST /api/maps/N/units               {units: [...]}
  POST /api/maps/N/measure             {underside: keep|drop} -> {job}
  POST /api/catalog/N/progress         {state: todo|wip|ripped|approved|shipped, note?}
  POST /api/maps/N/open                give a catalogue map its record (it opens in the views)
  POST /api/maps/N/apply|variants|auto|visibility  {rot?} -> {job}
  POST /api/maps/N/undo|redo           the last decision change undone / redone
  POST /api/maps/N/push-3ds            {host?} -> {job}: the map on the 3DS Studio screen
  POST /api/maps/N/trial               -> {job}: rip into the trial route, 6 v 6 on ti3ds-pc with
                                       rotation, recorded as rec['trial'] (one trial at a time)
  POST /api/maps/N/ship|unship         -> {job}: the map into its chapter's package as a route
                                       (studio/ship.py), its state in rec['ship']
  POST /api/3ds/pull                   {host?} -> {job}: the 3DS's notes into the records
  GET  /api/3ds                        the console: its Studio state, the sync's on/off
  POST /api/3ds/show                   {map}: show that map on the console (the sync follows
                                       the web client; without `serve --3ds`, a push job)
  POST /api/transcribe                 audio (wav/webm/ogg) -> {text}: SamWhispers via the
                                       ti3ds gateway (a voice note from the web client)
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
import items
import mapstudio as ms

WEB = Path(__file__).resolve().parent / 'web'
JOBS = {}
SYNC = {}            # the 3DS sync thread's host when `serve --3ds` runs it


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
            if p == '/lookkit.js':                   # the look computed in the page
                return self.send(200, (WEB / 'lookkit.js').read_bytes(), 'text/javascript; charset=utf-8')
            if p == '/api/stamp':
                return self.send(200, dict(stamp=ms.stamp()))
            if p == '/api/items':                    # the common catalogue (items.py, STUDIO_CORE S2)
                return self.send(200, items.api(q['id'][0]))
            if p == '/api/maps':
                return self.send(200, ms.maps())
            if p == '/api/inventory':
                return self.send(200, dict(ms.inventory(), depth_max=ms.DEPTH_MAX))
            if p == '/api/catalog':
                return self.send(200, cat.catalog())
            if p == '/api/scene-maps':
                return self.send(200, cat.scene_maps())
            if p == '/api/effects':                  # the Eau / Météo menus (effects.py)
                import effects
                return self.send(200, effects.catalogue())
            m = re.fullmatch(r'/api/effects/gif/(\w+)', p)
            if m:                                    # an effect's review GIF (x/, local only)
                import effects
                e = effects.BY_ID['fx_water'].get(m[1]) or effects.BY_ID['fx_weather'].get(m[1])
                f = ms.FFT / 'x/studio-review' / e['gif'] if e else None
                return self.send(200, f.read_bytes(), 'image/gif') if f and f.exists() else self.send(404, dict(error='no GIF'))
            m = re.fullmatch(r'/api/catalog/(\d+)/history', p)
            if m:
                return self.send(200, cat.history(int(m[1])))
            m = re.fullmatch(r'/api/thumbs/(\d+)\.png', p)
            if m:
                t = cat.thumb_path(int(m[1]))
                return self.send(200, t.read_bytes(), 'image/png') if t.exists() else self.send(404, dict(error='no thumbnail'))
            if p == '/api/3ds':
                import tds
                if not SYNC.get('host'):                 # no sync: the console is not polled
                    return self.send(200, dict(console={}, sync=False))
                try:
                    st = tds.state(SYNC['host'], timeout=3)
                except Exception as e:
                    st = dict(error=str(e))
                return self.send(200, dict(console=st, sync=bool(SYNC.get('host')), host=tds.target(SYNC.get('host'))[0]))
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
                import look, trial, ship
                rec = ms.record(n)                # + the trial's Résultat rows, the proposed look in force
                return self.send(200, dict(record=rec, verdict=ms.verdict(n), look_name=look.current_name(n, rec),
                                           trial_report=trial.report(rec['trial']) if rec.get('trial') else None,
                                           ship_report=ship.report(rec.get('ship'))))
            m = re.fullmatch(r'/api/maps/(\d+)/effects', p)
            if m:                                    # each effect priced on the map (effects.prices)
                import effects
                return self.send(200, effects.prices(int(m[1])))
            m = re.fullmatch(r'/api/maps/(\d+)/duel', p)
            if m:                                    # the blind duel: the round to judge, no names
                import duel
                return self.send(200, dict(duel=duel.view(int(m[1]))))
            m = re.fullmatch(r'/api/maps/(\d+)/kit/(\d)\.bin', p)
            if m:
                import look
                return self.send(200, look.kit_bytes(int(m[1]), int(m[2]), q.get('units', ['1'])[0] != '0'),
                                 'application/octet-stream')
            m = re.fullmatch(r'/api/maps/(\d+)/img/(ps1|ti|shipped|heat)/(\d)\.png', p)
            if m:
                units = q.get('units', ['1'])[0] != '0'
                if m[2] == 'heat':
                    import visibility
                    return self.send(200, ms.png(visibility.heatmap(int(m[1]), int(m[3]))), 'image/png')
                params = json.loads(q['look'][0]) if 'look' in q else None
                return self.send(200, ms.png(ms.picture(int(m[1]), m[2], int(m[3]), units, params)), 'image/png')
            return self.send(404, dict(error='no route ' + p))
        if p == '/api/transcribe':
            import tds
            n = int(self.headers.get('Content-Length') or 0)
            return self.send(200, tds.transcribe(self.rfile.read(n), self.headers.get('Content-Type', '')))
        b = self.body()
        if p == '/api/3ds/pull':
            import tds
            return self.send(200, job(tds.pull, b.get('host')))
        if p == '/api/3ds/show':
            import tds
            if SYNC.get('host'):
                tds.FOLLOW[SYNC['host']] = int(b['map'])
                return self.send(200, dict(state='queued', sync=True))
            return self.send(200, job(tds.push, int(b['map']), b.get('host')))
        m = re.fullmatch(r'/api/maps/(\d+)/(open|apply|variants|auto|visibility|undo|redo|push-3ds|trial|ship|unship)', p)
        if m:
            n, what, who = int(m[1]), m[2], b.get('author', 'user')
            if what == 'open':
                return self.send(200, ms.open_map(n, who))
            if what in ('undo', 'redo'):
                return self.send(200, (ms.undo if what == 'undo' else ms.redo)(n, who))
            if what == 'apply':
                import build
                return self.send(200, job(build.apply, n, who))
            if what == 'variants':
                import look
                return self.send(200, job(look.grid, n, int(b.get('rot', 0))))
            if what == 'auto':
                import look
                return self.send(200, job(lambda: {k: v for k, v in look.auto(n, int(b.get('rot', 0)), who).items()
                                                   if k != 'ranked'}))
            if what == 'visibility':
                import visibility
                return self.send(200, job(lambda: {k: v for k, v in visibility.measure(n).items() if k != 'rows'}))
            if what == 'push-3ds':
                import tds
                return self.send(200, job(tds.push, n, b.get('host')))
            if what == 'trial':
                import trial
                if not trial.LOCK.acquire(blocking=False):
                    return self.send(409, dict(error='un essai tourne déjà'))

                def run():
                    try:
                        res = trial.trial(n, who)
                        return dict(passed=res['passed'], lines=res['lines'])
                    finally:
                        trial.LOCK.release()
                return self.send(200, job(run))
            if what in ('ship', 'unship'):            # the packages and ti3ds-pc are the trial's too
                import ship, trial
                if not trial.LOCK.acquire(blocking=False):
                    return self.send(409, dict(error='un essai ou une livraison tourne déjà'))

                def run():
                    try:
                        return (ship.ship if what == 'ship' else ship.unship)(n, who)
                    finally:
                        trial.LOCK.release()
                return self.send(200, job(run))
        m = re.fullmatch(r'/api/maps/(\d+)/effects/(auto|pick|clear|draw)', p)
        if m:                                 # the effect proposals: five sets in the budget, one taken
            import effects
            n = int(m[1])
            if m[2] == 'draw':                # the random draws: another weather, another design
                return self.send(200, effects.redraw(n, b.get('what', 'design'), b.get('scroll') or None, b.get('weather') or None,
                                                    b.get('moment') or None))
            if m[2] == 'pick':
                return self.send(200, effects.pick(n, int(b['i']), b.get('author', 'user')))
            return self.send(200, effects.propose(n, effects.auto(n) if m[2] == 'auto' else [], 'auto'))
        m = re.fullmatch(r'/api/maps/(\d+)/ask', p)
        if m:                                 # a request to the open Claude session (ms.ask)
            return self.send(200, ms.ask(int(m[1]), b['what'], b.get('note'), b.get('author', 'user')))
        m = re.fullmatch(r'/api/maps/(\d+)/duel/(start|vote|undo|clear)', p)
        if m:
            import duel
            n, what = int(m[1]), m[2]
            if what == 'start':
                duel.start(n, author=b.get('author', 'user'))
            elif what == 'vote':
                duel.vote(n, b['choice'], b.get('at'), b.get('author', 'user'))
            else:
                getattr(duel, what)(n)
            return self.send(200, dict(duel=duel.view(n)))
        m = re.fullmatch(r'/api/catalog/(\d+)/progress', p)
        if m:
            return self.send(200, cat.set_progress(int(m[1]), b['state'], b.get('author', 'user'), b.get('note', '')))
        m = re.fullmatch(r'/api/maps/(\d+)/(annotations|decisions|units|measure)(?:/(\w+))?', p)
        if not m:
            return self.send(404, dict(error='no route ' + p))
        n, what, sub = int(m[1]), m[2], m[3]
        if what == 'annotations' and sub is None:
            return self.send(200, ms.annotate(n, b['view'], None if b.get('x') is None else int(b['x']),
                                              None if b.get('y') is None else int(b['y']), b['text'],
                                              b.get('kind', 'fix'), b.get('author', 'user'), b.get('region')))
        if what == 'annotations':
            return self.send(200, ms.reply(n, int(sub), b.get('text', ''), b.get('author', 'user'),
                                           b.get('state')))
        if what == 'decisions' and sub is None:
            return self.send(200, ms.decide(n, b['key'], b['value'], b.get('author', 'user'),
                                            b.get('state'), b.get('note', ''), confidence=b.get('confidence')))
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
        import ledger
        ledger.VIA.set('web')             # the decision ledger's `via`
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


def lan_ip():
    import socket
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        try:
            s.connect(('10.255.255.255', 1))
            return s.getsockname()[0]
        except OSError:
            return '127.0.0.1'


def start(three_ds=False, host=None, loop=True):
    """What runs beside the web client: the renders warmed, the 3DS sync thread (loop=False:
    the hub runs the Studios' one loop, sync3ds.py, and this only names the console)."""
    def warm():                     # the renders are cached; the first visit should not wait
        for m in ms.opened():
            for rot in range(4):
                try:
                    ms.source_view(m, rot)
                    ms.ti_view(m, rot)  # the verdicts' views: the 3DS list asks every map's
                except Exception as e:
                    print('warm %d/%d: %s' % (m, rot, e), flush=True)
    threading.Thread(target=warm, daemon=True).start()
    if three_ds:
        import tds
        SYNC['host'] = tds.target(host)[0]
        if not loop:
            return
        threading.Thread(target=tds.sync, args=(SYNC['host'],),
                         kwargs=dict(log=lambda t: print(t, flush=True)), daemon=True).start()
        print('fft-studio: 3DS sync with %s' % SYNC['host'], flush=True)


def serve(port, three_ds=False, host=None):
    """The map Studio alone on its port (the hub, hub.py, serves the four Studios)."""
    start(three_ds, host)
    server = ThreadingHTTPServer(('0.0.0.0', port), Handler)
    print('fft-studio: http://%s:%d/' % (lan_ip(), port), flush=True)
    server.serve_forever()
