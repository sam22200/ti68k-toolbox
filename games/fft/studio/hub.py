"""One server for the four Studios (STUDIO_CORE.md, step S3): maps, sprites, scenes and
combat effects on one port, each under its own prefix (/maps/, /sprites/, /scenes/,
/effects/). A request goes to that Studio's own handler with the prefix taken off, so each
Studio keeps its routes; / is the chapter's worksite (chantier.py, P1-M3) with the Studios
on top, /studios the plain list. The Studios' old ports answer with a redirect to
the same page here, so old bookmarks and links keep working.

    fft-studio serve [--3ds] [--host IP:8089]     (tools/bin/fft-studio)
"""
import importlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

PORT = 8091
WEB = Path(__file__).resolve().parent / 'web'
# prefix: (module with its Handler, name on the page)
STUDIOS = dict(maps=('server', 'Cartes'), sprites=('sprite_server', 'Sprites'),
               scenes=('sceneserver', 'Scènes'), effects=('fxserver', 'Effets de combat'),
               batch=('batchserver', 'Lots à valider'), budget=('allocserver', 'Budget du pack I'))
OLD_PORTS = dict(sprites=8096, scenes=8093, effects=8095)    # the map Studio's was already 8091

PAGE = """<!doctype html><html lang="fr"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1"><title>FFT Studio</title>
<style>body{font:16px system-ui,sans-serif;background:#16181c;color:#e8e6e1;margin:40px}
a{display:block;margin:12px 0;padding:16px 20px;border:1px solid #3a3f47;border-radius:8px;
color:#e8e6e1;text-decoration:none;max-width:420px}a:hover{border-color:#8fb3ff}</style></head>
<body><h1>FFT Studio</h1>%s</body></html>"""


def split(path):
    """(studio, the path inside it) of a request path; studio None for the hub's own."""
    head, sep, rest = path.lstrip('/').partition('/')
    name = head.partition('?')[0]
    if name not in STUDIOS:
        return None, path
    return name, '/' + rest if sep else None      # None: '/maps' without its slash


class Hub(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def answer(self, code, body=b'', ctype='text/html; charset=utf-8', location=None):
        self.send_response(code)
        if location:
            self.send_header('Location', location)
        self.send_header('Content-Type', ctype)
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def dispatch(self, method):
        name, inner = split(self.path)
        if name is None:
            p = self.path.partition('?')[0]
            if p in ('', '/'):                     # the chapter's worksite (P1-M3), the Studios on top
                return self.answer(200, (WEB / 'chantier.html').read_bytes())
            if p == '/studios':
                links = ''.join('<a href="/%s/">%s</a>' % (k, v[1]) for k, v in STUDIOS.items())
                return self.answer(200, (PAGE % links).encode())
            if p == '/api/chantier':
                import json
                import chantier
                q = dict(x.split('=', 1) for x in self.path.partition('?')[2].split('&') if '=' in x)
                body = dict(chantier.cached(int(q.get('chapter', 1))),
                            studios=[dict(prefix=k, name=v[1]) for k, v in STUDIOS.items()])
                return self.answer(200, json.dumps(body, ensure_ascii=False).encode(), 'application/json')
            return self.answer(404, b'not found')
        if inner is None:                          # relative links need the trailing slash
            rest = self.path[len(name) + 1:]
            return self.answer(301, location='/%s/%s' % (name, rest))
        self.path = inner
        self.__class__ = importlib.import_module(STUDIOS[name][0]).Handler
        try:
            getattr(self, 'do_' + method)()
        finally:
            self.__class__ = Hub

    def do_GET(self):
        self.dispatch('GET')

    def do_POST(self):
        self.dispatch('POST')


def redirector(name):
    """A handler for a Studio's old port: every request moved to the hub, same page."""
    class Moved(BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def do_GET(self):
            host = (self.headers.get('Host') or 'localhost').rpartition(':')[0] or 'localhost'
            self.send_response(301)
            self.send_header('Location', 'http://%s:%d/%s%s' % (host, PORT, name, self.path))
            self.send_header('Content-Length', '0')
            self.end_headers()
        do_POST = do_GET
    return Moved


def serve(port=PORT, three_ds=False, host=None, redirects=True):
    """The four Studios on one port, with each Studio's background work: the map Studio's
    warmed renders and, with three_ds, the 3DS sync loop (sync3ds.py) and the effects' own
    (fxtds.sync: four polls a second, and a film holds it for seconds)."""
    import threading
    for mod, _ in STUDIOS.values():
        importlib.import_module(mod)               # a broken Studio fails here, not at its first page
    import server
    server.start(three_ds, host, loop=False)
    import lookposes
    import spritestudio
    spritestudio.AFTER_LOOK = lookposes.approved   # a look approved: its poses in one batch
    if three_ds:                                    # the Studios' one 3DS loop (S5)
        import sync3ds
        threading.Thread(target=sync3ds.loop, args=(server.SYNC['host'],),
                         kwargs=dict(log=lambda t: print(t, flush=True)), daemon=True).start()
        import fxtds
        threading.Thread(target=fxtds.sync, args=(server.SYNC['host'],),
                         kwargs=dict(log=lambda t: print(t, flush=True)), daemon=True).start()
        print('FFT Studio: 3DS sync with %s (maps, sprites, scenes, effects)' % server.SYNC['host'], flush=True)
    if redirects:
        for name, old in OLD_PORTS.items():
            try:
                srv = ThreadingHTTPServer(('0.0.0.0', old), redirector(name))
            except OSError as e:                    # a Studio still running alone there
                print('hub: port %d busy (%s): no redirect for /%s/' % (old, e.strerror, name), flush=True)
                continue
            threading.Thread(target=srv.serve_forever, daemon=True).start()
    httpd = ThreadingHTTPServer(('0.0.0.0', port), Hub)
    print('FFT Studio: http://%s:%d/  (%s)' % (server.lan_ip(), port, ', '.join('/%s/' % k for k in STUDIOS)), flush=True)
    httpd.serve_forever()
