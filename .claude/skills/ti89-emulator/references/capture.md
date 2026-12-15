# Capturing the LCD: GIFs, reels and films of the TI binary

## Capture pitfalls

- **Verify the captured game and LCD**: a running TiEmu process can be at HOME,
  and ENTER alone does not guarantee gameplay. On a requested relaunch use
  `ti-run` with all data files. `ti-gif` grabs the LCD 1:1 and never resamples
  (see the capture note below). Custom skins need their own rectangle. Review a
  few GIF frames and observe the endpoint before reporting a winning replay;
  timing can drift.
- **Unexplained dark periods in `ti-gif` captures** (Minish, Titanium): the light-grey
  scenery shows dark for ~0.3 s about twice per 14 s, at different moments each run,
  including idle frames; `ti-cycles` screens of the same states are normal. Not resolved.

## The LCD is grabbed 1:1, never scaled (verified, 2026-12-01)

**TiEmu draws the calculator's 160x100 LCD at 1:1 in the window it opens** (half
its skin bitmap: 220x492 on the Titanium, the LCD at 31,47). So the screen is
taken as it is, and `ti-gif` applies no scale filter at all.

What this replaced was a real bug, and it is worth knowing why. `ti-gif` used to
grab **the skin's glass rectangle**, scaled to the window -- 63..379 of 440 maps
to 159 screen pixels -- and stretch 159 to 160 with `scale=...:flags=neighbor`.
A nearest-neighbour scaler cannot invent a column: it duplicates one, at x=80,
and shifts the whole right half of the picture by a pixel. **9.5 % of the frame
came out wrong, and the seam fell exactly in the middle of the screen**, which is
where a game keeps its action: 22 % of the pixels around FFT's units. Flat
background tolerated it; sprites came out mangled, which read as "blurry" even
though every pixel was still one of the four greys.

**TiEmu lays its skin out once, at startup.** Resizing the window afterwards
(`xdotool windowsize`) does NOT rescale the LCD -- it keeps drawing at the old
scale and the window just clips or pads it, so the capture is wrong AND the
emulator stays that way until `ti-emu restart`. Never resize it to capture.
`ti-gif` probes the rectangle before recording (the four commonest colours of the
area must cover the block) and refuses rather than film a rescaled LCD.

**The four levels TiEmu renders** on the ti89t skin are `CFE0CC 98A89B 62706B
2C393A`, i.e. gray 217 162 107 53 after ffmpeg's `format=gray`; threshold at the
midpoints 80/135/190. Measured at 60 fps over 180 frames, the window never tears
and never beats: a single grab is a complete, consistent TiEmu frame, so no
temporal filter (`tmedian`, `tmix`) is needed or wanted.

**There is no ffmpeg inside the TiEmu image**, and TiEmu has no recorder: the
host's ffmpeg with `x11grab` is the capture path.

## Cutting several captures into one reel (verified, 2026-11-26)

`ti-gif` records one continuous take. A presentation reel is several takes cut
together, and the obvious way to do it is wrong:

**PIL drops frames that repeat.** `Image.save(save_all=True)` silently skips a
frame identical to the one before it, with `optimize=False` too -- 959 frames
written, 553 in the file. The GIF still plays, but every still moment runs short:
a title screen or a held line of dialogue flicks past. Count what you wrote
(`sum(1 for _ in ImageSequence.Iterator(im))`) before trusting the file.

Use ffmpeg, which keeps the cadence:

```sh
# frames as %04d.png, snapped to the four greys first
ffmpeg -y -framerate 15 -i reel/%04d.png -vf palettegen=max_colors=5 pal.png
ffmpeg -y -framerate 15 -i reel/%04d.png -i pal.png \
       -lavfi paletteuse=dither=none -loop 0 reel.gif
```

Measured: 959 frames, 63.9 s, 354 KB at 160x100. `dither=none` keeps the LCD's
own greys instead of inventing texture.

**`max_colors=5`, not 4** (verified, 2026-12-01): `palettegen` reserves its last
slot for transparency (`reserve_transparent=1` by default), so `max_colors=4`
leaves **three** colours and merges the two greys into one -- 0, 114, 255 instead
of 0, 85, 170, 255. It fails quietly: the GIF plays, the mid-greys are simply
gone. And writing a GIF with no explicit palette at all is worse, because
ffmpeg's default palette has neither 85 nor 170 and dithers them into a dozen
levels. Count the levels of a finished GIF before shipping it.

## A film of the TI binary without the emulator (verified, FFT, 2026-12-01)

**`--png` is a pattern, and ONE run writes the whole film.** `ti-cycles` calls
`snprintf(name, ..., png_pattern, shots++)` at every `BENCH_SHOT`, so
`--frames 300 --png 'out/s%03d.png'` leaves 301 PNGs behind in a single
invocation -- **3.3 s for 300 frames of an FFT effect** (measured 2026-12-01),
against one process launch per frame, which is how this was first done. Module
zone, archived banks and all, deterministic, so the frames diff between builds,
and it costs seconds where driving TiEmu's menus to the same moment costs
minutes.

The frames are the whole 240x128 TI framebuffer; a game drawing 160x100 in its
corner leaves the rest white, so crop before assembling. Assemble with ffmpeg
and a four-colour palette (`palettegen=max_colors=5`, `paletteuse=dither=none`),
never with PIL, which drops frames identical to the one before (see the reel
note above).

**And a check carrier can be a runnable demo.** A program built with `-DRT_CYCLES`
cannot touch the I/O ports, but the same source without it is an ordinary TI
program: FFT's capacity carrier, built without the bench flag and with
`-DBENCH_VALUE(x)=`, plays its battle scenario in TiEmu with the real grayscale
driver and loops the action -- which is how an effect was captured with `ti-gif`
after driving the game's own menus failed to reach one. It needs every data file
the carrier opens, including the ones the check script generates into a temp
directory; group them all and send the group, and the program alone afterwards,
since a program is unarchived and can be overwritten while an archived bank
cannot.

**Add `-DRT_GRAY_COPY_PRESENT`** when the carrier draws fewer rows than the
screen (`-DRT_DRAW_ROWS=100`): the compact-plane path is only compiled for the
real TI runtime, so `-DRT_CYCLES` never reaches it and the demo build stops at
`#error Compact planes require RT_GRAY_COPY_PRESENT`. **Check that the `.89z`
was actually written** before sending it: a failed build leaves the previous
binary sitting there and the next capture silently films the wrong effect.
(ld-tigcc cuts the `-o` path at its first dot, so `../x/name` or a path under
`.claude/worktrees` landed elsewhere; `ti-cc` links such paths in a dot-free
temporary folder since 2026-12-04.)
