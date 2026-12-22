"""Blind look duel (port 8293): per map, the PS1 reconstruction and two TI looks, the user picks one
per view, dictates why, then gives a note per map and a global one.

    tools/pyenv/bin/python games/fft/studio/review/look-duel/serve.py [PORT] [DATA]

DATA (default games/fft/x/review/look-duel) holds duel.json and img/ from fetch.py, and the
verdicts, result-<batch>.json.
"""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import reviewkit as rk

# The "boost": whisper's initial prompt biases it towards the words of a look review.
PROMPT = ("Proposition 1, proposition 2. Je préfère la proposition 1 parce que le contraste est meilleur. "
          "Proposition 2 : trop de noir, trop clair, trop fade, gris foncé, gris clair, blanc, murs, sol, "
          "toits, pierre, herbe, briques, contours, silhouettes, traits, ombres, lisible, illisible, bruit, "
          "texture, vue, carte, Golgorand, Zaland, Lionel, Zirekile, Bariaus, Araguay.")

port = int(sys.argv[1]) if len(sys.argv) > 1 else 8293
data = Path(sys.argv[2]) if len(sys.argv) > 2 else rk.default_data('look-duel')
rk.serve(port, rk.handler(Path(__file__).resolve().parent, data, PROMPT))
