# FFT debugging — find why the calculator shows something the PC does not

How to take a bug the user saw on the TI (TiEmu, the 3DS, hardware) to its line of
code without guessing, in the order that costs least. Every technique below was used
on a real bug (QA.md B11–B16, 2026-12-03) and the traps are the ones that cost time.

**The first question is always: does the PC show it?** Answer it with the build that
ships, not with a convenient one (§1). Then go down the list only as far as you must.

## 1. Build what ships — the flags decide what code exists

The campaign battle that ships is `native_battle.c` with
`-DFFT_COMBAT_FX -DFFT_FX_KEEP -DFFT_FX_BAKED -DFFT_FX_BANKS -DFFT_FX_IMAGE`
(`campaign/Makefile`, the `fftbat` line), as modules, packed. **A PC probe, a test or a
68000 film built without those flags runs different code.** B16 (units invisible) lived
only behind `FFT_FX_KEEP`: two films without the flags matched the PC pixel for pixel
for 320 frames and "proved" the renderer innocent. The PC equivalent of the shipping
battle is

```sh
cc -std=gnu99 -O1 -g -w -DRT_DRAW_ROWS=100 -DFFT_COMBAT_FX -DFFT_FX_KEEP \
   -DFFT_FX_BAKED -DFFT_FX_BANKS -o x/probe/p x/probe/p.c \
   ../../../runtime/core/rt_core.c ../../../runtime/platform-sw/rt_sw.c
```

`FFT_FX_BANKS` on the PC makes pool block 1 the live `navbuf` (fx_baked.inc), as on
the TI: without it a bank's second part never lands on the terrain graph (B10, B11).

## 2. A PC probe: drive the battle, read State and Work directly

A probe is a small C file that `#include`s the battle and steps it — the fastest
reproduction there is (a 9,000-frame battle runs in under a second):

```c
#include "../../../../../runtime/platform-sw/rt_sw.h"
#define FFT_CAMPAIGN_FLOW
#define FFT_PRODUCTION_CORE
#include "../../battle.c"          // the shipping battle's translation unit
static void step(u32 k){ rt_prev=rt_keys; rt_keys=k; game_update(); game_render(); rt_frame++; }
int main(void){ sw_init(100); /* ...st.*, W->*, sw_write_png(path, scale)... */ }
```

The battle need not be compiled again for each probe: `make probe-ship` (campaign) builds it
once at the shipping flags into `x/probe/ship/` (`../tools/probe_build.py`; `probe-keep`
without `FFT_FX_BANKS`, `probe-garfx` for gariland.c, the list in the Makefile's PROBES). Put
`#ifdef FFT_PROBE / #include FFT_PROBE / #else / #include "battle.c" / #endif` in place of the
include and build with the set's flags (at `-O0`, the parallel run's) plus `-DFFT_PROBE='"x/probe/ship/battle.h"'`, linking
`x/probe/ship/battle.a` instead of the runtime's sources: 0.2 s instead of 6, every static of
the battle reachable as before. A probe whose `#define`s change the battle (a hook, `malloc`)
compiles it itself.

Run it from `x/qa/fxdata` (`make debug-cast-test` links every data file there; the scene
title also needs `campaign/data/ffflow.bin`). Doors: `100` = the story start (opening beats,
then the battle with Gafgarion first — ENTER every 8 frames skips the beats), `101` =
Orbonne's battle at Ramza's turn, `261` Gariland. Useful patterns:

- **Prove a fix by breaking it**: overwrite the thing by hand (`memset(navbuf, 0x5A, …)`)
  and watch the symptom appear (B11: Ramza 35 tiles -> 2), revert the fix, watch the
  check fail.
- **Cast any ability** from the DEBUG page: `gen_cast_keys.c` walks the cursor to a legal
  target; `check_fx_navbuf.c` loops over every index entry. **Cast it twice**: a state
  resolved once per ability and cleared on return draws the first cast only (B13).
- **Auto-battle both sides**: set `st.auto_units` to every player bit and the AI plays
  the whole battle (`check_units_drawn.c`).

