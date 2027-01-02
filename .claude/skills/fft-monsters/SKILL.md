---
name: fft-monsters
description: What a monster is on the TI in FFT and what it costs - the 16 families and their sizes (chocobo, bomb, panther are twice a human's width), how a body is drawn, why a battle with monsters was twice as slow (2026-12-27, Sweegy Woods) and what fixed it, the rules that keep it fast, how to measure it. Use when a battle with monsters is slow, before changing monster_body.inc, body_blit.h, the companion block or Cover's cache, when adding a monster battle, or when asked why monsters cost more than humans.
---

# FFT monsters: sizes, cost, and how to keep them fast

Their gestures are in `fft-unit-gestures` ("The monsters"), their eyes in `fft-assets`
(`references/faces-and-eyes.md`), the bank's format and every measurement in
`games/fft/campaign/MONSTER_BODY.md`. This file is what to know before touching their drawing.

## A monster is not drawn like a human

| | Human | Monster |
|---|---|---|
| Picture | 16 x 26, one strip | 16 or 32 wide, up to 33 high: one or two strips |
| Where it comes from | unpacked into the actor cache (RAM) | read in place from the archive (`ffmb`, `ffmc`, `ffmd`; gestures `ffme`) |
| Mirror | mirrored once, in the cache | mirrored each time the picture is composed |
| Scenery in front | composed rows kept, `Cover.bvalid` 3 or 5 | the family's box kept, `Cover.bvalid` 1 (rows span) or 2 (rows too) |
| Code | resident, asm | `MOD_BODY` (17), in the companion block, asm since 2026-12-27 |

## Its name is its own

A monster has a name like anyone (the disc's 255 monster names, in `ffma` with Formation's pictures; drawn at random, never
twice in a battle); "Red Panther" is its job. `unit_name` (fft.c) gives the name everywhere, `JOB_NAME` the kind
(the user, 2027-01-01: "c'est son métier, pas son nom"). Held by `check_monster_battle.c`.

## The families (living pictures, read from the banks 2026-12-27)

| Jobs | Family | Largest width x height | Pictures only 16 wide |
|---|---|---|---|
| 94-96 | Chocobo | 32 x 24 | none |
| 97-99 | Goblin | 32 x 25 | 48 of 56: about a human |
| 100-102 | Bomb | 32 x 24 | none |
| 103-105 | Panther | 32 x 27 | none |
| 106-108 | Pisco Demon | 32 x 24 | 26 of 54 |
| 109-111 | Skeleton | 32 x 25 | 19 of 56 |
| 112-114 | Ghoul | 32 x 25 | 2 of 52 |
| 115-117 | Ahriman | 32 x 29 | 18 of 56 |
| 118-120 | Steel Hawk | 32 x 29 | 24 of 56 |
| 121-123 | Pig | 16 x 21 | all: the cheapest |
| 124-126 | Trent | 32 x 27 | none |
| 127-129 | Minotaur | 32 x 33 | none |
| 130-132 | Malboro | 32 x 31 | none |
| 133-135 | Behemoth | 32 x 29 | none |
| 136-138 | Dragon | 32 x 28 | none |
| 139-141 | Hydra | 32 x 32 | none |

So "it is not a big monster" is only true of the Goblin and the Pig: a chocobo standing still
is already two strips, twice a human's pixels. That alone does not make a battle slow.

## Why Sweegy Woods ran at half Gariland's pace (2026-12-27)

Not the size: three faults, each paid on every frame.

1. **The scenery cache was cleared before every draw.** `draw_unit_covered` dropped any nonzero
   `bvalid` (2026-11-28, `11fde82f`), the monster's own 1 and 2 included. Now only `> 2`.
2. **Two modules fought for one block.** The menu window's blit lived in `MOD_COMPANION`, the
   bodies in `MOD_BODY`, and both use the companion block: with a menu open and a monster on
   screen each frame installed them in turn (1.8 installs, ~100k cycles). `CMP_WINDOW` is now
   answered by both images, and `special()` asks the one already there.
3. **Mirror and shift in C.** Now `body_strip` (256-byte table) and `body_rows_shift`, in asm.

Total cycles a frame on ti3ds-pc, datasheet timings, seven monsters in the battle:

| | Before | After |
|---|---|---|
| Ramza's menu open | 828k | 490k |
| Cursor, camera still | 716k | 444k |
| Camera panning | 1,125k | 429k |

Still above the 360k budget: what is left is ordinary drawing, not one hot spot. On screen, at
12 MHz: 14 to 15 frames a second before, 25 to 27 after (Gariland: about 30). **Cycles a frame to
frames a second: 12,000k divided by the total**, 440k = 27.

## Rules

- **Never clear `Cover.bvalid` without asking whose it is**: `> 2` is a human's, 1-2 a monster's.
  `actor_animate` and `pose_pick` (asm AND C) look only at `> 2`; let a monster into those rings
  and it is picked for ever, and the humans' poses stop.
- **A thing drawn every frame must not need the other image of the companion block.** Before
  adding an op to `MOD_COMPANION` or `MOD_BODY`, ask whether the other one is used in the same
  frame; if so put it in both (`MOD_BODY` is 7,928 bytes of 9,512).
- **Resident bytes are heap**: 228 are left (65,289 of 65,517). Monster code goes in `MOD_BODY`.
- A new battle with monsters: check its free heap too. Sweegy starts with 6,890 bytes, which
  leaves no room for a moving water effect (`fft-studio`, `references/water-rework.md`).

## Measuring and checking

1. A profile before any guess: ti3ds-pc with `/profile`, symbols from a `ti-cc --dump` built with
   the shipping flags (`fft-debug`). An address in a module block belongs to whichever image was
   there: photograph the block at that moment. The hot loop was first taken for the AI's
   rules that way.
2. Count `mod_install` per frame: anything steadily above 0 while nothing happens is a bug.
3. Pixels: `check_monster_body.py` (16 s; it now fails if the cache is dropped again), then
   `--native`, and `check_capacity_render.py --case monster-body`.
   `--native` exits red on screen 15 (and so the digest): the TI build finds the "scenery in
   front" at another place than the PC. It did before this work; the cause is not known. Compare
   the TI's values before and after a change instead.
4. Compare the same state: read the free heap of both. A random weather effect had loaded in one
   "before" state (848 bytes free against 6,944) and drew specks in the sky.
5. Three scenes, always the same: menu open, cursor alone, camera panning. The menu hid fault 2
   and the pan showed fault 1 best.
