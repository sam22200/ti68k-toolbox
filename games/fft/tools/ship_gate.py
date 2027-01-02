#!/usr/bin/env python3
"""THE MERGE GATE (campaign `make ship-gate`; skill ti-commit, step 10): run on the merge
result just before it is pushed to main. Any red stops the push. It picks its lane from the
diff against the base (tools/gate_classify.py; unsure = full):

  light   docs, the Studios' web clients and servers, checks: the doc index, each touched
          .py compiled and .json parsed, studio-test when a Studio file moved, each touched
          check's own target (found in the Makefiles). Seconds.
  fast    content rips (records, shipped.mk, the packages' specs, golden.json), plus light's
          files. The inputs rebuilt (make remakes only what is stale), every generated file
          that moved compared with manifest/golden.json, then the checks that content
          reaches, at once: effect-pool-test, packages-check, packages-routing-check,
          core-banks-check, ram-check (every battle of the chapter starts and plays in the
          calculator's RAM), studio-test; for each shipped map touched, its depth against
          FFT_CORE_DEPTH_MAX and the Studio's trial (the shipped core, its banks rebuilt
          from the merged record, a 6 v 6 battle started and played on ti3ds-pc: RAM,
          rotations, AI); real-check when a core bank moved (scenes, sprites, effects); the
          scene player's checks when a story scene moved (STORY_CHECKS).
          Every shipped map's trial when the trial's own tools changed (TRIAL_TOOLS).
          No fluidity: no engine code changed. Target 2-4 min on a warm tree.
  full    anything else: the doc index, the inputs (golden compared as above), both suites
          (run_checks.py test guard: 71 checks) beside every shipped map's depth + trial
          (an engine change reaches every map: 8e9f3921 turned the AI camera and broke map
          34's trial, through a full gate that ran none), then fluidity-check. Never
          weakened by the lanes: any path the classifier does not know lands here.

TRIALS: --trials all (GATE_TRIALS=all in make, `fft-gate submit --trials`) trials every
shipped map, whatever moved: a light diff then runs the fast lane (the trials need its inputs).

GOLDEN, PER MERGE AND NIGHTLY. `make from-iso` in an empty tree (~11 min) no longer runs per
merge: `fft-gate nightly` runs it on main every night. Per merge, the files the inputs build
rebuilt (or whose golden entry the merge changed) are compared with golden.json; a file the
build moved is re-recorded there (commit it on the merge: `fft-gate` does), listed in
x/ship-gate/result.json, and the nightly from-iso confirms it from the disc alone. A golden
entry the merge changed for a file the build did not remake is red (a missing make
dependency or a stale tree: from-iso would not reproduce it).

    ship_gate.py [--base REF] [--lane auto|light|fast|full] [--trials auto|all]
                                               (GATE_LANE=..., GATE_TRIALS=... in make)

Writes x/ship-gate/result.json (base, head, lane, each step's seconds, golden moves) and
x/ship-gate/STEP.log. Exit 1 on any red.
"""
import argparse
import json
import os
import re
import subprocess
import sys
import threading
import time
from pathlib import Path

FFT = Path(__file__).resolve().parents[1]
REPO = FFT.parents[1]
CAMPAIGN = FFT / 'campaign'
OUT = CAMPAIGN / 'x/ship-gate'
PY = str(REPO / 'tools/pyenv/bin/python') if (REPO / 'tools/pyenv/bin/python').exists() else sys.executable
sys.path.insert(0, str(FFT / 'tools'))
import gate_classify  # noqa: E402
import golden as G    # noqa: E402
import run_checks     # noqa: E402

MAKEFILES = [FFT / 'Makefile', CAMPAIGN / 'Makefile', FFT / 'opening/Makefile']
# The checks a content merge reaches (the module docstring); every one runs in the full gate.
CONTENT_CHECKS = ['effect-pool-test', 'packages-check', 'packages-routing-check', 'core-banks-check',
                  'ram-check']
# ... and those a story scene reaches: its beats, its picture, its dialogue, its water and rain.
STORY_CHECKS = ['scene-staging-test', 'scene-test', 'scene-pack-test', 'pose-doubles-test', 'dialogue-test', 'water-scene-test',
                'actor-cache-test', 'view-columns-test', 'rain-check-test']
# Banks a map ship writes (ship.py: ff{p}v0..3 a i d, and the shop's ffsh): moving only these
# leaves the core and the story battles' banks as they were, so no real-check.
SHIP_BANK = re.compile(r'^games/fft/campaign/data/ff(sh|[dhjklnquvxy13](v[0-3]|[aid]))\.(bin|89y)$')
# The Studio trial's own code: when it moves, every shipped map is trialled again.
TRIAL_TOOLS = re.compile(r'^games/fft/(studio/trial\.py|tools/ti3ds_(fft|ram|check)\.py)$')


