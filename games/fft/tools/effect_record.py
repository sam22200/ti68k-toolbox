#!/usr/bin/env python3
"""Record one native effect as a PROGRAM OF SHAPES (tools/effect_program.py).

The recipe `fx_play.inc` names -- "change the look of an effect, build with
`-DFFT_FX_PRIMITIVES -DFFT_FX_RECORD`, re-record, repack" -- had no script. It
does now, because nine abilities go through it at once.

What it does, per effect:

  1. builds the `battle-fx` carrier with the primitives AND the recorder in,
     which is the one build where `fx_native` draws (everywhere else the entry
     is already a program and the image replays it);
  2. stages an `ffex` holding that ability alone, as a NATIVE entry with its
     shape table, and plays the action;
  3. `effect_program.py` turns the log into a program, and ZX0 packs it.

The log is the primitive's own calls, so the program replays bit for bit by
construction -- that is the whole point of recording rather than re-writing.

    effect_record.py 0x09b --prim 4 --table swordstasis --ticks 48 --head 82 \
        --out campaign/data/ffpz_swordstasis.bin
"""
import argparse, os, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
CAMPAIGN = HERE.parent / 'campaign'
sys.path.insert(0, str(HERE))


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('abil')
    ap.add_argument('--prim', type=int, required=True)
    ap.add_argument('--table', required=True, help='campaign/data/ffsh_<NOM>.bin')
    ap.add_argument('--ticks', type=int, required=True)
    ap.add_argument('--head', type=int, default=82)
    ap.add_argument('--global', dest='global_', action='store_true')
    ap.add_argument('--frames', type=int, default=300)
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--work', type=Path, default=CAMPAIGN / 'x/fx-record')
    a = ap.parse_args()
    abil = int(a.abil, 0)
    a.work.mkdir(parents=True, exist_ok=True)

    import effect_review as R
    binary = R.build_carrier(abil, a.work,
                             ['-DFFT_FX_PRIMITIVES', '-DFFT_FX_RECORD'],
                             'record-%s' % a.table)
    log = a.work / ('%s.txt' % a.table)
    if log.exists():
        log.unlink()
    env = dict(os.environ, FFT_FX_RECORD=str(log))
    old = subprocess.run
    # `R.film` shells out through `R.sh`, which does not take an environment:
    # the recorder reads its destination from one, so it is set here for the
    # whole process and inherited by the carrier.
    os.environ['FFT_FX_RECORD'] = str(log)
    R.film(binary, a.work, 'rec-' + a.table, 0, abil, a.head, None,
           a.global_, a.frames, prim=a.prim, ticks=a.ticks, shape_table=a.table)
    if not log.exists() or not log.stat().st_size:
        sys.exit('rien enregistre pour %#05x : la primitive n a pas dessine' % abil)
    raw = a.work / ('%s.prog' % a.table)
    subprocess.run([sys.executable, str(HERE / 'effect_program.py'),
                    str(log), str(raw)], check=True)
    packed = raw.with_suffix('.z')
    subprocess.run([str(ROOT / 'tools/bin/zx0'), '-f', str(raw), str(packed)],
                   check=True, stdout=subprocess.DEVNULL)
    import struct
    a.out.write_bytes(struct.pack('>H', raw.stat().st_size) + packed.read_bytes())
    print('%s : %d lignes -> %d o -> %d o (%s)'
          % (a.table, sum(1 for _ in log.open()), raw.stat().st_size,
             a.out.stat().st_size, a.out))
    # AND THE INDEX THAT CARRIES IT, or the next measurement compares two
    # different games. `ffex.bin` is what the PC build reads and `ffex.89y` is
    # what `ti-cycles` is handed, and writing the program alone leaves both
    # stale -- by different amounts. That looked exactly like a renderer that
    # diverges between the two: 5,463 pixels apart across the WHOLE board,
    # which is the tell, since a wrong cone cannot reach the scenery.
    # Skipped under make, which owns the dependency itself.
    if not os.environ.get('MAKELEVEL'):
        subprocess.run(['make', '-C', str(CAMPAIGN), 'data/ffex.89y'],
                       check=True, stdout=subprocess.DEVNULL)


if __name__ == '__main__':
    main()
