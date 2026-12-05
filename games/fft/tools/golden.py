#!/usr/bin/env python3
"""The reference hashes of every file FFT generates from the disc (STUDIO_PLAN.md, P0.2).

The extractor must turn the reference disc into exactly these files. `write` records
today's tree; `check` compares a tree against the record and lists every file that is
missing, extra or different -- the test `make from-iso` will run in an empty clone (P1.4).

The set is every git-ignored file under games/fft except build products: compiled
programs and module images (code, not disc data), test binaries, logs, saves, stamps
and the review directories x/. Programs are hashed by the build's own checks.

usage: golden.py write|check [--tree ROOT] [--disc CUE] [--out FILE]
"""
import argparse
import hashlib
import json
from pathlib import Path
import platform
import re
import subprocess
import sys

REPO = Path(__file__).resolve().parents[3]
GOLDEN = REPO / 'games/fft/manifest/golden.json'
DISC = REPO / 'roms/ps1/Final Fantasy Tactics (USA)/Final Fantasy Tactics (USA).cue'
SCHEMA = 'FFT_GOLDEN_1'
# build products, not extraction outputs
SKIP = re.compile(r'(^|/)x/|\.(89z|9xz|v2z|log|sav|stamp|o|s)$|_(test|pc)$|(^|/)-$'
                  r'|^games/fft/campaign/ff[a-z]*core\.89y$')
TOOLS = ('tools/bin/lzsa', 'tools/bin/zx0', 'tools/gcc4ti-bin/bin/ttbin2oth')


def sha(path, chunk=1 << 20):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        while block := f.read(chunk):
            h.update(block)
    return h.hexdigest()


def generated(tree):
    out = subprocess.run(['git', 'ls-files', '--others', '--ignored', '--exclude-standard', '-z',
                          'games/fft'], cwd=tree, check=True, capture_output=True).stdout
    names = [n for n in out.decode().split('\0') if n and not SKIP.search(n)]
    return sorted(n for n in names if (tree / n).is_file())


def disc_image(cue):
    """The .bin a cue sheet names: the bytes the extractor reads."""
    name = re.search(r'FILE "([^"]+)"', cue.read_text())[1]
    return cue.parent / name


def toolchain(tree):
    import numpy
    import PIL
    tools = {t: sha(tree / t) for t in TOOLS if (tree / t).exists()}
    return {'python': platform.python_version(), 'numpy': numpy.__version__,
            'pillow': PIL.__version__, 'tools': tools}


def write(args):
    tree = Path(args.tree).resolve()
    files = {n: {'sha256': sha(tree / n), 'bytes': (tree / n).stat().st_size} for n in generated(tree)}
    image = disc_image(Path(args.disc))
    record = {'schema': SCHEMA, 'disc': {'name': image.name, 'sha256': sha(image)},
              'toolchain': toolchain(tree), 'files': files}
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(record, indent=1, sort_keys=True) + '\n')
    print(f'golden: {len(files)} files, {sum(f["bytes"] for f in files.values()):,} bytes -> {out}')


def check(args):
    tree = Path(args.tree).resolve()
    record = json.loads(Path(args.out).read_text())
    if record['schema'] != SCHEMA:
        sys.exit(f'golden: unknown schema {record["schema"]}')
    want = record['files']
    have = set(generated(tree))
    missing = sorted(set(want) - have)
    extra = sorted(have - set(want))
    differ = sorted(n for n in set(want) & have if sha(tree / n) != want[n]['sha256'])
    for label, names in (('missing', missing), ('extra', extra), ('differs', differ)):
        for n in names:
            print(f'{label:8} {n}')
    tc = toolchain(tree)
    if tc != record['toolchain']:
        print('toolchain differs:', json.dumps({k: (record['toolchain'].get(k), v)
                                                for k, v in tc.items() if record['toolchain'].get(k) != v}))
    ok = not (missing or extra or differ)
    print(f'golden: {len(want) - len(missing) - len(differ)}/{len(want)} identical, '
          f'{len(missing)} missing, {len(differ)} different, {len(extra)} extra')
    sys.exit(0 if ok else 1)


def main():
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('action', choices=('write', 'check'))
    p.add_argument('--tree', default=REPO)
    p.add_argument('--disc', default=DISC)
    p.add_argument('--out', default=GOLDEN)
    args = p.parse_args()
    (write if args.action == 'write' else check)(args)


if __name__ == '__main__':
    main()
