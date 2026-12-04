# ti3ds — TI-89 Titanium emulator for the New 3DS, driven from the PC

Goal: FFT QA on a New 3DS XL instead of TiEmu on the PC, with Claude driving the
console from the PC (push builds, files, configuration, states; read RAM, logs, screens).
Status (2026-12-03): M0-M6 built and checked on the PC and in Azahar (New 3DS clock
approximated); FFT 68k plays there at full speed. Not yet run on the real console. Usage:
[README.md](README.md).

## Decisions

| Topic | Decision | Why |
|---|---|---|
| Core | TiEmu's core (GPL-2), the very source of the PC's TiEmu (Ubuntu 22.04 package), compiled as is behind GLib/TiLP shims, two speed patches | runs AMS 3.10 + HW3Patch + grey already; n-89 (GTK-free TiEmu core on the Nspire) proved it on ARM. No 3DS TI-89 emulator exists (searched 2026-12-03) |
| Model | TI-89 **Titanium** first; HW2 later if ever | FFT is Titanium + HW3Patch only |
| Hosts | one core, two hosts: **PC headless** (Linux) and **3DS** (devkitARM, libctru, citro3d) | tests without UI first; the PC host prepares states and serves the same API |
| Dev console | Azahar first, real New 3DS last | Azahar does not reproduce the 3DS CPU speed: performance is measured on the console only |
| Transport | **HTTP/1.1** server inside the emulator, LAN only, shared token header | `curl`-able, carries commands as well as files; HTTPS adds TLS cost for nothing on a home LAN |
| Link | `fast` (default) / `accurate`, as `TI_LINK` on the PC | same 68000 code, the timeout checked every 4096 instructions |
| Fast push | the PC host sends the files unthrottled, saves the state, uploads only the delta against the base state (the 4 MB ROM is already on the SD) | a 981 KB core + chapter took 68 s through the emulated link |
| Audio | postponed (design: `FFT68k_3DS_Mode_Enhanced_Audio.pdf`, mailbox) | user's call |

## Control API (served by both hosts)

Every request carries `X-TI3DS-Token`. Reads never change the calculator; writes answer
once the change is done (a transfer: once the last variable is in the VAT).

| Verb | Path | Does |
|---|---|---|
| GET | `/status` | model, AMS, loaded build and state, running/paused, fps, emulated speed %, SD free, battery |
| GET | `/mem?addr=A&len=N` | raw bytes, RAM or Flash (what `ti-mem` and `fftmem.py` read) |
| POST | `/mem?addr=A` | raw write into RAM (`fftmem.py set god on`) |
| GET | `/screen[.png\|.raw]` | the LCD now: PNG (native or scaled) or the grey planes for a checksum |
| GET/PUT | `/config` | display (scale, filter, palette, grey blending), key map, hotkeys; PUT merges JSON and persists on the SD |
| GET/PUT/DELETE | `/fs/<path>` | SD files under `sdmc:/ti89/`: builds, states, shots, GIFs, config |
| POST | `/send?mode=fast\|accurate&archive=keep\|yes\|no` | `.89z/.89y/.89g` bodies into the calculator; `archive=yes` sets the attribute byte so AMS stores them straight into the archive |
| POST | `/state/save?name=` · `/state/load?name=` | named states on the SD; `load` also takes an uploaded delta (fast push) |
| POST | `/keys` | a key script, `ti-key` names or `ti-play` lines, injected **per emulated frame** (closed loop, unlike xdotool in real time) |
| POST | `/run?prog=NAME&args=` | HOME CLEAR CLEAR `NAME(args)` ENTER |
| POST | `/reset` · `/pause` · `/resume` · `/speed?x=` | machine control |
| POST | `/shot` · `/gif/start` · `/gif/stop` | captures saved on the SD, fetched with `/fs` |

## PC side

