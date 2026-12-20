# Human rendering and bounded HUD work

Latest follow-up (2026-11-24): [history/campaign/INSTALLED_RAM_ABI99.md](../history/campaign/INSTALLED_RAM_ABI99.md)
records installed RAM and promotion of key10965478d3a2c348c22d2dea8e6ac51d.
Cold bootstrap now waits for the first descriptor before allocating scene/Work;
only RESOURCES26 changes among the images. Native13-unit CPU numbers below
remain exact. The original2eea5b... candidate described below is preserved as
CPU evidence, not the current installation group. The promoted groups are
`x/core-abi99-release/packages/`; actual free/max is2420/2414 Orbonne,
1420/1414 Gariland and436/430 Zeklaus13.16KiB remains unpassed.


2026-11-23. This implements the user's priorities1 and2 after the Zeklaus
profile. The shared ABI99 candidate passes the selected ordinary360000-cycle
gates at both12 and13 units. Approved C2 scenery, terrain, rules and durable
saves are retained. This is not installed-RAM or complete Chapter I certification.

## Measured result

All numbers are MC68000 datasheet cycles under `ti-cycles`, production100-row
drawing, with the same diagnostic placements and input scripts. Loading and
the six animated-turn frames remain separately classified; no budget threshold
or cold-frame classification was relaxed.

| Case | Units | Before mean / peak | Final mean / peak |
|---|---:|---:|---:|
| Zeklaus board |12|349628 /459576|282702 /331842|
| Zeklaus rotations, ordinary frames |12|346978 /432130|290152 /327594|
| Zeklaus board |13|357218 /453064|289724 /339962|
| Zeklaus rotations, ordinary frames |13|349239 /459644|307987 /356832|
| Gariland board |13|247963 /372140|218014 /281086|
| Gariland rotations, ordinary frames |13|not remeasured before|243444 /325234|

The tightest selected peak has3168 cycles of margin. This is a bounded replay
result, not a guarantee for every possible formation or real hardware FPS.
Cold Zeklaus loads/turns still reach about2.17M/4.31M cycles.

## Rendering ownership and cache lifetime

Humans skip optional monster-bank dispatch. `unit_blit.inc` borrows each human's
otherwise unused256-byte monster-cover scratch (`Cover.bc`), retaining the
same Work37790 bytes, decoded actor entries (42 then; `AC_N` 32 since 2026-12-12,
`actors.h`) and depth allocation (18488 then; `FFT_CORE_DEPTH_MAX` 18,520 since
2026-11-25, `core_limits.h`).
It stores up to25 composed rows: shifted light/dark longs and an unshifted
opaque mask,10 bytes/row. A transparent endpoint lets a26-row source fit;
full-height poses, side clipping, flashes, water and loot use the ordinary
compositor. No actor cache entry is sacrificed or new heap buffer allocated.

`bvalid==3` owns human scratch;1/2 retain the monster cover meanings. Pose keys
are the decoded cache's actual keys, including mirrors and deferred animation.
Only the sub-word x phase affects stored shifts; vertical clipping happens at
draw time. Regenerating scenery cover invalidates human rows. A monster clears
the human owner tag before reading the same scratch. The odd `Cover.bc` offset
requires one alignment byte; compile-time checks protect its layout/capacity.
The native address-error experiment remains an intermediate failure, not a
passing proof. Warm blits process two rows per loop iteration.

During one unit-render pass, `render_poses` records human poses already resolved
by `actor_animate`. Only calls with decode budget may mark a slot: an attack
target that deferred a pose must be queried again. Reuse validates the remembered
entry's current key and updates its age. The mask is cleared before preparation
and after the final unit blit, and at chapter initialization. It is two resident
bytes, not a Work/State/Save field. Existing eviction and new-actor rules remain.

The rare water and raw monster-KO shaders stay out of line. Oversized human
poses, flashes and objects share one fallback compositor/ExtGraph call.

## HUD scheduling

The common Menu/Act camera case computes the same cursor-centred target in
resident code. This avoids loading BEATS on every update between RESULTS menu
chunks. Other camera modes retain the existing shared camera calculation.

