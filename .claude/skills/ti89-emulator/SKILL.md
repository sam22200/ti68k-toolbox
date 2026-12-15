---
name: ti89-emulator
description: Launch, drive and check a TI-89 program in the TiEmu emulator (Docker) — send .89z files, press keys, run name(), take screenshots to verify the result, save the calculator state. Use it whenever a compiled TI-89 program or game has to be run or tested, a bug has to be reproduced on screen, or the model has to change (TI-89 Titanium / TI-89 HW2).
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

## A long `-send` path aborts TiEmu (verified, 2026-11-26)

`ti-emu start FILE` with **one** file passes that file's absolute path to
`-send=`; with **two or more** it first merges them with `ti-group` into
`tools/tiemu/<calc>/send.89g`, a short path. So a single big group deep in the
tree aborts the emulator before it maps its window, and the only symptom the
script reports is `no window after N s ('Set ROM version' dialog?)` -- while the
container, run with `--rm`, has already vanished, so `docker logs tiemu` answers
`No such container`. Run the same `docker run` without `-d` to see the real
message:

```
*** buffer overflow detected *** : terminated
```

Measured here: `/home/.../games/fft/campaign/x/build-packages/fft-core.89g`
(77 chars) aborts, the same file copied to
`/home/.../tools/tiemu/89t/core.89g` (53 chars) sends fine. This is the same
TiEmu limit as the 2026-11-07 private-mount note below, reached from the other
direction. **Copy a lone group next to the profile before sending it**, or pass
two files so `ti-group` shortens the path for you.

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

## Logs instead of screenshots

1. Programs call `tilog("...", ...)` (`lib/tilog.h`, printf format) at transitions and outcomes;
   it writes only when an unarchived `tilog` variable exists, so the calls can stay in release
   builds (a test sends `ti-mem mkvar tilog.89y`, 1 KB by default: count it in RAM budgets).
2. `ti-mem log` after each step; `--clear` empties the ring (its capacity stays).
3. `ti-mem heap`: AMS handle table pointer at 0x7FCE, block size
   `((word before the data & 0x7FFF) - 1) * 2`, bit 15 locked. Free RAM = `HeapAvail()` logged
   by the program; the heap list shows who holds it (twins, executable copies, buffers).

## Known pitfalls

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

- **Saving a state** (`ti-emu save`, 2026-11-08): a path typed into the GTK chooser was mangled by
  autocompletion (a folder duplicated, a leading `=` kept): the script types a bare file name and
  moves the saved file. A state holds the RAM and the archive, so a core installed once survives
  every `TI_STATE` restart; rebuild the state whenever the core changes.

- **Session without a desktop `DISPLAY`** (Minish, Titanium, 2026-10-08): do not drive the
  user's live KDE display `:1` (TiEmu opens over their windows, `ti-play` keys follow the
  focus, and its `fr` layout scrambled typed text: `minish(256)` arrived as `596938brmnc`).
  Use `Xvfb :99 -ac` (layout `us`, typing exact) and an empty file as `XAUTHORITY`. The
  `xdotool` shim this used to need is no longer one: `ti-key` and `ti-send` set the input
  focus directly, which is all XTEST wants (FFT, 2026-11-25). Without that, a headless
  display has no window manager, `_NET_ACTIVE_WINDOW` activation is refused, **`xdotool`
  still exits 0** so a `||` fallback never fires, and under `set -e` an unguarded
  `windowactivate` simply ended `ti-send`, leaving the chooser open with nothing sent.
  The container reaches the display over TCP: `--network host` and
  `DISPLAY=127.0.0.1:99`, since a bare `:99` is a Unix socket it cannot see. It also only
  sees paths **inside the mounted working directory**, so a file in a scratch directory is
  rejected by the chooser. Never start a KDE window manager there (it broke the desktop's
  Alt+Tab). Stop Xvfb by its PID.