## 3. The 68000 binary under ti-cycles: a film, cycles per frame

A *carrier* is the same battle compiled for the TI with `-DRT_CYCLES` and run headless:

```c
#ifdef __m68k__
#define USE_TI89
#define MIN_AMS 200
#include <tigcclib.h>
#undef _main
#define _main qa_runtime_main
#include "../../../../../runtime/platform-ti68k/rt_ti.c"
#undef _main
#define _main __main
#undef off
#endif
#include "../../battle.c"
void _main(void){ qa_runtime_main(); }
```

`ti-cc -DRT_CYCLES -DRT_CYCLES_FILM -o film film.c …rt_core.c …unpack68k.s …tilemap.a`, then
`ti-cycles --frames N --keys keys.txt --arg 100 --file <every bank> --png 'dir/%03d.png' film.89z`.
Key names in scripts are the runtime's (`A` is [2nd], not `2ND`).

- **Compare to the PC frame by frame**: crop the TI frame to 160x100 and map the greys
  (PC 24/88/152/216 = TI 0/85/170/255); allow ±1 frame of offset. Equal everywhere means the
  logic and the renderer agree — for the flags you built with (§1), and only over the frames
  you filmed: B16's pose appeared at frame 287 and the first film stopped at 260.
- **Cycles per frame**: wrap `game_update` (`#define game_update real_update` before the
  include) and `BENCH_VALUE` the delta of `BENCH_CYCLES` with the mode — that is how the
  2.66M-cycle graph rebuild (B11) and the walk frames were measured.
- **Limit**: the carrier is one program, so it must stay under 65,518 bytes. With the
  effect flags it is 71,824 and does not link: a shipping-flag carrier cannot run here.
  The modular, packed build runs only in TiEmu (§4).

## 4. The real calculator, headless: ti3ds-pc (prefer this to TiEmu's window)

`tools/ti3ds/build/ti3ds-pc` is TiEmu's core without X11 (`make -C tools/ti3ds` after
`./fetch-core.sh`; build `build/gen/cpuemu.c` first, a parallel make races it). It runs the
real AMS ROM, so **the real constraints hold**: the VAT and the archive, the heap ("Missing
data" when RAM runs out), the program size limit, the module images really installed. It
steps frame by frame on request (deterministic), keeps named states, serves RAM over HTTP
(`ti-mem`, `fftmem.py`, `fftwork.py` with `TI_TARGET=3ds TI3DS_HOST=127.0.0.1:PORT`), and
several run side by side on different ports (an old build against the new one).

```python
# games/fft/tools/ti3ds_fft.py: the shared client (CLI state preparation, servers, watches)
import ti3ds_fft as t3
installed = t3.install('fft-core.89g', 'chapter-01.89g', 'installed.t3s')  # 13 s (TiEmu: ~70)
battle = t3.story_to_battle(installed, 'battle.t3s')     # the story to Orbonne's battle, by RAM
emu = t3.Emu.start(battle)          # its own port and data folder; state loaded
emu.datasheet(True)                 # the default on the PC: the real 68000's cost (TiEmu undercounts)
emu.find_state(); emu.watch_fft()   # mode/act/abil/banner/ai watched IN the emulator, tick = frame byte
emu.until('act', 'eq', 0, max=8000) # one request: runs until Ramza's turn
print(emu.load(), emu.heap(), emu.events())
```

`make -C games/fft/campaign real-check` (in `make guard`) is the whole thing on the SHIPPED
packages: `ti3ds_check.py` runs two scenarios in parallel servers -- Orbonne as the user
reported it, two minutes of AI-played battle against `campaign/ti3ds_baseline.json` -- and
fails on an AMS error, a protection fault, Ramza not drawn, a short reach, a walk slower
than real time (under 29 game updates per emulated second, B17), a stalled turn, or a
slower pace than the baseline. ~25 s after the packages; the morning build of
2026-12-03 failed it in 23 s from scratch ("Ramza not drawn", "reaches 7 tiles").
`ti3ds_walk.py` measures one walk.

**Before/after on the same moment: `ti3ds_film.py OUT.gif STATE=avant STATE=après`** films
Ramza's longest walk that every given build can take, then a quarter turn, side by side at
the calculator's pace (labels carry each walk's seconds), or with `--scroll KEYS` the same
camera travel as `ti3ds_prof.py --scroll`; `ti-card --film` uses it with the
battle states the commit cards keep. **Show the user a GIF, not a still** (2026-12-04, B18): load the cached `battle-*.t3s` of
`x/ti3ds-check`, `datasheet(True)`, drive keys over the API and save `/screen.png?scale=1`
every 2 frames -- 300 frames of the shipped build in 12 s, real-TI pace at 30 fps. Assemble
with ffmpeg (`scale=480:300:flags=neighbor`, `palettegen=max_colors=5`,
`paletteuse=dither=none`), write it under the repo (ti-view serves the worktrees too) and pin
it: `ti-view --decision FILE.gif` puts it first at `http://<PC IP>:8000`. One GIF settled in
one round what three stills had not: the user saw the rotation bug was gone.

