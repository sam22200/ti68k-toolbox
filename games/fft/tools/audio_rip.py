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
OUT/music_100.ffa the title's tune, from its movie's CD audio (ffmpeg)
OUT/sfx.ffb       "FFB2", count, count x { offset, samples, loop start }, then the blocks: SYSTEM.SED by
                  id, then ENV.SED's ambiences
OUT/spell_NNN.ffb "FFS1", 0, 3 x { offset, samples }, then the blocks: effect file NNN's sounds for its
                  start, its strike, its next target (a file each: the console takes 16 MB at a time)
OUT/tables.bin    "FAT2", 128 maps x { opening tune, battle tune, victory tune, 0 }, 256 item types,
                  32 swing, 32 hit, 32 guard sounds by weapon type, 512 abilities' effect files, then the
                  events' messages (hashed) and the cues that follow them (script_cues)
Everything here is Square's: OUT stays out of git and is never uploaded. manifest/audio.json holds
only hashes of what the core rendered."""
import argparse
import ctypes as C
import hashlib
import json
import os
import re
import struct
import subprocess
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path[:0] = [str(HERE), str(ROOT / '.claude/skills/ti-port-ps1/scripts')]
import management_research as mtext                                              # noqa: E402
import psxrun                                                                    # noqa: E402

CUE = ROOT / 'roms/ps1/Final Fantasy Tactics (USA)/Final Fantasy Tactics (USA).cue'
MANIFEST = HERE.parent / 'manifest/audio.json'
RATE, SPB, BLOCK, NO_LOOP = 32728, 2041, 2048, 0xFFFFFFFF
# the driver in SCUS_942.21 (decompilation: main.yaml, the Suzuki* and main_sound_* functions)
VSYNC, PUT, START, SFX, OFF = 0x8001DBA8, 0x800120F4, 0x800121DC, 0x80012518, 0x80012860
SFX_FREE, APPEND = 0x800125A8, 0x80017E7C                    # on a free pair of voices; an effect file's bank
STUB, BOX, SMD = 0x801C0000, 0x801C0100, 0x80100000
# the driver's structures: a tune's channels, their tick and pass counters
CHANNELS, ACTIVE, CHANNEL, CHANNEL_SIZE, PASSES = 0x16, 0x58, 0xB8, 0x160, 0x28
NMUSIC, NSYSTEM, NENV = 100, 168, 27           # SYSTEM.SED, then ENV.SED: one bank of ids
NSFX = NSYSTEM + NENV
# the screens with a tune of their own (world map, shops, save, results, the short tunes...)
FIXED = (4, 5, 14, 15, 20, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 41, 42, 43, 45, 46, 47, 49, 50)
TITLE = 100                                                  # the title's: CD audio, OPEN/FFTST.STR's end
TITLE_FROM = 44.8                                            # seconds: its last part, up to the menu and under it
SWITCH_TRACK, CONDITIONS, CHAPTER_1_END = 0x22, 0x78, 0x5A
ABILITY_EFFECTS, NABILITIES = 0x801B63F0, 492                # BATTLE.BIN, s16: ability to effect file (effect_names.py)
MUSIC, FADE, SFX_, ENV, OFF_ = 1, 2, 3, 6, 5                 # audio.h's AU_*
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
    x, loop = resample(j.pcm), NO_LOOP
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


def listen(j, starts, most):
    """The sounds asked at their VBlanks, until silence: samples, hash, whether they were cut at `most` seconds."""
    j.rec, quiet, at = True, 0, 0
    while at < 60 * most and (quiet <= 45 or at <= max(starts)):
        for i in starts.get(at, ()):
            j.write(BOX + 4, i, 4)
            j.write(BOX, SFX_FREE, 4)
            j.run()
            at += 1
        n = len(j.pcm)
        j.run()
        at += 1
        a = np.frombuffer(bytes(j.pcm[n:]), '<i2')
        quiet = quiet + 1 if not len(a) or abs(a.astype(int)).max() < 20 else 0
    j.rec = False
    a = abs(np.frombuffer(bytes(j.pcm), '<i2').reshape(-1, 2).astype(int)).max(1)
    on = np.nonzero(a > 20)[0]
    if not len(on):
        return None, '', False
    return resample(j.pcm[:(on[-1] + 441) * 4]), hashlib.sha256(bytes(j.pcm)).hexdigest(), quiet <= 45


def effect(i):
    """One sound; one that never ends loops over its last 5 seconds of 8, 0.1 s cross-faded."""
    x, h, sustained = listen(juke(), {0: [i if i < NSYSTEM else 1 << 16 | i - NSYSTEM]}, 8)
    if x is None:
        return i, '', 0, NO_LOOP, b''
    loop = NO_LOOP
    if sustained:
        loop, f = 3 * RATE, RATE // 10
        k, x = np.linspace(0, 1, f)[:, None], x.copy()
        x[-f:] = (x[-f:] * (1 - k) + x[loop - f:loop] * k).astype('<i2')
    return i, h, len(x), loop, adpcm(x)


def spell(job):
    """An effect file's sounds as one target hears them, on its own timeline (30 frames a second):
    the cast's clip, the first target's, the next targets' when they differ."""
    n, f = job
    base = next((o for o in ([0] if struct.unpack_from('<I', f)[0] == 0x28 else []) + list(range(0, len(f) - 40, 4))
                 if struct.unpack_from('<I', f, o)[0] == 0x28 and 0 < struct.unpack_from('<I', f, o + 0x20)[0] < len(f) - o
                 and f[o + struct.unpack_from('<I', f, o + 0x20)[0]:][:4] == b'feds'), None)
    if base is None:
        return n, [('', 0, b'')] * 3
    flags, timeline, feds = struct.unpack_from('<3I', f, base + 0x18)
    size, _, rid = struct.unpack_from('<IHH', f, base + feds + 4)
    channel = [f[base + flags + 8 + 4 * c:][:4] for c in range(4)]
    calls = [0] * 4

    def track(at, delays, tracks):
        """{ VBlank: [sound ids] }: entry k fires at the sum of the delays before it."""
        out = {}
        for t in range(tracks):
            o, now = at + t * (3 * delays + 3), 0
            for k in range(min(struct.unpack_from('<h', f, o + 3 * delays + 1)[0], delays)):
                c = f[o + 2 * delays + k] - 2
                if 0 <= c < 4 and channel[c][0] <= 4:         # E509 and E510 have no real mode
                    mode, ids = channel[c][0], channel[c][1:]
                    i = ids[(0, calls[c] & 1, min(calls[c], 1), 1 + (calls[c] & 1) if calls[c] else 0, calls[c] % 3)[mode]]
                    calls[c] += 1
                    if i:
                        out.setdefault(2 * now, []).append(rid << 16 | i)
                now += struct.unpack_from('<H', f, o + 2 * k)[0]
        return out
    timeline += base
    clips, last = [], None
    for starts in (track(timeline + 0xD2A, 9, 3), track(timeline + 8 + 0x284, 17, 3), track(timeline + 8 + 0x284, 17, 3)):
        if not starts or starts == last:
            clips.append(('', 0, b''))
            continue
        last = starts
        j = juke()
        j.poke(SMD, f[base + feds:base + feds + size + 16])
        j.call(APPEND, SMD)
        x, h, _ = listen(j, starts, 12)
        clips.append((h, len(x), adpcm(x)) if x is not None else ('', 0, b''))
    return n, clips


