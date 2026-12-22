"""The scene pilot's data for the real scene player (2026-12-22, the user: « D'abord le vrai
lecteur »): 00d played by campaign/scene.c (fftscn), the chapel's format B0 unchanged
(tools/scenes.py FSC1, beats as tools/opening_assets.py writes them). A trial: the files are
written under x/studio/scenes/S/ti-real/, never into a package, and nothing here is approved.

- ffs3: one STORY step: the picture (the view the pilot found, its default crop: 160 x 100,
  ZX0, sp.window) and its beats. Silent beats (hold = TI frames, 32 a second) where the trace
  changes with no line open; one dialogue beat per line, its actors as at the line's middle.
  Every beat carries one event (opening_find, advance: a beat of another event ends the step).
- ffp3: the pose table (logical -> frame key, bit 15 mirrored), named in the set's header.
- ffcc: the frames the chapter's banks (ffca, ffcb) do not hold, one LZSA1 stream each
  (tools/common_actors.py's layout), numbered after them.
- ffcp: the core's portraits with the speakers' added from their sheets (common_portraits),
  for this trial only.

What B0 cannot say (the user's decision whether to extend it): a vertical scroll (the window
stays at the crop's row), the box's side per line (the player keeps it at the bottom; a key
moves it), a gesture inside a line (one pose per actor per beat), walking frames for actors
outside the chapel's sprite groups (gfx >= 11 slide without a walk cycle)."""
import json
import math
import struct
import sys
from pathlib import Path

import numpy as np

import scenestudio as sc
import spritestudio as ss
import scenepilot as sp

FFT = sc.FFT
TI_HZ = 32
EVENT = 14
SET, TABLE, BANK = 'ffs3', 'ffp3', 'ffcc'
GFX0 = 11                      # gfx 11..15: no entry offset, no walk cycle on a picture (beats.inc)
ASCII = {'…': '...', '’': "'", '‘': "'", '“': '"', '”': '"', '—': '-'}


def ascii_text(s):
    for a, b in ASCII.items():
        s = s.replace(a, b)
    return ''.join(c if 32 <= ord(c) < 127 else '?' for c in s)


def bank_frames(name):
    """The 208-byte records of a bank (u16 count, u16 offsets from the end of the table)."""
    import extract
    raw = (FFT / 'campaign/data' / (name + '.bin')).read_bytes()
    n = struct.unpack_from('>H', raw)[0]
    offs = list(struct.unpack_from('>%dH' % n, raw, 2)) + [len(raw) - 2 - 2 * n]
    base = 2 + 2 * n
    return [extract.unlzsa1(raw[base + offs[k]:base + offs[k + 1]])[:208] for k in range(n)]


# Event-only persons speak with a face of EVENT/EVTFACE.BIN (OBSERVED: 8 blocks of 8192 bytes,
# each 8 faces of 32 x 48 at 4 bits, low nibble left, then 8 palettes of 16 BGR555 colours at
# 6144; empty slots repeat face 0). Face 0 is Balbanes (00d's PS1 frame 1390: white hair tied
# back, gold collar); the index per person is read off the films, not yet off the scripts.
EVTFACE = {'balbanes': 0}