- **Large data banks must be archived** before the run: ~150 KB of banks left in RAM made
  the TileMap and GrayDBuf allocations fail (no scenery, HOME showing through every other
  frame). `Archive a,b,c` at HOME after the boot transfer (wait ~20 s for it), then run.
  **More banks than free RAM** (Minish, Titanium, 2026-10-09: 247 KB of banks): set the
  variable attribute byte (offset 0x3C+13 of a single-variable file) to 3 in scratch copies;
  AMS then stores them straight into the archive, and one boot `-send` group carries the
  program and every bank (verified: all received, game ran from them).
- **Never use the GTK file chooser** (`ti-send`, `ti-emu save`) before typing on Xvfb: after
  it, TiEmu's alpha handling inverted (`minish()` typed as `596938bc`, letters as digits) and
  neither ALPHA clicks nor modifier releases fixed it; only a restart did.
- **Open-loop timing**: measure a key script's tolerance on the PC with its events shifted
  ±40 frames as well as scaled ±5 %; the run started ~0.2 s after `ti-key ENTER` returned.
  Prefer scripts whose first events need no precise timing (let enemies come to the player).
- **Unexplained dark periods in `ti-gif` captures** (Minish, Titanium): the light-grey
  scenery shows dark for ~0.3 s about twice per 14 s, at different moments each run,
  including idle frames; `ti-cycles` screens of the same states are normal. Not resolved.

- **End a held-key demo explicitly** (Sonic, Titanium, 2026-10-05): `ti-play`
  releases all keys at the last script event, including the keys named on that
  event. To continue holding RIGHT after frame128 until frame250, append
  `250` with no keys. Headless scripts keep their final state instead: the
  same short file can win headlessly but stop early in a real-time demo.
- **Verify the captured game and LCD**: a running TiEmu process can be at HOME,
  and ENTER alone does not guarantee gameplay. On a requested relaunch use
  `ti-run` with all data files. `ti-gif` grabs the LCD 1:1 and never resamples
  (see the capture note below). Custom skins need their own rectangle. Review a
  few GIF frames and observe the endpoint before reporting a winning replay;
  timing can drift.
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
- **Playing with the PC keyboard** (the shim below): arrows = TI arrows, AltGr = 2nd, Right Ctrl =
  alpha, Shift = shift, Left Ctrl = ◆, Enter, Esc, Backspace. TiEmu 3.04 reads XFree86 keycodes and
  today's X servers send evdev ones: without the translation the PC arrows did nothing.
