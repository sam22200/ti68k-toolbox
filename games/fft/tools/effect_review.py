#!/usr/bin/env python3
"""The decision sheet for one effect: the original, then three TI variants.

NO EFFECT SHIPS WITHOUT A HUMAN VERDICT ON ONE OF THESE. Everything else in the
recipe is a measurement -- the bytes, the cycles, the staging, the hold -- and
not one of them says whether the thing READS on a 160x100 screen in four greys.
That is a judgement, it is a person's, and it is made on one artefact, four
panels wide, left to right:

    1. ORIGINAL     the disc, decoded by effect_anim.py
    2. TI normale   what the recipe would ship
    3. TI gain      fewer images, for the disk budget
    4. TI contraste a tighter threshold and a whiter core

Panels 2 to 4 are NOT previews of a bank. Each is the engine's own battle frame,
filmed from `check_capacity_render.py`'s `battle-fx` carrier: Gariland's real
board, a real victim, the real camera, the dim, the victim's pain and the damage
number. A bank rendered on a flat background has lied twice already -- once
about the FRAMING (an effect taller than the camera's reach runs off the top for
its whole length and a contact sheet never shows it, §11a) and once about the
CONTRAST (a white core over a white sky is invisible, and only the real scenery
says so, §11e).

Each panel's caption carries ITS OWN SIZE AND FRAME RATE, because that is the
trade being judged: the disk saving is bought in frames per second and in
nothing else. **Aim for under 10 KB.**

    effect_review.py 17 --abil 0x011 --name "Fire 2" --keep 0,1 --scale 0.55

WHEN THE VERDICT IS IN, WRITE IT DOWN. The chosen variant's export command goes
into `campaign/Makefile` and its row into `campaign/EFFECT_CHOICES.md`, with
what was rejected and why. Those two together are what lets the same extraction
be made again from the ISO a year from now; a bank in `data/` whose command was
never recorded is a dead end.

Pin the sheet with `ti-view --decision`: it lands in the gallery's red
"À décider" batch, and the marker is cleared once it has had its verdict.
"""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
CAMPAIGN = HERE.parent / 'campaign'
PY = str(ROOT / 'tools/pyenv/bin/python')
TTBIN = ROOT / 'tools/gcc4ti-bin/bin/ttbin2oth'
def _fx_pool():
    """FX_POOL, read from `campaign/Makefile` instead of copied.

    IT WAS COPIED, AND IT WENT STALE. The engine dropped to `FXP_MAX 2`
    (9,512 + 3,000) on 2026-12-02 and this constant still named the four old
    blocks, so every sheet printed an export command that splits a bank into
    three or four parts -- which `fx_baked_open` refuses, silently, leaving the
    effect drawing nothing. The pool list's LENGTH is the engine's block count:
    there is one true copy of it, and it is the Makefile's.
    """
    for line in (CAMPAIGN / 'Makefile').read_text().splitlines():
        if line.startswith('FX_POOL'):
            return line.split(':=', 1)[1].strip()
    raise SystemExit('FX_POOL not found in campaign/Makefile')


POOL = _fx_pool()
CAM_REACH = 82                         # rows cam_target can actually use above the feet
# A SHEET IS WATCHED, SO IT HAS TO PLAY AT A WATCHABLE RATE, AND AT THE RIGHT
# ONE. The cap was 35 frames and the duration `66 * step`, which held each
# survivor 330 ms: THREE frames a second, and 66 ms was wrong anyway.
#
# The two machines do not run at the same rate and the panels have to be timed
# from their own: the PlayStation film is one libretro frame a picture at
# **59.5 fps** (measured: effect_stage_set's 22 frames in 0.37 s), and the
# carrier films one picture an engine frame at 30. The sheet is then as long as
# the longer of the two windows really is, and neither side is slowed down to
# match the other.
# AND IT HAS TO BE LIGHT ENOUGH TO OPEN. A sheet is served to a tablet over the
# LAN beside other sheets, and at 110 frames of 696x290 one of them came to
# 1.8 MB -- the gallery was then slow for a reason that had nothing to do with
# the frame rate. Seventy frames and a 64-colour palette is about 600 KB for
# the same seconds: the PS1 panel is the only thing on the sheet that needs
# more than a handful of colours, and it is the reference, not the subject.
# A SLOW CAMERA IS MOVEMENT TOO, and the change-based walk starves it. Meteor's
# first climb -- the camera rising to catch sight of the rock -- changes little
# per frame, so at seventy images it got FIFTEEN of them, a median step of 7
# source frames and a worst step of 19 (a third of a second crossed in one
# image). That is the stutter on the climb. The cap below forbids a step longer
# than the uniform one, which costs images; a hundred and ten of them, against
# sixty-four palette entries instead of a hundred and twenty-eight, keeps the
# sheet about the weight it was. The TI panels are four greys and the original
# half resolution, so the palette loses nothing.
MAX_GIF_FRAMES = 120
GIF_COLOURS = 32
PS1_FPS = 59.5
TI_FPS = 30.0


def sh(cmd, cwd=None):
    p = subprocess.run([str(c) for c in cmd], cwd=cwd and str(cwd),
                       capture_output=True, text=True)
    if p.returncode:
        sys.exit('%s\n%s%s\nexit %d%s' % (' '.join(str(c) for c in cmd), p.stdout, p.stderr, p.returncode,
                                      ' (crash: stale generated data?)' if p.returncode < 0 else ''))
    return p.stdout


def export(effect_id, out, extra):
    """One variant of the bank; returns (path, bytes, images, ticks, head)."""
    text = sh([PY, HERE / 'effect_export.py', effect_id, '--out', out] + extra)
    m = re.search(r'(\d+) images sur \d+ \([\d.]+%\), (\d+) ticks', text)
    h = re.search(r'au-dessus des pieds : (\d+)', text)
    if not m:
        sys.exit('effect_export said nothing usable:\n' + text)
    return out, out.stat().st_size, int(m.group(1)), int(m.group(2)), int(h.group(1)) if h else 0