def evtface(disc, files, k, look=None):
    """EVTFACE face k as the shipped portrait record (common_portraits.convert's planes)."""
    import common_portraits as cp
    import interface
    b = disc.read(*files['EVENT/EVTFACE.BIN'])[k // 8 * 8192:(k // 8 + 1) * 8192]
    f = np.frombuffer(b[k % 8 * 768:(k % 8 + 1) * 768], np.uint8)
    img = np.empty(1536, np.uint8)
    img[::2], img[1::2] = f & 15, f >> 4
    pal = np.frombuffer(b[6144 + k % 8 * 32:6144 + k % 8 * 32 + 32], '<u2').astype(int)
    return bytes(interface.planes(cp.convert(np.ascontiguousarray(img.reshape(48, 32)), pal, look), 32))


def portrait_source(st, speaker):
    """Where a speaker's portrait comes from: ('spr', NAME) for a person with a battle sheet,
    ('evt', K) for an event-only person (EVTFACE), None when unknown (name only, reported)."""
    cid = st.speaker_of(dict(speaker=speaker))
    if cid is None:
        return None
    w = st.who[cid]
    if w['key'] in EVTFACE:
        return ('evt', EVTFACE[w['key']])
    try:
        sh = ss.sheet(w['sheet'])
    except (KeyError, ValueError):
        return None
    if sh.get('evt'):
        return None
    return ('spr', sh['name'])


def portraits(speakers):
    """ffcp with the speakers' portraits added (FCP2, identity_pool.h): aliases first, the
    three ID directories, the five meta words, the portraits, the generic names."""
    import extract
    import common_portraits as cp
    raw = bytearray((FFT / 'campaign/data/ffcp.bin').read_bytes())
    pofs = struct.unpack_from('>H', raw, 4)[0]
    meta = list(struct.unpack_from('>5H', raw, pofs - 10))
    n_alias, at = raw[6], 7
    aliases = []
    for _ in range(n_alias):
        e = raw.index(0, at + 1)
        aliases.append((raw[at], raw[at + 1:e].decode()))
        at = e + 1
    dirs = bytes(raw[meta[0]:pofs - 10])               # the three directories (and padding)
    faces = [bytes(raw[pofs + 348 * k:pofs + 348 * (k + 1)]) for k in range(meta[4])]
    names = bytes(raw[meta[3]:])
    disc, files = extract.disc_files(sc.disc_path())
    added, missing = [], []
    have = {a for _, a in aliases}
    for name, spr in speakers:
        if name in have:
            continue
        if spr is None:
            missing.append(name)
            continue
        raw = evtface(disc, files, spr[1]) if spr[0] == 'evt' else cp.portrait(disc, files, spr[1])
        if raw not in faces:
            faces.append(raw)
        aliases.append((faces.index(raw), name))
        added.append(name)
    head = bytearray(b'FCP2') + bytes(2) + bytes([len(aliases)])
    for i, a in aliases:
        head += bytes([i]) + a.encode('ascii') + b'\0'
    d0 = len(head)
    head += dirs
    if len(head) & 1:
        head.append(0)
    m = len(head)
    head += bytes(10)
    struct.pack_into('>H', head, 4, len(head))
    shift = d0 - meta[0]
    out = head + b''.join(faces)
    names_at = len(out)
    out += names
    struct.pack_into('>5H', out, m, meta[0] + shift, meta[1] + shift, meta[2] + shift, names_at, len(faces))
    return bytes(out), added, missing


def pages(text, rows):
    """A line cut at word boundaries into parts of at most `rows` box rows (scenepilot.CHARS
    characters a row, the pilot's estimate of beats.inc's layout)."""
    if not rows:
        return [text]
    out, cur = [], ''
    for w in text.split(' '):
        nxt = (cur + ' ' + w) if cur else w
        if cur and math.ceil(len(nxt) / sp.CHARS) > rows:
            out.append(cur)
            cur = w
        else:
            cur = nxt
    return out + [cur]


def box_hides(states, parts, top):
    """The share of actor pixels a line's box hides, summed over its pages and the actors'
    states while it is open: the player's box (beats.inc: 6 + 7 px a row, its name tab 11
    more, at the top or the bottom) against each actor's 16 x 26 rectangle (feet at y)."""
    out = 0.
    for x in parts:
        h = 6 + 7 * max(1, math.ceil(len(x) / sp.CHARS))
        y0, y1 = (0, h + 10) if top else (100 - h - 11, 100)
        for acts in states:
            for a in acts:
                out += max(0, min(a[3] + 5, y1) - max(a[3] - 21, y0)) / 26
    return out


def box_top(states, parts):
    """The box at the top when it hides fewer actor pixels there (ties: the bottom)."""
    return box_hides(states, parts, True) < box_hides(states, parts, False)


def build(sid='00d', rows=3, st=None, bud=None, log=print):
    """rows: the most box rows a beat may show (None: the player's own six and its
    continuation pages); a longer line becomes several beats, its dwell shared by length.
    Three by default: a six-row box opening cold peaked at 502k cycles on 00d, three at 395k
    (the user, 2026-12-22: under 418k). The box's side per line is the pilot's (the side that
    hides fewer actor pixels), bit 7 of the beat's event (scene.c)."""
    import extract
    import scene_picture as spic
    import units
    st = st or sp.Stage(sid)
    bud = bud or sp.budget(sid, st.who, st.tr, st.lines, st.speaker_of)
    out = sc.WORK / sid / 'ti-real'
    out.mkdir(parents=True, exist_ok=True)
    fx, fy = st.frame['x'] // 8 * 8, st.frame['y']
    p = sc.scene_picture(sid, st.rot, trim=st.trim)
    picture = extract.zx0pack.pack(spic.window(p['planes'], fx, fy, 160).tobytes())

    # the poses: logical index per (sheet, shown pose, mirrored); frames reused from ffca/ffcb
    old = bank_frames('ffca') + bank_frames('ffcb')
    known = {}
    for k, r in enumerate(old):
        known.setdefault(r, k)
    new, logical, table = [], {}, []

    def key_of(sheet, pid, flip):
        if (sheet, pid, flip) in logical:
            return logical[(sheet, pid, flip)]
        s, err = ss.ti_frame(sheet, pid)
        if s is None:                      # no frame for this body: its idle pose (st.missing)
            st.missing[(sheet, pid)] = err
            s, err = ss.ti_frame(sheet, ss.idle_pose(sheet))
        rec = units.frame_record(s)
        mir = units.frame_record(s[:, ::-1])
        if rec in known:
            k = known[rec] | (0x8000 if flip else 0)
        elif mir in known:
            k = known[mir] | (0 if flip else 0x8000)
        else:
            known[rec] = len(old) + len(new)
            new.append(rec)
            k = known[rec] | (0x8000 if flip else 0)
        logical[(sheet, pid, flip)] = len(table)
        table.append(k)
        return logical[(sheet, pid, flip)]

    def usable(cid):
        """A 16 x 26 body the player draws (a wide monster body, FMB, or an unknown sheet:
        not in B0; listed in info['unsupported'])."""
        try:
            i = st.who[cid]['sheet']
            f, _ = ss.ti_frame(i, ss.idle_pose(i))
            return f is not None and f.shape == (units.H, units.W)
        except (KeyError, ValueError):
            return False
    cast = [cid for cid in sorted(st.tr) if usable(cid)]
    unsupported = sorted(set(st.tr) - set(cast))
    if len(cast) > 16:
        raise ValueError('%d actors: a beat holds 16 slots' % len(cast))
    gfx = {cid: GFX0 for cid in cast}        # every actor >= 11: no walk-in offset, no walk cycle
    slot = {cid: n for n, cid in enumerate(cast)}

    def state(t):
        acts = []
        for cid in cast:
            a = st.actor(cid, t)
            if a is None:
                continue
            x, y, z, facing, frame, smp = a
            pid = sp.pose_of(st.who[cid], frame)
            shown = bud['sub'].get((st.who[cid]['sheet'], pid), pid)
            sx, sy, dep = st.place(x, y, z)
            flip = sp.mirror(st.rot, facing)
            acts.append((slot[cid] << 4 | gfx[cid], (min(63, max(0, dep)) << 2) | (2 if flip else 0),
                         int(round(sx)) - fx, int(round(sy)) - fy,
                         key_of(st.who[cid]['sheet'], shown, flip)))
        return tuple(acts)

    beats, trace = [], []
    times = sorted({s['t'] for v in st.tr.values() for s in v} | {ln['t'] for ln in st.lines})
    states = {t: state(t) for t in times}
    opened = {t: st.line_at(t) is not None for t in times}
    k = 0
    # the TI frames are counted from the PS1's clock (cum: frames emitted), so the time between
    # a line's close and the next sample is not lost
    lead = cum = int(round(times[0] * TI_HZ))   # the PS1's opening before the first sample (fade in)
    while lead > 0:
        beats.append(dict(event=EVENT, actors=states[times[0]], hold=min(250, lead), speaker='', text='',
                          t=0, line=None))
        lead -= 250
    while k < len(times):
        t = times[k]
        ln = st.line_at(t)
        if ln is not None:
            n = st.lines.index(ln)
            t1 = st.line_close(n)
            mid = (t + t1) / 2
            acts = state(mid)
            speaker = ascii_text(ln.get('speaker') or '')
            parts = pages(ascii_text(ln['text']), rows)
            ev = EVENT | (0x80 if box_top([state(u) for u in times[k:] if u < t1] + [acts], parts) else 0)
            total = sum(len(x) for x in parts)
            span = int(round(t1 * TI_HZ)) - cum
            for x in parts:
                beats.append(dict(event=ev, actors=acts, hold=0, speaker=speaker, text=x,
                                  t=t, line=ln['message'], dwell=int(round(span * len(x) / total))))
            cum += span
            k += 1
            while k < len(times) and times[k] < t1 - 1e-6:
                k += 1
            continue
        acts = states[t]
        nxt = next((u for u in times[k + 1:] if states[u] != acts or opened[u]), st.end)
        frames = max(1, int(round(nxt * TI_HZ)) - cum)
        cum += frames
        while frames > 0:
            h = min(250, frames)           # scene.c: st.open_clock stops at 250
            beats.append(dict(event=EVENT, actors=acts, hold=h, speaker='', text='', t=t, line=None))
            frames -= h
        k += 1
        while k < len(times) and times[k] < nxt - 1e-6:
            k += 1
    # the beats' bank (opening_assets.dialogue's layout), one STORY step
    blob = []
    for b in beats:
        r = bytearray((b['event'], len(b['actors']), b['hold'], 0))
        for g, face, x, y, pose in b['actors']:
            r += struct.pack('>BBhhH', g, face, x, y, pose)
        r += b['speaker'].encode('ascii') + b'\0' + b['text'].encode('ascii') + b'\0'
        blob.append(bytes(r))
    sys.path.insert(0, str(FFT / 'tools'))
    import scenes
    scene = scenes.scene_set(TABLE, [(scenes.STORY, 0, [picture, 20, scenes.beat_block(blob)])])
    table_raw = struct.pack('>%dH' % len(table), *table)
    streams = [extract.lzsa1pack(r) for r in new]
    head = bytearray(struct.pack('>H', len(new)))
    at = 0
    for s in streams:
        head += struct.pack('>H', at)
        at += len(s)
    bank = bytes(head) + b''.join(streams)
    speakers = sorted({b['speaker'] for b in beats if b['speaker']})
    ffcp, added, missing = portraits([(s, portrait_source(st, s)) for s in speakers])
    files = {SET: scene, TABLE: table_raw, BANK: bank, 'ffcp': ffcp}
    for name, raw in files.items():
        (out / (name + '.bin')).write_bytes(raw)
    info = dict(scene=sid, view=st.rot, window=dict(x=fx, y=fy, w=160), beats=len(beats),
                dialogue=sum(1 for b in beats if not b['hold']), silent=sum(1 for b in beats if b['hold']),
                logical=len(table), new_frames=len(new), reused_frames=len(table) - len(new),
                bytes={SET: len(scene), TABLE: len(table_raw), BANK: len(bank), 'picture': len(picture),
                       'beats': len(scenes.beat_block(blob)), 'ffcp_added': len(ffcp) - (FFT / 'campaign/data/ffcp.bin').stat().st_size},
                pack_added=len(scene) + len(table_raw) + len(bank),
                portraits_added=added, portraits_missing=missing,
                no_frame={'%s:%s' % k: v for k, v in st.missing.items()},
                slots={str(c): dict(slot=slot[c], gfx=gfx[c], key=st.who[c]['key']) for c in cast},
                unsupported={str(c): dict(key=st.who[c]['key'], sheet=st.who[c]['sheet']) for c in unsupported},
                trace=[dict(t=b['t'], line=b['line'], hold=b['hold'], speaker=b['speaker'], dwell=b.get('dwell'),
                            actors=[dict(slot=a[0] >> 4, gfx=a[0] & 15, depth=a[1] >> 2, flip=bool(a[1] & 2),
                                         x=a[2], y=a[3], pose=a[4]) for a in b['actors']]) for b in beats],
                poses={'%d:%s:%d' % k: v for k, v in logical.items()})
    (out / 'build.json').write_text(json.dumps(info, indent=1) + '\n')
    log('ffs3 %d o (image %d, beats %d), ffp3 %d o, ffcc %d o (%d images neuves, %d reprises) ; ffcp +%d o, portraits ajoutés %s, manquants %s'
        % (len(scene), len(picture), info['bytes']['beats'], len(table_raw), len(bank), len(new), info['reused_frames'],
           info['bytes']['ffcp_added'], added, missing))
    log('%d beats : %d répliques, %d silencieux' % (len(beats), info['dialogue'], info['silent']))
    return info




def data_dir(sid):
    """The PC player's data folder: this trial's four files, then the shipped banks."""
    out = sc.WORK / sid / 'ti-real'
    data = out / 'data'
    import shutil
    shutil.rmtree(data, ignore_errors=True)
    data.mkdir(parents=True)
    for name in (SET, TABLE, BANK, 'ffcp'):
        (data / (name + '.bin')).write_bytes((out / (name + '.bin')).read_bytes())
    for folder in (FFT / 'opening/data', FFT / 'campaign/data'):
        for f in folder.glob('*.bin'):
            if not (data / f.name).exists():
                (data / f.name).symlink_to(f)
    return data


def play(sid='00d', limit=6000, log=print):
    """00d on the real scene player (fftscn_pc: campaign/scene.c, the calculator's code),
    headless, ENTER pressed 0.5 s after a line is written out, as film_ti does; the film and
    the player's own trace (tilog act/box/dlg, PC only)."""
    import re
    import subprocess
    import os
    subprocess.run(['make', '-s', '-C', str(FFT / 'campaign'), 'fftscn_pc'], check=True, capture_output=True)
    prog = FFT / 'campaign/fftscn_pc'
    data = data_dir(sid)
    out = data.parent
    scenario = int(SET[3])

    def run(keys, film=None):
        kf = out / 'keys.txt'
        kf.write_text(''.join('%d ENTER\n%d\n' % (k, k + 2) for k in keys) or '0\n')
        cmd = [str(prog), '--scenario', str(scenario), '--headless', '--keys', str(kf), '--frames', str(limit)]
        if film:
            cmd += ['--film', str(film)]
        r = subprocess.run(cmd, cwd=data, env=dict(os.environ, TILOG='1'), capture_output=True, text=True, timeout=300)
        return r.stderr
    # ENTER when the PS1 closes the line (its dwell), then every 0.5 s while it stays open
    # (a reveal not finished, a continuation page)
    trace = json.loads((out / 'build.json').read_text())['trace']
    keys = []
    for _ in range(120):
        err = run(keys)
        opens = [(int(m[1]), int(m[2])) for m in re.finditer(r'tilog: dlg (\d+) (\d+) ', err)]
        if 'scene done' in err or not opens:
            break
        last, beat = opens[-1]
        after = [k for k in keys if k > last]
        if len(after) >= 8:
            break
        keys.append(after[-1] + 16 if after else last + max(16, trace[beat]['dwell'] or 16))
    film = out / 'film.raw'
    err = run(keys, film)
    (out / 'player.log').write_text(err)
    import numpy as np
    raw = np.fromfile(film, np.uint8).reshape(-1, 100, 40)
    film.unlink()
    px = np.stack([(raw >> s) & 3 for s in (6, 4, 2, 0)], -1).reshape(-1, 100, 160)
    np.save(out / 'frames.npy', px)
    log('lecteur réel : %d images (%.1f s à 32 Hz), %d appuis, fin %s' % (len(px), len(px) / TI_HZ, len(keys),
        'oui' if 'scene done' in err else 'non'))
    (out / 'keys.json').write_text(json.dumps(keys))
    return px, err, keys


def measure(sid='00d', log=print):
    """The calculator's own code on the 68000 (tools/bin/ti-cycles, datasheet timings):
    native_scene.c built as the Makefile builds fftscn, with -DRT_CYCLES instead of -pack
    (the headless loop; ti-cycles runs no packed launcher), the files the player opens as
    archived variables, the PC run's key presses. Cycles per zone, the malloc'd bytes and
    the screen checksum at a few frames against the PC's (fftscn_pc)."""
    import re
    import subprocess
    root = FFT.parents[1]
    out = sc.WORK / sid / 'ti-real'
    tc = out / 'tc'
    tc.mkdir(exist_ok=True)
    subprocess.run([str(root / 'tools/bin/ti-cc'), '-DRT_CYCLES', '-o', 'scn3', str(FFT / 'campaign/native_scene.c'),
                    str(root / 'runtime/core/rt_core.c'), str(root / 'lib/unpack68k.s'),
                    str(root / 'tools/extgraph/lib/tilemap.a')], cwd=tc, check=True, capture_output=True)
    files = []
    for v in ('ffca', 'ffcb', 'ffcc', 'ffcp', 'ffcu', 'ffflow', 'ffov0', TABLE, SET):
        src = out / 'data' / (v + '.bin')
        if not src.exists():
            continue
        (tc / (v + '.bin')).write_bytes(src.read_bytes())
        subprocess.run([str(root / 'tools/gcc4ti-bin/bin/ttbin2oth'), '-89', 'dat', v + '.bin', v], cwd=tc,
                       check=True, capture_output=True)
        files += ['--file', str(tc / (v + '.89y'))]
    frames = len(np.load(out / 'frames.npy')) + 20

    def cyc(n, png=None):
        cmd = [str(root / 'tools/bin/ti-cycles'), '--arg', SET[3], '--keys', str(out / 'keys.txt'),
               '--frames', str(n), '--max', '3000'] + (['--png', str(png)] if png else []) + files + [str(tc / 'scn3.89z')]
        return subprocess.run(cmd, capture_output=True, text=True).stdout
    txt = cyc(frames)
    (tc / 'cycles.txt').write_text(txt)
    zone = {int(m[1]): dict(calls=int(m[2]), avg=int(m[4])) for m in
            re.finditer(r'^(\d+)\s+\S+\s+(\d+)\s+(\d+)\s+(\d+)$', txt, re.M)}
    for m in re.finditer(r'^max (\d+)\s+\S+\s+(\d+) at call (\d+)', txt, re.M):
        zone.setdefault(int(m[1]), {}).update(max=int(m[2]), at=int(m[3]))
    mallocs = re.search(r'rom a2\s+malloc\s+(\d+)', txt)
    same = []
    for n in (500, 1000, 1500, 2000, 2430, 3000):
        if n >= frames - 20:
            continue
        pc = subprocess.run([str(FFT / 'campaign/fftscn_pc'), '--scenario', SET[3], '--headless', '--keys',
                             str(out / 'keys.txt'), '--frames', str(n)], cwd=out / 'data', capture_output=True, text=True).stdout
        ti = re.search(r'shot 0 checksum (\w+)', cyc(n))
        same.append((n, re.search(r'checksum (\w+)', pc)[1], ti[1] if ti else None))
    u, r = zone[1], zone[2]
    res = dict(frames=zone[1]['calls'], update=u, render=r, frame_peak=u['max'] + r['max'],
               frame_avg=u['avg'] + r['avg'], zones=zone, mallocs=int(mallocs[1]) if mallocs else None,
               pc_ti_same=all(a == b for _, a, b in same), checksums=same)
    (out / 'measure.json').write_text(json.dumps(res, indent=1) + '\n')
    log('TI 68000 : %d images ; rendu moyen %d, max %d (image %d) ; mise à jour max %d ; PC = TI : %s'
        % (res['frames'], r['avg'], r['max'], r['at'], u['max'], res['pc_ti_same']))
    return res


def compare(sid='00d', st=None, bud=None, log=print):
    """The real player's trace (player.log: every frame, every actor's feet, face byte, logical
    pose and drawn frame; the box) against the pilot's (scenepilot.Stage.shot, the same
    budget) and the PS1's (cast.json), at the PS1's samples. TI time of a PS1 time: the
    frame its beat started + the time since, at 32 Hz. Gaps (moments, scenepilot.grouped):
    position (feet > 2 px from the pilot's, the canvas's coordinates), pose (another pose
    than the pilot shows), flip, drawn (the drawn frame is not the beat's pose: a walk
    frame or the cache's one decode a frame), missing / extra (an actor the pilot shows
    and the player does not, or the reverse), box (the pilot wanted the box at the top),
    scroll (the pilot's window row is not the player's fixed one), timing (a line opens
    > 0.5 s from the PS1's)."""
    import re
    out = sc.WORK / sid / 'ti-real'
    info = json.loads((out / 'build.json').read_text())
    keyof = {v: (k.split(':', 1)[0],) + tuple(k.split(':', 1)[1].rsplit(':', 1))
             for k, v in info['poses'].items()}                          # logical -> (sheet, pid, flip)
    log_ = (out / 'player.log').read_text()
    ti = {}
    beat_at = {}
    for m in re.finditer(r'tilog: act (\d+) (\d+) (\d+) (-?\d+) (-?\d+) (\d+) (\d+) (\d+) (\d+) (\d+)', log_):
        f, beat, slot, x, y, face, lg, walk, drawn, pan = map(int, m.groups())
        ti.setdefault(f, {})[slot] = dict(x=x, y=y, face=face, logical=lg, walk=walk, drawn=drawn, pan=pan)
        beat_at.setdefault(beat, f)
    boxes = {int(m[1]): int(m[2]) for m in re.finditer(r'tilog: box (\d+) (\d+)', log_)}
    opens = [(int(m[1]), int(m[2])) for m in re.finditer(r'tilog: dlg (\d+) (\d+) ', log_)]
    st = st or sp.Stage(sid)
    bud = bud or sp.budget(sid, st.who, st.tr, st.lines, st.speaker_of)
    slot_of = {c: info['slots'][str(c)]['slot'] for c in st.tr if str(c) in info['slots']}
    skip = {int(c) for c in info.get('unsupported', {})}
    table = list(struct.unpack('>%dH' % info['logical'], (out / (TABLE + '.bin')).read_bytes()))
    fx, fy = info['window']['x'], info['window']['y']
    starts = [(b['t'], k) for k, b in enumerate(info['trace'])]

    def ti_frame(t):
        k = max((k for tb, k in starts if tb <= t + 1e-6 and k in beat_at), default=None)
        if k is None:
            return None
        nxt = min((beat_at[j] for j in beat_at if j > k), default=10 ** 6)
        return min(beat_at[k] + int(round((t - info['trace'][k]['t']) * TI_HZ)), nxt - 1)
    gaps, stats = [], dict(samples=0, position=0, pose=0, flip=0, drawn=0, missing=0, extra=0)
    times = sorted({smp['t'] for v in st.tr.values() for smp in v})
    walk_px = []
    for t in times:
        img, acts, ln = st.shot(t, bud['sub'])
        f = ti_frame(t)
        row = ti.get(f, {}) if f is not None else {}
        seen = set()
        for a in acts:
            if a['cid'] in skip:                   # a body B0 cannot draw: counted apart
                stats['unsupported'] = stats.get('unsupported', 0) + 1
                continue
            stats['samples'] += 1
            who = st.who[a['cid']]['key'] or 'id%d' % a['cid']
            r = row.get(slot_of[a['cid']])
            if r is None:
                gaps.append((t, who, 'missing'))
                stats['missing'] += 1
                continue
            seen.add(slot_of[a['cid']])
            px, py = a['ox'] + 8, a['oy'] + 21
            d = abs(r['x'] + fx - px) + abs(r['y'] + fy - py)
            if d > 2:
                gaps.append((t, who, 'position %d px%s' % (d, ' (marche)' if r['walk'] else '')))
                stats['position'] += 1
                if r['walk']:
                    walk_px.append(d)
            sheet, pid, flip = keyof[r['logical']]
            if pid != str(a['shown']):
                gaps.append((t, who, 'pose %s au lieu de %s' % (pid, a['shown'])))
                stats['pose'] += 1
            if bool(r['face'] & 2) != bool(a['flip']):
                gaps.append((t, who, 'orientation'))
                stats['flip'] += 1
            if r['drawn'] != table[r['logical']]:
                gaps.append((t, who, 'image de marche' if r['walk'] else 'image en attente (cache)'))
                stats['drawn'] += 1
        for slot in set(row) - seen:
            who = next((st.who[c]['key'] or 'id%d' % c) for c, s_ in slot_of.items() if s_ == slot)
            gaps.append((t, who, 'en trop'))
            stats['extra'] += 1
    # the box, the window, the lines' timing
    wins, top = [], []
    for k in range(int(st.end * 10) + 1):
        t = k / 10
        img, acts, ln = st.shot(t, bud['sub'])
        wins.append(st.win[1] if st.win else fy)
        if ln is not None:
            top.append((t, ln['message'], st.side.get((ln.get('event'), ln['message']), 0)))
    want_top = sorted({m for _, m, s_ in top if s_})
    # what the player's box (always at the bottom: h rows, its name tab 11 more) hides of each
    # actor's 16 x 26 rectangle, per line: the worst share over the line's frames
    hides = {}
    line_of = {}
    for f, beat in opens:
        line_of[f] = info['trace'][beat]['line']
    cur = None
    for m in re.finditer(r'tilog: box (\d+) (\d+) (\d+) (\d+)', log_):
        f, topb, h, w = map(int, m.groups())
        cur = line_of.get(f, cur)
        y0, y1 = (0, h + 10) if topb else (100 - h - 11, 100)    # the box and its name tab
        for slot, r in ti.get(f, {}).items():
            a0, a1 = r['y'] - 21, r['y'] + 5
            share = max(0, min(a1, y1) - max(a0, y0)) / 26
            who = next((st.who[c]['key'] or 'id%d' % c) for c, s_ in slot_of.items() if s_ == slot)
            if share > .25:
                hides[(cur, who)] = max(hides.get((cur, who), 0), round(share, 2))
    timing = []
    for f, beat in opens:
        b = info['trace'][beat]
        timing.append(dict(line=b['line'], ps1=round(b['t'], 2), ti=round(f / TI_HZ, 2), late=round(f / TI_HZ - b['t'], 2)))
    res = dict(stats=stats, moments=[[w, round(t0, 1), round(t1, 1), str(v), n] for w, t0, t1, v, n in sp.grouped(gaps)],
               walk_px_max=max(walk_px, default=0), box_top_wanted=want_top, box_ti='côté par réplique (bit 7 de l\'événement)',
               box_hides=[[ln_, who, v] for (ln_, who), v in sorted(hides.items(), key=lambda x: (x[0][0] or 0, x[0][1]))],
               window_rows=dict(pilot=[min(wins), max(wins)], ti=fy), timing=timing,
               late_max=max([abs(x['late']) for x in timing] or [0]),
               ti_seconds=round(max(ti, default=0) / TI_HZ, 1), ps1_seconds=round(st.end, 1))
    (out / 'compare.json').write_text(json.dumps(res, indent=1) + '\n')
    log('échantillons %(samples)d : position %(position)d, pose %(pose)d, orientation %(flip)d, image tirée %(drawn)d, manquants %(missing)d, en trop %(extra)d' % stats)
    log('la boîte du lecteur (en bas) cache > 25 %% d\'un acteur : %d (réplique, acteur) ; %s' % (len(hides), res['box_hides']))
    log('%d moments ; boîte voulue en haut pour les répliques %s ; fenêtre pilote y %s, TI y %d ; décalage max des répliques %.2f s'
        % (len(res['moments']), want_top, res['window_rows']['pilot'], fy, res['late_max']))
    return res


def gifs(sid='00d', fps=16, side_fps=5, log=print):
    """ti.gif: the real player's film (fftscn_pc, the same screens as the 68000's: measure()'s
    checksums), every other frame (16 fps), x2; side.gif: the PS1 replayed beside it at the
    same time, labelled « reconstruction »."""
    import re
    from PIL import Image, ImageDraw, ImageFont
    out = sc.WORK / sid / 'ti-real'
    px = np.load(out / 'frames.npy')
    log_ = (out / 'player.log').read_text()
    opens = [(int(m[1]), m[2], m[3]) for m in re.finditer(r'tilog: dlg (\d+) \d+ ([^|]*)\|(.*)', log_)]
    font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 11)
    frames = sorted((sc.WORK / sid / 'ps1' / 'frames').glob('*.jpg'))
    ps1_fps = json.loads((sc.WORK / sid / 'ps1' / 'track.json').read_text())['fps']
    ti, side = [], []
    for f in range(0, len(px), TI_HZ // fps):
        ti.append(Image.fromarray(sp.ti_rgb(px[f])))
    for k in range(int(len(px) / TI_HZ * side_fps)):
        t = k / side_fps
        f = min(len(px) - 1, int(round(t * TI_HZ)))
        j = min(len(frames) - 1, int(t * ps1_fps))
        ps1 = Image.open(frames[j]).convert('RGB') if frames else Image.new('RGB', (256, 240))
        c = Image.new('RGB', (256 + 8 + 320, 240 + 14), (20, 20, 20))
        c.paste(ps1, (0, 14))
        c.paste(Image.fromarray(sp.ti_rgb(px[f])), (264, 14 + 20))
        d = ImageDraw.Draw(c)
        d.text((2, 0), 'PS1 : le jeu rejoué', fill=(230, 230, 230), font=font)
        d.text((266, 0), 'TI : reconstruction (vrai lecteur)  %5.1f s' % t, fill=(230, 230, 230), font=font)
        side.append(c)
    ti[0].save(out / 'ti.gif', save_all=True, append_images=ti[1:], duration=1000 // fps, loop=0, optimize=True)
    pal = side[len(side) // 2].quantize(64)                 # one palette: the GIF stays small
    side = [c.quantize(palette=pal, dither=Image.Dither.NONE) for c in side]
    side[0].save(out / 'side.gif', save_all=True, append_images=side[1:], duration=1000 // side_fps, loop=0,
                 optimize=True)
    log('GIF : %s (%d images), %s (%d images)' % (out / 'ti.gif', len(ti), out / 'side.gif', len(side)))
    return out / 'ti.gif', out / 'side.gif'


if __name__ == '__main__':
    # scenepilot_ti.py SID [--rows N] [play]
    args = sys.argv[1:]
    sid = args[0] if args else '00d'
    rows = int(args[args.index('--rows') + 1]) if '--rows' in args else 3
    if 'play' in args:
        play(sid)
    elif 'measure' in args:
        measure(sid)
    elif 'compare' in args:
        compare(sid)
    elif 'gifs' in args:
        gifs(sid)
    else:
        build(sid, rows)
