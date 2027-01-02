#!/usr/bin/env python3
"""The ISO-to-calculator contract for every combat effect the chapter ships.

An effect reaches the TI through one command: `effect_export.py <id>` with a
trim that a human chose on a four-panel sheet and a PS1-vs-TI reel. That
command used to live in three places -- the campaign `Makefile`, the row in
`EFFECT_CHOICES.md` and whatever the last session typed -- and they drifted:
E163 lost its `--fit 400` in the Makefile while the sheet still claimed it, and
E170's `--keep` was fixed in one file and not the other on the same afternoon.

So the command lives HERE, once, in `campaign/effects.json`, together with
**the SHA-256 of the bytes it produced**. The export is deterministic (same
disc, same arguments, same bytes: verified), so the hash is a contract. Rebuild
from the ISO and the hash matches, or the pipeline changed and somebody has to
say so.

    effect_manifest.py build 0x09b --out data/ffe163.bin   what the Makefile runs
    effect_manifest.py index                               the effect_index.py arguments
    effect_manifest.py check [0x09b ...]                   re-export, compare hashes
    effect_manifest.py record [0x09b ...]                  refresh after a new verdict
    effect_manifest.py list                                the table, for a human

`check` needs the local disc; without it there is nothing to rebuild from and
the command says so and stops at the hashes of the files on disk.

The three NATIVE entries (Holy Explosion, Holy, Meteor) are not exported from
the disc at all: they are recorded programs replayed by the module image, so
their line carries the hash of the shipped `.bin` and nothing to rebuild.

A SHARED entry (the Effects Studio's E5, studio/EFFECT_STUDIO.md) points another
ability at a bank that already ships (`bank`, `of` its ability, `head`): an index
row and nothing else, no export, no hash.
"""
import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import core_audit

HERE = Path(__file__).resolve().parent
CAMPAIGN = HERE.parent / 'campaign'
MANIFEST = CAMPAIGN / 'effects.json'
PY = sys.executable

# The two pools, named so a row says WHICH budget it was judged against rather
# than repeating two numbers that the campaign Makefile also holds.
POOLS = {'fx': '9512,3000', 'gain': '4756,1500'}


def load():
    return json.loads(MANIFEST.read_text())


def entry(man, ability):
    key = ability.lower()
    for e in man['effects']:
        if e['ability'].lower() == key:
            return e
    sys.exit('%s: no such ability in %s' % (ability, MANIFEST.name))


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def export(e, out):
    """Run the one command this effect ships as, and report what it made."""
    cmd = [PY, str(HERE / 'effect_export.py'), str(e['effect'])]
    cmd += e['args'] + ['--pool', POOLS[e['pool']], '--out', str(out)]
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode:
        sys.stdout.write(p.stdout + p.stderr)
        sys.exit('%s: export failed' % e['ability'])
    return p.stdout


def figures(out, text):
    """The numbers the sheet and the index are decided on, off the export."""
    got = {'sha256': sha256(out), 'bytes': Path(out).stat().st_size}
    m = re.search(r'(\d+) images sur (\d+)', text)
    if m:
        got['images'], got['images_total'] = int(m.group(1)), int(m.group(2))
    m = re.search(r'(\d+) ticks au total', text)
    if m:
        got['ticks'] = int(m.group(1))
    m = re.search(r'premiere image au tick (\d+)', text)
    if m:
        got['lead'] = int(m.group(1))
    m = re.search(r'le choc au tick (\d+)', text)
    if m:
        got['land'] = int(m.group(1))
    m = re.search(r'boite max (\d+)x(\d+)', text)
    if m:
        got['box'] = '%sx%s' % m.groups()
    m = re.search(r'hauteur au-dessus des pieds : (\d+) px', text)
    if m:
        got['real_head'] = int(m.group(1))
    return got


FIELDS = ('sha256', 'bytes', 'images', 'images_total', 'ticks', 'box', 'real_head', 'lead', 'land')


def cmd_build(a):
    e = entry(load(), a.ability)
    if e['kind'] != 'bank':
        sys.exit('%s is %s, not a bank: nothing to export' % (e['ability'], e['kind']))
    sys.stdout.write(export(e, a.out))
    got = sha256(a.out)
    if got != e['sha256']:
        print('  ATTENTION: %s != %s du manifeste' % (got[:16], e['sha256'][:16]))
    return 0


def cmd_index(a):
    """The argument list `effect_index.py` is called with, from one source.

    A bank entry is `abil:bank:head[*][:flight]` (`once`: one play over the area) (a fall from the sky: 128 + its `land`), a native one `abil:@prim:head:ticks:file`,
    and the head is the CAMERA's, capped: an effect taller than the camera's
    reach keeps its size and runs off the top of the screen.
    """
    man = load()
    out = []
    for e in man['effects']:
        if e['kind'] in ('bank', 'shared'):     # shared: another ability playing a shipped bank
            out.append('%s:%s:%d%s%s' % (e['ability'], e['bank'], e['head'], '*' if e.get('once') else '',
                                       ':%d' % e['flight'] if 'flight' in e else
                                       ':%d' % (128 + e['land']) if 'land' in e else ''))
        else:
            out.append('%s:%s:%d%s:%d:data/%s.bin'
                       % (e['ability'], e['entry'], e['head'],
                          '*' if e.get('once') else '', e['ticks'], e['program']))
    print(' '.join(out))
    return 0


