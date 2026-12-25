#!/usr/bin/env python3
"""FFT's music and sound effects from the local disc, for the 3DS emulator only (tools/ti3ds,
src/audio_3ds.c): the calculator stays silent. The original driver plays them: the disc boots in
the pinned PS1 core (tools/build-pcsx.sh), VSync is replaced by a small stub that calls the
driver's own functions, and the SPU's output is recorded.

    audio_rip.py OUT            Chapter I's tunes, every sound effect, the tables (about 2 min)
    audio_rip.py OUT --all      the 100 tunes
    audio_rip.py OUT --tables   the tables alone
    audio_rip.py OUT --check    what is in OUT against manifest/audio.json

OUT/music_NN.ffa  "FFA1", samples, loop start (0xFFFFFFFF: none), 0, then stereo IMA ADPCM blocks of
                  2048 bytes (2041 samples) at 32728 Hz, the 3DS DSP's own rate; one pass and its loop
OUT/sfx.ffb       "FFB1", count, count x { offset, samples }, then the blocks: SYSTEM.SED by id
OUT/tables.bin    "FAT1", 128 maps x { opening tune, battle tune, victory tune, 0 }, 256 item types,
                  32 swing, 32 hit, 32 guard sounds by weapon type
Everything here is Square's: OUT stays out of git and is never uploaded. manifest/audio.json holds
only hashes of what the core rendered."""
import argparse
import ctypes as C
import hashlib
import json
import os
import struct
import subprocess
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path[:0] = [str(HERE), str(ROOT / '.claude/skills/ti-port-ps1/scripts')]
import psxrun                                                                    # noqa: E402

CUE = ROOT / 'roms/ps1/Final Fantasy Tactics (USA)/Final Fantasy Tactics (USA).cue'
MANIFEST = HERE.parent / 'manifest/audio.json'
RATE, SPB, BLOCK = 32728, 2041, 2048
# the driver in SCUS_942.21 (decompilation: main.yaml, the Suzuki* and main_sound_* functions)
VSYNC, PUT, START, SFX, OFF = 0x8001DBA8, 0x800120F4, 0x800121DC, 0x80012518, 0x80012860
STUB, BOX, SMD = 0x801C0000, 0x801C0100, 0x80100000
# the driver's structures: a tune's channels, their tick and pass counters
CHANNELS, ACTIVE, CHANNEL, CHANNEL_SIZE, PASSES = 0x16, 0x58, 0xB8, 0x160, 0x28
NMUSIC, NSFX = 100, 168
# the screens with a tune of their own (world map, shops, save, results, the short tunes...)
FIXED = (4, 5, 14, 15, 20, 26, 27, 28, 29, 31, 32, 33, 34, 35, 41, 42, 43, 45, 46, 47, 49, 50)
SWITCH_TRACK, CONDITIONS, CHAPTER_1_END = 0x22, 0x78, 0x5A
SWING, HIT, GUARD = 0x80093D40, 0x80093D60, 0x80093D80      # BATTLE.BIN, by weapon type


class Juke(psxrun.PSX):
    """The PS1 stopped in its own frame loop, its sound driver ready to be called."""
    def __init__(self):
        out = os.dup(1)
        null = os.open(os.devnull, os.O_WRONLY)
        os.dup2(null, 1)
        self.pcm, self.rec = bytearray(), False
        super().__init__(str(CUE))

        def batch(data, n):
            if self.rec:
                self.pcm += C.string_at(data, n * 4)
            return n
        cb = psxrun.AUDIOB_CB(batch)
        self._cbs.append(cb)
        self.lib.retro_set_audio_sample_batch(cb)
        for _ in range(700):                                  # past the driver's own start
            self.run()
        os.dup2(out, 1)
        os.close(out)
        os.close(null)
        # s0 = BOX { function, a0..a3, result }: call it when set, clear it when it returned
        code = [0x3C08801C, 0x35080100, 0x01008021, 0x8E020000, 0, 0x1040FFFD, 0, 0x8E040004, 0x8E050008,
                0x8E06000C, 0x8E070010, 0x0040F809, 0, 0xAE020014, 0xAE000000,
                0x08000000 | ((STUB + 12) >> 2 & 0x3FFFFFF), 0]
        self.poke(STUB, struct.pack('<%dI' % len(code), *code))
        self.poke(BOX, bytes(64))
        self.poke(VSYNC, struct.pack('<2I', 0x08000000 | (STUB >> 2 & 0x3FFFFFF), 0))
        self.restore(self.state())                            # the recompiler drops its old blocks
        for _ in range(3):
            self.run()
        self.call(OFF)
        self.base = self.state()

    def state(self):
        n = self.lib.retro_serialize_size()
        b = C.create_string_buffer(n)
        assert self.lib.retro_serialize(b, n)
        return b.raw

    def restore(self, b):
        assert self.lib.retro_unserialize(C.create_string_buffer(b, len(b)), len(b))

    def poke(self, a, b):
        C.memmove(C.addressof(self.ram) + (a & 0x1FFFFF), bytes(b), len(b))

    def call(self, fn, *args):
        self.poke(BOX + 4, struct.pack('<4I', *(tuple(args) + (0,) * 4)[:4]))
        self.write(BOX, fn, 4)
        for _ in range(120):
            self.run()
            if not self.read(BOX, 4):
                return self.read(BOX + 20, 4)
        raise RuntimeError('the driver function %x did not return' % fn)

    def seconds(self):
        return len(self.pcm) / 4 / 44100


