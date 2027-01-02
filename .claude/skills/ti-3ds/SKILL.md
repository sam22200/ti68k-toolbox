---
name: ti-3ds
description: Drive the ti3ds TI-89 Titanium emulator on the user's New 3DS (or in Azahar on this PC) from Claude - push a build (core + chapter files, archived or not, groups) or a state, load/save states, change the display/key configuration, press keys, run a program, take screenshots/GIFs, read RAM, tilog and FFT's battle over Wi-Fi. Use whenever the user wants something on the 3DS (QA on the console, "envoie le build sur la 3DS", "charge le state X", "capture la 3DS"), or to build/run/debug the 3DS emulator itself (tools/ti3ds).
---

# ti-3ds: the 3DS emulator, from the PC

The console runs `tools/ti3ds` (TiEmu 3.04's core, the same as the PC's TiEmu) and serves an HTTP
API on port 8089. `tools/bin/ti-3ds` wraps it; `TI_TARGET=3ds` makes `ti-mem` and
`games/fft/tools/fftmem.py` read the console instead of TiEmu. Details, API table, controls:
`tools/ti3ds/README.md`.

**Developing a game on the PC stays on TiEmu with the fast link** (`ti-run`, `ti-emu`,
`TI_LINK=fast`, the default): the 3DS and Azahar are for QA on the console and for work on the
3DS emulator itself, not for the PC edit-build-test loop.

## Target and pairing

- A real console set up from nothing (FTP install, pairing in advance, monitor): the
  `ti-3ds-bootstrap` skill.

