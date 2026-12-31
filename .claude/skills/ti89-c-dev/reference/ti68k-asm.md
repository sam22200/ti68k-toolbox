# 68000 assembly for the TI-89: when, how, and what the old sources teach

**Project rule: ASM only for a measured hot spot, and only after asking the user.** **FFT is the exception (user's order, 2026-12-12): in `games/fft`, anything
performance-critical goes to asm without asking** (hot loops, per-frame/per-row kernels; the C
stays as the PC fallback, PC = TI checksum, cycles measured before/after; cold code stays C). C first, then
tables, pointers, `muls16`, ExtGraph (`ti68k-performance.md`); ASM is the last step.
**Exception (user rule, 2026-09): common, reusable operations that have a verified asm version are
always used in that version, even in a C program**: link the `.s` and call it with explicit register
bindings (§2), or use an `asm()` block for a few instructions; no need to ask again, and never write
a C version instead. Verified asm routines to reuse:

| Routine | File | Gain over C | C prototype |
|---|---|---|---|
| ZX0 v2 decoder (used by `games/campfire`; packer `lib/zx0pack.py`, recipe in `ti68k-c-patterns.md` §10) | `lib/unpack68k.s` | 2.5× | `u8 *zx0_asm(const u8 *s asm("%a0"), u8 *d asm("%a1")) __attribute__((__regparm__(2)));` |
| LZSA2 block decoder (packer: Emmanuel Marty's own `lzsa -f 2 -r`, format `BlockFormat_LZSA2.md`) | `lib/unpack68k.s` | **1.46× over `zx0_asm`** at two to five points more size (38.8 c/o against 56.6 on a colour plane, 54.6 against 79.6 on an effect image) | `u8 *lzsa2_asm(const u8 *s asm("%a0"), u8 *d asm("%a1")) __attribute__((__regparm__(2)));` |
| LZSA1 block decoder (packer: Emmanuel Marty's own `lzsa -f 1 -r`, format `BlockFormat_LZSA1.md`) | `lib/unpack68k.s` | **2× `zx0_asm`, and it beat the old `lz4_asm` on BOTH axes** (28.3 c/o at 43.3 % against 28.6 at 46.7 %; LZ4 and LZ4W left `lib/` 2026-12-14, unused) | `u8 *lzsa1_asm(const u8 *s asm("%a0"), u8 *d asm("%a1")) __attribute__((__regparm__(2)));` |
| `muls16` (16×16 → 32 multiply) | inline `asm()`, `ti68k-performance.md` §4 | avoids `__mulsi3` | |
| `TriSpans` / `Span2` (verified with ti-cycles; mono caller launched on Titanium) | `games/mode7/src/render.s`; verbatim extraction by `games/tenchu/tools/reuse_mode7.py` | existing flat triangle scanline walker | stack parameters; declarations in `games/mode7/src/mode7.h` |
| Four-grey Dark 1 over a 160x100 picture, both planes (verified with ti-cycles; PC C against TI asm on a real battle frame, same screen checksum) | `games/fft/fxdark.s` | **1.11x** (46,638 -> 42,010): the map wants ten long words at once and the 68000 has eight data registers, so `movem` cannot carry both planes and it goes 3 words then 2 | `void fx_dark_asm(u8 *l asm("%a0"), u8 *d asm("%a1"), short rows asm("%d0"), long stride asm("%d1")) __attribute__((__regparm__(4)));` |
| FFT reach ring composed into the ragged-depth scene, behind the scenery (verified with ti-cycles: `make -C games/fft ring-asm-test`, 3000 random markers, 0 bytes differ from the C; ran on ti3ds-pc in the chapter battle) | `games/fft/ring_scene.inc` (inline `asm()` in the wrapper, chapter build only) | **1.39×** on the test (11,192 -> 8,072 a call), 1.27× in Ramza's first Move (918k -> 723k for 35 rings): rows clipped once, a row's pointers in one `movem`, the words through `(An)+`; 750 bytes against 748 (unrolling the three words: 1.49×, but +154 bytes the battle heap could not spare) | `static void ring_into_scene(const Marker *mk);` (fills a `RingJob`, layout checked at compile time) |
| FFT scene copies: `fcopy` (memcpy of even blocks, an 11-register `movem`), `bg_rows` (the scene shifted into the screen's copy, both planes), `cv_rows` (the camera's 160-pixel window of a scene plane) (verified with ti-cycles: `make -C games/fft scene-asm-test`, 4804 trials, 0 bytes differ; ran on ti3ds-pc in the chapter battle) | `games/fft/scene_asm.inc` (inline `asm()`, every m68k build) | `bg_rows` **1.35×** (27,201 -> 20,150); `cv_rows` ~76 cycles a long against the C's ~90 (two variable shifts a long): a long `rol.l` by the shift, merged with the next one's under `-1 << sh` by `eor/and/eor`; from a shift of 10 the rotation is a `swap` + `ror.l` by 16 - sh (24 cycles a long less at 15: a pan frame's copy 104k -> 89k at worst, 2026-12-12); `fcopy` ~5 cycles a byte | `fcopy(d, s, n)`, `bg_rows(sl, bl, rows, words, sh, sb, splane, boff)`, `cv_rows(s, d, rows, sh, stride)` |
| FFT surface-effect masks: tile diamonds OR'd into a 1-bit plane (odd byte: `rol.l #8` + `or.b` + `or.l 1(An)`), shore edge (neighbour bits by `addx`/`roxr` across a row's five longs), near-water dilation (byte-neighbour OR, then ascending/descending row sweeps), zone columns (`dbra`) and the zone row merge (`rol`/`eor`/`and`, water cleared by `not`/`and`) (verified with ti-cycles: the Gariland battle with each effect forced, PC checksum = TI checksum; `make -C games/fft/campaign surface-fx-test` masks = Studio's) | `games/fft/surface.inc` (inline `asm()`, C fallback under `#ifndef __m68k__`) | water cut **2.6×** (189k -> 73k), edge 1.8× (176k -> 96k), near 2.7× (631k -> 236k), zone row 1.9× (8.7k -> 4.7k) | `surf_or_rows`, `surf_edge_row`, `surf_near_row`, `surf_or_sweep`, `surf_zcols`, `surf_zrow` (static, register bindings) |
| FFT white texture through the water tiles (no plane): each tile row `ror.l` by `x & 15`, ANDed with a texture pre-rotated per word parity (32 rows, `rol`/`swap`), white on the long at the tile's word (`him`) and the wrapped bits on the next word (`lom`, `swap`), one row in two while the camera pans (verified with ti-cycles: Gariland pan carrier, asm checksum = C checksum; `surface-fx-test` 0 pixels differ from the plane) | `games/fft/surface_fx.inc` (inline `asm()`, C fallback under `#ifndef __m68k__`) | added per pan frame: effect 1 **1.43×** (68k -> 47k), 5 **1.81×** (80k -> 44k) | `surf_tex`, `surf_kw_rows` (static, register bindings) |
| FFT human units' composed-row cache slid to a new `x & 15` instead of composed again (each row's two longs hold a 16-bit word shifted by 16 - (x & 15), so `lsl.l`/`lsr.l` by the difference is exact) (verified with ti-cycles: `make -C games/fft/campaign unit-blit-test` PC = TI digest, 48 slides both ways against the pixel oracle) | `games/fft/unit_blit.inc` `unit_blit_slide` (inline `asm()`, C fallback) | ~2.3k a unit against 9,972 to compose: a pan frame's units 127k -> 89k on average (Gariland, Move pan) | `unit_blit_slide(row, n, d)` |

Add each new verified asm routine to this table.

`TriSpans` requires 30-byte rows, two writable planes 0xF00 bytes apart and
clips X to 0..127. Even a monochrome caller must provide both planes; do not
pass a packed 20-byte-row framebuffer or a single plane. Tenchu's reuse supplies
scratch planes and falls back to its C spans for 160-wide or portal-clipped faces.
The extracted 960-byte masks/span/triangle block matches the existing object's
machine code exactly. No new assembly was required for that integration.

Old ASM sources studied: `sources/asm/` (SMA 0.38, Chrono Fantasy, BomberBoy, MegaCar, small demos; 1998–2001,
Fargo/DoorsOS kernel era, A68k syntax). Motorola manual: https://www.nxp.com/docs/en/reference-manual/MC68000UM.pdf

## 1. What it buys (verified)

`experiments/bench/bench3.c` + `m7row.s`, HW3: the Mode 7 row sampler (40 pixels, one table read,
add, shift, mask, texture read per pixel) costs **4,315 cycles in C (-Os) and 2,674 in hand-written
asm: 1.6× faster**, identical output (checked by the program). The gain comes from a tight `dbra`
loop, `(An)+` for both streams and indexed addressing `0(a2,d1.w)` for the texture read. Expect
1.3–2× on such inner loops, nothing on code dominated by ROM calls or ExtGraph routines (they are
already asm). Both versions contain the same `lsr.w #8`, which TiEmu undercounts (it ignores the 2 cycles
per shifted bit, performance §1): the real times are ~14 cycles per pixel higher for both, the gain
smaller in ratio (~1.4×).

Decompressors (`lib/unpack68k.s`, verified on the camp-fire data, game-techniques
§13): LZ4 1.5–1.6× and ZX0 2.5× faster than the same decoders in C (-Os). Bit-stream decoders gain
the most: GCC cannot keep the bit buffer in a register with the carry as the bit.

## 2. Recipes (GCC4TI)

**Separate `.s` file, GNU as syntax** (**verified**: builds, runs, correct result):

```asm
| m7row.s  —  comments start with '|'; registers are written %d0, %a0
	.text
	.even
	.globl m7row_asm
m7row_asm:
	move.l	%a2,-(%sp)          | a2 is callee-saved: save it
	lea	m7map,%a2           | a global C array, referenced by name
	...
0:	move.w	(%a1)+,%d1
	...
	dbra	%d2,0b              | local numeric labels: 0: / 0b (backward) / 0f (forward)
	move.l	(%sp)+,%a2
	rts
```
```c
// C side: bind every parameter to an explicit register, as ExtGraph's _R functions do,
// so the ABI does not depend on -mregparm or any other flag.
void m7row_asm(unsigned char *out asm("%a0"), const short *horz asm("%a1"),
               short cx asm("%d0"), short vrow asm("%d1")) __attribute__((__regparm__(4)));
```
Build: `ti-cc -o name main.c m7row.s` (tigcc assembles `.s` itself).

- **One `.text` in a `.s` file is ONE section, and the linker keeps it whole**
  (**verified**, 2026-12-01): a program calling only `zx0_asm` still carried
  every other routine of `lib/unpack68k.s`; 1,002 bytes of `nop` appended to
  that `.text` grew the `.89z` from 921 to 1,923 bytes although nothing
  referenced them. Give each routine **its own `.section .text.<name>`** (no
  attributes -- GNU as warns `unknown section attribute 'a'` on `"ax"`) and
  ld-tigcc drops it when unreferenced: the same program stayed at 921 bytes,
  and 1,925 once it called the routine. This is what lets a shared `.s` grow:
  `lz4w_asm` was added to `lib/unpack68k.s` rather than shipped as its own file,
  so the ~150 FFT check programs that link that file and never decode LZ4W pay
  nothing and not one link line changed.

- **Motorola operands without `%`** in a `.s` file: `ti-cc ... -Wa,--register-prefix-optional`
  (**verified**, `games/mode7/src/render.s`).
- **`(d8,pc,Xn)` reaches only -128..127 bytes and GNU as truncates a farther offset without an
  error** (**verified**: a table moved after its routine gave wrong masks): keep such tables
  just before the code that indexes them.
- **The same for a short branch: `beq.s` to a label more than 127 bytes away assembles without
  an error into a wrong target** (**verified** under `ti-cycles`, 2026-12-12: FFT's surf skipped
  an empty row over five unrolled kernels and landed inside the first; only the PC = TI checksum
  caught it). Write `.w` (or `jbeq`, which gas sizes itself) for any branch over unrolled code.
- **tigcc returns a pointer in `a0`, not in `d0`** (**verified**, 2026-12-01):
  a routine declared to return `unsigned char *` that only sets `d0` hands back
  garbage, while the decode it just did is perfectly correct -- so the bug shows
  up as a wild pointer in the CALLER. `lz4_asm` in `lib/unpack68k.s` sets both
  and always did; `lz4w_asm` set only `d0` and went unnoticed because FFT
  ignores the return value. Set `a0` and `d0` both.
- Save a callee-saved register **whole**: an old routine saving `d3` with `move.w` then using
  `moveq` into it worked under its TIGCC caller and broke under GCC4TI, which keeps 32-bit values
  in `d3` (**verified**).
- **A68k syntax** (`.asm`, the syntax of all the old sources: `xdef`, `dc.b`, `d0` without `%`) is
  also accepted by tigcc (it calls its bundled `a68k`): compiled by the analysis, not run here.
- **Inline asm** for one instruction (**verified**, `muls16` in `ti68k-performance.md` §4):
  `asm("muls.w %2,%0" : "=d"(r) : "0"(a), "dmi"(b));` Constraints: `d` data register, `a` address
  register, `r` either, `m` memory, `i` immediate, `"0"` = same register as operand 0. Add
  `"memory"` to the clobbers if the asm writes memory the compiler can see.

**Register convention** (GCC m68k): **d0–d2 and a0–a1 are scratch** (the callee may destroy them;
d0 holds the return value); **d3–d7 and a2–a6 must be preserved** (save them with `movem.l` if you
use them). a7 is the stack pointer; a6 may be the frame pointer; with `OPTIMIZE_ROM_CALLS` a5 holds
the ROM-call table, never touch it. With `-mregparm=5` (our default) and no explicit bindings,
scalar arguments arrive in d0, d1, d2 in order and pointers in a0, a1 (checked in the caller's asm),
the rest on the stack. Use explicit `asm("%reg")` bindings anyway.

- **The assembler never says that a `.s` branch is too far (verified, 2026-12-31).** Past 127 bytes it wraps the
  offset and jumps backwards: no error, no warning, an Address Error much later (FFT's snow: `bmi.s 8f`
  at 128 bytes after eight bytes were added to the loop). Write `.w`, or `jmi`/`jra` and let it choose,
  for any branch over half a loop. FFT's `tools/module.py` `short_branches` refuses such a module:
  it assembles the code twice, `.s` as written and free, and compares the sizes.

## 3. 68000 costs for hand optimisation (cycles, no wait states)

| Instruction | Cycles | Note |
|---|---|---|
| `moveq #n,Dn` (−128..127) | 4 | vs 12 for `move.l #n,Dn`: always moveq for small constants |
| `addq`/`subq #1..8` | 4 (reg, .w), 8 (.l) | cheaper than `add #imm` |
| `lea d16(An),Am` | 8 | address arithmetic without touching flags or data registers |
| `move.w (An)+,Dn` | 8 | pointer walk; `d16(An)` costs 12, `d8(An,Xn)` 14 |
| shift/rotate by n | 6 + 2n (.w), 8 + 2n (.l) | `lsr.w #8` = 22: a byte move is often cheaper |
| `mulu.w`/`muls.w` | 38–70 (TiEmu: 66) | the only multiply, 16×16→32 |
| `divu.w` | ~140 | quotient in the low word, remainder in the high word (`swap` to reach it) |
| `dbra Dn,label` | 10 taken, 14 at exit | the cheapest counted loop (16-bit counter) |
| `movem.l regs,(An)` | 8 + 8/register | moves 4 bytes per register: bulk copies and saves |
| `tst.w Dn` | 4 | same speed as `cmp.w #0`, one word shorter |
| `swap Dn` | 4 | exchange the 16-bit halves |
| `bra`/`bcc` taken | 10 | not taken 8 (`.s`) / 12 (`.w`) |
| `jsr`/`rts` | 16–20 / 16 | a call costs ~40 cycles with the stack traffic |

What GCC -Os already does from good C (no ASM needed): `dbra` for `short` count-down loops,
`moveq`, `addq`, pointer post-increment, `muls.w` for 16-bit products used once, reciprocal
multiplies for **unsigned** constant division (`n / 10` on an `unsigned short` compiles to
`mulu.w #52429` + `swap` + shift, and `n % 10` reuses it: no `divu` at all; verified). What only
hand ASM guarantees: keeping loop invariants in registers across a whole loop, `movem.l` bulk
moves, `0(An,Dn.w)` indexed reads in the right place, variable rotates (`rol.w Dn,Dm`) to merge
words, jump chains.

## 4. Idioms from the old sources

- **`movem.l` block moves** (SMA `tiles.asm`): `movem.l (a0)+,d0-d7` / `movem.l d0-d7,(a1)` moves
  32 bytes in two instructions; the basis of every fast screen copy/clear (ExtGraph uses it: use
  `FastCopyScreen_R` rather than writing your own).
- **Threaded dispatch** (SMA/Chrono sprite managers): each object stores the address of its current
  state routine; the scheduler `jsr (a0)`, and a routine can chain to the next with `jmp` instead of
  returning. In C the closest equivalent is an array of state function pointers (one indirect call
  per object), which is usually enough.
- **Many animation rates from one counter without division** (SMA): a rotating one-hot mask
  (`rol.l #1,d3`) or, in C, `if (!(frame & 1))`, `& 3`, `& 7`… per rate.
- **Horizontal flip by table**: `flip_tab[256]` reverses the bits of a byte (SMA `TFlipH`); same in C.
- **Two-plane OR overlay** for "transparent" tiles (SMA `Multi_texturing`): OR the tile planes
  instead of a masked blit when true transparency is not needed.
- **Variable-offset merge with `rol.w Dn,Dm`** (MegaCar `Handle2Screen`): read two words of a big
  bitmap, mask, add, rotate by the runtime bit offset: one aligned output word. In C use the
  aligned-`long` rule (`ti68k-performance.md` §7).
- **Digits with `divu.w #10`** (all the small games): one instruction gives quotient and remainder;
  in C with `unsigned` values GCC does even better (reciprocal multiply, §3).
- **Priority draw list without sorting** (Chrono `sprite::generate`): repeated min-scans over a
  small table build the draw order; a magic end marker (`$01020304`) detects corruption.
- **Threaded dispatch, 2 instructions per emulated opcode** (gb68k `gameboy_cpu.S`, `gbasm.h`): a
  64 KB block of 256 pages × 256 bytes, a6 at its middle; each handler ends with
  `move.b (a4)+,(d16,a6)` which writes the next opcode byte into the high byte of the displacement
  of the following `jmp (0x7fBA,a6)`, landing on that opcode's page (~26 cycles vs ~130 for a C
  `switch`, measured, `ti68k-performance.md` §6). The pages are built at run time from templates
  (with the cycle count patched into a `subq`). Self-modifying: it only patches the jump's
  *extension word*, beyond the 68000's 2-word prefetch; and code in the heap needs the +0x40000
  mirror on HW2 and HW3Patch on the Titanium (verified, patterns §4).
- **Memory map as executable pages** (gb68k): each 256-byte page starts with `movea.l #hostptr,a0`,
  so the pointer is both data (reads) and code (writes jump into the page's own handler: RAM store,
  bank switch, I/O). Emulated PC and SP are host pointers (a4, a2), converted back only on jumps.
- **`addx`/`subx` only clear Z, never set it**: set Z first (`move #4,%ccr`) before a multi-precision
  chain, or the final Z is wrong (gb68k v0.5.0 bug).
- `move.w %sr,Dn` after an add stores Z and C at bits 2 and 0 (the Game Boy flag layout); allowed in
  user mode on the 68000 (not on the 68010+).
- **Global register variables** (`register GB_DATA *g asm("%a5");` in gb68k, `asm("a4")` in
  Fischer's games, who credit it with ~3 KB saved): every access becomes `d16(An)`. Traps: a5
  conflicts with `OPTIMIZE_ROM_CALLS` (use a4); GCC does not save the register for AMS, so wrap
  `_main` with a `movem.l` save/restore (gb68k's asm `__main`); interrupt handlers must not rely on
  it (reload from memory); set it before `TRY` (`ONERR` restores the registers saved at `TRY`).
  Not measured here.

## 5. Porting kernel-era ASM (Fargo / DoorsOS / PreOS) to NOSTUB

- `tios::Name` = an AMS ROM call (`jsr tios::DrawStrXY`): in GCC4TI, the C function of the same
  name. `util::`, `graphlib::`, `genlib::`, `userlib::`, `shrnklib::`, `pk92lib::` are kernel
  libraries that do not exist in NOSTUB: replace them with ExtGraph (sprites, planes, scrolling,
  tilemap), GCC4TI's `gray.h` and our file/RLE code. SMA's `AntiCras.asm` scanning for unresolved
  `jsr $00000000` shows how much these programs depend on the kernel's relocator.
- Arguments of ROM calls are pushed on the stack right to left and popped by the caller
  (`move.w #2,-(a7)` … `jsr` … `addq.l #2,a7`).
- **Hardware hazards to remove**:
  - direct keyboard reads (`move.w mask,$600018` + delay loop + `move.b $60001B,d0`): the settle
    delay is tuned for HW2 timing; use `_rowread`;
  - vector writes through `bclr #2,$600001` (vector-table write protection) and `trap #1` to change
    SR: use `SetIntVec`/`GetIntVec` and `OSSetSR`;
  - interrupt handlers that **replace** int 1 without chaining (Fargo `time.asm`) stop the AMS
    bookkeeping (APD) while running; chain or restore (patterns §4);
  - hard-coded LCD address / writes to the LCD base port `$600010` (Chrono `crash.asm`), raw
    exception-vector patches, reads of private AMS structures (`tios::kb_vars+$1c`): all
    version- and hardware-specific;
  - self-modifying code (SMA's commented-out `Deca_Code`): breaks when the program runs from
    archive or a packed launcher's copy; not worth it (the author replaced it with variable shifts).
- Grayscale: old programs use kernel grayscale; use GCC4TI `GrayOn`/GrayDBuf.
