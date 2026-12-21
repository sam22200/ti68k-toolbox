#!/usr/bin/env python3
"""Run campaign check suites (make test, make guard...) in parallel, safely.

The campaign Makefile is .NOTPARALLEL: generated banks once ran as a mixed set (four core
banks from one rule, three rebuilt and one stale), a check matched nothing. So the suites
run here in two phases:

  1. inputs   every prerequisite of the suites' checks (data banks, headers, packages,
              the shared fxdata links), built by a SERIAL make, as before; the
              parallel phase then gets every one of them as `make -o` (never remade),
              so it cannot regenerate a bank. (`make -q` cannot stand in: several rules
              run on purpose and rewrite their file only when it changes, .fxpool and
              title_assets.py among them, so -q always calls them stale.)
  2. checks   the checks themselves (each compiles its own binary, then runs it; a
              battle check links the battle compiled once per flag set, probe-*, ~0.2 s
              instead of ~6 s) by `make -j CHECKS_PARALLEL=1`: the
              Makefile drops .NOTPARALLEL and runs the binaries one at a time under
              a lock (they share data/ffsave.sav and x/qa/fxdata; ~4 s in all).

The checks and their inputs are read from make's own database (`make -qp`), so a check
added to `test:` or `guard:` is picked up without a second list. An input named in the
Makefile's PARALLEL_INPUTS (the battle compiled once per flag set, probe-*) is built in
phase 2 instead, after every serial input (it reads their headers), its own prerequisites
in phase 1: it writes only its own directory, and five 6 s compiles run side by side.

    run_checks.py GOAL... [--jobs N] [--inputs-built]   (Makefile: make test-j, guard-j, test-guard-j)

--inputs-built: phase 1 already ran (ship_gate.py builds the inputs first, to see which
generated files moved): every input is only passed as `make -o`.

Each GOAL is an aggregate: its prerequisites are the checks (its own recipe, an echo, is not
run).
"""
import argparse
import os
import re
import subprocess
import sys
import time

RULE = re.compile(r'^([^#\s][^=]*?):(?![=:])\s*(.*)$')


def database(make, goals):
    """{target: (prerequisites, order-only, has recipe)}, the phony set and PARALLEL_INPUTS,
    from make -qp."""
    out = subprocess.run(make + ['-qp'] + goals, capture_output=True, text=True).stdout
    # -q still runs a recipe calling $(MAKE) (a missing ../oracle.h in a fresh clone): the
    # child prints its own database first, so only the last one is this Makefile's.
    out = out[max(0, out.rfind('# Make data base, printed on')):]
    rules, phony, cur, late = {}, set(), None, set()
    for line in out.splitlines():
        if line.startswith('PARALLEL_INPUTS := '):
            late.update(line.split(':=', 1)[1].split())
            continue
        if line.startswith('\t') and cur:
            rules[cur][2] = True
            continue
        if not line.strip() or line.startswith('#'):
            if not line.strip():
                cur = None
            continue
        m = RULE.match(line)
        if not m or ' = ' in line or ':=' in line:
            cur = None
            continue
        names, deps = m.group(1).split(), m.group(2)
        normal, _, order = deps.partition('|')
        if names == ['.PHONY']:
            phony.update(normal.split())
            continue
        for n in names:
            r = rules.setdefault(n, [[], [], False])
            r[0] += normal.split(); r[1] += order.split()
        cur = names[0] if len(names) == 1 else None
    return rules, phony, late


def plan(rules, phony, goals, late=()):
    """The checks (the recipes under the aggregate goals) and their inputs; a late input
    (PARALLEL_INPUTS) is left to the parallel phase and its prerequisites become inputs."""
    checks, inputs, seen = [], [], set()

    def need(d):
        if d in late:
            normal, order, _ = rules.get(d, ([], [], False))
            for p in normal + order:
                need(p)
        elif d not in inputs:
            inputs.append(d)

    def walk(t):
        if t in seen:
            return
        seen.add(t)
        normal, order, recipe = rules.get(t, ([], [], False))
        # an aggregate: a goal named here (test, guard: their recipe only says "no tests" or
        # "every rule holds") or a phony target with no recipe under one
        if t in goals or (t in phony and not recipe):
            for d in normal:
                walk(d)
            for d in order:
                need(d)
            return
        checks.append(t)
        for d in normal + order:
            need(d)

    for g in goals:
        walk(g)
    inputs = [d for d in inputs if d not in checks]
    return checks, inputs


def suites(make, goals):
    """(checks, inputs) of these aggregate goals, from make's database."""
    rules, phony, late = database(make, goals)
    return plan(rules, phony, goals, late)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('goals', nargs='+')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 4)
    ap.add_argument('--inputs-built', action='store_true')
    a = ap.parse_args()
    make = [os.environ.get('MAKE', 'make')]
    checks, inputs = suites(make, a.goals)
    if not checks:
        sys.exit('run_checks: no check under %s' % ' '.join(a.goals))
    t0 = time.time()
    print('run_checks: %d checks, %d inputs (serial first)' % (len(checks), len(inputs)), flush=True)
    if inputs and not a.inputs_built and subprocess.run(make + inputs).returncode:
        sys.exit('run_checks: building the inputs failed')
    t1 = time.time()
    print('run_checks: inputs in %.0f s; %d checks on %d jobs' % (t1 - t0, len(checks), a.jobs), flush=True)
    os.makedirs('x/qa', exist_ok=True)                   # the run lock's directory
    keep = [o for d in inputs for o in ('-o', d)]       # no input is remade in parallel
    r = subprocess.run(make + ['-j%d' % a.jobs, '-k', '-Otarget', 'CHECKS_PARALLEL=1'] + keep + checks)
    print('run_checks: checks in %.0f s, %s' % (time.time() - t1, 'all passed' if not r.returncode else 'FAILED'))
    return r.returncode


if __name__ == '__main__':
    sys.exit(main())