- Pair once: the console shows a 4-digit code (first launch, Options > Appairage PC);
  `ti-3ds pair <console IP> <code>` stores host + token in `~/.config/ti3ds/pairing.json`, used
  by every command (`TI3DS_HOST` / `TI3DS_TOKEN` override; unpaired default `127.0.0.1:8089`
  = Azahar here). A paired console refuses requests without the token (401).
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
ti-3ds audio                                    # FFT's original sound to the SD (after make -C games/fft audio)
ti-3ds config vol_music=2 vol_sfx=4             # 0-4 (Options > Son); 0 = mute
ti-3ds events -f                                # FFT as it is played, in words (turns, actions, HP, screens, AMS errors)
ti-3ds log -f                                   # the emulator's journal
ti-3ds cpu                                      # registers + words at PC (remote debug)
ti-3ds erase ffpack; ti-3ds hw3patch; ti-3ds send x.89z; ti-3ds image TI89Titanium_OS.img
ti-3ds gateway --start-whisper                  # receive bug reports (keep it running)
ti-3ds bugs; ti-3ds bugs report                 # list, Markdown with screenshots
ti-3ds bugs verify-push ID...                   # fixed bugs' states to the Correctifs menu (OK / KO)
fft-studio push-3ds 22; fft-studio 3ds state    # the FFT map Studio mode (Studios > Cartes, skill fft-studio)
```

## An FFT build on the player's console: keep their saves (2026-12-30, scripted 2027-01-01)

`push` starts from a base state, so a plain push leaves the player with no save. Only on their word, the application open
and the game out of a battle; never press a key on their console.

```sh
K=.claude/skills/ti-3ds/scripts/keep_saves.py; P=tools/pyenv/bin/python    # from the worktree that made the build
ti-3ds state save avant-MMDD; ti-3ds state pull avant-MMDD avant-MMDD.t3s  # their machine as it is, kept for good
$P $K take $PWD/avant-MMDD.t3s DIR                    # the game in progress, the slots, the last slot used
$P $K base fft-core.89g chapter-01.89g DIR            # a base holding them, and the build tried on it on the PC
ti-3ds push fft-core.89g chapter-01.89g --base DIR/saves-base.t3s --name main-<hash> --run 'fftstory()'
ti-3ds state save apres-MMDD; ti-3ds state pull apres-MMDD apres-MMDD.t3s
$P $K same $PWD/apres-MMDD.t3s DIR                    # each save identical, byte for byte
ti-3ds audio; ti-3ds update                           # the sounds, then the application: the user starts it again
```

- Take the saves **just before** the push: the user may have played since. Sounds need `make -C games/fft audio` first.
- The sounds follow the program's structures by offset: the game and the application are pushed together.
- The saves go back archived: in RAM, a battle would not find its room.

## Bug reports from the console

Circle pad up on the console: capture, pause, name `<archive>_<DD-MM>_<XYZ>_<NN>`, screenshot box,
description by keyboard or microphone (whisper through `tools/ti3ds/gateway.py`). Reports land in
the bugs root `~/workspace/ti-bugs/<id>/` (outside git and worktrees; skill `ti-3ds-bugs`) and
its `REPORT.md`; the console keeps a copy on its SD. To analyse one: read report.json, look at the PNG, load the
matching build (`game_build`) and reproduce with `keys`/`state`, `TI_TARGET=3ds fftmem.py`.

Two modes, one format (`tools/ti3ds/src/bug.h`): a **capture** carries a 10-20 s pre-roll
(`pre.t3s` + `pre-inputs.log`), replayed by the gateway to `state.t3s` (the bug); a **timeline** (the "● Timeline" segment, REC
badge, stopped by circle pad up or its 30/60/120 s limit) carries `start.t3s` + `inputs.log`. The
states travel as T3SD deltas against the pushed build (~260 KB, rebuilt by the gateway). The
gateway replays both on the PC host and writes `replay.json` (MATCH = same RAM hash as the
console) and `timeline.gif`; `screenshot.png` may carry red pen annotations
(`screenshot-raw.png` without).

```sh
ti-3ds bugs                                     # id, date, mode, title
ti-3ds bugs replay ID                           # replay on the PC: MATCH or not, GIF
ti-3ds bugs load ID [--pre|--start]             # the console back at the bug (or before it)
ti-3ds bug --title T --desc D                   # a capture made from here
ti-3ds bug start; ...keys...; ti-3ds bug stop   # a timeline driven from here
tools/ti3ds/build/ti3ds-pc IMG --load start.t3s --replay inputs.log --png-dir D --every 2
```

After fixes: `ti-3ds bugs verify-push ID[=STATE]...` sends per bug a state made on the fixed
build (T3SD against the console's pushed build, `GET /fs/<base>?hash=1` finds it locally), the
report's screenshot as a 160x100 RGB565 `thumb.bin` and its words to `sdmc:/ti89/verify/<id>/`;
the tester loads each one from Commandes > Correctifs and answers OK / KO (+ a note), sent to the
gateway (`POST /v1/verify/<id>`) into `triage.json`. Workflow: skill `ti-3ds-bugs`; API and
layout: README "Bug-fix verification". The console loads T3SD states itself now (`t3s_load`
rebuilds them from the base on its SD).

For a hard case, replay it on the PC with `--png-dir` and read frames, or load `pre.t3s` on the
console and step `ti-3ds frames N` while reading RAM: the replay runs the same cycles on both.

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

1. `make -C tools/ti3ds test` (PC host: boot determinism, link into the VAT, states, API,
   timeline and pre-roll replays, the gateway).
2. A changed core path: compare `ti3ds-pc IMG --load S.t3s --frames N --hash` before/after (same
   `cycles` and `ram` = same timeline). The calculator clock is the emulated time, so replays
   are deterministic (`TI3DS_CLOCK=<unix s>` fixes its start).
3. `tools/ti3ds/build-3ds.sh` then Azahar: `ti-3ds status` must show `speed_pct` ~100 and fps
   ~60; one `azahar.sh shot` for a UI change.
4. The real console last, by the user (speed is only known there).

## Pitfalls

- Real-console traps Azahar hides (2026-12-03): network threads below the UI priority -> 60 KB/s
  (above it: 545 KB/s); `readdir()` from the core-2 thread returned nothing (the API stays on the
  main thread); closing a socket blocked in `accept()` took 15 s at exit (the listener is
  non-blocking, polled every 100 ms); `socExit()` waits for threads in socket calls (quit cuts
  every connection first). Each exit step is in the journal (`exit: ...`) with its time.
- On the real console `GET /fs/DIR/` (trailing slash) lists nothing, `GET /fs/DIR` lists the
  folder (2026-12-05; the PC host and Azahar accept both): never end a listed path with `/`.

- Azahar's microphone in tests: a PulseAudio null sink (`pactl load-module module-null-sink
  sink_name=ti3ds_mic`) is created MUTED by PipeWire: `pactl set-sink-mute ti3ds_mic 0`, start
  Azahar with `TI3DS_MIC_SOURCE=ti3ds_mic.monitor`, play `paplay --device=ti3ds_mic sample.wav`
  while recording; unload the module afterwards. Silence in = 0 chars out, not a whisper fault.
- devkitARM's GCC 16 (2026) makes patch 0005's `regs.regs` pointer (uae_u32 = unsigned long on
  ARM) a hard error: `Makefile.3ds` builds the core with `-Wno-error=incompatible-pointer-types`.
- `build-3ds.sh` runs in Docker with only `tools/ti3ds` mounted: in a worktree, copy
  `upstream/` (and `build/gen/`) from the main checkout, never symlink them.
- Azahar: the first click after the system keyboard's Qt dialog only gives the window its focus
  (the console has no such step): click again.
- Never let Azahar's ti3ds post verdicts or reports to the user's running gateway (:8790, the
  real bugs root) in a test: point its `gateway` at a test gateway (`gateway.py --port 8791
  --dir TMP`) and put the value back afterwards.
- whisper-server needs `LD_LIBRARY_PATH` to SamWhispers' `build/src` and `build/ggml/src`
  (gateway.py sets it); port 8080 is taken on this PC, SamWhispers now uses 8178 (+8179 English).
- Azahar's HLE sockets make every socket call cost about a frame: the 3DS host keeps them in a
  network thread (`http_start_thread`) and only runs requests between frames
  (`http_service`). Never call socket functions from the frame loop.
- Azahar ignores `osSetSpeedupEnable` (`ConfigureNew3DSCPU` unimplemented): keep its clock at
  300 % or the app looks 3x too slow.
- `pkill -f AppRun.wrapped` matches the shell running it: `azahar.sh stop` kills by `pgrep -x`.
- States are T3S1 and need the same calculator image as their maker; TiEmu `.sav` files import
  on the PC host only (raw x86-64 structs).
- devkitARM uses ARM EABI short enums: an enum array of the core (`TiKey key_states[]`) is
  1 byte per entry on the 3DS, 4 on the PC. Declare core globals with their own type in our
  sources, never `int`: the wrong `extern` read 480 bytes of a 120-byte array and broke every
  3DS->PC replay. Check a cross-platform doubt by stepping both side by side (`/frames?n=1`,
  compare `/cpu` and `/mem`) from one state.
- `poll()` on the real 3DS waited its whole timeout although data had arrived (every API
  request took ~15 s; Azahar answered at once): sockets use non-blocking calls with deadlines.
  Azahar does not reproduce real-console timing or socket quirks: check on the console.
- A request reaching the app while it loaded the image killed Azahar about one start in three,
  with nothing in its log: the 3DS host opens the API only after the boot.
- UAE prints its banner on stdout: parse `ti3ds-pc` output by line prefix (`lcd`, `sent`).
- The 3DS framebuffers are rotated (240-pixel columns). The UI's fonts are generated at build
  time by `tools/ti3ds/gen-font.py` (Noto Sans + DejaVu symbols): a new glyph in a label must be
  added to its `TEXT` or `SYMBOLS`, or it draws as `?`.
