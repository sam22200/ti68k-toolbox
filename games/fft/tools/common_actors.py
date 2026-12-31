#!/usr/bin/env python3
"""Common 2D actor and blade banks of the chapter packages (run by both chapter generators).

ffca, ffcb, ffcc (CORE_BANKS, in the core group): the frames every chapter draws, the bodies of
the 20 generic jobs (units.JOBS) and the battle's objects. ffcd (then ffce, ffcf when needed,
actors.h ACTOR_BANKS), in the chapter's group: its own people's, numbered after the core's, so a
chapter's tables hold only for the core they were built with (chapter_packages.py reuse_core
compares the banks). Every distinct 208-byte actor frame is stored once as its own
LZSA1 stream (twice ZX0's decoding speed for 14 % more bytes; the banks before were ZX0,
told apart by LZSA1_MARK in opening/data/units.h); a frame that is another one mirrored is not stored (bit 15 of a mapping entry:
fft.c actor_frame() flips it after decoding). Frames are numbered across the two
variables (one variable holds at most 65,512 bytes). Layout of each: u16 count, u16
stream offsets (from the end of that table), the streams; in ffca the 256 mirrored bytes (REV)
sit between the two, for actors.inc actor_flip.
Per chapter, only the logical frame table (u16 per logical frame) remains:
- Orbonne, opening/data/ffoa.bin (its records move out; ACTOR_DIR/ACTOR_DATA dropped);
- Gariland, campaign/data/ffga.bin + actors.h: root fftu's 6 x 44 frames, its objects at
  ACTOR_OBJECTS, then fftw's bodies at ACTOR_ARMED (6 x UNIT_BODY_N: armed, still, gestures).
ffcw: the blades alone (root fftw after its bodies) for both chapters, with their
weapons.h offsets shifted (opening/data/weapons.h, campaign/data/weapons.h).
Converted Orbonne frames are recovered from ffca, so either chapter may be regenerated
alone. Writes identical ffca/ffcw into both data folders.
"""
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE / 'tools'))
import extract  # noqa: E402
import units  # noqa: E402

FB = 208
BANKS = ('ffca', 'ffcb', 'ffcc', 'ffcd', 'ffce', 'ffcf')   # actors.h ACTOR_BANKS
CORE_BANKS = 3                          # of them, the core's (campaign/packages/core.json)
BODY = len(units.CHARS) * units.BODY_N * FB   # fftw: 6 actors' armed, still and gesture frames, then the blades
MARK = '// Actor frames live in ffca (tools/common_actors.py).'
BODY_BUDGET = 5600                      # bytes a body added to the campaign may take (check_bodies)
LZSA1_MARK = '// Actor frames are LZSA1 streams.'
REV = bytes(int('{:08b}'.format(i)[::-1], 2) for i in range(256))


def mirror(r):
    return b''.join(bytes((REV[r[i + 1]], REV[r[i]])) for i in range(0, len(r), 2))


def unzx0(stream):
    with tempfile.TemporaryDirectory() as d:
        src = Path(d) / 'i'; dst = Path(d) / 'o'; src.write_bytes(stream)
        subprocess.run([HERE.parents[1] / 'tools/bin/dzx0', '-f', src, dst], check=True, capture_output=True)
        return dst.read_bytes()


def frame_decoder():
    """The codec of the current ffca..: LZSA1 once LZSA1_MARK is written, ZX0 before."""
    return extract.unlzsa1 if LZSA1_MARK in (HERE / 'opening/data/units.h').read_text() else unzx0


def defines(text):
    return {k: int(v) for k, v in re.findall(r'#define (ACTOR_\w+) (\d+)', text)}