def source_frames(effect_id):
    """How many frames the effect's own timeline runs, from `--ti-plan`.

    The end of the window is not a thing to guess at. The decoder knows: Holy
    and Meteor are 229 frames each, the engine runs effects at 30 fps and the
    film is one libretro frame at 59.5, so the effect spans 454 film frames
    from wherever it starts. Three heuristics in a row got this wrong -- the
    dim alone, then the dim or the flash, then adding motion, which keeps the
    camera's slow return after Meteor's blast and never ends.
    """
    out = sh([PY, HERE / 'effect_anim.py', str(effect_id), '--ti-plan'])
    m = re.search(r'(\d+) frames for one victim', out)
    return int(m.group(1)) if m else 0


def battle_frames(skill_set, index, out, frames=680, aim=None, source=0):
    """The ORIGINAL playing it in a real Gariland battle, whole screen.

    This is the left panel whenever the ability can be staged, and it is what
    makes the sheet a comparison instead of two unrelated pictures: a battle on
    the left, the same battle on the right, a soldier in each for scale. The
    effect drawn on black next to a TI screen compares a shape against a scene
    and tells you nothing about size -- which is how Haste came to be exported
    at nearly twice the size the original plays it.

    The run is cached: the emulator takes minutes and the frames do not change.

    **LONG ENOUGH, and that is a number and not a guess.** `--ti-plan` says
    Holy and Meteor are 229 frames of effect; the engine runs effects at 30 fps
    and the film is one libretro frame at 59.5, so the effect alone spans 454
    film frames -- and it does not start until about 140, after the walk, the
    camera and the ability name. A 460-frame film therefore stopped 140 frames
    SHORT of the end, every time, which is what "il manque la fin" was. It was
    never the window and never the GIF.
    """
    from PIL import Image
    out.mkdir(parents=True, exist_ok=True)
    have = sorted(out.glob('p*.png'))
    if not have:
        sh([PY, HERE / 'effect_film_ps1.py', skill_set, index, out,
            '--frames', str(frames)] + (['--aim', aim] if aim else []))
        have = sorted(out.glob('p*.png'))
    if not have:
        sys.exit('%s/%d: the staged battle filmed nothing' % (skill_set, index))
    ims = [Image.open(f).convert('RGB') for f in have]
    if len(ims) < frames:
        print('effect_review: le cache %s ne tient que %d images (il en faut %d) -- '
              'efface-le pour refilmer' % (out, len(ims), frames), file=sys.stderr)

    # TRIM TO THE WASH, by the dim. The film starts when the cast is ordered and
    # most of it is wind-up: camera, poses, the ability name. Every frame of that
    # differs from the last, so the generic window detector calls the whole film
    # active and the panels then play a menu against a fireball. The original
    # DARKENS while an effect plays -- that is the staged bit, measured the same
    # way in effect_stage_set.py -- so the frames under 60 % of the opening
    # brightness are the effect, and nothing else has to be understood about it.
    #
    # ...OR BRIGHTENS. Holy dims to 27.7 of 52.6 and then climbs to 252, a white
    # screen, and Meteor's impact reaches 137.8: the dim rule alone cut both of
    # them off before the half everybody remembers. The frames that matter are
    # the ones FAR FROM the resting brightness, in either direction, which is
    # the same rule and not a special case.
    # BRIGHTNESS *AND* MOTION. The brightness rule alone ends the window when
    # the picture comes back towards its resting level -- and Meteor's blast
    # burns down for another 86 frames after that, embers still falling. The
    # effect is over when the picture is BOTH near its resting brightness again
    # AND has stopped changing faster than the battle's own idle, for a run of
    # frames. Measured on the films, idle is about 5 on this scale and the
    # effect runs at 10 to 60.
    import numpy as np
    small = [np.asarray(im.convert('L').resize((80, 60)), dtype=np.int16) for im in ims]
    lum = [float(a.mean()) for a in small]
    move = [0.0] + [float(np.abs(small[i] - small[i - 1]).mean())
                    for i in range(1, len(small))]
    bright = sum(lum[:5]) / 5.0
    idle = max(2.0, float(np.percentile(move[5:60], 80)) * 1.6) if len(move) > 60 else 4.0
    busy = [i for i, v in enumerate(lum)
            if abs(v - bright) > bright * 0.25 or move[i] > idle]
    if not busy:
        return ims
    a = max(0, busy[0] - 4)
    # THE START IS MEASURED, THE LENGTH IS KNOWN. The picture says when the
    # effect begins -- the dim, the first frame far from rest -- and the
    # decoder says how long it runs. Nothing after that is the effect: Meteor's
    # camera takes another hundred frames to come back, and every rule based on
    # the picture alone kept chasing it.
    if source:
        b = a + int(round(source / 30.0 * PS1_FPS)) + 12
        if b > len(ims) - 1:
            print('effect_review: LE FILM EST TROP COURT -- %d images, il en faut %d '
                  '(%d images d\'effet). Efface le cache et augmente --frames.'
                  % (len(ims), b + 1, source), file=sys.stderr)
            b = len(ims) - 1
    else:
        b = min(len(ims) - 1, busy[-1] + 6)
    return ims[a:b + 1]


