# TI-68k performance: writing fast code for a very slow machine

FFT native turn follow-up (2026-10-17, **datasheet CPU only**, not a new TiEmu run):
projected triangle/edge structs referenced through pointers avoid GCC4TI's per-corner
AMS `memcpy` calls. Eight full textured turns drop from a 2.564 s mean to 2.438 s
at 12 MHz (4.93%); all 32 PC/TI pictures stay identical. An opt-in 80x25 moving
scenery buffer, duplicated backwards into the existing 80x50 color/depth buffers
before native-resolution actors, reaches 1.890 s mean (26.31% total reduction),
with coarser vertical scenery/cover edges and unchanged settled views. No bulk RAM
increase. Simply making the triangle routine `noinline` was 2.6% slower and was
rejected. These are compiler/scene-specific results, not general speed guarantees.
Reproduction and scope: `games/fft/history/NATIVE_TEXTURED_TURNS.md`,
`make -C games/fft turn-texture-opt-bench`.

FFT planar/visibility follow-up (**verified in Titanium TiEmu**, 2026-10-17):
357 compatible affine triangle pairs become quads, 866 triangles to 509 candidate
surfaces; collapsed/nonconvex rounded quads fall back. Conservative facing lists
enumerate every legal pivot and anchor rounding phase. Direct left/right edge
assignment replaces scanline clear/min/max for convex contours. With native actors,
the same three textured 80x50 intermediate angles average 1.995 s datasheet CPU
(22.21% below the initial texture port), and **2.281-2.480 s elapsed in TiEmu**
(2.379 s mean, 30.27% below the initial 3.412 s). An optional 80x25 variant averages
1.571 s CPU and **1.847-1.964 s in TiEmu** (1.896 s mean), visibly coarser vertically.
Surface tables add 31,270 archived bytes read in place; no bulk TI heap increase.
Visibility-only is pixel-identical in 576 broad camera checks; merged interpolation
changes up to 499/16,000 moving pixels, settled views identical. The raster zone
falls from 7.99M to 5.71M cycles per intermediate frame. A trial gradient cache
was slower and removed. These are bounded MAP022 results, not hardware FPS or
general speed guarantees. Reproduction: `make -C games/fft turn-surface-bench`,
details `games/fft/history/SURFACE_TURNS.md`.

**Anisotropic sampling is not automatically faster** (**verified in Titanium TiEmu**,
FFT, 2026-10-17): 40x100 and 80x50 both draw 4,000 scenery pixels. Keeping identical
geometry/UVs/actors/three angles, 40x100 costs 2.291 s mean datasheet CPU versus
1.995 s (+14.86%), and 2.632-2.902 s in TiEmu versus 2.281-2.480 s (means 2.773 /
2.379 s, +16.6%). More rows raise scanline start/clip/gradient setup costs; raster work
is 6.81M versus 5.71M cycles per picture, expansion 0.192M versus 0.086M. Native actors
remain sharp; 4x1 scenery pixels keep vertical detail and lose horizontal detail.
Reuses the 500-byte color planes and 4,000-byte depth; 100-row edge scratch fits in
the background tail after projected vertices. The horizontal expand LUT was checked
against all 32,000 plane bits PC/TI; 576 camera pictures and 512 sequential frames
match. Reproduce `make -C games/fft turn-horizontal-bench`, see
`games/fft/history/HORIZONTAL_TURNS.md`. These are MAP022-specific observations, not FPS
predictions from pixel count alone.

FFT low-poly full-resolution control (**verified in Titanium TiEmu**, 2026-10-17):
the historical terrain turn rasterized 80x50 then expanded. A genuine 160x100 path
draws directly to the hidden planes, doubles projection/corner-height precision
and keeps depth-sort keys in the original world scale. Grow span bounds from 58 to
108 rows (+200 B work RAM), otherwise polygons spanning the LCD overflow the old
scratch. No extra frame/Z buffer or asset bank. Mean datasheet CPU is1.083 s per
three-angle/full-endpoint turn; internal 256 Hz TiEmu timing is1.273-1.355 s versus
selected 80x25 textured1.847-1.964 s. Terrain representation and moving actor cover
differ, so this is not an identical-mesh texture-off comparison. Both pass32 turn,
576 camera and512 sequential PC/TI pictures. See `games/fft/history/TURN_COMPARISON.md`.

**Presentation audit correction (verified in Titanium TiEmu, 2026-10-17):** matching
native framebuffer checksums and correct endpoints did not guarantee correct visible
animation order. The original low-poly recording shows steps2,1,3; its textured
comparison shows only1,2 before the destination. Numbered-frame native controls
reproduce the low-poly reversal, including with extra post-swap waits. Keeping fixed
grayscale plane addresses and copying finished planes with existing ExtGraph routines
restores1,2,3 in both comparison variants. The original timer totals remain measurements
of that original code path, not proof that its presentation was correct; do not reuse
them as timings of the copy control. No physical-calculator driver fault is established.
An independent42,240-corner oracle confirms both angular directions, and the original
32 PC/TI pictures and binary hash remain unchanged. Review native frame order separately
from rendering math; the GIF compositor now rejects missing or reversed moving pictures.

The TI-89 is a **Motorola 68000 at ~12 MHz** (HW2/HW3; 10 MHz on HW1), with no cache, no FPU, no
barrel shifter and a **16-bit data bus**. At 30 fps a frame has about **400,000 cycles**, shared
with the grayscale interrupt and AMS (on HW2+ the grayscale driver alone takes ~9 %, ~35k per
frame, invisible in TiEmu: patterns §3). Performance is a design constraint from the first line, not a
final polish: pick data structures, number formats and algorithms for this machine.

## 1. Measured costs (verified in TiEmu)

Measured with `experiments/bench/bench.c` (auto-int 1 as a 256 Hz clock, other interrupts
silenced, best of 2 runs, loop overhead subtracted), converted to cycles at 12 MHz. TiEmu uses
UAE's per-instruction cycle table (e.g. MULS/MULU fixed at 66 cycles, while a real 68000 takes
38–70), so read these as **orders of magnitude and ratios**, not exact cycle counts.

> **TiEmu undercounts `movem` and shifts** (**verified**, `experiments/bench/bench6.c`, loops of one
> instruction compared with the MC68000 datasheet): `move.l (a0)+,(a1)+` 23 (datasheet 20),
> `muls.w` 73 (70), `move.l #imm` + `divu.w` 164 (152) are right, but **`movem.l` costs ~12 cycles
> whatever the register count** (datasheet 12 + 8 per register: 44 for 4, 108 for 12) and
> **`lsl.l #8` costs 7 instead of 24** (the 2 cycles per bit are ignored); `lea abs` also looks
> cheaper. So every routine built on `movem` (ExtGraph copies, clears, scrolling, sprites) or on
> multi-bit shifts **looks faster in TiEmu than on a real calculator**. For such code, count
> cycles from the datasheet (`ti68k-asm.md` §3) and compare real-hardware estimates, not TiEmu
> ticks; TiEmu stays fine for code dominated by moves, multiplies, divisions and ROM calls.

| Operation | -Os | -O2 | Note |
|---|---|---|---|
| empty `for` loop, `long` counter | 24 | 30 | per iteration (`addq.l`, `cmp.l`, `bgt`) |
| 16×16→32 multiply (`(long)(short)x * s`) | **90** | **395** | `muls.w` at -Os; **-O2 turned it into a `__mulsi3` call** in the loop |
| 32×32 multiply (`long * long`) | 397 | 387 | always a library call (`__mulsi3`) |
| 16-bit unsigned divide | 196 | 195 | `divu.w` |
| 32-bit divide (`long / long`) | 510 | 498 | library call (`__divsi3`) |
| `long >> 4` | 24 | 24 | |
| float multiply + add | **~7,500** | ~7,700 | software floating point: ~300× an integer op |
| `grid[y][x]` read (row size 30) | 130 | 130 | index maths with `muls #30` |
| `*p++` read | 44 | 38 | pointer walk: 3× cheaper than 2D indexing |
| `DrawPix` (AMS ROM call) | 600 | 595 | |
| direct pixel XOR in LCD memory | 194 | 144 | 3–4× faster than `DrawPix` |
| `memcpy` of a 3840-byte screen | 23,400 | 23,400 | |
| ExtGraph `FastCopyScreen_R` | ~2,400 in TiEmu, **~17,500 real** | | `movem`-based: TiEmu undercounts it; real bus floor for 3840 bytes is 15,360; **~1.35× faster** than `memcpy` on hardware |
| `memset` of 3840 bytes | 15,900 | 15,900 | |
| ExtGraph `FastClearScreen_R` | ~1,500 in TiEmu, **~8,500 real** | | same caveat; real floor 7,680; ~1.9× faster than `memset` |

Second set (`experiments/bench/bench2.c`, -Os, HW3; techniques that compete in old sources):

| Operation | Cycles | Note |
|---|---|---|
| pixel OR, mask `0x80 >> (x & 7)`, offset `(y<<5)-(y<<1)` | 182 | variable shift: 6+2n cycles |
| pixel OR, mask from an 8-byte table | 200 | **slower** in TiEmu; on hardware the shift costs ~7 more cycles (TiEmu ignores the 2n), still slightly ahead |
| ExtGraph `EXT_SETPIX(p, x, y)` | **142** | `bset` with bit number `~x` (the 68000 takes memory bit numbers mod 8): no mask at all |
| AMS `DrawStr`, 20 characters (F_6x8, via `PortSet`) | 120,210 | ~6,000 per character |
| own pre-rendered font, one aligned `long` XOR per glyph row, 20 characters | **17,741** | **6.8× faster** than `DrawStr` |
| ExtGraph `ScrollUp160_R`, 100 lines, 1 pixel | 14,350 | |
| ExtGraph `ScrollLeft160_R`, 100 lines, 1 pixel | 19,350 | |
| grayscale frame: 2 × `FastCopyScreen_R` vs `GrayDBufToggleSync` | ~35,000 real vs 0 | but `…ToggleSync` **waits** for the next plane switch (~85/s): up to 1/85 s idle per frame (patterns §3) |

