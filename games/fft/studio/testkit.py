"""Fixed records for the Studio tests: no test reads the live ones.

The Studio records (manifest/maps, scenes, sprites, effects, ledger.jsonl) change every
half hour: the records snapshots commit what the user and Claude decided in the Studios. A
test that copied them into its sandbox, or read them in place, went red on a snapshot that
broke nothing (2026-12-22: test_learn on 0630, test_batch on 0900). The tests now seed their
sandbox from the records of one pinned commit, the same on every run.

    import testkit
    testkit.seed(SB, 'maps', 'ledger')      # before the Studio modules are imported

PIN moves only on purpose: when a test needs a record the pinned commit does not have, or a
record format changes in a way the Studios' loaders no longer read.
"""
import io
import subprocess
import tarfile
from pathlib import Path

PIN = '36aaa1729fbdda6b50ef2f2328a09922f578f047'   # main, 2026-12-22: tests made independent of the live records
FFT = Path(__file__).resolve().parents[1]
ROOT = FFT.parents[1]
PARTS = dict(maps='games/fft/manifest/maps', scenes='games/fft/manifest/scenes',
             sprites='games/fft/manifest/sprites', effects='games/fft/manifest/effects',
             ledger='games/fft/manifest/ledger.jsonl')


def files(*parts):
    """{path under manifest/: bytes} of the pinned records (git archive: one call)."""
    tar = subprocess.run(['git', '-C', str(ROOT), 'archive', '--format=tar', PIN] + [PARTS[p] for p in parts],
                         capture_output=True, check=True).stdout
    out = {}
    with tarfile.open(fileobj=io.BytesIO(tar)) as t:
        for m in t.getmembers():
            if m.isfile():
                out[m.name[len('games/fft/manifest/'):]] = t.extractfile(m).read()
    return out


def seed(sb, *parts):
    """The sandbox sb filled with the pinned records of parts (maps, scenes, sprites, effects,
    ledger), laid out as the Studios' sandboxes read them: sb/maps, sb/scenes, sb/sprites,
    sb/records (effects), sb/ledger.jsonl. Call it before importing mapstudio: a sandbox whose
    maps/ exists is not filled again from the live records."""
    sb = Path(sb)
    for name, data in files(*parts).items():
        top, _, rest = name.partition('/')
        f = sb / ('records/' + rest if top == 'effects' else name)
        f.parent.mkdir(parents=True, exist_ok=True)
        f.write_bytes(data)
    for p in parts:                       # a part with no record at the pin is still the sandbox's
        if p != 'ledger':
            (sb / ('records' if p == 'effects' else p)).mkdir(parents=True, exist_ok=True)
    return sb
