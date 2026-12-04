# ti3ds: a TI-89 Titanium emulator for the New 3DS, driven from the PC

FFT 68k QA on a New 3DS XL: TiEmu 3.04's core on the console, the LCD on the top screen, a
touch keyboard and menus on the bottom one, and an HTTP control API on the Wi-Fi so Claude (or
`tools/bin/ti-3ds`) pushes builds, states and configuration and reads RAM, logs and screens.
Plan and decisions: [ROADMAP.md](ROADMAP.md).

## Layout

| Path | What |
|---|---|
| `fetch-core.sh` | fetches Ubuntu 22.04's `tiemu 3.04~git20110801` source (the PC's TiEmu) into `upstream/` (local, GPL-2) and applies `patches/` |
| `patches/` | two speed patches, same emulated timeline (checked: equal cycles and RAM hashes): a stopped CPU jumps to the next hardware tick; Titanium RAM/Flash reads skip the memory dispatch |
| `shim/` | the GLib and TiLP pieces the core names (no GLib on the 3DS); the core's clock reads become the emulated time |
| `src/emu.c` | drives the core like TiEmu's GUI: cycle budget, 50 ms LCD hook, grey planes blended as `screen.c` |
| `src/link.c` | TiEmu's `dbus.c` replaced: sends `.89z/.89y/.89g` through the emulated link port, speaking libticalcs' protocol (RTS/ACK/CTS/XDP/EOT; archived = type 0x27) |
| `src/state.c` | T3S1 states, portable little-endian (TiEmu's `.sav` is a raw x86-64 struct dump); the PC host imports TiEmu `.sav` files |
| `src/session.c` | timed key/text queue, frame stepping, PNG, `ti3ds.cfg`, named states |
| `src/http.c`, `src/api.c` | the HTTP server (a network thread on the 3DS) and the control API |
| `src/host_pc.c` | PC host: headless runs, state preparation, `--serve` |
| `src/host_3ds.c` | 3DS host: screens, pad, touch, menus |
| `test/check_pc.py` | `make test` |
| `azahar.sh` | the 3DS build in Azahar on Xvfb `:97` (start, stop, restart, shot, sd) |

## Build and test

```sh
./fetch-core.sh          # once (Docker ubuntu:22.04)
make && make test        # PC host build/ti3ds-pc and its checks (needs the local Titanium image)
./build-3ds.sh           # build/3ds/ti3ds.3dsx (Docker devkitpro/devkitarm)
./azahar.sh restart      # run it in Azahar (tools/azahar, local); API on 127.0.0.1:8089
```

`make test`: boot determinism, state round trip, TiEmu `.sav` import, `/status`, `/screen.png`,
`/config`, `/fs`, link sends (RAM and archived) found in the VAT by `ti-mem` over HTTP, state
load restoring the RAM.

**Azahar** (2127.1 AppImage extracted in `tools/azahar/squashfs-root`, private home
`tools/azahar/home`, SD card `home/data/azahar-emu/sdmc`) does not emulate the New 3DS clock
boost (`ConfigureNew3DSCPU` unimplemented): its CPU clock is set to 300 % (268 → 804 MHz) to
approximate the console. Its keyboard: A=`a` B=`s` X=`z` Y=`x` L=`q` R=`w` ZL=`1` ZR=`2`
START=`m` SELECT=`n` D-pad=`t g f h` circle pad=arrows C-stick=`i k j l`; the mouse is the stylus.

## On the console

Luma3DS + Homebrew Launcher: copy `build/3ds/ti3ds.3dsx` to `sdmc:/3ds/`, start it. Without a
calculator image the bottom screen shows the console's address; from the PC:

```sh
export TI3DS_HOST=192.168.1.42:8089        # the address on the bottom screen
ti-3ds image tools/tiemu/89t/.tiemu/images/TI89Titanium_OS.img
ti-3ds push games/fft/campaign/x/packages/fft-core.89g games/fft/campaign/x/packages/chapter-01.89g --run 'fftstory()'
```

Files live in `sdmc:/ti89/`: the image, `ti3ds.cfg`, `states/`, `shots/`, `builds/<version>/`
(each push: its files and `state.t3s`, loadable from the Files tab).

## Controls

| 3DS | TI-89 / emulator |
|---|---|
| D-pad, circle pad | arrows |
| A / B / X / Y | [2nd] (FFT: confirm) / [shift] (FFT: cancel) / [◆] / [alpha] |
| L / ZL / ZR / R | F1 / F2 / F4 / F5 |
| START / SELECT | CATALOG / MODE |
| C-stick up / down | screenshot (`shots/`) / quick save (state `quick`) |
| C-stick left / right | scale (x2, x2.4, full) / filter (sharp pixels, smoothed, sharp-bilinear) |
| touch | tabs Keyboard (every TI key), Commands (save/load, shot, pause, speed x1/x2/x4, reset, HOME, quit), Files (states and builds: load or send, archived or not), Options |

The pad mapping is in the configuration (`map_a=2ND`, `map_l=F1`... any key name). Options:
`scale` 0-2, `filter` 0-2 (2 = sharp-bilinear: integer prescale then bilinear, the
anti-aliasing that keeps pixels even), `palette` 0-2 (TiEmu's LCD green, grey, high contrast),
`ghost` (LCD persistence), `show_fps`, `resume` (state `last` saved on exit and loaded at start),
`hw_protect`, `port` (8089), `token` (then every request needs `X-TI3DS-Token`).

## Control API

| Verb | Path | Does |
|---|---|---|
| GET | `/status` | calculator, frames, emulated seconds, speed, LCD hash, grey levels, state, link progress; 3DS: fps, speed %, IP, battery |
| GET / POST | `/mem?addr=&len=` | read RAM or Flash / write RAM (`ti-mem`, `fftmem.py` with `TI_TARGET=3ds`) |
| GET | `/screen.png?scale=N`, `/screen.raw` | the LCD in greys; raw = level count + 160x100 levels |
| POST | `/send?archive=keep\|yes\|no&mode=fast\|accurate[&file=builds/...]` | a TI file in the body (or on the SD) through the link |
| POST | `/state/save?name=`, `/state/load?name=\|file=` (or a body) | T3S1 states |
| POST | `/state/import-tiemu` | PC host: a TiEmu `.sav` in the body |
| POST | `/keys`, `/type`, `/script`, `/run?prog=&args=`, `/hold?key=&down=`, `/wait` | input (key names tap, other words type; ti-play scripts frame by frame) |
| POST | `/pause`, `/resume`, `/speed?x=`, `/frames?n=`, `/reset`, `/shot` | machine control, a PNG into `shots/` |
| GET / PUT | `/config` | `key=value` lines in, JSON out |
| GET / PUT / DELETE | `/fs/<path>` | the data folder (a directory GET lists it) |

## Speed

- PC host (i7-12700H): 8.6x real time booting AMS, 22x in an FFT Gariland auto-battle (after the
  patches: -26 % and -38 % time, identical results).
- Azahar at 804 MHz-equivalent: 60 fps, 100 % speed in the Gariland battle, menus and auto-battle.
  The real console is not measured yet: the speed % on the bottom screen and in `/status` is
  the number to read first on it.
- Pushing FFT core + chapter 1: the PC prepares the state (core 8.7 s, chapter 2.6 s, then cached)
  and the console loads it: 1.6 s cached, 12 s the first time (TiEmu: 71 s through its link).

## Limits

Calculator to PC transfers (TI-initiated sends) are not implemented. TiEmu `.sav` import is PC
only; states are portable between the PC host and the 3DS when made from the same image. The
audio mailbox of the "Mode Enhanced" note is not started.

## Licence

TiEmu's core is GPL-2; it is fetched, not stored here. The sources in this folder link with it
and are distributed under the same licence.
