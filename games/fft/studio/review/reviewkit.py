"""The review tools' shared server: the page from the code folder, everything else (pictures,
lists, the user's results) from a data folder outside git; voice through SamWhispers.

  GET  /, /index.html  the tool's page (code folder)
  GET  /<file>         from the data folder (img/, duel.json, scenes.json, ...)
  POST /transcribe     a 16 kHz mono WAV -> {"text": ...} (whisper-server, French, vocabulary prompt)
  POST /result         the user's verdicts or remarks -> result-<batch|card>.json in the data folder;
                       a post holding fewer entries than the file keeps a dated copy of it first,
                       so an empty page (another tab) never wipes what was dictated
"""
import json, time, urllib.request, uuid
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

WHISPER = 'http://127.0.0.1:8178'     # SamWhispers' whisper-server (ti-3ds gateway --start-whisper)
FFT = Path(__file__).resolve().parents[2]


def default_data(name):
    """Where a tool keeps its data: games/fft/x/review/<name> (ignored by git)."""
    return FFT / 'x/review' / name


def transcribe(wav, prompt):
    b = uuid.uuid4().hex
    fields = {'temperature': '0.0', 'response_format': 'json', 'language': 'fr', 'prompt': prompt}
    seconds = max(0, len(wav) - 44) / 32000.0          # 16 kHz mono 16-bit
    ctx = int(seconds * 50) + 128                      # the encoder sized to the clip (gateway.audio_ctx)
    fields['audio_ctx'] = str(min(1500, max(512, (ctx + 63) // 64 * 64)))
    body = b''.join(f'--{b}\r\nContent-Disposition: form-data; name="{k}"\r\n\r\n{v}\r\n'.encode()
                    for k, v in fields.items())
    body += (f'--{b}\r\nContent-Disposition: form-data; name="file"; filename="a.wav"\r\n'
             'Content-Type: audio/wav\r\n\r\n').encode() + wav + f'\r\n--{b}--\r\n'.encode()
    r = urllib.request.Request(WHISPER + '/inference', data=body, method='POST',
                               headers={'Content-Type': f'multipart/form-data; boundary={b}'})
    with urllib.request.urlopen(r, timeout=120) as f:
        text = ' '.join((json.loads(f.read()).get('text') or '').split())
    return '' if text in ('[BLANK_AUDIO]', '[ Silence ]') else text


def entries(d):
    """How much a result holds: its non-empty votes, remarks, notes and general note."""
    n = 0
    for v in d.values():
        if isinstance(v, (list, dict)):
            n += sum(1 for x in (v.values() if isinstance(v, dict) else v) if x not in ('', None, {}, []))
        elif isinstance(v, str) and v.strip() and v is not d.get('at'):
            n += 1
    return n


def handler(code, data, prompt):
    class H(SimpleHTTPRequestHandler):
        def __init__(self, *a, **k):
            super().__init__(*a, directory=str(data), **k)

        def log_message(self, *a):
            pass

        def translate_path(self, path):
            if path.split('?')[0] in ('/', '/index.html'):
                return str(code / 'index.html')
            return super().translate_path(path)

        def end_headers(self):
            if not getattr(self, 'cached', False):
                self.send_header('Cache-Control', 'no-store')
            super().end_headers()

        def blob(self, body, ctype):
            self.cached = True
            self.send_response(200)
            self.send_header('Content-Type', ctype)
            self.send_header('Content-Length', str(len(body)))
            self.send_header('Cache-Control', 'max-age=3600')
            self.end_headers()
            self.wfile.write(body)

        def reply(self, status, obj):
            body = json.dumps(obj, ensure_ascii=False).encode()
            self.send_response(status)
            self.send_header('Content-Type', 'application/json')
            self.send_header('Content-Length', str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def do_POST(self):
            raw = self.rfile.read(int(self.headers.get('Content-Length') or 0))
            try:
                if self.path == '/transcribe':
                    return self.reply(200, {'text': transcribe(raw, prompt)})
                if self.path == '/result':
                    body = json.loads(raw)
                    body['at'] = time.strftime('%Y-%m-%dT%H:%M:%S')
                    key = str(body.get('batch') or body.get('card') or 'x')
                    out = data / ('result-%s.json' % key)
                    if out.exists() and entries(body) < entries(json.loads(out.read_text())):
                        (data / ('result-%s-%s.json' % (key, time.strftime('%H%M%S')))).write_text(out.read_text())
                    out.write_text(json.dumps(body, ensure_ascii=False, indent=1))
                    return self.reply(200, {'ok': True})
                return self.reply(404, {'error': 'not found'})
            except Exception as e:  # noqa: BLE001
                return self.reply(500, {'error': '%s: %s' % (type(e).__name__, e)})
    return H


def serve(port, h):
    ThreadingHTTPServer(('127.0.0.1', port), h).serve_forever()
