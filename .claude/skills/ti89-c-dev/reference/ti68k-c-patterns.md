# TI-68k C patterns (GCC4TI / TIGCC, NOSTUB, TI-89 / TI-89 Titanium)

Practical knowledge for writing games and fast programs. Performance rules and measured costs are in
`ti68k-performance.md`. Sources: the GCC4TI docs
(`tools/gcc4ti-bin/doc/html/`, e.g. `kbd__rowread.html`, `intr_SetIntVec.html`), the ExtGraph docs
(`tools/extgraph/DOCS/extgraph.html`), the Puzzle Bobble analysis (`puzzle-bobble-analysis.md`), the
old sources in `sources/` (TICT tutorials, TI-Chess, TICT-Explorer, small games; index in
`sources/README.md`) and tests run in TiEmu (marked **verified**). Game algorithms (AI, 3D,
pathfinding, networking, data encoding) are in `ti68k-game-techniques.md`.

### Bounded fixed-address grayscale targets (verified, Titanium AMS3.10, 2026-11-12)

Copy-present games can hold100 hidden rows per plane while GrayOn retains its
full physical planes. Keep the30-byte stride, clip sprites at both vertical
ends (advance their source at the top), preserve partially visible font rows,
and bound every clear/copy/direct access. Do not call GrayDBufInit or retrieve
its hidden pointers for these shorter allocations. Copy only3000 bytes per
plane after the plane-switch wait; the ordinary GrayDBuf path is unchanged.
FFT's runtime opt-in `RT_DRAW_ROWS=100` saves1688 allocated bytes; guarded PC/
sanitizer/68000 output agrees and one isolated Titanium run checks grayscale,
keyboard rotation and heap cleanup. Full-plane PC diagnostic reads also need
the bounded size. Scope and remaining RAM gate: `games/fft/history/campaign/CORE_RAM_MARGIN.md`.

**TTPack size reporting (packed-header checked):** its input includes the
two-byte variable length word. A raw `.89z` varsize57729 produces packed input
57731, not57729. Compare the little-endian unpacked-length field in the packed
bank when checking executable headroom. `games/fft/tools/headroom.sh` includes it.

## 1. Program skeleton and global directives

**Serialize GCC4TI builds sharing sources (observed on the host):** the driver
creates/removes `.s` and `.o` beside input files, including shared `runtime/core`
and TI backend sources. Concurrent `ti-cc` invocations can delete each other's
intermediates or link an object built with different flags. Run native builds
sequentially, or give each build isolated source/object paths. Host-only tests and
independent asset reads may still run concurrently.

**Unused type declarations can change GCC4TI output (native headless check,
FFT2026-10-28):** adding a four-byte view to an existing same-size context union
regenerates different branch/register choices in three unrelated images at-Os;
two retain their length and one shrinks6 bytes. Controlled preprocessed rebuilds
with only that declaration removed reproduce all three previous images exactly.
Source logic/sizeof equality does not prove binary identity. Compare actual
affected image bytes and validate their callers; do not describe a size-only
comparison as unchanged code. See `games/fft/history/campaign/CORE_HEADROOM.md`.

**Runtime data length (verified headlessly and in TiEmu, FFT affine textures):**
`rt_file(name, &size)` on TI reports the AMS variable's payload length including the
OTH/dat trailer (six bytes in generated `.89y` banks), while the PC backend reports
the raw `.bin` length. Validate a format header and require `size >= expected_data`,
rather than equality to the raw file size. Exact equality silently disabled a native
atlas and fell back to low-poly while the PC loaded textures. Requiring the intended
backend in tests and comparing PC/TI framebuffers caught it; a successful fallback
is not proof that the renderer being benchmarked ran.

```c
#define USE_TI89              // target TI-89 + Titanium → .89z (add USE_TI92PLUS / USE_V200 for others)
#define OPTIMIZE_ROM_CALLS    // keeps the ROM-call table in a register: smaller/faster calls
#define SAVE_SCREEN           // startup code saves and restores the LCD for you
// #define NO_EXIT_SUPPORT    // drop exit()/atexit support (smaller); then never call exit()
// #define MIN_AMS 200        // refuse to run on older AMS if you use newer ROM calls
#include <tigcclib.h>

void _main(void) { ... }      // entry point, NOT main()
```

- `OPTIMIZE_ROM_CALLS` is safe in `DEFINE_INT_HANDLER` handlers of a running program, but **not**
  in callbacks (event handlers, `OSVRegisterTimer`, `vcbprintf`…) nor in handlers that outlive
  `_main` (TSRs: a5 no longer holds the ROM table, TICT S1P3); the compiler warns about some of them.
- **Global and static variables keep their values between runs** when the program runs in place
  (unarchived, not packed): NOSTUB programs execute from their own file (GCC4TI `faq_29.html`,
  TI-Chess re-initialises everything in `_main`). Initialise state in code, not only in the
  declaration. Old games use it on purpose to store high scores in the program itself; it breaks as
  soon as the program is archived or compressed, prefer a data file (§10).
