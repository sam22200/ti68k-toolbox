#!/usr/bin/env python3
"""The speed and RAM targets' history, and the drift they may accumulate (the user,
2026-12-16: "historise les update des resultats ... pour pas qu'on accumule trop de dérive").

fluidity-check (fluidity_baseline.json), real-check (ti3ds_baseline.json) and ram-check
(ram_baseline.json) each hold a build to a target within a tolerance, and a deliberate change
writes the target again. Re-recorded one tolerance at a time, a target can slide without any
single step failing. So every run and every re-record leaves one line in
baseline_history.jsonl (committed, merged by union: .gitattributes):

  anchor   the numbers the drift is counted from: 7af9610's (22fa453's speed, the user's
           choice 2026-12-16), or the last re-record the user accepted
  record   a target written again: its numbers, the previous target's, the drift
  check    a run on a build (once per packages and check): its numbers, the result

A re-record whose numbers drift from the anchor beyond the check's own tolerance (a rate
5 % lower, a latency 10 % and a frame longer, more dropped frames, 512 bytes of heap less)
is refused, whatever the draw (the user: "compare quand même"), unless the user accepts it:
`--accept-drift "the user's reason"`, logged, and those numbers become the anchor.

    baseline_history.py [--check fluidity|real|ram]   the anchor, each record, the drift now
"""
import hashlib
import json
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
HISTORY = HERE / 'baseline_history.jsonl'

# Which numbers each check holds, and how: 'fps' (higher is better, a ratio), 'frames' (a
# latency, SLOWER and a frame), 'dropped' (a ratio and a count), 'bytes' (heap bytes, a
# count), None (logged, not held)
KINDS = {'player_fps': 'fps', 'player_dropped': 'dropped', 'all_fps': None, 'ring': 'frames',
         'menu': 'frames', 'walk': 'frames', 'think': 'frames', 'next_unit': 'frames',
         'fps': 'fps', 'dropped': 'dropped', 'heap_min_block': None,
         'start_free': 'bytes', 'play_block': 'bytes'}


def numbers(check, b):
    """{'scope.metric': value}: the numbers of a target (or a run shaped like one) that the
    history keeps."""
    out = {}
    if check == 'fluidity':
        for n, v in sorted(b.get('variants', {}).items()):
            lp, ld, th = v.get('load_player') or {}, v.get('load') or {}, v.get('think_frames') or []
            out.update({n + '.player_fps': lp.get('fps'), n + '.player_dropped': lp.get('dropped'),
                        n + '.all_fps': ld.get('fps'), n + '.ring': v.get('ring_frames'),
                        n + '.menu': v.get('menu_frames'), n + '.walk': v.get('walk_game_frames'),
                        n + '.think': max(th) if th else None, n + '.next_unit': v.get('unit_change')})
    elif check == 'real':
        out = {'auto.' + k: b.get(k) for k in ('fps', 'dropped', 'heap_min_block')}
    elif check == 'ram':
        for m, v in sorted(b.get('maps', {}).items()):
            out.update({m + '.' + k: v.get(k) for k in ('start_free', 'play_block')})
    return {k: v for k, v in out.items() if v is not None}


def drift(nums, anchor, tol):
    """[(metric, anchor value, value, over)]: every held number against the anchor; over is
    True when it is worse than the tolerance allows. tol: fps (lowest ratio), slower (a
    latency's ratio, and a frame at least), dropped ((ratio, count)), bytes (count); a kind
    missing from tol is listed, never over."""
    out = []
    for k, a in sorted(anchor.items()):
        kind, v = KINDS.get(k.rsplit('.', 1)[1]), nums.get(k)
        if kind is None or v is None:
            continue
        t = tol.get(kind)
        over = t is not None and {'fps': lambda: v < a * t,
                                  'frames': lambda: v > max(a * t, a + 1),
                                  'dropped': lambda: v > a * t[0] + t[1],
                                  'bytes': lambda: v < a - t}[kind]()
        out.append((k, a, v, over))
    return out


def show(d, only_over=False):
    def one(k, a, v):
        pct = ' (%+.1f %%)' % (100.0 * (v - a) / a) if a else ''
        return '%s %s -> %s%s' % (k, a, v, pct)
    return ', '.join(one(k, a, v) for k, a, v, over in d if over or not only_over)


