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
           effects), a story scene (its stage record, its poses, the scene generators), the files `fft-studio ship` writes (shipped.mk, the packages' specs,
           progress.json), golden.json, and the Studios' own code (studio/*.py: ti-commit's
           Studio-only rule, which skipped the gate; it feeds the rips, so it is rebuilt). ship_gate.py's fast lane rebuilds what make
           finds stale and runs the checks that content reaches.
  full     anything else: game C/asm, Makefiles (but shipped.mk), the generators
           (games/fft/tools), runtime/, lib/, ti3ds-pc...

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
    r'^tools/bin/fft-(studio|effects|sprites|scenes)$',
    r'^tools/ti3ds/src/(studio_[a-z0-9_]+\.inc|host_3ds\.c)$',
    r'^tools/ti3ds/test/[a-z0-9_]+\.py$',
]))
# What main may have moved by while a green gate waits to push, and the gate stays valid:
# the light class plus all of the Studios' code -- the rule the orchestrator applied by hand
# on 2026-12-21 (games/fft/studio/, tools/bin/fft-studio, fft-effects, *.md), the ti-commit
# Studio-only rule's paths. Widen it only with care; never narrow it below that list.
MAIN_MOVED_OK = re.compile('|'.join([NON_SHIPPING.pattern, r'^games/fft/studio/']))

CONTENT = {
    'maps': re.compile(r'^games/fft/manifest/maps/[0-9]{3}\.json$'),
    'scenes': re.compile(r'^games/fft/manifest/scenes/[^/]+\.json$'),
    # a story scene added or refined: its stage record, its poses, the tables that place it and
    # compile it (they write the scene and portrait banks only; what a rebuilt bank reaches is
    # checked from the banks that moved). ship_gate.py adds the scene player's checks (STORY_CHECKS)
    'story': re.compile(r'^games/fft/(manifest/(scenes/stages/[^/]+\.json|scene_poses\.json)|'
                        r'tools/(scenes|scene_pack|scene_stage|scene_picture|scene_film|igros_scene|'
                        r'common_portraits|story_triggers|battle_talks)\.py)$'),
    # each run of the speed and RAM checks, one line (campaign/baseline_history.py)
    'history': re.compile(r'^games/fft/campaign/baseline_history\.jsonl$'),
    'sprites': re.compile(r'^games/fft/manifest/sprites/[^/]+\.json$'),
    'effects': re.compile(r'^games/fft/manifest/effects/[^/]+\.json$'),
    # what `fft-studio ship N` writes beside the record (studio/ship.py)
    'packages': re.compile(r'^games/fft/campaign/(shipped\.mk|packages/(shipped|chapter-[0-9]{2})\.json)$'),
    'catalogue': re.compile(r'^games/fft/manifest/maps/progress\.json$'),
    'golden': re.compile(r'^games/fft/manifest/golden\.json$'),
    # the decision ledger (studio/ledger.py): the user's choices, read by no generator
    'ledger': re.compile(r'^games/fft/manifest/ledger\.jsonl$'),
    # the review batches (studio/batch.py): what the user judged, read by no generator
    'batches': re.compile(r'^games/fft/manifest/batches/(b[0-9]{3}\.json|events\.jsonl)$'),
    # the Studios' own code (ti-commit's Studio-only rule): it feeds the rips (shipped.mk's
    # rules, the scene and effect pickers), so the fast lane rebuilds and checks what moved
    'studio-code': re.compile(r'^games/fft/studio/[a-z0-9_]+\.py$'),
}
MAP = re.compile(r'^games/fft/manifest/maps/([0-9]{3})\.json$')
# What a records snapshot (`fft-studio snapshot`, `fft-gate submit --records`) may hold: the
# live Studio records the 8091 server writes, nothing else. Such a branch merges without a
# card (the user's standing OK, 2026-12-22) only if the gate leaves golden.json unchanged.
RECORDS = ('maps', 'catalogue', 'scenes', 'sprites', 'effects', 'ledger', 'batches')


def records_only(files):
    """The files outside RECORDS (empty: a records snapshot may hold them)."""
    return [f for f in files if not any(CONTENT[k].search(f) for k in RECORDS)]


def classify(files):
    """{'lane': light|fast|full, 'kinds': [...], 'maps': [N...], 'full': [paths that need it]}"""
    kinds, maps, full = set(), set(), []
    for f in files:
        if NON_SHIPPING.search(f):
            kinds.add('studio-web' if f.startswith(('games/fft/studio/', 'tools/bin/fft-', 'tools/ti3ds/'))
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
    lane = 'full' if full else 'fast' if kinds & set(CONTENT) else 'light'
    return {'lane': lane, 'kinds': sorted(kinds), 'maps': sorted(maps), 'full': full}


def main_moved_ok(files):
    """True when a green gate stays valid although main moved by these files."""
    return all(MAIN_MOVED_OK.search(f) for f in files)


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
    r['main_moved_ok'] = main_moved_ok(files)
    print(r['lane'])
    print(json.dumps(r, indent=1))


if __name__ == '__main__':
    main()
