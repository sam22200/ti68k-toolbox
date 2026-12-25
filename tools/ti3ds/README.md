# ti3ds: a TI-89 Titanium emulator for the New 3DS, driven from the PC

FFT 68k QA on a New 3DS XL: TiEmu 3.04's core on the console, the LCD on the top screen, a
touch keyboard and menus on the bottom one, and an HTTP control API on the Wi-Fi so Claude (or
`tools/bin/ti-3ds`) pushes builds, states and configuration and reads RAM, logs and screens.
Plan and decisions: [ROADMAP.md](ROADMAP.md).

## Layout

| Path | What |
|---|---|
| `fetch-core.sh` | fetches Ubuntu 22.04's `tiemu 3.04~git20110801` source (the PC's TiEmu) into `upstream/` (local, GPL-2) and applies `patches/`; run again, it adds the patches a core fetched earlier lacks |
| `patches/` | speed patches, same emulated timeline (checked: equal cycles and RAM hashes): a stopped CPU jumps to the next hardware tick; Titanium RAM/Flash reads skip the memory dispatch (0002) and, since 0006, Titanium RAM is read and written straight from the dispatch, `hwp_fetch` and the grayscale hook are only called when they can act. Two make TiEmu's hidden statics (hardware tick phase, keyboard) visible to states, for exact replays. 0005 counts the cycles the CPU sleeps and optionally takes MOVEM and register shifts from the MC68000 datasheet (`src/cycles.c`); 0007 hands each instruction's address and cycles to the profiler when it is on; 0008 jumps a program's idle loop (a backward branch range set by `ti3ds_idle_lo/hi`, no pending interrupt) to the next hardware update like a STOP: off except while `fxfilm.c` films, which checks the loop's code bytes first (the game's frames stay the same, the emulated tick phase may shift) |
| `src/monitor.c` | measurement inside the emulator: load per game frame (a write breakpoint on the frame byte), AMS errors (breakpoints on ER_throwVar / ERD_dialog), the AMS heap's free bytes and largest block, watched values whose changes are events, run-until conditions |
| `shim/` | the GLib and TiLP pieces the core names (no GLib on the 3DS); the core's clock reads become the emulated time |
| `src/emu.c` | drives the core like TiEmu's GUI: cycle budget, 50 ms LCD hook, grey planes blended as `screen.c` |
| `src/link.c` | TiEmu's `dbus.c` replaced: sends `.89z/.89y/.89g` through the emulated link port, speaking libticalcs' protocol (RTS/ACK/CTS/XDP/EOT; archived = type 0x27) |
| `src/state.c` | T3S1 states, portable little-endian (TiEmu's `.sav` is a raw x86-64 struct dump); the PC host imports TiEmu `.sav` files and writes them (`ti3ds-pc --load X.t3s --tiemu-out OUT.sav REF.sav`, image paths copied from a state TiEmu saved: `tools/bin/ti-push` opens a ti3ds moment in the Docker TiEmu) |
| `src/session.c` | timed key/text queue, frame stepping, PNG, `ti3ds.cfg`, named states, the journal, the input recorder (pre-roll checkpoints, timelines) |
| `src/bug.c` | bug reports: capture, annotated picture, the report folder written to the SD |
| `src/verify.c` | bug-fix verification set: the fixed states the PC pushed, their verdicts (OK / KO) |
| `src/audio.c`, `src/audio_screens.c`, `src/audio_3ds.c` | FFT's original music and sound effects on the 3DS only: the battle, then every other screen, read in the calculator's RAM after every frame, turned into sound events; the ndsp player (streamed music, effects bank, fades, volumes). `audio_layout.h` is written by `audio_layout.py` from the game's own structures. How it works: [`games/fft/current/audio.md`](../../games/fft/current/audio.md) |
| `src/journal.c` | FFT as it is played, in words, read the same way and written in `monitor.c`'s event list: turns, actions, HP, places, screens, dialogue. On in the app (`journal=0` in `ti3ds.cfg` turns it off), sound files or not; off in the PC host unless `--journal`, so the game's checks never see it |
| `src/http.c`, `src/api.c` | the HTTP server (a network thread on the 3DS) and the control API |
| `src/host_pc.c` | PC host: headless runs, state preparation, `--serve` |
| `src/host_3ds.c` | 3DS host: screens, pad, touch, menus, bug and annotation panels |
| `src/studio_3ds.inc` | the FFT map Studio's 3DS client ("Studio cartes"): PS1 view on top, TI below (X swaps), L/R turn, C-stick zooms x1-x4, circle pad scrolls, ZL/ZR change map, SELECT the four views at once; notes on a point, an outlined zone or the whole map (typed or dictated), the map sheet on the top screen, a Notes stack, a Look page (A; the d-pad steps contrast/brightness), approve/reject, rip state, the whole catalogue; files pushed by `fft-studio push-3ds`/`sync`, answers written to `studio/out/` (skill `fft-studio`, keys there) |
| `src/studio_scn.inc` | the FFT Scene Studio's 3DS client ("Studio scènes", `games/fft/studio/SCENE_STUDIO.md` M3): scenes list, PS1 film on top beside the current line, TI x2 below on one clock, L/R line by line, typed notes, map decisions, the dialogues' staging (normal / face to face / Versus) and the « Recadrage » page (cut, walls, height and frame set with a preview the PC renders, `studio/scenecrop.py`) written to `studio/out/` ("studio": "scenes", the Studios' one outbox) (`fft-scenes push-3ds` / `sync-3ds`); `POST /studio?act=scn` drives it |
| `src/studio_efx.inc` | the FFT Effects Studio's 3DS client ("Effets"): the effects list, the PS1 film on top and the TI battle film below on one clock; `POST /studio?act=efx...` drives it (`fft-effects 3ds ACT`) |
| `src/studio_spr.inc` | the FFT Sprite Studio's 3DS client ("Sprites", `games/fft/studio/sprite_tds.py`): Chapter I's characters, each pose PS1 on top and TI below, A keep, X drop, Y an animation, Valider / Note / Look OK, synced both ways; « Planche de marche » (the list's button, SELECT; `act=sprkey&k=SELECT`), every decided look's walk side by side; and the "Studios" chooser, the one command that opens Cartes, Effets, Sprites and Scènes, with the « À faire » list below (`studio/hub/todo.txt`, `games/fft/studio/todo.py`: a tap opens the item) (`studio_scn.inc`) |
| `src/studio_sprlook.inc` | the sprites' look and portrait drawn on the console when a knob moves: the C twin of `games/fft/tools/units.py` `sprite` and `common_portraits.convert` (`make -C games/fft sprlook-test`: pixel for pixel) |
| `src/fxfilm.c` | the Studio's effect preview filmed by the TI engine itself: a plan (`studio/fxprev.py plan`), FFT's ready battle state, the effects block written into the archived descriptor, the camera on each window, frames stitched into the view's picture; `POST /fxfilm` on the PC host, a background job on the 3DS (`host_3ds.c fl_service`); the idle loop skipped while it films (patch 0008) |
| `gen-font.py` | the UI's anti-aliased fonts (Noto Sans, DejaVu Sans symbols), rasterised at build time |
| `test/check_pc.py`, `test/check_replay.sh` | `make test` |
| `azahar.sh` | the 3DS build in Azahar on Xvfb `:97` (install, start, stop, restart, shot, sd) |
| `gateway.py` | the PC side of bug reports: voice to SamWhispers' whisper-server, reports stored and exported to Markdown (`ti-3ds gateway`) |
| `test/check_gateway.py`, `test/make_sample.py` | gateway checks with a fake whisper; an English voice sample made offline by libespeak-ng |

## Build and test

```sh
./fetch-core.sh          # once (Docker ubuntu:22.04)
make && make test        # PC host build/ti3ds-pc and its checks (needs the local Titanium image)
./build-3ds.sh           # build/3ds/ti3ds.3dsx (Docker devkitpro/devkitarm)
./azahar.sh restart      # run it in Azahar (tools/azahar, local); API on 127.0.0.1:8089
```

`make test`: boot determinism, state round trip, TiEmu `.sav` import and export, `/status`, `/screen.png`,
`/config`, `/fs`, link sends (RAM and archived) found in the VAT by `ti-mem` over HTTP, state
load restoring the RAM, pairing, `/cpu`, `/log`, a timeline and a pre-roll recorded with keys then
replayed to the same RAM hash (`test/check_replay.sh`), a bug-fix verification set pushed by
`ti-3ds bugs verify-push` (T3SD loaded on the console, verdict, `verify-pull`), the gateway
(`test/check_gateway.py`, verdicts included), and FFT's sound events against what the original
plays (`test/check_audio.py --state BATTLE.t3s`, or `--story INSTALLED.t3s` from the title to the map; skipped without a battle state).

**Azahar** (2127.1 AppImage extracted in `tools/azahar/squashfs-root`, private home
`tools/azahar/home`, SD card `home/data/azahar-emu/sdmc`) does not emulate the New 3DS clock
boost (`ConfigureNew3DSCPU` unimplemented): its CPU clock is set to 300 % (268 → 804 MHz) to
approximate the console. Its keyboard: A=`a` B=`s` X=`z` Y=`x` L=`q` R=`w` ZL=`1` ZR=`2`
START=`m` SELECT=`n` D-pad=`t g f h` circle pad=arrow keys C-stick=`i k j l`; the mouse is the stylus.

## On the console

Luma3DS + Homebrew Launcher. With ftpd running on the console, `ti-3ds install <IP>:5000` puts
the app, the image and a configuration already paired with this PC on the SD (no code to type),
then start ti3ds from the Homebrew Launcher; `ti-3ds monitor [--fft]` follows it (skill
`ti-3ds-bootstrap`). By hand: copy `build/3ds/ti3ds.3dsx` to `sdmc:/3ds/`, start it. Without a
calculator image the bottom screen shows the console's address; from the PC:

```sh
export TI3DS_HOST=192.168.1.42:8089        # the address on the bottom screen
ti-3ds image tools/tiemu/89t/.tiemu/images/TI89Titanium_OS.img
ti-3ds push games/fft/campaign/x/packages/fft-core.89g games/fft/campaign/x/packages/chapter-01.89g --run 'fftstory()'
```

Files live in `sdmc:/ti89/`: the image, `ti3ds.cfg`, `states/`, `shots/`, `builds/<version>/`
(each push: its files and `state.t3s`, loadable from the Files tab), `bug-reports/`, `verify/<id>/`
(the bug-fix verification set), `studio/` (the map Studio: pictures, notes, `out/` for the PC).

## Pairing

On first launch (or Options > Appairage PC) the console shows a 4-digit code; on the PC
`ti-3ds pair <console IP> <code>`. The console then requires a token on every request and knows
the PC's gateway (`http://<PC IP>:8790`); the PC keeps host and token in
`~/.config/ti3ds/pairing.json`, so `ti-3ds` needs no address afterwards.

## Bug reports (FFT68k_3DS_SamWhispers_Bug_Reporting_v2)

Circle pad up (or Commands > Signaler un bug): the game is captured before any overlay and paused.
The panel has the name (automatic, editable), "Joindre screenshot" (on by default, with a preview)
and a description; each text field opens the system keyboard, and MIC records the console's
microphone (16364 Hz, up to 60 s) sent to the gateway, which resamples it to 16 kHz and asks
whisper (FR/auto: `ggml-small.bin` on :8178, EN: `ggml-small.en.bin` on :8179); French by
default (auto-detection cost ~7 s), the encoder sized to the clip (`audio_ctx`, never under 512):
a sentence comes back in ~7 s on the console (2.5-3 s of whisper). A dictation has 30 s, its text
goes only to the report it was made for, a failure shows in red. Send writes
`sdmc:/ti89/bug-reports/<id>/` first, then posts the light report (JSON, pictures, input logs,
~2 s); the states (3 MB each) follow one by one (`PUT /v1/bug-reports/<id>/<name>`) in the
background, paused while a dictation or a send runs. Without the PC a report stays pending and is
resent (1, 2, 4, then every 5 min; no duplicate: the gateway dedupes by id). The PC
keeps them in the bugs root, outside git and worktrees: `$TI3DS_BUGS`, else `ti-bugs/` next to
the main checkout (`~/workspace/ti-bugs/<id>/`, `REPORT.md`, a `triage.json` per report;
`ti-3ds bugs`, `bugs collect`, `bugs mark`, `bugs report`; skill `ti-3ds-bugs`).

Two modes, one report format (`src/bug.h`):
- **Capture** (default): the screen and the 10-20 s before the bug as `pre.t3s` +
  `pre-inputs.log` (a checkpoint every 10 s, the inputs since); the gateway replays them to the
  bug and writes `state.t3s` (load it to stand there). Only a pre-roll broken by a state load,
  reset or link send makes the console send `state.t3s` itself.
- Both carry `journal` in `report.json`: the last 60 events, each with its time before the bug
  (`REPORT.md` shows the last 12).
- States leave the console as T3SD deltas (`src/state.h`) against the pushed build it runs
  (`base_state` in `ti3ds.cfg`, set when a `builds/.../state.t3s` is loaded): ~260 KB instead
  of ~2.9 MB (the archived core + chapter is ~2.5 MB of Flash). The gateway rebuilds the T3S1
  byte for byte, fetching that build from the console once (`bug-reports/.bases/`).
- **● Timeline**: the segment starts a recording (a REC badge on the top screen, the counter on
  the bottom one) while you play; circle pad up stops it and reopens the panel. It stops by itself
  at the limit chosen in Options > Bugs (30, 60 by default, or 120 s). It sends `start.t3s` +
  `inputs.log`.

Inputs are logged per frame (`<frame> K <key> <0|1>`, `<frame> T <text>`) with the end RAM and
LCD hashes. The gateway replays each one on the PC host (`ti3ds-pc --load start.t3s --replay
inputs.log --png-dir D`), reports whether it ends on the same RAM (`replay.json`) and makes
`timeline.gif`. `ti-3ds bugs replay ID` replays it again, and `ti-3ds bugs load ID --pre|--start` puts the
console back there. A replay is exact across the 3DS (ARM) and the PC (x86-64) as long as no
state transfer, reset or link send happened inside the window (the log then says it is not
replayable).

## Bug-fix verification

Once bugs are fixed on the PC, the tester checks each fix on the console from the state where the
bug happened, replayed on the fixed build:

1. The agent fixes the bugs, pushes the fixed build (`ti-3ds push ... --name fix-xyz`), and for each
   fixed report makes a T3S1 state **on that build**, just before the bug's moment, saved as
   `<bugs root>/<id>/verify.t3s` (or given as `ID=FILE`), then marks it `ti-3ds bugs mark ID fixed <what changed>`.
2. `ti-3ds bugs verify-push ID...` sends the set: per bug its state as a T3SD delta against the
   pushed build the console runs (`base_state`, `--base` otherwise; ~260 KB), the report's
   screenshot reduced to the LCD's 160x100 (`thumb.bin`, RGB565), and `info.txt` (the report's
   title and description, the triage note as "Corrigé :", the severity, the build). They land in
   `sdmc:/ti89/verify/<id>/`; `--replace` drops the others. The console opens the menu at once.
3. On the console, **Commandes > Correctifs** (an orange count on the tile, `✓N` in the status
   bar while some wait): a list (thumbnail, the bug's words, À TESTER / OK / KO), then one bug in
   detail: the screenshot, the description, the fix, a note (system keyboard, or the microphone
   like the bug reporter), **▶ Charger** (the state loads and the game runs), **OK ✓** / **KO ✕**,
   ◀ ▶ for the previous / next. The menu reopens on the bug last looked at; B goes back.
4. A verdict is written to the SD (`verdict.txt`), then sent to the gateway (`POST /v1/verify/<id>`)
   with the pending reports; it becomes `verified` ok|ko (+ `verified_note`, `verified_at`,
   `verified_build`, and the history in `verifications`) in the report's `triage.json`, and the
   "3DS check" column of `REPORT.md`. `ti-3ds bugs verify-pull` reads them from the console if the
   gateway was away; `ti-3ds bugs collect` does too.

A pushed state is a T3SD: the console rebuilds it from its base on the SD (`t3s_load`, which
refuses a base that is missing or changed since). Loading it makes that build the base for new bug
reports too.

"✎ Annoter" draws on the screenshot with one red pen (↶ ↷ Effacer, Annuler / OK); the report
keeps `screenshot.png` (annotated) and `screenshot-raw.png`.

Names: `<archive>_<DD-MM>_<XYZ>_<NN>` (e.g. `chapter-01_03-12_KQZ_01`): the last file pushed,
the date, three letters drawn per session and a counter. A session starts by itself at each launch
and at each push of another archive: nothing to start or stop.

Gateway: `ti-3ds gateway --start-whisper` (SamWhispers in `~/workspace/SAMPLES/SamWhispers`,
its whisper-server moved to port 8178, models `ggml-small.bin` + `ggml-small.en.bin`: CPU-only,
a 4.5 s French note 2.5-3 s). Test in Azahar: a PulseAudio null sink as microphone
(`pactl load-module module-null-sink sink_name=ti3ds_mic`, then `pactl set-sink-mute ti3ds_mic 0`:
PipeWire creates it muted), `TI3DS_MIC_SOURCE=ti3ds_mic.monitor ./azahar.sh start`, and during
the recording `paplay --device=ti3ds_mic build/sample-en.wav` (`test/make_sample.py`).

## Controls

| 3DS | TI-89 / emulator |
|---|---|
| D-pad | arrows |
| A / B / X / Y | [2nd] (FFT: confirm) / [shift] (FFT: cancel) / [◆] / [alpha] |
| L / ZL / ZR / R | F1 / F2 / F4 / F5 |
| START / SELECT | CATALOG / MODE |
| Circle pad up / down | bug report (stops a timeline being recorded) / screenshot (`shots/`) |
| Circle pad left / right | scale (x2, x2.4, full) / anti-aliasing on/off (off = sharp pixels; on = the smoothing chosen in Options, sharp-bilinear by default) |
| touch | tabs Keyboard (every TI key, the Titanium's layout), Commands (quick save/load, shot, bug report, bug-fix verification, pause, speed x1/x2/x4, reset, HOME, journal, quit), Files (states and builds: load or send, archived or not), Options (display, pairing) |

The pad mapping is in the configuration (`map_a=2ND`, `map_l=F1`... any key name). Options:
`scale` 0-2, `filter` 0-2 (2 = sharp-bilinear: integer prescale then bilinear, the
anti-aliasing that keeps pixels even), `palette` 0-3 (the Titanium's four greenish greys,
TiEmu's LCD, grey, high contrast), `bug_lang` (auto, fr, en),
`ghost` (LCD persistence), `show_fps`, `resume` (state `last` saved on exit and loaded at start),
`hw_protect`, `port` (8089), `token` (then every request needs `X-TI3DS-Token`).

## Control API

| Verb | Path | Does |
|---|---|---|
| GET | `/status` | calculator, frames, emulated seconds, speed, LCD hash, grey levels, state, link progress; 3DS: fps, speed %, IP, battery |
| GET / POST | `/mem?addr=&len=` | read RAM or Flash / write RAM or Flash in place, no erase cycle (`ti-mem`, `fftmem.py` with `TI_TARGET=3ds`; the Studio's effect preview patches an archived descriptor) |
| GET | `/screen.png?scale=N`, `/screen.raw` | the LCD in greys; raw = level count + 160x100 levels |
| POST | `/send?archive=keep\|yes\|no&mode=fast\|accurate[&file=builds/...]` | a TI file in the body (or on the SD) through the link |
| POST | `/state/save?name=`, `/state/load?name=\|file=` (or a body) | T3S1 states |
| POST | `/state/import-tiemu` | PC host: a TiEmu `.sav` in the body |
| POST | `/keys`, `/type`, `/script`, `/run?prog=&args=`, `/hold?key=&down=`, `/wait` | input (key names tap, other words type; ti-play scripts frame by frame). Paused (`--serve` without `--realtime`, or `/pause` on the PC host), the queue moves only with the frames `/frames`, `/until` and `/wait` emulate: a press lasts the same emulated frames whatever the host's load |
| POST | `/pause`, `/resume`, `/speed?x=`, `/frames?n=`, `/reset`, `/shot` | machine control, a PNG into `shots/` |
| GET / PUT | `/config` | `key=value` lines in, JSON out |
| GET / PUT / DELETE | `/fs/<path>` | the data folder (a directory GET lists it; `?hash=1`: size and FNV-1a, a T3SD's base) |
| POST | `/pair?code=&gateway=&name=` | while the console shows its code: returns the token |
| POST | `/unpair` | forget the PC |
| GET | `/audio?since=N` | the sound events: `[frame, music\|fade\|sfx\|tune\|off\|env\|spell, number]`, an `env` with its frames (PC host too, with `--audio-tables FILE`) |
| GET | `/log?n=` | the journal (also `sdmc:/ti89/ti3ds.log`) |
| GET | `/cpu` | remote debug: D0-D7, A0-A7, PC, SR, USP/ISP, stopped, the words at PC |
| GET | `/events?since=SEQ` | the event journal: watched values' changes, AMS errors (`AMS error N`), protection faults, heap low, FFT's own events (`journal.c`; `ti-3ds events -f` follows them) |
| POST | `/watch?name=&addr=HEX&len=1\|2\|4`, `?clear=1` | a named RAM value checked after every frame; a change is an event |
| POST | `/until?name=\|addr=&len=&op=eq\|ne\|lt\|le\|gt\|ge\|change&value=&max=FRAMES[&event=PREFIX]` | run until the condition holds (or an event starting with PREFIX appears): one request instead of one per frame |
| GET / POST | `/load`, `?addr=HEX` | load per game frame: POST names the byte the program writes once a frame (FFT: State.tick); GET: frames, fps, mean and max busy and period cycles, frames over 1/30 s, dropped (> 1.5 periods), a 25k histogram, each frame's length in 256 Hz ticks (`period_ticks`) |
| POST | `/datasheet?on=0\|1` | MOVEM and register shifts at the MC68000 datasheet's cost, so the emulated calculator runs at the real one's speed. **On by default on the PC host** (`--tiemu-cycles` or `TI3DS_TIEMU_CYCLES=1`: TiEmu's counts); off on the 3DS. Recordings note the mode (`# datasheet N`) and `--replay` uses it, so 3DS reports replay exactly |
| GET / POST | `/profile`, `?on=1\|0`, `?free=1` | cycles per executed instruction address while on (RAM per word, ROM per 16 bytes) and the ROM's cycles charged to the RAM instruction that entered it (`sites`): who calls a hot ROM routine; and how many times each RAM instruction ran (`hits`: a function's first instruction counts its calls). Patch 0007, `src/profile.c`; FFT maps it to functions with `games/fft/tools/ti3ds_prof.py` |
| GET / POST | `/heap`, `?every=FRAMES&low=BYTES&reset=1` | the AMS heap: blocks, free bytes, largest free block, the lowest of both; an event when the largest block falls under `low` |
| POST | `/erase?var=` | unarchive and delete a calculator variable |
| PUT | `/update` | 3DS: a new `ti3ds.3dsx` written to `sdmc:/3ds/` (`ti-3ds update`), used at the next launch |
| POST | `/bug?title=&desc=` | a capture report, written to the SD then sent to the gateway |
| POST | `/bug/timeline?action=start\|stop` | a timeline driven from the PC (stop writes and sends the report) |
| GET | `/bug/status` | recording or not, frames recorded |
| GET | `/verify` | the bug-fix verification set: id, title, desc, build, verdict, note, at, sent |
| POST | `/verify/load?id=`, `/verify/verdict?id=&verdict=ok\|ko&note=`, `/verify/notify` | load a bug's fixed state; judge it (as the menu); after a push (the 3DS rescans and opens the menu) |
| POST | `/fxfilm?rot=&water=&weather=&frames=[&block=1]` | the plan in the body (`studio/fxprev.py`), the state loaded first: "FXF1", u16 w, h, n, the frames (2 bits a pixel), the bitmap of filmed pixels, then "emu\0", u32 emulated frames, u32 idle Mcycles skipped; `block=1`: only the effects block |
| GET / POST | `/studio?act=` | 3DS only (404 on the PC host): the map Studio mode. GET: its state (map, view, zoom, pin, page, pins, proposals, pending answers). POST `act=` open (reloads in place when the same map), close, swap, rot&to=, zoom&z=1..4, pan&dx=&dy= (zoomed: the centre; x1: the scroll), tap&x=&y=, side&side=ps1\|ti, note&text=&kind=, page&p=0..5 (picture, Décis., Cartes, Ensemble, Notes, Look), ask&map=, decide&key=&state=, progress&state=, shot (both screens to `studio/shot-*.png`). The other Studios' acts: `spr...` (sprites, the chooser `hub`), `scn` (scenes), `efx...` (effects: efx, efxclose, efxsel, efxplay, efxtap, efxkey, efxreplay, efxslow, efxvar, efxverdict, efxnote, efxshot, efxstate; the share picker: efxpick, efxpsel, efxcmp, efxlegend, efxshare, efxconfirm) |

## Speed

- PC host (i7-12700H): 8.6x real time booting AMS, 22x in an FFT Gariland auto-battle (after the
  patches: -26 % and -38 % time, identical results).
- 2026-12-03, patch 0006: an FFT Orbonne battle, 6,000 frames (100 s emulated), 6.9 -> 5.3 s
  of CPU (~19x real time), the same RAM, LCD and cycle count. `-O3 -flto -march=native` adds
  ~5 %; a gprof profile puts ~40 % of the time in memory accesses and ~23 % in the CPU loop.
  Over HTTP, a script that steps frame by frame and reads the RAM each time is the bottleneck
  (6x the core in measurements): wait inside the emulator with `/until` and watches instead.
- Real New 3DS XL (2026-12-03, `cpu_x` 3.0 = the 804 MHz boost on): FFT opening and battle at
  57.8 fps, 100 % speed, 10 ms of emulation per 16.7 ms frame, any scale or filter. The 68000
  runs on core 2, paced on the clock; the main thread (screens, panels) never waits for a frame;
  held keys are applied between frames by the emulation thread, API requests by the main thread
  under the emulation lock (replays stay exact). Wi-Fi console -> PC: 545 KB/s with the network
  threads above the UI thread (60 KB/s below it).
  LTO took a frame from ~17 to ~10 ms. Azahar's speed is not the console's: measure there
  (`ti-3ds monitor`, `/status` `emu_ms`).
- Azahar at 804 MHz-equivalent: 60 fps, 100 % speed in the Gariland battle, menus and auto-battle.
- Pushing FFT core + chapter 1: the PC prepares the state (core 8.7 s, chapter 2.6 s, then cached)
  and the console loads it: 1.6 s cached, 12 s the first time (TiEmu: 71 s through its link).

## Limits

Calculator to PC transfers (TI-initiated sends) are not implemented. The microphone path is
checked in Azahar only (HLE mic fed by PulseAudio); the console's latency and memory are not
measured. TiEmu `.sav` import is PC
only; states are portable between the PC host and the 3DS when made from the same image, and a
replay started from one runs the same cycles on both (checked: 300 frames stepped side by side,
then 3DS timelines and pre-rolls replayed on the PC to the same RAM and LCD hashes).

## Licence

TiEmu's core is GPL-2; it is fetched, not stored here. The sources in this folder link with it
and are distributed under the same licence.