class Gate:
    def __init__(self):
        self.steps, self.red = [], []
        self.lock = threading.Lock()

    def run(self, name, cmd, cwd=CAMPAIGN):
        t0 = time.time()
        log = OUT / ('%s.log' % re.sub(r'[^a-z0-9_.-]+', '-', name.lower()))
        with open(log, 'w') as f:
            ok = subprocess.run(cmd, cwd=cwd, stdout=f, stderr=subprocess.STDOUT).returncode == 0
        return self.done(name, ok, t0, log)

    def done(self, name, ok, t0, log=None, note=''):
        s = round(time.time() - t0)
        with self.lock:
            self.steps.append({'step': name, 'seconds': s, 'ok': ok, 'note': note})
            print('ship-gate: %-28s %s (%d s)%s' % (name, 'ok' if ok else 'FAILED', s, ' ' + note if note else ''),
                  flush=True)
            if not ok:
                self.red.append(name)
                if log and log.exists():
                    tail = log.read_text(errors='replace').splitlines()[-25:]
                    print('\n'.join('    | ' + x for x in tail), flush=True)
        return ok

    def parallel(self, jobs):
        th = [threading.Thread(target=f, args=a) for f, a in jobs]
        for t in th:
            t.start()
        for t in th:
            t.join()


def git(*a):
    return subprocess.run(['git', '-C', str(REPO)] + list(a), check=True, capture_output=True,
                          text=True).stdout.strip()


# ---------------------------------------------------------------- light

def check_targets(paths):
    """The make targets whose rule names one of these check files: [(makefile dir, target)].
    A check beside a Makefile is looked up there by its name; one in games/fft/tools (no
    Makefile) in every Makefile, as tools/NAME or a unittest pattern."""
    out = []
    for p in paths:
        path, base = REPO / p, Path(p).name
        mks = [mk for mk in MAKEFILES if mk.parent == path.parent] or MAKEFILES
        word = re.escape(base) if mks != MAKEFILES else r'(tools/|-p )%s' % re.escape(base)
        pat = re.compile(r'(^|[\s/,])%s(\s|$|\))' % word)
        for mk in mks:
            target = None
            for line in mk.read_text().splitlines():
                m = re.match(r'^([a-z0-9][a-z0-9_.-]*):(?!=)', line)
                if m:
                    target = m.group(1)
                    if pat.search(line.split(':', 1)[1]):
                        out.append((mk.parent, target))
                elif line.startswith('\t') and target and pat.search(line):
                    out.append((mk.parent, target))
    return sorted(set(out))


def light(g, files, cls, run=True):
    """The light checks; run=False returns the slow ones as jobs (the fast lane runs them with
    its content checks, once the inputs are built: studio-test reads the shipped banks)."""
    g.run('doc-index', [PY, str(FFT / 'tools/doc_index.py'), '--check'])
    t0, bad = time.time(), []
    for f in files:
        p = REPO / f
        if not p.exists():
            continue
        try:
            if f.endswith('.py'):
                compile(p.read_text(), f, 'exec')
            elif f.endswith('.json'):
                json.loads(p.read_text())
        except (SyntaxError, ValueError) as e:
            bad.append('%s: %s' % (f, e))
    g.done('syntax (.py, .json)', not bad, t0, note='; '.join(bad))
    jobs = []
    studio = [f for f in files if f.startswith('games/fft/studio/') or f == 'tools/bin/fft-studio']
    if studio or cls['lane'] == 'fast':
        jobs.append((g.run, ('studio-test', ['make', '-C', str(FFT), 'studio-test'])))
    if any('sprite' in f for f in studio) or 'sprites' in cls['kinds']:
        jobs.append((g.run, ('sprite-studio-test', ['make', '-C', str(FFT), 'sprite-studio-test'])))
    if any(re.search(r'/(look|lookkit)[^/]*$|/web/lookkit', f) for f in studio):
        jobs.append((g.run, ('lookkit-test', ['make', '-C', str(FFT), 'lookkit-test'])))
    if any(f.startswith('tools/ti3ds/') for f in files):
        jobs.append((g.run, ('ti3ds test', ['make', '-C', str(REPO / 'tools/ti3ds'), 'test'])))
    checks = [f for f in files if re.search(r'/(check|test)_[a-z0-9_]+\.(py|c)$', f)
              and not f.startswith('games/fft/studio/')]
    by_dir = {}
    for d, t in check_targets(checks):             # one serial make per Makefile: shared inputs
        by_dir.setdefault(d, []).append(t)
    for d, ts in by_dir.items():
        # after the fast lane's inputs, in parallel with its checks: never remake an input
        keep = [o for i in suite_inputs()[1] for o in ('-o', i)] if not run and d == CAMPAIGN else []
        jobs.append((g.run, ('checks ' + ' '.join(ts), ['make', '-k', '-C', str(d)] + keep + ts)))
    if not run:
        return jobs
    g.parallel(jobs)