def original_frames(effect_id, out, centre=None):
    """The original's own frames, cropped to the box anything ever moves in.

    `--map-centre` has to travel: an effect anchored to the map centre and
    rendered without it is drawn around the wrong point, and the left panel then
    shows something the TI panels are not a version of.
    """
    from PIL import Image
    import numpy as np
    sh([PY, HERE / 'effect_anim.py', effect_id, '--render', out]
       + (['--map-centre', centre] if centre else []))
    ims = [Image.open(f).convert('RGB') for f in sorted(out.glob('f*.png'))]
    if not ims:
        sys.exit('E%03d: effect_anim rendered nothing' % effect_id)
    base = np.array(ims[0]).astype(int)
    box = None
    for im in ims:
        d = np.abs(np.array(im).astype(int) - base).sum(2) > 12
        if not d.any():
            continue
        ys, xs = np.where(d)
        b = [int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())]
        box = b if box is None else [min(box[0], b[0]), min(box[1], b[1]),
                                     max(box[2], b[2]), max(box[3], b[3])]
    if box is None:
        sys.exit('E%03d: nothing moves in the render' % effect_id)
    return [im.crop((box[0], box[1], box[2] + 1, box[3] + 1)) for im in ims]


def prim_bytes(prim, shape_table=None):
    """What a primitive WEIGHS. It is not zero just because it is not a bank.

    A drawn effect costs no archive, and saying only that on the sheet hides
    the thing it does cost: the shape table `effect_shape.py` writes, five
    bytes a frame, compiled into the program where space is tightest. Holy is
    385 bytes and Meteor 320, and a person weighing one effect against another
    is owed both numbers.
    """
    names = {2: 'holy', 3: 'meteor'}
    if shape_table:
        stem = 'ffpz_%s.bin' if prim in (126, 127) else 'ffsh_%s.bin'
        bin_ = CAMPAIGN / 'data' / (stem % shape_table)
        return bin_.stat().st_size if bin_.exists() else 0
    if prim not in names:
        return 0
    header = ROOT / ('games/fft/fx_shape_%s.h' % names[prim])
    if not header.exists():
        return 0
    m = re.search(r'#define FX_\w+_N (\d+)', header.read_text())
    return int(m.group(1)) * 5 if m else 0


def gate_peak(abil):
    """The frame cost, from the gate that decides it and not from a guess.

    `check_capacity_render.py` is what says whether an effect ships: the
    thirteen-actor board, the 68000, the 360,000 budget. The sheet carries its
    number so that the look and the price are judged on one artefact.
    """
    out = sh([PY, CAMPAIGN / 'check_capacity_render.py', '--case', 'battle-fx',
              '--fx-abil', hex(abil), '--combat-fx', '--fx-baked', '--fx-keep',
              '--measure-only'])
    m = re.search(r'ordinary peak (\d+)/(\d+)', out)
    return (m.group(1), m.group(2)) if m else None


def build_carrier(abil, work, extra=(), name='render'):
    """The battle-fx carrier, once: it does not depend on which bank is staged.

    `extra` carries the defines that make a VARIANT OF THE DRAWING rather than
    of the bank -- which way round a mass is read, say. A bank variant is
    filmed from one build because the bank is data; a drawing variant is not,
    because it is code.
    """
    binary = work / name
    # -DFFT_FX_BANKS IS NOT OPTIONAL HERE, AND LEAVING IT OUT DRAWS NOTHING.
    # `fx_baked.inc` compiles the bank blitter only under it; without it the
    # carrier resolves the index, opens the bank, runs the wash, dims the
    # board, moves the camera and prints the damage -- and never puts one
    # image of the effect on the screen. The sheet still comes out, three TI
    # panels of Gariland with nothing on them, which reads as "the bank is
    # broken" and is not. The chapter's own `fftbat` has always had it
    # (campaign/Makefile), and so does MOD_FX (tools/module.py); this carrier
    # lost it when the nine shipped effects became recorded programs and
    # nobody filmed a bank for a while. Found 2026-12-03 on Icewolf Bite.
    sh(['cc', '-std=gnu99', '-O1', '-w', '-DCAP_MENU', '-DCAP_FX_ABIL=%d' % abil,
        *extra, '-o', binary, '-DRT_DRAW_ROWS=100', '-DFFT_COMBAT_FX',
        '-DFFT_FX_KEEP', '-DFFT_FX_BAKED', '-DFFT_FX_BANKS',
        CAMPAIGN / 'check_capacity_render.c',
        ROOT / 'runtime/core/rt_core.c', ROOT / 'runtime/platform-sw/rt_sw.c'])
    return binary


