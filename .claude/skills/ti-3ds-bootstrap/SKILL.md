---
name: ti-3ds-bootstrap
description: Onboard, bootstrap and monitor the user's real New 3DS running the ti3ds TI-89 Titanium emulator from Claude - install or update the app over the console's FTP (ftpd), pair it in advance without the on-screen code, push the FFT 68k build and launch it, then watch speed, fps, the battle and bug reports live. Use when the user wants the 3DS set up or updated ("installe l'émulateur sur ma 3DS", "ma 3DS est dispo en FTP", "mets à jour ti3ds sur la console"), when they say the app is launched, or to keep an eye on a QA session on the console. Day-to-day commands (keys, states, shots, bugs) are in the ti-3ds skill.
---

# ti-3ds-bootstrap: the real 3DS, from nothing to a monitored FFT session

The console runs `tools/ti3ds` (`build/3ds/ti3ds.3dsx`); everything is driven by `tools/bin/ti-3ds`.
Details and API: `tools/ti3ds/README.md`; daily driving: the `ti-3ds` skill.

**Game development on the PC stays on TiEmu with the fast link** (`ti-run`, `ti-emu`,
`TI_LINK=fast`, the default). The console is for QA and for work on the 3DS emulator itself.

## 1. Bootstrap (first time, or to update the app)

Needs: the console on the LAN with **ftpd** running (Homebrew Launcher > ftpd; the user gives its
address, e.g. `192.168.1.136:5000`, anonymous). ti3ds must be **closed**: it rewrites
`ti3ds.cfg` on exit.

```sh
tools/ti3ds/build-3ds.sh                       # build/3ds/ti3ds.3dsx (Docker devkitarm)
ti-3ds install 192.168.1.136:5000 --wait       # then: quit ftpd, Homebrew Launcher > ti3ds
```

`install` uploads `/3ds/ti3ds.3dsx`, `/ti89/TI89Titanium_OS.img` (skipped when the same size is
there) and merges into `/ti89/ti3ds.cfg` the pairing: token (kept if the console already has one),
gateway `http://<this PC>:8790`, `pc_name`, `pair_prompted=1`. Each file is read back and compared.
Then `~/.config/ti3ds/pairing.json` targets `<console>:8089`, so no 4-digit code is needed.
`--wait` polls until the app answers and prints its fps and speed.

Before writing, list what is there (`curl -s ftp://IP:5000/` and `/3ds/`, `/ti89/`): `install`
creates or replaces only those three files. Check binary downloads with `curl -o FILE`, never
through stdout: the shell's output filter mangles binary data (a false "differs").

Azahar instead of the console: `TI3DS_HOST=127.0.0.1:8089` on every command (one pairing file).

Updates after the first install, without ftpd: `ti-3ds update` (the running app writes its
new `.3dsx`), then the user relaunches ti3ds.

## 2. FFT on the console

```sh
ti-3ds status                                   # alive, paired, fps, speed_pct
P=<main checkout>/games/fft/campaign/x/packages # make -C games/fft/campaign packages
ti-3ds push $P/fft-core.89g $P/chapter-01.89g --name fft-main --run 'fftstory()'
```

The PC host installs the files from the HW3Patch base state (cached), the console loads the
state: 17.5 s the first time on the real console (2026-12-03).

## 3. Monitor

```sh
ti-3ds monitor --fft                # one line every 2 s: program, fps, speed %, frames, LCD hash,
                                    # reports waiting, battery, link; --fft adds fftmem's battle line
ti-3ds log -f                       # the emulator's journal
TI_TARGET=3ds python3 games/fft/tools/fftmem.py watch    # turns, moves, HP, KOs as they happen
ti-3ds shot /path/x.png --scale 2   # the LCD read from RAM (not a photo of the screen)
ti-3ds gateway --start-whisper      # receive bug reports and voice notes (keep it running)
```

`monitor --once` for a single sample; in a loop, call it per sample rather than piping a
running monitor through `cut`/`head` (they buffer until the end).

## Measured on the real New 3DS XL (2026-12-03)

- `cpu_x` 3.0 (804 MHz boost on). FFT opening and battle: 57.8 fps, 100 %, `emu_ms` ~10 of
  16.7, at any scale/filter (emulation on core 2, LTO). Base state in battle reloads in 0.64 s.
- Every button checked on the console by a recording: A/B/X/Y = 2ND/SHIFT/DIAMOND/ALPHA,
  L/ZL/ZR/R = F1/F2/F4/F5, START/SELECT = CATALOG/MODE, D-pad = arrows, touch keys; circle
  pad up/down/left/right = bug report, shot, scale, anti-aliasing.
- Below 100 % means the 68000 runs slower than the calculator: compare `emu_ms` with 16.7.

## Controls to tell the user

| 3DS | TI-89 / emulator |
|---|---|
| D-pad | arrows (the circle pad holds the shortcuts) |
| A / B / X / Y | [2nd] confirm / [shift] cancel / [◆] / [alpha] |
| L / ZL / ZR / R | F1 / F2 / F4 / F5 (FFT: L/R turn the camera, ZL/ZR next unit) |
| START / SELECT | CATALOG / MODE |
| Circle pad up | bug report (stops a timeline being recorded) |
| Circle pad down | screenshot to `sdmc:/ti89/shots/` |
| Circle pad left | scale: x2, x2.4, full screen |
| Circle pad right | anti-aliasing on/off |
| Touch | Keyboard (every TI key), Commands (Correctifs = the bug-fix verification menu), Files, Options (palette "TI 4 gris" = the greenish true greys, the default; filter; pairing; bugs) |

## Pitfalls

- Test a button mapping on the console from a recording: `ti-3ds bug start`, the user presses,
  `ti-3ds bug stop`, decode `inputs.log` (`K <tikey> 1` lines, names from `keydefs.h`).
  Circle pad up stops a recording: tell the user to avoid it during such a test.
- Repeated tests: `ti-3ds state save base` at the test point, `state load base` between tries.

- The app is not launched remotely: the user starts it (Homebrew Launcher). Ask, then poll
  `ti-3ds status` once they confirm (or `install --wait`).
- ftpd and ti3ds cannot run together: bootstrap first, then launch.
- The pairing file holds one host: `install` repoints it; Azahar needs `TI3DS_HOST`.
- An old `/ti89/ti3ds.cfg` with a different token: `install` keeps the console's token and
  rewrites `pairing.json` with it.
