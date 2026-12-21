#!/usr/bin/env python3
"""Which merge gate a diff needs: light, fast (content rips) or full (skill ti-commit, step 10).

The full gate (campaign `ship-gate`: both suites, the guard on the shipped packages, the
pace) is ~6 min of checks on a warm tree. Most of what the Studios merge changes nothing it
plays: a Studio's web page, its server, a doc -- or only records and the banks made from
them. So a diff is sorted by its paths, and anything this table does not name takes the
full gate (unsure = full):

  light    every file NON_SHIPPING: Markdown, the Studios' web clients and servers (no
           generator imports them: golden_refresh.sh's list), checks and their tests, the
           3DS app's Studio pages (built into the 3DS app only, not into ti3ds-pc). The
           ti-commit docs-only, test-flow-only and web/server Studio-only rules. Also the
           paths main may move by while a green gate waits to push: the gate stays valid.
  fast     besides those, only CONTENT: the Studios' records (maps, scenes, sprites,
           effects), the files `fft-studio ship` writes (shipped.mk, the packages' specs,
           progress.json) and golden.json. ship_gate.py's fast lane rebuilds what make
           finds stale and runs the checks that content reaches.
  full     anything else: game C/asm, Makefiles (but shipped.mk), the generators
           (games/fft/tools, the Studios' build/look/ship...), runtime/, lib/, ti3ds-pc...

    gate_classify.py BASE [HEAD]          prints the class, then JSON (kinds, maps, files)
"""
import json
import re
import subprocess
import sys

NON_SHIPPING = re.compile('|'.join([
    r'\.md$',
    r'^games/fft/studio/web/',
    # the Studios' servers, 3DS bridges and catalogue glue: no generator imports them
    # (tools/golden_refresh.sh CHECKS keeps the same list)
    r'^games/fft/studio/(hub|items|server|sprite_server|sceneserver|fxserver|tds|sprite_tds|'
    r'scenetds|sync3ds|todo|reports)\.py$',
    r'^games/fft/studio/test_[a-z0-9_]+\.py$',
    # checks and their tests (test-flow-only): never what the packages build from
    r'^games/fft/(campaign|tools|opening)/(check|test)_[a-z0-9_]+\.(py|c)$',
    r'^games/fft/campaign/checks_outside\.txt$',
    r'^tools/bin/fft-studio$',
    r'^tools/ti3ds/src/(studio_[a-z0-9_]+\.inc|host_3ds\.c)$',
]))

CONTENT = {
    'maps': re.compile(r'^games/fft/manifest/maps/[0-9]{3}\.json$'),
    'scenes': re.compile(r'^games/fft/manifest/scenes/[^/]+\.json$'),
    'sprites': re.compile(r'^games/fft/manifest/sprites/[^/]+\.json$'),
    'effects': re.compile(r'^games/fft/manifest/effects/[^/]+\.json$'),
    # what `fft-studio ship N` writes beside the record (studio/ship.py)
    'packages': re.compile(r'^games/fft/campaign/(shipped\.mk|packages/(shipped|chapter-[0-9]{2})\.json)$'),
    'catalogue': re.compile(r'^games/fft/manifest/maps/progress\.json$'),
    'golden': re.compile(r'^games/fft/manifest/golden\.json$'),
}
MAP = re.compile(r'^games/fft/manifest/maps/([0-9]{3})\.json$')


def classify(files):
    """{'lane': light|fast|full, 'kinds': [...], 'maps': [N...], 'full': [paths that need it]}"""
    kinds, maps, full = set(), set(), []
    for f in files:
        if NON_SHIPPING.search(f):
            kinds.add('studio' if f.startswith(('games/fft/studio/', 'tools/bin/fft-studio', 'tools/ti3ds/'))
                      else 'checks' if re.search(r'/(check|test)_', f) else 'docs')
            continue
        kind = next((k for k, r in CONTENT.items() if r.search(f)), None)
        if kind is None:
            full.append(f)
            continue
        kinds.add(kind)
        m = MAP.search(f)
        if m:
            maps.add(int(m.group(1)))
    content = kinds & set(CONTENT)
    lane = 'full' if full else 'fast' if content else 'light'
    return {'lane': lane, 'kinds': sorted(kinds), 'maps': sorted(maps), 'full': full}


def changed(base, head='HEAD', cwd=None):
    """The paths that differ between two commits (renames as delete + add)."""
    out = subprocess.run(['git', 'diff', '--name-only', '--no-renames', base, head],
                         cwd=cwd, check=True, capture_output=True, text=True).stdout
    return [f for f in out.splitlines() if f]


def main():
    if not 2 <= len(sys.argv) <= 3:
        sys.exit(__doc__.split('\n\n')[-1].strip())
    files = changed(*sys.argv[1:])
    r = classify(files)
    r['files'] = len(files)
    print(r['lane'])
    print(json.dumps(r, indent=1))


if __name__ == '__main__':
    main()