def film(binary, work, tag, effect_id, abil, head, bank, global_, frames, prim=None, ticks=0,
         shape_table=None, trace=False, land=0):
    """One variant's battle frames.

    The chapter's own `data/` is symlinked in and the two files this variant
    owns are then REPLACED by real ones: its bank, and an `ffex` naming it. So
    nothing in the repository is touched and three variants are filmed from one
    build of the carrier.

    The carrier writes one PNG a frame when its destination carries a `%d`
    (check_capacity_render.c). It has to be run with subprocess directly:
    `check.run` stages any `.png` argument into a temporary file and eats the
    pattern, which is how a film was silently lost once already.
    """
    from PIL import Image
    sys.path.insert(0, str(CAMPAIGN))
    from check_flow import data_links                    # noqa: E402
    from check_core_boundaries import descriptor13       # noqa: E402

    data = work / ('data-' + tag)
    data.mkdir(exist_ok=True)
    data_links(data)
    name = 'ffe%03d' % effect_id
    # BOTH of these are symlinks into the chapter's own data/ after
    # `data_links`, and writing THROUGH one destroys the real file. The index
    # was clobbered down to a single entry that way, and the only reason it did
    # not break the build is that the Makefile regenerates it. Unlink first,
    # always, for every file this function replaces.
    for victim in (name + '.bin', 'ffex.bin'):
        (data / victim).unlink(missing_ok=True)
    if prim is None:
        (data / (name + '.bin')).write_bytes(bank.read_bytes())
        row = '%#05x:%s:%d%s:%d' % (abil, name, head, '*' if global_ else '', 0x80 | land if land else 0)
    else:
        # A NATIVE entry: no bank at all. The star rides on the head here too
        # -- `0x02c:@3:82*:64` -- and the two bytes after it are the wash's
        # length, which a bank would otherwise have given.
        # ...and its shape table, which now rides in `ffex` instead of being
        # compiled in. The chapter's own one is reused: the sheet must film
        # what the chapter ships, not a table made a different way.
        # A PROGRAM ENTRY CARRIES ITS PROGRAM, not a shape table: same slot in
        # the index line, different file, and the sheet has to film what the
        # chapter ships.
        stem = 'ffpz_%s.bin' if prim in (126, 127) else 'ffsh_%s.bin'
        table = CAMPAIGN / 'data' / (stem % (shape_table or
                                     {2: 'holy', 3: 'meteor'}.get(prim, '')))
        row = '%#05x:@%d:%d%s:%d%s' % (abil, prim, head, '*' if global_ else '', ticks,
                                       (':' + str(table)) if table.exists() else '')
    sh([PY, HERE / 'effect_index.py', data / 'ffex.bin', row])
    # The capacity board is the 13-actor worst case, as the gate measures it.
    dense = descriptor13((data / 'ffgd.bin').read_bytes(),
                         (data / 'ffgi.bin').read_bytes(), 13)
    (data / 'ffgd.bin').unlink()
    (data / 'ffgd.bin').write_bytes(dense)
    sh([TTBIN, '-89', 'dat', 'ffgd.bin', 'ffgd'], data)

    keys = work / 'none.keys'
    keys.write_text('0\n')
    shots = data / 'film'
    shots.mkdir(exist_ok=True)
    out = sh([binary, 2, frames, keys, shots / 'f%03d.png'], data)
    peak = re.search(r'peak (\d+)/(\d+)', out)
    # ...AND NOT THE ONE WHOSE NAME IS THE PATTERN. The carrier ends with
    # `sw_write_png(argv[4])`, which with a `%d` in the path writes a file
    # called `f%03d.png` holding the LAST screen of the run -- and `%` sorts
    # before `0`, so that last screen came back as the panel's FIRST frame.
    # Every TI panel ever filmed opened on its own ending, which is the stray
    # first image nobody could place.
    files = [f for f in sorted(shots.glob('f*.png')) if '%' not in f.name]
    if not files:
        sys.exit('the carrier filmed nothing for %s:\n%s' % (tag, out))
    ims = [Image.open(f).convert('RGB') for f in files]
    if trace:      # a carrier built with -DCAP_FX_TRACE: [(wash tick, bank image)] a frame
        shown = {int(m[0]): (int(m[1]), int(m[2])) for m in re.findall(r'fxshow (\d+) (\d+) (-?\d+)', out)}
        return ims, (peak.groups() if peak else None), [shown.get(i, (0, -1)) for i in range(len(ims))]
    return ims, (peak.groups() if peak else None)


def dim_window(ims):
    """The frames the picture is FAR FROM ITS RESTING BRIGHTNESS: the wash.

    One rule for both sides. A staged effect darkens the picture -- that is the
    whole point of the staged bit -- so the frames outside 60 % to 140 % of the
    opening brightness are the effect, on a PS1 film and on a TI film alike,
    and a camera move or an ability name is not.

    IN EITHER DIRECTION, and that word is the whole of it. The rule used to be
    the dim alone, and Holy's dome and Meteor's blast are the half of each one
    that goes BRIGHT: measured on the 300-frame film, the dim rule kept frames
    44 to 51 -- EIGHT images of a 256-image effect -- and that is what "the
    animation never reaches its end" was. It was never the GIF and never the
    browser.
    """
    lum = [sum(im.convert('L').resize((64, 48)).getdata()) / 3072.0 for im in ims]
    if not lum:
        return None
    rest = sum(lum[:5]) / 5.0
    off = [i for i, v in enumerate(lum) if v < rest * 0.6 or v > rest * 1.4]
    if not off:
        return None
    return max(0, off[0] - 3), min(len(ims) - 1, off[-1] + 3)


def active(ims):
    """The first and last frame that differ from the first: where it happens.

    The films have nothing to do with each other -- the original is the effect
    alone, the TI side is a whole battle carrier walking the action's timeline
    and looping -- so playing them at the same index compares a fireball against
    a wind-up. Each panel's own window is found and the four are mapped onto it.
    """
    import numpy as np
    base = np.array(ims[0]).astype(int)
    hot = [i for i, im in enumerate(ims)
           if (np.abs(np.array(im).astype(int) - base).sum(2) > 12).sum() > 8]
    return (hot[0], hot[-1]) if hot else (0, len(ims) - 1)


