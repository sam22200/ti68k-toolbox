# The battle executable's resident budget

Measured 2026-11-24. Everything here was built and weighed, not estimated; where
a figure is an estimate it says so.

The chapter's battle program `fftbat` is the one at its ceiling. The status
pictograms and the transformation creatures now ship, because the ceiling was
raised; what follows is where it was, what was tried, and what is left for the
next thing that needs room.

**Resolved 2026-11-24:** TTPack stopped 582 bytes below the platform's own wall
for no reason, and both features fit once that was corrected. See *Raising the
ceiling* below and `tools/gcc4ti-patches/`.

## The report and the placement tool (2026-12-15)

The limits were seen too late: the resident's only by `make packages` failing ("Program
size of N bytes exceeds maximum"), a module bank's only by `module.py` raising, and the
cures -- `game_scenario` moved into `MOD_SCENARIO` by hand, two module ids swapped by hand
when a bank reached 65,284 bytes for 65,000 -- were found by reading the numbers. Now:

- **Every package build prints the room** (`tools/resident_report.py`): the fftbat link runs
  under it with ld-tigcc's statistics and its last two dumps kept in
  `x/resident/fftbat.log`, and it prints the program variable against its ceiling, each
  module bank (`data/modules.json`, written by `module.py`) against 65,000, `MOD_ZONE`
  against its baseline, and the largest C functions with their calls per game frame. A
  crossed limit fails the build with that report -- ld-tigcc writes its dumps before its
  size check, so a program that does not fit still names its functions. The guard says the
  same (`resident-check`).
- **The ceiling is 65,517, not 65,535.** The statistics' "Program Variable Size" is what
  ttpack reads (its `-v`: last byte - 600 + 1), and ld-tigcc refuses the program when that
  size minus its size word and tag passes `MAX_TIOS_FILE_SIZE` (0xFFEA): 65,517, tighter
  than the patched ttpack's 65,535 below. Margins here are against 65,517.
  **The calculator stops earlier** (2026-12-27, ti3ds-pc, installed packages): 65,395 bytes start, 65,425 end in AMS
  error 670 (memory) as the battle is launched, with 148 KB free. Since 2027-01-01 the report's margin is
  against 65,395 and the build fails over it (65,461 had linked, and no battle started). Same day: `blit24`
  (516 bytes of C, a general clip for two screen-only callers) became `tile_blit.inc` in asm, resident 65,389 -> 65,163.
- **`module.py` fails with the banks and the cure**: the bank sizes, which is over, and the
  `placement.py banks` line to run. The Makefile names its special images (`--companion
  MOD_COMPANION`, `--own MOD_SURF,MOD_SCENARIO`), so an image's id lives in `fft.h` alone.
- **`tools/placement.py banks`** proposes the id swaps (one, or two) that give the largest
  smallest bank margin: the banks are contiguous id ranges, cut by `module.py` to balance
  the largest, so ids decide banks. `--apply` writes the first proposal into `fft.h`;
  then rebuild the packages and run the guard.
- **`tools/placement.py functions`** lists the resident's C functions no profile saw called
  (`make resident-prof`: a walk, 60 s of AI turns and a camera scroll on ti3ds-pc, whose
  profiler now counts each RAM instruction's executions: a function's first instruction
  counts its calls), each with the cold callees only it reaches, the bytes that would
  leave, an estimate of what the move costs back (a context entry per resident name it
  uses, a module call per call site) and the zone images with the room for it (under
  `MOD_ZONE`, in a bank with the margin). Code reaching `mod_call` is marked: it cannot run
  from the zone, only from a block of its own as `MOD_SCENARIO` does -- and that image runs
  from the view buffer, so it overwrites the view (a host for a cold load only) and cannot
  take `game_init`/`final_release` (run while that buffer does not exist: `MOD_RESOURCES`,
  which `game_init` calls, allocates it) nor code reaching `scen_call` (it would copy
  `MOD_SCENARIO` over itself): those stay resident. Proposals only:
  moving a function is a source change, checked like any other (PC = TI, the guard).