- `tools/bin/ti-3ds` (Python stdlib): `find` (the console's address, also shown on its
  bottom screen), `status`, `push FILES... [--archive] [--accurate]`, `state save|load|ls|rm`,
  `config get|set KEY=VAL`, `keys …`, `run NAME`, `shot`, `gif`, `pull`. Host and token from
  `TI3DS_HOST` / `TI3DS_TOKEN` (or a local, untracked config file).
- `TI_TARGET=3ds` (or `pc-headless`) makes `ti-mem` and `fftmem.py` read and write memory
  through `/mem` instead of `/proc/PID/mem`: `ti-mem log`, `fftmem.py watch` work on the console.
- A `ti-3ds` skill: the commands, the QA loop (push build → load state → run → log → shot),
  pitfalls as they are found. Pulled screenshots land where `ti-view` shows them.

## Milestones

Done 2026-12-03 (details and numbers in the README): M0 toolchain and Azahar, M1 core on the
PC (same screens as TiEmu, TiEmu states imported), M2 API + `ti-3ds` + `TI_TARGET=3ds`, M3 3DS
host (network thread), M4 display/input (scales, sharp-bilinear, palettes, pad map, touch
keyboard), M5 builds and states on the SD with the PC-prepared fast push, M6 PNG shots on the
console, GIFs on the PC side. Then: pairing (4-digit code, token), journal, `/cpu`, `/erase`,
the Titanium keyboard look and 4-grey palette, and voice bug reports (SamWhispers note: MIC ->
gateway -> whisper, SD queue, dedupe, Markdown), checked end to end in Azahar. Then the
modern UI (dark theme, cards, segmented tabs, anti-aliased fonts), screenshot annotation (red
pen, undo/redo/clear), and replayable reports: the "timeline" mode (REC badge, C-stick up or
its 30/60/120 s limit stops it) and a 10-20 s pre-roll in every capture, both replayed by the
gateway on the PC host to the same RAM hash, with a GIF. Exact replays needed TiEmu's hidden
statics in the states (hardware tick phase, keyboard, UAE prefetch, absolute frame targets,
the emulated clock); ARM EABI's 1-byte enums made `key_states` a 120-byte array on the 3DS,
which the state code first read as 480 bytes.
Next: the microphone latency on the real console, then the audio mailbox. Real console (2026-12-03):
FFT at 57.8 fps and 100 % in battle (emulation on core 2, LTO), every button checked from a
recording, installed and updated over FTP / `ti-3ds update`.

- **M0 environment**: devkitARM in Docker, Azahar, a `.3dsx` hello in Azahar; check whether
  Azahar emulates `soc:U` sockets (else the network is tested on the PC host).
- **M1 core on the PC**: n-89/TiEmu core headless on Linux; boots the Titanium image and an
  FFT state; same LCD checksums as TiEmu for the same state and keys; fast/accurate link.
- **M2 control API on the PC host** + `ti-3ds` + `TI_TARGET`: the whole driving loop tested
  without any 3DS (push, state, keys, mem, screen).
- **M3 3DS host**: the same core and API on the console; top screen x2, D-pad/buttons, speed
  counter; then the real console once: emulated MHz and Wi-Fi throughput measured.
- **M4 display and input**: x2 / x2.4 (800 px wide mode), filters (nearest, bilinear,
  sharp-bilinear = anti-aliasing), grey blending and LCD ghosting, palette, touch keyboard,
  FFT key profile (ZL/ZR = F1/F5).
- **M5 builds and states on the SD**: `builds/<branch-hash>/` switched from a menu, state slots,
  quick save/load; the fast push (delta states from the PC host).
- **M6 monitoring**: PNG shots, GIF, fps/speed overlay; C-stick hotkeys (up shot, down quick
  save, left quick load, right GIF).

## Risks

- Real 3DS speed (estimate: 2-4x margin at 804 MHz; ti68k-cg50 runs AMS at ~60 % on a
  ~118 MHz SH4 with Musashi) — measured at M3.
- State compatibility holds only between builds of the same core and the same base state.
- Wi-Fi throughput on the console (delta size ~1 MB per core push) — measured at M3.
