#!/usr/bin/env python3
"""src/audio_layout.h: where the battle's fields are, for audio.c, from games/fft/tools/state_layout.c.
    audio_layout.py           rewrites the header after a change of State (the app is then rebuilt)
    audio_layout.py --check   1 when it no longer matches the game: the 3DS would play no battle sound"""
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / 'games/fft/tools'))
import fftmem                                                                   # noqa: E402

src, out = (HERE / 'src/audio.c').read_text(), HERE / 'src/audio_layout.h'
used = set(re.findall(r'\bL_(\w+)', src))
used |= {'State__' + f for f in re.findall(r'\b[BH]\((\w+)\)', src)}
used |= {'Unit__' + f for f in re.findall(r'\bU[BH]\([^,()]+(?:\(\w+\))?, (\w+)\)', src)}
lay = fftmem.layout()
text = ('/* written by audio_layout.py from games/fft/tools/state_layout.c: do not edit */\n'
        + ''.join(f'#define L_{k} {lay[k]}\n' for k in sorted(used & set(lay))))
if '--check' in sys.argv:
    ok = out.exists() and out.read_text() == text
    print('audio layout:', 'as the game' if ok else 'STALE: tools/ti3ds/audio_layout.py, then rebuild the app')
    sys.exit(not ok)
out.write_text(text)
print(out.name, len(text.splitlines()) - 1, 'offsets')
