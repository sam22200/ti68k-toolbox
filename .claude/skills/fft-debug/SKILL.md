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

```sh
T=tools/ti3ds/build/ti3ds-pc; IMG=tools/tiemu/89t/.tiemu/images/TI89Titanium_OS.img
$T $IMG --tiemu tools/tiemu/89t/states/hw3/.tiemu/state.sav \
   --send fft-core.89g --send chapter-01.89g --save installed.t3s     # 13 s (TiEmu: ~70)
$T $IMG --load installed.t3s --serve 8091 &
TI3DS_HOST=127.0.0.1:8091 games/fft/tools/ti3ds_story.py --save orb --until 'cam \(12[0-6],'
#   -> the Orbonne battle in 20 s (TiEmu's window: ~2.5 min); then `/state/load?name=orb` is instant
TI3DS_HOST=127.0.0.1:8091 games/fft/tools/ti3ds_walk.py --load STATE --keys "DOWN DOWN ENTER"
#   -> a walk's emulated duration and frames/s, by RAM
```

- **Named states are files in ONE folder shared by every server** started from the same
  directory: two builds saving `orb` overwrite each other, and the "comparison" then runs one
  build twice (identical numbers down to the frame are the tell). Name states per build
  (`orb-morning`, `orb-fixed`).
- `ti3ds_diagnose.py --load STATE` replays the user's Orbonne report on any build and prints
  it as numbers: Ramza drawn on Gafgarion's turn (blit valid), Gafgarion's ability, Ramza's
  reach after it. Proven 2026-12-03 on two builds side by side: the morning build gave
  `blit valid 0` and **7 tiles**, the fixed one `3` and **35** — what the user had seen in
  TiEmu (B16, B11), found in seconds.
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
