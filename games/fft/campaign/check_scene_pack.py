#!/usr/bin/env python3
"""The packed scene step: a set of two is packed (tools/scene_pack.py) and the player's own code
(scene.c, with the address sanitizer) must rebuild the same bytes: test_scene_pack.c."""
import random
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path.insert(0, str(HERE.parent / 'tools'))
import scene_pack as sp  # noqa: E402
import scenes  # noqa: E402

R = random.Random(9)
noise = lambda n: bytes(R.choice((0, 0, 255, R.randrange(256))) for _ in range(n))          # noqa: E731
poses = [noise(sp.POSE) for _ in range(70)]              # two chunks, the second one short


def beat(k):
    actors = b''.join(struct.pack('>BBhhH', (3 * i + k // 9) % 13 << 4 | 12, R.randrange(256), R.randrange(-30, 340),
                                  R.randrange(-30, 260), R.randrange(4)) for i in range(k % 14))
    return bytes((14 | (k & 1) << 7, k % 14 | (k % 5) << 4, 9, k % 21 * 8)) + actors + b'Ramza\0' * (k % 3 == 0) \
        + b'\0' * (k % 3 != 0) + b'What is it?'[:k % 12] + b'\0'


bank = sp.PoseBank({'a': poses[:60], 'b': poses[40:]})
out = HERE / 'x/qa/scene-pack'
out.mkdir(parents=True, exist_ok=True)
steps, want = [], b''
for mine, cols, rows, n in ((poses[:60], 28, 148, 200), ([], 20, 100, 3)):
    chunks, number = bank.pick(mine) if mine else ([], {})
    table = [sp.OWN, 0x8000 | sp.OWN, 7, 0x8009] if mine else [5, 6]
    block, picture = scenes.beat_block([beat(k) for k in range(n)]), noise(6 * cols * rows)
    script = sp.script(block, table, 'ffsq', chunks, len(picture))
    steps.append((scenes.PLAY, 0, [sp.picture(picture, cols, rows), cols | (rows - 100) // 8 << 8, script]))
    block += b'\0' * (len(block) & 1) + struct.pack('>%dH' % len(table), *table)
    want += struct.pack('>3H', len(block), len(mine), n) + block + b''.join(sorted(mine, key=number.get)) + picture
good = scenes.scene_set('', steps)
script_at = struct.unpack_from('>H', good, 12 + 6)[0]
bad = bytearray(good)
struct.pack_into('>H', bad, script_at + 2, 65000)
lost = bytearray(good)
lost[script_at + 10:script_at + 14] = b'ffzz'
for name, raw in (('ffs3', good), ('ffs4', bad), ('ffs5', lost), ('ffsq', bank.pack())):
    (out / (name + '.bin')).write_bytes(raw)
(out / 'expect.raw').write_bytes(want)
for v in ('ffca', 'ffcb', 'ffcc', 'ffcd', 'ffcu', 'ffcp', 'ffflow', 'ffov0'):
    link = out / (v + '.bin')
    link.unlink(missing_ok=True)
    link.symlink_to(next(d / (v + '.bin') for d in (HERE / 'data', HERE.parent / 'opening/data') if (d / (v + '.bin')).exists()))
subprocess.run(['cc', '-std=gnu99', '-O1', '-g', '-w', '-fsanitize=address,undefined', '-fno-sanitize=shift,alignment', '-o', str(out / 'test'),
                'test_scene_pack.c', str(ROOT / 'runtime/core/rt_core.c'), str(ROOT / 'runtime/platform-sw/rt_sw.c')],
               cwd=HERE, check=True)
subprocess.run([str(out / 'test')], cwd=out, check=True)