Measured on the current build (a908d6f):

| | bytes | margin |
|---|---|---|
| program variable `fftbat` | 64,741 of 65,517 | 776 |
| bank 0 (ids 0-7) | 61,408 | 3,592 |
| bank 1 (ids 8-16) | 64,886 | **114** |
| bank 2 (ids 17-24) | 59,058 | 5,942 |
| bank 3 (ids 25-34) | 64,604 | 396 |
| `MOD_ZONE` | 9,648 (baseline 9,900) | |

`placement.py banks` on it: the best single swap (`MOD_AI` 0 with `MOD_ORDER` 8) lifts the
smallest margin to 396; two swaps (`MOD_ORDER` 8 with `MOD_WEAPON` 22, `MOD_EQUIPMENT` 19
with `MOD_CONFIG` 33) to 1,982, every bank between 61,408 and 63,018.

Applied (2026-12-15), on the build after the battle launch moved into `MOD_SCENARIO`
(bank margins 1,806 / 1,502 / 5,942 / **244**): the tool's best was then one swap,
`MOD_PERFORMANCE` 17 with `MOD_COMPANION` 27 (two swaps did no better). Banks now 63,194 /
63,498 / 60,828 / 62,986, smallest margin **1,502**, the zone unchanged; the scripts and
`check_banks.c` name the companion instead of assuming its id.

Reverted the same day (the ids are 17 and 27 again): with the swap, `fluidity-check` failed on
main (combo: an AI unit thought 61 frames, over 60; the cursor moved 5 frames after a quarter
turn, the target 3); with the old ids it matches its target exactly. The code run is the same
(every module image starts even in both layouts, so `fcopy` never falls back to `memcpy`),
and the variant without a layer was a frame faster with the swap: a shift of the frame phase
against a target one frame under `THINK_MAX`, not a slower path. Bank 3 is back to a
**244**-byte margin; the scripts and `check_banks.c` still name the companion.

`placement.py functions` on the profiles after the swap (Orbonne: 1,339 frames of AI, a scroll,
a walk; 24 groups that may move, about 2,050 bytes net in all, estimates):

| group | bytes | net | where |
|---|---|---|---|
| `game_init` (+`final_release`, `module_bank_part_valid`) | 1,286 | 1,222 | stays resident: reaches `mod_call` and runs before the view buffer exists |
| `draw_unit_water` | 376 | 332 | a zone image -- but Orbonne has no water: hot on Gariland |
| `area_control` | 272 | 224 | `MOD_SCENARIO` only, which overwrites the view: not for area targeting, run every frame |
| `math_available` | 246 | 202 | a zone image |
| `draw_text` (+`text_plane`) | 214 | 178 | a zone image |

An earlier version proposed `game_init` for `MOD_SCENARIO` and counted a callee larger than
its caller twice (3,900 bytes "net" instead of about 2,050). Of `game_init`, only the resets
of the resident's statics are left in it (the loads and allocations already run in
`MOD_RESOURCES` op 13): moving them into that image is the realistic part, a few hundred
bytes, not measured. A function never run in these profiles can still be another map's hot
path (water, monster bodies, area targeting), which the list says; it is a short-list to
read, not a plan to apply.

## The numbers

| | bytes |
|---|---|
| battle executable, nothing added | 64601 |
| TTPack's input ceiling | **64936** |
| free | 335 |
| `core_budget.py` alert threshold | 512 |
| status pictograms, art already archived | 324 |
| transformation creatures, art already archived | 114 |
| both | 458, so **123 over** the old ceiling |
| ceiling after the packer fix | **65535** |
| free with both features shipping | 476 |

The program was already under the project's own alert line before either feature
existed.

## What is already out