def read():
    if not HISTORY.exists():
        return []
    return [json.loads(l) for l in HISTORY.read_text().splitlines() if l.strip()]


def anchor(check, hist=None):
    """The entry the drift of `check` is counted from: the last anchor or accepted record."""
    for e in reversed(hist if hist is not None else read()):
        if e['check'] == check and (e['kind'] == 'anchor' or (e['kind'] == 'record' and e.get('accepted'))):
            return e
    return None


def package_key(core, chapter):
    return hashlib.sha1(Path(core).read_bytes() + Path(chapter).read_bytes()).hexdigest()[:12]


def _git(*a):
    return subprocess.run(['git', '-C', str(HERE), *a], capture_output=True, text=True).stdout.strip()


def _append(e):
    with open(HISTORY, 'a') as f:
        f.write(json.dumps(e, separators=(',', ':'), ensure_ascii=False) + '\n')


def _entry(kind, check, nums, key):
    # (what is built changed since HEAD: the history and the targets themselves do not count)
    dirty = _git('status', '--porcelain', '--untracked-files=no', '--', '..', '../../../runtime',
                 '../../../lib', ':!../tools', ':!*.md', ':!*.jsonl', ':!*_baseline.json')
    return dict(kind=kind, check=check, when=time.strftime('%Y-%m-%d %H:%M'),
                head=_git('rev-parse', '--short=7', 'HEAD'), dirty=bool(dirty), key=key, numbers=nums)


def log_check(check, b, key, result, tol):
    """A run: its numbers once per packages (key) and check, and the drift from the anchor
    printed (a run is held to its target by the check; the anchor holds the re-records)."""
    nums, hist = numbers(check, b), read()
    a = anchor(check, hist)
    if a:
        d = drift(nums, a['numbers'], tol)
        over = [x for x in d if x[3]]
        print('drift since the anchor %s (%s): %s' % (a.get('commit') or a['head'], a['when'][:10],
              ('over the tolerance: ' + show(d, True)) if over else 'within the tolerance'))
    if any(e['kind'] == 'check' and e['check'] == check and e.get('key') == key for e in hist):
        return
    e = _entry('check', check, nums, key)
    e['result'] = result
    _append(e)


def record(check, new, old, key, tol, accept=None):
    """A target written again: refused (False, nothing logged) when its numbers drift from
    the anchor beyond the tolerance and the user has not accepted it; else logged (True)."""
    nums = numbers(check, new)
    a = anchor(check)
    d = drift(nums, a['numbers'], tol) if a else []
    over = [x for x in d if x[3]]
    if over and not accept:
        print('REFUSED the new %s target drifts from the anchor %s (%s) beyond the check\'s tolerance: %s'
              % (check, a.get('commit') or a['head'], a['when'][:10], show(d, True)))
        print('        regain the speed, or have the user accept it: --accept-drift "their reason" '
              '(logged in %s; those numbers become the anchor)' % HISTORY.name)
        return False
    e = _entry('record', check, nums, key)
    e['before'] = numbers(check, old) if old else None
    e['drift'] = {k: [x, v] for k, x, v, _ in d}
    if over:
        e['accepted'] = accept
        e['over'] = [k for k, *_ in over]
    _append(e)
    print('history: %s target recorded%s' % (check, ' (drift accepted: %s)' % accept if over else ''))
    return True


def main():
    import argparse
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--check', choices=('fluidity', 'real', 'ram'))
    a = ap.parse_args()
    hist = read()
    for check in [a.check] if a.check else ('fluidity', 'real', 'ram'):
        an = anchor(check, hist)
        print('%s: anchor %s (%s)%s' % (check, an and (an.get('commit') or an['head']), an and an['when'][:10],
                                       ' accepted: ' + an['accepted'] if an and an.get('accepted') else ''))
        for e in hist:
            if e['check'] == check and e['kind'] in ('record', 'anchor'):
                print('  %-6s %-8s %s  %s' % (e['kind'], e.get('commit') or e['head'], e['when'][:10],
                                             show(drift(e['numbers'], an['numbers'], {})) if an else ''))
    return 0


if __name__ == '__main__':
    sys.exit(main())