A new window first stages its native RESULTS image, then builds its frame and
rows on later HUD quanta. PC uses the same schedule. The existing immediate
Math feedback exception remains. Enemy/Guest outlined labels are built one per
quantum: `tag_ok`0 means empty,2 means first label ready,1 means complete.
Completion reporting waits for both labels. Warm human draws receive a
conservative5k estimate discount; a row-cache miss/fallback is charged16k
before optional work. The360k hard gate remains unchanged.

Pixels after completion are unchanged. HUD/cursor preparation can complete on
different frames; it is not valid to require every intermediate whole-screen
checksum to equal the slower schedule. The reference comparison checks every
gameplay state and checks pixels when both HUDs are ready outside the bounded
12-frame input/rotation transition window. The static morph control has no HUD
and compares its quiet pictures directly. Two Gariland cursor differences at
frames88/89 are transient work scheduling; final pictures match.

## Package and interface

The larger hot renderer required moving the existing cold FMB1 validator to
PARTY16. Its pointer/length request reuses the context union: ABI98 ->99,
ModCtx400 unchanged. No executing image loads another image. The resident
loads PARTY after RESOURCES returns, validates each present body bank and
keeps the same missing/invalid-bank policy. This removes duplicated resident
validation code rather than increasing RAM or dropping input checks.

Final candidate: `x/wide-opt/final/`, key
`2eea5b271e52aee7272fc26f65b6faa0`. Core701247 + pilot295145 transport bytes;
actual TTPack input64727/64936 leaves209 bytes. All29 images match; zone9118,
companion4132/cold reader3546, State2278/Unit116/Work37790/ModCtx400 and
FSV9 Save4684 remain. Signature9615. The approved ABI97 installed groups and
global frozen contract remain untouched. The local contract is a candidate
snapshot only. Builder output conservatively sets `performance_accepted:false`;
the separate verification report records the measured replay gates.

## Verification and continuation

- `make unit-blit-test actor-cache-test`:1362 scalar-oracle checks and57 cache
  checks. The human-row oracle also passes ASan/UBSan and real68000, including
  every x phase, top/bottom/side bounds, pose/cover/owner changes and fallback.
- `x/wide-opt/pc-final/`:24 baseline/current-sanitized replays,8640 identical
  gameplay states and4756 identical settled pictures; source and driver retained.
- `map-check/`:13403 PC/sanitizer source-cell, depth/color, input, movement,
  width transition, allocation-failure/retry and reentry assertions. The later
  render-only refinements reuse these unchanged geometry/allocation proofs.
- `final-render12/`, `final-render13/`, `gariland13/`: hard native CPU gates
  above, plus PC/native final picture and identity equality.
- `pilot/`: New Game, scenes, deployment, ordinary Orbonne/Gariland fights,
  results, towns, Formation, Save/Continue and defeat/retry pass PC/sanitizers.
  One selected native Gariland fight completes8852 frames with all29 matching
  images, no God/skip, and all buffers released. Battle settlement retains
  the exact4684-byte Gariland save hash
  `c37b0544ac51bdcfa583c23c22ab35208c396ee45f85d3095173a08270cc7d4f`.
- `package-check/`:42 host +1023 C metadata/supervisor cases, PC/sanitizers;
  `final/contract/` records native layouts and all29 matching image signatures.

After normalizing only the ABI signature,25 images remain byte-identical to
ABI98. AI0/TARGETS12/PLANNER24 also change compiler output after the context
declaration; PARTY16 gains the validator. The selected complete native fight
uses the rebuilt set. All three final durable pilot saves equal the prior PC
pilot's saves, not only each other across sanitizers.

All paths above are under `x/wide-opt/`. Earlier failed experiments remain
separate. No TiEmu run or global contract promotion. Next is the selected
installed-RAM milestone for this wider candidate, then remaining map depth
adaptations and source encounter/scene authoring. The difficult16KiB hunt
remains deferred; do not shrink the measured caches or claim it passed.

