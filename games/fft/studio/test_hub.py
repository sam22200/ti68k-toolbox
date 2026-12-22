#!/usr/bin/env python3
"""The one Studio server (hub.py, STUDIO_CORE.md S3): a prefix goes to its Studio's own
handler without the prefix, a bare prefix gets its slash, / lists the Studios, an old port
redirects to the same page on the hub. Stub Studios, a real HTTP server on a free port.

usage: test_hub.py        (make -C games/fft studio-test)
"""
import http.client
import sys
import threading
import types
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import hub  # noqa: E402


class Echo(BaseHTTPRequestHandler):
    """A Studio that answers with the path it was given and the method."""
    def log_message(self, *a):
        pass

    def reply(self, method):
        body = ('%s %s' % (method, self.path)).encode()
        self.send_response(200)
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        self.reply('GET')

    def do_POST(self):
        n = int(self.headers.get('Content-Length') or 0)
        self.rfile.read(n)
        self.reply('POST')


def ask(port, method, path, body=None):
    c = http.client.HTTPConnection('127.0.0.1', port, timeout=5)
    c.request(method, path, body=body)
    r = c.getresponse()
    return r.status, r.getheader('Location'), r.read().decode()


def main():
    sys.modules['echo_studio'] = types.SimpleNamespace(Handler=Echo)
    hub.STUDIOS = dict(maps=('echo_studio', 'Cartes'), scenes=('echo_studio', 'Scènes'))
    srv = ThreadingHTTPServer(('127.0.0.1', 0), hub.Hub)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    port = srv.server_address[1]
    assert ask(port, 'GET', '/maps/api/maps/56?k=1')[::2] == (200, 'GET /api/maps/56?k=1')
    assert ask(port, 'GET', '/maps/')[::2] == (200, 'GET /')
    assert ask(port, 'GET', '/maps/?map=56')[::2] == (200, 'GET /?map=56')
    assert ask(port, 'POST', '/scenes/api/scenes/001/decisions', b'{"key": "view"}')[::2] == (200, 'POST /api/scenes/001/decisions')
    assert ask(port, 'GET', '/maps')[:2] == (301, '/maps/')
    assert ask(port, 'GET', '/maps?map=56')[:2] == (301, '/maps/?map=56')
    st, _, page = ask(port, 'GET', '/')
    assert st == 200 and 'href="/maps/"' in page and 'href="/scenes/"' in page and 'Chantier' in page
    st, _, page = ask(port, 'GET', '/studios')
    assert st == 200 and 'href="/maps/"' in page and 'Chantier' not in page
    assert ask(port, 'GET', '/api/stamp')[0] == 404
    # the connection's handler is the hub again after a Studio answered (keep-alive safe)
    assert ask(port, 'GET', '/scenes/x')[::2] == (200, 'GET /x')
    # an old port: the same page on the hub
    old = ThreadingHTTPServer(('127.0.0.1', 0), hub.redirector('scenes'))
    threading.Thread(target=old.serve_forever, daemon=True).start()
    st, loc, _ = ask(old.server_address[1], 'GET', '/?scene=01c')
    assert st == 301 and loc == 'http://127.0.0.1:%d/scenes/?scene=01c' % hub.PORT, loc
    srv.shutdown()
    old.shutdown()
    print('hub: prefixes, slash, index, old ports: OK')


if __name__ == '__main__':
    main()
