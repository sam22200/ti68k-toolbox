#!/usr/bin/env python3
"""Where FFT's battle code should live: proposals, read from what the build measured
(campaign/RESIDENT_BUDGET.md "The report and the placement tool").

    placement.py banks [--modules data/modules.json] [--apply] [--fft-h fft.h]
    placement.py functions [--log x/resident/fftbat.log] [--profiles x/resident] [--top N]

banks: the module banks are contiguous id ranges (tools/module.py cuts them to balance the
largest), so an image's id decides its bank. Prints every bank's margin and the one or two id
swaps that give the largest smallest margin -- the cure when a bank is over BANK_BUDGET, as on
2026-12-15 when 65,284 bytes for 65,000 were fixed by swapping two ids by hand. --apply writes
the swap into fft.h's `#define MOD_*` (the Makefile names its images, so fft.h is the only
place an id lives); rebuild the packages, then run the guard.

functions: the resident's C functions no profile of `make resident-prof` saw called (a walk,
AI turns, a camera scroll: x/resident/prof-*.json), each with the callees only it reaches,
the bytes that would leave the resident, an estimate of what the move costs back (a context
entry per resident name it uses, a module call per call site), and the module images that
have room for it: under MOD_ZONE (no RAM grows) and in a bank with that margin. Code that
reaches `mod_call` cannot run from the zone (it would load an image over itself): it goes to
an image run from a block of its own, as MOD_SCENARIO does. Proposals only: moving a function
is a source change (an op of the image, its call sites, its references), made by hand and
checked like any other (PC = TI checksums, the guard).
"""
import argparse
import itertools
import json
import re
import sys
from pathlib import Path

import resident_report as R

HERE = Path(__file__).resolve().parent
CAMPAIGN = HERE.parent / 'campaign'
RARE = 0.0              # calls a game frame at most for a function to be proposed: never seen
REF_COST = 4            # a resident name the moved code uses: a pointer in a context table
CALL_COST = 8           # a call site becomes mod_call(id, op, arg) instead of a bsr
OP_COST = 16            # the image's dispatch of one more op
CONDUCTOR = 'mod_call'  # a module running in the zone may not reach it (RESIDENT_BUDGET.md)
# The images that never run from the zone, so may call mod_call: MOD_SCENARIO runs from the view
# buffer. (MOD_SURF has a block of its own too, but sets itself up in the zone first.)
CONDUCTOR_HOSTS = ('MOD_SCENARIO',)
# MOD_SCENARIO runs from the view buffer, so it overwrites the view: a host only for a cold load
# (the view is decoded again after it), never for code another battle frame runs. And it cannot
# hold code that runs without that buffer: game_init (MOD_RESOURCES, which it calls, allocates
# it) and final_release (frees it); nor code reaching scen_call, which copies MOD_SCENARIO over
# the view buffer and would overwrite its own caller -- or, from the zone, the zone (its
# image calls mod_call), so that code stays resident.
VIEW_LOADER = 'scen_call'
VIEWLESS = ('game_init', 'final_release')


# ---- banks ------------------------------------------------------------------------------

def bank_bytes(records):
    """A bank's bytes as tools/module.py counts them: header and one directory word an image."""
    return 14 + sum(r + 2 for r in records)


def best_cuts(records, nbanks):
    """tools/module.py's split, exactly: the cuts minimising the largest bank, the earliest of
    equal ones (its min() over the cuts in lexicographic order)."""
    n = len(records)
    pre = [0]
    for r in records:
        pre.append(pre[-1] + r + 2)
    def sizes(cuts):
        edges = (0,) + cuts + (n,)
        return [14 + pre[b] - pre[a] for a, b in zip(edges, edges[1:])]
    cuts = min(itertools.combinations(range(1, n), nbanks - 1), key=lambda c: max(sizes(c)))
    return cuts, sizes(cuts)


def min_max(records, nbanks):
    """The smallest possible largest bank for this order: binary search on the bound with a
    greedy fill (fast enough to try every id swap)."""
    lo, hi = max(14 + r + 2 for r in records), bank_bytes(records)
    while lo < hi:
        mid = (lo + hi) // 2
        used, cur = 1, 14
        for r in records:
            if cur + r + 2 > mid:
                used, cur = used + 1, 14
            cur += r + 2
        if used <= nbanks:
            hi = mid
        else:
            lo = mid + 1
    return lo


def swapped(order, pairs):
    o = list(order)
    for i, j in pairs:
        o[i], o[j] = o[j], o[i]
    return o


def propose_banks(modules, depth=2, beam=40):
    """[(largest bank, pairs)] best first (fewer swaps on a tie): no swap, every single swap,
    and pairs of swaps whose first is among the best `beam` singles (~2 s)."""
    recs = [i['record'] for i in modules['images']]
    nb, budget = len(modules['banks']), modules['budget']
    n = len(recs)
    singles = []
    for i in range(n):
        for j in range(i + 1, n):
            singles.append((min_max(swapped(recs, [(i, j)]), nb), ((i, j),)))
    singles.sort()
    out = [(min_max(recs, nb), ())] + singles
    if depth > 1:
        doubles = []
        for _, (p,) in singles[:beam]:
            for _, (q,) in singles:
                if set(p) & set(q) or q <= p:
                    continue
                doubles.append((min_max(swapped(recs, [p, q]), nb), (p, q)))
        out += doubles
    out.sort(key=lambda c: (c[0], len(c[1]), c[1]))
    return out