def adpcm(pcm):
    """44100 Hz stereo to blocks at the DSP's rate; the last block is padded with silence."""
    pad = -len(pcm) % SPB
    b = subprocess.run(['ffmpeg', '-v', 'error', '-f', 's16le', '-ar', str(RATE), '-ac', '2', '-i', '-', '-c:a',
                        'adpcm_ima_wav', '-block_size', str(BLOCK), '-f', 'wav', '-'], capture_output=True, check=True,
                       input=np.vstack([pcm, np.zeros((pad, 2), '<i2')]).astype('<i2').tobytes()).stdout
    at = b.index(b'data') + 8
    return b[at:at + (len(pcm) + pad) // SPB * BLOCK]


def resample(raw):
    b = subprocess.run(['ffmpeg', '-v', 'error', '-f', 's16le', '-ar', '44100', '-ac', '2', '-i', '-', '-ar', str(RATE),
                        '-f', 's16le', '-'], input=bytes(raw), capture_output=True, check=True).stdout
    return np.frombuffer(b, '<i2').reshape(-1, 2)


J = None


def juke():
    global J
    if J is None:
        J = Juke()
    J.restore(J.base)
    J.pcm = bytearray()
    return J


def period(raw, first, guess):
    """The loop's exact length in samples: two seconds of the first pass found again one pass later."""
    x = np.frombuffer(bytes(raw), '<i2').reshape(-1, 2).mean(1)
    w, g, at = 88200, 2205, int((first + 3) * 44100)
    a, c0 = x[at:at + w], at + int(guess * 44100) - g
    b = x[c0:c0 + w + 2 * g]
    if len(b) < w + 2 * g or not a.any():
        return int(guess * 44100)
    n = 1 << 18
    cc = np.fft.irfft(np.fft.rfft(b, n) * np.conj(np.fft.rfft(a, n)), n)[:2 * g + 1]
    return int(guess * 44100) - g + int(cc.argmax())


def tune(job):
    n, smd, out = job
    j = juke()
    j.poke(SMD, smd)
    h = j.call(PUT, SMD)
    j.rec = True
    j.call(START, h, 0x7F, 0)
    passes, last, end = [], 0, None                      # when every channel began its nth pass
    while j.seconds() < 900:
        j.run()
        live = [j.read(c + PASSES, 2) for c in (h + CHANNEL + k * CHANNEL_SIZE for k in range(j.read(h + CHANNELS, 1)))
                if j.read(c, 2)]
        if not live or not j.read(h + ACTIVE, 4):
            end = end or j.seconds()
            if j.seconds() > end + 4:
                break
            continue
        if min(live) > last:
            last = min(live)
            passes.append(j.seconds())
        if last >= 2 and j.seconds() > passes[1] + 6:
            break
    j.rec = False
    x, loop = resample(j.pcm), 0xFFFFFFFF
    if len(passes) >= 2:
        p = round(period(j.pcm, passes[0], passes[1] - passes[0]) * RATE / 44100)
        stop = max(round((passes[0] + 2.5) * RATE), p)
        loop, f = stop - p, min(1300, stop - p)          # 40 ms cross-faded into the loop's start
        x = x[:stop].copy()
        if f:
            k = np.linspace(0, 1, f)[:, None]
            x[stop - f:] = (x[stop - f:] * (1 - k) + x[loop - f:loop] * k).astype('<i2')
    else:
        x = x[:round(((end or j.seconds()) + 3) * RATE)]
        x = x[:np.nonzero(abs(x.astype(int)).max(1) > 32)[0][-1] + 1]      # its echo, not the silence after it
    data = struct.pack('<4sIII', b'FFA1', len(x), loop, 0) + adpcm(x)
    (Path(out) / ('music_%02d.ffa' % n)).write_bytes(data)
    return 'music_%02d' % n, hashlib.sha256(bytes(j.pcm)).hexdigest(), len(x) / RATE, len(data)


def effect(i):
    j = juke()
    j.rec, quiet = True, 0
    j.call(SFX, i)
    for _ in range(60 * 8):                               # a sustained sound is cut at 8 s
        n = len(j.pcm)
        j.run()
        a = np.frombuffer(bytes(j.pcm[n:]), '<i2')
        quiet = quiet + 1 if not len(a) or abs(a.astype(int)).max() < 20 else 0
        if quiet > 45:
            break
    j.rec = False
    a = abs(np.frombuffer(bytes(j.pcm), '<i2').reshape(-1, 2).astype(int)).max(1)
    on = np.nonzero(a > 20)[0]
    if not len(on):
        return i, '', 0, b''
    x = resample(j.pcm[:(on[-1] + 441) * 4])
    return i, hashlib.sha256(bytes(j.pcm)).hexdigest(), len(x), adpcm(x)


def tables():
    """What the game plays where: the scenarios' rows and event scripts, the items' types."""
    import chapter_census
    c = chapter_census.Census(str(CUE))
    maps, chapter = bytearray(128 * 4), set()
    for g in c.groups():
        row = c.attack[c.rows[g['head']]['offset']:][:24]
        m1, m2 = row[5], row[6]
        ops = [(e, op, a) for e in g['events'] for op, a in c.scripts[e]['ops']]
        switched = any(op == SWITCH_TRACK for e, op, a in ops if e in g['events'][:2])   # the opening's
        if g['head'] <= CHAPTER_1_END:
            chapter |= {m for m in (m1, m2) if m}
        if not g['conditions'] or g['map'] >= 128 or any(maps[4 * g['map']:4 * g['map'] + 4]):
            continue                                       # not a battle, or a later one on that map
        won = any(op == CONDITIONS and a[0] == 2 for _, op, a in ops)
        maps[4 * g['map']:4 * g['map'] + 4] = bytes((m1, m2 if switched or not m1 else m1, 43 if won else 0, 0))
    types = bytes(c.d.item(i)['type'] for i in range(256))
    sounds = b''.join(c.bat[a - chapter_census.BATTLE_BASE:][:32] for a in (SWING, HIT, GUARD))
    return b'FAT1' + bytes(maps) + types + sounds, sorted(chapter | set(FIXED)), c


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('out')
    ap.add_argument('--all', action='store_true')
    ap.add_argument('--tables', action='store_true')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--write', action='store_true', help='re-record manifest/audio.json')
    ap.add_argument('--jobs', type=int, default=min(8, os.cpu_count() or 1))
    a = ap.parse_args()
    out = Path(a.out)
    seen = json.loads((out / 'render.json').read_text()) if (out / 'render.json').exists() else {}
    if not a.check:
        out.mkdir(parents=True, exist_ok=True)
        tab, songs, c = tables()
        (out / 'tables.bin').write_bytes(tab)
        seen['tables'] = hashlib.sha256(tab).hexdigest()
        if not a.tables:
            jobs = [(n, c.disc.read(*c.files['SOUND/MUSIC_%02d.SMD' % n]), str(out))
                    for n in (range(NMUSIC) if a.all else songs)]
            size = 0
            with ProcessPoolExecutor(a.jobs) as ex:
                bank = ex.map(effect, range(NSFX), chunksize=6)
                for name, h, s, n in ex.map(tune, sorted(jobs, key=lambda k: -len(k[1]))):
                    seen[name] = h
                    size += n
                at, head, body = 8 + 8 * NSFX, struct.pack('<4sI', b'FFB1', NSFX), []
                digest = hashlib.sha256()
                for i, h, n, d in bank:
                    head += struct.pack('<2I', at, n)
                    at += len(d)
                    body.append(d)
                    digest.update(h.encode())
            (out / 'sfx.ffb').write_bytes(head + b''.join(body))
            seen['sfx'] = digest.hexdigest()
            print('%d tunes, %.1f MB; %d effects, %.1f MB' % (len(jobs), size / 1e6, NSFX, at / 1e6))
        (out / 'render.json').write_text(json.dumps(seen, indent=0, sort_keys=True) + '\n')
    want = json.loads(MANIFEST.read_text()) if MANIFEST.exists() else {}
    if a.write:
        MANIFEST.write_text(json.dumps({**want, **seen}, indent=0, sort_keys=True) + '\n')
        print('recorded', len(seen), 'hashes in', MANIFEST.name)
        return
    bad = [k for k in seen if seen[k] != want.get(k)]
    print('audio: %d of %d as in the manifest%s' % (len(seen) - len(bad), len(seen), ', differ: ' + ' '.join(bad) if bad else ''))
    sys.exit(bool(bad) or not seen)


if __name__ == '__main__':
    main()