**Data.** The pictures live in the archive tail (`tools/contour_assets.py`), the
same one that carries the engine's own tables: `picto_blob`, `picto_of_sid`,
`charge_cycle`, `chicken_gfx`, `frog_gfx`, 4.8 KB. The tail reads the switches in
`fft.h`, so a chapter built without the features carries none of it. What is left
in the program is 117 bytes of small tables in `fft.c` (`mir`, `pos`, `fx`, `dx`,
`dir_x`…), which is not worth the indexing it would cost.

**Cold code.** Twenty-eight module images, three banks. `MOD_ZONE` is 8932 and
equals the largest image.

**The zone is not a lever.** `mod_zone` is a `malloc(MOD_ZONE)`, so it costs RAM,
not program: built with `MOD_ZONE` cut to 4000 the executable is 64601 bytes
either way, byte for byte. Re-splitting the images would hand back heap and no
resident room at all.

## The resident map

Read by joining `objdump -h` section sizes to `objdump -t`'s symbol table on the
chapter object: 214 functions, 61976 bytes of `.text`.

| function | bytes | |
|---|---|---|
| `game_render` | 7038 | the renderer, cannot move |
| `update` | 5680 | the frame loop, cannot move |
| `magic_hit` | 2102 | shared formula, modules call back into it through `ModCtx` |
| `game_scenario` | 1992 | **once per battle** |
| `magic_heal` | 1940 | shared formula |
| `draw_monster_ko` | 1798 | drawing; in `MOD_BODY` since 2026-12-06 (below) |
| `spread_go` | 1554 | exported through `ModCtx` |
| `ensure_scene` | 1398 | on camera change |
| `unit_card_battle` | 1204 | drawing |
| `battle_runtime_main` | 1014 | the entry |

**`draw_monster_ko` went to `MOD_BODY` (2026-12-06).** `MOD_BODY` (6204 bytes) is the
companion block's smallest peer, so the block -- sized by `MOD_COMPANION`, 9468 -- did not
grow, and the resident lost 1870 bytes: Orbonne's battle now starts with a 670-byte largest
free block (was ~300), Gariland 1278. The resident reaches it as companion op 252 with its
pointers in a `KoCtx` (`module.h`); `monster_ko_active` stays resident for the frame loop's
cover check. The image mirrors with the C loop, not ExtGraph's `SpriteX8_MIRROR_H_R` (an
image links no library). No Chapter I package ships `ffko`, so no shipped battle draws it
yet: check it on the calculator when a chapter does.

## Moving `game_scenario` out: the analysis

**The prize is 2704 bytes**, not 1992: measured by replacing the body with
`{(void)n;}` and rebuilding, which takes its exclusive callees with it. That is
twenty-two times what the two features need.

**It cannot be a zone module.** `game_scenario` calls `mod_call`, and so do two of
its callees:

| | body | calls `mod_call` |
|---|---|---|
| `game_scenario` | 11106 chars | yes |
| `chapter_load` | 3539 chars | yes |
| `objective_bind` | 383 chars | yes |

A module running in the zone that calls `mod_call` loads another image over
itself. The battle's start sequence is the module system's conductor; it cannot
be one of the players.

**The only route is the companion block.** `comp_block` is a separate
`malloc(FFT_CORE_COMPANION_MAX)` that already hosts two mutually exclusive owners,
`MOD_COMPANION` and `MOD_SAVE_READER`, and is never the zone, so code there may
call `mod_call`. `comp_bind` already re-installs on an owner change, so a third
owner costs no new eviction logic.

What it would take:

- the chapter path of the three functions calls **42 distinct functions**, of
  which 3 are already reachable through `ModCtx` and about 14 exist only in the
  `#ifndef FFT_CHAPTER` test doors. So roughly **25 new `ModCtx` exports**, each a
  pointer and its assignment, about 200 bytes coming back. Net about 2500.