def bank_lines(modules, pairs=()):
    recs = [i['record'] for i in modules['images']]
    names = [i['name'] for i in modules['images']]
    order = swapped(range(len(recs)), pairs)
    recs2 = [recs[k] for k in order]
    cuts, sizes = best_cuts(recs2, len(modules['banks']))
    edges = (0,) + tuple(cuts) + (len(recs),)
    out = []
    for b, (lo, hi) in enumerate(zip(edges, edges[1:])):
        margin = modules['budget'] - sizes[b]
        out.append('    bank %d  ids %2d-%-2d  %6d  margin %6d%s' % (
            b, lo, hi - 1, sizes[b], margin, '  OVER' if margin < 0 else ''))
    return out, sizes


def apply_swaps(fft_h, modules, pairs):
    """Exchange the ids of each pair in fft.h's `#define MOD_X N` lines."""
    text = Path(fft_h).read_text()
    names = {i['id']: i['name'] for i in modules['images']}
    for i, j in pairs:
        a, b = names[i], names[j]
        for name, old, new in ((a, i, j), (b, j, i)):
            pat = re.compile(r'^(#define %s )%d\b' % (re.escape(name), old), re.M)
            if len(pat.findall(text)) != 1:
                raise SystemExit('placement: fft.h has no single "#define %s %d"' % (name, old))
            text = pat.sub(lambda m: m[1] + '\0%d' % new, text)
        names[i], names[j] = b, a
    Path(fft_h).write_text(text.replace('\0', ''))


def banks_main(a):
    modules = json.loads(Path(a.modules).read_text())
    names = {i['id']: i['name'] for i in modules['images']}
    budget = modules['budget']
    lines, sizes = bank_lines(modules)
    print('module banks now (%d bytes each, %s):' % (budget, a.modules))
    print('\n'.join(lines))
    best = propose_banks(modules, depth=a.swaps)
    now = max(sizes)
    better = []
    for n in range(1, a.swaps + 1):     # the best with one swap, then with two
        c = next((c for c in best if len(c[1]) == n), None)
        if c and c[0] < now and (not better or c[0] < better[-1][0]):
            better.append(c)
    if not better:
        print('no id swap gives a larger smallest margin (%d)' % (budget - now))
        return 1 if now > budget else 0
    better.sort()
    print('proposed (the largest bank, smallest first):')
    for worst, pairs in better:
        swaps = ', '.join('%s %d <-> %s %d' % (names[i], i, names[j], j) for i, j in pairs)
        print('  %s: largest bank %d, smallest margin %d%s' % (
            swaps, worst, budget - worst, '' if worst <= budget else '  (still OVER)'))
    worst, pairs = better[0]
    lines, _ = bank_lines(modules, pairs)
    print('with the first:')
    print('\n'.join(lines))
    if a.apply:
        if worst > budget:
            raise SystemExit('placement: no swap makes the banks fit; nothing written')
        apply_swaps(a.fft_h, modules, pairs)
        print('written to %s; rebuild (make -C games/fft/campaign packages), then the guard' % a.fft_h)
        return 0
    return 1 if now > budget else 0


# ---- functions --------------------------------------------------------------------------

def reaches(graph, start, target):
    """Whether `target` is reachable from `start` over code references."""
    seen, todo = set(), [start]
    while todo:
        n = todo.pop()
        if n == target:
            return True
        if n in seen:
            continue
        seen.add(n)
        todo += graph.get(n, ())
    return False


def closure(root, fns, code_callers, cold):
    """The root and the cold functions only it reaches: the bytes that leave with it (the
    measure of RESIDENT_BUDGET.md, where game_scenario's 1,992 bytes were 2,704 with them)."""
    group = {root}
    changed = True
    while changed:
        changed = False
        for g in list(group):
            for r in fns[g].refs:
                if r in fns and r not in group and r in cold:
                    if set(code_callers.get(r, {})) <= group:
                        group.add(r)
                        changed = True
    return group


def placements(modules, size, conductor, view=True):
    """[(image name, room)] that can take `size` more bytes: a zone image staying under
    MOD_ZONE, or (for code reaching mod_call) an image run from a block of its own; none
    for code reaching mod_call that cannot run from the view buffer (view False)."""
    if not modules or (conductor and not view):
        return []
    budget, zone = modules['budget'], modules['zone']
    margin = {}
    for b in modules['banks']:
        for k in range(b['first'], b['end']):
            margin[k] = budget - b['bytes']
    special = set(modules.get('block', [])) | set(modules.get('own', []))
    out = []
    for i in modules['images']:
        k = i['id']
        if conductor != (i['name'] in CONDUCTOR_HOSTS):
            continue
        if not conductor and k in special:
            continue
        room = min(zone - i['size'], margin[k])
        if room >= size:
            out.append((i['name'], room))
    out.sort(key=lambda x: -x[1])
    return out


