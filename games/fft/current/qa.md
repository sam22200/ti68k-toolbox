# QA: the current state

Bug ledger, QA status, the checks and when to run them, validation by affected
dependency, playtest follow-ups, review gates and the nice-to-have backlog.
Read this first; open the live docs below only at the section named. As of 2026-12-15.

## Live docs

| doc | what it is the reference for |
|---|---|
| [../campaign/QA.md](../campaign/QA.md) | **the bug ledger**: one row per B/V/S/W/M id (cause, fix, guard). Code, tests and the `fft-combat-checks` skill cite its B-numbers: new bugs get the next B-number there. Its prose above "Battle regressions" and the batch sections are October history; the tables and "P0.1 QA pass" are what to read |
| [../campaign/CORE_TESTING.md](../campaign/CORE_TESTING.md) | validation by affected dependency: the policy (paragraph "Current default"), the per-lot check commands (top of file), and three known check defects (last three sections). "Historical checkpoints" onward is dated record |
| [../NICE_TO_HAVE.md](../NICE_TO_HAVE.md) | source mechanics not implemented (Chocobo riding, crystal abilities, per-slot Optimum Equipment, Jump gaps of 2-3), each costed, plus an "already implemented, do not re-ask" table |
| [../opening/BUGFIXES.md](../opening/BUGFIXES.md) | the opening's source-derived corrections still in force: the observed Orbonne camera matrix behind `FFT_SOURCE_CAMERA`, Archer Charge ticks, pending-action rules, Potion values |
| [../campaign/MERGE_GATE.md](../campaign/MERGE_GATE.md) | **the merge gate**: the queue (`fft-gate submit`/`status`), its keeper, the light / fast / full lanes, golden per merge and the nightly from-iso |
| skill `fft-combat-checks` (`.claude/skills/fft-combat-checks/SKILL.md`) | **what to run, in what order**, the numbered checklist, parallel suites, how to add a check. Not restated here |
| skill `fft-debug` | taking a calculator-only bug to its line: shipping flags, PC probes, films, TiEmu read by RAM |
| skill `ti-3ds-bugs` | the user's 3DS reports, kept in `~/workspace/ti-bugs` (outside git): collect, triage, reproduce, `bugs verify-push` |

## Bug ledger status (QA.md)

