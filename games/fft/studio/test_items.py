#!/usr/bin/env python3
"""The Studios' common catalogue (items.py, STUDIO_CORE.md S2): ids, links and the bridges
between Studios, read from the committed census and records (no render).

usage: test_items.py        (make -C games/fft studio-test)
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import items   # noqa: E402
import scenestudio as scenes  # noqa: E402


def main():
    # ids: one spelling per thing, both ways
    assert items.ident('map', 91) == 'map:091' and items.parse('map:091') == ('map', [91])
    assert items.ident('view', 91, 2) == 'view:091/2' and items.parse('view:091/2') == ('view', [91, 2])
    assert items.ident('scene', '1A') == 'scene:01a'
    assert items.ident('pose', 'ramza', 'E3:12') == 'pose:ramza/E3:12'
    assert items.parse('pose:ramza/E3:12') == ('pose', ['ramza', 'E3:12'])
    for bad in ('map', 'mop:091', 'map:'):
        try:
            items.parse(bad)
            raise AssertionError('accepted %r' % bad)
        except ValueError:
            pass
    # links: each kind opens in its own Studio, on the page's own deep-link parameters
    assert items.link('map:091') == (8091, '/maps/?map=91')
    assert items.link('view:091/2') == (8091, '/maps/?map=91&view=2')
    assert items.link('pose:ramza/E3:12') == (8091, '/sprites/?char=ramza&pose=E3%3A12')
    assert items.link('anim:ramza/3') == (8091, '/sprites/?char=ramza&anim=3')
    assert items.link('scene:001') == (8091, '/scenes/?scene=001')
    assert items.link('fx:E025') == (8091, '/effects/?fx=E025')
    # map -> scenes: every census scene played on a map, linked to the Scene Studio
    cat = scenes.catalogue()
    m = cat[0]['map']
    uses = items.api(items.ident('map', m))
    assert uses['id'] == items.ident('map', m) and uses['port'] == 8091
    assert {x['id'] for x in uses['used_in']} == {'scene:' + s['scene'] for s in cat if s['map'] == m}
    assert all(x['port'] == 8091 and x['path'] == '/scenes/?scene=' + x['id'][6:] for x in uses['used_in'])
    assert items.used_in('fx:E025') == []
    print('items: ids, links, map -> scenes: OK')


if __name__ == '__main__':
    main()