def propose_functions(syms, profs, modules, rare=RARE):
    """[dict] one per cold group, the largest net gain first."""
    fns = R.functions(syms)
    every = R.callers(syms)
    code = {n for n, s in syms.items() if s.kind == 'code'}
    code_callers = {n: {c: k for c, k in cs.items() if c in code} for n, cs in every.items()}
    graph = {n: [r for r in s.refs if r in code] for n, s in syms.items()}
    seen_calls = lambda n: R.per_frame(n, profs)
    cold = {n for n in fns if seen_calls(n) is not None and seen_calls(n) <= rare
            and not R.ran(n, profs)}
    # never proposed: what data points at (ModCtx's table, handlers) or other objects call
    pinned = {n for n in cold if any(c not in code or syms[c].obj != R.OBJ for c in every.get(n, {}))}
    pinned |= {n for n in cold if not every.get(n)}     # (the entry: nothing in the image calls it)
    out = []
    groups = {r: closure(r, fns, code_callers, cold - pinned) for r in cold - pinned}
    inner = {g for r, gs in groups.items() for g in gs if g != r}
    for root in sorted(set(groups) - inner, key=lambda n: -fns[n].size):   # each function once
        group = groups[root]
        size = sum(fns[g].size for g in group)
        sites = sum(k for g in group for c, k in every.get(g, {}).items() if c not in group)
        names = {r for g in group for r in fns[g].refs if r not in group}
        loader = any(reaches(graph, g, VIEW_LOADER) for g in group)
        conductor = loader or any(reaches(graph, g, CONDUCTOR) for g in group)
        view = not loader and not group & set(VIEWLESS)
        cost = REF_COST * len(names) + CALL_COST * sites + OP_COST
        out.append(dict(root=root, group=sorted(group - {root}), bytes=size, sites=sites,
                        refs=len(names), cost=cost, net=size - cost, conductor=conductor, view=view,
                        callers=sorted(c for g in group for c in every.get(g, {}) if c not in group),
                        into=placements(modules, size, conductor, view)))
    out.sort(key=lambda p: -p['net'])
    return out


def functions_main(a):
    text = Path(a.log).read_text(errors='replace') if Path(a.log).exists() else ''
    syms = R.symbols(text) if text else None
    if not syms:
        raise SystemExit('placement: no ld-tigcc dumps in %s (make packages writes them)' % a.log)
    profs = R.profiles(a.profiles)
    if not profs:
        raise SystemExit('placement: no profiles in %s: make -C games/fft/campaign resident-prof' % a.profiles)
    modules = json.loads(Path(a.modules).read_text()) if Path(a.modules).exists() else {}
    props = [p for p in propose_functions(syms, profs, modules) if p['net'] > 0]
    print('cold resident functions (never run in: %s), the largest net gain first;' %
          ', '.join('%s %d frames' % p[:2] for p in profs))
    print('the profiles play Orbonne: a path another map takes (water, monsters) may be hot there;')
    print('bytes = the function and the cold callees only it reaches; cost = an estimate of what')
    print('the move adds back (%d a resident name used, %d a call site, %d the op):' %
          (REF_COST, CALL_COST, OP_COST))
    for p in props[:a.top]:
        where = (', '.join('%s (room %d)' % x for x in p['into'][:3])
                 or 'no image has the room (a bank margin? placement.py banks)')
        kind = 'reaches mod_call: an own-block image' if p['conductor'] else 'zone image'
        if p['conductor'] and not p['view']:
            kind, where = 'stays resident', 'reaches mod_call and cannot run from the view buffer'
        elif p['conductor'] and p['into']:
            where += ' -- it overwrites the view: only if this runs during a load'
        print('  %5d net  %5d bytes  -%4d  %s%s' % (p['net'], p['bytes'], p['cost'], p['root'],
              ' (+%s)' % ', '.join(p['group']) if p['group'] else ''))
        print('             called from %s; %s: %s' % (', '.join(sorted(set(p['callers']))) or '-', kind, where))
    movable = [p for p in props if p['view'] or not p['conductor']]
    print('%d groups, %d bytes net in all that may move (estimates; a module image builds -mpcrel,'
          ' a little larger)' % (len(movable), sum(p['net'] for p in movable)))
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('mode', choices=('banks', 'functions'))
    ap.add_argument('--modules', default=str(CAMPAIGN / 'data/modules.json'))
    ap.add_argument('--log', default=str(CAMPAIGN / 'x/resident/fftbat.log'))
    ap.add_argument('--profiles', default=str(CAMPAIGN / 'x/resident'))
    ap.add_argument('--fft-h', default=str(HERE.parent / 'fft.h'))
    ap.add_argument('--apply', action='store_true', help='banks: write the first proposal into fft.h')
    ap.add_argument('--swaps', type=int, choices=(1, 2), default=2, help='banks: at most this many id swaps')
    ap.add_argument('--top', type=int, default=15)
    a = ap.parse_args()
    return banks_main(a) if a.mode == 'banks' else functions_main(a)


if __name__ == '__main__':
    sys.exit(main())
