#!/usr/bin/env python3
"""The Game Over's climb on every Chapter I battle (check_over.c), with the chapter's own routes.

usage: check_over.py BINARY [FRAMES_DIR SCENARIO PERSON]   (PERSON 0 the party, 1 Ramza, 2 the goal's)
"""
import subprocess
import sys
import tempfile
from pathlib import Path

from check_flow import data_links, fixture, pack

binary, film = str(Path(sys.argv[1]).resolve()), sys.argv[2:]
if film:
    film[0] = str(Path(film[0]).resolve())
with tempfile.TemporaryDirectory(prefix='fft-over-') as name:
    folder = Path(name)
    data_links(folder)
    pack(folder)
    save = folder / 'ffsave.sav'
    save.write_bytes(fixture())
    result = subprocess.run([binary, *film], cwd=folder)
    assert save.read_bytes() == fixture(), 'a lost battle wrote the save'
sys.exit(result.returncode)
