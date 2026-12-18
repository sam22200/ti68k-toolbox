#!/usr/bin/env python3
"""A hand-wired map's four scenery views from its committed Studio record (the look the
user approved there, manifest/maps/NNN.json), as R4 banks: the same planes `fft-studio
apply` builds (studio/build.py), before the contour tail and the LZSA1 bands every view
bank gets next (contour_assets.py --attach, band_views.py). Orbonne (56, ffov) and
Gariland (22, ffgv) ship their Studio look this way (user 2026-12-18); the Studio's own
shipped maps go through studio/ship.py.
usage: record_views.py MAP PREFIX     e.g. record_views.py 22 campaign/data/ffgv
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


def main():
    m, prefix = int(sys.argv[1]), sys.argv[2]
    for rot, data in enumerate(views(m)):
        path = Path(prefix + '%d.bin' % rot)
        if not path.exists() or path.read_bytes()[:len(data)] != data:
            path.write_bytes(data)
    print('map %d: Studio views ->' % m, prefix + '0..3.bin')


if __name__ == '__main__':
    main()