## Pre-flipped actor frames: measured and rejected (2026-11-26)

`tools/common_actors.py` does not store a frame that is the exact mirror of
another: the mapping entry carries bit 15 and `actors.inc` flips the frame after
decoding it. Zone profiling priced that flip at **22944 cycles**, on top of the
**17690** the ZX0 decode itself costs, so a mirrored cache miss reaches **45016** --
an eighth of an ordinary frame, against 19083 for an unmirrored one. The budget
model charged a flat 32 kilocycles per miss, which straddles both; it now prices
them apart (section below).

Gariland mirrors only **16 of its 371 logical frames** (4.3%; the rotation replay
independently shows 4 mirrored decodes of 82, 4.9%). Orbonne mirrors 335 of 723.
Storing Gariland's sixteen pre-flipped costs **2230 archive bytes** and keeps the
banks at two variables.

It was built and gated, and it does not pay:

| Case | Mean before / after | Ordinary peak before / after | Checksum |
|---|---|---|---|
| 12 actors, board |223461 /223467|286130 /286130| B2B4 = B2B4 |
| 12 actors, rotations |250807 /250079|336436 /336092| 57DE = 57DE |
| 13 actors, board |227656 /227662|290368 /290368| B2B4 = B2B4 |
| 13 actors, rotations |254206 /253480|338234 /337890| 57DE = 57DE |

The peak moves 344 cycles, 0.1%. The board case gets marginally **worse** (+6 per
frame, +632 cold): it has no mirrored decode to win back but carries sixteen more
records through the bank walk. Pixels are identical throughout, as the transform
requires, so the implementation was correct -- the premise was not.

The premise was that a mirrored decode lands in a peak frame, where removing
22944 cycles would roughly double the 21620 of remaining rotation headroom. It
does not. The peak is held by unit drawing (zone 4, up to 115268) and the render
as a whole; the saved cycles fall in frames that already had room. The banks and
`tools/common_actors.py` were restored and verified byte-for-byte.

This also bounds a wider idea. Replacing the per-frame ZX0 with an indexed pool
of deduplicated 8-byte rows would target 17690 -> roughly 2000, but by the same
argument it would not move the peak either. What it would buy is a higher
`ACTOR_BUDGET`: more actors animating at once, not shorter frames. Anyone picking
it up should justify it as animation smoothness and measure that, not CPU budget.

What stands as reusable platform fact -- the ZX0 rate, the mirror rate and the
miss costs -- is in `.claude/skills/ti89-c-dev/reference/ti68k-performance.md`.

Reproduce with `check_capacity_render.py --case board --case rotations --actors
12|13`, and add `--profile-zones` for the per-component numbers (zone 20 is the
whole miss; 30, 31 and 14 were temporary sub-zones, not retained).

## Pricing a decoded pose apart from a flipped one (2026-11-26)

The same measurement that rejected pre-flipped frames fixes the budget model.
`W->left` charged `actor_misses * 32` kilocycles, one rate for work measured at
**19,083** cycles plain and **45,016** flipped. In the battle 95.7% of decodes are
plain, so the frame scheduler was holding back about 13 kilocycles of optional
HUD work almost every time it decoded, and under-reserving by 13 on the rest.

`actors.inc` now counts the flipped decodes apart, in `W->actor_mirror`, and
`fft.c` charges `actor_misses * ACTOR_MISS_K + actor_mirror * ACTOR_FLIP_K`
(19 and 26, so 19 plain and 45 flipped). The counter is a fourth `u8` in
`ACTOR_FIELDS`, which lands in the padding byte before `actor_key`:
**`sizeof(Work)` is unchanged**, verified by compiling both ways. It is
incremented on both CPUs, not under `#ifdef __m68k__`, so the PC and the 68000
keep computing the same budget and the same pixels.