What it means for one frame (400k cycles at 30 fps):
- 2 plane copies with `FastCopyScreen_R` ≈ 35,000 real cycles (9 %); with `memcpy` ≈ 47,000 (12 %);
  copying only the visible 160×100 (20 bytes per row, Fischer's `movem.l` 5-register loop) ≈ 25,000.
- One float operation ≈ 7,500 cycles: 50 of them per frame eat the whole budget.
- One 32-bit division ≈ 500 cycles: fine at init, not per pixel.

## 2. Types: unsigned, and as small as the range allows

Checked in the code GCC4TI generates at -Os (`experiments/codegen/types.c`, **verified**):

| C code | Generated code | Lesson |
|---|---|---|
| `short x; x % 8` | `ext.l` + **`divs.w`** + `swap` (a full division, ~150 cycles) | signed `%` is a division |
| `unsigned short x; x % 8` | `and.w #7` (4 cycles) | **unsigned** `%` by 2ⁿ is an AND |
| `short x; x / 4` | test + branch + `addq` + `asr` | signed `/` needs a rounding fix-up |
| `unsigned short x; x / 4` | `lsr.w #2` | **unsigned** `/` by 2ⁿ is one shift |
| `short x; x >> 2` | `asr.w #2` | explicit shift: one instruction (rounds towards −∞) |
| `short x; x / 10` | `divs.w` | real division |
| `unsigned short x; x / 10` and `x % 10` | `mulu.w #52429` + `swap` + shift, remainder by `muls #10` | **unsigned** constant division: GCC already uses a reciprocal |
| `(unsigned short)(((unsigned long)x * 6554) >> 16)` | `mulu.w` + `clr.w` + `swap` | reciprocal: exact x/10 for 0 ≤ x ≤ 16388 |
| `short x; x * 30` | `muls.w #30` (66 cycles in TiEmu) | GCC does **not** use shifts for 16-bit |
| `(x << 5) - (x << 1)` or `long x; x * 30` | shifts + add/sub | write the shifts yourself |
| loop counter `unsigned char` vs `unsigned short` | identical code | small types do not speed up locals |
| `unsigned char a, b; return a + b;` | `add.b` + `and.w #255` | byte maths adds zero-extensions when promoted |
| `short` vs `long` operands | `.w` vs `.l` instructions, 2 bus accesses per `long` | 16 bits is the native size |

Rules:
- **Unsigned whenever the value cannot be negative** (indexes, sizes, counters, colours, tiles,
  coordinates kept on screen, angles): divisions and modulos by powers of two become single
  shifts/ANDs, range checks become one compare (`(unsigned short)(x - lo) < n`).
- **Signed values**: divide with an explicit `>>` (and accept rounding towards −∞) instead of `/`.
- **Smallest type for storage** (arrays, tables, structs, level data, sprites): `unsigned char`
  / `signed char` halve the memory of `short` and a byte read costs the same bus cycle as a word
  read. RAM is tight: about 188 KB of user RAM on both models (TI specification).
- **16-bit types for computations and locals** (`short`/`unsigned short`): it is the CPU's native
  size; byte locals bring nothing and byte arithmetic adds extensions.
- **`long` only when the range needs it** (scores, 32-bit timers, intermediate products): `long`
  multiply/divide are library calls (400–500 cycles).
- `int` is 16 bits here (`-mshort`), but write `short` so the intent is explicit.
- Use `unsigned char` for 8-bit angles (0–255 = one full turn): wrapping is free.

## 3. Lookup tables instead of computing

Compute once on the PC, store as `static const` data, read at run time. `tools/bin/ti-table`
generates the C code and picks the smallest type automatically:

```sh
tools/bin/ti-table sin atan > tables.h        # sin_tab[256] (signed char, ×127), atan_tab[65]
tools/bin/ti-table recip --n 64 > recip.h     # recip_tab[d] = ceil(2^15/d), exactness range in comment
tools/bin/ti-table row --n 100 > rows.h       # row_tab[y] = y*30 (LCD row offsets)
tools/bin/ti-table sqrt > sqrt.h              # isqrt(0..255)
```

- **Trigonometry**: one 256-entry sine table in `signed char` (256 bytes) covers everything
  (the old sources — Puzzle Bobble, the 3D tutorials, edit3d, Pong — all carry the same pair of
  `int` tables ×128, 1 KB; ISS89 uses degree tables `char[360]`: both worse):
  `#define SIN(a) sin_tab[(unsigned char)(a)]`, `#define COS(a) sin_tab[(unsigned char)((a) + 64)]`.
- **Rotation** of a point (x, y) by angle a (values ×127, so `>> 7` ≈ divide by 128, 0.8 % smaller):
  ```c
  short xr = (x * COS(a) - y * SIN(a)) >> 7;   // 16×16 products: muls.w, no float, no divide
  short yr = (x * SIN(a) + y * COS(a)) >> 7;
  ```
  For sprites, **pre-rotate** them offline (8 or 16 directions) instead of rotating pixels at run time.
- **atan2 with 8-bit angles** from a first-octant table (one `divu.w` per call, **verified** on 7
  vectors in `experiments/tables/rot.c`):
  ```c
  static unsigned char atan2_8(short x, short y)          // |x|, |y| < 1024; 0 = +x, 64 = +y
  {
      unsigned short ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
      unsigned char a;
      if (ax == 0 && ay == 0) return 0;
      if (ax >= ay) a = atan_tab[(unsigned short)(ay << 6) / ax];
      else          a = 64 - atan_tab[(unsigned short)(ax << 6) / ay];
      if (x < 0) a = 128 - a;
      if (y < 0) a = -a;
      return a;
  }
  ```
- **Divisions by a variable in a known small range**: `x / d` = `(x * recip_tab[d]) >> 15`
  (`mulu` instead of `divu`); `ti-table` prints the range of x for which it is exact
  (x ≤ 4693 for d < 16 with SHIFT=15).
- **Row offsets / multiplications by a constant**: `row_tab[y]` instead of `y * 30`.
- Also worth tabulating: perspective (1/z) for Mode 7 or raycasting, sprite masks, bit counts
  (`popcount[256]`), gamma/fade ramps, "next state" tables for automata, key→action maps.
- Tables cost memory: choose the size (entries × type) for the precision you really need.
- Demo: `experiments/tables/rot.c` rotates a square from `sin_tab` with ExtGraph double buffering
  at **170 fps** in black and white (clear + 4 corners + 4 lines + text + copy), **verified**.

## 4. Arithmetic

- **Multiply**: the only hardware multiply is 16×16→32 (`muls.w`/`mulu.w`, 38–70 cycles on real
  hardware). Write it so that both operands are visibly 16-bit: `(long)(short)a * (short)b`.
- **Trap (verified in the asm, `experiments/bench/bench3.c`)**: GCC 4.1 emits `muls.w` for
  `(long)a * b` only when each operand is used once. As soon as one `short` feeds **two or more**
  widening products (`(long)x * r` and `(long)y * r`, a matrix row, a shared scale), it widens it
  to `long` once and calls `__mulsi3` for every product. Measured: a projection with a shared
  reciprocal costs 968 cycles in plain C, 341 with `muls16`, 490 with two divisions: the "optimised"
  C version is slower than dividing. Use `muls16()` for every widening product in hot code, or keep
  the product in 16 bits when the range allows (`short * short` → `short`, one `muls.w`).
- **Check the assembly of hot loops** (`tigcc -Os -S file.c`, or with the flags you build with)
  for `__mulsi3`, `__divsi3`, `__udivsi3`, `__modsi3` and float helpers (`__mulbf3`, `__addbf3`…).
  If GCC picked a library call where a 16-bit instruction would do, force it:
  ```c
  static inline long muls16(short a, short b)   // always a single muls.w (verified at -Os and -O2)
  { long r; asm("muls.w %2,%0" : "=d"(r) : "0"(a), "dmi"(b)); return r; }
  ```
- Measured 3D costs (**verified**, HW3, all inputs varying; cycles per vertex): three chained
  per-axis rotations 1,706; one 3×3 matrix with `muls16` 1,095; the same matrix with 16-bit products
  1,001 (valid while |coordinate| × 127 × 3 < 32768, i.e. |coord| < 86); edit3d-style `long` matrix
  3,734. Projection of one vertex: two `divs.w` 490, reciprocal table + `muls16` 341.
- **32/16 division in one instruction** when the dividend needs 32 bits (`(long)x * scale / z`):
  ```c
  static inline short divs32_16(long n, short d)   // quotient must fit 16 bits (else garbage)
  { asm("divs.w %1,%0" : "+d"(n) : "dmi"(d)); return (short)n; }
  ```
  **Verified** (bench3, HW3, one vertex = 2 products + 2 divisions): `long / long` in C (X3D style,
  2 × `__divsi3`) 1,259 cycles, `divs32_16(muls16(x, s), z)` **623**, reciprocal table 341. Range-
  check or clip first (near plane, screen bounds) so the quotient cannot overflow.
- **Constant multiplies**: write shifts and adds (`(y << 5) - (y << 1)` for ×30), or use a table.
- **Never divide in a loop.** Powers of two: shifts on unsigned values (§2). Constant divisor:
  reciprocal multiply (`x / 10` = `(x * 6554UL) >> 16`, exact for 0 ≤ x ≤ 16388). Variable divisor
  in a small range: `recip_tab` (§3). `%` by a power of two: `& (n - 1)` on an unsigned value.
- **No floats at run time.** Use fixed point (patterns doc): positions `<< 4` or `<< 8`, angles
  0–255 in an `unsigned char`, trig from tables (§3). Floats are acceptable once at start-up.
- Prefer squared distances to `sqrt`; if a distance is needed, use an integer approximation
  (e.g. `max + min/2`, error ~12 %) or `sqrt_tab`. Better: **alpha max plus beta min**
  `mx + (mn >> 2) + (mn >> 3)` (max error ~6.8 %), 122 cycles measured (bench7).
- **`long / unsigned short` is two library calls** (`__umodsi3` + `__udivsi3`, verified in the asm,
  `experiments/codegen/traps.c`), while `unsigned short / unsigned short` with `%` of the same
  operands is **one** `divu.w` (quotient and remainder together). Keep dividends 16-bit, or use
  `divs32_16` above (quotient must fit 16 bits).
- **Random number in `[0, n)` without division** (Lemire's fastrange, ACM TOMACS 2019):
  `((unsigned long)r * n) >> 16` on a 16-bit random `r` compiles to `mulu.w` + `clr.w` + `swap`:
  107 cycles vs 202 for `r % n` (bench7). Slightly biased (bias < n/65536), fine for games.
- **Randomness, measured (bench7, TiEmu, cycles per call incl. the call)**: `random(100)` 499;
  16-bit Galois LFSR `lf = (lf >> 1) ^ (-(lf & 1) & 0xB400)` 74 (period 65535, weakest);
  wyhash16 `w += 0xfc15; h = (unsigned long)w * 0x2ab; return (h >> 16) ^ h` 132 (one `mulu.w`, good
  quality, shift-free: the figure is exact on hardware); xorshift16 `x ^= x << 7; x ^= x >> 9;
  x ^= x << 8` 141 in TiEmu, ~190 real (24 shifted bits); Marsaglia MWC 2×16 286 (period ~2^60).
  Default: **wyhash16**, or the LFSR for particles. Seed it once, save the state in save files.

## 5. Memory access and loops

- Walk arrays with **pointers** (`*p++`, `p += stride`) instead of recomputing `a[y][x]`
  (3× faster measured). Keep row strides as powers of two when you design your own buffers
  (32 instead of 30 → a shift instead of a multiply), except for the LCD layout, which is fixed.
- **Count down with a 16-bit counter** in hot loops. Which form gives `dbra` (10 cycles), verified in
  the asm at -Os (`experiments/codegen/dbra.c`): `while (n--)` with a `short` or `unsigned short n`
  → `dbra`; `for (i = n - 1; i >= 0; i--)` → `subq` + `bpl` (12–14); `do … while (--n)` → `subq` +
  `bne`; counting up `for (i = 0; i < 100; i++) p[i] = 0` → a **32-bit** index, `addq.l` + `moveq`
  + `cmp.l` + indexed store every iteration (worst). Write `while (n--) *p++ = …;`.
- Move data as `long` words when you can (fewer instructions even on a 16-bit bus); `short` and
  `long` accesses **must be even-aligned** (odd address = Address Error crash).
- **GCC4TI folds `*q++ = *p++` runs into `move.l d(An),d(An)`** (measured with ti3ds-pc's
  profiler, datasheet cycles, 2026-12-04): five long words then `p += 10` became five indexed
  moves and two `lea` -- 32 cycles a long word instead of 20 for `(An)+,(An)+`, and a 160-pixel
  row copy lost to AMS `memcpy` (6.2 cycles a byte). An empty
  `asm("" : "+a"(p), "+a"(q));` after the moves emits no instruction but keeps both pointers in
  address registers, and GCC then writes `move.l (a0)+,(a1)+` x5, two `lea`, `dbra`: 126
  cycles a row (`present_rows`, `runtime/platform-ti68k/rt_ti.c`). Check the `.s`.
- Hoist invariant work out of loops yourself: GCC 4.1 does not always do it, and at -O2 it may
  "optimise" in the wrong direction (the multiply above).
- Unroll only the innermost, hottest loops, and only a little (×2/×4): code size is limited too.
- **Keep a big struct's fields under 32 KB of offset** (measured, FFT Gariland's `Work`, GCC4TI
  -Os, 2026-10-14): `p->field` uses `d16(An)` only up to +32,767; fields further down need a
  computed address, at every access. Doubling a 5 KB HUD cache in the middle of the struct pushed
  the AI's arrays past it and grew the code by 1.2 KB (`ai_think` alone +480 bytes); moving the
  big caches to the struct's end gave it back. Put big buffers reached through a pointer last.
- Keep hot globals together; ExtGraph's docs mention `-freg-relative-a4` / global register
  variables as the fastest way to reach globals (advanced: read the docs before using it).

## 6. Calls, ROM calls and libraries

- Function calls cost a `jsr`/`rts` plus stack traffic: make small hot helpers `static inline`.
- Register parameters are faster: `-mregparm` (all user functions), or
  `__attribute__((__regparm__))` per function. **Prefer ExtGraph's `_R` variants**, which take
  their parameters in registers and are faster and smaller than the `__stkparm__` ones.
- **AMS ROM calls are slow in loops** (`DrawPix` 600 cycles, `DrawLine`, `DrawStr`, `printf`…):
  use ExtGraph (`Fast*`, sprites) or direct memory writes in the game loop. ROM calls are fine
  for menus and static screens.
- The library `memcpy`/`memset` are ~10× slower than ExtGraph on screen-sized blocks (measured):
  use `FastCopyScreen_R`, `FastClearScreen_R` and friends there.
  A 160x100 picture kept in 20-byte rows goes into a 240-pixel plane with
  `FastCopyScreen160to240_R(rows, src, dst)` (movem): 22k cycles for both planes of 100 rows,
  against ~40k for the C loop of `move.l d(An),d(An)` it replaced (FFT `screen_scene`, datasheet cycles,
  2026-12-04).
- **Dispatch in interpreters and state machines** (**verified**, `experiments/bench/bench4.c`, toy
  VM with 8 opcodes, cycles per executed opcode including the loop): dense `switch` 136, function-
  pointer table 152, GCC computed goto (`goto *lbl[op]`) 130. Keep the `switch` (small cases inline
  their work in registers; a pointer call loses that). Only hand asm does much better: gb68k's
  threaded dispatch costs ~26 cycles (`ti68k-asm.md` §4).

## 7. Graphics

- **Runtime primitive costs** (`runtime/tests/rbench.c`, HW3 TiEmu cycles per call, grey,
  **verified**): full-screen TileMap (`DrawPlane`, 272×160 buffer, no refresh) 81k; the same
  11×7 view drawn tile by tile with `GrayClipSprite16_RPLC_R` 254k (**3× slower**: use the
  engine); masked grey 16×16 sprite ~4.6k, 8×8 ~2.7k (clipped routines); `GrayFastFillRect_R`
  160×100 37k; `GrayClearScreen2B_R` 3.3k (TiEmu; `movem`, ~17k real); 6 characters of text
  through AMS `DrawStr` + `PortSet` on two planes 92k (F_4x6) / 75k (F_6x8), with the in-place
  font and one `long` OR per row 9.7k / 11.4k (**~8× faster**).
- **A 32-wide masked grey sprite costs 28 % less than the two 16-wide halves it replaces**
  (**verified**, `runtime/tests/rbench.c` cases 8/9/10 under `ti-cycles`, datasheet counts, so
  the shifts TiEmu undercounts are included). Thirteen masked grey sprites of 28 rows at an odd
  x: 16 wide 98,936 cycles (7,610 each), 32 wide 142,214 (10,940 each), and the same area as
  two 16-wide calls 197,230 (15,172 per pair). So one `GrayClipSprite32_MASK_R` saves 4,232
  cycles over two `GrayClipSprite16_MASK_R`, not half of them: most of the cost is the per-row
  shift into the destination, which a wider sprite still pays. Calibration: ten masked grey
  16x16 cost 47,094 (4,709 each), matching the ~4.6k measured in TiEmu above.
  **Use a wider sprite when the art allows it, but do not expect it to halve anything.**
- **Keeping a sprite shifted and blitting it on word boundaries is 3x faster than ExtGraph's
  clipped call** (**verified**, same harness, cases 10 to 13, thirteen 32x28 masked grey sprites
  at an odd x). A 32-wide sprite shifted to an arbitrary x spans three words; hold those rows in
  a scratch buffer and write them yourself:

  | per body | cycles | each |
  |:--|---:|---:|
  | two `GrayClipSprite16_MASK_R` (today's two strips) | 197,456 | 15,189 |
  | three words, `(dest & mask) \| data` per word per plane | 114,272 | 8,790 |
  | the first two words as one `long`, the third a word | 89,342 | 6,872 |
  | the same, writing the solid middle `long` without reading it | 65,948 | 5,073 |

  The long form is the honest general number (**2.2x**); the solid form applies only to rows
  whose middle long is fully opaque, which a body's silhouette gives for most of its rows
  (**3x**). The 68000 allows a `long` access at any even address, so a word-aligned destination
  is enough. This is the pre-shift idea of §13 without its 16x memory: re-shift only when
  `x & 15`, the picture or the flags change, which for a walking actor on a still camera is
  rare. The cost is the scratch buffer, 28 rows x 3 planes x 6 bytes = 504 bytes per actor, and
  doing your own clipping, which the ExtGraph call did for you.
- **Per-call overhead dominates small `draw_rect`s: draw repeated shapes as sprites** (**verified**,
  `games/flappy/`, Titanium TiEmu): a Flappy frame with 4 pipes drawn as 6-colour stripes (28
  `draw_rect` per pipe) plus the game-over panel cost 431k cycles; with each pipe half as one
  opaque 16-px sprite of identical rows (`RtSprite` mask `RT_NULL`, `h` set per call) and the caps
  as one masked 32-px sprite, 244k; a playing frame with 3 pipes, 158k. Same for a scrolling
  striped band: six 32x4 opaque sprites instead of 20 rects.
- **Non-16-px tiles: draw them in byte-aligned groups, and cache the static screen** (`ti-cycles`
  datasheet counts, `games/desolate/`, 1.5× of a TI-83 game: 12×12 tiles at x = 8 + 12c): a
  generic any-x blit (12-bit row shifted into a `long`, three masked byte writes) cost 1.22M
  cycles for the 96 tiles of a screen (two planes); two tiles side by side are exactly 3 whole
  bytes, so per pair row `p[0] = a0; p[1] = a1 | b0 >> 4; p[2] = b0 << 4 | b1 >> 4` from tiles
  stored as bytes: 212k (**5.7× faster**; with `u16` rows GCC's `lsr.w #8/#12` kept it at 317k).
  The room is composed once into a private plane pair (on changes only) and copied each frame
  with unrolled `long` moves: 45k, a whole play frame 59k with the hero sprite.
- **`RT_BENCH` renders the final state**: pick the scenario and the `BENCH` count so that this
  state is the worst case (an autopilot that died and restarted measured an empty screen:
  100k instead of the real cost). Check the state with the same `--scenario N --frames BENCH
  --shot` on the PC first.

- **Shifted full-view copy in C: one `long` read per destination word** (`ti-cycles`
  datasheet counts, Minish 70% view, 160x100, two planes): rebuilding a 32-bit
  accumulator per word (`acc = acc << 16 | *s++; *d++ = acc << sh >> 16`) cost 183k
  cycles; reading `*(u32 *)(row + k)` at each word's even address and shifting it
  once (`<< sh >> 16` for sh <= 8, `>> (16 - sh)` above) cost 128k (**-30%**,
  ~64 cycles per word), unrolled over the ten words of a row. Same pixels. Alundra village
  (stride `iwb`): 149k → 110k.
- **Precompose static HUD text and aligned counters** (headless PC/TI verified,
  Minish M4): the existing 66x8 label uses two aligned `long` row copies plus a
  two-pixel masked clear, rather than shifting every AMS glyph on both planes.
  Three hearts are thirteen precomputed 32x8 rows, also copied in place. With
  pre-shifted rocks/bush deltas, the normal dense combat case drops from385638
  to352332 datasheet cycles. This is a combined frame result, including state
  hashes, not an isolated text-blitter measurement. At70%, sixteen pre-shifts
  of twenty small enemy poses fit a48908-byte archived bank; shared clipped
  fallbacks and pointer/clip-mask reuse in foreground restoration keep its
  dense peak at342646 cycles. Hardware grayscale cost is excluded.

- **Pixels**: `EXT_SETPIX`/`EXT_CLRPIX`/`EXT_XORPIX`/`EXT_GETPIX` (ExtGraph) are the fastest
  single-pixel writes (measured above). For lines and walks, step the address and mask instead of
  recomputing them: `EXT_PIXLEFT_AM`/`EXT_PIXRIGHT_AM` (`ror.b #1,m; bcc; addq #1,a`) and
  `EXT_PIXUP`/`EXT_PIXDOWN` (`a -= 30`). Lines: `FastDrawLine_R`/`FastLine_Draw_R` (asm) and
  `ClipLine_R` for lines that may leave the screen (a home-made Bresenham that tests bounds per
  pixel walks the whole off-screen length). Triangles: `FilledTriangle_R` /
  `GrayFilledTriangle_R` with the `DrawSpan_*_R` callbacks instead of a home-made filler.
- **Anything up to 16 pixels wide at any x: one aligned `long` read-modify-write per row.** Take
  the word-aligned address `row + ((x >> 3) & ~1)` and shift by `24 - (x & 15)` (for a
  left-aligned byte) or `16 - (x & 15)` (for a word): the glyph never needs splitting, no mask
  table, and the address is always even (a `long` at `x >> 3` is odd half the time: Address Error).
  This is how TICT S1P6, TI-Chess and TICT-Explorer draw text, and how ExtGraph's `Sprite16` works.
- **Text in the game loop**: pre-render the AMS font once into your own table, then draw it with
  the rule above (6.8× faster than `DrawStr`, **verified**):
  ```c
  static unsigned char font[256 * 8];              // 1 byte per row, glyph left-aligned
  FontSetSys(F_6x8); PortSet(font, 7, 256 * 8 - 1); ClrScr();
  for (k = 0; k < 256; k++) DrawChar(0, k << 3, k, A_REPLACE);
  PortRestore();
  // draw: unsigned long *p = (unsigned long *)(row + ((x >> 3) & ~1)); short sh = 24 - (x & 15);
  //       for 8 rows: *p ^= (unsigned long)*g++ << sh; p = (unsigned long *)((char *)p + 30);
  ```
  (full routine: `font_xor` in `experiments/bench/bench2.c`; F_4x6 glyphs are proportional: keep a
  width table in `unsigned char`). Do not pull fonts out of the ROM at hard-coded offsets (TICT
  S1P6, TI-Chess): they differ between AMS versions.
- **Or read the AMS fonts in place, the documented way** (**verified** identical to `DrawStr`, AMS
  2.09 HW2 and AMS 3.10 HW3, `experiments/fonts/amsfont.c`; needs `MIN_AMS 200`): no 2 KB table.
  ```c
  pFrame fr = 0xFF000000UL; short app = EV_runningApp; const unsigned char *font[3];
  if (app) fr = *(pFrame *)((char *)HeapDeref(app) + 20);        // running app's ACB.pFrame
  OO_CondGetAttr(fr, OO_SFONT + k, (void **)&font[k]);           // k = F_4x6, F_6x8, F_8x10
  ```
  Formats: F_4x6 = 6 bytes per char `[advance width][5 rows]` (proportional); F_6x8 = 8 bytes, 6-px
  advance; F_8x10 = 10 bytes, 8-px advance; each row a left-aligned byte, glyph at `font + c * size`.
  AMS draws 4x6 'g' one row lower (descender): the in-place data has it at the same place, draw
  one row below if you want the AMS look. TICT/Fischer's `FS_DrawString.s` uses this, with a
  cheaper write rule: if `(x & 15) <= 8` the byte fits in the word, `or.w (byte << (8 - (x&15)))`,
  else `swap` + `lsr.l` by at most 8 and `or.l` (shift ≤ 8 instead of up to 24). It draws 'g' too
  low on the HUD row and overflowed the plane (Hockey's state-corruption bug): leave a guard row.
- **Scrolling**: `ScrollUp160_R`/`ScrollDown160_R`/`ScrollLeft160_R`/`ScrollRight160_R` (160
  variants skip the 10 invisible bytes per row: a third less work than 240-wide routines such as
  TICT S1P8's `roxl.w` loop). A full 1-pixel scroll of both planes costs ~30–40k cycles (TiEmu
  count: more on hardware, §1). **Never call a 1-pixel scroll n times for n pixels** (ExciteBike
  scrolls 3× per frame at 3 px/frame: ~170k cycles, 40 % of a 30 fps frame); for a
  scrolling world, scroll by redrawing tiles (tilemap engine) or scroll in 8-pixel steps and draw
  only the new edge (Tunnel, Falldown).
- **Grayscale double buffering: GrayDBuf** (patterns §3) instead of copying two planes per frame.
  **Verified in TiEmu, FFT cached inspection (2026-10-16):** a 32 FPS frame limiter plus
  `GrayDBufToggleSync` displayed only 28.3–28.5 FPS in views whose raw animated render
  capacity was 36.4–40.9 FPS. Two faster views displayed 32.0 FPS. Therefore
  `min(frame_cap, CPU_capacity)` is only a ceiling: measure the complete loop, including
  synchronization waits and input. Flat/textured cached backgrounds had identical raw
  rates and datasheet cycle counts with the same actors. Evidence: `games/fft/history/SCENERY_FPS.md`.
- **Cached attack shots do not make camera travel cheap** (FFT, verified with `ti-cycles`,
  not TiEmu, 2026-10-16): cached attack frames average 271–305k cycles, but rebuilding each
  half-resolution camera sample costs ~16.7M. A target-centered rectangle transition can
  keep one 20.8–27.4M-cycle view preparation under its closed title card and reuse that view
  through the attack. Report the remaining 1.9–2.5 s CPU-estimated preparation delay as
  well as the warm frame rate; a uniform-speed PC GIF would hide it. The diagnostic omits
  ISO UI restoration, so its return timing cannot establish full-game cadence.
  The rectangle alternative was later rejected for the FFT visual review; the user chose
  geometric low-poly movement again. Its cost still needs addressing before release.
  Evidence: `games/fft/history/ATTACK_CAMERA.md`.
- **Scrolling tile worlds: ExtGraph's TileMap engine** (J. Richard-Foy, `tools/extgraph/lib/tilemap.h`
  + `tilemap.a`, docs `tools/extgraph/DOCS/Tilemap/English/`; **verified** HW2 and HW3,
  `experiments/tilemap/tmdemo.c`: a 512×320 grey map scrolling diagonally plus 6 sprites at 81 fps,
  capped by `GrayDBufToggleSync`). `tilemap.a` is not linked by default: add it to the command line
  (`ti-cc -o g g.c ../../tools/extgraph/lib/tilemap.a`).
  ```c
  static unsigned char map[MH][MW];                  // tile numbers (…B types; …W = short)
  static unsigned short tiles[N][32];                // grey 16×16 tiles, rows interlaced
  char *big = malloc(GRAY_BIG_VSCREEN_SIZE);         // 272×160 ×2 planes = 10,880 bytes
  Plane pl = { map, MW, tiles, big, 0, 0, 1 };       // force_update = 1 at start / after edits
  DrawPlane(cam_x, cam_y, &pl, GrayDBufGetHiddenPlane(DARK_PLANE), TM_GRPLC89, TM_G16B);
  ```
  - How it works: tiles are copied word-aligned into the big buffer (screen + 32-pixel margin),
    rebuilt only when the view leaves the margin; each frame the buffer is blitted with a 0–31
    pixel offset (the only shifting). `RPLC` needs no clear; `…89` modes draw only 160×100.
  - **Grey destination = both planes contiguous, first plane first**: with GrayDBuf the **dark
    hidden plane sits 3840 bytes *before* the light one** (measured on HW2 and HW3, both buffers;
    also for `GrayGetPlane`). So pass the dark plane as destination and interlace tile rows as
    **(dark row, light row)**. No plane copy needed.
  - Map ≥ 15×8 tiles (16×16) or 30×16 (8×8). Modes `RPLC`, `OR`, `MASK`, `TRANW`/`TRANB` (white or
    black transparent); animated planes (`AnimatedPlane`, `TM_GA16B`: matrix holds animation
    numbers, `tabanim[step][anim]` the tiles); `Draw[Gray]BufferWithShifts…` takes per-line x
    shifts and line steps (water, heat waves, cheap Mode-7-like effects, ExtGraph `demo16`).
  - Cost not measured: the engine is `movem`-heavy, which TiEmu undercounts (§1).
- **Pre-shifted sprites** (ExtGraph `preshift.h`, in `extgraph.a`; **verified** drawing on HW2/HW3
  in the same demo). Drawing a 16-pixel sprite at x = 5 means shifting every row by 5 bits and
  splitting it over two words, every frame. Pre-shifting does it **once at start-up**: keep copies of
  the sprite already shifted to each sub-word position, then drawing is a plain OR of 32-bit rows.
  ExtGraph stores the 8 even shifts ("semi-pre-shifted", an odd x costs one `ror.l #1` per row):
  ```c
  unsigned long *ps = malloc(SIZE_OF_PGSPRITE16x16);   // 1,024 bytes (grey) vs 64 for the sprite
  PreshiftGrayISprite16x16(sprite_interlaced, ps);     // B/W: PreshiftSprite16x16, 512 bytes
  GrayPSprite16x16_OR_R(x, y, ps, light, dark);        // also _XOR_R; B/W PSprite16x16_OR_R
  ```
  16× the memory, 16×16 only, OR/XOR only (no masked mode), **no clipping** (keep x ≤ 208,
  y ≤ 112: use a guard band). Worth it for many copies of a few sprites (bullets, particles,
  shmup enemies) over a background you redraw anyway; the saved work is exactly the shifts that
  TiEmu undercounts, so the real gain is larger than TiEmu shows.
  **Headless verified, masked alternative (Yoshi coins/eggs):** for repeated8px
  sprites, bake all16 sub-word positions as interleaved32-bit light/dark/mask
  rows. A C blit writes `(destination & mask) | pixels` to aligned word-based
  addresses; transparent padding preserves neighboring art. Use the ordinary
  ExtGraph path for partially clipped sprites. Five10-row poses padded to16
  rows cost15360 external bank bytes. Pixel checks match PC across all scroll
  offsets; this plus coin X bins and pointer loops reduced the full dense
  scene from226950 to209572 datasheet cycles. That is a combined-game result,
  not an isolated primitive speedup; hardware grayscale is excluded.
- **Big destructible bitmap worlds** (Worms68k): store each plane **column-major** in 32-pixel
  strips (`buf[(x >> 5) * H + y]`, bit `31 - (x & 31)`): a strip is a valid ExtGraph 32-wide sprite,
  so the visible window is ~6 `ClipSprite32_OR_R` calls per plane, clipped for free
  (`ti68k-game-techniques.md` §10).
- **Save/restore under sprites instead of redrawing the background** (Sumo, "~20 fps" gained):
  before drawing each sprite, save the area under it from both planes (`SpriteX8Get_R`), next frame
  put it back (`SpriteX8_RPLC_R`, or BLIT with an all-zero mask) **in reverse draw order** (the
  second saved area contains the first sprite), and redraw the full background only on camera moves
  or animations (`Force_Update`). Needs one persistent back buffer (page flipping would need one
  set of saved areas per buffer), then a partial 160×100 copy to the visible planes.
- **Keep the HUD out of the scroll**: bake the static HUD rows into the background layer and scroll
  only the play rows (ExciteBike: rows 5–100, "~8 fps"); redraw only the numbers that change, when
  they change (Sumo redraws its timer only when the seconds change; Hockey's 3 `sprintf` per frame
  are the anti-pattern).
- **Scrolling a strip with an incoming column** without a hidden margin (ExciteBike, 92+ path):
  after `ScrollLeft160_R`, OR the new tile column `strip >> (x & 7)` into the last visible byte of
  each row every frame: OR is idempotent and last frame's bits have shifted into place.
- **Parallax band from one tile**: rotate the 16 words of one 16×16 tile by a pixel each frame
  (about 32 word operations) and fill the band with it (Sumo tournament screen).
- **Wavy / distortion effects during the copy**: shift each row by a small offset from a triangle
  table while copying hidden → visible (Sumo, Hockey menus): no extra pass.
- **Two tile maps for animated crowds**: build `map[2][h][w]` once with the animated tiles out of
  phase (`map[i] = t`, `map[!i] = t + 1`, `i` random per cell); animate by drawing the other map.
- **Self-erasing points** (TICT starfield): each particle stores the byte offset and bit number it
  was drawn at; per frame `bclr` the old one, `bset` the new one. No screen clear at all: the cost
  is proportional to the number of particles, not to the screen size.
- Region full/empty tests: compare aligned `long`s (or `long long`s) against 0 / −1 instead of
  testing pixels.

- **Draw only what changes.** Redraw the background under moving sprites (ExtGraph
  `FastGetBkgrnd*`/`FastPutBkgrnd*`), update the HUD only when a value changes (Puzzle Bobble's
  `score_refresh` flag), use dirty rectangles instead of full-screen redraws.
- Prefer sprite routines to pixel loops, and the non-clipped `Fast…`/`Sprite…` routines when you
  can guarantee coordinates are on screen (clipping costs; ExtGraph notes that clipped 32-pixel
  sprites get slow near the left and right edges).
- **Preshifted sprites** (`preshift.h`) trade memory for speed: 8 pre-rotated copies remove the
  per-pixel shifting.
- **Tilemap engine** (`tilemap.h`/`tilemap.a`, ExtGraph) for scrolling worlds; it needs the forked
  grayscale support `tools/extgraph/lib/gray.o` for double buffering.
- Grayscale has a cost: its auto-int 1 handler runs 256 times per second and each frame needs two
  planes to be drawn and copied. Use black and white when the game does not need grays.
- On the TI-89 only 160×100 pixels are visible: avoid spending time on the rest of the 240×128
  buffer (ExtGraph has 160-column variants such as `FastCopyScreen160to240_R`,
  `FastFillRect160_R`; read their prototypes in `extgraph.h` before use).

## 8. Game-loop strategy and heuristics

- **Budget per frame**: decide a frame rate (20–30 fps) and give each subsystem a budget; show a
  tick counter on screen during development to see the real frame time.
- **Fixed timestep driven by the timer** (patterns doc), with frame skipping for drawing when
  late: the game keeps the same speed on HW1/HW2/HW3.
- **Spread expensive work over frames**: AI every 2nd–4th frame, pathfinding a few nodes per frame,
  collision checks for distant objects less often. Time-slice anything longer than a frame.
- **Think while the picture stands still** (measured with `ti-cycles`, `games/fft` milestone 20):
  when a busy scene's render alone takes ~300k of the ~360k budget, a computation of ~1 M
  cycles (FFT's AI turn) gets no room by time-slicing. Stop the animation clocks, draw until two
  frames in a row have the same checksum of the planes, then skip the drawing: both
  double buffers hold the same picture, so the flips show nothing moving, and the work gets
  the whole frame, a bounded step per frame (resumable loops, a work budget counted in units
  calibrated by `ti-cycles` zones). FFT's AI: 5 frames a turn, steps of at most 270k.
  The checksum: the 160 x 100 visible rows only (not the 240 x 128 plane), two sums (Fletcher),
  ~25k; `h = rol(h, 1) ^ l ^ d * 3` over the whole plane was 163k (GCC made the rotation a
  31-bit `ror.l`, 70 cycles, and the `* 3` a `__mulsi3` call).
  **Superseded for FFT's AI (2026-12-14, ti3ds-pc, datasheet cycles):** the user wants the units
  to keep breathing while an AI thinks. Every picture is drawn now, up to four steps a frame:
  Gariland's THINK takes 49-56 emulated frames instead of 63-76, inside the same 1.5 s pause, at
  ~20 pictures a second instead of ~7. The cost is the game-frame count: a two-minute AI battle
  runs 20.96 game frames a second against 23.0 (the skipped frames were cheap), 21.4 with one
  step a frame -- the drawing, not the steps, is what costs. With the three items below, 22.95.
- **Answer the press, spend the idle frames** (FFT, 2026-12-14, ti3ds-pc, datasheet cycles):
  what the player triggers over and over must show at once; the work behind it goes into the
  frames where nothing is pressed. FFT's Move reach was computed whole in [ENTER]'s frame
  (then ~180k of rings): it is now computed after 8 idle frames of the turn menu, keyed by
  the unit and the highlight sequence (`hl_seq`, cleared at each map bind: a cache that
  survives from one PC test battle to the next walked units with a stale reach), and
  [ENTER] only composes the rings: 8 -> 5-6 emulated frames. The next unit's plate after
  Wait: 35 -> 14 frames.
- **Sort the draw order from the previous frame's** (same game): the units' depth order barely
  changes from one frame to the next, so an insertion sort started from last frame's order is
  one pass (n compares) instead of rebuilding it; ties broken by index so the order is stable.
- **Small per-frame loops in asm pay even when short**: FFT's water glints (a few hundred
  points tested against the screen, a mask OR'd in two planes) went to asm with the C loop
  kept as the PC fallback and diffed against it (`test_scene_asm.c`, 120 trials, 0 diffs).
- **Module images thrash at transitions** (measured, not fixed): installing a 7 KB module image
  costs ~40k (fcopy); an action's first frame installed several in turn (94k at its start, an
  area module and the weapon module swapping during it, 145k at an aim's start). Over the whole
  fluidity scenario the copies are 1.2 % of the work (1.6M of 139M cycles): spikes, not a rate.
  A second 10 KB zone would end them, but the battle's free RAM (~10 KB at start) is what the
  scenery band cache lives in, so it was not taken.
- **The HUD's text in asm** (FFT, 2026-12-14, `ti-cycles` against the C, then ti3ds-pc): the
  shared proportional font (`ui_text`, colour chosen once, four loop bodies) 9.3k -> 5.0k a call;
  the plate's outlined text dilated as one 80-bit row with `add/addx` and `lsr/roxr` 8.8k -> 4.5k;
  the masked plate (`panel_rows`, one pointer over the packed light/dark/mask row) -19 %;
  AMS's `memset` replaced by a `movem` clear. A plate shows 1-2 frames sooner (3-4 frames); the
  rate does not move: a pan frame is cv_rows (~95k, the floor of a per-pixel camera), the units'
  blits and the fixed present, all already asm or ExtGraph.
- **Keep the scene aligned to the screen while the camera stands still** (measured with
  `ti-cycles`, `games/fft` milestone 21): a scrolling view copied at any pixel costs ~107k a
  frame (a 32-bit shift per long); keep that copy (4 KB, the visible rows), patch the boxes of
  the scene that change into it, and put it back with plain long moves (~25k). Make it half the
  rows a frame once the camera has stopped. Check it in the PC tests: every frame drawn from the
  copy compared with a real copy of the view (4,600 frames of a battle, none different).
- **What the player just pointed at gets a still frame** (FFT, 2026-12-15, ti3ds-pc
  datasheet profile): a frame that puts the cursor on a unit makes its plate (~105k) on top
  of a camera glide (~296k with the ~91k view copy), and runs past the next gray-plane
  switch. While the player's cursor moves the camera, the view is copied into the kept copy
  (`cv_rows` with a 20-byte row pitch) and put back with `FastCopyScreen160to240_R` (~25k
  more a pan frame); the frame that lands on a unit holds the camera once
  (`cam_plate_hold`) and draws from the still copy. Plate latency over 54 tries: 4.00 ->
  3.74 emulated frames without surface layer, 4.35 -> 4.26 (noise) with the heaviest set;
  player fps 22.9 -> 21.9. The AI's glides are left alone. The floor is the wait for the
  next key read plus one game frame.
- **A frame budget for the optional work** (same game): reckon before drawing what the frame
  costs without it (units on screen x their measured cost, the copy or the kept copy, the
  update's known heavy calls), then let the optional work (rings drawn into the scene, a HUD
  part, the copy kept) run only with room left, and anyway after a few frames' wait (else a
  crowded scene starves it forever). It shows a frame or two later; an AI battle's frames went
  from 351k on average (590k at most) to 236k, the player's from up to 437k to 329k at most.
- **Batch overlapping cache patches** (FFT reach follow-up, actual68000 headless,
  2026-10-19): the rings were already retained between frames. Patching every
  tile's rectangle repeatedly shifted overlapping viewport words. One union
  patch plus exact membership/style reuse reduces the measured large-range
  event frames by 8.6–9.6%, while the warm frame remains169,924 cycles. Tiny
  ranges cost about0.18ms extra. Cache bookkeeping needs20 additional RAM bytes,
  no asset bank. Incomplete removal must not qualify as an unchanged scene;
  compare against clean reconstruction across slopes, rotations and interrupted
  cancellation. See `games/fft/history/REACH_CACHE.md`; no new TiEmu timing is claimed.
- **Exterior-only reach** (FFT, actual68000 headless,2026-10-19): reuse the
  existing cursor's sloped outline with offline edge-selection masks; do not
  fill interior tiles or internal shared edges. Identical reach in four views
  of each map gives another16.6–19.0% entry-frame reduction on Orbonne and
  27.9–30.7% on Gariland versus grouped filled tiles; warm-frame cost is
  essentially unchanged. Fragmented areas have fewer interior tiles to skip.
  The prototype adds3,408 archive bytes and no Work allocation. Append the
  masks word-aligned to an existing bank when all eight PC file-cache slots
  are occupied. Lower visual prominence is a review tradeoff, so keep this
  opt-in. Counts, CPU stages and native/PC checks: `games/fft/REACH_CONTOUR.md`.
- **Compare bytes two at a time in a 16-bit word** when they are under 128: `(w + 0x7F7F - k *
  0x0101) & 0x8080` sets bit 7 of each byte greater than k, with no carry between them;
  `(g << 1) - (g >> 7)` widens each bit into a byte mask. A depth test per byte in C cost ~600
  cycles a byte (GCC spills); by words a reach ring went from ~29k to ~24k.
- **Mark hot loops `noinline` when they are called from a big function**: inlined into the
  render, the view copy spilled its pointers to the stack (150k); on its own, 107k.
- **Precompute** at start-up: trig/sqrt/division tables, row offsets, sprite masks, level data
  decoded once.
- **Cheap tests first**: grid cell or bounding box before pixel-perfect collision; early exit as
  soon as the answer is known; spatial buckets (grid of lists) instead of all-pairs checks.
- **Incremental updates** instead of recomputing: keep counters, running sums, "dirty" flags.
- **Compact state**: bit masks and bitboards for grids (a 16×16 grid is 16 `short`s), small integer
  types, lookup tables instead of branches.
- Avoid recursion (small stack): iterative BFS/DFS with `static` queues (Puzzle Bobble's
  `three()`/`fall()` pattern).
- **Budget reference for AI**: TI-Chess (a strong engine for the platform) reaches **~200 nodes/s**
  with a full evaluation at each node (~60,000 cycles per node). An AI that runs during the game can
  afford a handful of nodes per frame, not thousands: evaluate cheaply, search shallow, cache.
  Worked recipes (game-tree search, Tetris AI, A*, area capture, 3D pipeline, sorting): see
  `ti68k-game-techniques.md`.
- Anti-pattern seen in Tankers: a `divide()` by repeated subtraction used for `/16`, O(quotient)
  instead of one shift.
- Sparse special cells (doors, switches) on a big map (FAT engine): a small array sorted by cell,
  binary search, plus a one-entry "last hit" cache checked first; better than a flag per cell when
  they are rare.
- Square roots beyond `sqrt_tab`'s 0–255: find the leading byte by comparisons, look up a 256-entry
  table, shift, then 0–2 Newton steps (FAT `fastsqrt.c`): covers 32-bit inputs.
- **Hidden divisions in innocent code**: TI-Chess computes `square / 10` and `square % 10` on a
  signed `short` (two `divs.w`) 4–6 times per move, and `counter % 20` / `% 50` / `% 200` at every
  node. Replace them with a table (`file_of[120]`) and count-down counters (`if (!--n) { n = 20; … }`).
- Heuristics over exact algorithms when the player cannot tell the difference (approximate
  distances, limited search depth, cached results).

## 9. Compiler flags

- `ti-cc` adds dead-code removal and register parameters (`-mregparm=5`, `--remove-unused`…;
  patterns §1): ~6 % smaller on Puzzle Bobble, same speed on our demos (**verified**).
- Default optimisation (`ti-cc`) is **-Os**. -O2 is **not** reliably faster on GCC4TI: measured slower on
  16-bit multiplies in loops (above) and on the empty loop. -O3 inlines and unrolls a lot and
  grows the program. If you try another level, measure the hot paths and read the asm.
- Program size matters too (RAM, AMS limits on ASM programs, compressed launchers): keep -Os and
  optimise the few hot functions by hand.
- GCC m68k traps reported for newer GCCs, checked on GCC4TI 4.1.2 -Os (**verified in the asm**,
  `experiments/codegen/traps.c`): byte loads are widened with `clr.w` + `move.b` per iteration (not
  `andi.l #255`; cheap); `(x & 0xFF) * 320` → shifts + add, or one `muls.w` in 16 bits (no
  `__mulsi3`); bitfield tests compile to `tst.b` / `and.w` (fine to read); small structs
  (`struct {short x, y;}`) return in `d0` (`-freg-struct-return`), larger ones through a hidden
  pointer: pass an out-pointer; `p == 0` costs `cmp.w #0,%a0`. The real traps are the 32-bit
  division and the loop forms above.

## 10. How to measure

- **Clock-dependent runtime checks (headless verified, Yoshi damage):**
  `RT_CYCLES` has no interrupt clock. Its `rt_ticks()` must use the PC virtual
  clock, `((u32)rt_frame * RT_FRAME_TICKS2) >> 1`, with16-bit wrap. Reading the
  hardware tick global freezes countdowns while movement/screen-only probes
  can still pass. Compare timer fields and expiry boundaries PC/TI.
- **Static image windows (datasheet-cycle measured, Yoshi):** dispatch the
  horizontal shift once per plane instead of calling a row helper100 times.
  An overlapping32-bit read needs only even alignment on MC68000. At offset7,
  shifting right9 and taking the low word beats left7 followed by clearing/
  swapping. Pre-render tiny HUD panels and group tear pixels into one masked
  sprite. Five actors, six eggs, detached baby and HUD peak202398 cycles,
  below210000; pixel-equivalent TileMap cold/cache refresh peaked253604.
  These are compiled headless measurements, not TiEmu hardware verification.

0. **First choice: `tools/bin/ti-cycles`** (**verified**, `tools/m68kbench/test/cyctest.c`: `nop`
   4, `lsl.l #8` 24, `lsl.w #7` 20, `movem.l` of 10 registers 92, `mulu.w #$FFFF` 70 (+4 for the
   immediate), `mulu.w #0` 38, `move.b (a0,d1.w),d0` 14, `divu.w` 140: the datasheet, where TiEmu
   gives ~12 for any `movem` and ignores the 2n of shifts). It runs the `.89z` on the PC under
   Musashi, headless, in a fraction of a second, reports the cycles of the zones marked with
   `tools/m68kbench/bench.h` and writes the virtual screen from memory as a PNG (`BENCH_SHOT`), so a
   benchmark also checks the picture (a checksum per scenario: an optimisation must not change
   it). Runtime games: `make cycles` / `make xcheck` (the VAT with `--file`, saves, the AMS
   fonts and key scripts are emulated; **verified**: FFA's 18 scenarios, life, flappy and the demo
   give the PC's checksums). Limits: no I/O ports (build a `-DBENCH` variant without grayscale, keyboard and
   interrupts); AMS ROM calls are emulated with an estimated cost, listed apart; no wait states
   (the TI-89 has none). Example: `games/mode7/` (`make bench`, `tools/bench.py`).
1. Put the candidate code in a copy of `experiments/bench/bench.c` (volatile inputs, volatile
   sink, loop-carried dependencies so GCC cannot hoist or fold the work; beware strength
   reduction, which turned `(la + i) * lb` into additions until XOR was used).
2. Build it with the same flags as the game, run it with `ti-run`, read the screen with `ti-shot`.
3. Confirm with the assembly (`-S`) that the loop contains what you think.
   If the hot path is `movem`- or shift-heavy (ExtGraph, sprite and scroll routines, hand asm), add a
   datasheet cycle count: TiEmu undercounts those instructions (§1).
4. Keep the result here (mark it **verified**) if it is a general lesson.
5. **Fine timer for profiling on a real calculator** (**verified** in TiEmu, HW2 and HW3,
   `experiments/hwsync/hwsync.c`). Clearing bits 5–4 of port `0x600015` makes the int-5 counter
   `0x600017` count at OSC2/32: 16,074 counts/s measured, ~16,384 nominal, about 61 µs or 730 cycles
   per count. Redirect int 5 to `DUMMY_HANDLER`, then read the byte before and after the code. The
   counter reloads from the start value (`PRG_getStart()`) after 255, so account for that. Restore
   both `0x600015` and the start value afterwards. This is the only way to time `movem`- and
   shift-heavy code correctly, since TiEmu undercounts them (§1).

## 11. When to reach for assembly

Full guide (recipes, register convention, 68000 cycle table, idioms, porting kernel-era ASM):
`ti68k-asm.md`. Measured: a Mode 7 inner loop went from 4,315 cycles (C) to 2,674 (asm), 1.6×.

Only after measuring that a specific C routine is the bottleneck and after the options above
(better algorithm, tables, pointers, ExtGraph routine, inline `asm` for one instruction). Then
**ask the user first** (project rule). Candidates: inner rendering loops (span filling, texture
mapping), bulk copies not covered by ExtGraph.

## 12. Case studies, and the rules they produced

Everything below is a dated measurement from a real game in this repository,
kept with its numbers and its caveats. Most of it comes from FFT, which is the
hardest corner of this machine we have reached: a tactical RPG drawing 160x100
in four greys inside a 360,000-cycle frame, with a few hundred bytes of free RAM
and a replaceable-chapter archive. Its findings generalise because the pressure
was real.

Read the rule here, then the section for the evidence. A rule without its
section is a rule you cannot check.

**Frame budget and scheduling**

- *Budget a frame in modelled cycles, not in objects.* FFT gives each frame a
  number (`FRAME_K`, 332 kilocycles) and subtracts a modelled cost per item;
  optional work runs only while the number is positive. This stays identical on
  the PC and the 68000, so pictures match, which a wall clock cannot promise.
- *An over-cautious cost model costs more than no model.* Overcharging one item
  starves the scheduler until a watchdog forces the work anyway, and that forced
  catch-up becomes your worst frame. Pricing two decode paths apart cut FFT's
  board peak by 4,300 cycles while doing **more** work per frame.
  See "Actor frame decode", and `games/fft/campaign/RENDER_OPTIMIZATION.md`.
- *Overlap a deliberate pause with the work it hides.* See "Overlap a deliberate
  pause".
- *Bound every idle clock.* See "Bound every idle clock".

**Caches**

- *A remembered cache entry must revalidate its key before use*: another
  consumer may have evicted it. See "Remembered cache entries".
- *An LRU sized above the live set never evicts a live entry*, which makes
  reference counting pointless. FFT holds 42 frames for at most 13 actors. The
  size is a measured trade, not a round number: 48 to 42 cost about 5% more
  frames in a full AI battle (`games/fft/actors.h`).
- *Price a cache miss by what the miss actually does.* See "Actor frame decode".

**Storage and RAM**

- *Raw and read in place beats compressed when RAM is the binding constraint*:
  97,244 cycles against 914,868 for the same 16,160-byte view, and no row
  backups. See "Raw archived colours versus decode scratch".
- *Allocate by capacity, loop by the validated count.* See "Allocate by
  capacity".
- *Reserve allocation capacity in bytes, not in records.* See "Reserve capacity
  in bytes".
- *Pool resources by reuse, not by first consumer* (`CLAUDE.md`, and
  `games/fft/campaign/CORE_RESOURCES.md`).

**Content and method**

- *Census the content, then gate the expensive path per asset.* See "Census the
  content".
- *Do the art offline.* Contrast, outlines and height contours are baked into
  the banks, not computed per frame: `ti68k-c-patterns.md` "Offline scenery
  contrast and height contours".
- *Measure which frames a cost falls in before paying to remove it.* FFT spent
  2,230 archive bytes removing a 22,944-cycle spike and moved its peak by 344
  cycles, because the spike was never in a peak frame
  (`games/fft/campaign/RENDER_OPTIMIZATION.md`).

### Text in a dialogue box (verified, TiEmu, FFA scenario 53, 2026-09-27)

- 72 characters of `draw_text` (6x8 font, both planes) redrawn every frame: ~125k cycles.
- The same page drawn once into a plane-format RAM buffer (only the characters the
  typewriter adds), then shown as 5 opaque 32x31 sprites: still ~75k (ExtGraph shifts the
  rows); copied byte by byte into both planes at a byte-aligned x: the whole box 116k (the
  frame, the name tag and the copy). Frame 281k -> 218k. Draw static text once; place it on
  a byte boundary so it can be copied without shifts.

### Sparse scenery mutations (measured with ti-cycles, Minish Woods M3)

- For an immutable scene plus persistent changes, store XOR deltas between
  original and replacement planes. Draw each changed patch once after the
  base scene and before actors. An XOR sprite avoids masked read/merge work;
  a restored state needs only its change flags, with no mutable world bitmap.
- Discard unchanged rows offline and deduplicate identical patches. For the
  70% forest view, sixteen pre-shifted 32-bit forms of the small deltas fit in
  a 54964-byte archived bank together with action art. Word-aligned interior
  drawing is two plain long XORs per row in C; clipped patches use ExtGraph.
- Restore foreground over the actual outlined silhouette bounds, rather than
  a padded 32/64-pixel sprite canvas. This matters when transparent margins
  overlap dense canopy. The 70% dense replay fell from 391118 cycles with
  masked patches to 331056 after XOR deltas, pre-shifts and tighter bounds.
  All 53 bushes cut, every attack pose and 32 camera offsets were checked;
  PC/TI screens agree. These are datasheet-cycle measurements, not a TiEmu
  hardware timing claim; no new assembly was authored.

### Isometric scenes and polygon rows in C (measured with ti-cycles, FFT Gariland, 2026-10-09)

- **A polygon row costs ~550-650 cycles in C** (two planes, 16-bit words, masks from a table,
  pattern rows prepared once), whatever its width up to ~48 px: the per-row bookkeeping
  dominates, not the pixels. Add ~2k per polygon for its edges (`divs32_16` per edge, no
  `__divsi3`; a 32 x 16 product such as `dx * (y0 - ya)` silently became `__mulsi3`: use
  `muls16`) and ~2k more if the 8 pattern rows are rotated or doubled per call: store them as
  doubled 16-bit rows. A rotation frame of a 10 x 15 isometric map (~200 flat polygons) costs
  2.1 M cycles even at half resolution (80 x 50, doubled with a 256-entry table: 100k).
- A masked 24-column, 12-row sprite (3 RMW words per plane and row, clipped) costs ~7k; a
  10 x 15 map with walls composed into a 320 x 218 scene costs 4.7 M (0.4 s): compose static
  views once (one buffer per camera orientation, 17 KB each) and copy the camera's window per
  frame (any pixel offset, 32-bit reads shifted: 131k for 160 x 100 x 2 planes).
- **Occlusion of a few sprites by scenery in front**: draw the front tiles' *masks* into a small
  bitmap the size of the sprite box (a "cover mask", 16 x 22) and draw the sprite with
  `mask | cover` and its data `& ~cover` (ExtGraph's mask: `dest & mask | data`, data under a
  transparent bit is still ORed). Made once per sprite position and view (~120-160k), reused
  every frame for free: 44k per frame for three units against ~400k when the front tiles were
  drawn again over each unit every frame.
- **Static scenery drawn offline with its depth** (the scene's two planes plus, per image
  byte, two layers of `(depth, pixel mask)`, read in place from an archived data file):
  copying the view into the RAM scene buffer costs ~100k (52 KB file, 17 KB copied), a cover
  mask from the depth bytes ~8k per 16 x 22 sprite each frame (no cache needed), and nothing
  is composed on the calculator: the FFT demo's start went from 1.6 s to none, its walking
  frame from 370k to 237k. Packed with ZX0 such a view shrinks 52 KB → 9-10 KB (the 4-grey
  image of painted textures 17.4 → 5.5 KB, the depth layers 35 → 4.3 KB); `zx0_asm` unpacks
  it in 2.2 M cycles (41 per output byte, ti-cycles), once per camera turn.
- **`-mno-bss` puts every static array in the program file**: 5.6 KB of work buffers (spans,
  half-resolution frame, sort keys) pushed the program over the TI-89's 24,576 bytes; one
  `malloc` of a struct holding them (macros keep the names) brought it back under.
- **Small filled polygons are not cheap** (FFT banners, ti-cycles): `fill_poly` on 2-4 px wide
  stroke quads costs ~15k each (edge setup, a span per row, word RMW); a 16-quad glyph ~236k. Draw
  the outline by dilating the black (shift-or of the rows, ~4k a glyph) instead of a second set
  of wider quads, and spread strokes over frames by the frame budget. Smoother and no dearer: a
  real font's outlines (Inkscape text to path offline, byte points) filled even-odd on 2 x 2
  samples a pixel, four greys of coverage: ~5k a row of samples with ~40 edges (11.5k when its
  pixel row is written).
- **ti-cycles does not emulate every ROM call**: AMS `strchr` (ROM 0x274) stops the run ("not
  emulated"); a small C loop is cheaper anyway.
- **Shrinking a big program, measured on the FFT demo** (ti-cc flags, 63,935-byte build):
  `--merge-constants` already merges identical `const` arrays (two equal 804-byte planes cost
  once: dropping the copy saved 16 bytes, so an object file's sections overstate the data);
  a 1 KB state struct referenced ~1,200 times costs **more** off the file: `section(".bss")`
  +1.5 KB, accessed through a pointer +1 KB of code. What pays is moving `const` data to an
  archived data file read in place: 5 KB of markers and map tiles → program −4.2 KB.


## Fixed UI artwork and independent expiry timers (FFT, headless 68000, 2026-10-17)

Do not let an animation's lifetime expire independently of budgeted asset preparation.
FFT's incrementally rasterized victory glyphs could show only `VIC` before disappearing.
For a few immutable words, sampling the exact vector outlines offline and storing small
packed text strips removes that variable work: four strips cost 4,128 archive bytes,
versus 696 bytes of outlines, and preserve every old C-rendered colour/mask byte. The
runtime still reveals the strips and shades the scenery. Avoid full-screen UI pictures.

Hoist a reveal's full-word count and final partial-word mask outside the row/word loop.
This removed a roughly 25k-cycle cost on FFT's victory fixture; a crowded defeat replay
then stays under 360k. Final ordinary scene/replay peaks are 318,842/357,096 cycles. The
same work-array simplification plus a 208-byte KO/object dissolve scratch reduces Work
by 154 bytes; queue State adds 4. Archived seven extra crystal phases cost 1,456 bytes,
with no per-frame scaling. These are datasheet-cycle checks, not a TiEmu verification.
Reproduction, 101 PC/TI images and full replays: `games/fft/history/EVENTS.md`.

## FFT isometric contours baked into scenery (headless 68000, 2026-10-16)

**Live low-poly rotation follow-up (headless 68000, 2026-10-17):** reuse projected
height-column corners and neighbour-height comparisons to draw top lips immediately
after each column's fill. Nearer columns cover earlier strokes in painter order; choose
black/white from the known flat top shade, with no contrast readback or full Z buffer.
Across eight native 160x100 turns, mean CPU time rises from 1,084.154 to 1,209.423 ms
(+125.269 ms / +11.55%). Byte-pointer/mask stepping and an unclipped on-screen fast path
save 11.685 ms versus the initial generic line loop, retaining 608 image checksums.
Code grows 552 B; compact Work stays 22,762 B, assets unchanged. Both controls pass
32 turn and 576 broad-camera PC/TI images. Exact mesh creases and moving actor cover
are still absent from this simplified renderer. This live cost is separate from the
zero per-frame cost of the baked ISO assets below; no new TiEmu timing is claimed.
Reproduce: `make -C games/fft turn-edge-review`, `games/fft/TURN_EDGES.md`.

The four Gariland six-plane views stay 52,320 raw bytes each when height contours are
painted offline into their colour planes; all depth bytes are retained. ZX0 totals:
original 38,869 B, contrast 39,108 B, contrast + contours 41,505 B. Contours add 2,397 B
versus contrast, with no additional production view-buffer RAM or per-frame contour draw
calls. The larger multi-style PC review bank is not production overhead.

Measured with `ti-cycles` and existing `lib/unpack68k.s`: mean view decode is 2,168,873
cycles for contrast, 2,189,089.5 with contours (+20,216.5 cycles, 1.685 ms at 12 MHz).
Original mean is 2,187,966.5 cycles, so the combined style is +1,123 cycles over original.
All twelve view/style output lengths and checksums match. These are datasheet CPU-only
load counts, not TiEmu/hardware FPS. Reproduce via `games/fft/history/ISOMETRIC_STYLE.md`.

Reuse guidance: `ti68k-c-patterns.md` §3, "Offline scenery contrast and height contours",
records threshold tightening, material-specific water handling, top/wall edge selection,
offline depth rejection, opposite-tone strokes and background-cache consistency. The
constant view-buffer/per-frame cost depends on **replacing** existing colour assets with
one selected style. It is not a claim that computing edges for a moving camera is free,
or that another scene will have the same ZX0 size/time change. Measure its packed asset
and decoder again. The later bounded Titanium TiEmu demo displays these assets; it does
not turn the headless load timings above into hardware measurements.

## Cached perspective FPS versus camera latency (verified in TiEmu, FFT, 2026-10-16)

The bounded native Gariland camera audit (scenario 65/66, Titanium profile configured
12 MHz, grayscale + swaps + 32 FPS cap) measures prepared close/wide actor animation at
28.4/32.0 FPS, but first view construction at 1.582/1.605 seconds. Reconstructing every
intermediate camera costs 28.441/28.570 seconds per ISO-to-close/wide entry, 18.796 seconds
per zoom, and 36.292/36.808 seconds per full melee/ranged cinematic. Moving geometry is
already flat 80x50: this is not the cost of the absent native travel texture mapper.
F1/F5 takes 0.386/0.398 seconds with a hold/decode/switch path, not an animated rotation.

**General lesson:** measure complete interactions and cache invalidation, not just warmed
frame replay. A high fixed-camera FPS says nothing about moving the camera if every step
rebuilds depth, occlusion masks and scaled sprites. PC texture-reference GIF playback is
not a calculator frame rate. Budget cold preparation and entry/action/return separately.
The matching headless audit checks 468 frames and agrees that the current geometry path
is too slow. These are emulator results, not physical-hardware measurements; details,
feature gaps and reproduction: `games/fft/history/CAMERA_AUDIT.md`.

**Preview versus target validation rule (FFT postmortem):** a PC GIF exported with
50 ms per frame only specifies playback. It measures neither host rendering nor native
rendering. Before promising camera animation, compile the actual TI path, measure a cold
frame and consecutive moving frames with `ti-cycles`, then the whole input-to-visible-
result interaction. Report total latency and worst frame alongside warm FPS. Include
cache invalidations, geometry/depth/masks/pose generation, endpoint preparation and
return. Cross-check the same scene/input/state/pixels; list renderer and asset differences
(offline endpoint copy is not runtime texture mapping). Check code/bank/RAM limits early.
Only after those checks record ordinary-speed TiEmu; do not accelerate a native capture.
Clearly distinguish PC visual preview, cycle-paced estimate and real emulator capture.
In FFT, the general PC double/UV sampler and textured intermediate rotations were absent
on TI; warmed 28-32 FPS did not validate cold 1.6-second frames or 28-second entries.
The user rejected animated travelling and automatic attack shots: direct fixed inspection
is now the default, motion an explicit `FFT_CAMERA_MOTION` research flag. Full cause,
current policy and reproducible checks: `games/fft/history/CAMERA_CUTS.md`.

### Cooperative fixed-camera preparation (FFT, verified in Titanium TiEmu,2026-10-17)

Prepare immutable geometry in bounded idle-menu slices; keep actors/masks live. Finish
matching partial work before inspection, retain complete geometry across ISO return,
and reject stale camera/position/style keys. This shifts work before the input; it does
not make moving cameras cheap. The same native picture/occlusion must match cold output.

FFT's final job uses20,284 heap bytes: only rows8..92 (the others are covered by HUD),
packed colour/water rows, full8-bit depth, and inactive Status as temporary vertices.
Recompute projected vertices per visible face instead of retaining another3 KB array.
Cancel partial work before Status/AT-list/turn depth overwrites that scratch, and finish
it before clearing Status for inspection metadata. ISO scene/depth/cover stay intact.

**Check the largest executable in AMS.** An initial33.5 KB job passed a smaller timer
but the real interactive program had only about21 KB free and silently rendered cold.
A prior single-block attempt also failed with33,806 free bytes but HeapMax10,418. Removing
unused compact-review UI stores saves20,630 bytes; final job sizes, largest free block and
startup compaction before capturing pointers resolve actual limits. Host malloc cannot
establish calculator feasibility. Bank snapshots must not race asset regeneration.

On16 native/PC cases, entry CPU falls from1.24-1.74 s to0.15-0.37 s at12 MHz;34 cold/
prepared/moved-actor pictures match. **Actual TiEmu, final cache, grey/copies/32 FPS cap:**
close1,804 ->453 ms; wide1,871 ->207 ms. Idle preparation8.97/10.75 seconds, maximum
menu frame42/39 ms; warmed re-entry457/199 ms. The larger interactive binary is checked
separately through its real DIAMOND input and unaccelerated LCD capture. These are bounded
camera-review results, not a full tactical native release or physical-hardware timings.
Source, reproduction, memory guards and evidence: `games/fft/history/PREFETCH.md`.

### Coarse transition proxy (verified in TiEmu, FFT, 2026-10-16)

Replacing the 866-triangle travelling mesh with 46 convex faces (151 vertices,
1,670-byte archived bank), painter ordering and word span fills at 80x50 reduces
actual TiEmu ISO-to-close/wide totals to 4.886/5.074 s from 28.441/28.570 s,
with the same 18 frames and trajectory. Wide-to-ISO drops from 27.257 to 3.761 s;
full melee/ranged shots from 36.292/36.808 to 8.472/7.382 s. This bypasses per-pixel
depth and detailed actor mask/pose preparation **during travel**. Actors become
outlined rectangle silhouettes and lack exact scenery occlusion in those frames;
convex proxies omit trim and can close holes. This is a visual tradeoff, not an
equivalent detailed renderer. The renderer adds 232 B of persistent span RAM, reusing
existing view scratch; peak stack was not measured.

Cold detailed endpoint construction remains 1.582/1.605 s: simplifying travel alone
cannot deliver a 0.5-second total entry. All 468 game-state/RNG hashes and 343 settled
framebuffers match the baseline; each variant also matches its TI/PC rendering on
468 frames. Physical hardware was not measured. Protocol, limits and evidence:
`games/fft/history/ULTRA_TRANSITION.md`.

### Separate ISO turn policy from perspective travelling (verified in TiEmu, FFT)

The user retained animated F1/F5 even after rejecting perspective entry/zoom/return.
Restoring the existing coarse terrain `draw_turn` in fixed exploration produces three
80x50 intermediate angles followed by the textured destination, with actual outlined
TI actor sprites. Eight orientation/direction cases match 32 native TI/PC pictures and
preserve units/RNG. A full turn takes 0.849-0.899 CPU seconds at 12 MHz (datasheet),
or 1.015-1.074 s in Titanium TiEmu with grayscale/swaps/32 FPS cap; worst emulated frame
0.406-0.441 s. Destination decode and final ISO rendering are included. The old ~0.4 s
hold/switch measured no animation and is not a performance-equivalent comparison.

Fixed builds regain 2,748 B of heap work buffers, with no additional art bank or Z-buffer.
Terrain is deliberately coarse and actors have no exact scenery occlusion during the
turn; detailed scenery/occlusion return at the endpoint. Keep the policies independent:
direct close/wide inspection does not imply removing isometric rotation. Physical
hardware was not measured. See `games/fft/history/ROTATION_LOWPOLY.md` and `make turn-audit`.

### Native affine rotation textures (verified in TiEmu, FFT, 2026-10-17)

An orthographic isometric turn can interpolate UVs affinely: solve 8.8 gradients per
triangle with native 16-bit multiply/divide wrappers, then add UV/depth increments in
the pixel loop. The FFT experiment uses original 866-triangle geometry at 80x50, a
4 KB byte depth buffer and 2,874 B of projected vertices reused from Status/background
scratch, with native outlined actors. No float, per-pixel divide/multiply or new asm.
Original palette/page textures are filtered/quantized offline into packed grey/alpha
nibbles; three atlas banks plus UV records consume 138,008 archive bytes, read in place.
No camera images are stored. The comparison is nearest sampling, not the PC filtered mapper.

Eight direction/orientation cases match 32 PC/TI framebuffers; a sequential inspection
demo matches 512. At 12 MHz, a three-angle complete turn takes 2.482-2.662 CPU seconds,
versus 1.929-2.037 s with the **same detailed geometry/depth/actors** but no texture
sampling. Texturing adds 0.553-0.625 CPU seconds. The old coarse terrain 0.849-0.899 s
renderer is a different geometry/occlusion workload; its entire gap is not texture cost.
Rasterization dominates (~7.99 M cycles per intermediate frame), with projection ~0.48 M,
expansion ~0.086 M and actors ~0.46 M. Generated mapper code has no 32-bit multiply/divide
or float helpers; this does not make the entire detailed renderer cheap.

Actual Titanium TiEmu with grayscale/swaps/32 FPS cap measures 3.312-3.535 s per textured
turn, worst frame 1.191-1.308 s, including destination decode/render. Physical hardware
and native flat-control elapsed time were not measured. The mapper is optional; coarse
low-poly stays default. Protocol, limits and artifacts: `games/fft/history/NATIVE_TEXTURED_TURNS.md`.

### Compact archive data versus expansion RAM (FFT, headless 68000, 2026-10-17)

`games/fft/history/STORAGE_AUDIT.md` and `make -C games/fft storage-audit` separate shared
read-in-place banks, native ABI work sizes and alternative compression layouts.
The existing ZX0 asm decoder takes 592,620 datasheet cycles for an 8,192-byte texture
page (49.39 CPU ms at 12 MHz), 689,182 for a 9,152-byte actor class (57.43 ms), and
15,502 for one sampled 208-byte frame (1.29 ms). These exclude allocation, checksum,
grayscale and waits; they are not TiEmu results or averages across all assets.
Whole-bank compression of units/UI saves Flash but requires 107,220 extra output
RAM bytes if both are expanded. Prefer bounded cache misses or random-access compact
layouts; benchmark misses before relying on their frame budget.

Verified offline redundancies include 30,400 preshifted font bytes exactly generated
from 475 canonical glyph bytes and 12,644 bytes of duplicate ordered facing lists,
which can share offsets without bulk RAM expansion. Every actor frame is distinct;
ordinary equality deduplication does not replace symmetry-aware storage. No proposed
format has been integrated into the game by this audit.

The subsequent applied cleanup (`games/fft/history/STORAGE_CLEANUP.md`) replaces the30,400-byte
font table with475 canonical bytes plus alignment, shifts only when building cached
UI parts, and adds no font heap. The crowded defeat replay peak increases by about
2,200 cycles (~0.18 ms at12 MHz) and remains below360k. Compact string offset tables
retain Flash pointers; exact blade deduplication adds only an archived byte index.
Two6,000-byte inspection images compress to3,902 bytes and decode directly into
existing scene storage in290,468 /388,112 cycles (24.21 /32.34 ms). These are native
datasheet CPU counts, not fresh TiEmu elapsed measurements.

The subsequent FFT blade-cache integration (`games/fft/BLADE_CACHE.md`) packs forty
432-byte blade pictures into2,894 bytes plus offsets, and retains three fixed phase
slots (1,300 bytes of Work including keys/alignment). Across48 logical poses the
actual native lookup peaks at23,018 cold /344 warm cycles. A single-slot prototype
missed when fast-forward skipped to a different first phase; prepare all three
incrementally after HUD work in the wind-up. Crowded sword/dagger frames peak at
355,524 /354,286, full battle350,092, fast-forward355,730 and defeat359,688 cycles.
The credit heuristic alone is not proof: check normal and accelerated complete
replays, source-art equality and covered/water paths before shipping a sprite cache.

### Scripted-scene caches sharing tactical memory (FFT opening, 2026-10-18)

Verified with the actual 68000 binary under `ti-cycles` (not a hardware launch):
`games/fft/history/opening/BENCHMARK.md`. One scripted 160x100 room can reuse the tactical
view buffer; dialogue/Status pixels can alias idle portrait-panel storage if
panel-valid flags are reset on return. Together with a dry-map glint-list
specialization and removal of provably empty scene rows, Orbonne's allocated
game buffers fell from 114,880 to 96,958 bytes. No extra room framebuffer.

For streamed compressed actors, retain mask and eroded-interior planes with the
pixels, deduplicate logical poses/mirrors offline, and bound ordinary cache
misses per render. A shared object slot must decode its requested object even
when the ordinary animation quota is spent, otherwise a chest can borrow a
crystal's frame. Prewarm actors when changing content. Preparing future dialogue
one line at a time and applying a gradient with word masks avoids a large text/
per-pixel initialization burst. Always measure complete scene-entry and dialogue
advance frames, not only a stationary warm loop; this opening still records
outliers, documented separately from native average costs.

**A decode quota also needs fairness (FFT Orbonne, PC/native68000 checked,
2026-10-18):** one compressed-pose miss per frame in painter order permanently
froze some actors. Prioritize the walker/action, then rotate the visible idle
queue. Reuse another actor's identical decoded pose before spending the quota;
this needs no additional frame cache. Idle poses can lag, but every visible actor
must advance. The control checks all 11 idle actors and 648 exact walking poses.
Charging a possible miss for *every* visible actor also starved optional HUD
work: cold enemy panels took45 frames. Charging actual misses/copies reduces
that to5–12 frames (PC update counts, not TiEmu elapsed time). Keep the portrait
pixel and opacity-mask indices consistent when compacting asset tables.

Orbonne's water was also missed by a surface-0x0E-only check: source0x11 has
depth-four cells and palette5 animates its artwork. Precompute only visible
glint locations, store even-x/2,y as two archived bytes, and read them in place.
Four views/four phases need1,948 archived bytes and no RAM point arrays. Combined
with offline height contours, archive growth is4,421 bytes, Work +2 bytes to
35,520. Correct animation/water add actual rendering work versus the broken
version; current timings and occasional budget overruns are recorded in
`games/fft/history/opening/BENCHMARK.md`. No perspective idle cache is compiled into that
variant, so removing one cannot improve its HUD latency.


### Chapter heap lifetime and UI storage aliasing (FFT, 2026-10-18)

**Verified in isolated Titanium TiEmu, AMS 3.10:** opening -> Academy worked,
but loading the full Gariland runtime failed its scene/work allocation despite
passing PC/actual-68000 framebuffer checks. A headless allocator does not prove
AMS free/contiguous heap with the supervisor, packed launcher, grayscale buffers
and archived variables present. Share mutually exclusive UI storage: Gariland's
Status planes with its inactive portrait caches save **7,680 RAM bytes**, without
removing menu functions. Invalidate the portrait owners on Status exit; exact
three-plane restoration and native Status/return checks pass. The fresh archived
23-variable package then reaches Gariland's Ramza menu through both prior packed
chapters. This is a chapter-lifetime check, not a full hardware playthrough or an
HW2 performance claim. See `games/fft/campaign/README.md`.

Moving read-only C tables into archive can also unblock TTPack's **64,936-byte
input** limit. Keep byte fields direct, but explicitly read embedded u16 birthday
and JP fields big-endian on the PC as well as the calculator. Identical pixels
on both targets and a separate initial-stat check are preferable to assuming
that a serialized struct is host-native. Production-only builds may omit the
large research scenario initializer while retaining precise manual/AI doors;
keep the original fixture build for regressions.


FFT configurable reach packaging (2026-10-19, headless native verification):
AMS's65,514-byte payload ceiling is not the only limit: TTPack1.9 rejects input
above64,936 bytes. A seemingly small configuration feature can fit a probe yet
fail the packed chapter with its real runtime/return wrapper. Keep existing
immutable render tables and UI strings in an already-open archive bank when
code space is tight; direct native pointers require no heap or file-cache slot.
Guard the replaced definitions out of native compilation: an unused array of
string pointers does not guarantee that its pooled literals disappear from a
shared rodata section. Recheck PC/native pixels, animation, Status and turns.
The FFT tail uses an aligned/versioned offset and a length check accounting for
the six-byte AMS OTH trailer. Generated header offsets and bank data must be
prepared before the binary prerequisite compiles, not merely before the parent
`test` recipe runs: an order-only prerequisite on `test` alone still allowed a
stale header/new bank pair. `games/fft/REACH_CONTOUR.md` records sizes and checks.

## A per-frame call into a code overlay is paid twice (FFT, ti-cycles, 2026-12-01)

A program too big for its RAM splits cold code into overlay images copied into one
execution zone on demand (FFT: 30 images, a 9,536-byte zone, `games/fft/module.h`).
The cost model that matters is not the image's size, it is **how often the resident
image changes**, and one per-frame call is enough to wreck it.

Measured on a 9,500-frame AI replay with a bench zone inside the loader:

- **20,768 installs, 2.19 a frame, 49,154 cycles each: 107,456 cycles a frame, 30 %
  of a 360k budget**, spent copying code and nothing else.
- One call did it: the camera-target query, made every frame, pulled its image in
  **9,521 times -- 46 % of every install in the run**.
- And it was charged twice, because the image it evicted had to come back: the
  three pairs around it were 66 % of all transitions.
- Making that one query resident (634 bytes of code) cut the installs to **3,272
  (-84 %)** and the whole replay from 3.24 G to 2.34 G cycles, **-94,688 cycles a
  frame**, with an identical screen checksum.

**The rule: anything called on every frame stays resident, however big it looks.**
The overlay is for code a frame does not reach -- menus, result pages, cold setup.
A one-line predicate that lives in an overlay costs more than a renderer that does
not. And measure the loader itself before optimising anything inside it: this cost
was invisible in every per-feature zone, because it sits between them.

Corollary for compression: these images are the last thing to compress. Code packs
badly (LZSA1 reached only 82 % on a real image, against 43 % on a picture) and
decodes at 42 cycles an octet, so a compressed swap would cost ~340,000 cycles
instead of 49,000. Frequency decides, not size.

## Band an asset the code reads at random, do not stream it (FFT, ti-cycles, 2026-12-01)

An asset kept raw so it can be read IN PLACE from the archive -- the usual answer
to "it does not fit in RAM" -- looks incompressible, because compressing it needs
a decoded copy in RAM and that copy is exactly what does not fit. FFT's scene
colours: 16,160 bytes wanted, 9,606 free, largest block 9,600.

**Cut it into independent streams of N rows with an index, and decode one band at
a time into a small cache.** The blocker is random access, not throughput: the
consumers touched 2.3 rows a frame, not 16 KB. Measured on eight views:
**176,191 -> 106,441 bytes (-40 %) for a 5,120-byte cache** and +1.7 % on an
ordinary frame.

Three things this measurement taught:

- **Pack together what resembles itself.** A band holding the light AND the dark
  rows of the same lines packs to 38.9 % with ZX0 -- BETTER than the whole plane
  at 39.2 %. Banding cost nothing in ratio here; it bought random access for free.
- **At equal RAM, more smaller slots beat fewer bigger ones** when the reader
  walks far apart rows. Four 16-row slots: +3.6 % on the reach case; two 32-row
  slots in the same 5,120 bytes: +4.3 %.
- **LZSA1 over ZX0 whenever the decode is on a frame path**: half the cycles
  (28.3 vs 56.6 c/o) for 1 % more bytes. Reserve ZX0 for what is decoded once.
- **Pack a picture by columns, not by rows** (measured 2026-12-23, 19 FFT scene pictures, six planes
  each, ZX0): 92,854 -> 67,347 bytes (-27 %) with no pixel changed, because a scenery byte repeats
  downwards. Turning the planes back is C, once, with one plane of scratch. 16 x 26 sprites in groups
  of 32: by column, then row, then plane (the four plane bytes of a spot together) 44,398 -> 37,157
  (-16 %). Try both orders before choosing a codec.
  The same with LZSA1 on 34 battle views (2026-12-23): colours by byte columns -21 %, depth and masks
  by word columns XORed with the word above -31 %. Turning back: ~24 cycles a byte for byte columns
  into rows a stride apart, ~18 for words at a per-row offset. Large data turned through a buffer
  that is about to be overwritten anyway costs no RAM.

The cost lands entirely on the frames that already decode a lot; the steady frame
does not move (325,260 -> 325,270 cycles here). Check the worst case separately
from the average: the same zone was x1.63 on average and x2.02 at its peak.

**Count the decodes against the cache size before trying to hide them.** Sweep
the slot count and watch the number fall: here 4 slots decoded 28 bands, 6 slots
15, 8 slots 7, and a cache big enough for the whole asset decoded **zero** -- the
bands had all been decoded once at load and were simply being evicted. That
curve says the cost is RE-decoding, not cold decoding, so pre-warming the cache
during an idle moment buys only one cache-full (4 of 28 decodes here, 4 % of the
frame). The real lever was the traversal order: the consumer walked its items in
storage order, not in asset order, and turning the cache over 2.2 times.

**Sort the consumer's work into the asset's order; do not enlarge the cache.**
Done here, it took the frame from 28 decodes to 8 -- 8 rather than the asset's 13
bands, because that frame only touched eight of them. The sort is a first pass
that computes each item's band into a byte array (256 bytes), then a loop per
band; it cost 126,412 cycles and removed 826,846, where the next cache size up
cost 2,560 bytes of RAM for less. **Sorting also makes the lookup hoistable**:
once the items are grouped, one item reads one band (two when it straddles a
border), so the cache is asked once or twice per item instead of once per row --
another 360,070 cycles here, a sixth of the zone. Budget a re-validation: the
sort changes the order overlapping items are composed in, which is pixel-visible
where they share pixels.

**Put the codec AND the layout in the format tag.** A build decodes one codec and
reads one stride, so a bank packed for the other one has to be rejected, not
decoded as noise -- and the tag is the only place that survives into the archive.
Note also that a build flag changing a shared format has to reach code overlays
or modules built separately, or the two refuse each other at load.

## Targeted validation and exhaustive audits (2026-10-25)

Distinguish validation workload from runtime cost. An exhaustive kernel sweep
is useful when certifying a new classifier/algorithm, but its assertion count
is neither a game-performance measurement nor a reason to repeat it after
local edits. Save provenance, keep a small boundary suite as the default, and
make exhaustive regeneration explicit. Test the changed dependency closure;
broaden when shared layout/ABI, timing, renderer or format changes justify it.
FFT's layer classifier was certified by3,234,825 PC/68000 comparisons; its
focused default now has2574 checks. The full sweep remains `--deep`. This is
headless evidence, not a new hardware observation. See campaign/CORE_TESTING.md.

### Headless benchmark zone IDs (source-checked,2026-11-02)

`ti-cycles` accepts marker IDs0..63 only (`tools/m68kbench/ti-cycles.c` BEGIN,
END and NAME handlers). Higher IDs are silently ignored. Use a free ID below64
for a new zone; a compiled marker at64 is not evidence that the zone was timed.
This is a host-runner limit, not a calculator timing measurement.


### Compiler-checked: retain an index when borrowing a struct pointer (FFT, 2026-11-04)

Under GCC4TI `-Os -mpcrel`, converting a pointer back to its index with
`unit - units` for a112-byte unit struct emitted a32-bit reciprocal multiply
through `__mulsi3`, even when the final array index fit in one byte. In FFT's
bounded monster-height scan, retaining the original `u8 source` and updating
it together with the borrowed pointer removes that helper entirely. This keeps
pointer-based field access while avoiding an unnecessary pointer-difference
conversion inside repeated queries. The generated `monster_height` has no
32-bit multiply/divide helper after the change; local before/after listings are
in `games/fft/campaign/x/core-discovery/codegen/`. This is a compiler check, not
an emulator or whole-frame timing claim.

### Remembered cache entries and bounded scene buffers (FFT, headless68000, 2026-11-07)

When a consumer already remembers its cache entry, compare that entry's current
key before scanning the directory. Never trust the index alone: another actor
may have evicted its frame. FFT keeps its existing48-frame LRU, decode budget
and mirror keys; the late-entry1000-hit probe drops2636022 ->500022 cycles.
The corresponding13-actor board/rotation replay averages improve2.1%/2.7%,
with identical pixels. The probe and whole-frame gains are separate measurements.

Allocate scene scratch once for the validated maximum of the active set, not
the engine's global maximum or each frame. Retain colour and depth/mask planes,
release excess on set replacement, and test failure/retry and repeated entry.
FFT's six-plane picture buffer falls24000 ->16800 or12000 bytes; its cache is
unchanged. Net installed transport grows42 bytes, illustrating why CPU, RAM and
archive size must be reported separately. Tests of packed buffers must use their
accessors and row spans rather than assume contiguous planes. These are PC/
sanitizer/ti-cycles results, not new emulator observations. Reproduction and
regression rules: `games/fft/campaign/CORE_OPTIMIZATION.md`.

### Raw archived colours versus decode scratch (FFT, 2026-11-12)

A selected16160-byte view transfer takes97244 datasheet68000 cycles as a raw
archive copy versus914868 through verified ZX0, with identical output. This
headless microbenchmark excludes depth, loading and presentation; it is not a
whole-frame speedup. Raw colours also remove RAM row backups. Combined with
unused native half-buffer removal and byte sort scratch, Work saves8182 bytes;
resident input saves456, at roughly80KB more pilot archive data. Measured
13-actor ordinary rotation/equipment peaks335008/355298 remain below360k;
cold rotation4962432 is separate. Installed startup/exit works in a private
Titanium emulator, but the remaining16KiB free-RAM gate stays open. Details,
configuration guards and approved range-overflow pixels: campaign/CORE_REACH_ARCHIVE.md.

### The same view through LZ4, and the word-aligned variant worth porting (ti-cycles, 2026-12-01)

The section above priced one FFT view's colours two ways and kept them raw. LZ4
sits between the two, measured on the same kind of stream -- Gariland's
`ffgv1` colour plane, 16160 bytes, the real shipped data, decoded by the
verified `lib/unpack68k.s` routines under `ti-cycles`:

| path | cycles | per output byte | frames at 360k |
|---|---:|---:|---:|
| raw archive copy (what ships) | 97244 | 6.0 | 0.27 |
| the same copy written as a C `long` loop | 177790 | 11.0 | 0.49 |
| `lz4_asm` | 462434 | 28.6 | 1.28 |
| `zx0_asm` | 989008 | 61.2 | 2.75 |

Three things to take from it.

**`unpack68k.h` is optimistic about LZ4.** Its header claims 19-26 cycles per
output byte, measured on 20 KB of game graphics; this stream decodes at **28.6**,
outside that range. Quote the header as a floor, not a bracket.

**Do not write the baseline copy in C.** The plain `long` loop costs 11.0 cycles
a byte against the shipped transfer's 6.0: a C copy makes any decoder look 1.8x
cheaper than it is, because it hides the `movem` the real path uses. Benchmark a
decoder against the actual transfer it would replace.

**The 68000 world has a faster LZ4, and we do not have it.** SGDK's **LZ4W**
(Stephane Dallongeville, `bin/lz4w.txt`) is LZ4 restricted to word accesses:
tokens carry literal count, match length and offset all in words. Its own figures
on a 7.67 MHz 68000 are **550-950 KB/s against 270-390 KB/s for byte LZ4**, i.e.
roughly **8-14 cycles per output byte**. Our 28.6 lands at the bottom of its LZ4
bracket, so the 2-3x is credible for us too: the same 16160-byte view would cost
about **131000-225000 cycles**, between one and two and a half times the raw copy
rather than five times it. Its ratio matches LZ4HC on tile and sprite data and
degrades on text, which is the right way round for colour planes. NOT MEASURED
HERE -- no port exists in `lib/`; these are the format's published numbers.
Arnaud Carre's `lz4-68k` is a second option, byte-format but with an unrolled
decoder (3722 bytes) measured 2.36x his smallest one.

Order of merit for a plane-sized graphics stream, then: raw copy, LZ4W (if
ported), LZ4, ZX0. ZX0 keeps its place for streams decoded off the hot path,
where its ratio is what matters -- actor frames, banks read once.

### LZ4W ported and measured: 1.7x faster than LZ4 (ti-cycles, 2026-12-01)

Written the same day as the note above, so the "if ported" is settled.
`lib/unpack68k.s`'s `lz4w_asm` decodes the format of SGDK's `bin/lz4w.txt` (Stephane
Dallongeville, MIT) -- LZ4 with literal count, match length and match offset all
counted in WORDS inside one token word -- from `lib/lz4wpack.py`. It is an
independent implementation from the published format, reading the subset the
packer writes (matches always from the output, zero token ends the stream); it
has NOT been checked against SGDK's own packer.

Four real FFT view colour planes, each decoded and checksummed against the
original under `ti-cycles`:

| plane | bytes | cycles | per byte |
|---|---:|---:|---:|
| Gariland view 0 | 16160 | 267970 | 16.6 |
| Gariland view 2 | 16160 | 271776 | 16.8 |
| Orbonne view 1 | 15360 | 275394 | 17.9 |
| Orbonne view 3 | 15360 | 289612 | 18.9 |

Against the other decoders on the same Gariland plane: **LZ4W 271466, LZ4
462430, ZX0 989004** -- LZ4W is **1.70x** LZ4 and **3.64x** ZX0, for 49.8 %
packed against LZ4's 46.7 % and ZX0's 38.8 %. Three points of ratio buy most of
the speed back.

SGDK's own figures imply 8-14 cycles a byte; this reaches 16.6-18.9. The gap is
the decoder, not the format: theirs is described as optimized assembly and Arnaud
Carre's fastest LZ4 decoder is 3722 bytes of unrolled code, against 90 bytes here.

**The obvious optimisation is not one** (measured, then reverted). `move.w
(a2)+,(a1)+` costs 12 cycles and the `dbra` around it 10, so a word loop spends
45 % of itself on the loop counter; copying longs where the offset clears four
bytes should have cut that. It bought **1-2 %, and one of the four planes got
slower**: a Gariland plane holds only 640 tokens for 8080 output words, so the
per-token work -- mask, shift, test, branch, pointer setup -- is what the time
goes on, and the guard that chooses between the two copy loops costs about as
much per token as the copy saves. Count the tokens before unrolling a copy.

**A register convention bug here does not look like one.** The decoder wants a
third pointer for the match source and `a2` is the obvious free one -- but `a2`
is callee-saved. Clobbering it left the decode CORRECT (the checksum matched)
and blew the program up LATER, with an address error at pc 0, because the
caller's own saved register had gone with it. So the symptom points at
everything except the register convention. `movem.l %d2/%a2,-(%sp)` on entry
(`d2` is scratch under GCC4TI -- `tigcc -S -mregparm=5` saves d3-d5 and passes
the third argument in d2, checked 2026-12-01 -- it is saved here only so the
routine stays safe under other flags; it costs ~20 cycles against 271,000).

**FFT cannot use it on its views, and the reason is the point of the whole
experiment.** The saving was real and large -- Gariland's four views pack
**64640 -> 31162 bytes**, 33478 a map, about **435000 over Chapter I's thirteen
maps**, for +174000 cycles on a view switch, half a frame where ZX0 costs two
and a half. It still had to be reverted: the engine does not only decode a view,
it **reads the shipped colour planes in place, straight out of the archive**,
and an LZ4W stream has no random access. `scene_rows` restores the rows a reach
ring covered by copying them back from the bank (`fft.c`), and the unit blitter
takes the original pixels behind a sprite from the same bytes. That IS the R4
format: raw planes so the archive is both the shipped form and the pristine copy
in zero RAM. Compressing them would need a second decoded 16160-byte plane pair
resident, plus 8080 for the width mask -- about 24 KB of RAM to save 33 KB of
archive, on a machine where the archive is the plentiful one.

**And the PC/68000 equality check could not see it.** Eight of the nine Gariland
scenarios passed with the broken banks, because PC and TI read the *same* wrong
bytes and agree pixel for pixel; the one that failed, `reach-settings`, only
failed because its width-mask read ran PAST the end of the shortened bank, where
the two platforms hold different rubbish. Its PNG is pure noise where the
scenery should be. **An equality check proves two builds agree, never that
either is right** -- when a change moves data, look at a picture.

**On the calculator** (TiEmu, Titanium, grayscale driver running, a Gariland
view rebuilt and a 160x100 window of it drawn EVERY frame for four seconds):
raw copy **35 fps**, LZ4W **25**, LZ4 **18**, ZX0 **11**. A game decodes a view
once per rotation and then draws from it for many frames, so this exaggerates
the decoder's share on purpose; it is the worst case, not the frame cost.

**And the C baseline lied twice.** `for (n = N/4; n; n--) *d++ = *s++;` at -Os
compiled to `move.l (%a1,%d0.l),(%a0,%d0.l)` plus `addq.l`, `cmp.l` with a
32-bit immediate and TWO branches an iteration -- about 20 cycles a byte, three
times the real transfer -- and on that baseline **LZ4W measured FASTER than
copying uncompressed data**, 25 fps against 20. Written as `movem.l (%a0)+,` of
eight registers, the same copy runs at 35 fps. A decompressor benchmarked
against a C copy loop will flatter itself; write the baseline in asm.


### LZSA1 and LZSA2 ported and measured: the whole frontier, in numbers (ti-cycles, 2026-12-01)

`lib/unpack68k.s`'s `lzsa1_asm` and `lzsa2_asm` decode Emmanuel Marty's LZSA1
and LZSA2 raw blocks (`BlockFormat_LZSA*.md`, zlib/CC0), packed by his own
`lzsa -f 1 -r` and `-f 2 -r`. Written from those descriptions, validated by
decoding two real FFT streams to the same checksum as `zx0_asm` and `lz4w_asm`
on the same data. A 68000 LZSA decoder does exist -- `tattlemuss/lz4-m68k`
(MIT), which the LZSA project links -- but its own header says "Emphasis is on
correctness rather than speed/size" and it publishes no numbers, so there was
nothing to compare against.

Two streams, both decoded under `ti-cycles`, every figure measured:

| stream | raw | ZX0 | LZSA2 | LZSA1 | LZ4 | LZ4W |
|---|---:|---:|---:|---:|---:|---:|
| Gariland colour plane | 16160 | 38.7 %, 56.6 c/o | 40.7 %, 38.8 | **43.3 %, 28.3** | 46.7 %, 28.6 | 48.3 %, 16.6 |
| FFT effect E164 block 3 | 7439 | 43.7 %, 79.6 c/o | 48.2 %, 54.6 | **55.2 %, 40.8** | -- | 75.6 %, 19.2 |

**Five codecs, and only one of them is dominated.** Ordered by speed the list
runs raw copy, LZ4W, LZSA1, LZ4, LZSA2, ZX0, and by size it runs exactly
backwards -- except LZ4, which **LZSA1 beats on both axes at once** (43.3 %
against 46.7 %, 28.3 cycles a byte against 28.6). There is no reason left to
pick LZ4 on this machine. The other four are each the right answer somewhere:
LZ4W when a view must be ready in half a frame, ZX0 when the archive is the
scarce thing, LZSA1 and LZSA2 in between.

**The ratios spread far more than the speeds, and they depend on the data.**
From the flat colour plane to the sprite-dense effect image, ZX0 moves 5 points
and LZSA2 7.5, while LZ4W moves **27** -- its word-granular matching finds
almost nothing in sprite data (75.6 %). Rank the codecs on your own stream
before choosing one on speed: a 2.8x faster decode that doubles the archive is
not a win.

**Where the time goes, measured by neutering the copies** (the loops replaced
by `adda.w`, so the parse walks the same stream and moves nothing), on the
colour plane:

| | tokens | parse | per token | copy | per byte |
|---|---:|---:|---:|---:|---:|
| LZSA2 | 1073 | 305160 (48 %) | 284 | 334656 | 20.7 |
| LZSA1 | 720 | 161442 (35 %) | 224 | 295872 | 18.3 |

**LZSA1's parse is 1.9x cheaper, and that is the whole of its advantage.** It
wins twice over: 720 tokens where LZSA2 needs 1073 (22.4 output bytes a token
against 15.1), and 224 cycles each against 284. The difference is the format --
LZSA1's token is one whole byte with a 3-bit literal field and a 4-bit match
field and **no nibble stream at all**, where LZSA2 pays for a nibble state
machine, inverted offset bits and three-way length encodings to buy three
points of ratio. Those nibbles are the price of a design aimed at 8-bit CPUs.
The ~19 cycles a byte both reach on the copy is the floor of
`move.b (a2)+,(a1)+` (12) plus `dbra` (10), amortised by unrolling. LZSA1 ends
up copy-bound (65 % of its time), which is where a decoder should be.

**Four separate attempts to beat the copy loop all failed the same way.** Word
copies when the match offset is even bought **5.4 %** on LZSA2 (63 % even) and
**2.6 %** on LZSA1 (56 %); unrolling the byte loop four times bought **2.1 %**;
and switching between a plain `dbra` loop and the unrolled one on the length
was **worse than always unrolling**. The reason is the length distribution, not
the loops: a quarter of LZSA2's matches are 2 bytes and a fifth are 3, so any
per-run guard runs about as often as the bytes it saves. This is now the fourth
measurement in this file saying the same thing (see LZ4W above). **Count the
runs before optimising a copy, and if they are short, the set-up IS the cost.**

What the stream looks like, for anyone writing another decoder for it (Gariland
plane, 1073 tokens, 15.1 bytes each): offsets are 29 % repeat, 39 % 9-bit, 23 %
13-bit, 5 % 5-bit, 1 % 16-bit; literal runs 25 % empty, 22 % one, 16 % two,
37 % extended; match lengths 25 % two, 21 % three. Ordering the branches by
that distribution is worth more than any instruction-level trick: a jump table
on the three offset bits was COSTED AND REJECTED, because computing the index
(`lsr.w #4` is 14 cycles) plus an indexed `move.w` and `jmp` comes to 54 cycles
against the 40 the frequency-ordered `btst` chain averages.

What LZSA1's stream looks like, for comparison: 720 tokens, 22.4 bytes each;
offsets 57 % one byte and 43 % two; literal runs 26 % empty, mean 5.7 bytes;
match lengths 19 % three, 16 % four, mean 10.9. Where LZSA2 spends a nibble to
squeeze a 5-bit or 13-bit offset, LZSA1 spends a whole byte and gets on with it
-- three points of archive for a 1.9x cheaper parse.

### Actor frame decode, and mirroring costs more than decompressing (FFT, ti-cycles, 2026-11-26)

A 208-byte actor frame (16x26 pixels in four planes) costs **17690** datasheet
68000 cycles to unpack from its ZX0 stream: 85 cycles per output byte. The whole
cache miss around it is 19083 -- 1256 to 2978 of that is the 42-entry LRU victim
scan, the rest is the bank walk and bookkeeping.

Flipping that same frame with ExtGraph's `SpriteX8_MIRROR_H_R` (104 words) costs
a further **22944**, a fixed 220 cycles per word: **more than decompressing it**.
A mirrored miss therefore reaches **45016** cycles, an eighth of a 360000-cycle
frame. That single number is why FFT decodes at most one new pose per frame
(`ACTOR_BUDGET 1`). Budget a run-time mirror as its own decode, not as a cheap
post-pass.
**A 256-byte table of mirrored bytes flips it in place in 6,438 cycles** (ti-cycles, 2026-12-26, same
bytes out; FFT `actors.inc` `actor_flip`): two `move.b (a1,dn.w),(a0)+` a word. The table sits in the
frames' own archive bank, read in place, so it costs no RAM. Storing one picture for both facings is
then cheaper than storing two, provided nothing drawn into it is lopsided.

Small streams decode worse per byte than large ones: the same verified decoder
moves a 16160-byte view at 56.6 cycles/byte (section above) against 85 cycles/byte
here. Price ZX0 by the stream's size, not by one global rate.

Storing the mirrored frames pre-flipped instead buys almost nothing, because
these decodes do not land in the peak frames: measured and rejected in
`games/fft/campaign/RENDER_OPTIMIZATION.md`. Measure which frames a cost falls in
before paying storage to remove it.

Measured with the renderer zones of `campaign/check_capacity_render.py
--profile-zones` on the 13-actor board and rotation cases. Datasheet cycles under
`ti-cycles`, not a TiEmu or calculator observation.

**The same frames in LZSA1 (2026-12-04): half the decode, +13.7 % archive.** Every
one of FFT's 597 stored frames packed with `lzsa -f 1 -r` and decoded by `lzsa1_asm`
under `ti-cycles`, byte-identical to ZX0: **16,067 -> 8,165 cycles** a frame on
average (x1.97), the worst 19,900 -> 10,902; the banks grow 83,245 -> 94,666 bytes.
Small streams are where ZX0's bit-by-bit parse hurts most, so they gain the most.
The battle's depth views, decoded whole at each rotation, gain less (x1.43, both
maps' eight views 833,673 -> 582,626 cycles for +6,298 bytes): a big stream already
amortises ZX0's parse. The 40 432-byte blade streams: 18,394 -> 12,950 (x1.42) for
+978 bytes. FFT ships all three in LZSA1 (chapter 1: +17.3 KB, 220 -> 237 KB; core
+1 KB). Datasheet cycles, not a calculator observation.

### Overlap a deliberate pause with the work it hides (FFT, 68000-checked, 2026-10-28)

When the design already asks for a pause -- an AI unit "thinking", a turn
handover, a transition -- do not finish the computation and *then* start the
pause: a slow plan pays both delays. FFT used to think, then add 48 presentation
frames. It now arms a 256 Hz timestamp on the first thinking step and waits only
until 384 ticks (1.5 s) have elapsed, settling the camera and planning inside
that window. A plan that overruns adds no further pause.

So a computation that is slower than one frame is not automatically a problem to
split. Ask what the player is doing meanwhile. This is the opposite of the frame
budget above and both are right: the budget governs work the player is waiting
through, the pause governs work the player is watching.

Make it a *minimum* pause, never a promise: held keys, repeated updates and low
frame rates must not earn elapsed-time credit, and unsigned 16-bit subtraction
must survive one clock wrap. The whole mechanism is one resident two-byte static.
Details and its 171 assertions: `games/fft/campaign/CORE_AI_PACING.md`.

### Bound every idle clock (FFT, 2026-10-28)

A scheduler that advances actors until one is ready must define what happens when
none ever will -- every actor stopped, asleep or unable to gain priority. FFT's
clock yields an explicit "nothing" event after 1,201 internal phases and
preserves its phase, so the caller resumes instead of restarting. Copying the
original's quirks matters more than tidying them: its forecast clamps a speed of
0 to 1 and predicts a remainder the real selection never consumes, and both are
reproduced on purpose rather than silently corrected.
`games/fft/campaign/CORE_SCHEDULER.md`.

### Allocate by capacity, loop by the validated count (FFT, 2026-10-24)

Storage sized by a compile-time bound, loops driven by the count the data
declares. FFT reserves state, pending actions, rewards, cover and draw order for
`UNIT_CAPACITY` actors and iterates `NUNIT`, the validated encounter count.
Unused records are cleared as absent rather than left stale, and the loader
rejects a descriptor claiming 0 or more than the capacity.

Two practical consequences. A C array at file scope must use the bound, not the
count: a variable bound compiles to a variably modified type and GCC4TI refuses
it at file scope. And a table indexed by the bound is still bounded by the count
at run time, so a 13th actor cannot read past an 11-row table that predates it.
`games/fft/history/campaign/CORE_CAPACITY.md`.

### Reserve capacity in bytes, not in records (FFT, 2026-10-25)

An allocation measured in records cannot be reused by data with a different
stride. FFT's battle topology retains *bytes*, so a smaller map, or one whose
grid has no upper layer and therefore uses a 32-byte row instead of 64, reuses a
larger existing allocation instead of reallocating. Rows that follow the variable
part begin after the current edge rows, not after the ones the allocation was
first sized for, and a failed grow rolls back to the previous binding.

The same milestone shows the storage shape worth copying: store a direction plus
a few cached first-neighbour IDs rather than an explicit ID per link, and keep an
explicit presence bit so no index doubles as an invalid sentinel. Gariland's
150-node topology fell from 7,200 to 5,400 bytes, its five heap requests from
116,094 to 114,296, for two bytes of `Work`.
`games/fft/campaign/CORE_COMPACT.md`.

### Census the content, then gate the expensive path per asset (FFT, 2026-10-25)

Before paying for a general rule everywhere, count how much of your content
actually needs it. FFT read all 109 maps the game can reach off the disc and
found which ones have a single floor, then disabled the upper-layer rules on
those. The discipline that makes such a census safe: build the denominator from
what the game really references (event rows *and* random encounter routes, not a
convenient subset), check **every** terrain variant of a map, and let a map
qualify only if all of its variants do. A filter that looks sensible can quietly
drop a map that needs the path.

Static reference evidence is not a played proof, and the document says so.
`games/fft/campaign/CORE_MAP_PROFILE.md`.

### Darkening a four-grey scene, and two rules about short loops (ti-cycles, 2026-11-27)

Dimming the whole picture so one thing stands out is a focus effect, and on two
bitplanes it is pure bitwise work. With `grey = light + 2 * dark` (`rt.h`), one
level down (`v -> min(v+1,3)`) is `d' = d | l` and `l' = d | ~l`; two levels
(0,1 -> 2 and 2,3 -> 3) is `d' = ~0` and `l' = d`. Both were checked over all
four levels. No LUT, no per-pixel branch.

Over the whole 160x100 picture, both planes, `experiments/gray/darken.c`:

| | cycles |
|---|---:|
| one level, indexed inner loop | 49212 |
| one level, post-increment pointers | **51812** |
| one level, row unrolled | 46638 |
| two levels, indexed inner loop | 40412 |
| two levels, row unrolled | **25234** |
| one level, flat over the 3000-byte plane | 70534 |
| two levels, flat over the 3000-byte plane | 45034 |

Three findings, and two of them contradict rules elsewhere in this file.

**Pointers lose to indexing on a short inner loop.** A 160-pixel row is five
longs, and walking it with post-increment pointers is *slower* than `l[i]`
(51812 against 49212). Pointer walking has to amortise its setup, and five
iterations is not enough. "Pointers instead of indexing" is a default for long
loops, not a law.

**Unroll the row instead.** 5% for one level, **38%** for two, where the body is
five loads, five stores and a constant the compiler can hold in a register.

**Do not widen the work to simplify the loop.** Darkening the full 30-byte
stride removes all row arithmetic and costs 70534 against 46638: 50% more data
beats the simpler loop comfortably. Clip to the visible 20 bytes a row.

A quarter of the rows costs 11660 cycles, close to what FFT already pays to keep
a quarter of its screen copy (`SAVE_K`, 13 kilocycles), so the dimming rides
along with that existing quartered pass instead of being its own frame.
A measured action frame peaks at 263424 of 360000, leaving about 85000 cycles
for the effect itself. `games/fft/campaign/COMBAT_FX.md`.

Datasheet cycles under `ti-cycles`, no emulator or calculator run.

## Hoist what is read again, not what is walked (ti-cycles, FFT, 2026-12-02)

A 68000 inner loop that reads globals pays for them on every iteration, and
GCC 4.1 at -Os will not hoist them: a global can change behind any call, and
the register file is too small for it to keep them anyway. FFT's reach-ring
blit lost **9.2 % of its frame** to exactly that -- `scene_l`, `sc_bytes`,
`sc_plane` reloaded per row, the three multiples of a `vplane` global
recomputed per row for four indexed depth reads, `st.over` and `sc_bytes / 2`
reloaded per word. Copying each into a `const` local at the top of the function
gave -145,000 cycles with no change to the algorithm.

The other half of the lesson is what NOT to do, because every one of these
looked like the same kind of win and all of them lost:

- **Keep a constant trip count.** `for (k = 0; k < 3; k++)` lets GCC index the
  whole body off one induction register. Replacing it with bounds computed once
  per call -- strictly less work -- cost **+177,000 cycles**, because the two
  bounds stay live and the base addresses get rebuilt. A bound that is fixed
  for the call belongs in the data: mask the words the loop reads so the
  out-of-range ones are already zero.
- **Count the walking values.** Each extra pointer advanced per iteration is
  one more thing to spill. Adding two (a second buffer read in a branch) cost
  +84,000; replacing two indexed arrays by one more walking pointer cost
  +220,000. Five induction variables was the point where this loop stopped
  paying for another.
- **Measure one change at a time.** Applied together these came out 66,000
  cycles *worse* than the untouched loop, which reads as "the rewrite failed".
  Applied one by one, four of them were worth 145,000 and four were worth
  negative.

## A budget constant that lies hides the frame it is meant to protect (ti-cycles, FFT, 2026-12-02)

A frame budget made of `#define`d costs only works while each constant matches
what the code actually does. FFT charged `REACH_K 90` for computing a Move
reach; measured with temporary bench zones, the thing costs **183,052**. The
effect is not a wrong number in a report: the optional work that reads the
budget -- here composing the reach rings -- saw `W->left` still positive and
went ahead on a frame that was already full. Setting the constant to the
measured value made that work defer and took **48,308 cycles off the frame**,
with no change to any code that does the work.

So when a frame overruns and its budget says it should not, suspect the
constants before the code. Measure each one against its own zone, and treat a
budget constant as a measurement with a date, not a design parameter.

## Spreading a computation is an audit of its readers, not a loop change
(ti-cycles, FFT, 2026-12-02)

Cutting a long computation into per-frame slices is a few lines. What decides
whether it can be done is the list of everything that reads the result while it
is incomplete. FFT's Move reach -- a 90,134-cycle flood fill into `st.reach` --
had been left whole for exactly that reason: eight runtime readers, and a
partial reach means wrong rings and moves allowed that should not be.

The audit is what made it cheap. Six of the eight readers see a partial reach,
but they sit in **two places**: three inside the scene builder, three inside the
one input block that handles `[2nd]`. Two guards cover all six -- the scene
returns while the spread is pending, and the input block forces the spread to
its end in its own frame. The pivot was noticing that the picker is called **on
input, not every frame**: had it run per frame, forcing would have defeated the
spread entirely and the whole idea would be dead.

So the contract to aim for is **spread opportunistically, finish on demand**:
the worst case is one frame at the old cost, and only when the user is faster
than the spread. And only the one call site that needs it takes the spread path;
the AI's own call and the nested one inside pathfinding still pay it at once,
which keeps the change to the frames that were actually over budget.

Grep every read of the shared state first, and put the result in a table with a
"sees it partial" column. If the readers do not collapse into a couple of
guards, the spread is not worth it.

## Two expensive blocks on the same frame undo the spread that separated them
(ti-cycles, FFT, 2026-12-02)

Spreading two passes separately still leaves the frame where one ends and the
next begins paying for both. Twice in the same change this cost more than the
split had saved:

- The frame that opened the Move menu already redrew the whole scene (~303,000).
  Starting the spread's preparation (60,420) there put it at 363,552. Arming the
  spread with a flag and doing the preparation on the **next** frame, a still
  one: **336,232**.
- The frame that emptied the frontier also paid the exclusions (29,868), and
  then began composing rings at ~30,000 a marker: 375,976. An explicit "done,
  the rings start next frame" state -- one byte -- gave **234,874**.

A boolean "pending" flag is not enough for this: it conflates *not started*,
*running* and *finished but the next stage has not seen it yet*. Spend the extra
state, and make the handover between stages cost a frame on purpose.

## A budget test made before the work overshoots by one unit of work
(ti-cycles, FFT, 2026-12-02)

A loop that stops on `W->left < 0` tests **before** doing the next item, so it
always runs one item past the budget. For FFT's ring composition that item is a
marker, ~30,000 cycles -- and the first ring frame was over by 9,962. Stopping
on `W->left < RING_K` instead, where `RING_K` is one marker's charged cost:
**369,962 -> 326,876**, at the price of one more frame of composition.

The rule is to compare the remaining budget against the cost of the next unit,
not against zero. It is free, and on a machine with a 360,000-cycle frame a
single unit of work is often the whole overrun.

## Work that lands off screen can be spread (ti-cycles, FFT, 2026-12-02)

A pass that is five times the frame budget is not always a pass to make
smaller. Ask first **where its output goes**. FFT composes the reach rings into
an off-screen scene buffer, and the screen is served from a separate copy that
only learns about them when a single patch call runs. So the composition can
stop when the frame's budget is spent and resume on the next frame: nothing on
screen changes until the patch, so the rings still appear all at once -- and the
game keeps animating through the frames that build them, instead of standing
still.

Measured: the worst frame went from 1,747,364 cycles to 536,116, **-78 %**, for
about 2,400 cycles of bookkeeping over the whole pass and five bytes of state.
Total work is unchanged; the latency moves from one 146 ms freeze to ten live
frames.

What such a pass needs, and each of these was a bug waiting to happen:

- **the accumulators that were locals must move into the resumable state** (here
  the bounding box the final patch uses);
- **the per-pass initialisation runs only when the pass starts**, not on every
  entry;
- **a floor of work per frame**, or a frame whose budget is already spent makes
  no progress and the pass never ends;
- **the final commit gets its own frame** when the budget cannot hold it too,
  otherwise the completing frame carries the whole of it;
- **a guard on the assumption itself**: whenever the screen is NOT served from
  the copy, the half-composed buffer would be drawn, so the pass runs to the end
  in one frame instead.

## The write that is already there (ti-cycles, FFT, 2026-12-02)

Before sourcing a value to write into a buffer, ask whether the buffer already
holds it. FFT's reach-ring blit composited its markers into the scene buffer
and, for the pixels the scenery hides, wrote **the background's own colours**
back over them -- colours the scene buffer had held since the background was
drawn, a few hundred cycles earlier in the same function. Masking those bits
out of the write instead (`mv = mask & ~hidden`, one `and`/`or` pair per word)
left the pixels untouched and gave the identical picture.

The saving is not the two reads it removes. It is everything that existed to
make them cheap: the background lives packed in the archive, so each read went
through a decompression cache, which cost **eight LZSA1 band decodes per
frame**, which in turn justified sorting the markers by screen band, a second
geometry pass to compute that sort, and 256 bytes of RAM to hold it. Dropping
the read deleted the whole stack: **-731,884 cycles, -29.5 % of the frame**,
and the RAM back.

So when a cache, a sort or an extra pass exists only to serve one read, price
the read out before optimising the machinery around it.

## Key a cache on its inputs, not on who asked (ti-cycles, FFT, 2026-12-02)

A cache whose key is the *caller* throws its contents away whenever the caller
changes, even when the new caller would have computed exactly the same thing.
FFT kept its terrain graph that way: built once by `edges()`, kept while the
actor's identity, job, status, weather and equipped Movement ability all matched.
Give a unit Move+1 and the key missed, so the graph was rebuilt from scratch --
**3,027,398 cycles, eight frames of the 360,000-cycle budget, inside the one
frame that opens the reach** -- and the rebuilt graph was identical: the same
screen checksum, the same state hash.

**Key it on what it is built from.** Hash the inputs the producer actually
reads, compare, and skip. Here: the jump the graph walks with, the body height
it clears, and the walk/water bits of every tile. 4 bytes in the battle's `Work`
for the hash, 1,224 cycles on the worst frame of a battle that never hits the
case, 2,896,780 cycles off the frame that does.

**Hash the bits the producer reads, not the bytes it reads them from.** The
first attempt hashed each tile's whole byte and saved *nothing*, because a
Movement ability does rewrite that byte -- its cost nibble and its landing bit,
which the search reads and the graph ignores. Masking the hash down to the two
bits the graph actually looks at took the saving from 0 to 2.9M. Before writing
the signature, read the consumer and list the fields it dereferences; a field
that sits next to one of them in the same struct is not one of them.

The counterpart is honesty about what is left. `movement_begin`'s own 256-tile
pass over the cost table stayed, 108,630 cycles: those costs really are the
actor's and really do change. The graph was not, and only measuring the two
separately showed which was which.

**And the key must die with the storage.** The same graph lives in a buffer that
is also lent out: a combat effect unpacks its second part into it while nothing
moves. The hash of the *inputs* still matched afterwards, so the graph was
"current" and every reach after the effect spread over the effect's bytes --
Ramza down to 2 tiles of 35 (FFT QA.md B11, 2026-12-03). An input-keyed cache
has a second invalidation besides "the inputs changed": "the bytes are gone".
Whoever borrows the buffer clears the key, at the moment it writes. A test
double for the lent buffer (a static array of the same size) hides exactly this
bug; lend the real one in the test build too.

## The shipped program's real pace, headless (ti3ds-pc, FFT, 2026-12-03, verified)

TiEmu's core runs the real AMS but charges MOVEM 8-14 cycles and a register shift 4 whatever
their counts. ti3ds-pc can take those two families from the MC68000 datasheet instead
(`POST /datasheet?on=1`, `tools/ti3ds/src/cycles.c`, checked by `test/check_cycles.c`), and
then times the SHIPPED program -- modules, packed images, real heap -- frame by frame: a write
breakpoint on the byte the game writes once per frame gives each frame's period.

- FFT Orbonne, same 60 s segment: 27.9 fps with TiEmu's counts, **27.5** with the datasheet's;
  frames over 1.5 periods 5 against **21**, longest frame 706k against **846k** cycles.
- Two minutes of AI-played battle (datasheet): 21.1 fps, 874 dropped, longest 1.69M cycles.
- A busy-waited grayscale sync (`GrayWaitNSwitches`) keeps the CPU awake through the wait:
  busy cycles then equal the period, so measure the period, not the sleep.
- **That sync quantises the frame rate** (2026-12-04): the HW2+ driver switches planes every
  3 ticks of auto-int 1 (256 Hz, verified: 256.2 ticks per emulated second), and the runtime's
  `RT_GRAY_COPY_PRESENT` path waits for a switch before copying. A frame therefore lasts 9
  ticks (28.4 fps) or 12 (21.3 fps): an FFT walk measured 19 frames of 9, 4 of 12 and 4 of 15,
  25.5 fps for ~406k cycles of work. Dropping the wait gave 28.9 fps but can tear (the driver
  copies a plane in thirds, one a tick); keep it, and make what must keep time catch up
  instead (`rt_catch_up`, `runtime/README.md`).
- **Profile per function on the shipped build**: ti3ds-pc's `/profile` (cycles per instruction
  address, ROM time charged to its RAM caller) with the linker's `--dump` as the symbol table;
  FFT's front end is `games/fft/tools/ti3ds_prof.py` (skill `fft-debug`).
- ti3ds-pc itself: patch 0006 (Titanium RAM straight from the dispatch, the fetch and grayscale
  hooks called only when they can act) took 100 s of emulated battle from 6.9 to 5.3 s of CPU
  with identical RAM, LCD and cycles; `-O3 -flto -march=native` adds ~5 %.


## Put the whole loop in asm, not the primitive inside it (ti-cycles, FFT, 2026-12-15)

FFT's wind effect plots a few points around each water anchor, a frame. Measured on
Gariland's battle (datasheet cycles, steady frames):

| version | cost a frame |
|---|---|
| C loop calling the C plot | 186k |
| C loop gathering points, then one asm batch-plot loop (`surf_plots`) | 163k |
| C loop with an inline asm plot bound to registers (`register ... asm("%aN")`) | 179k |
| the anchor loop itself in asm, plot inlined | **59k** |

The inline primitive made the C loop around it SLOWER: the registers the asm pins are lost
to GCC 4.1's allocator, which then spills the loop's own variables to the stack. The gain is
in the loop's control (counters, address steps, early outs in registers), not in the few
instructions of the plot. Rule: when a loop is hot, move the loop to asm. Avoid an
asm-bound helper inside a C loop. The same pass kept all 87 effects pixel-identical (TI
checksums), with the C left as the PC fallback under `#ifndef __m68k__`.

Divisions by a per-effect constant in a per-frame loop (`t % period`, `k * 7 % 9`) became
counters carried from one call to the next. That is exact, unlike a reciprocal, which
holds only over a bounded range. Two reciprocals were checked exhaustively over their
range: `b / 5 == (b * 205) >> 10` for `b < 60`, `x / 10 == (x * 205) >> 11` for `x < 1029`.
