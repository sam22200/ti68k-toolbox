"""Batch approval over HTTP (batch.py), under /batch/ on the one Studio server (hub.py).

  GET  /                                 the page (web/batch.html)
  GET  /api/stamp                        change counter
  GET  /api/batches                      every batch, newest first (summary)
  GET  /api/batches/ID                   the record, each item's live state, the draw replayed
  POST /api/batches/ID/items/I           {value: approve|reject, words?}: one item judged
  POST /api/batches/ID/block             {words?}: the rest of the block approved (sample all approved)

The pictures are the Studios' own (maps/…, sprites/…, scenes/…, effects/… on the hub).
"""
import json
import re
import traceback
from http.server import BaseHTTPRequestHandler
from pathlib import Path

import batch

WEB = Path(__file__).resolve().parent / 'web'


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

    def do_GET(self):
        p = self.path.partition('?')[0]
        try:
            if p in ('/', '/index.html'):
                return self.send(200, (WEB / 'batch.html').read_bytes(), 'text/html; charset=utf-8')
            if p == '/api/stamp':
                return self.send(200, dict(stamp=batch.stamp()))
            if p == '/api/batches':
                return self.send(200, [batch.summary(r) for r in reversed(batch.all_batches())])
            m = re.fullmatch(r'/api/batches/(b\d+)', p)
            if m:
                return self.send(200, batch.view(m[1]))
            return self.send(404, dict(error='not found'))
        except FileNotFoundError:
            return self.send(404, dict(error='no such batch'))
        except Exception as e:          # noqa: BLE001
            traceback.print_exc()
            return self.send(500, dict(error='%s: %s' % (type(e).__name__, e)))

    def do_POST(self):
        import ledger
        ledger.VIA.set('web')
        p = self.path.partition('?')[0]
        try:
            b = self.body()
            m = re.fullmatch(r'/api/batches/(b\d+)/items/(\d+)', p)
            if m:
                return self.send(200, batch.judge(m[1], int(m[2]), b.get('value'), 'user', b.get('words')))
            m = re.fullmatch(r'/api/batches/(b\d+)/block', p)
            if m:
                return self.send(200, batch.approve_block(m[1], 'user', b.get('words')))
            return self.send(404, dict(error='not found'))
        except (ValueError, KeyError) as e:
            return self.send(400, dict(error=str(e)))
        except FileNotFoundError:
            return self.send(404, dict(error='no such batch'))
        except Exception as e:          # noqa: BLE001
            traceback.print_exc()
            return self.send(500, dict(error='%s: %s' % (type(e).__name__, e)))
