#!/usr/bin/env python3
"""A story scene packed for the scene player (campaign/scene.c, STEP_PLAY): its picture, its
script (beats and pose table) and the chapter's pose bank. Nothing is lost: the player rebuilds
in RAM the bytes the other steps read from the archive. Measured on chapter I's 19 films
(2026-12-23): SCENE_STUDIO.md, "Storage". Big-endian, every blob on an even offset.

Picture: the six planes column by column (a scenery byte looks like the one under it, not like
  its neighbour), one ZX0 stream. The player turns each plane back.

Script: u16 raw    bytes of the block rebuilt in RAM (scenes.beat_block's, then the pose table)
        u16 cols   bytes of the ZX0 stream once unpacked (into the picture's buffer)
        u16 table  the pose table's offset in the block
        u16 beats, u16 actors (all beats' together)
        8 bytes    the pose bank's variable name, NUL padded (zeros: no pose of its own)
        u16 poses, u16 chunks, then per chunk: u16 its number, 6 bytes: which of its 48 poses
        the ZX0 stream: the beats' 4 header bytes, a column each; the actors' 8 bytes, a column
        each, against the same slot's last actor (x and y bytes subtracted, the others xor'ed;
        byte 0, the slot itself, against the actor before it in the list); the pose table's
        high bytes, its low bytes; the texts.
  A pose table's key: a frame of the common banks (actors.h), or 0x4000 | the scene's own pose,
  in the order of its chunks; bit 15 mirrored. No table: the set's own is read.

Pose bank: "FPP1", u16 chunks, u16 offset per chunk; a chunk: up to 48 poses of 208 bytes in one
  ZX0 stream, each pose by byte column, then row, then plane."""
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / 'lib'))
import zx0pack  # noqa: E402

CHUNK, POSE = 48, 208                    # a chunk unpacks into the picture's buffer: 12,000 bytes at least
OWN = 0x4000


def picture(planes, stride, rows):
    p = np.frombuffer(planes, np.uint8).reshape(6, rows, stride)
    return zx0pack.pack(p.transpose(0, 2, 1).tobytes())


def unpack(stream):
    with tempfile.TemporaryDirectory() as t:
        Path(t, 'in').write_bytes(stream)
        subprocess.run([str(Path(zx0pack.DZX0).resolve()), '-f', 'in', 'out'], check=True, capture_output=True, cwd=t)
        return Path(t, 'out').read_bytes()


def split(block):
    """A beat block's beats: (4 header bytes, [8-byte actors], texts)."""
    n = struct.unpack_from('>H', block)[0]
    out = []
    for at in struct.unpack_from('>%dH' % n, block, 2):
        k = block[at + 1] & 15
        end = block.index(b'\0', block.index(b'\0', at + 4 + 8 * k) + 1) + 1
        out.append((block[at:at + 4], [block[at + 4 + 8 * i:at + 12 + 8 * i] for i in range(k)], block[at + 4 + 8 * k:end]))
    return out


def columns(block, table):
    beats = split(block)
    last, before, acts = {}, 0, []
    for _, actors, _ in beats:
        for a in actors:
            p = last.get(a[0] >> 4, bytes(8))
            acts.append(bytes([a[0] ^ before, a[1] ^ p[1]] + [(a[i] - p[i]) & 255 for i in range(2, 6)]
                              + [a[6] ^ p[6], a[7] ^ p[7]]))
            last[a[0] >> 4] = a
            before = a[0]
    cols = b''.join(bytes(h[i] for h, _, _ in beats) for i in range(4))
    cols += b''.join(bytes(a[i] for a in acts) for i in range(8))
    cols += bytes(k >> 8 for k in table) + bytes(k & 255 for k in table)
    return cols + b''.join(t for _, _, t in beats), len(beats), len(acts)


def script(block, table, bank='', chunks=(), room=0xFFFF):
    """chunks: PoseBank.pick's; room: the picture's bytes once unpacked."""
    even = block + b'\0' * (len(block) & 1)
    cols, beats, actors = columns(block, table)
    poses = sum(bin(m).count('1') for _, m in chunks)
    if len(cols) > room or (chunks and CHUNK * POSE > room):
        raise ValueError('a script of %d bytes unpacks in a picture of %d' % (len(cols), room))
    out = struct.pack('>5H8s2H', len(even) + 2 * len(table), len(cols), len(even), beats, actors,
                      bank.encode('ascii') if chunks else b'', poses, len(chunks))
    for k, mask in chunks:
        out += struct.pack('>H', k) + mask.to_bytes(6, 'big')
    return out + zx0pack.pack(cols)


def shuffled(pose):
    return np.frombuffer(pose, np.uint8).reshape(4, 26, 2).transpose(2, 1, 0).tobytes()


class PoseBank:
    """The poses of several scenes, each once. scenes: {name: [208-byte poses]}."""
    def __init__(self, scenes):
        used = {}
        for name, poses in scenes.items():
            for r in dict.fromkeys(poses):
                used.setdefault(r, []).append(name)
        groups = {}
        for r, names in used.items():
            groups.setdefault(tuple(names), []).append(r)
        # poses of the same scenes together (the shared ones first), each beside the one it
        # looks most like
        self.order = []
        for names in sorted(groups, key=lambda n: (len(n) == 1, n)):
            left = groups[names]
            bits = {r: np.unpackbits(np.frombuffer(r, np.uint8)) for r in left}
            r = left.pop(0)
            self.order.append(r)
            while left:
                r = min(left, key=lambda q: int((bits[q] != bits[r]).sum()))
                left.remove(r)
                self.order.append(r)
        self.at = {r: divmod(i, CHUNK) for i, r in enumerate(self.order)}

    def pick(self, poses):
        """A scene's chunks [(number, mask)] and its own number of each of its poses."""
        mine = sorted({self.at[r] for r in poses})
        number = {self.order[k * CHUNK + i]: n for n, (k, i) in enumerate(mine)}
        chunks = {}
        for k, i in mine:
            chunks[k] = chunks.get(k, 0) | 1 << (47 - i)
        return sorted(chunks.items()), number

    def pack(self):
        streams = [zx0pack.pack(b''.join(map(shuffled, self.order[i:i + CHUNK]))) for i in range(0, len(self.order), CHUNK)]
        at, offs, body = 6 + 2 * len(streams), [], b''
        for s in streams:
            offs.append(at + len(body))
            body += s + b'\0' * (len(s) & 1)
        if at + len(body) > 65512:
            raise ValueError("a pose bank over one variable: split the chapter's scenes")
        return b'FPP1' + struct.pack('>%dH' % (1 + len(offs)), len(offs), *offs) + body