# ---------------------------------------------------------------- inputs and golden

_suites = []


def suite_inputs():
    """(checks, inputs) of `test guard`, read from make's database once."""
    if not _suites:
        checks, ins = run_checks.suites(['make'], ['test', 'guard'])
        # the Academy's bank: no check reads it, so its golden entry went stale with the job looks
        # and the nightly from-iso was red two nights (2027-01-01)
        _suites.append((checks, ins + ['data/ffac.bin']))
    return _suites[0]


def hashes(names):
    return {n: G.sha(REPO / n) for n in names if (REPO / n).is_file()}


def golden_at(ref):
    try:
        return json.loads(git('show', '%s:games/fft/manifest/golden.json' % ref))['files']
    except (subprocess.CalledProcessError, ValueError):
        return {}


def owed(names, before, after, want):
    """The files built since golden.json last held them, by this run or an earlier one: a red run
    re-records golden.json, the keeper drops that with the merge, and the next run has nothing
    left to rebuild (2026-12-23: 72 views merged, "every rebuilt file = golden"). Kept in
    x/ship-gate/owed.json until each file equals its golden entry."""
    path = OUT / 'owed.json'
    kept = set(json.loads(path.read_text())) if path.is_file() else set()
    out = {n for n in names if n in after and (n in kept or after[n] != before.get(n))
           and after[n] != want['files'].get(n, {}).get('sha256')}
    path.write_text(json.dumps(sorted(out), indent=1) + '\n')
    return out


def inputs(g, base):
    """Build every input of both suites serially; then the golden comparison. Returns the
    generated files the build moved."""
    gold_path = FFT / 'manifest/golden.json'
    want = json.loads(gold_path.read_text())
    before = hashes(set(want['files']) | set(G.generated(REPO)))
    _, ins = suite_inputs()
    if not g.run('inputs (serial)', ['make'] + ins):
        return None
    t0 = time.time()
    # a file this build makes for the first time enters golden.json (137 had no entry, 2027-01-02)
    names = sorted(set(want['files']) | set(G.generated(REPO)))
    after = hashes(names)
    was = golden_at(base)
    moved, stale, rec = [], [], []
    due = owed(names, before, after, want)
    for n in names:
        built = n in due
        gold = want['files'].get(n, {}).get('sha256')
        if not (built or gold != was.get(n, {}).get('sha256')) or after.get(n) == gold:
            continue
        if n not in after:
            continue                       # a from-iso-only output this build does not make
        if built:
            moved.append(n)
            want['files'][n] = {'bytes': (REPO / n).stat().st_size, 'sha256': after[n]}
            rec.append(n)
        else:
            stale.append(n)
    if rec:
        gold_path.write_text(json.dumps(want, indent=1, sort_keys=True) + '\n')
    note = '%d moved, re-recorded in golden.json' % len(moved) if moved else 'every rebuilt file = golden'
    if stale:
        note = '%d golden entries the merge changed, not rebuilt: %s' % (len(stale), ', '.join(stale[:4]))
    g.done('golden (rebuilt files)', not stale, t0, note=note)
    g.golden = {'moved': moved, 'stale': stale}
    return [n for n in names if after.get(n) != before.get(n)]


# ---------------------------------------------------------------- fast

def shipped():
    return {e['map']: e for e in json.loads((CAMPAIGN / 'packages/shipped.json').read_text())['maps']}


def map_check(m):
    """The depth budget of a shipped map's kept views, then its Studio trial (record untouched).
    Run in a child (the Studio's modules): prints the verdict, exit 1 when red."""
    sys.path.insert(0, str(FFT / 'studio'))
    import map_budget
    import mapstudio as ms
    import trial
    e = shipped()[m]
    fails = []
    for rot in e['keep']:
        v = ms.decode_bank((CAMPAIGN / ('data/ff%sv%d.bin' % (e['prefix'], rot))).read_bytes())
        print('map %d view %d: depth %d bytes (FFT_CORE_DEPTH_MAX %d)' % (m, rot, v['depth'], map_budget.DEPTH_MAX))
        if v['depth'] > map_budget.DEPTH_MAX:
            fails.append('view %d depth %d > %d' % (rot, v['depth'], map_budget.DEPTH_MAX))
    res = trial.trial(m, author='ship-gate', record=False)
    print('\n'.join(res.get('lines') or []))
    fails += res.get('fails') or []
    print('map %d: %s' % (m, 'trial passed' if not fails else 'FAILED: ' + '; '.join(fails)))
    return 0 if not fails else 1


def trial_every(trials, files):
    """The fast lane trials every shipped map: forced, or the trial's own tools moved."""
    return trials == 'all' or any(TRIAL_TOOLS.search(f) for f in files)