- **Stuck keys** (a key the program still sees held after release; FFA's hero walking alone):
  TiEmu clears a key only on its GTK release event, and loses it when the release goes to
  another window or a skin click is released off the key. `tools/tiemu-keyfix.c` (LD_PRELOAD in
  the image) replays releases the X server says happened and moves mouse releases back to the
  press point (**verified**: a synthetic press without release sticks with `TI_KEYFIX=0`, is
  released within 50 ms with the fix). Debug a game's keys by printing `rt_keys` on screen.
- **Modifier corruption (verified, Titanium, isolated TiEmu, 2026-10-14)**: TiEmu
  reference-counts ALPHA, including the implicit ALPHA on PC letters. Replaying a
  missing release then forwarding GTK's delayed release underflows that counter;
  repeated presses without matching releases leave it held. The shim now ignores
  unmatched releases and balances repeated presses while preserving GTK autorepeat.
  `rtk proxy python3 tools/check_tiemu_keyfix.py` reproduces five failures before the
  fix and checks event ordering, remapped keys, overlapping owners and skin releases
  on a private X server. Actual skin clicks show `2ND`, Shift and diamond indicators;
  raw `ti-key` codes type `fft()` correctly with the private server in French layout.
  The test leaves the user's emulator and desktop keyboard layout untouched.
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
- Big files take seconds to transfer (60 KB ≈ 8 s): the next `ti-send` right after fails with
  "the file chooser did not open". Wait ~10 s after a big file, and retry once.
- The calculator RAM fills up after a few 30–60 KB test programs: a send then silently does not
  arrive (`getType(name)` answers "NONE", running it gives "Program not found"). `delvar` old tests, or `ti-emu restart` (the saved state has none). A refused send shows in
  `docker logs tiemu` as "hand-held returned an uncaught error", and the calculator then ignores keys
  for a while.
- A program ended with `ngetchx()` is still waiting after its screenshot: press ESC before the next
  `ti-send`, otherwise the file chooser does not open.
- A restart restores the saved state, which also resets anything a previous program left behind
  (e.g. an int-5 start value): restart before measuring defaults.

## How `ti-key` works (if a key does not respond)

- Named keys (2ND, ESC, HOME, CLEAR, arrows…) = **a click on the skin** (coordinates per model in
  `CLICK_89T` / `CLICK_89`, scaled to the window size).
- Text, ENTER, F1–F5, STO, ON = **raw keycodes**: TiEmu matches the hardware keycode against its
  Linux PCKEY table (XFree86 keycodes, US layout: HOME=97, UP=98, DOWN=104…), so this works
  whatever the host keyboard layout (AZERTY here).
- TiEmu menu (right-click on the calculator): F10 = Send file, F11 = debugger, F12 = Set ROM.

- **Short private mount paths (FFT, isolated Titanium, 2026-11-07):** this build
  of TiEmu aborts with a host buffer-overflow error when a deeply nested QA
  directory is used directly for HOME and `-send`. A short container alias
  (`/tmp/fftqa`) for those paths runs the same group. Keep the OS image path
  referenced by the copied `.sav` valid, with a private image overlay. Do not
  infer a precise path-length threshold from this observation. Wait until the
  `Sending var(s)` window disappears before typing; the700KB archived group
  takes over a minute here, and its progress dialog can obscure the LCD.

## TiEmu against ti3ds-pc: what differs is the timing, not the game (verified, 2026-12-04)

`games/fft/tools/tiemu_vs_ti3ds.py` (`make tiemu-vs-ti3ds`) loads the same test state in
both, plays the same keys and reads the battle once it has settled. On FFT's Orbonne, a walk,
the Status sheet, a camera turn and a whole AI round (eight units, random rolls) end on the
same positions, HP, CT, turn order, camera and cursor. The three false differences met on the
way were all in the script, and each is a rule for any such comparison:

- **A ti3ds `/keys` tap lasts 3 emulated frames (50 ms)**: when a game frame is slow (the
  reach being drawn, a turn starting) the press falls between two game updates and is lost.
  TiEmu's `ti-key` holds 120 ms. Hold the same time on both: `/script` with `0 KEY\n7\n`.
- **Keys right after a state load can be ignored** by the game itself (it is finishing a
  frame's work): give both sides the same delay (TiEmu gets its first key ~1 s after boot).
- **Read once the game is at rest**, not when the condition first holds: the camera glides
  for a few frames more and FFT's menu is drawn after it, so a reading taken at once differs
  by a pixel of camera and a missing menu. Wait until camera, cursor, mode and page have not
  changed for 1 s, on both.

What still differs on screen (1-6 % of the pixels) is phase: the glove and cursor blink, idle
animations, and TiEmu's window blending the two grey planes where ti3ds-pc's `/screen.png`
shows the current planes. Whole-RAM differences (2-5 KB) are frame counters, the stack and
the LCD buffers; the State itself differs only by its `tick` byte.

**Speed: TiEmu flatters, ti3ds-pc does not (measured 2026-12-04).** `games/fft/tools/walk_speed.py
OUT.gif STATE=LABEL...` times Ramza's walk from the game's own WALK mode on both (TiEmu: the
mode byte polled from its RAM with the wall clock, its LCD grabbed by x11grab, whose first
frame carries the wall clock, so the film is placed exactly) and builds a GIF, one row per build.
Same 4-tile walk, twice each: before B17's fix (7ca45a4) ti3ds-pc 1.03 s, TiEmu 0.92 / 0.92 s;
today 0.80 s and 0.77 / 0.78 s. TiEmu's cheap `movem` and shifts hid 11 % of the slowdown that
a real calculator shows. **Never judge a pace in TiEmu**; ti3ds-pc with datasheet cycles is
the reference, TiEmu only checks that the game decides the same things.
