---
name: ti89-c-dev
description: Write, compile, optimise or port C code (GCC4TI/TIGCC) for the TI-89 / TI-89 Titanium in NOSTUB mode with ExtGraph — performance on a very slow 68000 (measured costs, fixed point, no floats, heuristics), program skeleton, build command, interrupts, keyboard (_rowread), grayscale, timing, fixed-point maths, porting old TIGCC sources (.tpr files, ExtGraph 1.x, HW3 compatibility), OS patches (HW3Patch, AMSpatch, tiosmod). Use it for any new TI-89 program or game, any build, any question about how TI-68k C code works, or to get sources from ticalc.org running.
---

# C development for the TI-89

## Project rules

- **Two hard constraints: performance first, visibility second** (`CLAUDE.md`).
  Performance = reuse everything measured here (knowledge base below, verified asm in `lib/`,
  ExtGraph, TileMap, `experiments/` benchmarks), benchmark any new hot path. Visibility = 4 greys
  on 160×100: white outline (dilated mask) on the hero, NPCs and enemies, sprites contrasted
  against the scenery (`ti68k-c-patterns.md` § sprites).
  For asset readability, see [sprite contrast and outlines](reference/ti68k-c-patterns.md#offline-sprite-contrast-and-outlines)
  and [scenery contrast and height contours](reference/ti68k-c-patterns.md#offline-scenery-contrast-and-height-contours-fft-2026-10-16):
  offline four-grey remapping, black/white separation and visibility-tested relief edges.
- **NOSTUB only** (no kernel): the `.89z` runs as `name()` from HOME.
- **ASM** (68000): only for very heavy computation, rarely, and **always ask first**. Exception:
  frequent operations with a verified asm version (table at the top of `ti68k-asm.md`) are always called in
  that asm version from C, never rewritten in C.
- **Visual changes are validated by the user**: any change that alters what is drawn needs the
  user's approval before it is kept or built on. This includes a new renderer, asset pipeline,
  art, palette, compression or format experiment, with a different picture as the outcome.
  Show before/after or the A/B variants side by side, at the same scale and view, as
  image files. Give their absolute paths and say what to look at. Wait for the verdict
  before optimising, integrating or benchmarking further: a fast or compact result is
  worthless if it looks wrong. A metric (pixel difference %) is no substitute.
  Exempt: changes proven identical in output (same checksums/planes as the reference).
- Graphics, sprites, grayscale: **ExtGraph 2** (`tools/extgraph/lib/extgraph.h`,
  docs in `tools/extgraph/DOCS/extgraph.html`).
- **New games: the Portable Game Runtime** (`runtime/README.md`): the game is portable C against
  `runtime/core/rt.h` (hooks `game_init/scenario/update/render`), unit-tested and played on the PC
  (SDL) first, built for the TI with the same Makefile. Engine → game design → graphics last;
  an injection door (`game_scenario(n)`) per game; TI checks without UI under `ti-cycles`
  (`make cycles`, `make xcheck`: the TI binary's screen equal to the PC's, per scenario).

- **Checks assert on state, not pixels** (the user, 2026-12-04): a test or check proves its
  rule from what is in memory -- game state fields (`st.mode`, `st.reach`, `wm.screen`, a
  fade counter), a PC-only hook macro that is empty by default (zero TI bytes) and counts a
  routine's calls in the check (`GLINTS_HOOK` in `games/fft/fft.c`, `check_glints_pan.c`),
  RAM read through `fftmem.py` / `ti-mem` on the emulators. Read pixels (`sw_level`,
  `sw_checksum`, a PNG, a screenshot) only when the look itself is the rule: a reviewed render
  locked by its checksum, PC/TI framebuffer equality (`xcheck`), an art review. When a check
  seems to need a picture, add the missing state field or hook instead. Prove the check by
  breaking the fix on purpose and watching it fail.
- **Keep the check suites current** (the user, 2026-12-04): a new check is wired into the
  game's `make test` (FFT: also `guard` when it guards the battle) and listed where its skill
  keeps the suite (FFT: `fft-combat-checks`' table); a check that went stale is fixed or
  removed, not left failing. FFT: `guard`'s PC checks are all in `test` too, `real-check` only
  in `guard`; run both at once with `make test-guard-j` (~50 s, `fft-combat-checks`).
  **A new check is written to run in parallel**: inputs declared as prerequisites (never
  generated in its recipe), outputs of its own, shared directories touched only under the
  suite's lock, no dependence on another check or on the optimisation level; FFT's list:
  `fft-combat-checks`, "Running the suites in parallel".

## Scope validation to the change

Use the affected mechanic and its direct dependency closure. Start with a small
set of meaningful PC boundaries and an original-behavior fixture when relevant.
Run native equality/cycle checks for changed arithmetic, layouts, overlay calls
or hardware paths. Broaden only after failures or when shared ABI, formats,
scheduling or rendering change. Do not repeatedly regenerate unchanged assets,
re-read a complete disc census or rerun exhaustive inputs to report a larger
assertion count. Keep exhaustive certification explicit (`--deep`); record input
and source hashes so unchanged evidence can be reused. At a release, run the
required integration checks once after stabilization. Emulator etiquette and
visual approval still apply. FFT examples: `games/fft/campaign/CORE_TESTING.md`.

## Knowledge base — read before writing non-trivial code

- `reference/ti68k-c-patterns.md`: screen and LCD layout, grayscale planes, **interrupts**
  (auto-int 1/5, `DUMMY_HANDLER`, chaining, timer speed), **keyboard** (`_rowread` matrix, AMS vs
  direct reading), frame loop, fixed-point maths, collisions, memory and stack, portability
  checklist.
- `reference/ti68k-performance.md`: **the machine is very slow (68000, ~12 MHz, no FPU/cache)**.
  Measured costs (float ≈ 300× an integer op, 32-bit mul/div = library calls, ROM calls vs direct
  access, ExtGraph 10× faster than memcpy), **types** (unsigned, smallest storage type — with the
  generated code as proof), **lookup tables** (`tools/bin/ti-table`: sin/atan/recip/row/sqrt,
  rotation and atan2 code), arithmetic and loop rules, graphics strategy, frame
  budget, heuristics, compiler traps (-O2 can be slower), how to benchmark, fastest pixel/text/
  scroll methods (measured), and **§12, the case studies and the rules they
  produced** -- an index of what the repository's games actually measured (frame
  budgets, caches, storage versus RAM, content censuses), FFT first, each rule
  pointing at the section that carries its numbers. **Read it before
  designing any game loop, renderer or algorithm**, and §12 before deciding that
  an optimisation is worth its complexity: several in there were measured and
  rejected.
- `reference/ti68k-game-techniques.md`: algorithms that fit the machine, best version first,
  from the old sources: game-tree search (TI-Chess), cheap AIs (Tetris), grid puzzles, area
  capture, low-RAM A*, 3D pipeline, portal rendering (X3D), raycasting (FAT), Mode 7, roguelikes,
  link-cable play (ownership, timeouts), game AIs and physics (Fischer games, SlimeBall), data
  encoding, 68000 decompressors, and §12: ideas from the demoscene, NES/Mega Drive and research
  papers (compiled sprites, XOR fill, metatiles, flow fields, JPS, coroutines, bytecode VMs…),
  and §13: those ideas measured on the TI-89 (cycles, sizes, verdicts; C decompressors, MCTS, arenas).
- `reference/ti68k-asm.md`: 68000 assembly (only after asking the user): verified C-callable `.s`
  recipe with explicit register bindings, register convention, cycle table, what GCC already does,
  idioms and hazards of the old kernel-era ASM sources.
- `sources/README.md`: the downloaded corpus of old sources (TICT tutorials, TI-Chess,
  TICT-Explorer, small games) and what each is worth reading for.
- `docs/resources.md` § Graphics assets: sprite, tileset and map sites (Spriters Resource,
  Sprite Database, VideoGameSprites, VGMaps) and how to adapt them to 160×100 in 4 greys.
- `reference/puzzle-bobble-analysis.md`: a complete game (`games/puzzle_bobble/`) annotated —
  setup/teardown order, clock interrupt, frame loop, keys, physics, flood fills, time-driven
  animations, and its bugs.

## Build

```sh
tools/bin/ti-cc -o name src.c [more.c]     # → name.89z; ExtGraph always available
```
`ti-cc` = -Os + dead-code removal + `-mregparm=5` + compressed relocs (patterns §1; `TI_CC_PLAIN=1` to
disable). ExtGraph's TileMap engine needs `tools/extgraph/lib/tilemap.a` on the command line
(performance §7; pre-shifted sprites `preshift.h` are in `extgraph.a`). The
variable name on the calculator is fixed at build time by `-o`: renaming the .89z does not change it.
`name` = variable name on the calculator (≤ 8 characters, lowercase). Then test **without UI**
(`CLAUDE.md`, development flow): unit tests on the PC first (runtime games: `make test`), then the
TI binary under `tools/bin/ti-cycles` (datasheet cycles per zone, the screen read from memory:
build a `-DBENCH` variant without I/O ports; data files `--file x.89y`, saves `--save-dir`, key
scripts `--keys`, AMS fonts; runtime games: `make cycles`, `make xcheck`). Never check a routine or
a drawing through the emulator when `ti-cycles` can run it. The `ti89-emulator` skill (`ti-run
name.89z`, a screenshot) comes last, once, for what only the calculator runs (grayscale driver,
keyboard matrix, interrupts, link, real archive and Flash), on the Titanium (`TI_CALC=89t`, default); add `TI_CALC=89` / `89u`
(TI-89 HW2) only for a release.

Skeleton: see `hello/hello.c` (`#define USE_TI89`, `OPTIMIZE_ROM_CALLS`, `SAVE_SCREEN`,
`#include <tigcclib.h>`, `void _main(void)`). Library docs: `tools/gcc4ti-bin/doc/html/`, one page
per function (e.g. `kbd__rowread.html`, `intr_SetIntVec.html`, `gray_GrayOn.html`). Examples:
`tools/gcc4ti-bin/examples/`. Throwaway hardware tests go in `experiments/` (see
`experiments/hwinfo/`).

## Porting old sources (ticalc.org, 2000–2006)

1. Read the `.tpr`: `[Included Files]` lists the .c/.s/.a/.h files, `GCC Switches` the options.
   Translate it into `ti-cc -o <Project Name> <C/S files>` (ExtGraph is already provided: ignore a
   missing `extgraph.a`/`extgraph.h`).
2. Do not trust bundled `.89z` binaries: binaries from before ~2005 **often crash on the Titanium
   (HW3)**. Always recompile.
3. **ExtGraph 1.x → 2.x**: the values of `enum GrayColors` changed. Look for hard-coded colours
   (`grep -n "Gray.*2B(.*,[0-3],"`) and replace them with `COLOR_WHITE/LIGHTGRAY/DARKGRAY/BLACK`.
   Typical symptom: phantom collisions (a line ends up in the wrong plane). Real case:
   `games/puzzle_bobble` (the bubble stopped on the limit line; fixed at line 897).
4. Other traps of old code (patterns §11): **empty delay loops are deleted by -Os** (the game runs
   with no delay), ROM-base hardware detection answers "HW1" on the Titanium, hard-coded int-5
   start values, ghost-space launchers, TSRs.
5. Old warnings (`implicit declaration`, unused variables): do not "clean up" the original code
   beyond what is needed.

## OS patches: when are they needed?

A NOSTUB program built with a recent GCC4TI runs unpatched on the Titanium (AMS 3.10) and on the
TI-89 HW2. Patches are only for specific needs:

| Patch | Effect | When |
|---|---|---|
| HW3Patch 1.03 (Kevin Kofler), `tools/patches/hw3patch/hw3patch.89z` | disables RAM execution protection (HW2/HW3/HW4, AMS 2.00–3.10); permanent until the OS is reinstalled | TSRs, DLLs (FAT-Engine, Doom89…), kernels (PreOS), GCC nested-function trampolines |
| h220xTSR | same goal, RAM-resident, does not modify AMS (HW2) | non-permanent alternative |
| AMSpatch (L. Debroux), `tools/rom/TI89_AMS209_amspatch.89u` | TI-89 OS 2.09 pre-patched: no RAM/Flash execution protection, no ASM size limit, unsigned apps, +64 KB archive, English locked | the "asmpatch" the user remembered; emulator profile `TI_CALC=89` |
| tiosmod (https://github.com/debrouxl/tiosmod) | generic OS patcher (89/89T/92+/V200, AMS 2.05–3.10): the same unlocks plus AMS bug fixes (OSVRegisterTimer, contrast, HeapDeref, 0^0…); outputs xdelta/bsdiff/IPS diffs | to produce a patched Titanium OS; not used here yet |

**What HW3Patch buys a big game** (**verified** in TiEmu, Titanium AMS 3.10;
`experiments/heapcode/heaplow.c`, FFT 2026-11-10). Unpatched, code only runs where AMS put the
program: a heap block low in RAM freezes the Titanium. With HW3Patch (run `hw3patch()` once;
the TiEmu state `hw3` has it):
- **Code anywhere in RAM**: overlays/modules (position-independent images in archived data
  files, patterns § interrupts, "Position-independent modules") are copied into a `malloc`
  block instead of a zone reserved inside the program. FFT: program TTPack input
  64,787 → 56,193 bytes (the 64,936-byte ceiling gets 8.7 KB back); RAM unchanged (the block
  replaces the same bytes of program).
- **Several modules resident at once**, each in its own block: no image copy per switch
  (costs RAM, measure first).
- **Code shipped in data files** (e.g. a content pack adding its own rules without a new
  engine build) and **code generated at run time** (compiled sprites, specialised loops).
- DLLs, TSRs and GCC nested-function trampolines work.
Costs: the user must run the patch (an AMS reinstall removes it), so detect it and refuse
cleanly (GCC4TI's test, patterns § interrupts; FFT `campaign/launcher.c`), and say so in the
install notes. HW2 has its own +0x40000 mirror bypass; projects that need HW3Patch may drop
HW2. FFT's options and decisions: `games/fft/history/campaign/HW3PATCH_USES.md`.

Program size (**verified**, patterns §1): AMS 2.xx refuses programs above **24,576 bytes**
("ASAP or Exec string too long"); the Titanium (AMS 3.10) has no such limit, only 64 KB per variable.
Stay under 24 KB for the TI-89 by moving data into archived data files read in place, or build with
`-pack NAME` (compressed program + 1 KB launcher, verified on both models up to 60 KB).

Resources (TICT tutorials, game sources, sites): `docs/resources.md`.
