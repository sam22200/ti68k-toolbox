---
name: ti89-emulator
description: Launch, drive and check a TI-89 program in the TiEmu emulator (Docker) — send .89z/.89y files at boot (ti-run, saved states), press keys, run name(), read the live RAM (ti-mem log/heap/wait, game decoders) instead of screenshots, take screenshots or GIFs when the look is under review, save and push calculator states. Use it whenever a compiled TI-89 program or game has to be run or tested on the calculator (the last step, after PC and ti-cycles checks), a bug has to be reproduced in the emulator, a capture has to be made, or the model has to change (TI-89 Titanium / TI-89 HW2).
---

# TI-89 emulator (TiEmu)

**The last step of the development flow** (`CLAUDE.md`): every check that can run without UI
(unit tests, PC headless runs, `ti-cycles`) comes first; the emulator is slow (restart, typed keys,
screenshots to read) and is used once, at a milestone, for what only the calculator runs.

**Read state, not pictures.** Wait for transfers with `ti-mem wait`, check outcomes with
`ti-mem log` (`tilog` events), memory with `ti-mem heap`, a game's live state with its RAM
decoder (FFT: `games/fft/tools/fftmem.py`). Take a screenshot only to review how something
looks; if a check would need one, add the `tilog` event or decoder field that answers it.

Tools live in `tools/bin/` (put them on the PATH: `export PATH=$PWD/tools/bin:$PATH`).