def trial_jobs(g, maps):
    return [(g.run, ('map %d: depth + trial' % m, [PY, __file__, '--map-check', str(m)])) for m in sorted(maps)]


def fast(g, cls, rebuilt, jobs, every=False):
    if rebuilt is None:
        return
    ship = shipped()
    by_prefix = {e['prefix']: m for m, e in ship.items()}
    maps = set(ship) if every else set(m for m in cls['maps'] if m in ship)
    for n in rebuilt:
        k = re.match(r'^games/fft/campaign/data/ff([dhjklnquvxy13])(v[0-3]|[aid])\.', n)
        if k and k.group(1) in by_prefix:
            maps.add(by_prefix[k.group(1)])
    core = [n for n in rebuilt if not SHIP_BANK.search(n)]
    checks = CONTENT_CHECKS + (STORY_CHECKS if 'story' in cls['kinds'] else []) + (['real-check'] if core else [])
    _, ins = suite_inputs()
    keep = [o for d in ins for o in ('-o', d)]
    jobs = jobs + [(g.run, ('checks: ' + ' '.join(checks),
                     ['make', '-j%d' % len(checks), '-k', '-Otarget', 'CHECKS_PARALLEL=1'] + keep + checks))]
    g.parallel(jobs + trial_jobs(g, maps))


# ---------------------------------------------------------------- main

def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--base', default='origin/main')
    ap.add_argument('--lane', default=os.environ.get('GATE_LANE') or 'auto',
                    choices=('auto', 'light', 'fast', 'full'))
    ap.add_argument('--trials', default=os.environ.get('GATE_TRIALS') or 'auto', choices=('auto', 'all'),
                    help='all: every shipped map\'s trial, whatever moved (light becomes fast)')
    ap.add_argument('--map-check', type=int, help=argparse.SUPPRESS)
    ap.add_argument('--inputs-only', action='store_true', help='build the inputs, nothing else (warm a tree)')
    a = ap.parse_args()
    if a.map_check is not None:
        sys.exit(map_check(a.map_check))
    os.chdir(CAMPAIGN)                       # make -qp and every check run from the campaign
    OUT.mkdir(parents=True, exist_ok=True)
    if a.inputs_only:
        return subprocess.run(['make'] + suite_inputs()[1]).returncode
    t0 = time.time()
    base = git('rev-parse', a.base)
    files = gate_classify.changed(base, 'HEAD', cwd=REPO)
    cls = gate_classify.classify(files)
    lane = cls['lane'] if a.lane == 'auto' else a.lane
    if a.trials == 'all' and lane == 'light':
        lane = 'fast'
    order = ['light', 'fast', 'full']
    if order.index(lane) < order.index(cls['lane']):
        sys.exit('ship-gate: --lane %s is weaker than this diff needs (%s: %s)'
                 % (lane, cls['lane'], ', '.join(cls['full'][:5])))
    print('ship-gate: %s lane, %d files changed since %s (%s)%s'
          % (lane, len(files), base[:10], ', '.join(cls['kinds']) or '-',
             '; full for ' + ', '.join(cls['full'][:5]) if cls['full'] else ''), flush=True)
    g = Gate()
    g.golden = None
    if lane == 'light':
        light(g, files, cls)
    elif lane == 'fast':
        jobs = light(g, files, cls, run=False)
        if not g.red:
            fast(g, cls, inputs(g, base), jobs, every=trial_every(a.trials, files))
    else:
        g.run('doc-index', [PY, str(FFT / 'tools/doc_index.py'), '--check'])
        if inputs(g, base) is not None and not g.red:
            g.parallel([(g.run, ('test + guard (run_checks)',
                                 [PY, '../tools/run_checks.py', '--inputs-built', 'test', 'guard']))]
                       + trial_jobs(g, shipped()))
            if not g.red:
                g.run('fluidity-check', ['make', 'fluidity-check'])
    total = round(time.time() - t0)
    res = {'base': base, 'head': git('rev-parse', 'HEAD'), 'tree': git('rev-parse', 'HEAD^{tree}'),
           'lane': lane, 'classified': cls, 'seconds': total, 'steps': g.steps, 'golden': g.golden,
           'green': not g.red, 'red': g.red}
    (OUT / 'result.json').write_text(json.dumps(res, indent=1) + '\n')
    if g.red:
        print('ship-gate: RED (%s), %d s: no push' % (', '.join(g.red), total))
        return 1
    tail = ''
    if g.golden and g.golden['moved']:
        tail = ', once golden.json is committed on the merge (%d files moved)' % len(g.golden['moved'])
    print('ship-gate: %s lane green in %d s: main may take it%s' % (lane, total, tail))
    return 0


if __name__ == '__main__':
    sys.exit(main())