- **Named states are files in ONE folder shared by every server** started from the same
  directory: two builds saving `orb` overwrite each other, and the "comparison" then runs one
  build twice (identical numbers down to the frame are the tell). Name states per build
  (`orb-morning`, `orb-fixed`).
- **Measure in the emulator, not over HTTP.** A script stepping one frame at a time and
  reading 256 KB each time ran 6x slower than the core; recreating `fftmem.Battle()` per
  call reloads `ti-mem` as a module each time. Keep one client, watch values, `/until`.
- **The PC host runs the real 68000's cycles by default** (2026-12-04): a walk is ~20 fps
  there against ~29 with TiEmu's counts -- the hardware's pace, which TiEmu hides.
- **Busy is not work in FFT's battle**: it waits for the grayscale plane switch with
  `GrayWaitNSwitches` (a busy loop, `RT_GRAY_COPY_PRESENT`), so the CPU never sleeps and
  busy = period. The pace is the PERIOD between two `State.tick` writes: fps and dropped
  frames are the numbers that slow a walk.
  The switch comes every 3 ticks of auto-int 1 (256 Hz), so a battle frame lasts 9 ticks
  (28.4 fps) or 12 (21.3): a frame a little over ~400k cycles of work loses a quarter of
  its rate (`ti3ds_prof.py` prints the histogram). A walk now keeps real time anyway: the
  runtime runs a late frame's update without its picture (`rt_catch_up`, set in `M_WALK`).
- **Where a frame's cycles go, per function: `make -C games/fft/campaign walk-prof`**
  (2026-12-04, B17). ti3ds-pc's profiler (`POST /profile?on=1`, `src/profile.c`) counts
  every executed instruction's datasheet cycles at its address; `ld-tigcc --dump` of the same
  fftbat link line gives every symbol at its offset, and the program is found in RAM by its
  own bytes (it is unpacked at a heap address). `ti3ds_prof.py` prints the walk's cycles
  per function, the ROM time charged to the RAM instruction that entered it (who calls
  `memcpy`), each frame's length in 256 Hz ticks, and `--detail FN` disassembles a
  function's hottest instructions from RAM. A run takes ~7 s after the build. Profile
  between two tick changes (one game frame) to see WHICH frames are slow: the average hid
  that a walk's frames are fine except those where the camera follows (`copy_view`, ~100k).
  `--scroll 'DOWN:40 RIGHT:40 WAIT:240'` profiles the cursor and camera travelling over the
  army instead (keys held in turn after [ESC]) and prints, per unit fully on screen, its idle
  pose changes shown against wanted, read from Work's covers: how the animation is rationed
  (2026-12-15, the rings of `actor_animate`). `--json F` keeps the per-function numbers to
  diff two builds; a function inlined into `game_render` shows only with `noinline`.
  The profiler also counts each RAM instruction's executions, so the list shows each
  function's calls per frame (2026-12-15); `make resident-prof` keeps three such profiles
  (walk, AI, scroll) for `tools/resident_report.py` and `tools/placement.py functions`:
  which resident code is never called, and where it could go (`RESIDENT_BUDGET.md`).