| Command | Purpose |
|---|---|
| `ti-mem wait FILE\|NAME` | **until a transfer has landed** (polls the VAT every 0.3 s): the last variable of the file is there, archived if the file says so, else with its size word. `ti-emu start/restart FILE...` already end with it (`TI_WAIT=0`: return at once): no screenshot or fixed sleep to wait for a transfer |
| `ti-mem log [--clear]` / `heap` / `peek ADDR` / `dump F` | **read the live calculator RAM, no screenshot** (0.2 s): the `tilog` event ring (`lib/tilog.h`; send the variable made by `ti-mem mkvar F.89y`), every AMS heap block with its size, lock and variable name, raw bytes |
| `ti-push [NAME]`, `ti-push NAME --make X.t3s --desc TEXT` | **test states for the person**: a moment prepared on ti3ds-pc (headless, seconds) written as TiEmu's named state `test-NAME` (`ti3ds-pc --tiemu-out`), and TiEmu restarted on it on request ("pousse le build à tester"): the person tests right where it matters, no keys typed. No NAME lists them with what each shows and its build. FFT: `make -C games/fft/campaign test-states` (title, Orbonne, Ramza's menu, his Move, the DEBUG page). Verified 2026-12-04: battle, menus and grayscale resume in TiEmu. `make -C games/fft/campaign tiemu-vs-ti3ds` plays the same keys on both from those states (TiEmu on Xvfb :99) and compares the decoded battle, the State bytes and the screen: 4/4 SAME on 2026-12-04, including a whole AI round, and on every ship after it; retired from the shipping steps 2026-12-15, optional for a hardware-path doubt |
| `ti-emu save NAME`, `TI_STATE=NAME ti-emu restart file…` | a named saved state (e.g. a game's core installed once) next to the clean default, which stays untouched; boots from it and sends only the files under test (FFT chapter: 4 s instead of ~14 s for core + chapter) |
| `TI_LINK=fast` (default) / `TI_LINK=accurate` | boot transfers in **fast** mode: the image's TiEmu is rebuilt with `tools/tiemu-fastlink.patch`, which checks the link timeout every 4096 emulated instructions instead of calling `clock()` (a system call) on every one; the 68000 runs the same code. Measured 2026-12-03 (`-send`, to the VAT): FFT chapter 220 KB 14.7 s → 0.6 s, core + chapter 981 KB 67.7 s → 10.2 s; the rest is the emulated CPU itself. `accurate` restores the old check, for a transfer bug only |
| `ti-emu start\|stop\|restart\|status\|save` | TiEmu in Docker. `TI_CALC=89t` (default, Titanium AMS 3.10) or `TI_CALC=89` (TI-89 HW2, AMS 2.09 AMSpatch) or `TI_CALC=89u` (TI-89 HW2, official unpatched AMS 2.09: the one to test program size limits and execution protection; no saved state, boots to a fresh HOME) |
| `ti-run prog.89z [extra…]` | **the way to test a build**: `ti-emu restart` from the clean saved state with the files sent at boot (`-send=`, several files merged by `ti-group`), then `prog($TI_ARGS)` |
| `ti-emu restart file…` | clean state + files sent at boot, without running |
| `ti-send file…` | fallback only: types the path into TiEmu's file chooser (slow, needs HOME) |
| `ti-key [--hold S] TOKEN…` | keys: `ENTER ESC HOME CLEAR 2ND UP…`, or text `'hello()'` |
| `ti-shot out.png [--lcd]` | screenshot; `--lcd` = screen only, enlarged |
| `ti-gif out.gif [SEC] [FPS]` | direct 160x100 four-grey animated GIF of the LCD (ffmpeg x11grab, differential frames, no intermediate video; default 10 s at 15 fps); `SEC=0` records until Ctrl+C; default-skin LCD coordinates scale with the window; run it with `&` before the `ti-key` sequence, then `wait`; seen in `ti-view` after recording |
| `ti-play keys/x.txt [FPS]` | plays a runtime key script (`<frame> <keys>` lines) in real time through the PC keyboard: several keys held at once (diagonals), which `ti-key`'s clicks cannot; start it right after `ti-key ENTER`. Open loop: end each move against a wall, check the script on the PC with its timeline scaled ±10 % |

**Not everything needs the emulator.** TiEmu 3.04 (Ubuntu) has no command line control, no D-Bus
interface and no GDB. Its RAM is readable from the host anyway: `tools/tiemu-memread.c`
(preloaded by the image) lets the same user read `/proc/PID/mem`, and `ti-mem` finds the 256 KB
RAM block (68000 vectors, 0x41000-byte glibc chunk; the 4 MB ROM block starts with the same
vectors). Prefer `ti-mem log` and `ti-mem heap` to screenshots for program outcomes, transitions
and memory; registers are still only in the GUI debugger (F11). For cycle counts and for checking what a routine drew, run the program on the PC
with `ti-cycles` (datasheet cycles per marked zone, the screen from memory as a PNG and a
checksum, data files `--file`, saves `--save-dir`, key scripts `--keys`, no window; runtime games:
`make xcheck`; `CLAUDE.md`, performance §10). Keep TiEmu for what touches the hardware: grayscale
driver, keyboard matrix, interrupts, link, real archive and Flash, and the final run of a build.

## References (read when the task needs them)

| for | read |
|---|---|
| sending files: long `-send` paths that abort TiEmu, private mounts, saving a state, banks bigger than RAM (attribute byte 3), `ti-send`, RAM full | `references/transfers.md` |
| captures: `ti-gif` and the 1:1 LCD grab, TiEmu's four grey levels, cutting takes into one reel (ffmpeg, `max_colors=5`), a film of the TI binary with `ti-cycles --png`, capture pitfalls | `references/capture.md` |
| keys: how `ti-key` types, the PC keyboard shim (stuck keys, modifier corruption), open-loop `ti-play` scripts | `references/keys.md` |
| a session without the desktop `DISPLAY`: Xvfb, the GTK file chooser trap | `references/headless-display.md` |
| TiEmu against ti3ds-pc (`make tiemu-vs-ti3ds`), and why a pace is never judged in TiEmu | `references/ti3ds-comparison.md` |

## Test loop

**Rule: every new build goes in with `ti-run` (or `ti-emu restart file…`).** Never quit a running
game to HOME to resend it, never type paths into the file chooser: a restart from the `.sav` takes
~7 s, leaves no stale variable, save or stuck key behind, and sends every file at once.

1. `ti-run build/prog.89z [data.89y]` (restarts from the saved state, on the HOME screen, and runs).
3. **Check the result**: prefer programs that print numbers (runtime `make bench`, checksums) and
   read them with one `ti-shot /scratchpad/x.png --lcd`; screenshots of drawn scenes only when the
   look itself is under test. Model: the Titanium (default); the TI-89 HW2 only for a release.
   For an animation, take a series of screenshots 0.3–0.5 s apart and join them with
   `convert a.png b.png +append strip.png`.
4. Quit the program (often `ti-key --hold 0.5 ESC`) before sending a new version: sending fails
   while a program is running.

## Waiting: on the event, never on a timer

**`ti-emu start/restart` already returns the moment the transfer lands** (it ends
with `ti-mem wait` on the group's last variable). So run it in the FOREGROUND with
a `timeout`, and the shell hands control back the second it is done. Putting it in
the background and then polling it with `sleep 20` loops wastes minutes per step
and is the single easiest way to turn a 17-second test into a five-minute one.
The same goes for everything after it: ask the calculator, do not wait on a clock.

| instead of | do |
|---|---|
| background + `while ... sleep 20` | foreground `timeout 420 ti-emu restart ...` |
| `sleep 30` then a screenshot | `ti-mem log`, `ti-mem heap`, or the game's RAM decoder in an `until` loop |
| a screenshot to know a battle started | `fftmem.py battle` -- it prints "no battle State in RAM" until it has one |
| a screenshot to know a transfer arrived | `ti-mem wait FILE` (already done by start/restart) |

A named state is the other half: `TI_STATE=fftcore` carries the installed core, so
a chapter test sends 288 KB in **16.5 s** instead of 1 MB in 57 s.

## Logs instead of screenshots

1. Programs call `tilog("...", ...)` (`lib/tilog.h`, printf format) at transitions and outcomes;
   it writes only when an unarchived `tilog` variable exists, so the calls can stay in release
   builds (a test sends `ti-mem mkvar tilog.89y`, 1 KB by default: count it in RAM budgets).
2. `ti-mem log` after each step; `--clear` empties the ring (its capacity stays).
3. `ti-mem heap`: AMS handle table pointer at 0x7FCE, block size
   `((word before the data & 0x7FFF) - 1) * 2`, bit 15 locked. Free RAM = `HeapAvail()` logged
   by the program; the heap list shows who holds it (twins, executable copies, buffers).

## Known pitfalls

The ones that bite on every run; the rest, by topic, in the references above (transfers and
banks, captures, keys, Xvfb).

- **`ti-mem wait NAME` only finds an UNARCHIVED variable** (FFT, 2026-11-25). This cost a
  whole wrong diagnosis, so check the form you are using. `ti-mem wait FILE` reads the
  file's last variable **and its archive flag**; `ti-mem wait NAME` assumes unarchived
  unless `--archived` follows. FFT's content banks are archived `.89y` and its programs
  unarchived `.89z`, so waiting on bank names showed "the group's first variable arrived
  and nothing else" -- which looks exactly like a transfer dying mid-group, and is not.
  **Wait on the file, not on a name.** With the right form, a headless TiEmu took 6.3 s for
  a 95 KB group, 21.1 s for 288 KB and 57.5 s for the whole 684 KB core (`TI_LINK=accurate`
  timings; the default fast link takes ~1/6 of that): there is no
  large-group failure. A **boot** transfer works too -- `ti-emu restart core.89g
  chapter.89g` sent 980 KB in 57.7 s -- but the window is mapped only afterwards, so
  `TI_WINDOW_WAIT` has to exceed the transfer (400 for that one; the default 30 and even
  120 time out and look like a failure). An older note about a ~690 KB boot transfer killing TiEmu should be
  re-tested this way before it is trusted.

- **Games that read the keyboard with `_rowread`** miss short presses → `--hold 0.3` (or 0.5).
- **CLEAR during a game** can switch the calculator off (Puzzle Bobble calls `off()`):
  blank screen → `ti-key --hold 0.3 ON`.
- Blank screen after `restart`: auto power-off, or an unreadable `.sav` → `docker logs tiemu`.
  A `.sav` stores the **absolute path of the OS image**: do not move `tools/tiemu/<calc>/`
  (otherwise delete the .sav, clear `sav_file=` in tiemu.ini, set the calculator up again, then
  `ti-emu save`).
- Expected starting state: empty HOME screen, apps desktop disabled (MODE → F3 → Apps Desktop
  OFF, on the Titanium), then `ti-emu save`.
- Do not use the system `tiemu` (Ubuntu 24.04): it corrupts files sent to the Titanium (program
  received as EXPR, "invalid variable name").
- Never run `import -window` without a valid window id (it waits for the user to click): use
  `ti-shot`. Never send Print Screen (keycode 107 starts Spectacle/Flameshot) or the Menu key
  (it opens TiEmu's menu). `ti-key` handles this.
- One instance at a time (container named `tiemu`): `ti-emu stop` before switching models.
- **No digits in program names**: typing digits through the PC keyboard is unreliable (`int5rate()`
  came out as `tan(`, and the keypad keycodes opened MEMORY/2nd menus and left a modifier stuck).
  Name test programs with letters only. If the toolbar or typed text looks shifted (2nd/◆/alpha
  stuck), `ti-emu restart` (back to the saved state).
- A program's final "press a key" screen swallows the next `ti-key` sequence: send `ENTER` first
  (or check with `ti-shot`) before `ti-run`ning the next program, otherwise its name is typed into
  the waiting program.
- Waiting for a long test: poll `ti-shot` in an `until`-style loop and check the image (e.g. count
  dark pixels in the text area) instead of a fixed `sleep`.
- A restart restores the saved state, which also resets anything a previous program left behind
  (e.g. an int-5 start value): restart before measuring defaults.
