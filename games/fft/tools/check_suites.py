#!/usr/bin/env python3
"""Every check runs in a suite, or says why not.

    check_suites.py [--list]        (campaign: make suites-check; --list prints the outside set)

A *-test / *-check target of games/fft/campaign/Makefile or games/fft/Makefile must be
reached from the campaign's `test` or `guard`, or be listed in campaign/checks_outside.txt
with a reason. A games/fft target NAME is reached through the campaign's fft-NAME. The list
is kept honest both ways: an entry that a suite now runs, or that no longer exists, fails too.
Read from make's own database (run_checks.py), so the aliases and aggregates resolve as make
resolves them.
"""
import os
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from run_checks import database, plan

CAMPAIGN = Path(__file__).resolve().parents[1] / 'campaign'
NAME = re.compile(r'^[a-z0-9][a-z0-9-]*-(test|check)$')


def targets(rules):
    return {t for t, (normal, order, recipe) in rules.items() if NAME.match(t) and (recipe or normal or order)}


def main():
    make = [os.environ.get('MAKE', 'make')]
    os.chdir(CAMPAIGN)
    rules, phony, _ = database(make, ['test', 'guard'])
    checks, _ = plan(rules, phony, ['test', 'guard'])
    # an alias (core-packages-check: packages-check) or aggregate under a suite is in it too
    run = set(checks) | {t for t in rules if any(d in checks for d in rules[t][0]) and not rules[t][2]}
    fft_rules, _, _ = database(make + ['-C', '..'], ['test'])
    mine = targets(rules)
    fft = {t for t in targets(fft_rules) if 'fft-' + t not in mine}
    run |= {t[4:] for t in checks if t.startswith('fft-')}
    outside = {}
    for n, line in enumerate((CAMPAIGN / 'checks_outside.txt').read_text().splitlines(), 1):
        line = line.split('#', 1)[0].strip()
        if line:
            name, _, why = line.partition(' ')
            assert why.strip(), 'checks_outside.txt:%d: %s gives no reason' % (n, name)
            outside[name] = why.strip()
    every = (mine | fft) - {'test', 'guard'}
    if '--list' in sys.argv:
        print('\n'.join(sorted(every - run)))
        return 0
    bad = ['%s: in no suite, not in checks_outside.txt' % t for t in sorted(every - run - set(outside))]
    bad += ['checks_outside.txt: %s now runs in a suite, remove it' % t for t in sorted(set(outside) & run)]
    bad += ['checks_outside.txt: %s is no target any more' % t for t in sorted(set(outside) - every)]
    print('suites: %d checks run, %d outside with a reason, %d problems' % (len(every & run), len(set(outside) & every), len(bad)))
    for b in bad:
        print('  ' + b)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