- **An "Address Error" on a `short` stored in a borrowed byte buffer** (2027-01-01, every battle line that turned the
  view: the camera's steps were written into `W->dialog`, a `char` array at an odd offset). The PC and its checksums
  never see it. A buffer of bytes reused for words gets `__attribute__((aligned(2)))` where it is declared; the proof is
  `fluidity-check` (it plays Gariland up to the player's menu, through the first dialogue), not `ram-check`, which wins
  each battle at its banner and never reaches a line.
- **An "Address Error" from an inline asm loop that just grew** (2026-12-31, the snow after ~10 s): a `.s` branch over
  127 bytes, which the assembler wraps without a word. `tools/module.py` `short_branches` refuses it at the build;
  write `.w` (`ti68k-asm.md` §2).
- **An "Illegal Instruction" or "Address Error" when a battle ends** (2026-12-26): something wrote over the
  launcher (pstarter), which sits in RAM after the core's dark plane and only runs again at the exit. The cause then:
  the module images (`ffbo`...) were compiled with `rt.h`'s 128 drawn rows while the core keeps planes of 100, so a tall
  monster below the screen wrote 28 rows past them. **A module must be compiled with every size define the
  core has** (`battle.c`, `RT_DRAW_ROWS`). `ti3ds_check.py` now counts the launcher's bytes before and after each
  battle, so `real-check` and `ram-check` fail on it.
- **The calculator's clock decides the AI** (2026-12-04): FFT seeds its random numbers from
  it, and ti3ds-pc started the clock at the PC's time, so Gafgarion acted differently on
  every run and "the same" keys then found another reach. `ti3ds_fft` sets `TI3DS_CLOCK`
  (a fixed date): runs replay. A rebuilt program still moves the AI (other timings), so a
  script picks its tile from candidates (`ti3ds_prof.py`'s `CANDIDATES`).
- **An older build's State has another layout**: extract its `games/fft runtime lib` with
  `git archive <commit>` into a temp dir, copy the generated headers (`games/fft/*.h *.inc`,
  `campaign/data/*.h`, `opening/data/*.h`), link `tools/gcc4ti-bin`, `extgraph`, `bin`, and
  run THAT tree's `fftmem.py` (`ti3ds_walk.py --decoder DIR`).
- **Pace from the screen alone does not work**: the units breathe and the LCD changes on
  almost every frame whatever happens. Measure from RAM (`State.tick`, one byte).
- **Input differs between builds**: the same keys from "the same" state moved the cursor
  four tiles in one build and one in the other — check the cursor in RAM before comparing.
- Measured 2026-12-03 with it: a walk is 7 game frames a tile at ~29 frames/s in both the
  2026-11-22 build and the current one (FFT's 14 at 60 Hz); the pose cache's 48 -> 13 entries
  changes nothing for the walker (PC probe, `-DAC_N=13/48`: identical pose changes).
  With datasheet cycles, the same Orbonne segment ran 27.5 fps against TiEmu's 27.9 (21
  dropped frames against 5): the calculator is slower than TiEmu. Two minutes of AI battle:
  current build 21.1 fps, 874 dropped, longest frame 1.69M cycles; the 2026-11-22 build
  18.9 fps, 1,355, 2.82M -- no regression, but neither holds 30 fps on AI turns.

## 4b. TiEmu's window: when the user wants to see it

Everything below also works on ti3ds-pc; use TiEmu to show the user, not to search.

## 4c. TiEmu: reproduce by RAM, never by screenshots

`games/fft/tools/tiemu-orbonne.sh CORE.89g CHAPTER.89g [CAM_REGEX]` installs a build on
the `hw3` state, starts the story, skips the beats and stops at the battle (or when the
camera matches). It takes about two minutes and is deterministic enough to reproduce a
frame-precise bug. **Tell the user not to type in the emulator meanwhile**: their keys and
yours share a queue, and after a crash your ENTERs replay HOME's history.

Then read, don't look:

- `fftmem.py battle` — State: modes, units, camera (`cam`), `flags` (status_flags, e.g.
  airborne), `scene_hide`. **Run the worktree's copy**, not the main checkout's: a field
  you added does not exist in the other one (it cost two runs on B16).
- `fftwork.py X Y DEPTH ROT [UNIT]` — Work, found by signature (a unit's cover starts with
  its world feet x, y, depth and view — get them from a PC probe): every unit's cover rows,
  **blit cache** (`bvalid`, composed rows, opaque pixels) and pose key. B16 showed there:
  ten units `blit valid 3`, Ramza `blit valid 0` with his slot pointing at another unit's
  frame — i.e. never reaching the drawing at all.
- `ti-mem heap` — the blocks (the actor cache is the 2,758-byte one: 13 frames of 208
  bytes, then `ac_key`, `ac_age`); dump a frame as ASCII from its planes to see what a
  slot really holds.
- Add a decoder field (`tools/state_layout.c` + `fftmem.py`) rather than a screenshot.

**Logging in the battle (tilog) is a last resort.** Orbonne's battle runs a few hundred
bytes from out of memory: a 640-byte `tilog` variable starves the band cache and the map
is no longer drawn, a 2 KB one stops the battle with "Missing data". Three `tilog` calls
took the resident 82 bytes over AMS's limit, and `vsprintf`'s varargs came out shifted
in that build (format by hand). `make packages FFT_DEBUG=-D…` passes a flag to `fftbat`
only. Prefer §4's RAM readers: they cost the program nothing.

- **A module image (`ffbm`..`ffbq`) is not the core**: it cannot call libc, nor another image. A struct copied with `=` or an
  array initialiser calls `memcpy` and breaks it: write `memcpy(&a, &b, sizeof a)` or copy by hand; no table of
  pointers. Each image holds in 9,900 bytes (`MOD_ZONE`), and the resident program in 65,395: what does not fit goes to
  a cold image (`current/battle-core.md`, `tools/resident_report.py`).
- **Right on the PC, wrong only at launch on the calculator** (2027-01-01, no sky and nobody hidden at the openings): the
  launch has its own path there (`scenario_load.inc` `map_start`). `make -C games/fft/campaign opening-check`.
- **Frames that are entirely blank** (2027-01-01, Mandalia): a camera aimed at somebody still hidden (`x | IN_LATER`) has
  no place to go and leaves the map. Print `camx`, `camy` and the turn of each frame: -763,512 said it at once.
- **The heap runs out under `ti-cycles` and not on the calculator**: its `free()` gives nothing back, and it now has all the
  room up to the VAT. `tools/bin/ti-cycles` is a host build outside git, one per checkout: after a change in
  `tools/m68kbench`, rebuild it in the main checkout too, the gate's tree links to that one.

## 5. "It worked before": compare with an older build

Rebuilding an old commit means regenerating its whole data chain (views, actors, opening),
and today's data files are in newer formats its tools cannot read (LZSA1 bands, 2026-12-01)
— it failed. Prebuilt packages already exist instead: `find games/fft/campaign/x -name
fft-core.89g -printf '%TY-%Tm-%Td %p\n'` (2026-11-22 `x/packages/` predates both the effect
layer and the bands). Have the user play the same moment on both; then bisect with the
ideas the difference leaves (B16: the 22-11 build drew Ramza).

## 6. Shell traps on this machine

- The command rewriter breaks `case … ;;` and some loops inside one-liners: put them in a
  script file and run that.
- `rm` with a glob after a `cd` is refused by a safety check: use absolute paths.
- `ti-cc -o dir/name` writes `name.89z` in the current directory; check the file exists
  before running it.

## Adding a technique

A new trick that took a bug down goes here with the bug's QA.md id; a check that guards
the bug from coming back goes in `fft-combat-checks` and in `make -C games/fft/campaign test`.