def cmd_check(a):
    man = load()
    chosen = [entry(man, x) for x in a.ability] if a.ability else man['effects']
    disc = core_audit.DEFAULT_DISC
    bad = 0
    with tempfile.TemporaryDirectory() as tmp:
        # Each bank is re-exported by its own process: all at once, printed in order.
        def rebuild(i, e):
            out = Path(tmp) / ('%d-%s.bin' % (i, e['bank']))
            return figures(out, export(e, out))
        banks = disc.exists() and [(i, e) for i, e in enumerate(chosen) if e['kind'] == 'bank']
        with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as pool:
            made = {i: pool.submit(rebuild, i, e) for i, e in (banks or [])}
            for i, e in enumerate(chosen):
                if e['kind'] == 'shared':
                    print('%-6s %-18s partage %s' % (e['ability'], e['bank'], e['of']))
                    continue
                if e['kind'] != 'bank':
                    shipped = CAMPAIGN / 'data' / ('%s.bin' % e['program'])
                    if not shipped.exists():
                        print('%-6s %-18s pas construit' % (e['ability'], e['program']))
                        continue
                    ok = sha256(shipped) == e['sha256']
                    bad += not ok
                    print('%-6s %-18s %s' % (e['ability'], e['program'],
                                             'OK' if ok else 'HASH DIFFERENT (fichier livre)'))
                    continue
                if not disc.exists():
                    print('%-6s %-18s disque absent, non reconstruit' % (e['ability'], e['bank']))
                    continue
                got = made[i].result()
                diff = [f for f in FIELDS if f in e and e[f] != got.get(f)]
                bad += bool(diff)
                print('%-6s %-18s %s%s' % (e['ability'], e['bank'], 'OK' if not diff else 'DIFFERENT: ',
                                           '' if not diff else ', '.join(
                                               '%s %s -> %s' % (f, e[f], got.get(f)) for f in diff)))
    print('%d entrees, %d divergentes' % (len(chosen), bad))
    return 1 if bad else 0


def cmd_record(a):
    man = load()
    chosen = [entry(man, x) for x in a.ability] if a.ability else man['effects']
    with tempfile.TemporaryDirectory() as tmp:
        for e in chosen:
            if e['kind'] == 'shared':
                continue
            if e['kind'] != 'bank':
                shipped = CAMPAIGN / 'data' / ('%s.bin' % e['program'])
                if shipped.exists():
                    e['sha256'] = sha256(shipped)
                    e['bytes'] = shipped.stat().st_size
                continue
            out = Path(tmp) / ('%s.bin' % e['bank'])
            e.update(figures(out, export(e, out)))
            print('%-6s %-18s %s %d o' % (e['ability'], e['bank'], e['sha256'][:16], e['bytes']))
    MANIFEST.write_text(json.dumps(man, indent=2, ensure_ascii=False) + '\n')
    return 0


def cmd_list(a):
    man = load()
    print('%-6s %-18s %-10s %-34s %7s %5s %7s' %
          ('abil', 'nom', 'banc', 'arguments', 'octets', 'img', 'sha'))
    for e in man['effects']:
        what = ' '.join(e['args']) if e['kind'] == 'bank' else \
            '(partage %s)' % e['of'] if e['kind'] == 'shared' else '(%s, enregistre)' % e['kind']
        print('%-6s %-18s %-10s %-34s %7s %5s %7s' %
              (e['ability'], e['name'][:18], e.get('bank') or e.get('program', ''),
               what[:34], e.get('bytes', '-'), e.get('images', '-'), e.get('sha256', '-')[:7]))
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    b = sub.add_parser('build', help="export one effect the way the manifest records it")
    b.add_argument('ability')
    b.add_argument('--out', type=Path, required=True)
    b.set_defaults(fn=cmd_build)
    i = sub.add_parser('index', help="the effect_index.py argument list")
    i.set_defaults(fn=cmd_index)
    c = sub.add_parser('check', help="re-export from the disc and compare the hashes")
    c.add_argument('ability', nargs='*')
    c.set_defaults(fn=cmd_check)
    r = sub.add_parser('record', help="refresh the figures and hashes after a verdict")
    r.add_argument('ability', nargs='*')
    r.set_defaults(fn=cmd_record)
    l = sub.add_parser('list', help="the table, for a human")
    l.set_defaults(fn=cmd_list)
    a = ap.parse_args()
    return a.fn(a)


if __name__ == '__main__':
    sys.exit(main())