def pick(frames, a, b, n):
    """n indices between a and b, spaced by HOW MUCH THE PICTURE CHANGES.

    Spacing them evenly in TIME is what made the impact disappear. Meteor's
    window is 230 frames of which the blast is about ten: at one frame in four
    the blast got two of the fifty-eight, a fifth of a second on a four-second
    sheet, and it read as "l'impact manque". The build-up -- a camera climbing
    into an empty sky -- got the rest.

    So the frames are spent where the picture moves: the per-frame difference
    is accumulated and the samples are equally spaced along THAT. A slow pan
    is still shown, in fewer frames; a blast that changes everything between
    two frames gets as many as it needs. The last frame is always the last
    frame, which uniform decimation also used to drop.
    """
    import numpy as np
    span = list(range(a, min(b, len(frames) - 1) + 1))
    if n >= len(span):
        # STRETCHED TO THE STRIP, NOT HANDED BACK SHORT. `compose` indexes each
        # panel's picks with `min(i, len - 1)`, so a panel with fewer picks
        # than the strip has images FREEZES on its last frame for the rest of
        # the sheet -- the TI panel ran out after 70 of 240 images and held
        # still for ten seconds, which reads exactly as "elle hang a un moment
        # et elle ne boucle pas". Both panels start and end together.
        return [span[min(len(span) - 1, j * len(span) // max(1, n))] for j in range(n)]
    small = [np.asarray(frames[i].convert('L').resize((64, 48)), dtype=np.int16) for i in span]
    d = [0.0]
    for i in range(1, len(small)):
        d.append(d[-1] + float(np.abs(small[i] - small[i - 1]).mean()) + 0.35)
    total = d[-1] or 1.0
    # ...AND NEVER SKIP MORE THAN THE UNIFORM STEP. Equalising the change is
    # right for a blast and wrong for a slow pan: the pan contributes little
    # per frame, so it gets few images and each of them jumps. Capping the step
    # at the uniform one means the pan is at worst a uniform sampling of
    # itself, and the images the blast needs come out of the extra ones
    # MAX_GIF_FRAMES allows.
    cap = max(2, -(-len(span) // max(1, n - 1)))
    out, k = [], 0
    for j in range(n):
        want = total * j / (n - 1) if n > 1 else 0.0
        while k + 1 < len(d) and d[k + 1] <= want:
            k += 1
        # ...AND NEVER THE SAME FRAME TWICE. Equalising the CHANGE cannot go
        # below one source frame: when a single frame changes more than the
        # per-image budget `total / (n - 1)` -- which is exactly what the fast
        # part of a film does -- the walk above stands still, and the next
        # image then jumps two. Measured on Meteor's film, that happened NINE
        # times out of seventy, all of them during the fall: the sheet showed
        # 15, 27, 30, *0*, 26, *0*, 21 of change where the median was 9. Held
        # at one rate those zeroes are a stutter, and the stutter was in the
        # sheet, not in the original.
        if out:
            lo = out[-1] - span[0] + 1
            hi = out[-1] - span[0] + cap
            k = lo if k < lo else (hi if k > hi else k)
            if k >= len(span):
                k = len(span) - 1
        out.append(span[k])
    out[-1] = span[-1]
    return out


def ti_span(frames, ticks):
    """The TI panel's window is KNOWN, exactly as the PS1 panel's length is.

    The carrier films one picture per engine frame and the wash lasts `ticks`
    engine frames, so there is nothing to detect. Detecting it anyway is what
    hid Meteor's camera: during the climb the screen is sky and map, close to
    its resting brightness, so `dim_window` started the window AT THE BLAST and
    threw the whole pan away. Measured on the raw film the engine moves the map
    **46 rows** -- up over 14 frames, held for 10, back down over 19 -- and the
    sheet built from it showed **0**. Ten rounds of "Meteor has no scrolling"
    were a window, not an engine.

    The start is still read off the picture, because the carrier spends a few
    frames before the action: the first frame that differs from the first one
    at all. The LENGTH comes from the ticks.
    """
    # NOTHING IS DETECTED HERE ANY MORE. The carrier starts the action on its
    # first frame, so `frames[0]` is ALREADY inside the wind-up: comparing
    # against it put the window's start wherever the picture happened to
    # change next, and Meteor's sheet opened on a frame where the camera was
    # already in the sky and the rock had fallen. The action begins at frame 0
    # and the wash is `ticks` long; the pad covers the wind-up and the result.
    return (0, min(len(frames) - 1, ticks + 20))


def compose(panels, title, out, height, panel_w=336):
    """panels: [(frames, caption)] left to right, time-aligned on their windows.

    THE TI PANELS ARE SCALED BY A WHOLE NUMBER. A 160x100 screen fitted to an
    arbitrary panel lands on something like x1.19, and nearest-neighbour at a
    fractional factor makes some pixels one wide and their neighbours two -- the
    damage number in particular comes out looking furry, and the reviewer is
    then judging the resampling instead of the effect. 330x210 gives exactly x2.
    The original panel keeps a free scale: it is the reference, not the thing
    under judgement, and it is not pixel art of ours.
    """
    from PIL import Image, ImageDraw
    pad, gap, bar = 8, 8, 32
    # THE ORIGINAL IS THE REFERENCE, NOT THE SUBJECT, so it is the panel that
    # gives ground when the sheet has to be small: half resolution, 128x120 of
    # a 256x240 screen. The sheet is read on a phone, and at full size the two
    # panels came to 696 px and most of a megabyte. The TI panel keeps its
    # whole-number x2 -- it is the thing being judged and a fractional scale
    # makes its pixels furry.
    ref_w = panel_w // 2 - gap
    # A PANEL ALREADY TRIMMED IS NOT TRIMMED AGAIN. `battle_frames` hands back
    # the original's own window; running `dim_window` over it a second time
    # recomputes the resting brightness from frames that are ALREADY dark, so
    # the test fires on the wrong baseline and cuts again -- measured, 109
    # images of Holy's film came back out as 56, and that is the other half of
    # "l'animation ne va pas jusqu'au bout". A panel carries its own span or
    # asks for one.
    spans = [sp if sp else (dim_window(f) or active(f)) for f, _, sp in panels]
    n = min(MAX_GIF_FRAMES, max(b - a for a, b in spans) + 1)
    picks = [pick(f, a, b, n) for (f, _, _), (a, b) in zip(panels, spans)]

    def fit(im, ref):
        w, h = im.size
        box = ref_w if ref else panel_w
        if ref:
            im = im.resize((max(1, w // 2), max(1, h // 2)), Image.BILINEAR)
            w, h = im.size
        s = min(box / w, height / h)
        # EVERY panel takes a whole-number scale, the PS1 one included: it is a
        # 256x240 screen and shrinking it by 0.87 is what made the left panel
        # look smaller than the calculator's, which is precisely the comparison
        # the sheet exists to make. At 336x242 the TI fits at x2 and the PS1 at
        # x1, and the two are then honest about size.
        s = max(1, int(s))
        im = im.resize((max(1, int(w * s)), max(1, int(h * s))), Image.NEAREST)
        c = Image.new('RGB', (box, height), (20, 20, 24))
        c.paste(im, ((box - im.size[0]) // 2, (height - im.size[1]) // 2))
        return c

    W = pad * 2 + ref_w + panel_w * (len(panels) - 1) + gap * (len(panels) - 1)
    H = pad * 2 + height + bar
    out_frames = []
    for i in range(n):
        c = Image.new('RGB', (W, H), (38, 38, 44))
        d = ImageDraw.Draw(c)
        for k, (frames, caption, _sp) in enumerate(panels):
            j = picks[k][min(i, len(picks[k]) - 1)]
            x = pad + (0 if k == 0 else ref_w + gap + (k - 1) * (panel_w + gap))
            c.paste(fit(frames[j], k == 0), (x, pad))
            d.text((x, pad + height + 4), caption, fill=(225, 225, 225))
        d.text((pad, pad + height + 18), title, fill=(255, 210, 120))
        out_frames.append(c)
    # A SHEET THAT WILL NOT PLAY IS NOT A SHEET. Four of these at 1360x258 and
    # a hundred and ninety frames apiece came to 780 KB each, and a browser
    # decoding them together drops so many frames that the pace -- the thing
    # half the verdict is about -- cannot be judged. Cap the frames and quantise
    # to a small palette: the TI panels are four greys and the original is a
    # dozen, so nothing is lost and the file falls by about five to one.
    # The frames were chosen, not decimated, so nothing is dropped here. The
    # sheet is as long as the longer window really is: the PS1 film is one
    # libretro frame a picture at 59.5 fps and the carrier one picture an
    # engine frame at 30.
    real = max((b - a + 1) / (PS1_FPS if k == 0 else TI_FPS)
               for k, (a, b) in enumerate(spans))
    # ONE DURATION PER IMAGE, AND IT IS THE TIME THAT IMAGE REALLY COVERS.
    #
    # The images are chosen where the picture MOVES, so they are not equally
    # spaced in time: on Meteor's film the step between two of them ran from
    # one source frame to eighty-six. Held at a single rate, a step of 86 is a
    # second and a half of the battle crossed in 110 ms -- a jump -- and the
    # one-frame steps of the fall are the same 110 ms, which makes the fast
    # part read as a stutter while the slow part reads as a cut.
    #
    # So each image is held for as long as it stands for, taken from the
    # REFERENCE panel's clock (the original is what the pace is judged
    # against). The floor is 60 ms because a GIF counts in hundredths and
    # browsers turn anything under 20 ms into 100; the ceiling is 400 ms so a
    # still stretch cannot stall the sheet.
    ref = picks[0]
    gaps = [ref[j + 1] - ref[j] for j in range(len(ref) - 1)]
    raw = [g * 1000.0 / PS1_FPS for g in gaps]
    # A GIF CANNOT PLAY 59.5 fps, so say which it is giving up. Browsers turn
    # anything under 20 ms into 100 and nothing under ~50 plays evenly, so a
    # 7.85 s window sampled finely enough to be smooth -- a step of two source
    # frames -- wants 34 ms an image and cannot have it. Clamping each image to
    # a 60 ms floor on its own would stretch only the fast parts and leave the
    # slow ones alone, which distorts the very pacing the sheet is judged on.
    # So the WHOLE strip is stretched by one factor instead: every ratio is
    # preserved, the fastest image lands exactly on the floor, and the title
    # says by how much. Uniform slow motion, not a variable one.
    # Taken from the MEDIAN step, not the smallest: one image that happens to
    # stand for a single source frame would otherwise stretch the whole strip
    # by 3.6 and make a twenty-four second sheet. Capped at 2, so the handful
    # of images below the floor are the only uneven ones.
    _m = sorted(raw)[len(raw) // 2] if raw else 60.0
    # REAL TIME. Not 1.9, not 1.4: an effect is judged on its pace and any
    # stretch is a lie about it. The image count is chosen instead so that the
    # median step already clears the 60 ms floor -- 467 source frames over 120
    # images is 3.9 of them, 65 ms -- and only the handful of images below it
    # are held a little long.
    slow = 1.0
    ms = [max(60, min(400, int(round(v * slow)))) for v in raw]
    ms = [ms[0]] + ms if ms else int(round(1000.0 * real / max(1, len(out_frames))))
    if slow > 1.05:
        title = '%s   |   RALENTI x%.1f (le GIF ne tient pas 59,5 im/s)' % (title, slow)
    # THE FOUR GREYS ARE NOT NEGOTIABLE. Quantising the whole strip adaptively
    # lets the PS1 panel's colours win the palette and the calculator's greys get
    # mapped to the nearest of them -- the TI panel came out GREEN, which is the
    # one thing on this sheet that has to be exactly what the hardware shows. So
    # the palette is built with the four greys nailed to its first entries and
    # the rest fitted to the original's panel.
    # Read the greys off the picture rather than naming them: the renderer's
    # four are 216/152/88/24, not the 255/176/96/0 a reader would guess, and
    # guessing them put the green back.
    import numpy as np
    # THE PALETTE IS BUILT FROM THE WHOLE STRIP, not from one frame. Taken from
    # the middle frame alone it was sampled in the middle of Holy's white-out,
    # so the adaptive half had almost no dark entries and the original's night
    # panel came back flat grey. A column of five frames spread across the sheet
    # carries both ends of it.
    picks5 = [out_frames[i * (len(out_frames) - 1) // 4] for i in range(5)]
    sample = Image.new('RGB', (W, H * 5))
    for i, f in enumerate(picks5):
        sample.paste(f, (0, i * H))
    ti = np.array(picks5[1])[:, (ref_w + gap + pad):]
    # THE EIGHT NAILED ENTRIES ARE THE EIGHT MOST COMMON ONES, not the first
    # eight in RGB order. `np.unique` sorts, so the sheet's orange title text
    # came ahead of a grey and pushed it out of the nailed half -- at 128
    # colours the adaptive half caught it, at 32 it did not and Meteor's cloud
    # came back ORANGE. Same failure as the green panel the comment above
    # describes, one layer further in.
    # THE FOUR GREYS ARE NAILED BY VALUE, not sampled. Reading them off one
    # frame only works when all four are IN that frame: grey 152 was missing
    # from Meteor's sample, so it was never nailed and 13,440 pixels an image
    # came back BEIGE (192,157,137) once the adaptive half shrank to 32. The
    # renderer's four are 216/152/88/24 -- the comment above is right that they
    # are not the 255/176/96/0 a reader would guess, which is exactly why they
    # belong in the code and not in a sample. The rest of the nailed entries
    # are the panel's own most COMMON colours (np.unique sorts, so taking the
    # first eight let the orange title text push a grey out).
    keep = [(216, 216, 216), (152, 152, 152), (88, 88, 88), (24, 24, 24)]
    cols, counts = np.unique(ti.reshape(-1, 3), axis=0, return_counts=True)
    for i in np.argsort(-counts):
        c = tuple(int(v) for v in cols[i])
        if c not in keep:
            keep.append(c)
        if len(keep) >= 8:
            break
    ramp = [v for c in keep for v in c]
    adaptive = sample.quantize(colors=GIF_COLOURS - len(keep),
                               method=Image.MEDIANCUT).getpalette()[:3 * (GIF_COLOURS - len(keep))]
    pal = Image.new('P', (1, 1))
    pal.putpalette(ramp + adaptive)
    out_frames = [f.quantize(palette=pal, dither=Image.NONE) for f in out_frames]
    out_frames[0].save(out, save_all=True, append_images=out_frames[1:],
                       duration=ms, loop=0, optimize=True, disposal=1)
    if isinstance(ms, list):
        print('planche: %d images, %.2f s (fenetre reelle %.2f s), '
              'duree med %d ms min %d max %d'
              % (len(out_frames), sum(ms) / 1000.0, real,
                 sorted(ms)[len(ms) // 2], min(ms), max(ms)), file=sys.stderr)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('id', type=int, help='effect file number, e.g. 17 for E017')
    ap.add_argument('--abil', required=True, help='the ability it belongs to, e.g. 0x011')
    ap.add_argument('--name', default=None)
    ap.add_argument('--keep', default=None, help='the emitters kept, e.g. 0,1')
    ap.add_argument('--scale', default=None)
    ap.add_argument('--fit', default=None)
    ap.add_argument('--map-centre', dest='centre', default=None)
    ap.add_argument('--set', dest='skill_set', default=None,
                    help='stage it on the PS1 and film a REAL battle for the left '
                         'panel: the skill set, e.g. 0x0c for Time Magic')
    ap.add_argument('--index', type=int, default=None,
                    help='...and its place in that set (Haste is 0x0c 0)')
    ap.add_argument('--ps1-cache', type=Path, default=None,
                    help='where the staged battle is kept between runs')
    ap.add_argument('--global', dest='global_', action='store_true',
                    help='the original plays it once over the area, not per victim')
    ap.add_argument('--gain-share', type=float, default=0.5, metavar='F',
                    help='the "gain" variant gets this fraction of each pool '
                         'block, so it is the same container and the same '
                         'compression with fewer images in it')
    ap.add_argument('--halo', type=int, default=24, help='the contrast variant threshold')
    ap.add_argument('--factor', type=float, default=0.70, help='...and its core')
    ap.add_argument('--out', type=Path, default=ROOT / 'x/fx-review')
    ap.add_argument('--frames', type=int, default=150)
    ap.add_argument('--height', type=int, default=242)
    ap.add_argument('--variants', action='store_true',
                    help='also film the gain and contrast variants (4 panels)')
    ap.add_argument('--aim', default=None,
                    help='how the PS1 cursor picks its target; see effect_film_ps1.py')
    ap.add_argument('--speed', default=None, help="joue le lavage N fois plus vite")
    # A PRIMITIVE IS NOT A BANK, so it gets a sheet of its own: there is nothing
    # to export, nothing to weigh and no three variants to choose between. What
    # is still worth a person's eyes is the one question the panels answer --
    # does the drawn version read as the original beside it -- so the sheet is
    # the same two panels with the TI one filmed off an `@N` index entry.
    ap.add_argument('--prim', type=int, default=None,
                    help='un rendu natif (fx_play.inc FXN_*) au lieu d une banque')
    ap.add_argument('--bodies', action='store_true',
                    help="film la masse dans les deux sens -- corps gris fonce et corps gris clair -- "
                         "cote a cote sur la meme planche (primitive seulement)")
    ap.add_argument('--cycles', action='store_true',
                    help='mesure le pic de la frame avec check_capacity_render.py et le porte sur la planche')
    ap.add_argument('--ticks', type=int, default=0, help='la duree du lavage, avec --prim')
    ap.add_argument('--table', default=None,
                    help="le nom de la table de formes dans campaign/data (ffsh_<NOM>.bin) : "
                         "avec @4 (FXN_SHAPE) c'est elle qui porte l'effet")
    ap.add_argument('--head', type=int, default=82, help='la portee au-dessus des pieds')
    a = ap.parse_args()
    a.out.mkdir(parents=True, exist_ok=True)
    name = a.name or ('E%03d' % a.id)
    abil = int(a.abil, 0)

    common = []
    for flag, value in (('--keep', a.keep), ('--scale', a.scale),
                        ('--fit', a.fit), ('--map-centre', a.centre),
                        ('--speed', a.speed)):
        if value:
            common += [flag, value]

    # THE GAIN VARIANT USES A SHRUNKEN POOL, not `--ram`. `--ram N` is `--pool`
    # with a single block, and a single part is written as plain FFX4 -- so it
    # was being compared UNCOMPRESSED against a normal variant that ZX0s into
    # four parts, and Fire 2's "saving" came out 433 bytes BIGGER than the thing
    # it was meant to save against. Scaling every block of the real pool keeps
    # the same container and the same compression, and the only difference
    # between the two panels is then how many images survived.
    share = a.gain_share
    gain_pool = ','.join(str(max(600, int(int(b) * share))) for b in POOL.split(','))

    # TWO PANELS. Four of them made the sheet 1360 px wide and 780 KB, and the
    # three TI variants of a well-chosen trim differ by a few hundred bytes and
    # almost nothing to look at -- the one question worth a person's attention
    # is whether what would SHIP reads beside the original. `--variants` brings
    # the other two back when there is a real choice to put.
    variants = [('normale', common + ['--pool', POOL])]
    if a.prim is not None:
        variants = [('native', [])]
    elif a.variants:
        variants += [
            ('gain', common + ['--pool', gain_pool]),
            ('contraste', common + ['--halo', str(a.halo), '--factor', str(a.factor),
                                    '--pool', POOL]),
        ]

    with tempfile.TemporaryDirectory(prefix='fft-review-') as tmp:
        work = Path(tmp)
        if a.skill_set is not None and a.index is not None:
            cache = a.ps1_cache or (a.out / ('ps1-e%03d' % a.id))
            ps1 = battle_frames(a.skill_set, a.index, cache, aim=a.aim,
                                source=source_frames(a.id))
            panels = [(ps1, 'ORIGINAL  PS1, vraie bataille', (0, len(ps1) - 1))]
        else:
            orig = original_frames(a.id, work / 'orig', a.centre)
            panels = [(orig, 'ORIGINAL  (quads sur noir -- PAS une echelle)',
                       (0, len(orig) - 1))]
        binary = build_carrier(abil, work)
        # THE TWO READINGS OF A MASS, filmed together. Our sky is white and the
        # original's is black, so the body of a mass is one of the two middle
        # greys and which one is a judgement, not a measurement. Both, then.
        bodies = [('', binary)]
        if a.bodies and a.prim is not None:
            bodies = [('corps fonce', binary),
                      ('corps clair', build_carrier(abil, work, ['-DFX_FIRE_BODY=RS_LIGHT'],
                                                    'render-light'))]
        gate = gate_peak(abil) if a.cycles else None
        rows, peak, heads = [], None, []
        for tag, extra in variants:
            if a.prim is not None:
                heads.append(a.head)
                for label, bin_ in bodies:
                    shots, p = film(bin_, work, tag + label, a.id, abil, a.head, None,
                                    a.global_, a.frames, prim=a.prim, ticks=a.ticks,
                                    shape_table=a.table)
                    peak = peak or p
                    panels.append((shots, 'TI %s  0 o + %d o de table   %d ticks   @%d'
                                   % (label or tag, prim_bytes(a.prim, a.table), a.ticks, a.prim),
                                   ti_span(shots, a.ticks)))
                rows.append((tag, 0, 0, 0.0, ['@%d' % a.prim, '%d ticks' % a.ticks]))
                continue
            bank, size, images, ticks, head = export(a.id, work / ('%s.bin' % tag), extra)
            fps = 30.0 * images / ticks if ticks else 0.0
            heads.append(head)
            shots, p = film(binary, work, tag, a.id, abil, head, bank, a.global_, a.frames)
            peak = peak or p
            panels.append((shots, 'TI %-9s  %4.1f Ko   %4.1f fps   %d img'
                           % (tag, size / 1024.0, fps, images), None))
            rows.append((tag, size, images, fps, extra))
        # AN EFFECT TALLER THAN THE CAMERA CANNOT BE JUDGED FROM THE PANELS.
        # `cam_target` frames `head + FXB_CAM_PAD` on a hundred-row screen, so
        # past CAM_REACH it points at sky and the TI panels come back empty --
        # which reads as "the effect is invisible" when the truth is "the
        # framing is impossible". Meteor (167 px) and Holy (128) both wasted a
        # look that way. Say it on the sheet instead.
        tall = max(heads) if heads else 0
        if a.prim is not None:
            tall = 0                    # a primitive IS the answer to that warning
        title = '%s   E%03d / %s   |   %s%s%s' % (
            name, a.id, a.abil,
            ('PRIMITIVE, 0 o d archive + %d o de table' % prim_bytes(a.prim, a.table))
            if a.prim is not None else 'viser < 10 Ko',
            '   |   pic %s / %s cycles' % (gate or peak) if (gate or peak) else '',
            '   |   !! %d px AU-DESSUS DES PIEDS, la camera en atteint %d :'
            ' cadrage impossible, cet effet veut une primitive'
            % (tall, CAM_REACH) if tall > CAM_REACH else '')
        gif = compose(panels, title, a.out / ('review-e%03d.gif' % a.id), a.height)
    tall = max(heads) if heads else 0

    print(gif)
    for tag, size, images, fps, extra in rows:
        print('  %-10s %6d o  %5.1f Ko  %4.1f fps  %2d images   effect_export.py %d %s'
              % (tag, size, size / 1024.0, fps, images, a.id, ' '.join(extra)))
    if tall > CAM_REACH:
        print('  !! %d px au-dessus des pieds contre %d atteints par la camera :'
              ' le cadrage est impossible, pas la banque' % (tall, CAM_REACH))
    print('  epingle : ti-view --decision %s' % gif)
    print('  verdict : la commande retenue -> campaign/Makefile + campaign/EFFECT_CHOICES.md')
    return 0


if __name__ == '__main__':
    sys.exit(main())