| id | status today |
|---|---|
| B01 F1/F5 turn flicker | corrected: native 160x100 low-poly turns, full-resolution renderer kept |
| B02 item names cut (FCJ4 12 chars) | corrected: FCJ5, 256 source names, longest 15 |
| B03 cursor tile not masked at once | corrected: mandatory first-frame masks, player and AI |
| B04 top-edge actors clipped | corrected: up to 39 virtual blank top rows |
| B05 Wait arrows 90 degrees off | corrected: 16 facing/view cases agree |
| **B06** old silhouette after knockback | **open, unreproduced** (warm-cache knockback fixtures pass; no proof the user's ghost is gone) |
| **B07** misplaced/hidden Delita and actor | **open, very likely B16** (fixed 2026-12-03); kept open until reproduced or disproved |
| B08 scenery black/white edges | restored; 1px edges selected, 2px streams and the MODE width row removed |
| B09 Orbonne "Protected memory" at first AI turn | fixed 2026-12-03 (band cache counted in `BATTLE_RAM_BYTES`, `band_get` returns NULL) |
| B10 effects drew nothing at Orbonne | fixed 2026-12-03 (`NAV_FLOOR` 3,000 bytes); guard `effect-pool-test` |
| B10b Stasis Sword: wash, no ice, at Orbonne | fixed 2026-12-15: `NAV_FLOOR` was 0 in MOD_SCENARIO (built without `FFT_FX_BANKS`), now unconditional; `effect-pool-test` refuses a conditional floor |
| B11 wrong reach after an effect | fixed 2026-12-03 (graph forgotten on borrow, rebuilt in slices); guard `fx-navbuf-test` |
| B12 [F2]/[F4], [CATALOG]/[MODE] keys | fixed 2026-12-03; guard `battle-keys-test` |
| B13 Night Sword drawn once only | fixed 2026-12-03; guard `fx-twice-test` |
| B14 area cast never ending | fixed 2026-12-03; guard `fx-parade-test` (`check_fx_parade.c`) |
| **B15** place-name wipe out | **done 2026-12-03, awaiting the user's review** |
| B16 units invisible between actions | fixed 2026-12-03; guard `units-drawn-test` (16,340 frames) |
| B17 walking slower | fixed 2026-12-04 (`rt_catch_up` in `M_WALK`); guard `real-check` (>= 29 updates/s) |
| B18 rotation projection/cover | fixed, user-confirmed 2026-12-04; accepted minor point: units not silhouetted during the low-poly turn itself; guard `rotation-covers-test` |
| B19 Stasis Sword drawn on caster | fixed 2026-12-04 (`fx_victim()`) |
| B20 Gariland frozen at the first AI Move (Address Error) | fixed 2026-12-16: the surface draw's part, lent the pose cache's tail with a byte-wrapped size, overran into `vbuf` (`campaign/SURFACE_FX.md`); guard: `scenario_auto` fails a frozen battle (ram-check, real-check) |
| V01/V02 victory screens, aftermath staging | implemented and checked; no result sequence after Orbonne |
| S01/S02 cinematic order, deployment | implemented; Gariland deploys five of seven source recruits |
| W01-W05 world map | implemented (67% zoom, source texture, circles, magnetic glove radius 20 px). **W04: Brave Story, Tutorial, Option still report unavailable** (`worldmap.c`) |
| M01-M04 management | implemented and checked |

**3DS reports** (`~/workspace/ti-bugs/REPORT.md`): 36 reports fixed and judged OK on the
console up to 2026-12-06. Session LDA (2026-12-17), five new: e5dd976b fixed (a Move onto a
unit's tile slid to the tile drawn under it, `twin()`: now refused), b4c9d6a4 fixed (the
Settings' "Effects shown" row and list), 4e10bc4e fixed (an area action played its hit and a
"Miss" over a KO body in its footprint: the body is still prepared as the source does, but
never presented, `W->area_impact.dead`); **2 open** (Ramza's Guts without Yell, the attack
camera). Session JGT (2026-12-19): Stop, Petrify and Defend hold a still frame: the idle one
standing straight for Stop and Petrify, the source's DEFEND for Defend since 2026-12-20 (`still-pose-test`); [MODE] in auto-battle only stops it and a held
[2nd] speeds it up without stopping it (`auto-battle-test`); the Turn order page stays whole on every [down] and the browse plate
shows the cursor's unit (`order-browse-test`); the up arrows point up; held arrows repeat in
management (`manage-test`); reeds and the cloud shadow belong to the map
(`surface-fx-test`). Not bugs: Throw Stone over a wall (the original's direct trajectory
allows it; the player's Throw Stone now takes the same trace, 2026-12-20). Session USF
(2026-12-20): Delita absent from Formation was a bug after all (91a0b2ba, 81d30356): the
source's Formation lists its twenty slots, the story guests last and never dismissed; ours now
does, a guest with every screen but Remove Unit since 2026-12-21 (`manage-test`), and as himself since its 3DS KO on
2026-12-21 (name, portrait and sprite: it had a generic's); the birds 62 / 62b cross the map, not
the screen (3aa78d4f, `surface-fx-test`). Session SVP (2026-12-21): an AI area cast aimed at
a free tile now shows the ability's name, its caster faces the centre, and a damaging area's
added status shows its word under the number, as Oil does (Stasis Sword's Stop, ac47a470,
`core-area-impact-check`). A critical says so (4bc6af57, the user's pick A + B): its victim
flashes 24 frames, white and black by four, and "Critical" sits under the number as a word
(`test_fft` blows, `core-combat-check` UI). A miss dodges (the user's request, same session):
its target takes the DEFEND frame and slides three pixels aside and back over 12 frames, then
idles (`test_fft` blows). Band 2's effect draw kept 12 bytes after both; its 4,784-byte part
now borrows the pose cache when the heap cannot take it, and the heap keeps 4,722 bytes there
(`ram-check`; SURFACE_FX.md "the draw's part"). ram-check and fluidity-check play their
battles on a fixed seed (`ti3ds_ram.SEED`): a Formation sprite more had rolled another AI plan.

## Open items

- B06, B07 above; B15 review.
- **Title A/B unselected**: `title.c` ships `FFT_TITLE_VARIANT 0`; A (1, faded map)
  and B (2, serif on black) exist only in the review/check builds (`check_title.py`).
- **`qa-check` is stale**: `check_qa.c` calls `depth_byte()` (PC-only since the
  ragged depth rows) and `wait_arrow()` in its 68000 build (P0.1, 2026-12-04; the
  file has not changed since 2026-11-10).
- **Opening `make -C games/fft/opening check` fails on 3 items** (P0.1, 2026-12-04;
  files unchanged since): `visual_checks.c` calls `PAN_MAKE` with one argument;
  `make cycles` lacks a `HeapAvail` bench stub; `regressions.c` expects the
  delayed-Charge damage from one `attack_step`.
- **`core-buffs-check` dies on 68000 when module images move** (odd context
  pointer while binding banks; CORE_TESTING.md, as of 2026-11-25, unverified since).
  Read such a failure as this defect, confirm by rebuilding HEAD.
- **171 checks are "untriaged"** in `campaign/checks_outside.txt` (no suite runs
  them), among them `qa-check`, `rotation-check`, `pilot-e2e-check`,
  `save-transfer-check`, `world-storage-check`, `charge-check`, `common-check`.
  `rings-variant-test` is listed stale (reads LZSA1 bands as ZX0, segfaults).
- AI turns and effects draw at ~22 fps (`ti3ds_baseline.json`: 22.93 fps, 290
  dropped frames over 120 s, lowest heap block 4,494).
- No dated record of a complete chapter playthrough on the current packages;
  `story-check` walks chapter 1 by RAM, the user plays on the 3DS.
- The full combat core is not complete (core domain); QA fixes are not proof of it.

## Rules in force

1. **Order**: offline, then PC headless, then the TI binary under `ti-cycles`,
   the calculator last (fft-combat-checks sections 1-4). Assert on state/RAM, not
   pixels; a screenshot only when the look itself is the rule.
2. **Before every commit that changes what the calculator runs** (C, asm, banks,
   flags): `make -C games/fft/campaign test-guard-j` (or `guard`), then
   `fluidity-check` (required, ~3 min, <= 10 % slower with three frames of slack for a
   short count, the layout noise, <= 5 % fewer fps than
   `fluidity_baseline.json`, saved 2026-12-15). Not for docs/PC-only tools.
   Every run and re-record of the three targets is logged in
   `campaign/baseline_history.jsonl`; a re-record beyond the tolerance from the
   anchor (7af9610) needs the user's `--accept-drift "reason"` (fft-combat-checks).
   `tiemu-vs-ti3ds` left the ship steps 2026-12-15 (always SAME): optional, for a
   hardware-path doubt.
3. **A fixed failure leaves** the smallest check that catches it (proved by
   breaking the fix) and a row in the fft-combat-checks checklist, plus its
   B-row in QA.md.
4. **Every `*-test`/`*-check` target is in `test`/`guard` or listed with its reason
   in `checks_outside.txt`** (`suites-check`, in `test`). New checks are written
   to run in parallel (own outputs, `$(RUN_LOCK)`, inputs as prerequisites).
5. **Validation by affected dependency** (CORE_TESTING.md, user decision
   2026-11-12): affected PC tests and sanitizer replays first, including complete
   combat and save flows; native checks only for changed ABI/layouts,
   arithmetic/pointer paths, overlay calls, CPU budgets or hardware paths; reuse
   unchanged native evidence. The 103-target native sweep is the 2026-11-12
   baseline (`x/core-sweep-20261112/`), not a per-edit list.
6. **Probes and films use the shipping flags** (`-DFFT_COMBAT_FX -DFFT_FX_KEEP
   -DFFT_FX_BAKED -DFFT_FX_BANKS`): B16 hid behind `FFT_FX_KEEP` in flag-less films.
7. **Visual changes**: same-view before/after under ignored `campaign/x/qa`,
   pinned with `ti-view --decision`, user OK before building on them; review card
   (`ti-card`) before commit. Approved pictures are not re-asked unless the
   output changes. GIF cadence is never a calculator fps claim.
8. **Never touch the user's live TiEmu session or real saves**; use private
   states (`TI_STATE`, `make test-states`) and private output directories.
9. A battle state booted from `hw3` must not carry the leftover `heaplow`
   program (886 bytes; it made Gariland 456 bytes short, CORE_TESTING.md).
   Without HW3Patch the group does not run.

## Commands (targets checked in the Makefiles, 2026-12-15)

Campaign (`make -C games/fft/campaign ...`):

| target | what |
|---|---|
| `test`, `test-j` | all unit/PC suites (`test-j` parallel, ~1 min) |
| `guard`, `guard-j`, `test-guard-j` | the battle guard (includes `real-check`, `ram-check`, `chapter1-monster-battle-check`, `core-banks-check`) |
| `fluidity-check` | speed against `fluidity_baseline.json` (required before an FFT commit) |
| `real-check` | shipped packages on ti3ds-pc vs `ti3ds_baseline.json` |
| `ram-check` | every chapter battle starts/plays in RAM vs `ram_baseline.json` |
| `story-check` | chapter 1 story walked by RAM (optional, before a 3DS push) |
| `suites-check`, `zone-check` | suite census; `MOD_ZONE` vs `zone_baseline.json` |
| `packages-check`, `handoff-check`, `pilot-e2e-check`, `save-transfer-check` | package/save flows (see CORE_TESTING.md top) |
| `rotation-check`, `qa-check`, `world-storage-check`, `range-cancel-check`, `shared-font-check`, `package-probe` | older QA checks, outside the suites |
| `walk-prof` | per-address profile of a walk on ti3ds-pc |
| `tiemu-vs-ti3ds`, `test-states` | TiEmu vs ti3ds equality (optional); the FFT test states |

`closure.py` (campaign, no make target) runs the 76 `core-*-check` family suites
cached by recorded inputs; `--all` adds 26 older ones. Per-lot check commands
(eggs, breeding, guests, chains, objectives, monster KO/formation, traps,
prerequisites, archive reach, battle RAM): CORE_TESTING.md, top of file.
games/fft: `make -C games/fft test` (starts with `auto-battle-test`), `dots-asm-test`.

## Measurements carried from history docs

Rotation (`make rotation-check`, 2026-11-26): 40 frames/chapter PC = 68000,
72 assertions each, hashes `80A68B9A` Orbonne, `39325CFD` Gariland; independent
oracle 39,600 + 42,240 corners within 2 px. Earlier status-table evidence (as of
2026-10-24, unverified since): B01 144 assertions, 80 frames, 81,840 corners;
B03 32 transitions, 1,088 checks (`81047F76`); white reveals 37 screens, 6,602
assertions, 35 title-B cases, font bank 6,556 bytes.

Hardware follow-up batch (as of 2026-10-24, unverified since):

| measure | value |
|---|---|
| deployment render, mean before / after the grid cache | 7,044,582 / 665,366 cycles; F5 frame 365,032 |
| job light column, 78-frame trace mean / max; 130-frame mean | 260,575 / 357,940; 270,127 |
| range cleanup | 144 assertions per chapter, `68F87CD0` Orbonne, `3576CBAA` Gariland |
| corrected world map | 696 checks `03DDD563`, bank 17,668 bytes |
| shared font | 6,602 assertions, 37 screens `EBD63473`; flow 9,736 bytes incl. 6,556 font |
| native battle flow | 79 Gariland, 14 Orbonne, 4 first-frame checks |

Title and packaging (as of 2026-10-23, unverified since): title 11,433 bytes in
three files (A 11,611, B 10,808); decoded title art 4,000 bytes. AMS keeps the RAM
copy of a plain archived child program until the supervisor returns
(`NG_execute`); 1,095-byte packed stubs cut the map+management retention from
36,550 to 2,020 bytes, and repeated child visits left the heap unchanged.

Opening audit (2026-10-18/21, MC68000 datasheet cycles; unverified since, and
`opening check` currently fails, see above):

| run | mean | peak combat | peak scripted |
|---|---:|---:|---:|
| immediate Ramza, 60 frames | 213,343 | 252,732 | |
| first 1,200 battle frames | 279,591 | 395,384 | |
| encounter + ending, 9,500 frames | 335,943 | 404,696 | 428,618 |
| chapel, 420 frames | 231,793 | | 437,032 |
| ending/restart, 250 frames | 322,671 | | 530,026 |
| checkpoint 2026-10-18: player / rotations / fight-first / ending | 238,602 / 255,422 / 289,903 / 273,222 | 284,862 / 357,838 / 427,696 / 502,458 | load/turn 2,585,154 / 4,488,348 / 2,812,344 / 2,890,310 |

Also: worst scene decode/turn frame 4,419,170 cycles; chapel 732,404/1,394,232 ->
229,880/434,660 (cached coverage); game buffers 114,880 -> 96,960 bytes (+11,528
grayscale); actor frames 139,568 -> 39,171 bytes; lit white scenery 71.1% -> 4.0%;
water points 1,948 bytes; cold enemy panel 5-12 frames (was 45); reach cache
238,602/284,862 -> 238,606/284,866, entry frame -6.9 to -9.4%, contour a further
-16.6 to -19.0%.

Approved review records (2026-11-14; integrated work lives in BREEDING.md,
MONSTER_FORMATION.md, MONSTER_BODY.md): egg previews `9C07`/`AA1B`/`E3DF`, map
date `1921` (`EAAA` before the War Funds plate, re-approved 2026-12-15); FEG2 640 bytes (4 physical sprites, 8 logical frames); calendar pilot
baseline Jan 1, era 0 (observed era variable 670). Monster families: 16 chosen
appearances for 48 real jobs, scale 0.6 (Behemoth 0.547, Chocobo 0.533) in 32x26
cells, 32x29 portraits, names SMALL.OUT entries 768..1022. Monster bodies: 44
front/back timelines, 278 records, SHP attack starts 61 CYOKO / 84 TYPE1 / 76
TYPE2 / 29 MON, 25,600 packed bytes per sheet = 200 texture rows (+32-row portrait
strip), outlined extent x[-17,17] y[-27,8] (35x36) over 1,002 renderings.

## History

- `../history/campaign/QA_STATUS.md` -- status table as of 2026-10-24 (replaced by this doc)
- `../history/campaign/QA_FOLLOWUP_2026-10-24.md`, `../history/campaign/QA_TITLE_FOLLOWUP.md` -- October hardware/title follow-up batches, accepted
- `../history/campaign/PACKAGE_CHECK.md` -- 2026-10-23 pre-title package memory check (`package-probe` procedure)
- `../history/campaign/EGG_REVIEW.md`, `../history/campaign/MONSTER_FORMATION_REVIEW.md`, `../history/campaign/MONSTER_COMBAT_REVIEW.md` -- approved 2026-11-14 picture reviews
- `../history/opening/BENCHMARK.md` -- Orbonne opening native audit, October 2026