- `sizeof(ModCtx)` is part of `MOD_SIG`, so **the ABI bumps and all 28 images
  rebuild**. That is all-or-nothing: there is no half-applied state.
- about 30 PC checks call `game_scenario`, which is good news for catching
  mistakes and bad news for the size of a bad day.

The full call list, test-door entries included, for whoever picks this up:
`actor_reset, aim, attack, attack_range, attack_step, battle_units, bn_start,
cam_target, chapter_files, chapter_grid, chapter_load, chapter_route,
compute_reach, edges, end_battle, guest_load, guests_restore, make_path,
map_start, memset, mod_call, mod_context, monster_body_valid, monster_ko_valid,
movement_profile, nav_reserve, objective_bind, objective_load, opening_start,
perspective_enter, rand_seed, resource_file, rt_ticks, scenario_prepare,
scene_replace, skill, turn_end, turn_start, unit_stats`.

**What a load costs**, since that is the price of one more module:
`mod_install` is three `memcpy`s of the image into the zone, about 6 cycles a
byte (`experiments/heapbig/modcopy.c` under ti-cycles, which estimates AMS ROM
calls and sees flat memory where the real copy reads Flash, so treat it as a
floor). The largest image is about 54k cycles, a sixth of one 30 fps frame, once.
A one-shot module loaded at battle start is free.

## Raising the ceiling instead

**The platform wall is 65518 bytes** for any one contiguous code image
(`experiments/heapbig/`, verified): with 188982 bytes of heap free `HeapAllocPtr`
grants 65000 and refuses 65520. TTPack stops 582 bytes below that wall.

**TTPack's limit is one line.** `tools/gcc4ti/trunk/tigcc/ld-tigcc/export/pucrunch.c`:

```c
int startAddr = 0x258;                                   /* line 1579 */
if (startAddr + inlen - 1 > 0xffff) {                    /* line 1602 */
    Error(NULL, "File is too large to handle (>64936 Bytes)");
```

600 + 64936 - 1 = 65535 exactly. The 600 is pucrunch's C64 load address and means
nothing on a TI. Lowering it, or testing `inlen` alone, would raise the ceiling to
about 65535. **Done**, and checked three ways before it shipped: the packed
output is byte for byte identical below the old limit; a real 65059-byte image
round-trips exactly through `ttpack` then `ttunpack`; and a deliberately
oversized program - 65265 bytes unpacked, 329 above the old ceiling - decompresses
and runs on a Titanium with its 64200-byte payload summing to the value the
generator computed on the PC (`experiments/heapbig/bigpack.c`). The patch lives in
`tools/gcc4ti-patches/` and `tools/build-gcc4ti.sh` applies it, since GCC4TI
itself is not in git. The same line exists in `ld-tigcc`'s own copy of pucrunch
and is corrected there too, though `-pack` calls the standalone `ttpack`.

**Our own ZX0 self-extractor cannot replace it.** The idea was a small stub that
reads the compressed image from an archived variable, decompresses it into a heap
block with `lib/unpack68k.s` and jumps. A 65 KB image decompressed to an address
nobody knew at link time has to be relocated, and the project's existing
position-independent images avoid relocation by being built `-mpcrel`, which the
68000 limits to a 32 KB displacement. A 65 KB `-mpcrel` image is not possible, so
the stub would have to apply ld-tigcc's relocations itself. That is reimplementing
the loader, not swapping a decompressor.

**Not packing `fftbat` at all works and costs too much.** Built plain with both
features it is 65059 bytes, under the 65518 variable limit with 459 to spare, so
it would ship today. But the packed form is a 1095-byte stub plus a 45414-byte
archived core, and AMS retains each archived executable's RAM copy until the
supervisor returns - the warning is in `Makefile` above the `packed` target.
Unpacked, `fftbat` would hold about 64 KB of RAM for the whole session instead of
a stub plus a heap block it frees, and cost about 18.5 KB more archive per
chapter. On a machine where RAM is the scarcest resource that is the wrong trade.