| Case | Mean before / after | Ordinary peak before / after | Checksum |
|---|---|---|---|
| 12 actors, board |223461 /224014|286130 /**282124**| B2B4 = B2B4 |
| 12 actors, rotations |250807 /251411|336436 /336534| 57DE = 57DE |
| 13 actors, board |227656 /228209|290368 /**286044**| B2B4 = B2B4 |
| 13 actors, rotations |254206 /254811|338234 /338332| 57DE = 57DE |

The mean rises about 550 cycles, which is the point: the withheld budget is now
spent on optional work. The board's **peak falls 4006/4324**, which was not
expected. `hud_wait > WAIT_MAX` (`fft.c`) forces a HUD part regardless of the
remaining budget once the scheduler has deferred it too long, and that forced
catch-up frame was holding the peak. Charging accurately keeps the HUD moving,
so the catch-up stops happening: **an over-cautious cost model cost more than an
absent one**. Pictures are identical throughout.

`monster_ko.inc` also increments `actor_misses` to claim a cache entry, so it
goes from 32 to 19. That path is not separately measured; its own work is the
LRU scan, 1256 to 2978 cycles, so 19 still over-reserves it roughly sixfold.

Verified with `make -C games/fft/campaign test` (exit 0; actor cache 57 checks,
unit-blit 1362, scene player, deployment and title suites) and `make -C
games/fft/campaign packages` (exit 0, no resident overrun). No emulator run.

# What a moving camera costs, and what did not fix it (measured, 2026-12-02)

Four frames of the Gariland reach scenario sat over the 360,000 budget with no
reach work in them at all: 392,824 when the cursor moves (f45), and three around
365,000-372,000 after a camera rotation. `ensure_scene` does nothing on those
frames (466 cycles), so the scene was not the cause.

**It is not the pose decoding.** That was the first guess and it was wrong.
`actor_animate` costs 22,000-31,500 a frame and is already spread --
`ACTOR_BUDGET` is 1, one new pose decoded per frame. Measured per zone, the cost
is `draw_unit_covered`, 15,000-19,500 per unit drawn, six to ten units a frame.

**Inside it, the split is sharp.** Solving for the hit and miss costs from two
frames with different hit rates (f45: 6 misses of 6, 93,334; f159: 6 hits and 3
misses of 9, 61,902):

| | cycles |
|---|---:|
| a cache hit, the whole blit | 2,539 |
| a cache miss | 15,556 |
| ...of which composing the 25 rows | 9,972 |

**The trigger is `x & 15` in the cache key.** The composed rows were stored
pre-shifted, so what a row holds depended on where it is drawn: one pixel of
camera travel recomposed EVERY unit on screen. That is the whole of f45's
excess -- 93,334 of its 392,824, 79 % of the unit drawing, for a frame in which
nothing moved but the cursor.

**The obvious fix makes it worse, and the measurement is the only reason we
know.** Store the rows unshifted (6 bytes instead of 10) and shift in the blit:
the key loses `x & 15`, so the camera moving becomes a hit. It does exactly
that -- f45 went from 0 hits of 6 to 4 of 6, and -28,412 on the blit. But the
blit now shifts on every frame, including the still ones where the cache was
already hitting, and across the run:

| | frames over 360k | worst outside f130 |
|---|---:|---:|
| before | 6 | 394,704 |
| composition loop tightened | 6 | 385,584 |
| ...+ rows stored unshifted | **11** | 388,408 |

Rejected. The pre-shift pays for itself on every frame that is not a camera
move, and those are the majority.

**What was kept** is the composition loop itself: one walking pointer and
constant word offsets instead of four pointers (four live address registers
spilled the rest), the inner mask read once instead of twice, and `plain`
resolved into one source offset and one xor before the loop. 9,972 -> 8,300 a
recomposition, **-16.8 %**, and **-9,836 on every frame the camera moves**.

**What is left on these frames**, with nothing obviously wasteful in it: at
f159, of 151,046 for ten units -- blit cache 61,902, markers 24,872,
`unit_frame` 21,008, the slow compositor for one oversized pose 16,622, one unit
in water 13,532, `unit_flash` 2,420, and 10,690 of tests and calls. No single
item dominates. These frames are 1 % to 9 % over budget and will not come down
by one change.

# Resolving a pose only where it is read (measured, 2026-12-02)

The frames above kept `unit_frame` in the list of what they spend on, 21,008 for
nine units at f159, and it was being called twice per unit per frame: once by
`actor_animate` for its side effect of populating the actor cache, once by
`draw_unit_covered` for the pointer.

**The second call was free to skip.** `draw_unit_covered` resolved the pose
BEFORE asking the blit cache whether it needed one, and on a cache hit nothing
reads it: the composed rows already hold the body, the cover and the outline.
A hit blit costs 2,539; the lookup it did not need costs 2,334.

`UNIT_BLIT_FRESH` now exposes the cache's own validity test so the caller can
ask first, and `unit_blit_covered` uses the same macro, which is what keeps the
two from drifting apart. The slow compositor still resolves the pose, and a
refused blit falls through to a resolve.

**Frames over the 360,000 budget on the reach scenario: six down to two.**

| frame | before | after |
|---|---:|---:|
| f159 | 360,790 | **335,742** |
| f161 | 369,376 | **344,616** |
| f162 | 363,538 | **357,518** |
| f220 | 363,474 | **357,310** |
| f130 | 898,448 | 892,322 |
| f45 | 383,082 | 383,528 |

f45 goes UP by 446, which is the budget system working as designed: the cycles
freed on the units are spent on the optional work the frame was withholding.
What is left over budget is f130 -- the ring drop re-decoding eleven LZSA1
bands, which needs RAM, not cycles -- and f45.

**A trap worth naming.** `fft.c` has `#define key (W->key)`, so a local named
`key` expands into `u16 (W->key) = ...` and the compiler points at the macro's
line, not yours. Check the short, obvious names against the file's defines
before using one.

# The animation goes where the player looks (measured, 2026-12-15)

The user, at Orbonne: scrolling down to the enemies, the whole army's idle animation
seemed to slow down, and Fukes (the bottom-left Chemist) moved in jerks. The frame rate was
not the cause -- the scroll keeps 31 fps on ti3ds-pc -- the animation itself was rationed.
A new pose costs a lookup (~2.3k), maybe a decode (`ACTOR_BUDGET`, one a frame) and the
composition of its rows (~8.3k, one a frame outside the action: the former `POSE_RECOMP`). Three
units a frame were looked at in turn, and the one composition went to the first unit
*drawn*: the back-to-front order gave it to the farthest, so the frontmost unit lost it on
most frames. PC probe on the scroll (door 101, cursor down/right): Fukes 69 of his 202
frames behind his pose, Viggs 57, Lezales 25.

`actor_animate` now gives each unit on screen a ring around the action -- the walker, the
attacker, else the middle of the view (`fft.c`, the comment above `pose_rings`). The rings
are reckoned every 2nd frame; the unit of the turn, the walker, the attacker and the target
are looked at every frame:

| ring | who | looked at | composition |
|---|---|---|---|
| 0 | the unit of the turn, of the action, on the cursor, the nearest | every 2nd frame | whenever its pose changes, if the frame has room |
| 1 | within `POSE_RING` (40) scene pixels | every 2nd frame | the frame's one, nearest ring first |
| 2 | the rest of the screen | every 4th frame | |
| 3 | cropped by the screen's edge | every 16th frame | |
| - | off screen | never | |

Two rules keep the HUD and the frame first. While a plate or a menu is being made
(`hud_busy`, set by `draw_hud`), and on the pass after the cursor moved, the unit on the
cursor and the nearest are not ring 0. Their rows are composed outside the frame's one
composition only when `W->left` (the optional work's room) holds two compositions;
otherwise they queue for it with ring 1. Freezing a cropped or off-screen unit is safe:
its composed rows stay valid and slide with the camera (`unit_blit_slide`); a unit that
moved recomposes from its current pose as before.

Measured on the shipped packages, ti3ds-pc with datasheet cycles, the same 12 s scroll over
the army (`ti3ds_prof.py --scroll`, keys below):

| | main (02d3a0a) | rings |
|---|---:|---:|
| fps | 31.2 | 31.1 |
| work a frame (busy wait excluded) | 233.5k | 233.6k |
| Lezales: pose changes shown / wanted | 65 / 72 | 70 / 74 |
| Fukes | 69 / 76 | 71 / 74 |
| Gafgarion | 1 / 4 | 6 / 4 |

PC probe, the cursor held right for 300 frames until the five enemies are on screen:
Viggs shows 68 of his 74 pose changes against 0 on main, Fukes 67 of 71 against 2, Lezales
69 of 74 against 5; the run decodes 23 poses against 105. The allies cropped at the left
edge move every 16th frame, as asked.

**The first version cost every frame 5k.** It reckoned the rings every frame and composed
ring 0 freely: on 40 s of AI-played Orbonne (`ti3ds_prof.py --auto 40`) the work a frame
rose from 422.1k to 427k, pushing frames from 9 to 12 ticks (380 -> 450 of them), 22.4 ->
21.9 fps, and `check_fluidity.py`'s AI glide lasted 72 frames against 61. Reckoned every
2nd frame, with ring 0's free compositions taken from `W->left`, the same 40 s cost
422.1k a frame against main's 422.1k: `pose_rings` 1.5k, `actor_animate` 1.1k,
`pose_pick` 0.9k and 3.4k more lookups, paid by 7.3k fewer decodes (`SpriteX8_MIRROR_H_R`,
`lzsa1_asm`). real-check: 22.53 fps against main's 22.41.

On the TI the whole of it is one 68000 routine, `actor_animate` (`fft.c`): the focus, the
rings, the units looked at, the room rule and the composition, 518 bytes where the C is 734;
the C stays under `#else` for the PC. Its offsets and strides are checked at compile time.
On the shipped packages it costs 3.0k a frame over the scroll (3.3k with the C) and 2.8k on
40 s of AI-played Orbonne (3.6k); the work a frame there is 420.1k against main's 422.1k,
real-check 22.6 fps / 307 dropped against main's 22.34 / 310.

**Size.** The battle program is at its wall (RESIDENT_BUDGET.md). A version 66 bytes over
it, built and run, never reached the battle: AMS answered *Variable or Flash application in
use* when the scenes launched it. Below the wall, every byte of program is a byte of heap:
the rings in C cost 606 bytes of image, and Gariland's heaviest surface set lost 65b (main
left 288 bytes after its part, it needs 256). The routine in asm took back 216; the
opening's launch (`opening_start`, `opening_battle`, once a battle) moved to `MOD_SCENARIO`
(ops 4, 5, `opening/opening_launch.inc`) for the rest: the image is 64,640 bytes against
main's 64,636, and `check_fluidity.py` keeps 2+9c+28d+65b.

    ti3ds_prof.py CORE CHAPTER DUMP --scroll 'DOWN:40 RIGHT:40 DOWN:40 RIGHT:40 DOWN:40
      RIGHT:40 DOWN:40 RIGHT:40 DOWN:40 RIGHT:40 DOWN:40 RIGHT:40 WAIT:240'

**Every unit on screen in turn, on the odd frames (2026-12-19, bug 89dc10ddad38cf75).** A
unit in full view did not move for 3 to 5 s, a half-cropped Agrias neither. The rings
starved them twice: the frame's one new-pose decode (`ACTOR_BUDGET`) went to whoever was
looked at first, ring 0 on the even frames, and nothing used it on the odd ones (only the
forced units are looked at there); and an idle pose changes every 3 to 5 frames, so ring 1
always had a composition waiting. Now each odd frame looks at the next unit of rings 1-3 in
turn (`PoseRings.rr`, wrapping at 16) and gives it the composition when its pose changed;
one that got none (the budget went to a forced unit, or its idle pose had not moved) is
tried again, four odd frames at most (`PoseRings.tries`). The even frames keep the nearest
ring first. `make pose-fair-test` (`check_pose_fair.c`) plays Orbonne and Gariland for
6,000 frames each with the AI on both sides and follows the pose each idle unit on screen
is drawn with:

| | before | turns |
|---|---:|---:|
| longest wait, Orbonne / Gariland (frames) | 426 / 274 | 59 / 45 |
| idle unit-frames over 30 frames without a new pose | 14.6 % | 0.9 % |

The test fails past 60 frames (about 2 s). The routine grows by the turn: the image is
64,645 bytes against main's 64,513.

**Units held still are passed at once (2026-12-19, 3DS 9482dc53).** Stop, Petrify and
Defend now hold one frame, as the source does (`unit_still`, `status_unit.h`): such a unit's
pose never changes, so its four tries were lost, and a few defenders put Orbonne's longest
wait at 99 frames. The round passes a held unit after one look (asm and C); the test skips
held units. Longest wait 51 / 41 frames, 0.76 % of idle unit-frames over 30.
Defending holds the source's own frame since 2026-12-20: DEFEND (SHP 25 / 26), ripped with
each body's armed poses (`units.STILL`, `UNIT_BODY_N` 20 a body after `fftu`: `fftw`,
`ACTOR_ARMED`); `still-pose-test` compares it with `fftw`'s record. Stop and Petrify hold the
idle frame `idle_seq[0]`, standing straight: the source's STAND (8 / 7) shipped for a day and
was dropped at the user's word ("pas des poses en plus ... celle toute droite et figée").

**Fixed poses are passed at once too (2026-12-20).** Those frames take cache entries of
their own (the idle's middle frame was shared with the breathing units), and the shifted
cache put the longest wait at 73 / 59 frames: Orbonne's four bodies on the ground
(`unit_pose`: KO, kneeling) still had four tries each, eight frames lost a round. The
round now passes a unit in a fixed pose after one look as well (asm and C). Longest wait
59 / 37 frames, 0.27 % of idle unit-frames over 30. Orbonne's 59 is one unit waiting
through an action: the odd frames' decode goes to the attacker first (forced units).

**A look that changes nothing does not end the turn (2026-12-20).** The cheer makes a
levelling action 13 frames longer, and Gariland's AI battle then went another way: its
cropped u10 stood 77 frames on one pose (`pose-fair-test` red; the same 77 with the cheer's
pose turned off, 37 with the 13 frames removed). A cropped unit is composed on every frame,
so its cached rows (`Cover.bd`) stay stale and every look counted as a composition given:
the round passed it on. Its idle frames had left the 32-entry cache, its ring-3 looks lost the
frame's decode to nearer units, and its round looks fell on the one idle frame still cached.
Now a look with stale rows but the pose unchanged gets one more odd frame before the round
moves on (asm and C: the key before the look in `d3`). Longest wait 47 / 45 frames, 0.62 % of
idle unit-frames over 30 (the battle without the cheer: 47 / 43, 0.60 %, against 55 / 37,
0.29 % before). Rejected on the way: passing on a unit whose rows are current (133 / 69), on a
pose changed only (139 / 78), giving the round's unit the decode first (47 / 37, 0.58 %, the asm
reordered for nothing). The routine grows by 28 resident bytes.

**The level-up cheer (2026-12-20).** The user of an action that levels it up plays SEQ
0x1c once (`fft.h` `CHEER_T`, the action 13 frames longer): idle, P_WIND, the blow frame
lifted 1-8 rows, P_WIND (RE_NOTES.md). `unit_frame` picks the pose and marks the unit in the
air (`cheer_air`, one byte `draw_unit_covered` tests and clears); `MOD_BODY` op 251
(`cheer.inc`) composes the rows, draws the record's shadow on the ground and the body
lifted without it (an asm flood over the three shadow rows), charged `HUMAN_MISS_K`. On the
shipped packages (ti3ds-pc, datasheet), the same 25 action frames with and without the
level up: 523k -> 534k a frame on average, one frame 568k -> 709k (one 58 ms frame, the
block's reinstall and the blow frame's decode). Those frames were over 360k already.
`cheer-test` checks the keys over 38 ticks, the ground and the lift at Orbonne and Gariland.
