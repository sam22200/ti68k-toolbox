"""Pack I's budget allocator over HTTP (allocator.py, P1-M4), under /budget/ on the hub.

  GET  /                 the page (web/allocator.html)
  GET  /api/plan         the ranking with the line in force ({computing: true} while the
                         poses are measured, ~2.5 min the first time)
  POST /api/line         {keep, words?}: the user moves the line (approved, decision ledger)
"""
import json
import threading
import traceback
from http.server import BaseHTTPRequestHandler
from pathlib import Path

import allocator

WEB = Path(__file__).resolve().parent / 'web'
_job = dict(thread=None, error=None)


def _measure():
    try:
        allocator.rows()
        _job['error'] = None
    except Exception as e:              # noqa: BLE001
        traceback.print_exc()
        _job['error'] = '%s: %s' % (type(e).__name__, e)


def _ready():
    """The rows cached for today's records, else a measurement started in the background."""
    f = allocator._cache_file()
    if f.exists() and json.loads(f.read_text()).get('signature') == '1 %s' % allocator._signature():
        return True
    if _job['thread'] is None or not _job['thread'].is_alive():
        _job['thread'] = threading.Thread(target=_measure, daemon=True)
        _job['thread'].start()
    return False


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

    def do_GET(self):
        p = self.path.partition('?')[0]
        try:
            if p in ('/', '/index.html'):
                return self.send(200, (WEB / 'allocator.html').read_bytes(), 'text/html; charset=utf-8')
            if p == '/api/plan':
                if not _ready():
                    return self.send(200, dict(computing=True, error=_job['error']))
                return self.send(200, allocator.plan())
            return self.send(404, dict(error='not found'))
        except Exception as e:          # noqa: BLE001
            traceback.print_exc()
            return self.send(500, dict(error='%s: %s' % (type(e).__name__, e)))

    def do_POST(self):
        import ledger
        ledger.VIA.set('web')
        p = self.path.partition('?')[0]
        try:
            n = int(self.headers.get('Content-Length') or 0)
            b = json.loads(self.rfile.read(n) or b'{}')
            if p == '/api/line':
                return self.send(200, allocator.set_line(b['keep'], 'user', b.get('words')))
            return self.send(404, dict(error='not found'))
        except (ValueError, KeyError) as e:
            return self.send(400, dict(error=str(e)))
        except Exception as e:          # noqa: BLE001
            traceback.print_exc()
            return self.send(500, dict(error='%s: %s' % (type(e).__name__, e)))