## Where this leaves it

In increasing order of what they cost and what they buy:

1. ~~Patch pucrunch's start address.~~ **Done**: 582 bytes, both features ship,
   476 free.
2. ~~Move `game_scenario` to the companion block.~~ **Done 2026-12-14**, not
   the way planned: a battle's cold load (chapter_load and the door's party,
   monsters and objective) is an image of its own, `MOD_SCENARIO` 15
   (`scenario_load.inc`), run from the view buffer since it calls RESOURCES,
   PARTY and NATURE there. It reaches the core's names through one table
   (`ScenRefs`, `module.h`) instead of ABI exports; the core's door
   (`scen_call`, `fft.c`) recomposes the view afterwards. Same day, the Status
   plate left the core for `MOD_SCREENS` (`status_header.inc`, UNIT_SHEET.md)
   and the settings and DEBUG page for `MOD_CONFIG` 33. Real AMS (ti3ds-pc):

   | | before | after |
   |---|---|---|
   | resident, packed | 45,816 | 44,105 |
   | free at Orbonne's start | 11,210 | 14,112 |
   | free at Gariland's start | 10,410 | 13,112 |

   65535 is still the platform's wall for one image; the next room comes from
   moving more cold code into images the same way.
3. Anything that adds resident drawing code from here eats into the 476.
4. **2026-12-15:** the opening's launch (`opening_start`, `opening_battle`) went to
   `MOD_SCENARIO` as ops 4 and 5 (`opening/opening_launch.inc`), with seven resident
   functions added to `ScenRefs` (no ABI change). It paid for the pose rings
   (RENDER_OPTIMIZATION.md): 64,640 bytes of image against 64,636 before them. The
   margin that matters now is the heap, not the wall: Gariland's heaviest surface set
   keeps 65b with about 284 bytes left after its part, and 65b needs 256.
5. **2026-12-15:** the battle's launch itself (`game_scenario`'s chapter-and-door path)
   went to `MOD_SCENARIO` as op 6 (`scen_launch`, `scenario_load.inc`); the resident keeps
   only the door `scen_call(6)` and the door number (`scen_n`, `rt_ticks` added to
   `ScenRefs`, `MOD_ABI` 101). About 380 bytes left the resident, and so the heap, which
   Gariland's heaviest surface set needed. The image is 64,632 bytes after the camera
   hold that followed (36 under the wall's margin).
6. **2026-12-20:** the shipped `fftbat` no longer runs `game_init`'s resets
   (`FFT_FRESH_STATICS`, given on its `-pack` link only): TIGCC's launcher
   (`starters/pstarter.s`) decompresses the packed program into a new handle at every
   launch, so each of those statics already holds the value it was reset to, and
   `rt_ti.c` calls `game_init` once a launch. 212 bytes (`game_init` 962 -> 750); they
   paid for the level-up cheer's resident part (its drawing is `MOD_BODY` op 251): the
   image 64,739, the heap at both battles' start 22 bytes above the camera's baseline.
   The PC and an unpacked TI build keep the resets (their statics can be an earlier
   run's). `fresh-statics-test` (`check_fresh_statics.py`, `make test`) fails if the flag
   reaches a link without `-pack` or a reset there stops matching its declaration.
7. **2027-01-01:** the facing's keys (`face_keys.inc`: the arrows, [ENTER], [ESC]) left the
   resident's input for `MOD_EQUIP_UI` op 4, called only on a frame with a key down: the
   automatic facing had put the image 14 bytes over at link (65,528); it is 65,337 now, 58 under
   the 65,395 that are known to start. An image's `face_of` is its own (`#if !MOD_CORE`).
8. **2027-01-01:** no `atexit` in the shipped battle: `native_battle.c` calls `final_release` itself once the game
   returns (nothing in it calls `exit`). The library's `atexit` and its `realloc` cost 312 bytes: 65,461 -> 65,149.
