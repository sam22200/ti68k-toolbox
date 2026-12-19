#!/usr/bin/env python3
"""A hand-wired map's four scenery views from its committed Studio record (the look the
user approved there, manifest/maps/NNN.json), as R4 banks: the same planes `fft-studio
apply` builds (studio/build.py), before the contour tail and the LZSA1 bands every view
bank gets next (contour_assets.py --attach, band_views.py). Orbonne (56, ffov) and
Gariland (22, ffgv) ship their Studio look this way (user 2026-12-18); the Studio's own
shipped maps go through studio/ship.py.
--tiles BANK rewrites the rotation shades (Tile.look) of the tile table of BANK (ffoi,
ffgi; at its interface.h UI_TILES) from the same record, as trial.greys() does for a Studio-shipped map: the
low-poly turn frames then carry the views' own greys (Orbonne's footbridge white, user
2026-12-18), not the shades of the extraction that preceded the record.
usage: record_views.py MAP PREFIX     e.g. record_views.py 22 campaign/data/ffgv
       record_views.py MAP --tiles BANK   e.g. record_views.py 56 opening/data/ffoi.bin
"""
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE / 'studio'))


def views(m):
    """The four R4 views of map m from its record; refuses what a chapter cannot read."""
    import build
    import look
    import mapstudio as ms
    params = look.normal(ms.decision(m, 'look'))
    if params['style'] == 'bank':
        raise ValueError('map %d: no Studio look approved (its look is the shipped bank)' % m)
    keep = ms.decision(m, 'orientations')
    if sorted(keep) != [0, 1, 2, 3]:
        raise ValueError('map %d: kept views %s; a hand-wired map ships all four' % (m, keep))
    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(4) as ex:
        made = list(ex.map(lambda rot: build.planes(m, rot, params), range(4)))
    out = []
    for rot, (raw, v) in enumerate(made):
        if v['depth'] > ms.DEPTH_MAX:
            raise ValueError('map %d view %d: depth %d over %d' % (m, rot, v['depth'], ms.DEPTH_MAX))
        out.append(build.extract.pack_view(raw.tobytes()))
    return out


def shade_tiles(m, path):
    """Map m's record shades written over bytes 4..8 of each 12-byte Tile of the bank at
    path (fft.h Tile: c[4], look[5], walk, stand, water), at its interface.h UI_TILES: the
    table moves when common_ui.py strips the shared sections (an empty tree's from-iso
    wrote the shades into the font, 2026-12-19)."""
    import re
    import look
    import mapstudio as ms
    import trial
    g = ms.geometry(m)
    n = g['nx'] * g['nz']
    at = int(re.search(r'#define UI_TILES (\d+)UL', (Path(path).parent / 'interface.h').read_text())[1])
    bank = bytearray(Path(path).read_bytes())
    assert len(bank) >= at + 12 * n, (path, len(bank), at, n)
    for i, grey in enumerate(trial.greys(m, look.normal(ms.decision(m, 'look')), n)):
        bank[at + 12 * i + 4:at + 12 * i + 9] = bytes(grey)
    if Path(path).read_bytes() != bank:
        Path(path).write_bytes(bank)
    print('map %d: Studio shades ->' % m, path)


def main():
    if sys.argv[2] == '--tiles':
        return shade_tiles(int(sys.argv[1]), sys.argv[3])
    m, prefix = int(sys.argv[1]), sys.argv[2]
    for rot, data in enumerate(views(m)):
        path = Path(prefix + '%d.bin' % rot)
        if not path.exists() or path.read_bytes()[:len(data)] != data:
            path.write_bytes(data)
    print('map %d: Studio views ->' % m, prefix + '0..3.bin')


if __name__ == '__main__':
    main()