def title(c):
    """The title screen's music is the end of its movie's CD audio: XA sectors, decoded by ffmpeg."""
    lba, size = c.files['OPEN/FFTST.STR']
    raw = os.pread(c.disc.f.fileno(), size // 2048 * 2352, lba * 2352)
    b = subprocess.run(['ffmpeg', '-v', 'quiet', '-f', 'psxstr', '-i', '-', '-vn', '-ar', str(RATE), '-f', 's16le', '-'],
                       input=raw, capture_output=True).stdout
    x = np.frombuffer(b, '<i2').reshape(-1, 2)[int(TITLE_FROM * RATE):]
    return struct.pack('<4sIII', b'FFA1', len(x), NO_LOOP, 0) + adpcm(x)


def text_key(s):
    """A message by its first 24 letters: what audio_story.c computes from the dialogue it finds in RAM."""
    h = 0x811C9DC5
    for ch in re.sub('[^a-z]', '', s.lower())[:24]:
        h = (h ^ ord(ch)) * 0x01000193 & 0xFFFFFFFF
    return h


def script_cues(c):
    """The event scripts' own sounds, placed by the message they follow: says { key, event, order },
    cues { event, order of the message before, frames after it, kind, id, frames }. The kinds are audio.h's."""
    says, cues, seen = [], [], set()
    for g in c.groups():
        row = c.attack[c.rows[g['head']]['offset']:][:24]
        pair, slot = (row[5], row[6]), 0
        for k, e in enumerate(g['events'][1:] or g['events']):     # its first block is a stub
            if e in seen:
                continue
            seen.add(e)
            sc, n, wait = c.scripts[e], 0, 0
            if not k:
                cues.append((e, 0, 0, MUSIC, pair[0], 0) if pair[0] else (e, 0, 0, FADE, 30, 0))
            for op, a in sc['ops']:
                text = struct.unpack_from('<H', a, 2 if op == 0x10 else 1)[0] if op in (0x10, 0x51) else 0xFFFF
                cue = None
                if text != 0xFFFF:
                    n, wait = n + 1, 0
                    if 0 < text <= len(sc['entries'] or ()):
                        t = mtext.expanded(sc['block'], sc['entries'][text - 1][0])
                        lines = mtext.decode(t)[0]
                        says.append((text_key(' '.join(lines[t[:2] == [227, 8]:])), e, n))   # without its speaker
                elif op == 0xF1:
                    wait += struct.unpack_from('<H', a)[0]
                elif op == 0x21:
                    cue = SFX_, struct.unpack_from('<H', a)[0], 0
                elif op == SWITCH_TRACK:
                    slot ^= 1
                    cue = (MUSIC, pair[slot], 0) if pair[slot] else (FADE, 1, 0)
                elif op == 0x60:
                    cue = FADE, a[1] << a[0], 0
                elif op in (0x6A, 0x6B):
                    cue = ENV, a[0] | a[2] << 8, a[4]
                elif op == 0x3C and a[1]:
                    cue = ENV, 2 | (96 if a[0] >= 3 else 0) << 8, 0
                elif op == 0x7C:
                    cue = OFF_, 0xFFFF, 0
                if cue:
                    cues.append((e, n, min(wait, 600)) + cue)
    says = [s for s in says if s[0] != text_key('')]
    return (struct.pack('<2I', len(says), len(cues)) + b''.join(struct.pack('<I2H', *s) for s in says)
            + b''.join(struct.pack('<6H', *q) for q in cues))


def tables():
    """What the game plays where: the scenarios' rows and event scripts, the items' types."""
    import chapter_census
    c = chapter_census.Census(str(CUE))
    maps, chapter = bytearray(128 * 4), set()
    for g in sorted(c.groups(), key=lambda g: not g['battle']):    # a map's battle before the scenes played on it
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
    casts = c.bat[ABILITY_EFFECTS - chapter_census.BATTLE_BASE:][:2 * NABILITIES] + b'\xff' * 2 * (512 - NABILITIES)
    return b'FAT2' + bytes(maps) + types + sounds + casts + script_cues(c), sorted(chapter | set(FIXED)), c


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
            (out / ('music_%d.ffa' % TITLE)).write_bytes(title(c))
            casts = {n & 0x1FF for n in struct.unpack('<512h', tab[4 + 512 + 256 + 96:][:1024]) if n >= 0}
            files = [(n, c.disc.read(*c.files['EFFECT/E%03d.BIN' % n])) for n in sorted(casts)]
            jobs = [(n, c.disc.read(*c.files['SOUND/MUSIC_%02d.SMD' % n]), str(out))
                    for n in (range(NMUSIC) if a.all else songs)]
            size = 0
            with ProcessPoolExecutor(a.jobs) as ex:
                bank = ex.map(effect, range(NSFX), chunksize=6)
                spells = ex.map(spell, [f for f in files if len(f[1]) > 40], chunksize=4)
                for name, h, s, n in ex.map(tune, sorted(jobs, key=lambda k: -len(k[1]))):
                    seen[name] = h
                    size += n
                at, head, body = 8 + 12 * NSFX, struct.pack('<4sI', b'FFB2', NSFX), []
                digest = hashlib.sha256()
                for i, h, n, loop, d in bank:
                    head += struct.pack('<3I', at, n, loop)
                    at += len(d)
                    body.append(d)
                    digest.update(h.encode())
                heard, clips, total = hashlib.sha256(), 0, 0
                for e, three in spells:
                    where, index = 8 + 24, b''
                    for h, n, d in three:
                        heard.update(h.encode())
                        index += struct.pack('<2I', where, n)
                        where += len(d)
                        clips += n > 0
                    if where > 32:
                        (out / ('spell_%03d.ffb' % e)).write_bytes(b'FFS1' + bytes(4) + index + b''.join(d for _, _, d in three))
                        total += where
            (out / 'sfx.ffb').write_bytes(head + b''.join(body))
            seen['sfx'], seen['spells'] = digest.hexdigest(), heard.hexdigest()
            print('%d tunes, %.1f MB; %d effects, %.1f MB' % (len(jobs), size / 1e6, NSFX, at / 1e6))
            print('%d spell sounds, %.1f MB' % (clips, total / 1e6))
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
