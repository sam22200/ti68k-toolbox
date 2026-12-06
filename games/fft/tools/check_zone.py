#!/usr/bin/env python3
"""The module execution zone must not grow without a decision.

    check_zone.py MODULES_H BASELINE.json [--save-baseline]

MOD_ZONE (tools/module.py: the largest image that runs from it) is resident RAM taken from
every battle's heap. Larger than the baseline fails, with the growth; smaller passes and
says so (a smaller baseline is then worth saving). A deliberate growth: --save-baseline.
"""
import json
import re
import sys
from pathlib import Path


def main():
    head, base = Path(sys.argv[1]), Path(sys.argv[2])
    zone = int(re.search(r'#define MOD_ZONE (\d+)', head.read_text())[1])
    if '--save-baseline' in sys.argv:
        base.write_text(json.dumps({'MOD_ZONE': zone}, indent=1) + '\n')
        print('zone: baseline %d bytes saved' % zone)
        return 0
    was = json.loads(base.read_text())['MOD_ZONE']
    if zone > was:
        print('zone: MOD_ZONE %d bytes, %d over the baseline %d: the largest module image grew '
              '(tools/module.py prints every image); deliberate? check_zone.py %s %s --save-baseline'
              % (zone, zone - was, was, head, base))
        return 1
    print('zone: MOD_ZONE %d bytes (baseline %d%s)' % (zone, was, ', smaller: save it' if zone < was else ''))
    return 0


if __name__ == '__main__':
    sys.exit(main())
