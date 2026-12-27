#!/usr/bin/env python3
"""The random battles of the fields, drawn 400 times a road on the PC (check_road_battle.c): the
source's tiles, monsters, odds, levels and sides. Each field's files stand in for route g's."""
import subprocess
import sys
import tempfile
from pathlib import Path
from check_flow import HERE, ROOT, data_links, run
sys.path.insert(0, str(HERE.parent / 'tools'))
import chapter_resources
import struct

out = HERE / 'x/check'; out.mkdir(parents=True, exist_ok=True)
run(['cc', '-std=gnu99', '-O0', '-w', '-DFFT_CAMPAIGN_FLOW', '-DFFT_SHARED_SERIF', '-o', out / 'road_battle', HERE / 'check_road_battle.c',
     ROOT / 'runtime/core/rt_core.c', ROOT / 'runtime/platform-sw/rt_sw.c'])
with tempfile.TemporaryDirectory(prefix='fft-road-') as name:
    data = Path(name); data_links(data)
    _, tail = chapter_resources.contour_tail((HERE / 'data/ffgv0.bin').read_bytes())
    save = (HERE / 'x/check/ffsave_won.sav').read_bytes()
    for route, roads in (('e', '012'), ('x', '34')):          # Mandalia Plains, Sweegy Woods
        for part in ('v0', 'v1', 'v2', 'v3', 'a', 'd', 'i'):
            raw = (HERE / f'data/ff{route}{part}.bin').read_bytes()
            if part == 'v0':                       # the shared contour art, on the PC in view 0
                at = len(raw) + 1 & ~1
                raw += bytes(at - len(raw)) + tail + b'FC02' + struct.pack('>3H', len(raw), at, len(tail))
            (data / f'ffg{part}.bin').unlink(missing_ok=True); (data / f'ffg{part}.bin').write_bytes(raw)
        for road in roads:
            (data / 'ffsave.sav').unlink(missing_ok=True); (data / 'ffsave.sav').write_bytes(save)
            r = subprocess.run([out / 'road_battle', road], cwd=data, capture_output=True, text=True)
            print(r.stdout[-4000:], r.stderr[-1500:], end='')
            if r.returncode:
                sys.exit(1)
