"""Scene review (port 8294): the PS1 reconstruction and the real TI player's film side by side,
line by line, with dictated remarks per line and a general note.

    tools/pyenv/bin/python games/fft/studio/review/scene-notes/serve.py [PORT] [DATA]

DATA (default games/fft/x/review/scene-notes) holds scenes.json from build.py and the remarks,
result-<card>.json. The films are read in place from the scene worktree scenes.json names:
  GET /ps1/S/N.jpg  PS1 picture N       GET /ti/S/N.png  TI frame N (four greys, 160x100)
"""
import io, json, re, sys
from pathlib import Path
import numpy as np
from PIL import Image
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import reviewkit as rk

PROMPT = ("Remarques sur une scène de Final Fantasy Tactics : Ramza, Delita, Alma, Teta, Zalbag, Dycedarg, "
          "Golagros, Gafgarion, Agrias, Ovelia, Wiegraf, Algus, Milleuda, chocobo, Igros, Orbonne, Mandalia, "
          "Zeakden. Le scroll, le cadrage, la pose, le sprite, le portrait, la réplique, la boîte de dialogue, "
          "le ciel, le sol, l'acteur apparaît, disparaît, mal placé, trop tôt, trop tard, le décor, l'arbre, "
          "la PS1, la TI.")
GREY = np.array([255, 170, 85, 0], np.uint8)          # film value 0 = white ... 3 = black

port = int(sys.argv[1]) if len(sys.argv) > 1 else 8294
data = Path(sys.argv[2]) if len(sys.argv) > 2 else rk.default_data('scene-notes')
LIST = json.loads((data / 'scenes.json').read_text())
SRC, IDS, FILMS = Path(LIST['src']), {s['id'] for s in LIST['scenes']}, {}
Base = rk.handler(Path(__file__).resolve().parent, data, PROMPT)


class H(Base):
    def do_GET(self):
        m = re.fullmatch(r'/(ps1|ti)/(\w{3})/(\d+)\.(jpg|png)', self.path.split('?')[0])
        if not m:
            return super().do_GET()
        side, sid, i = m[1], m[2], int(m[3])
        if sid not in IDS:
            return self.send_error(404)
        if side == 'ps1':
            f = SRC / sid / 'ps1/frames' / ('%05d.jpg' % i)
            return self.blob(f.read_bytes(), 'image/jpeg') if f.exists() else self.send_error(404)
        if sid not in FILMS:
            FILMS[sid] = np.load(SRC / sid / 'ti-real/frames.npy', mmap_mode='r')
        if not 0 <= i < len(FILMS[sid]):
            return self.send_error(404)
        buf = io.BytesIO()
        Image.fromarray(GREY[np.asarray(FILMS[sid][i])]).save(buf, 'PNG')
        return self.blob(buf.getvalue(), 'image/png')


rk.serve(port, H)
