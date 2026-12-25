#!/usr/bin/env python3
"""src/audio_layout.h: where the battle's and the other screens' fields are, for audio.c,
audio_screens.c and journal.c, from audio_layout.c. build-3ds.sh runs it, so an app is always the current
game's; nothing of the game's own build or checks does.
    audio_layout.py           rewrites the header when a structure of the game has changed
    audio_layout.py --check   1 when it no longer matches the game: the 3DS would stay silent there"""
import hashlib
import json
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT, out = HERE.parents[1], HERE / 'src/audio_layout.h'
src, screens = ((HERE / 'src' / f).read_text() for f in ('audio.c', 'audio_screens.c'))
src += (HERE / 'src/journal.c').read_text()
used = set(re.findall(r'\bL_(\w+)', src + screens))
used |= set(re.findall(r'\b(?:N|O|UP)\((\w+__\w+)\)', screens))
used |= {'State__' + f for f in re.findall(r'\b[BH]\((\w+)\)', src)}
used |= {'Unit__' + f for f in re.findall(r'\bU[BH]\([^,()]+(?:\(\w+\))?, (\w+)\)', src)}


def program(n):
    """One program's state (audio_layout.c -DSCREEN=n): its offsets."""
    tigcc = ROOT / 'tools/gcc4ti-bin'
    with tempfile.TemporaryDirectory() as d:
        subprocess.run(['tigcc', '-S', '-Os', '-mno-bss', '-mregparm=5', '-I' + str(ROOT / 'tools/extgraph/lib'), f'-DSCREEN={n}',
                        str(HERE / 'audio_layout.c'), '-o', d + '/l.s'], cwd=d, check=True, capture_output=True,
                       env={'PATH': f'{tigcc}/bin:/usr/bin:/bin', 'TIGCC': str(tigcc)})
        t = Path(d, 'l.s').read_text()
    return {k: int(v or 0) for k, v in re.findall(r'^layout_(\w+):\s*\n\s*(?:\.word\s+(\d+)|\.skip\s+2)', t, re.M)}


def programs():
    """The six of them, compiled again (4 s) only when a source of the campaign has changed."""
    fft, h = ROOT / 'games/fft', hashlib.sha256((HERE / 'audio_layout.c').read_bytes())
    for f in sorted(p for d in (fft, fft / 'campaign', fft / 'tools') for p in d.iterdir() if p.suffix in ('.c', '.h', '.inc')):
        h.update(f.read_bytes())
    cache = HERE / 'build/gen/audio_layout.json'
    kept = json.loads(cache.read_text()) if cache.exists() else {}
    if kept.get('sources') != h.hexdigest():
        kept = {'sources': h.hexdigest()}
        with ThreadPoolExecutor() as ex:
            for more in ex.map(program, range(6)):
                kept.update(more)
        cache.parent.mkdir(parents=True, exist_ok=True)
        cache.write_text(json.dumps(kept, indent=0))
    return kept


lay = programs()
used = {k for k in used if not re.search(r'__f?$', k)}                          # the macros' own
missing = used - set(lay)
if missing:
    sys.exit('audio layout: no offset for ' + ', '.join(sorted(missing)))
text = ('/* written by audio_layout.py from audio_layout.c: do not edit */\n'
        + ''.join(f'#define L_{k} {lay[k]}\n' for k in sorted(used)))
if '--check' in sys.argv:
    ok = out.exists() and out.read_text() == text
    print('audio layout:', 'as the game' if ok else 'STALE: tools/ti3ds/audio_layout.py, then rebuild the app')
    sys.exit(not ok)
if not out.exists() or out.read_text() != text:
    out.write_text(text)
    print(out.name, 'rewritten:', len(text.splitlines()) - 1, 'offsets')