- **Build flags** (now the `ti-cc` default, from L. Debroux's `ti89_authenticator` Makefile):
  `-ffunction-sections -fdata-sections -fomit-frame-pointer -mregparm=5 -mno-bss` plus the linker
  options `--optimize-code --cut-ranges --reorder-sections --remove-unused --merge-constants`.
  **Verified**: Puzzle Bobble 12,849 → 12,067 bytes and still runs on HW2 and HW3; the GrayDBuf,
  rotation and keyboard demos run unchanged. `-mregparm=5` passes parameters in registers for every
  function: hand-written asm routines that read their arguments from the stack must be declared
  `__attribute__((__stkparm__))` (or build with `TI_CC_PLAIN=1`).
- **`Symbol 'RefreshGrayBuffer16B' too far for size 2 reloc`** (**verified**, FFA at 57 KB): with
  `--reorder-sections`, ExtGraph's TileMap modules call each other with 16-bit PC-relative
  references, and ~32 KB of game code and data placed between them breaks the link after a
  harmless change. Link order does not help; move the big const data (sprites, maps) to a data
  file read in place (`rt_file`): FFA 57 → 41 KB links again.
- **`-DCOMPRESSED_FORMAT_RELOCS`** (GCC4TI, compressed relocation table): Puzzle Bobble 12,067 →
  **11,773 bytes** (−2.4 %), runs on the Titanium and the unpatched TI-89 (**verified**). Now in
  `ti-cc`. `-fmerge-all-constants` and `-DMERGE_BSS` changed nothing here. Fischer's games also
  use F-Line ROM calls with `USE_INTERNAL_FLINE_EMULATOR` (−780 B on Sumo, which has many ROM
  calls; +58 B on Bobble) and drop `OPTIMIZE_ROM_CALLS` when a4/a5 hold globals.
- **`register T *g asm("a4")` must be declared before `#include <tigcclib.h>`** (Sumo: a month-long
  "insidious bug"), and set before any `TRY`.
- **Emergency exit from anywhere**: a `noreturn` `LeadOut()` that calls `ER_success()` (pops the
  `TRY` frame), restores vectors/grayscale, frees the bulk block and `exit(0)`s.
- **One bulk allocation** for all planes, buffers, generated sprites and globals, carved with
  alignment and freed once (Hockey/Sumo credit ~700–1,200 bytes to it; keep a guard row after each
  plane: Hockey's 'g' descender overwrote the struct placed after a plane).
- **Program size limits** (**verified**, `experiments/bigprog/`, profiles `89t` and `89u` = TI-89
  HW2 with the official, unpatched AMS 2.09):

  | Program | Titanium, AMS 3.10 | TI-89, AMS 2.09 unpatched |
  |---|---|---|
  | plain, 20 KB / 24.5 KB | runs | runs |
  | plain, ≥ 24.6 KB (30, 60 KB) | **runs** (also archived) | error "ASAP or Exec string too long" |
  | plain + `EXECUTE_IN_GHOST_SPACE`, 30 KB | not needed | same error (the check comes first) |
  | `-pack NAME` launcher, 30 and 60 KB | runs | **runs** |
  | small program + 60 KB data file, archived | runs | runs |

  The AMS 2.xx limit is **24,576 bytes (0x6000) of on-calc size** (the .89z file is ~90 bytes
  bigger); AMS 3.10 has none, only the **64 KB per variable** limit (65,518 bytes) remains. AMSpatch
  (profile `89`) and tiosmod remove the 2.xx limit too. So, from cheapest to heaviest:
  1. **Put the data outside the program** (sprites, maps, levels, texts, tables): one or more data
     variables of up to 64 KB each (`ttbin2oth -89 dat file.bin name`, or written by the program
     itself, §10). Read them **in place** with `SymFindPtr(SYMSTR("name"),0)->handle` +
     `HeapDeref` (+2 to skip the size word): **archived variables are read directly from Flash**
     (pointer 0x37xxxx on the TI-89, 0x9Axxxx on the Titanium), no RAM used; verified on both. Do
     not keep the pointer across heap operations if the file is in RAM (lock it: `HLock`).
  2. **Compress with `-pack NAME`**: `ti-cc -pack gamed -o game game.c` gives a ~1 KB launcher
     `game.89z` plus the compressed program `gamed.89y` (to archive); the launcher decompresses
     into RAM and runs it, bypassing the 24 KB check. Puzzle Bobble: 12,067 → 7,215 (data, .89y file) + 1,095 bytes (launcher)
     (−31 %). Costs a decompression at start-up and RAM for the full program; globals no longer
     persist between runs. Do not use it for DLL-based programs (froze on HW3, §4).
  3. Generate at start-up what can be computed (mirrored sprites §3, tables) into `malloc`
     buffers.
  4. More than 64 KB of **code**: DLLs (§4, model-dependent) or split into several programs
     chained through a data file. Last resort; flash apps (.89k) need a signature.
- **Programs run from a launcher keep their archived copies** (**verified** in TiEmu, Titanium,
  `HeapAvail` read by a probe run after each one): AMS runs an archived ASM program from a RAM
  copy, and when a launcher starts it with `NG_execute`, that copy is freed only when the
  launcher's own top-level command ends. A 12 KB archived scene player left 11.2 KB taken for the
  next chapter; unarchived, 0.2 KB (but its size stays in RAM). A chain of programs therefore
  costs the sum of their files: keep each one a small `-pack` stub (~1.1 KB). Keys queued with
  `OSenqueue(…, kbd_queue())` before returning are not run by HOME (no top-level chaining).
  **The launcher can free each copy itself** (**verified**, Titanium, FFT `fftstory`,
  2026-11-08): the copy is a *twin* symbol; after the child returns, `SymFindPtr` on its full
  name (`main\\name`, flags 0) then, if `flags.bits.twin` and not `hidden` (in use),
  `SymDelTwin(entry)`: free RAM stayed 187,144 bytes across title → scene → battle instead of
  losing 1,008 bytes per child (what HOME's event loop does at the end). This is what let the
  battle's 183 KB of allocations succeed under the supervisor.
- **A running program differs from its file**: tigcclib's startup writes into the executing
  image (saved SP…), so a checksum of the running program (in place, or of its twin) never
  matches the transferred bytes (**verified**: "Damaged/mixed file fftstory"). Integrity checks
  must skip the program that performs them.
- **`-mno-bss` stores uninitialised globals in the file** (**verified**): `unsigned short
  buf[5000];` → 10,399-byte program with the `ti-cc` flags, 785 bytes without `-mno-bss` (the BSS
  block is then allocated and zeroed at each start). `-mno-bss` stays the default (Bobble is 160
  bytes smaller with it), but **big buffers (screen buffers, generated sprites, maps) must be
  `malloc`ed**, never declared as globals. The reverse does not pay for a **hot, often-referenced
  global**: FFT's 1,090-byte `State st` (hundreds of `st.x` accesses) made the 65,277-byte
  opening program 67,092 bytes as the only `section(".bss")` variable (65,804 with
  `COMPRESSED_FORMAT_BSS`); without `-mno-bss` the whole program is 66,830 bytes with
  `COMPRESSED_FORMAT_BSS` and fails to link without it ("too far for size 2 reloc")
  (**verified**, build sizes): each BSS reference costs a relocation.
- `-DUSE_FLINE_ROM_CALLS` (needs `-DMIN_AMS=207`) makes each ROM call a line-1111 trap: slightly
  smaller in some programs, but here **bigger** (12,125 bytes vs 12,067) and every call pays an
  exception: not for games.
- Without `SAVE_SCREEN`, save and restore the screen yourself: `LCD_BUFFER s; LCD_save(s); … LCD_restore(s);`.
- `int` is **16-bit** (TIGCC default). Use `long` for anything above 32767 (scores, timers,
  products like `norm * cos`). `sizeof(int) == 2`.
  Byte pairs promote to that `int`: `(u32)(hi << 8 | lo)` is **negative** for `hi >= 0x80` and
  sign-extends (0xFFFFxxxx); write `(u32)(u16)(hi << 8 | lo)`. Code that passes every PC test
  breaks there (Desolate's 12-px blitter: caught by `make xcheck`, TI ≠ PC checksum).
- Portable bitmaps: `unsigned long` is32 bits on TI but64 bits on an LP64 PC.
  Truncate an intermediate before a following right shift: write
  `(u32)(0xffffffffUL << n) >> 1`, not `(0xffffffffUL << n) >> 1`.
  **Headless PC/TI checked:** Yoshi's outlined tongue differed by one black
  pixel on each row until this cast;1031 LCD checksums then agreed.
- No FPU: avoid `float` in the game loop. Use fixed point (§6) and precomputed tables.
  `sqrt`/`atan2` are fine once at init (Puzzle Bobble's `calc()`).

## 2. The screen

- LCD memory: `LCD_MEM`, **240×128 bits = 3840 bytes (`LCD_SIZE`), 30 bytes per row**, on the
  TI-89 too. Only the top-left **160×100** is visible on a TI-89.
- Pixel address: `base + y*30 + (x>>3)`, mask `0x80 >> (x&7)`. A fast form is `(y<<5)-(y<<1)`.
- Double buffering: draw into a `malloc(LCD_SIZE)` buffer, then `FastCopyScreen(buf, LCD_MEM)`
  (ExtGraph) once per frame. Never draw straight to the visible screen in a game (flicker).
- `PortSet(buf, 239, 127)` redirects every AMS drawing routine (`DrawStr`, `DrawLine`, `printf`…)
  into a buffer (any width/height), `PortRestore()` switches back: build menus, HUD frames and title
  screens off-screen with AMS, then blit. Also the way to pre-render an AMS font into your own glyph
  table once at start-up (`ti68k-performance.md` §7, **verified**).
- **Guard band**: allocate buffers a sprite-height larger than what is shown (e.g. 8 hidden rows) and
  draw new content there; then the unclipped `Fast…` routines are safe everywhere (TICT S1P6).
- Keep your own bitmap strides even (better: a multiple of 4) so rows can be moved with word/long
  copies; an odd stride (World Map: 69 bytes) forbids them.
- Status line: AMS redraws indicators (2ND, BUSY…) from auto-int 1. Redirect it (§4) or it trashes
  your screen. `ST_showHelp("text")` writes a message in the status line after you exit.

## 3. Grayscale (4 levels) with ExtGraph 2

```c
void *light = malloc(LCD_SIZE), *dark = malloc(LCD_SIZE);   // virtual planes; check for NULL!
ClearGrayScreen2B(light, dark);
if (!GrayOn()) { /* free and quit */ }
... per frame:
FastCopyScreen(light, GetPlane(LIGHT_PLANE));   // GetPlane(0)
FastCopyScreen(dark,  GetPlane(DARK_PLANE));    // GetPlane(1)
... on exit:
GrayOff();                                       // BEFORE freeing anything it uses / restoring int 1
```

- Colour = combination of the two planes: `COLOR_WHITE` (neither), `COLOR_LIGHTGRAY` (light
  only), `COLOR_DARKGRAY` (dark only), `COLOR_BLACK` (both). **Always use the enum names**: the
  numeric values changed between ExtGraph 1.x and 2.x (real bug fixed in Puzzle Bobble).
- Plane choice has **logic consequences**: pixel collision tests read one plane. Put decorative
  lines in the plane you do not test.
- Gray sprites take one bitmap per plane: `GraySprite32_XOR(x, y, h, spr_light, spr_dark, light, dark)`.
- **ExtGraph 2 bug: `ClipSprite8_MASK_R` (mono) draws garbage when `x & 15` is 9..15** (the sprite
  straddles a word; its long path does `swap %d1` where `swap %d0` is meant, so the mask is not
  rotated and the data is rotated wrongly). **Verified** HW3: `runtime/tests/xcheck.c` scene 1
  differed from the PC renderer, and emulating the typo on the PC reproduced the calculator's
  checksum exactly. `GrayClipSprite8_MASK_R` is correct: in mono, call it with the same plane
  twice (idempotent) for those x (`rt_ti.c`). The other clipped MASK/RPLC routines (8/16/32, mono
  and grey) matched the PC renderer bit for bit.
  Puzzle Bobble packs both in one array: `long sprites[n][2*h]` → `sprites[i]` (light) and
  `sprites[i]+h` (dark).
- ExtGraph function naming: `GraySprite{8,16,32}_{OR,AND,XOR,MASK,…}`, `…2B` = works on 2 planes,
  `Fast…` = no clipping (**you** must keep coordinates on-screen). Old names such as
  `FastDrawGrayHLine2B` still exist as deprecated aliases of `GrayFastDrawHLine2B`.
- Masked sprite on a background: `GraySprite16_AND(x, y, h, mask, mask, light, dark)` with an
  **inverted** mask (`~shape`) to punch a hole, then `GraySprite32_OR(...)` the sprite into it.
- **White outline for the important sprites** (hero, NPCs, enemies): with 4 greys on a busy
  background a sprite easily melts into the scenery. Make the mask **1 pixel larger than the
  shape** (the shape dilated by one pixel in the 4 or 8 directions): the AND step then clears a
  white ring around the sprite and the OR step draws it inside. Free at run time (a masked sprite
  already costs AND + OR; only the mask data changes), and it can be computed once at start-up
  (`m = s | s<<1 | s>>1 | row above | row below`, on the raw shape rows). Not always needed
  (small items, sprites on a plain background), but always ask the question for the main
  character. Leave room: a 16-pixel-wide sprite with an outline needs a 14-pixel shape, or a
  32-bit-wide routine.
- **Tilting a small sprite (verified on screenshots, `games/flappy/gfx.py`): RotSprite, and only
  45° steps.** Generate the frames offline: Scale2x three times (8×), rotate with nearest
  sampling, take one sample per 8×8 block, then add the outline. On a 13×10 bird, 45° and 90° stay
  clean (pixel diagonals); 20–30° are noise with any method (plain rotation, supersampled majority
  vote, column shear). Use -45°/0°/45°/90° poses and pick by angle thresholds.
- **Second colour set for free: swap the plane pointers** (Hockey team 2, Sumo's second wrestler):
  draw the same sprite with `(dark, light)` instead of `(light, dark)`: light grey ↔ dark grey,
  black stays black. Works with a mask shared by both planes.
- **Masks generated at start-up** from the planes (`mask = ~(light | dark)`: white = transparent,
  3 colours + transparency): no mask data stored, a third less sprite data (Sumo). Or skip the mask
  entirely: `*p &= ~((l | d) << s); *p |= l << s` per plane (Hockey).
- **Big composite frames** (Sumo grappling: both wrestlers in one sprite) halve the draw and
  save/restore work when two sprites always overlap.
- **Sprite table that encodes mirrors** (Sumo): an entry with `light == NULL` is a mirror; its height
  field is the source index (0 = previous entry), a magic mask value means vertical. 12 tumbling
  frames from 4 drawn; a 160×100 frame from one mirrored 80×50 quarter. Keep light and dark planes
  contiguous (`[2][h * bw]`) and one `SpriteX8_MIRROR_H_R(2 * h, …)` mirrors both at once (a
  vertical mirror needs one call per plane). Round every generated block to an **even size**
  (odd-sized packing gave Sumo an Address Error with 16/32-bit routines), and do not patch pointers
  into the program's own globals (only works because Sumo is packed: patterns §1).
- **Generate mirrored sprites at start-up** (advanced, saves program size): store each sprite
  facing one way only and build the other orientations into a `malloc` buffer before the game
  starts (not a global array: `-mno-bss`, §1). A few ms of start-up for up to 2–4× less sprite data;
  worth it for animated characters (walk cycles left/right, top-down games up/down). Tested on PC:
  ```c
  static unsigned char rev8[256];                     // bit-reversed bytes, built once
  void make_rev8(void) { unsigned short i; for (i = 0; i < 256; i++) { unsigned char b = i, r = 0, k;
      for (k = 0; k < 8; k++) { r = (r << 1) | (b & 1); b >>= 1; } rev8[i] = r; } }
  // horizontal mirror, 16-pixel-wide rows; the shape uses the w leftmost pixels
  void hflip16(const unsigned short *s, unsigned short *d, unsigned short h, unsigned short w)
  { while (h--) { unsigned short r = *s++; *d++ = (unsigned short)((rev8[r & 0xFF] << 8) | rev8[r >> 8]) << (16 - w); } }
  // vertical mirror: rows in reverse order
  void vflip(const unsigned short *s, unsigned short *d, unsigned short h)
  { const unsigned short *e = s + h; while (h--) *d++ = *--e; }
  ```
  **Prefer ExtGraph's own routines** (**verified** identical to the code above, HW3):
  `SpriteX8_MIRROR_H_R(h, src, bytewidth, dst)`, `SpriteX8_MIRROR_V_R`, `SpriteX8_MIRROR_HV_R`,
  `FastSprite16_MIRROR_H_R(h, src, dst)` (8/32 variants, 256-byte table, faster), and 90° rotations
  `SpriteX8X8_ROTATE_RIGHT_R`/`_LEFT_R` (both dimensions multiples of 8). **Never in place**
  (`src == dst`): `SpriteX8_MIRROR_H_R` writes each row backwards from its end, so with
  bytewidth 2 the right byte is overwritten before it is read (FFT's actor cache: PC/TI screens
  differed until it mirrored from a stack copy; **verified** under `ti-cycles`). Widths must be multiples of
  8: for a narrower shape shift the mirrored rows left by `16 - w` afterwards (Sumo does). Sumo
  builds all its mirrored tiles at start-up and marks "mirror of the previous entry" with a NULL
  pointer in the sprite table. Flip **both planes and the mask**. Not worth it for asymmetric sprites (a sword in the right
  hand, lit from one side) or when the flipped copies do not fit in RAM.
- XOR drawing = cheap erase: drawing the same sprite twice with XOR restores the background. That
  is how Puzzle Bobble moves the ball (erase, move, redraw), but XOR only works if nothing else was
  drawn over it in between.
- `GrayOn()` copies `LCD_MEM` into the dark plane only and clears the light one: a black screen
  turns dark gray until the program draws, with whatever AMS left on it (BUSY). Copy the dark
  plane to the light one at once, auto-int 1 masked: the screen stays as it was, and a loading
  picture can then be drawn in grays. A picture one gray darker is bitwise: light' = dark | ~light,
  dark' = dark | light (three times: black). **Verified** headless on the real AMS (ti3ds-pc),
  `RT_LOADING` in `rt_ti.c`, FFT's `campaign/loading.c`.
- Grayscale uses auto-int 1 internally: `GrayOn()` installs its own int-1 handler, which **chains to
  whatever int-1 vector was installed before it**. That is why you redirect int 1 *before*
  `GrayOn()` (§4). `GraySetInt1Handler(h)` changes the chained handler after `GrayOn()` (restore
  `DUMMY_HANDLER`/the old one before `GrayOff()`): a counting handler there gives a **free 256 Hz
  clock** that leaves int 5 and the AMS timers alone (**verified**: still 256 Hz with grayscale on,
  HW2 and HW3).

### Offline sprite contrast and outlines

Use this for character, object and scenery-tile conversion to four greys. Perform the
colour work offline, before packing the two planes; avoid a per-frame contrast pass.
The tested FFT scenery contrast pass leaves actor artwork unchanged: its threshold
factor is an example for dry textures, not a validated universal character preset.

- **Keep luminance and opacity separate until the final conversion.** Downsample/filter
  source art before four-grey quantization. Exclude transparent samples from colour
  averages/votes so the transparent sheet background does not darken/lighten the border.
  Keep an explicit opacity mask: white clothing, eye glints and the white outline must
  remain opaque. Deriving transparency from `light | dark` would erase them.
- **Strengthen tone separation at conversion time.** Given ascending luminance thresholds
  `t0,t1,t2`, tightening them with `t_new = t1 + k * (t - t1)`, `0 < k < 1`, makes more
  pixels black/white while retaining both greys. FFT selected `k=0.65` for dry scenery;
  compare original and stronger variants before choosing a sprite's thresholds. Start
  from source luminance/palette, not an already quantized two-bit image; lost shades
  cannot be recovered. Avoid crushing faces, weapons or pose-defining details into black.
- **Separate the silhouette from both light and dark backgrounds.** For final-size opaque
  shape `S`, a four-neighbour example is `inner = S & ~erode4(S)` (black inside the shape)
  and `ring = dilate4(S) & ~S` (white outside). Pack opacity as `S | ring`. Existing masked
  drawing clears both planes under the opaque mask, then writes the sprite colours.
  Use the external white ring for main actors; the extra black inner contour is useful
  when it does not erase thin limbs or small faces. Reserve padding and a stable foot
  anchor across all animation poses; generate the contour after scaling to final size.
- **Repair only the details that matter at native size.** FFT's actor converter uses
  opaque-sample votes, excludes the source black line from interior colour voting,
  draws a fresh black silhouette/white ring, lightens face tones and places separated
  eyes after reduction. Its palette thresholds and face/eye rules are source-specific;
  do not apply them blindly to a different sheet. Prefer readable shapes over blanket
  dithering inside small actors.

**Cost boundary:** remapping colours and changing an existing mask add no runtime filter
or new draw pass when the sprite dimensions/format stay the same. A required width-class
increase (e.g. 16 to 32 pixels), added mask, larger bounds or changed compression can cost
RAM, Flash and cycles. Measure those changes rather than calling every outline free.
Do not confuse the normal external white ring with an occluded actor's x-ray silhouette:
retain the existing cover test and mask exposed/hidden parts separately, as below.

**Evidence and review:** FFT's existing actor pipeline is
[`units.py`](../../../../games/fft/tools/units.py) (`sprite`); its separate dry-scenery
threshold comparison is
[`texture_contrast_review.py`](../../../../games/fft/tools/texture_contrast_review.py).
Compare identical poses/cameras over white, black and textured backgrounds, including
water, overlap and partial cover. Review at 160x100; use headless PC/TI pixel comparisons
to check transparency and occlusion. The scenery review's GIF cadence is not measured FPS.

### Offline scenery contrast and height contours (FFT, 2026-10-16)

**Reusable method, implemented and visually selected in FFT:** stronger scenery contrast
plus one-pixel contours at real height boundaries. PC comparisons preserve tactical state
and occlusion data; a bounded Titanium TiEmu demo also displays the selected ISO assets.
This changes asset colours, not the calculator's LCD contrast register.

1. **Filter before four-grey quantization.** Keep source luminance until after downsampling
   (FFT uses 4x4 samples per output pixel). Start from established thresholds `t0,t1,t2`;
   tighten them around the middle: `ti_new = t1 + k * (ti - t1)`. FFT's selected `k = 0.65`
   puts more dry scenery into black/white while keeping both greys. This is a reviewed
   art parameter, not a universal value for every palette or game. Retain the background
   mask so an empty sky does not affect threshold selection or acquire texture noise.
   **Orbonne counterexample (PC/native68000 checked, 2026-10-18):** thresholds from
   one shaded orientation bleached 71.1% of lit scenery in the opposite view. Per-view
   1/50/96 percentiles excluding sky/black cutaway sides, after mild offline texture
   filtering, leave 4.0% white there. Most scenery uses the middle greys; actors keep
   their contrast. Four packed views cost only +3 B, with unchanged depths/masks,
   RAM and ordinary average cycle counts. See `games/fft/history/opening/BENCHMARK.md`.
   The subsequent Orbonne contour/water/animation fix costs +4,421 archive bytes
   and +2 RAM bytes. Do not reuse the colour-only timing/size result for it.
2. **Treat materials separately.** Applying the dry-surface contrast to FFT's canal made
   the water too white. ISO keeps the original water colours; perspective uses light/dark
   grey water, with sparse animated glints drawn separately. Preserve the actors' existing
   white silhouette outlines instead of applying a final contrast filter to the whole LCD.
3. **Find structural edges from geometry, not texture pixels.** Canonicalize each mesh
   edge's endpoint pair and gather its adjacent faces. FFT keeps a top/sloping face meeting
   a vertical wall: ledges, stairs, banks, roof and platform lips. This excludes coplanar
   seams, triangulation diagonals and the grid between equal-height tiles. Its normal
   tests are `abs(ny)/length > 0.5` for tops and `< 0.2` for walls; adapt these heuristics
   to the game's slopes and coordinate convention. They do not detect every possible crease.
4. **Test visibility before painting.** Project each edge through the same camera as the
   scenery, interpolate its depth and compare samples to the existing offline depth image.
   Reject samples hidden by a roof or foreground wall; use only a small tolerance for the
   edge's own face/slope. FFT samples four times per output-pixel extent. Its depth sign
   and `0.15` tolerance belong to its projection; do not copy them into a different depth
   representation without checking. Paint the final stroke at native output resolution.
5. **Use opposite extreme tones.** With logical levels `0=white .. 3=black`, choose black
   over levels 0/1 and white over 2/3. One visible pixel is enough for a height boundary;
   doubling it can hide small stairs or actors. Review mixed-material edges: local colour
   switching may look broken, even when every pixel has strong contrast.
6. **Bake only into scenery colour planes.** Preserve collision, height, depth and cover
   masks byte-for-byte. Draw actors, cursor, reach and effects afterwards. Any background
   restoration/cache must use the same styled colours, or moving a cursor restores an
   unstyled patch. Ship only the selected variant in place of the old asset; the PC's
   all-style comparison bank is not a requirement for production.

**Cost boundary:** baked contours need no per-frame detection/drawing and no additional
view buffer when they replace the existing colours. Compressed bytes and decode time can
still increase; measurements are in `ti68k-performance.md`, "FFT isometric contours".

**Actor occlusion readability (PC/native68000 checked, 2026-10-17):** hollow x-ray
contours over busy high-contrast scenery can look like normally filled actors because
the roof texture shows through their masked interiors. FFT now makes covered body
interiors opaque white while keeping the black/white contour and exposed artwork;
covered shadows remain transparent. Reuse the existing interior/cover masks, not a
new per-pixel world-depth pass. The correction adds no asset/RAM allocation (+80 B
in the bounded native config binary). `make -C games/fft iso-silhouette-check` checks
768 cases and38,166 hidden body pixels on PC and native68000. Distinguish a lost
occlusion mask from poor silhouette contrast; total changed-pixel area is no longer
a useful proxy for exposed body detail after white fill is introduced.
A freely moving 3D camera needs projected, visibility-tested edges again: the offline
zero-per-frame-cost result does not apply to that renderer. For a 2D height grid, deriving
candidate boundaries from unequal neighbour heights is now implemented in FFT's
low-poly F1/F5 rotation (headless PC/native 68000 checked, 2026-10-17). Reuse projected
tile corners, collect top lips against lower neighbours, draw after that column's fill,
then let nearer columns overwrite hidden strokes in the existing painter order. Select
the opposite extreme from the known flat top shade rather than reading every pixel.
This is approximate column visibility, not the fixed-view mesh depth test. Native
160x100 turns add 125.269 ms mean CPU (+11.55%), 552 code bytes and no Work/assets;
the 608-picture checks and scope are in [TURN_EDGES.md](../../../../games/fft/TURN_EDGES.md).

**Review recipe:** replay identical cameras, inputs and actor animation for original,
contrast-only and contrast+contours; check unchanged depth/state and that new contour
pixels stay inside the geometry mask. Compare at 160x100 and check water, crowded stairs,
dark roofs, sprite outlines and occluded ledges. Pack/decode the complete production
asset, not just its colour preview, to measure real storage/load overhead.

Source recipe: [FFT style notes](../../../../games/fft/history/ISOMETRIC_STYLE.md),
[`isometric_style.py`](../../../../games/fft/tools/isometric_style.py) (`ledges`, `outline`,
`prepare_iso`), [bounded TiEmu capture](../../../../games/fft/history/TIEMU_CAMERA_DEMO.md).

### Double buffering with GrayDBuf (preferred for grayscale games)

GCC4TI's grayscale has built-in double buffering: two pairs of planes, the visible pair is switched
by changing a pointer, so there is **no copy at all**, and the switch is synchronised with the plane
switch, so there is no tearing and no "phasing" (one plane showing the new frame, the other the old).

```c
void *dbuf = malloc(GRAYDBUFFER_SIZE);          // check NULL
SetIntVec(AUTO_INT_1, DUMMY_HANDLER);
if (!GrayOn()) ...;
GrayDBufInit(dbuf);                             // current planes become buffer 0
while (running) {
    void *l = GrayDBufGetHiddenPlane(LIGHT_PLANE), *d = GrayDBufGetHiddenPlane(DARK_PLANE);
    FastClearScreen_R(l); FastClearScreen_R(d); ...draw...;
    GrayDBufToggleSync();                       // waits for the next plane switch, then swaps
}
GrayOff();                                      // also ends double buffering; then free(dbuf)
```

- **Verified** (`experiments/gray/dbuf.c`, same numbers on HW2 and HW3): the plane switch rate is
  **~85/s**; with `GrayDBufToggleSync()` the loop runs at most one frame per switch (85 fps), and
  each frame saves the two `FastCopyScreen_R` (~35,000 real cycles; TiEmu shows ~4,800 because it
  undercounts `movem`, performance §1). But `GrayDBufToggleSync()` **waits** for the next switch: in a
  loop that is not limited anyway, a partial 160×100 copy (ExciteBike, Sumo) can beat it. Drawing into RAM planes and copying
  without sync ran at 570 fps in the same test but tears. For a 30 fps game: frame limiter on the
  timer (§6), then `GrayDBufToggleSync()`.
- **What grayscale really costs on HW2 and the Titanium** (read in GCC4TI's
  `tools/gcc4ti/trunk/tigcc/archive/gray.s`, `__gray_int1_handler_hw2`). The HW2+ LCD does not read RAM:
  its controller keeps its own copy and watches CPU writes to 0x4C00. So the driver *copies* the
  plane to show into 0x4C00. At each flip of the LCD sync bit (below, ~85/s), it copies one third of a
  plane (1,280 bytes) per auto-int 1, using 14-register `movem.l`. The plane sequence is light, dark,
  dark, and the second dark frame is not copied. That makes ~57 plane copies/s at ~17k real cycles
  each, plus a 15-register save per int 1 (256/s): **~1M cycles/s, ~9 % of the CPU**, on hardware. TiEmu
  undercounts `movem`, so this is invisible in the emulator. Budget ~360k cycles per frame at 30 fps,
  not 400k. GrayDBuf only avoids *our* copies. HW1 flips the LCD base address (port 0x600010)
  instead and pays nothing.
- **LCD frame sync bit** (**verified**, `experiments/hwsync/hwsync.c`, HW2 and HW3): bit 7 of the byte
  port `0x70001D` toggles each time the LCD restarts at line 0. It toggles **85 times per second** on
  both models. This is the signal the grayscale driver waits for. In a black-and-white game, poll it
  (`while (!((*(volatile unsigned char *)0x70001D ^ prev) & 0x80));`) before drawing, to avoid tearing.
  HW1 has no such bit.
- `GrayAdjust(n)` changes the logical LCD height (port 0x600012) to move the refresh rate away from a
  beat with the plane switches (±10 useful). It persists after exit and darkens the screen. The docs
  call it mostly obsolete on HW2+. Offer it as a hidden key at most.
- After `GrayDBufInit`, do not use `GrayGetPlane`/`GetPlane` for drawing; use
  `GrayDBufGetHiddenPlane`. `GrayGetSwitchCount()` / `GrayWaitNSwitches(n)` sync other loops to the
  plane switches (2 switches = one full gray frame).
- Do not call `idle()` while grayscale is on (GCC4TI docs: it disturbs the grayscale timing).
- **Sleep in the frame limiter instead** (**verified**, HW2 and HW3, `experiments/gray/sleep.c`):
  `while ((unsigned short)(ticks - last) < 8) pokeIO(0x600005, 0x1D);` stops the CPU until the next
  interrupt (bits 0–4 of 0x600005 = auto-ints 1–5 that wake it; 0x1D leaves out int 2, so a held
  key does not wake it; ON always does). Same 32 fps and 85 plane switches/s as a busy wait, but
  the loop runs 269 times per second instead of 183,000: battery saved, and unlike an empty loop
  the compiler cannot delete it. Use it inside a tick-based limiter, never as a fixed number of
  sleeps per frame (Fischer's games: speed then depends on the model).

## 4. Interrupts (auto-ints)

| Vector | Rate | Used for |
|---|---|---|
| `AUTO_INT_1` (0x64) | 256 Hz on HW2/HW3/HW4 (~350 Hz HW1) | AMS keyboard scan, status line, grayscale |
| `AUTO_INT_2` | ~600 Hz while a key is held | key press |
| `AUTO_INT_3` | 1 Hz HW2 clock; USB on HW3/HW4 | |
| `AUTO_INT_5` (0x74) | ~19 Hz, programmable | AMS timers (`OSRegisterTimer`, APD) → the usual **game clock** |
| `AUTO_INT_6` | ON key | |

Standard game setup (as in Puzzle Bobble, and the pattern from `intr_DUMMY_HANDLER.html`):

```c
INT_HANDLER old_int1, old_int5;
volatile long ticks = 0;                 // every variable shared with a handler is volatile

DEFINE_INT_HANDLER(my_int5) {            // not a normal function: only pass it to SetIntVec
    ticks++;
    ExecuteHandler(old_int5);            // chain to AMS so its timers keep running
}

old_int1 = GetIntVec(AUTO_INT_1);
SetIntVec(AUTO_INT_1, DUMMY_HANDLER);    // AMS keyboard/status line off; grayscale chains to "nothing"
old_int5 = GetIntVec(AUTO_INT_5);
SetIntVec(AUTO_INT_5, my_int5);
unsigned char old_start = PRG_getStart();
PRG_setStart(0xFC);                      // optional: faster int 5 (see below)
GrayOn();
... game ...
GrayOff();                               // first: grayscale's int-1 handler goes away
PRG_setStart(old_start);                 // restore exactly what AMS had
SetIntVec(AUTO_INT_5, old_int5);
SetIntVec(AUTO_INT_1, old_int1);
GKeyFlush();                             // don't leave the game's keypresses in the AMS buffer
```

- **Restore every vector and port you touched, in reverse order**, on every exit path. A missing
  restore crashes the calculator later, not right away.
- Auto-int 5 rate: a counter counts up from the "start" value (`PRG_setStart`, I/O port
  `0x600017`) through 0xFF to 0x00, fires, and reloads: **period = 257 − start** counts of a
  **~1024 Hz** base (`PRG_setRate(1)`, OSC2/2⁹). **Verified** (`experiments/timers/irate.c`,
  against the 256 Hz int 1, itself checked against the wall clock), **identical on HW2 and HW3**:

  | start | 0xB2 | 0xCC (AMS default) | 0xF2 | 0xF7 | 0xFC |
  |---|---|---|---|---|---|
  | int-5 rate | 13 Hz | 19.3 Hz | 68 Hz | 102 Hz | 205 Hz |

  The **AMS default is 0xCC on both the Titanium (AMS 3.10) and the TI-89 HW2 (AMS 2.09)**
  (**verified** from a fresh state). 0xB2 is the HW1 value (slower base clock, ~13 Hz × 1.5 ≈ 20 Hz);
  old code that writes 0xB2 "if not HW2" treats the Titanium as HW1 and leaves AMS running at 13 Hz
  after exit (Puzzle Bobble did: **verified**, fixed in our port). An earlier note here claimed 0xB2
  was the Titanium default: that reading was taken after Puzzle Bobble had run. Always
  `old = PRG_getStart()` … `PRG_setStart(old)`.
- To get the same tick rate on every model, pick the start value from the table (e.g. 0xF7 ≈ 100 Hz
  for a stopwatch, Stopwatch89 converts with `ticks * 100 / 102`); on HW1 the base is slower.
- Speeding up int 5 also speeds up **AMS timers** (`OSRegisterTimer` waits, auto power-down):
  anything timed with `USER_TIMER` runs faster while the game runs.
- `ExecuteHandler` may only be called from inside a `DEFINE_INT_HANDLER` (else Privilege Violation).
- Keep handlers tiny: increment counters, set flags. No drawing, no `malloc`, no ROM calls that are
  not interrupt-safe.
- Reading a `long` written by an interrupt is safe on the 68000 (`move.l` is not interruptible).
  A read-modify-write on shared state (`x = x + 1` from both sides) is not.
- Need to detect the hardware? Use `HW_VERSION` (1, 2, 3 = Titanium; verified), not the old
  hand-written `GetHardwareVersion()` that reads the ROM base with `*(long*)0xC8 & 0x600000`: the
  Titanium's ROM is at 0x800000, the mask gives 0 and the function reads garbage and answers "HW1"
  (Puzzle Bobble, TICT-Explorer's battery code). Old `hw == 2 ? a : b` tests therefore give the
  Titanium the HW1 value.
- **Cheap black-and-white setup**: `short old_sr = OSSetSR(0x0400); … OSSetSR(old_sr);` masks
  interrupt levels 1–4 (AMS keyboard/status line, key interrupt, int 3, **link**) while int 5 and
  the AMS timers keep running (Nibble, Tunnel, Falldown, Jezzball). Useless with grayscale (needs
  int 1) and kills link-cable play (int 4). Old games never restore SR: always do. `ngetchx()`
  still works under this mask (**verified** HW2 and HW3: AMS lowers the mask while it waits).
- **Game logic inside the interrupt** (Mode7 Engine, F-Zero): the main loop only draws, as fast
  as it can, and the int-1 handler runs the game step on a countdown (`if (!--next) { next =
  SPEED; step(); }`). It decouples logic rate from frame rate, but the handler then runs arbitrary
  code (physics, link I/O): only safe if that code never calls non-reentrant ROM routines and shares
  no half-updated state with the renderer. Prefer the main-loop fixed timestep (§6) unless you
  need it.
- HW1 correction without touching the timer (Mode7 Engine): a fractional accumulator in the
  handler (`acc += FREQ; if (acc <= 32768) return; acc -= 32768;`) skips the right share of ticks.
- TSRs and "ghost space" tricks (`enter_ghost_space()`, `EX_patch(p + 0x40002)`, running code
  through the 0x40000 RAM mirror: TICT S1P3, TICT-Explorer, liss89 launchers) are HW1/HW2-only
  ways around the execution protection; they fail on the Titanium without HW3Patch. Never call
  non-reentrant ROM routines (`sprintf`, `ST_showHelp`) from an interrupt, and never restore a
  vector blindly in a TSR (another program may have hooked it since).
- **DLLs** (TIGCC `LoadDLL`/`_DLL_call`, used by Crystal Engine to go past the program size limit;
  the FAT engine's own loader works the same way). **Verified** with the GCC4TI example DLL
  (`experiments/dll/`, TiEmu, no HW3Patch):

  | Loader built… | TI-89 HW2 (AMS 2.09) | Titanium (AMS 3.10) |
  |---|---|---|
  | plain | `LoadDLL` = 1 (`DLL_NOTINGHOSTSPACE`) | **works** |
  | `#define EXECUTE_IN_GHOST_SPACE` | **works** | refused at start ("HW3Patch required") |
  | exe-packed (`-pack name`) | **works** | `LoadDLL` = 0, then the first DLL call **freezes** the calculator |

  **A DLL loaded after big allocations crashes when called on an unpatched Titanium**
  (**verified**, TiEmu, AMS 3.10, `experiments/dll/`): the GCC4TI example loaded first sits at
  0x3F828 and its call works; after three 50,000-byte `malloc`s it lands at 0x1AE0A and the
  first call crashes (RAM execution is only allowed where AMS placed programs). A runtime
  game always allocates its planes first, so every module call crashed, whatever the
  calling convention or link options. Modules need HW3Patch, or code kept inside the
  program's own block: code copied at run time into a zone reserved in the program
  (initialised data) and called **works** after the same allocations (`overlay.c`: the zone
  at 0x3FE28 returns its value), so overlays live in the program, not in the heap.
  **Position-independent modules** (**verified**, TiEmu Titanium, `picmod.c`/`picrun.c`,
  built by `picmod.sh`): `tigcc -c -mpcrel` leaves only PC-relative references, already laid
  out by the assembler, so `objcopy -O binary` gives an image that runs wherever it is
  copied; an archived data variable holds it, the program copies it into its zone and calls
  it with a context of pointers (data, the runtime's drawing) every frame under greys. A
  module may call nothing else: no library, no program symbol (the script refuses
  undefined symbols). **Verified in a game** (FFT, `games/fft/module.h`, `tools/module.py`,
  TiEmu Titanium, `-pack` program): the zone inside an exe-packed program runs too. With
  `-mpcrel`, GCC4TI still puts constants (`.rodata.*`) and uninitialised statics (`.lcomm`)
  in other sections, joined only by relocations: rewrite the `-S` output so that every
  section directive becomes `.text` (and `.lcomm x,n` a label plus `.skip n`), then the
  assembler resolves everything alone; drop tigcclib.h's `__ref_all_*` marks. GCC's
  `__divsi3`/`__mulsi3` take stack arguments: define them in the module as `__stkparm__`
  wrappers calling the core's through the context. AMS ROM calls (`memset`, ...) need
  nothing: they read the ROM table at a fixed address. Measured: reaching the core's state
  through a context pointer cost the FFT AI ~8 % cycles.
  **Native compiler observation (FFT services,2026-11-23, not an emulator
  claim):** a local byte array initializer such as `u8 active[12]={0}` can
  synthesize a raw `memset` relocation even when source-level calls are routed
  through a module context macro. Use an uninitialized array followed by the
  explicit context-bound `memset(active,0,sizeof active)`. Re-export with the
  normal relocation/undefined-symbol guard; never admit the implicit libcall.
  No single unpatched binary works on both: a DLL game needs HW3Patch on the Titanium, or two
  builds. Exports are called by **ordinal**: never reorder the export list. For big games, split the
  **data** into separate files (§10) instead: HW3-safe and simpler.
  Useful idiom from FAT: fill a function-pointer table with a "not linked" stub that flashes the
  screen, never NULL, so a call before loading fails visibly.
- A handler that owns its state avoids races: the main loop only sets a request flag
  (`reset = 1`), the handler does the reset (TICT S1P2, TI-Chess keyboard latch). For clocks keep
  **one** tick counter and derive h:m:s in the main loop; reading three variables separately can
  show 00:59:59 → 01:59:00.
- **Changing the game speed via the int-5 rate** (ExciteBike cheat): period = 257 − start, so
  "half speed" is `start' = 257 − 2 × (257 − start)`, not `start / 2` (0xCC/2 made it 2.9× slower).
- **Replacing int 5 breaks AMS timers** (**verified**): `LIO_RecvData`'s timeout never expires
  (blocks until ON; `ti68k-game-techniques.md` §7), nor does `OSTimerExpired(APD_TIMER)`.
- **`tilog` does not understand `%lu`** (**verified**, TiEmu): a 32-bit argument makes it print
  two unrelated numbers rather than failing, which looks exactly like corrupted data. The
  project debugs from the log ring rather than screenshots, so this one wastes real time: log
  32-bit values as two 16-bit halves, or read them from the screen for that one check.
- **Running code you generated or copied into RAM** (**verified**, `experiments/heapcode/`): a heap
  block containing `moveq #42,d0; rts`:

  | Model (unpatched) | call the block's address | call address + 0x40000 |
  |---|---|---|
  | TI-89 HW2, AMS 2.09 | works near the top of RAM (0x3Fxxx), **freezes** at 0x311B4 | **works** (ghost mirror) |
  | Titanium, AMS 3.10 | works at 0x3Fxxx, **freezes** at 0x311B4 | Address Error |

  The execution protection is per RAM region on both models; HW2 is bypassed through the
  0x40000 mirror (what gb68k does: `if (HW_VERSION == 2) addr += 0x40000`), the Titanium has no
  mirror and needs HW3Patch. **With HW3Patch 1.03** (**verified**, TiEmu Titanium AMS 3.10,
  `heaplow.c`): the block at 0x18F18 after 150 KB of allocations, which freezes unpatched,
  returns; the patch survives a saved state. FFT's modules run from a heap zone this way.
  Detect the patch as GCC4TI's `_execute_in_ghost_space` does: HW_VERSION >= 3 and either
  word 92 bytes into `EX_stoBCD` (ROM table entry 0xC0) is 0 (patch in Flash) or the long at
  0xAC is 0x100 (patch in RAM); FFT's `launcher.c` refuses to start otherwise. So self-generated code (dynamic recompilers, code in data files) is not
  portable unpatched; keep code in the program itself.
- **A single heap block stops at 65,518 bytes** (**verified**, TiEmu Titanium AMS 3.10 with
  HW3Patch, `experiments/heapbig/`): with 188,982 bytes of heap free, `HeapAllocPtr` grants
  65,000 and refuses 65,520; a binary search between them lands on **65,518**, the same figure
  as the per-variable limit, and the refusal is a hard ceiling rather than fragmentation. The
  block it does grant executes (the `moveq #42,d0; rts` stub returns 42 at its base). So any
  one contiguous code image - a packed executable unpacked into RAM, a generated routine, an
  overlay - is capped there whatever the free heap says. Past that a program has to be split
  into several images, which is what FFT's module zone does (`games/fft/module.h`); writing
  your own self-extractor does not help, because an image that size has to be relocated and
  `-mpcrel` is limited to a 32 KB displacement.
- **TIGCC's `-pack` used to stop 582 bytes early, and no longer does** (**verified**,
  `tools/gcc4ti-patches/`): TTPack refused any input over 64,936 bytes, which is
  `0xffff - 0x258 + 1`, because pucrunch checked `startAddr + inlen - 1 > 0xffff` with
  `startAddr` set to the **C64 load address** `0x258`. The TI output path uses that address
  nowhere - `SavePack` writes only the sixteen-byte `PackedHeader`, and the decompressor bounds
  its output with that header's 16-bit original-size field while every LZ reference is relative
  to the output pointer - so the real limit is 65,535. Checked three ways before shipping: the
  packed output is byte for byte identical below the old limit, a real 65,059-byte image
  round-trips exactly through `ttpack` then `ttunpack`, and a 65,265-byte packed program runs
  on a Titanium with its payload intact (`experiments/heapbig/bigpack.c`).
- ON key as a "boss key" (gb68k): an auto-int 6 handler that only sets a flag, polled by the game to
  quick-save and quit (not tested here).

## 5. Keyboard

Two worlds; do not mix them in the same phase:

- **"Just pressed" in the same word** (Sumo): keep last frame's action keys in spare high bits
  (`keys = (keys & 0x30) << 2` before reading), then
  `#define TAP(k) ((HELD(k) | (keys & ((k) << 2))) == (k))`; choose the logical bit layout equal to
  the TI-89's row 0 (up, left, down, right, 2nd, shift) so the TI-89 read is one `_rowread(~1) & 0x3F`.
  Remappable keys: store `{row, col}` pairs, `(RowKey){RR_ESC}` compiles since `RR_*` expands to
  `row, col`; but read each needed row once, not one `_keytest` per key (Hockey does 7+ reads).
- A **"teacher key"** (instant quit from every screen) is standard in these games.
- **Read the keyboard once per frame into a bitmask** (Hockey `KeyScan`): read the needed
  `_rowread` rows once, pack the game keys into one `unsigned short` (per-model row/bit tables),
  then `keys & K_UP` everywhere; press edges = `keys & ~old_keys`, combinations are one test, and
  the whole frame sees one snapshot. GCC4TI's `BEGIN_KEYTEST … _keytest_optimized(RR_…) …
  END_KEYTEST` groups keys of the same row into one read and stays portable across models.

| AMS keyboard (`ngetchx`, `kbhit`, `GKeyIn`) | Direct matrix (`_rowread`, `_keytest`) |
|---|---|
| needs auto-int 1 running | works with int 1 redirected (recommended) |
| one key at a time, buffered, with repeat | any number of keys held at once, no buffer |
| menus, text input, "press a key" screens | game loops |

- Use `ngetchx()` **before** redirecting int 1 (title screen), `_rowread` after. With int 1 on
  `DUMMY_HANDLER`, `ngetchx()` would wait forever.
- The docs recommend redirecting **both auto-int 1 and 5** while using `_rowread`, because the AMS
  keyboard code in those interrupts can interfere. Puzzle Bobble redirects 1 and chains 5 to AMS;
  it works, but a key read can occasionally glitch.
- `_rowread(mask)`: bits **set** in `mask` mask rows out; the result has a bit set for each
  pressed key of the selected rows. Read row *r* with `_rowread(~((short)(1<<r)))`. Prefer
  `_keytest(RR_ESC)` style constants from `compat.h` (portable to the TI-92+/V200).

TI-89 matrix (row = bit of the mask, column = bit of the result):

| Row | b7 | b6 | b5 | b4 | b3 | b2 | b1 | b0 |
|---|---|---|---|---|---|---|---|---|
| 0 | alpha | ◆ | shift | 2nd | right | down | left | up |
| 1 | F5 | CLEAR | ^ | / | * | − | + | ENTER |
| 2 | F4 | ← | T | , | 9 | 6 | 3 | (−) |
| 3 | F3 | CATALOG | Z | ) | 8 | 5 | 2 | . |
| 4 | F2 | MODE | Y | ( | 7 | 4 | 1 | 0 |
| 5 | F1 | HOME | X | = | \| | EE | STO | APPS |
| 6 | | | | | | | | ESC |

So `_rowread(0x7E) & 0x02` is **LEFT** and `& 0x08` is **RIGHT** (`0x7E` = `~(1<<0)` in the low
byte). Puzzle Bobble's comments call 0x08 "Left", which is wrong; the angle maths makes the
behaviour right anyway. ON is not in the matrix (auto-int 6).

- Pressing three keys at the corners of a rectangle makes the fourth read as pressed (ghosting).
- No edge detection is built in: `_rowread` reports "held". For "fire once", either compare with
  the previous frame's state or add a cooldown (Puzzle Bobble: `ticks - last_shot > 50`).
- **Keyboard latch in auto-int 1** (TI-Chess `interrupt.c`): scan one row per interrupt, latch
  press edges, let the handler clear the latches on request. **Verified** on HW2 and HW3
  (`experiments/keys/latch.c`): with a main loop polling once per second, the latch caught 5 of 5
  ENTER taps, plain `_rowread` polling 1 of 5. Initialise `orow[]` with the current rows before
  installing it, or the key that launched the program counts as a press.
  ```c
  static volatile unsigned char trow[7], clear_req; static unsigned char orow[7], r;
  DEFINE_INT_HANDLER(kbd) {                    // int 1; under grayscale: GraySetInt1Handler(kbd)
      unsigned char n;
      if (clear_req) { memset((void *)trow, 0, 7); clear_req = 0; }
      n = _rowread(~(1 << r));
      trow[r] |= ~orow[r] & n;                 // new presses since the last clear
      orow[r] = n;
      if (++r == 7) r = 0;                     // each row sampled ~36 times/s
  }
  ```
  Main loop: `if (trow[1] & 1) …ENTER pressed…; clear_req = 1;`. Polling is a bit test, short
  taps are never lost during a slow frame, and edges come free. Held state: keep `orow` too.
  Debounce by requiring two equal samples rather than busy-waiting after each key (TI-Chess waits
  150 ms).
- Without a latch, **poll the keys inside the frame wait** and keep the last direction pressed
  (Nibble), so short taps between frames are not lost. Snake-like games: ignore the 180° reverse.
- Auto power-down in a custom input loop: `OSTimerRestart(APD_TIMER)` on entry, then
  `if (OSTimerExpired(APD_TIMER)) { off(); OSTimerRestart(APD_TIMER); }` (TI-Chess, TICT-Explorer,
  TICT S1P6); needs int 5 still chained to AMS. After `off()`, grayscale may need resyncing.
- **Key masks wider than a byte** (**verified**, FFA menu on the Titanium): the runtime's
  `input_pressed(K_B | K_ESC)` is a `u32` and ESC is bit 9; stored into a `u8` it is always 0, so
  ESC and ENTER did nothing in the menus while shift and 2nd worked. Compare with `!= 0` first.
- `_rowread(0)` (no row masked) returns the OR of all rows: `while (_rowread(0));` waits until
  every key is released (keyreleased demo; used in our benchmarks).
- AMS key codes: the auto-repeat flag is 0x800 (`key & ~0x800`); `OSdequeue(&key, kbd_queue())`
  is a non-blocking read for menus. Use the `KEY_*` constants, not per-model numbers.
- Before returning to AMS: `GKeyFlush()` and wait until all keys are released, or the keys still
  held are interpreted by the home screen.
- `off()` (Puzzle Bobble on CLEAR) powers the calculator down and resumes after ON. Test it: it
  runs with your interrupt vectors installed.

## 6. Timing and game loop

```c
long frame = ticks;
while (running) {
    if (ticks - frame < FRAME_TICKS) continue;   // frame limiter driven by int 5
    frame = ticks;
    update(); draw_to_buffers(); copy_buffers_to_screen();
}
```

- The frame rate then follows the int-5 speed (start value) and not the CPU speed, which differs
  between hardware versions: good. If you busy-wait on `ticks`, the variable must
  be `volatile`.
- Animations can be driven by "time since event" (Puzzle Bobble: erase fade = `(ticks - t0) >> 4`,
  falling = quadratic in elapsed ticks) instead of per-frame counters: they keep their speed when a
  frame is slow.
- `OSRegisterTimer(USER_TIMER, n)` + `OSTimerExpired` gives a delay in int-5 ticks (~20/s at the
  default rate). Call `OSFreeTimer` first; it runs faster if you sped int 5 up.
- **Never time anything with an empty loop.** GCC4TI at -Os deletes `for(i=0;i<n;i++){}` entirely
  (**verified**: `experiments/codegen/delay.c` compiles to a bare `rts`): every old game timed this way (Falldown, Tunnel, Jezzball, both
  Tetris, TI-Chess `WaitForMillis`) runs with no delay at all once recompiled. The loops were also
  calibrated per CPU. Replace them with the timer-driven frame limiter above. A loop that calls
  `_rowread` survives only by luck.

## 7. Maths without floats

- Fixed point: store positions as `x << 4` (1/16 pixel), draw at `x >> 4`. Speeds are then fractional.
- Angles as `unsigned char` 0–255 (wrap for free), trig from a `signed char sin_tab[256]` scaled
  by 127 (`tools/bin/ti-table sin`), cos = `sin_tab[(unsigned char)(a + 64)]`, `(r * SIN(a)) >> 7`.
  Beware 16-bit overflow on the products (r × 127 must stay below 32768). Puzzle Bobble uses two
  `int` tables (1 KB); one `signed char` table (256 bytes) is enough. Rotation, atan2, reciprocal
  tables: `ti68k-performance.md` §3.
- `random(n)` / `randomize()` from TIGCC's stdlib (seeded from the clock). Seed **once** at start:
  calling `randomize()` before every piece (both Tetris) correlates the pieces with time.
  `random(1)` is always 0.
- Rounding: `>> n` on a negative value rounds towards −∞. Chaining several rotations, each with its
  own `>> 7`, accumulates a bias (3D tutorial ex5: ~1.5 units on a 20-unit cube). Add half before
  shifting (`(v + 64) >> 7`) or keep more fraction bits and shift once at the end.

## 8. Collisions

- **Signed viewport positions plus unsigned dimensions need explicit signed
  sums** (headless PC/TI verified, Minish M4). On a16-bit TI `int`, signed
  `short x` plus unsigned `short w` becomes unsigned; on the PC both promote
  to signed32-bit `int`. For an entirely left-clipped rectangle, `x+w` can
  therefore become a huge positive bound on the TI. Compute
  `short right=x+(short)w`, reject empty clipped bounds, then convert to
  unsigned row/byte indices. Include entirely offscreen rectangles in PC/TI
  screen comparisons, not only partial clipping. This fixed a full-width
  canopy restoration and a365688-cycle transient route frame.

- Pixel-perfect, by reading a plane: AND the sprite with the screen bytes under it (Puzzle
  Bobble's `test_sprite`, reading 4 bytes per row with a 30-byte stride). It is exact, but it tests
  **everything** drawn in that plane (walls, lines, text). Keep a dedicated plane or buffer, or
  test a logical grid instead.
- Grid games: keep a logical array (`storage[row][col]`) as the source of truth, redraw from it,
  and use flood fill (BFS with an explicit queue; avoid deep recursion on a small stack) for
  "matching groups" and "floating pieces" (Puzzle Bobble's `three()` and `fall()`). Reading the
  screen with `GetPix` instead (tetris_src, Nibble, Tunnel) is ~600 cycles per test and ties the game
  logic to what is drawn.
- **Sentinel borders**: surround the logical grid with "wall" cells (tetrisc: column 0 and 12, rows
  19–21 set to 1; TI-Chess 10×12 board with `OUTSIDE` squares) so movement, collision and scan
  loops need no bounds checks and stop by themselves.
- Ball against axis-aligned walls: test and bounce **one axis at a time** (`if hit(x+vx, y) vx=-vx;
  if hit(x, y+vy) vy=-vy;` then move): robust in corners (Jezzball). With 8-bit angles the
  reflections are free: `a = -a` (horizontal wall), `a = 128 - a` (vertical wall).
- **Tile maps** (Zelda): a per-tile-type property table (solid, water, animated…) instead of
  per-cell flags; a short list of the animated cells of the current screen (no map scan per frame);
  collide a 16×16 sprite with up to 4 tiles, each blocking only a smaller "core", axes resolved one
  at a time and the position snapped to the tile edge: corner sliding for free.
- Exception to "never test the screen": an effect that must interact with whatever is already
  displayed (snow settling on the current screen, TICT snow demo) is right to use the framebuffer
  as its state.
- Draw and test in the same pass when a line or trail grows: `hit |= GETPIX(obstacles, x, y);
  SETPIX(plane, x, y);` (Jezzball).

## 9. Memory and stack

- Check every `malloc`/`calloc` result, and free everything on exit (Puzzle Bobble checks none).
- **Never `free(NULL)`**: AMS `HeapFreePtr` crashes with an Address Error (**verified** HW3,
  `runtime/platform-ti68k/rt_ti.c`: a lazily allocated buffer freed unconditionally). Guard with
  `if (p) free(p);`. Combined with statics surviving between runs (§1), a pointer freed in one run
  and freed again in the next crashes too: reset such statics at the top of `_main`.
- The stack is limited: big local arrays are risky. Puzzle Bobble puts `int check[12][15]` and
  two `int store[200]` (~1.2 KB) on the stack in both `three()` and `fall()`, and `three()` calls
  `fall()`, so ~2.3 KB are live at once. Make such work arrays `static` or global.
- `NO_EXIT_SUPPORT` makes the binary smaller but forbids `exit()`; cleanup must go through the end
  of `_main`.
- **Reserve block** (TI-Chess): `malloc` a spare ~8 KB block first, allocate everything else,
  then free the reserve just before `GrayOn()` (which allocates) and before writing save files: the
  last critical allocation cannot fail even when RAM is nearly full.
- Free-memory check before big allocations: `HeapCompress(); HeapAvail()`, `FreeHandles()`,
  `EM_survey()` for the archive (TICT-Explorer info screen).
- **A temporary smaller scene can prevent its later growth** (**verified**, isolated
  Titanium AMS3.10, FFT ABI99,2026-11-24): allocating a narrow scene/Work before
  the locked actor cache left58376 total free but only53948 allocatable after
  freeing that scene; its54334-byte wide replacement failed. Bootstrap now
  allocates depth/actors first and waits for the actual descriptor to reserve
  scene/Work once. The same wide13-unit case runs, rotates and exits with436
  free/max430 bytes, returning every battle allocation. Host malloc and the
  cycle runner did not reproduce this AMS fragmentation. Validate both total
  and largest free block; do not infer successful cold replacement from totals.
  Evidence: `games/fft/history/campaign/INSTALLED_RAM_ABI99.md` and `x/wide-ram/`.
- **AMS splits a free block only when the rest is 10 bytes or more**, else it hands over the
  whole block: a block is up to 8 bytes larger than asked (**verified**, ti3ds-pc, Titanium
  AMS 3.10, 2026-12-20: heap filled, one 4,000-byte hole, `HeapAlloc(HeapMax() - r)` read with
  `HeapSize` -- r 0-4 got 4,000, r 6+ got the request). Code or checks that find a block by its
  size must allow that slack (FFT ram-check, `tools/ti3ds/src/monitor.c`).
- **Cleanup that always runs**: wrap the game in `TRY … FINALLY … ENDFINAL` (`error.h`, with `#define ENABLE_ERROR_RETURN`) so
  `GrayOff()`, vector and timer restores run even when a ROM call throws (memory error…).
  **Verified** (`experiments/errors/tryfin.c`, HW3): an AMS error thrown while grayscale is on runs
  the `FINALLY` block (grayscale off, int 1 restored), AMS then shows the "Memory" error dialog and
  the calculator stays usable. A **CPU exception is not caught**: a word write at an odd address
  gives AMS's fatal "Address Error" screen (calculator hung, reset needed) and `FINALLY` never
  runs. Keep `short`/`long` accesses even.
  TICT-Explorer goes further and redirects CPU exception vectors (address error, illegal
  instruction, divide by zero) to a stub that raises an AMS error (`ER_throw`, line-1010 opcode
  `0xA006`) caught by that frame; its table has an offset bug (only the first three vectors are
  right) and it leaks the exception frame: do not copy it as is.
- **GCC4TI miscompiles a `(u16)` product under a range test** (found under `ti-cycles`, read in
  the generated asm; `games/fft` milestone 19): `if (d >= 0xFD) return p + (u16)(240 + d - 0xFD)
  * 156U;` compiled to `p + 30739`, a wrong constant that ignores `d` (odd: an Address Error on
  the next word read). The same expression without the test, or written `p + 240UL * 156 +
  (u8)(d - 0xFD) * 156`, is right. The PC build and the unit tests cannot see it: give every new
  pointer path an `xcheck` scenario, and read the asm (`tigcc -S`) when a TI-only fault appears.
- **An odd-sized `u8` member shifts the buffers after it to odd addresses** (found under
  `ti-cycles`, `games/fft` milestone 20): GCC aligns a `short`/`long` member, not a `u8` array,
  so `u8 en[150], ej;` in a work struct left every following `u8` buffer at an odd address, and
  the code reading one of them as words (a rotation buffer cast to `u16 *`) took an Address
  Error on the TI only. Keep each `u8` group's size even (a pad byte) or put new byte tables at
  the struct's end, after the buffers read as words.
- Stack size: measure instead of guessing: fill the free stack with a pattern at `_main`, run the
  game, scan for the high-water mark. Never put screen-sized buffers on the stack (TI-Chess dialogs
  put 7.5 KB there, even from inside its recursive search; path.c puts 5.8 KB).
- Never `HeapUnlock` a handle you did not lock (`if (!HeapGetLock(h)) { HLock(h); mine = 1; }`):
  unlocking the running program lets the heap compressor move code that is executing
  (TICT-Explorer crash, history v0.26).
- Lock heap blocks you keep a pointer to (`p = HLock(h)`, not `HeapDeref(h)`) before any other
  allocation: **verified** (Mode 7 rebuild, `games/mode7/`): `GrayOn()`'s `HeapAllocHigh`
  compacted the heap and moved the unlocked texture blocks under their pointers. `HeapFree`
  takes a locked handle.
- AMS names that clash with ordinary identifiers (tigcclib macros, compile errors far from the
  cause): `FillTriangle` (ROM call), `off` (macro).

## 10. Files: save games, high scores, level packs

A variable's type is its **last byte** (`STR_TAG`, `PIC_TAG`, `OTH_TAG`…); an OTH ("other") file
carries a custom extension of up to 4 characters just before it. Data files are the clean way to
save; they survive archiving, unlike data stored in the program (§1).

Layout: `[size.w][data][0]["ext"][0][OTH_TAG]`, where the size word counts the bytes after it.
Runtime detail checked with `ti-cycles` (Sonic data, 2026-10-05): TI `rt_file`
reports that AMS size, including the extension/tag trailer; the PC reports the
raw `.bin` length. A 23,046-byte payload with extension `dat` reports 23,052
on TI. Validate a declared payload end with `end <= size`, plus magic and
internal offsets; exact equality with the raw payload length rejects valid TI data.
Also **verified** on original HW2 / stock AMS 2.09 in TiEmu (Tenchu, 2026-10-14):
archived `dat` geometry/sprite banks load in place with this trailer-aware validation.
**Verified** round trip on HW2 and HW3 (`experiments/files/savetest.c`), including the archived case:

```c
#define EXT "sav"
#define DATA_LEN (sizeof(SAVE) + 1 + sizeof(EXT) + 1)          // data, 0, "sav\0", OTH_TAG

SYM_ENTRY *se = SymFindPtr(SYMSTR("tsave"), 0);              // load (works if archived too)
if (se) { const unsigned char *p = HeapDeref(se->handle);
          if (*(const unsigned short *)p == DATA_LEN && p[2 + DATA_LEN - 1] == OTH_TAG)
              memcpy(&save, p + 2, sizeof(SAVE)); }              // then check magic + version

if (se && se->flags.bits.archived)                            // save: unarchive FIRST
    EM_moveSymFromExtMem(SYMSTR("tsave"), HS_NULL);
HANDLE h = HeapAlloc(2 + DATA_LEN);  if (h == H_NULL) fail;
HSym hs = SymAdd(SYMSTR("tsave"));   if (hs.folder == 0) { HeapFree(h); fail; }  // replaces old var
DerefSym(hs)->handle = h;
unsigned char *p = HeapDeref(h);
*(unsigned short *)p = DATA_LEN;  memcpy(p + 2, &save, sizeof(SAVE));
p += 2 + sizeof(SAVE);  *p++ = 0;  memcpy(p, EXT, sizeof(EXT));  p[sizeof(EXT)] = OTH_TAG;
```

- **`SymAdd` over an archived variable keeps its archived flag** while you attach a RAM handle: the
  variable is then corrupt (VAR-LINK still shows it archived; the next unarchive fails with
  "Variable is locked, protected or archived"). **Verified**: always unarchive before rewriting.
- VAR-LINK shows the file with type `sav` (its extension) and its size.

**Simpler, also verified** (HW3, `experiments/files/fsave.c`; Xchange does this): stdio in binary
mode writes the size word itself, and the result is byte-for-byte the layout above:
```c
FILE *f = fopen("mydata", "wb");               // NOT the running program's own name (NULL)
fwrite(&save, sizeof save, 1, f);
fputc(0, f); fputs("sav", f); fputc(0, f); fputc(OTH_TAG, f);
fclose(f);                                      // → size word = sizeof save + 6
```
Unarchive first and archive after if needed, as above.
- Put a **magic number and a version** at the start of the data (`C4UL('B','K','W','0')`) and fall
  back to defaults when they do not match; check the length before reading.
- Keep every `short`/`long` field at an **even offset** (68000 address error otherwise).
- `symptr->flags.bits.hidden = 1` hides the file from VAR-LINK.
- Read in place with `HeapDeref` (works for archived files too); lock only if not already locked.
- The runtime does it for games: `rt_save` records the data, `rt_ti.c` writes and archives the
  variable after the teardown (**verified**, Titanium, FFA save/Continue, 2026-09-27).
- **Borrowed save buffer (verified headlessly on68000, FFT,2026-10-24):** `rt_save`
  retains the pointer, not a copy. Its bytes must survive frame-buffer/Work release
  and code-overlay eviction until `save_write` finishes. FFT keeps a save tail
  beside its longer-lived battle State, freed only by final exit cleanup. A
  temporary cache or an evictable module's static array cannot provide that lifetime.
- Write saves **after the teardown** (grayscale off, vectors restored): `SymAdd` can open a
  "create folder?" dialog and archive operations can start a garbage-collect dialog, both need AMS.
  Archive afterwards (`EM_moveSymToExtMem`) if the save must survive a RAM reset.
- Finding your level packs anywhere: `SymFindFirst(NULL, 2)` / `SymFindNext()` walks every folder;
  recognise your files by extension and magic. Hold `FolderOp(NULL, FOP_ALL_FOLDERS | FOP_LOCK)`
  during the walk and restart it after any allocation: `SYM_ENTRY*` pointers die when the heap is
  compacted.
- Compact encodings (TI-Chess): 4-bit cells, 16-bit moves (from 6 | to 6 | extra), flags in spare
  top bits; store the start state plus the move list and replay it on load (it rebuilds undo
  history for free). More in `ti68k-game-techniques.md`.
- **Big content in a separate data file** (CalcRogue): all monster/item/map data and strings live
  in an OTH variable found and locked once at start-up; every cross-reference is an **offset** from
  the file start, never a pointer, so the file can be archived, read in place and moved. It keeps
  the program small, needs no DLL and is HW3-safe: the preferred way to grow a big game.
- General RLE (CalcRogue): escape byte + (value, count) for runs of any value, short runs written
  literally. Write struct arrays **field by field** (byte 0 of every record, then byte 1…) before
  RLE, so mostly-constant fields become long runs.
- **Large level/graphics data: ZX0 + `zx0_asm`** (**verified**, `games/campfire`: 20,776 bytes of
  tiles, sprites and fire → an 11,138-byte stream, program 24,365 → 15,457 bytes, unpacked in
  ~0.1 s at start-up; runs on the Titanium and on an unpatched TI-89). Shared files in `lib/`:
  `unpack68k.s` (asm decoders), `unpack68k.h` (prototypes), `zx0pack.py` (packer on the PC, checks
  the round trip with `tools/bin/dzx0`). Recipe:
  1. On the PC, pack the raw bytes exactly as the 68000 reads them (big-endian words/longs):
     `python3 lib/zx0pack.py level.bin zlevel.h zlevel` writes `zlevel[]` and `ZLEVEL_RAW_LEN`. For
     several arrays, write a small script that concatenates them, records each offset and calls
     `zx0pack.pack(raw)` / `zx0pack.c_array(name, packed)` (example: `games/campfire/tools/pack.py`,
     run after `extract.py`, turns `data.h` into `zdata.h`).
  2. In C: `#include "../../lib/unpack68k.h"`, `buf = malloc(ZLEVEL_RAW_LEN)`,
     `zx0_asm(zlevel, buf)`, then point the tile map, sprites… at `buf + offset` (store **offsets**
     in the header, not pointers; fill the pointer tables at start-up every run). Keep offsets even
     for word/long data.
  3. Build: `ti-cc -o name main.c ../../lib/unpack68k.s`.
  Pitfall: never name a struct field `off` (or another ROM-call name): tigcclib defines it as a
  macro. For data unpacked during play, LZSA1 (`lzsa1_asm`) is ~2× faster to unpack at a few
  points more size (`unpack68k.h`; LZ4 left `lib/` 2026-12-14). Older route: `ttpack` (`tools/gcc4ti-bin/bin`) + ExtGraph's `UnpackBuffer`
  (`extgraph.h`, ttunpack), 2× slower than `zx0_asm` and 20 % bigger. For data dominated by one
  byte value, a 15-instruction RLE (literal bytes + `count, ESC` for runs of that value, ESC chosen
  to never appear) saved >10 % in TICT S1P6.

- **Archive layout** (gb68k readme, not tested): the archive is made of 64 KB Flash blocks and a
  variable cannot span two; 48 KB files leave 16 KB holes. Size big data files to pair up (gb68k
  uses 56 KB) or keep them small.
- **Auto-archive after saving** (ExciteBike, Sumo) so the save survives a crash; call
  `EM_findEmptySlot(size)` first to avoid the garbage-collection prompt. Their size argument is
  wrong (they pass one byte of the size word): pass the full `unsigned short` size + 2.
- **Standard AMS open / save-as dialogs**: `VarOpen`/`VarNew` (chip8-ti68k `startup.c`) give a file
  picker for OTH files for free (check the minimum AMS version before relying on them).
- **Text input under grayscale** (ExciteBike): `GraySetInt1Handler(ams_int1)` temporarily restores
  AMS's int 1 so `ngetchx`/`OSdequeue` work, then back to `DUMMY_HANDLER`.
- Save the RNG seed (`__randseed`) in save states: a save/load round trip stays deterministic
  (chip8-ti68k).
- **Never `memcpy` a range of struct fields to save settings** (Sumo, Hockey): padding between
  fields shifts everything (Sumo loses the low byte of its best score: 95 bytes copied, span 96,
  checked with `offsetof`). Write an explicit record with a magic number and a version.
- **Files found by scanning every variable for a magic word** at offset 2 (ExciteBike tracks, Sumo
  wrestlers): also check the OTH tag and the extension, lock the folder table (`FolderOp`) and bound
  the result array.
- **Text input inside a grayscale game**: `GrayOff`, restore AMS int 1/5, `DialogNewSimple` +
  `DialogAddRequest` + `DialogDo`, then reinstall everything (Sumo editor). Simpler than a home-made
  text field; `ngetchx`-based input with the 0x800 repeat flag masked is the alternative.
- Save and archive on exit only if something changed (Hockey rewrites and re-archives its config
  on every exit: Flash wear), and after restoring the interrupt vectors, not before (Sumo).
- **C → TI-Basic channel and program chaining** (Worms68k): a Basic launcher
  `Loop: wmenu(): If wormrun="1": Exit: EndIf: wgame(): EndLoop` runs a menu program and the game
  alternately; the C side writes the string variable `wormrun` to say "quit"
  (`fputc(0); fputc('1'); fputc(0); fputc(STR_TAG)` via `fopen("wormrun","wb")`), and settings pass
  through a data file. Splits a big game into several programs (each under 24 KB for AMS 2.xx) and
  lets Basic glue them. Not tested here.

## 11. Portability checklist (TI-89 HW2 ↔ Titanium)

- Recompile old sources; do not trust old `.89z` binaries (HW3 crashes).
- Compile once, test on both emulator profiles (`TI_CALC=89t`, `TI_CALC=89`).
- Use `HW_VERSION`, `PRG_getStart()`, `GetPlane()`, and enum colours: nothing hard-coded.
- Old code traps when porting: empty delay loops (deleted by the compiler, §6), ROM-base hardware
  detection (§4), ghost-space launchers and TSRs (§4), multi-line inline-asm string literals
  (GCC 4.x rejects some: use `\n` escapes or the ExtGraph routine), `return` inside a `TRY` block
  (leaks the error frame: leave through `ENDTRY`/`ENDFINAL`), fonts pulled out of the ROM at
  hard-coded AMS offsets (embed or pre-render your own, §2), ExtGraph 1.x colour values (§3).
- Heavy maths loops: C first. Only consider 68000 ASM after profiling, and **ask first** (project rule).

### A sprite read in place from a bank must start on an even address (verified, 2026-11-20)

ExtGraph's wide sprite routines read their planes as longs. A 32-wide portrait
drawn straight out of an archived bank (`RtSprite sp = {32, 29, p, p+116,
p+232}`) therefore needs `p` even, and `p` is the bank's base plus the record's
offset. The FFT town bank's header was `"FSK3"` plus a one-byte room count plus
u16 offsets: 9 bytes, so the portrait landed odd and the 68000 took an address
error on the first frame that drew it -- while the PC build, which copies the
rows through `RD32`, was perfectly happy. **Pad such a header to an even length
and keep every record that is read in place even.** `ti-cycles` reports it as
`CPU exception`; `make xcheck` catches it, a PC run never will.

### Data-variable names when packaging banks (2026-10-18)

Verified from the generated TI headers and a `ti-cycles` VAT lookup: the final
`ttbin2oth` argument supplies the **calculator variable name**, not just a host
output path. Passing `data/ffov0` made the internal name `data/ffo`, so all banks
collided and `rt_file("ffov0")` failed. Run the converter inside the destination
directory with a bare variable name (`cd data; ttbin2oth -89 dat ffov0.bin ffov0`).
The eight-bank opening fixture in `games/fft/opening/` checks actual VAT loading.
Archive attributes are set in the TI file header at 0x49, outside the payload
checksum. This packaging check is headless; it does not validate a Flash transfer.

### Real free archive Flash, and what TI's "2.7 MB" means (verified, Titanium AMS3.10, 2026-11-24)

**Do not plan archived data against the 2.7 MB TI quotes.** `EM_survey`
(`flash.h`, ROM call 0x165) reports the archive truthfully; `experiments/archfree/`
prints its six figures and logs them through `tilog`, so `ti-mem log` reads them
with no screenshot. Measured in TiEmu on the project's clean Titanium `.sav`:

| EM_survey field | Empty calculator | Core installed | Core + Chapter I |
|---|---:|---:|---:|
| `inUse` | 0 | 695,696 | 990,766 |
| `free` (archivable) | 2,555,826 | 1,860,130 | 1,565,060 |
| `unusedSectors` | 65,536 | 65,536 | 65,536 |
| `allExceptBaseCode` | 2,686,976 | 2,686,976 | 2,686,976 |

`inUse + free` is constant at **2,555,826 bytes**: that is the real ceiling for
archived variables on an empty Titanium. TI's "2.7 MB" is `allExceptBaseCode`
(2,686,976), which also counts one permanently unused 65,536-byte sector and the
archive's own bookkeeping. Planning against it overstates capacity by 131,150
bytes before any app or file is installed.

**Archive overhead is ~22.3 bytes per archived variable, and nothing else.**
36 archived variables holding 694,890 stored bytes (payload + AMS size word)
occupied 695,696 of Flash: +806, or 22.39 per variable. 62 variables holding
989,381 occupied 990,766: +1,385, or 22.34 per variable. Budget 23 bytes per
variable; there is no sector-fragmentation penalty to model, since AMS packs
archived blocks contiguously and only garbage collection works by sector.

Variables sent **unarchived** (TI file header attribute 0 at 0x49) cost RAM, not
Flash: the core's `fftstory` keeps 5,381 bytes out of the archive and `HeapAvail`
falls accordingly. Count them against RAM, never against the archive budget.

### Headless PNG comparisons: viewport and palette (FFT,2026-10-25)

**Verified headless PC/68000, not a TiEmu hardware observation:** FFT software
captures are160x100 with palette24/88/152/216. `ti-cycles --png` captures the
full240x128 LCD with palette0/85/170/255. Identical gameplay planes therefore
do not imply identical PNG files, dimensions or literal RGB bytes. Compare
the same160x100 viewport at(0,0), map the KNOWN palettes to fixed shade IDs,
and retain plane/state checksum checks. Do not dynamically renumber only the
shades present: an all-black image and an all-white image must remain different.
(First applied by `games/fft/campaign/check_step_views.py`, retired 2026-12-15: git history.)

### Portable checksums and native word order (FFT,2026-10-28)

Checked with64 actual PC/68000 tactical framebuffers: a local screen-change hash
which reads `u32` words is not a portable golden checksum. FFT's `planes_sum`
intentionally uses native words; the same bytes yield different numbers on a
little-endian PC and the big-endian68000. Keep it for local freeze detection.
Cross-platform tests must read the visible20 bytes of each100-row plane in a
fixed order, or decode words explicitly. `campaign/area_impact_pixels.inc` does
this; the individual frames then agree. Exclude the unused LCD padding. This
is native headless evidence, not a new hardware/emulator timing measurement.

### Bounded queue representation in existing scratch (FFT,2026-10-25)

**Verified headless PC/68000, not a TiEmu hardware observation:** an optional
linked Dial frontier for costs1..5 uses one next/previous byte per pending node
and eight bucket head/tail/count records. It fits inside the existing four256-
byte append-only queues; native Search1054 and Work45514 stay unchanged. Unlink
before requeueing a strict improvement, retain FIFO ties, and reset metadata
when switching representations or borrowing those bytes for edge geometry.
Byte255 can stay a valid node because counts express list presence. This is a
measured storage contract, not a general speed win: ordinary costs1..3 keep the
faster old path. Resident code size still matters independently: the optional
routine crosses TTPack's64936-byte input ceiling in the current FFT build and
stays test-only there. Details: `games/fft/campaign/CORE_SPAN_SEARCH.md`.

### Resident module zone versus packed input (FFT,2026-10-25)

**Verified headless PC/68000, not new TiEmu evidence:** a module zone reserved
inside the program contributes to the unpacked TTPack input, even when its
initial zero bytes compress well. Splitting the largest combined initialization/
save image and moving Status input to its existing screens image reduces the
zone6074→5734 and allows the wider-cost search to fit. Total archive bytes rise
1438; native Work/State/Save sizes do not grow. ABI6/count9 prevents stale-bank
mixing. Keep stat calculations resident and do not evict an executing overlay.
TTPack's first two bytes are a little-endian input length, then TP magic (checked
with a known100-byte pack). FFT's new report records64831 input bytes/105 margin
separately from compressed code size; its raw TI payload is64829 bytes because
the packed input includes the length word. Scope: `games/fft/history/campaign/CORE_RESIDENT.md`.

### GCC4TI packed output paths (2026-11-04)

**Verified host build, not TiEmu hardware evidence:** with the bundled TTPack1.9,
passing an absolute `ti-cc -o /.../name -pack variable` path can make TTPack parse
the path as flags (`Unknown option "o"`, `invalid number`). Build from a private
working directory with a relative `-o name`; absolute input-source/library
paths work. The FFT blockC proof builds both raw and packed there and verifies
raw variable length+2 equals the packed little-endian input length. This avoids
mistaking a path/parser failure for a resident-size overflow.

### Cache a few directional neighbors before deleting per-link data (FFT,2026-10-25)

**Verified headless PC/68000, not new TiEmu evidence:** replacing every via ID
by on-demand coordinate lookup saved RAM but slowed ordinary search about35%
in the scoped FFT fixture. Retain four first-neighbor IDs per node instead:
two-byte link rows plus that cache cost36 bytes/node on one floor and68 on two,
versus the previous48-byte16-link allocation. The two-floor reserve now supports
32 links; node255 validity is explicit. Same-state native ordinary search CPU
is preserved; pilot heap requests fall1798/1678 bytes with Work growing2 bytes.
This is a measured example, not a universal compression/speed rule. Reject an
optimization if reconstruction moves expensive lookup into the hot path.
ABI7/count9, current evidence/limitations: `games/fft/campaign/CORE_COMPACT.md`.


### FFT executable archive partition (2026-10-27, native68000 checked)

A ~65K archive variable can be split without another execution buffer: keep
position-independent records in two validated ID ranges, then cache archived
record pointers at startup. FFT FMB3 uses matching export tokens, explicit first/
count/total and aligned directories; all spans/signatures pass before any image
executes. An export token comparison is not a runtime content checksum. Require
both shards and reject old/mixed/truncated pairs rather than partial execution.

Fixed callback/address binding can be a const struct template with dynamic
map/State/asset fields refreshed after copying. This trades repeated initializer
code for resident constants and an additional cold memcpy. Measure both program
input and cold cycles: in this build private package-27 bytes, resident input+62
(91 bytes left), directory52 instead of6, one6204-byte zone, unchanged State/
Work/save/five allocations. Native130 parser cases,112 exact old-context byte
checks/26 cold+26 warm preloads and6 failure-before-execution startups pass;
13 image bodies differ only by ABI. Not a TiEmu or hardware peak-memory claim.
Details and reproduction: games/fft/history/campaign/CORE_BANKS.md.


### TTPack output paths (host verified, 2026-11-05)

GCC4TI's TTPack interprets an absolute output path beginning with `/` as a DOS
option. For a private `ti-cc -pack` build, change into the destination directory
and pass a relative output name (`-o fftbat -pack ffbcore`); absolute C/library
input paths work. This was checked with the host tools, not on a calculator.
When measuring capacity, the packed input also includes the raw TI variable's
two-byte length prefix; read both the raw header and the TP input-size header.


### Exclusive scratch storage and actual AMS startup (FFT, 2026-11-07)

**Verified on isolated Titanium TiEmu and headless PC/68000:** a program can
pass headless allocations while its packed production launch fails under AMS.
Include the unpacked executable, supervisor, GrayDBuf and GrayOn residency;
RT_CYCLES does not model those costs. FFT's actual grayscale startup probe uses
15,382 bytes for GrayOn plus double buffering in this build. This number is
configuration-specific, not a generic AMS allowance.

Exclusive UI/AI storage, three ten-byte portrait plane slots at the unchanged
30-byte pitch, and rotation/reach scratch reuse reduce native Work by11,410
bytes. Reserve graph rows for the actual builder degree, separately from wider
injected diagnostics: this saves another2,400 bytes on150-node Gariland.
Keep equipment drafts and deferred/movement configuration outside the UI/AI
union, and invalidate incomplete work when changing owner. Preserve enough
padding or explicitly clear sprite overhang before using adjacent plane slots.
Four13-actor rendered states remain pixel-identical, and actual packed battle
startup/rotation/exit passes twice with an extra4,096-byte allocation. Free heap
is identical after both exits. See `games/fft/campaign/CORE_FINAL_COMBAT.md`.


### Compiler-discovered overlay arithmetic wrappers (FFT, 2026-11-07)

**Verified headless PC/68000:** GCC4TI's whole-program elimination runs before
some arithmetic libcalls are introduced. Retaining every forwarding wrapper
with externally_visible prevents missing helpers but stores unused copies in
each independent overlay. FFT now first compiles to inspect actual libcall
references, then compiles the C wrappers under the discovered mask. Final
undefined-symbol/relocation checks remain mandatory. This removes unused code
without rewriting instructions or changing the348-byte callback context.
See `games/fft/tools/module.py` and its focused parser checks.

Shared source includes do not imply one compiled copy across overlays. Sharing
one eligibility helper through an existing resident callback saves archive
bytes, but moves code into the resident and changes the largest execution-zone
size. Measure both effects, compressed input headroom and planner cycles.
FFT's current total package falls11240 bytes, while resident TTPack headroom
is only23 bytes; this is not an unconditional speed/size recommendation.

Exact portrait/name pooling can use direct archived pointers and tiny ID
indexes. Current FCP2 uses46 unique portraits for61 reviewed uses and510 names;
all bytes agree with the original records. Native validators must reject odd
word-directory offsets before any native word read. No expansion heap is needed.
Details and measured limits: `games/fft/history/campaign/CORE_FACTORIZATION.md`.

### Immutable archive colours instead of row backups (FFT, 2026-11-12)

**Verified in Titanium TiEmu:** the installed supervisor can launch, render,
rotate and quit a battle whose R4 view keeps colour planes raw in the archive,
with only depth decompressed. Restore dirty rows from the current scene's
archive view; do not rely on a fixed row pool that dense ranges can exhaust.
Remove scratch aliases only after checking every active configuration: FFT's
native low-poly path needs full-resolution spans/vertices but no half buffer.
Work falls37464 ->29282, while archive banks grow roughly80KB in the pilot.
The installed diagnostic still has only14058 free bytes; this does not pass
its16KiB gate. See campaign/CORE_REACH_ARCHIVE.md for build/context limits.

**PC/68000 checked, not an additional hardware timing claim:** a stable forward
counting sort of at most256 nodes can use byte bucket starts and clamped byte
keys. A sole256-node histogram bucket wraps to0 with the correct start0;
placements still visit all256 slots. Otherwise every histogram fits. Test this
edge explicitly, and never reuse the mutated final buckets as population counts.

### Archived variables carry an automatic lock (verified, Titanium AMS3.10)

`EM_moveSymToExtMem` sets both archived and locked (`0x0208`);
`EM_moveSymFromExtMem` clears both. Reject a manual lock on an unarchived
variable, then unarchive and re-fetch the symbol before requiring both flags
to be clear. Testing `locked` before unarchiving rejects ordinary archived
saves. Observed in private TiEmu and checked against the actual ROM's
`ori.w #0x0208` / `andi.w #0xFDF7`; native VAT regression now models both bits.
An atomic replacement allocates/fills the new handle first and keeps the old
one until unarchive succeeds. This does not certify power-loss atomicity.

### Variadic logging in whole-program PIC images (verified, GCC4TI/Titanium)

With `-fwhole-program -mpcrel -mregparm=5`, GCC4TI inlined a static
variadic `tilog` into `make_window`, discarded its two long arguments and
made `va_start` read the caller frame. The resulting heap log was false.
A local `__attribute__((noinline))` declaration retains the real stack call
and both arguments. Keep the ROM formatter's output callback local C in PIC
images, since external `strputchar` would leave a relocation. The ordinary
frame path does not scan the heap; diagnostics are one-shot and opt-in.

## `ti-mem wait NAME` only finds an UNARCHIVED variable (verified)

This cost a whole wrong diagnosis, so it is worth stating plainly. `ti-mem wait`
has two forms and they do not check the same thing:

- `ti-mem wait FILE.89y|.89g` reads the file's last variable **and its archive
  flag**, then waits for a VAT entry that matches both. This is the correct form.
- `ti-mem wait NAME` assumes **unarchived** unless `--archived` is passed, so it
  reports an archived variable as absent forever.

FFT's content banks are archived `.89y`, its programs are unarchived `.89z`.
Checking banks by name therefore showed "the group's first variable arrived and
nothing else" -- `fftstory` is a program, every bank after it is archived -- and
that looked exactly like a transfer dying mid-group. It was not. **Always wait on
the file, not on a name.**

With the correct check, measured on a headless TiEmu (TI-89 Titanium, AMS 3.10,
HW3Patch), sending through the file dialog while the calculator sits at HOME:

| group | size | time |
|---|---:|---:|
| `fft-core-01.89g`, 10 variables | 95 KB | 6.3 s |
| `fft-core.89g`, 37 variables | 684 KB | 57.5 s |
| `chapter-01.89g`, 26 variables | 288 KB | 21.1 s |

**There is no large-group transfer failure.** An earlier note in this project
about TiEmu dying on a ~690 KB boot transfer should be re-tested with the file
form before it is trusted; it may be the same mis-detection. What does remain
true is that a boot transfer (`-send=`) keeps TiEmu busy before it maps its
window, so `TI_WINDOW_WAIT` has to be raised for one -- and sending through the
dialog once the emulator is up avoids that entirely.

**Driving TiEmu on a headless Xvfb**: there is no window manager, so
`_NET_ACTIVE_WINDOW` activation is refused and **`xdotool` still exits 0**, which
makes a `||` fallback useless -- and under `set -e` an unguarded
`xdotool windowactivate` simply ends the script, leaving the file chooser open
with nothing sent. Set the input focus directly (`windowmap` then `windowfocus`);
that is all XTEST needs. `tools/bin/ti-key` and `ti-send` do this now. The
container also needs a display it can reach: `--network host` plus
`DISPLAY=127.0.0.1:<n>` against an `Xvfb -listen tcp -ac`, since a bare `:<n>`
is a Unix socket the container cannot see. And it only sees paths **inside the
mounted working directory**, so a file in a scratch directory is rejected by the
chooser.

**Reading a battle's free RAM without a screenshot**: `st.dbg` bit 4 (`DBG_HEAP`,
`fftmem.py set heap on`) makes `window_cache.inc` log `HeapAvail()`/`HeapMax()`
once, on the next cached command window. `%lu` prints correctly there, contrary
to an earlier note about `tilog` and long values.

## A word store at an odd offset is an address error (verified)

The 68000 faults on a 16- or 32-bit access at an odd address. `ti-cycles` now
decodes the group 0 exception frame rather than printing seven raw words:

```
ti-cycles:   address error at ODD address 1288b5, writing, pc 046c34, ir 357a, sr 2714
```

Read it as: the access address, whether it was a read or a write, and the PC.
The PC is absolute, so the offset inside the program is `pc - 0x40002`
(`LOAD_ADDR` plus the size word). The emulated heap starts at `0x100000`, so an
address there is a real allocation and **not** a wild pointer -- what is wrong is
the offset from it.

Found this way, 2026-11-25: FFT's `core-actions-check`, `core-jump-check` and
`core-compact-check` all die the same way on their TI leg, at program offsets
0x6c32, 0x5c24 and 0x5c2a, on `ir 357a` -- `move.w <source>,(d16,A2)`.

**Traced to the end**, and the lesson is that the odd side was the pointer, not
the displacement. The faulting store is `move.w sc_h,18(%a2)` inside
`mod_install()`, one of a run filling a `ModCtx` at displacements 12, 13, 14,
16, 18, 20 -- all even. So `A2` itself is odd, and it comes from

```c
const u8 *m = mod_images[id];
ModCtx *c = (ModCtx *)(dst + RD16(m, 4));
```

with `mod_images[id]` **null**: `RD16(NULL,4)` reads the exception vectors and
returns whatever is there, so the context lands at an arbitrary offset and an
odd one faults on its first `u16`. `mod_install()` and `comp_bind()` now refuse
a missing image instead.

That is as far as it goes: with the refusal in place the three checks run ten
times further and then call through a null entry pointer (`pc 000006`), because
the images were never installed at all -- `mod_ready()` returns false under
`ti-cycles`, and with `--frames 0` the runtime does not even reach `W`. Guarding
the trials on `W` the way `check_banks.c` does makes them pass while running
nothing, which is worse than the crash, so it was not done. **The three checks
remain red, and what they need is for `mod_ready()` to succeed under ti-cycles.**

The general lesson: when an address error names an odd address, decide which
side is odd before hunting. A pointer with even displacements means the pointer
is wrong; an even pointer with an odd displacement means a `u16` is stored
through a cast the compiler never saw.

### A struct whose size feeds a compatibility signature cannot grow quietly (FFT, 2026-11-27)

When a program is split into separately built images -- overlays, module images,
anything loaded from its own file -- the loader usually checks that the pieces
agree on the layout they share. FFT derives `MOD_SIG` from
`sizeof(State)`, `sizeof(Work)`, `sizeof(ModCtx)` and `sizeof(Save)`, so **adding
one field to the shared state invalidates every already-built image**.

The failure does not look like a version mismatch. The core refuses the images,
nothing is initialised, and the renderer finds all of its pointers null and draws
"Missing data". It is easy to read that as a missing bank or, worse, as the
program having run out of RAM -- which is what happened here, costing an hour
aimed at the wrong problem.

Two things worth doing:

- **Disprove the size theory before acting on it.** Ballast the *working* build
  with a volatile array until it breaks. If it survives well past the size of the
  build that failed, the problem is not size. Make the ballast volatile and read
  it volatilely, or dead-code removal deletes it and every size comes out the
  same, which looks like a measurement and is not one.
- **Spend the padding instead of the struct.** A handful of `u8` members usually
  leaves a byte or two before the next aligned field. A feature whose state fits
  there costs nothing and never forces the rebuild. FFT's combat-effect focus
  packs "off / unit n is bright / dim everything" into one such byte rather than
  two named fields, and the proof it worked is simply that the battle started.

The compile-time check belongs in the shared header, so a future field fails the
build rather than the loader: `typedef char ThisMustNotGrow[sizeof(Work) == N ? 1 : -1];`

## A big-endian accessor macro is not a `u16 *`, and the TI build hides it (verified, FFT, 2026-12-02)

A project that runs the same C on the 68000 and on the PC reads its plane data
through an accessor, because the planes are big-endian words and the PC is not:

```c
#ifdef __m68k__
#define RD16(p, i) (((const u16 *)(p))[i])
#else
#define RD16(p, i) ((u16)((p)[2 * (i)] << 8 | (p)[2 * (i) + 1]))
#endif
```

On the 68000 the macro IS a `u16 *` dereference, so replacing indexed reads with
a walking pointer looks like a free win:

```c
const u16 *gp = (const u16 *)g + first;     /* wrong off the 68000 */
... gp[UNIT_SH] ...
```

It compiles everywhere, it is correct on the calculator, and it silently
byte-swaps every word on the PC. Walk the bytes and keep the accessor instead --
on the 68000 it generates the same code, because `RD16(gp, i)` with `gp` a `u8 *`
is still one `move.w (d16,An)`:

```c
const u8 *gp = g + 2 * first;               /* right everywhere */
... RD16(gp, UNIT_SH) ...  /* and gp += 2 per row */
```

**The dangerous part is which check catches it.** The TI-side measurement stayed
green: `ti-cycles` runs 68000 code, so the screen checksum of the scenario was
byte-identical before and after (`2A81`), on a build that was broken for every PC
run. Only the PC-side unit test named it, with **516 failures out of 1362**.

So a green `ti-cycles` checksum says nothing about the PC build, and that is the
half `make check` exists to cover. Run the host tests before trusting a
"measured, checksum unchanged" refactor of anything that touches plane data.
