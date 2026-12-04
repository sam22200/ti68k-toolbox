---
name: ti-3ds
description: Drive the ti3ds TI-89 Titanium emulator on the user's New 3DS (or in Azahar on this PC) from Claude - push a build (core + chapter files, archived or not, groups) or a state, load/save states, change the display/key configuration, press keys, run a program, take screenshots/GIFs, read RAM, tilog and FFT's battle over Wi-Fi. Use whenever the user wants something on the 3DS (QA on the console, "envoie le build sur la 3DS", "charge le state X", "capture la 3DS"), or to build/run/debug the 3DS emulator itself (tools/ti3ds).
---

# ti-3ds: the 3DS emulator, from the PC

The console runs `tools/ti3ds` (TiEmu 3.04's core, the same as the PC's TiEmu) and serves an HTTP
API on port 8089. `tools/bin/ti-3ds` wraps it; `TI_TARGET=3ds` makes `ti-mem` and
`games/fft/tools/fftmem.py` read the console instead of TiEmu. Details, API table, controls:
`tools/ti3ds/README.md`.

## Target

- `TI3DS_HOST` = the console's address shown on its bottom screen (`192.168.x.y:8089`); default
  `127.0.0.1:8089` = Azahar on this PC. `TI3DS_TOKEN` if the console's config sets `token`.
- Azahar (the dev target, never the user's display): `tools/ti3ds/azahar.sh restart` (Xvfb `:97`,
  private home in `tools/azahar/home`, CPU 300 % = New 3DS clock), `shot F.png` for the whole
  window (both screens), `sd` for the SD folder. Rebuild first with `tools/ti3ds/build-3ds.sh`.

## The QA loop

```sh
ti-3ds status                                   # alive? speed_pct, fps, state, link
ti-3ds push core.89g chapter-01.89g --run 'fftstory()'   # build -> builds/<branch>-<commit>/
ti-3ds state save before-boss; ti-3ds state load before-boss
ti-3ds keys 'DOWN DOWN ENTER'; ti-3ds type 'fftbat(261)'; ti-3ds wait
TI_TARGET=3ds ti-mem log                        # tilog from the console's RAM
TI_TARGET=3ds python3 games/fft/tools/fftmem.py battle
ti-3ds shot                                     # tools/ti3ds/shots/ (ti-view shows it)
ti-3ds gif out.gif 10 15
ti-3ds config scale=1 filter=2 palette=0        # display; map_a=2ND ... for the pad
```

- **push is fast by default**: the PC host (`tools/ti3ds/build/ti3ds-pc`) installs the files
  from a base state at host speed (default base `hw3`: TiEmu's state with HW3Patch, imported),
  caching each step in `tools/ti3ds/build/cache`, then the console loads the resulting
  `state.t3s`. A core already pushed costs nothing; core + chapter the first time ~12 s.
  `--direct` sends through the console's own link instead (`--accurate`: at calculator speed);
  `--archive yes|no` forces the attribute; `--base NAME|file.t3s|file.sav` another start.
- Text vs keys in `keys`: words in capitals that are key names tap (`HOME CLEAR ENTER F1 2ND
  DIAMOND SHIFT ALPHA ESC APPS MODE CATALOG UP...`), anything else is typed; `wait:N` frames.
- `/script` takes ti-play key scripts, played per emulated frame (closed loop, unlike xdotool).

## Checks before claiming it works

1. `make -C tools/ti3ds test` (PC host: boot determinism, link into the VAT, states, API).
2. A changed core path: compare `ti3ds-pc IMG --load S.t3s --frames N --hash` before/after (same
   `cycles` and `ram` = same timeline). The calculator clock is the emulated time, so replays
   are deterministic (`TI3DS_CLOCK=<unix s>` fixes its start).
3. `tools/ti3ds/build-3ds.sh` then Azahar: `ti-3ds status` must show `speed_pct` ~100 and fps
   ~60; one `azahar.sh shot` for a UI change.
4. The real console last, by the user (speed is only known there).

## Pitfalls

- Azahar's HLE sockets make every socket call cost about a frame: the 3DS host keeps them in a
  network thread (`http_start_thread`) and only runs requests between frames
  (`http_service`). Never call socket functions from the frame loop.
- Azahar ignores `osSetSpeedupEnable` (`ConfigureNew3DSCPU` unimplemented): keep its clock at
  300 % or the app looks 3x too slow.
- `pkill -f AppRun.wrapped` matches the shell running it: `azahar.sh stop` kills by `pgrep -x`.
- States are T3S1 and need the same calculator image as their maker; TiEmu `.sav` files import
  on the PC host only (raw x86-64 structs).
- UAE prints its banner on stdout: parse `ti3ds-pc` output by line prefix (`lcd`, `sent`).
- The 3DS framebuffers are rotated (240-pixel columns); the bottom font is libctru's console
  font (CP437: `glyph()` maps the accents used).