def opening_frames():
    """Orbonne's logical frames, raw, from its original bank or the current ffca."""
    bank = (HERE / 'opening/data/ffoa.bin').read_bytes(); header = (HERE / 'opening/data/units.h').read_text()
    if MARK in header:
        mapping = struct.unpack('>%dH' % (len(bank) // 2), bank)
        records = read_common(HERE / 'opening/data')
    else:
        d = defines(header); count = (d['ACTOR_DATA'] - d['ACTOR_DIR']) // 2
        mapping = struct.unpack_from('>%dH' % (d['ACTOR_DIR'] // 2), bank)
        offsets = struct.unpack_from('>%dH' % count, bank, d['ACTOR_DIR'])
        ends = list(offsets[1:]) + [len(bank) - d['ACTOR_DATA']]
        records = [unzx0(bank[d['ACTOR_DATA'] + a:d['ACTOR_DATA'] + b])[:FB] for a, b in zip(offsets, ends)]
    return [mirror(records[k & 0x7FFF]) if k & 0x8000 else records[k] for k in mapping]


def read_common(folder):
    out = []; unpack = frame_decoder()
    for name in BANKS:
        if not (folder / (name + '.bin')).exists(): break
        data = (folder / (name + '.bin')).read_bytes(); count = struct.unpack_from('>H', data)[0]
        offsets = struct.unpack_from('>%dH' % count, data, 2); base = 2 + 2 * count
        ends = list(offsets[1:]) + [len(data) - base]
        out += [unpack(data[base + a:base + b])[:FB] for a, b in zip(offsets, ends)]
    return out


def split(streams, first=0):
    """Consecutive frames into BANKS variables, each within one archive variable; `first`: the
    bytes ahead of the first one's streams (ffca's REV)."""
    banks = [[]]
    for s in streams:
        size = 2 + first * (len(banks) == 1) + sum(2 + len(x) for x in banks[-1]) + 2 + len(s)
        if size > 65000:
            banks.append([])
        banks[-1].append(s)
    out = []
    for frames in banks:
        table = bytearray(struct.pack('>H', len(frames))); data = bytearray(REV if first and not out else b'')
        for s in frames:
            table += struct.pack('>H', len(data)); data += s
        out.append(bytes(table + data))
    return out


def extra_bodies():
    """units.EXTRAS from the disc, as fftu and fftw hold the first six: (their 44 frames each,
    their body blocks), raw records."""
    import core_audit
    import weapons
    disc, files = extract.disc_files(str(core_audit.DEFAULT_DISC))
    walk, bodies = [], []
    for body, name, typ in units.EXTRAS:
        spr, shp = units.recolour(body, disc.read(*files['BATTLE/%s.SPR' % name])), disc.read(*files['BATTLE/%s.SHP' % typ])
        shapes = units.shp_frames(shp)
        frames = [units.sprite(spr, shapes[k], units.LIFT.get(k, 0), units.approved_look(name, k)) for k in units.FRAMES]
        walk += [units.frame_record(s) for s in frames + [s[:, ::-1] for s in frames]]
        bodies += [record for record, _ in weapons.body_records(name, typ, spr, shp)]
    return walk, bodies


def gariland_frames():
    fftu = (HERE / 'fftu.bin').read_bytes(); weapons = (HERE / 'fftw.bin').read_bytes()
    frames = [fftu[i:i + FB] for i in range(0, len(fftu), FB)]
    bodies = [weapons[i:i + FB] for i in range(0, BODY, FB)]
    first = len(units.CHARS) * 44             # the objects end fftu; the bodies' blocks follow
    walk, blocks = extra_bodies()
    frames = frames[:first] + walk + frames[first:]
    return frames + bodies + blocks, len(frames)


def check_bodies(gmap, armed, records):
    """The budget of a human body (campaign/BUDGET_LEDGER.md: 4,813 bytes each). A picture and its
    mirror are ONE record: until 2026-12-26 a lopsided shadow drawn under the feet made
    them differ by two pixels, and every body was stored twice."""
    cast = units.CHARS + units.EXTRAS
    for i, (name, _, _) in enumerate(cast):
        blocks = [gmap[i * 44:i * 44 + 44], gmap[armed + i * units.BODY_N:armed + (i + 1) * units.BODY_N]]
        for b in blocks:
            half = len(b) // 2
            twice = sum((b[k] ^ b[k + half]) & 0x7FFF != 0 for k in range(half))
            assert not twice, '%s: %d pictures stored again as their own mirror' % (name, twice)
        keys = {k & 0x7FFF for b in blocks for k in b}
        size = sum(2 + len(extract.lzsa1pack(records[k])) for k in keys)
        print('%-10s %2d pictures %5d bytes' % (name, len(keys), size))
        assert i < len(units.CHARS) or size <= BODY_BUDGET, \
            '%s: %d bytes, over BODY_BUDGET: drop in-between frames or reuse some (skill fft-assets)' % (name, size)


def main():
    orbonne = opening_frames(); gariland, armed = gariland_frames()
    records = []; canonical = {}
    def store(raw):
        if raw in canonical: return canonical[raw]
        flipped = mirror(raw)
        if flipped in canonical: return canonical[flipped] | 0x8000
        canonical[raw] = len(records); records.append(raw); return canonical[raw]
    cast = [n for n, _, _ in units.CHARS + units.EXTRAS]
    jobs = {cast.index(units.job_body(k, s)) for k in range(len(units.JOBS)) for s in 'MF'}
    for i, f in enumerate(gariland):        # the core's first: the jobs' bodies, then the objects
        body = i // 44 if i < len(cast) * 44 else (i - armed) // units.BODY_N if i >= armed else None
        if body is None or body in jobs:
            store(f)
    core_n = len(records)
    omap = [store(f) for f in orbonne]; gmap = [store(f) for f in gariland]
    assert len(records) < 0x8000
    check_bodies(gmap, armed, records)
    streams = [extract.lzsa1pack(r) for r in records]
    core = split(streams[:core_n], len(REV))
    assert len(core) <= CORE_BANKS, ('more core actor banks needed', len(core))
    core += [struct.pack('>H', 0)] * (CORE_BANKS - len(core))
    common = core + split(streams[core_n:])
    assert len(common) <= len(BANKS), ('more actor variables needed', len(common))
    blades = (HERE / 'fftw.bin').read_bytes()[BODY:]
    wh = (HERE / 'weapons.h').read_text()
    for name in ('WEAPON_INDEX', 'WEAPON_ZOFF', 'WEAPON_OFF'):
        wh = re.sub(r'(#define ' + name + r' )(\d+)UL', lambda m: m[1] + str(int(m[2]) - BODY) + 'UL', wh)
    for chapter in ('opening', 'campaign'):
        folder = HERE / chapter / 'data'
        for name, data in zip(BANKS, common): (folder / (name + '.bin')).write_bytes(data)
        for name in BANKS[len(common):]: (folder / (name + '.bin')).unlink(missing_ok=True)
        (folder / 'ffcw.bin').write_bytes(blades)
        (folder / 'weapons.h').write_text(wh)
    (HERE / 'opening/data/ffoa.bin').write_bytes(struct.pack('>%dH' % len(omap), *omap))
    header = (HERE / 'opening/data/units.h').read_text()
    header = re.sub(r'#define ACTOR_(DIR|DATA) \d+\n', '', header)
    for line in (MARK, LZSA1_MARK):
        if line not in header: header = header.rstrip('\n') + '\n' + line + '\n'
    (HERE / 'opening/data/units.h').write_text(header)
    (HERE / 'campaign/data/ffga.bin').write_bytes(struct.pack('>%dH' % len(gmap), *gmap))
    (HERE / 'campaign/data/actors.h').write_text(
        '// Generated locally by tools/common_actors.py; never committed.\n'
        '#define ACTOR_OBJECTS %d\n#define ACTOR_ARMED %d\n%s\n' % ((len(units.CHARS) + len(units.EXTRAS)) * 44, armed, MARK))
    shared = len({k & 0x7FFF for k in omap} & {k & 0x7FFF for k in gmap})
    print('core: %d frames, chapter: %d' % (core_n, len(records) - core_n))
    print('%s: %d frames (%d used by both chapters), %s bytes; Orbonne %d / Gariland %d logical'
          % ('+'.join(BANKS[:len(common)]), len(records), shared, '+'.join(str(len(c)) for c in common), len(omap), len(gmap)))


if __name__ == '__main__':
    main()
