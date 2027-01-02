# Campaign: the current state

Scope: the shared core and the replaceable chapter packages, their archive / resident /
RAM budgets, the module banks and ABI, saves, the title and the step chain, the Chapter I
plan and what is left before it ships, and what HW3Patch is used for. Read this first;
it points into the live docs for detail. Checked against the code on 2026-12-15.

## What ships today

- **One core group + one chapter group.** `fft-core.89g` (supervisor `fftstory`, packed
  programs `fftbat` battle, `fftscn` scenes, `ffttitle`, `fftmap`, `fftmng`, `fftdep`, their
  archived cores, the module banks, shared catalogues/art/identity banks; list in
  `campaign/packages/core.json`) and `chapter-01.89g`, the **Chapter I pilot**: Orbonne,
  the Academy bridge, Gariland, then the world map and **Mandalia Plains**, the first battle
  the player travels to (2026-12-26). It is not the whole chapter
  (`"complete": false` in `packages/chapter-01.json`).
- **Between two programs** (`campaign/loading.c`, 2026-12-26): the picture fades light gray, dark
  gray, black, then FFT's "Now loading" pulses bottom right through the four grays: two pulses,
  then two quick ones, white held longest, each length a little random; the next picture comes up
  the same way. At least the four pulses are shown (~4 to 5 s in all). None around a place's name:
  before Orbonne's, and Gariland's stays up while its battle loads, then leaves left to right
  (`scene.c` NAME_ONLY). The menus (Formation, Save) keep a plain cut, the town rooms their own
  dither fade. The words come from the disc (`tools/now_loading.py`; the original:
  `main_gfx_draw_now_loading_message.c`).
- **`ffload`** (`tools/loading.py`) holds that picture and the package checks (`pack_check.c`),
  two position-independent images `fftstory` runs from its stack: every byte of the supervisor
  comes out of a battle's heap (1,004 bytes won at Orbonne and Gariland).
- Pilot chain (`chapter-01.json` steps, `launcher.c`): `fftscn(0)` Orbonne title/chapel,
  `fftbat(100)`, `fftscn(22)` the abduction, `fftscn(1)` Academy then the **Save screen** (`save_prompt`, source event
  0x008), `fftdep(200)` deployment (Gariland only, 8 legal cells, up to 5 units, Ramza
  required), `fftscn(2)`, `fftbat(200)`, then `fp_story`'s world-map loop. Details:
  [FLOW.md](../campaign/FLOW.md).
- **The story goes on from the map**: a step marked `from_map` waits there (CORE_PACKAGES.md,
  "The story and the world map"). The first is a scene, Ramza's father's death (`fftscn(16)`, event 00D):
  leaving Gariland, wherever to, plays it and comes back to Gariland. Then Mandalia: entering it runs `fftdep(1000)`, then
  `fftbat(1000)` with its lines before, during and after the battle, its choice, and Algus to
  protect or not (FLOW.md "A staged battle"), and at once the scene that follows (`fftscn(17)`, event 018,
  story flag 5), which opens Igros. Arriving there plays the castle's office (`fftscn(18)`, event 01A, story flag 6) and
  at once the citadel, its water moving under the dialogue (`fftscn(19)`, event 01C, story flag 7), which opens Sweegy
  Woods. Arriving there runs `fftdep(1200)` and `fftbat(1200)` (band 12, prefix `4`, event 01E: six monsters, Delita and
  Algus as guests, four lines before the battle, Ramza's after it, no scene; story flag 8), which opens
  Dorter. Arriving there runs `fftdep(1400)` and `fftbat(1400)` (band 14, prefix `5`, event 021: a knight, three
  archers, two wizards, four to deploy; five lines before the battle, three at Delita's first turn, after BATTLE START
  (`banner_setup.inc` holds a first-turn cue); story flag 9), Wiegraf's scene (`fftscn(20)`, event 022, which sets no flag)
  between the two, and at once after the victory the hut's (`fftscn(21)`, event 025, story flag 10; a save made
  after the victory, before that scene existed, plays it first).
  View 2 is 252 rows tall and 202 hold: its 60 top rows, the high roof, are drawn from the archive (picture only,
  `band_views.with_head`; the user's choice over the edges alone, 2026-12-27), its reach squares on the screen before the units
  (`tiles_above`, nothing stored), and the camera climbs to them (`CAM_HEAD`). The hut opens Lenalia Plateau on the way (nothing
  there yet) and Zeklaus Desert: the Cellar of Sand Mouse, `fftdep(1700)`, two squads of two ([FLOW.md](../campaign/FLOW.md)), then
  `fftbat(1700)` (band 17, prefix `7`, map 034 as route `n`, events 028 and 029: story flag 13), Delita and Algus guests,
  and at once the room under it (`fftscn(25)`, event 02B, Wiegraf and Gustav: story flag 14), which opens Igros Castle again: Larg's scene (`fftscn(26)`, event 02D, story flag 15). It
  opens the Thieves' Fort, by Mandalia: `fftdep(1800)`, one squad of four, `fftbat(1800)` (band 18, prefix `8`, map 091 as
  route `q`, events 02F and 030: Miluda, three priests and three thieves, won when she falls, story flag 16;
  always its own effects, the storm and rare rings, 9c + 66b) and at once the
  scene on that same battlefield (`fftscn(27)`, event 034, story flag 17), then the Beoulve
  residence the same night (`fftscn(28)`, event 036, story flag 18, map 023, its own picture: 11.7 KB with its poses). Arriving at Igros once more plays
  Dycedarg's room (`fftscn(29)`, event 038, story flag 19, map 104 in view 2, its own picture: 5.1 KB), then at once
  the residence's terrace at dusk (`fftscn(30)`, event 03A, story flag 20, map 23 in view 1: 10.3 KB, its graded sky included), which opens the bar's rumours on event 58 and, arriving at
  Mandalia Plains, the reed flute at sunset (`fftscn(31)`, event 03C, story flag 21): the battle's own view 0 read in place, its sky painted
  while it loads (`scene.c` `paint_sky`), 2.3 KB with its poses. It opens Lenalia Plateau, by Gariland: `fftdep(2000)`, one
  squad of five, `fftbat(2000)` (band 20, prefix `9`, map 077 as route `v`, events 03E to 043: Miluda, two knights, two
  wizards and a time mage; Delita guest; four exchanges during the fight, won when she falls, story flag 22, shops tier 4),
  which opens Fovoham Plains. Arriving at Fovoham plays the mill before the battle (`fftscn(23)`, event 044, no flag), then
  `fftdep(1600)` and `fftbat(1600)` (band 16, prefix `6`, map 103 as route `u`, event 046: Wiegraf, a knight, two monks,
  a chocobo; three cues one after the other; won when Wiegraf is down to 25 % of his HP; story flag 11) and at once the
  mill after it (`fftscn(24)`, event 04C, story flag 12, which opens Fort Zeakden). Both
  scenes show one stored picture. Route `u`'s own 6 v 6 does not ship. Fort Zeakden: on arriving its opening scene (`fftscn(32)`, set 0 of
  `ffsb`, event 04E's first part, no flag: skipped once the battle is won), then `fftdep(2200)`, two squads each on its
  side of the fort (read from the disc), `fftbat(2200)` (band 22, prefix `2`, map 049 as route `1`, event 04E: Algus, three
  knights, three wizards; Delita guest; seven exchanges, two of them after Ramza's answer at Mandalia, which the save keeps:
  story flag 24; won when Algus falls, story flag 23). Snow (`fx_weather`). Everyone
  turns to Algus before his last line, as the disc's scripts do after most battles (`MS_TURNS`). At once the
  chapter's last scene (`fftscn(33)`, set 1 of `ffsb`, event 059: the two blasts, the original's burning fort, the
  narration), story flag 25, the chapter's `completion_flag`; then the Save screen, the chapter's end and the map.
- The world map keeps towns (Shop, Soldier Office, Bar, Propositions, Fur Shop), hiring,
  Formation and fields after the story steps. `packages/shipped.json` holds the six maps
  shipped by the Studio's Livrer (bands from 3 up, door = band x 100): Mandalia 085 (300),
  Fovoham 072 (400), Zeklaus 076 (500), Sweegy 074 (600), Slums in Dorter 032 (700),
  Cellar of Sand Mouse 034 (800). A shipped map with a field (085, 072, 076, 074) becomes
  that field's random battle (`shop_assets.field_doors`, live where the world map shows the
  field); every other field door is still 0 and answers "Not ripped yet". All six are
  provisional 6 v 6 on Gariland's actors. **Mandalia has the original's random battles** instead: 30 % at
  each road's end, one formation a road (band 11, prefix `e`), its effect on the map (TOWN_SERVICES.md); **so has Sweegy
  Woods**, from Dorter and from Gariland (band 13, prefix `x`). A second battle on a map costs its descriptor alone
  (~6 KB: the views, the depth and the items are the first one's). Prefix `z` stays free: it is the Studio trial's.
- Service gates stay source-exact: Propositions locked until Chapter II (event 075), Fur
  Shop until Chapter III (event 0CB; Dorter, Warjilis, Zarghidas, plus an equipped/innate
  Secret Hunt 471). A chapter binds them through `service_events`; **the pilot binds
  neither** (test flags 33/34 are private injection bindings).
- A finished chapter ends nothing: the save is marked, the map shows a plate, [F1] reopens
  the screen naming the next `chapter-NN.89g`
  ([CORE_PACKAGES.md](../campaign/CORE_PACKAGES.md), "Finishing a chapter").

## Package rules (in force)

- Chapters are **data only**: `chapter_packages.py` rejects executable members, save or
  configuration variables, overlaps with core names, missing banks, encounters outside the
  envelope. A chapter binds to one core by a 128-bit key; change the core, rebuild chapters.
- Envelope (`core_limits.h`, `packages/core.json`): 13 actors, 256 tactical nodes, 18 cells
  per axis, 2 layers, 202 scene rows, scene width 320 or 352 (never 352x202, colour cap
  16,544 bytes), depth `FFT_CORE_DEPTH_MAX` 18,520 (raised from 18,488 on 2026-11-25 for
  North Wall of Bethla; no slack). Only two story battles need 13 units (user); 12 is the
  common population.
- Encounter bands 1..254, door `band*100 + door`; band -> bank prefix (lowercase letter or
  digit, `c` reserved for `ffca`). Every encounter needs `ff?v0..3`, `ff?a`, `ff?i`, `ff?d`;
  packages fold them into FRP1 route containers `ff?r0` (`ff?r1`.. past 64 KB): every
  archived variable costs every battle's heap ~20 bytes of VAT, and Mandalia's seven took
  Gariland's effect part out of RAM (2026-12-17; chapter 26 -> 15 variables, Gariland's
  start 10,426 -> 10,706 free, Orbonne's 11,506). Details: CORE_PACKAGES.md.
- Install the core once and exactly one chapter group; switch chapters from HOME by deleting
  only the old chapter's generated variable list; never delete core members, `ffsave`,
  `ffsave1..3`, `ffslot`, `ffcfg`. Supervisor verification of the whole install costs
  26.3M datasheet cycles (~2.2 s) at entry only.
- Resource ownership and pooling across every arena/scene/intro of a chapter:
  [CORE_RESOURCES.md](../campaign/CORE_RESOURCES.md). Pack plan: **five main packs**
  (I, II and III whole; IV cut after Limberry; the user, 2026-12-31), optional
  quest and Deep Dungeon packs apart; one canonical body per person (costumes dropped);
  native30 is the pose profile; complete sprites in combat; one orientation per scripted
  scene by default ([CAMPAIGN_PACK_REPORT.md](../campaign/CAMPAIGN_PACK_REPORT.md)).

## Budgets (newest measurement wins)

| Budget | Value | Source |
|---|---:|---|
| Archivable Flash, empty Titanium (`EM_survey`) | 2,555,826 | measured 2026-11-24, `experiments/archfree/` (TI's 2.7 MB is `allExceptBaseCode` 2,686,976, not archivable) |
| Reserve kept | 131,072 | |
| Archive header per archived variable | 23 | measured 22.39/22.34 |
| Core, last `make packages` (key e0a4766f54a3) | 1,203,309 | [BUDGET_LEDGER.md](../campaign/BUDGET_LEDGER.md) |
| Content room per pack | 1,256,718 | ledger |
| Pack I counted / margin / earmarked effects / free | 746,072 / 474,736 / 173,424 / 301,312 | ledger, 2027-01-01 |
| Chapters whole: II / III / IV | 744,908 / 733,565 / 1,402,514 | ledger, 2026-12-31; IV alone needs its cut, [CHAPTER_WEIGHTS.md](../campaign/CHAPTER_WEIGHTS.md) (recruits, random fields, effects per pack) |
| Battle image `fftbat` before packing | 64,640 | 2026-12-15, [RESIDENT_BUDGET.md](../campaign/RESIDENT_BUDGET.md) |
| TTPack input ceiling (patched pucrunch) | 65,535 | was 64,936; `tools/gcc4ti-patches/` |
| Program size ld-tigcc accepts (its `-v` size) | 65,517 | 0xFFEA + size word + tag: tighter than TTPack; 2026-12-15 |
| One contiguous heap block / executable image | 65,518 | measured, `experiments/heapbig/` |
| Resident, packed | 44,105 | 2026-12-14, real AMS (ti3ds-pc) |
| Free RAM at Orbonne / Gariland battle start | 14,112 / 13,112 | 2026-12-14, real AMS |
| Gariland's heaviest surface set: left after its part | ~284 (65b needs 256) | 2026-12-15 |
| 16 KiB free target | not met; recovery deferred by the user | target, not a hard gate |

The ledger is generated (`tools/budget_ledger.py` from `campaign/budget_ledger.json`; edit
the JSON). Since 2026-12-31 its rates and Chapter I's lines come from the built package, its maps
and named bodies are measured one by one, and the job bodies and ordinary monsters are the core's,
no longer a pack's. Scene poses are counted as they ship, in ZX0 (`ffsr`). Other installed software comes off the same
Flash ceiling: run `experiments/archfree/` on the target calculator before fixing a boundary.

Where the RAM goes and what was tried: RESIDENT_BUDGET.md (resident map, `MOD_SCENARIO` 15,
`MOD_CONFIG` 33, status plate in `MOD_SCREENS`) and
[CORE_OPTIMIZATION.md](../campaign/CORE_OPTIMIZATION.md) (rules: remembered cache entry
validated by key, descriptor-sized scene allocation, per-frame queries stay resident).
Measured allocation rules that stay:
- Bootstrap allocates State, depth and the actor cache first and **no speculative scene**;
  RESOURCES allocates the first descriptor's exact scene/Work block (a narrow scene pinned
  beside the actors left 58,376 free but only 53,948 contiguous, refusing a 54,334 wide
  block; measured 2026-11-24).
- `MOD_ZONE` (generated `campaign/data/modules.h`, = largest zone image) is a `malloc`: it
  costs RAM, not program bytes. The companion block (`FFT_CORE_COMPANION_MAX` 9,512) is
  shared one owner at a time by `MOD_COMPANION`, `MOD_BODY`, `MOD_SAVE_READER` and is pool
  block 0 for recorded effect programs (ceiling 9,510); reserve the larger, never the sum.
- Battle draws into a 100-row hidden target (`RT_DRAW_ROWS=100`, copy-present): 6,000 bytes
  instead of 7,688 (2026-11-12).
- Ragged depth per row, a nav envelope reserved once for 256 nodes, "Not enough RAM / need N
  KB, free M KB" when short; the supervisor deletes each child's RAM copy (`SymDelTwin`).

## Module banks and ABI (code is the truth)

- `MOD_ABI` 103 (`module.h`, 2026-12-31), `MOD_COUNT` 37 image ids (`fft.h`), signature `MOD_SIG` from
  the State/Work/ModCtx/Save/BattleBag sizes; any layout change bumps the ABI and every image
  rebuilds. Actor cache `AC_N` 32 (`actors.h`), `ACTOR_BANKS` 6 (`ffca..ffcf`:
  `ffca`..`ffcc` the core's 38 job bodies, `ffcd` the chapter's own people, 2026-12-31).
- Banks: FMB3 shards `ffbm`, `ffbn`, `ffbo`, `ffbp`, `ffbq` (`tools/module.py`, `--second..--fifth`;
  the fifth since 2026-12-20, when four were left with 0-30 bytes each)
  plus the surface banks `ffsurf1/2`. FMB3: magic, first id/count/total (u16), a u32 export
  token (CRC32 over the ordered FMD1 records), u16 directory, FMD1 records (entry, length,
  context offset, position-independent image). Images are cut into **contiguous** shards by
  id, minimising the largest; a raw shard may hold 65,000 bytes. All shards are required and
  validated before any image runs; no single-bank fallback; startup caches record pointers.
- Module rules: one image runs in the zone at a time and must return before another loads;
  an image cannot call another (share code by compiling it into both, keeping it resident,
  or passing results through `ModCtx`/`st`); no `memcpy` (no array initialisers) and no
  32-bit division in images; the builder compiles twice to add only the needed libcall
  wrappers; a per-frame module call costs ~49k cycles twice (its install plus the evicted
  image's reinstall), so per-frame queries stay resident. Images that call `mod_call`
  (the cold battle load) run outside the zone (`MOD_SCENARIO` runs from the view buffer).
- Keep ~250 bytes of resident headroom: some 68000 test binaries are larger than production.
  `tools/headroom.sh` prints the TTPack input, headroom and zone; `tools/resident_sizes.sh`
  before/after shows which resident functions grew.
- Every `make packages` and the guard (`resident-check`) print the resident's margin, each
  bank's margin and the biggest resident functions with their calls/frame
  (`tools/resident_report.py`, profiles from `make resident-prof`); a crossed limit fails
  the build with that report. `tools/placement.py banks` proposes id swaps that widen the
  smallest bank margin, `placement.py functions` the never-run code that could leave the
  resident ([RESIDENT_BUDGET.md](../campaign/RESIDENT_BUDGET.md), 2026-12-15).
- **The frozen contract is stale.** `packages/core-contract.json` (2026-11-25) still freezes
  ABI99, 29 images, `AC_N` 42, companion 4,132, zone 9,142 and key `0a050e5d...`, and
  `make core-contract-check` checks the old `x/core-abi99-1125` groups. Refreezing on the
  current core is open work.

## Saves, title, chains

- Format **FSV9** (`campaign/save_types.h`), 4,684 bytes as of 2026-11-25; FSV2..8 migrate
  on load. Tail after FSV8: 402 bytes of Proposition missions, 256 of poach stock (cap 255,
  never the bag), a 2-byte generic-identity bitmap. Every program reads/writes the session
  `ffsave`; the player slots `ffsave1..3` are written only by the title's Save; `ffslot`
  (`FSL1`, slot, 0) remembers the last slot. New Game picks no slot; Continue copies a slot
  into the session. A lost battle climbs into the night, shows
  the Game Over and who fell, then the title; a quit one goes straight to the title. Title rules:
  [TITLE.md](../campaign/TITLE.md).
- Writes: `RT_SAVE_ATOMIC` (opt-in for campaign frontends) fills the new handle before
  touching the old; AMS 3.10 archives with both archived and locked flags (0x0208). A native
  child returns 2/3 on a failed save so the supervisor reloads the committed save.
- Brave/Faith keep `base + trunc((current-base)/4)` at settlement, idempotent. Then, as
  REQUIRE.OUT does, settled Brave 6..15 / Faith 85..94 warn and Brave < 6 (else Faith >= 95)
  leaves the roster, gear and all (the source returns nothing to the bag); Ramza, guests,
  joiners and lost units are exempt. One rule, `brave_faith.h`, drives a page per notice after
  the spoils (`campaign/brave_faith_ui.inc` in MOD_CONFIG, with every results page's keys:
  [ESC] skips the spoils, not the notices; the source's lines from ffmg's roster section) and
  the removal on both save paths: closing the last page marks the leavers DC_GONE, which the
  save takes out as it always did. Resident 154 bytes under main's (64611), zone +2. Heap
  is that tight: at 154 bytes less (the leavers' mask in MOD_SAVE, the pages' keys in the
  resident) the view band cache fell to one slot and a quarter turn took 300 frames
  (`move-turn-check`, with fix/fft-guest-formation-look); at 54 less, Gariland's AI aim
  took 182 frames for 80 (`fluidity-check`). `test_save.c`
  covers the thresholds, warnings, exemptions and lines. Not modelled: the story characters'
  Brave Story profile values (the source's 0xD/0xE), the Holy Dragon's own lines (a monster
  is named by its job on the TI, so it speaks the generic monster's). Recruits are asked for
  after the notices, one page each, a full party choosing who leaves ([CORE_ALLEGIANCE](../campaign/CORE_ALLEGIANCE.md)). Every story
  battle's goal, pay and roster change, from the disc: [BATTLES](../campaign/BATTLES.md); the shipped
  maps still play the trial's 6 v 6, not those encounters, and no scene plays inside a battle.
  Skip scene?
  (ESC, No by default) skips to the normal battle/aftermath handoff, never to the title.
- Chains: consecutive battle steps with optional intermediate Save; a battle step's
  `skip_flag` must equal its descriptor's `WON` ([CHAINS.md](../campaign/CHAINS.md)).
  A pack cannot declare zero persistent guests (`guest_bank.validate`).
- PC <-> TI save exchange: [SAVE_TRANSFER.md](../campaign/SAVE_TRANSFER.md). Raw PC
  `.state` dumps are platform-specific and refused.

## HW3Patch

Required on the Titanium (user, 2026-11-10); the TI-89 HW2 is dropped. `launcher.c` stops
with "HW3Patch required" when unpatched. Used for: the module zone, the companion block and
`MOD_SCENARIO` running code from heap blocks. Parked until a need is measured: several
images resident at once, code generated at run time, splitting the resident, TSRs, running
from Flash (unverified). The chapter "formula extension" study (code in chapter packs) was
not adopted: Chapter I's formulas went into the core's companion image.

## Chapter I: what is next

1. Rip/author the remaining story maps and scenes with pooled resources and explicit
   event/rumor/choice/guest bindings; field formations for the five doors; then assemble and
   replay the whole chapter on PC (saves, retries), selected native checks last.
2. Depth census over every non-optional map: `over_limit: []` against 18,520 (Sweegy 16,272,
   Fovoham 16,384 after drops/crops; underside kept on nine Chapter I maps, +4,077 bytes).
   Two maps need shorter scenes: Sweegy 202->165 rows, Slums in Dorter 202->172.
   Finath River and Book Storage 5 still need envelope work.
3. The native cold text reader (4 KiB ZX0 chunks; Chapter I text 30,995 -> 18,432) is not
   implemented. Scene-only actors need only their scripted poses.
4. Measure the user's calculator Flash; build the eight data-only packs; refreeze the contract.

## Checks

| Command (`make -C games/fft/campaign ...`) | What |
|---|---|
| `packages`, `chapter-package PACKAGE_CORE=... PACKAGE_CHAPTERS=...` | build both groups / a chapter against an existing core, no compile |
| `packages-check`, `core-packages-check`, `packages-routing-check` | metadata, keys, routes, resume boundaries |
| `pilot-route-check` / `pilot-e2e-check` (`PILOT_E2E_FLAGS=--native`) | real supervisor and children; DEBUG-skip route / ordinary fights (one 68000 Gariland fight) |
| `handoff-check` after `chapter2-packages` | chapter handover over the Chapter II skeleton |
| `campaign-chains-check`, `save-transfer-check`, `debug-cast-test` | chains, save exchange, DEBUG Cast page |
| `core-contract-check` | the (stale) frozen contract |

pilot-e2e oracle (2026-11-23): Gariland 2,000 -> 4,500 gil after the battle; Orbonne 5,025
and Gariland 8,592 controller updates; the native fight saves the same 4,684 bytes as PC.
Installed-core TiEmu loop and its traps (`DelVar heaplow`, short paths):
CORE_PACKAGES.md, "Native test loop". `fftmem.py set heap on` arms `DBG_HEAP`, logged the
next time a command window is **rebuilt** (one F5 rotation), not merely redrawn.

Harness traps (2026-11-15): give 68000 check runs the same bank list as the PC (`ffeg`,
`ffma`, `ffwb` were missing and both CPUs "agreed" on a dead screen); scene replays need a
package-shaped `ffcu` with the contour tail (`check.py shared_contour_banks`), otherwise
they compare two "Missing scene set" screens; never link `opening/data` into campaign runs.

## Adding a combat family (recipe)

Source rules (`sources/fft_decomp/src/battle/`) -> exact `*_record()` in
`tools/common_tables.py` (rebuild `ffcj.89y` here and in `opening/`) -> engine (`command.inc`,
`formula.inc`, `action_resolve.inc`, `numbers.inc`, `forecast_text.inc`; `ai_score` rejects
unscored kinds) -> oracle `tools/<family>_oracle.py` (copy `steal_equip_oracle.py`) ->
`check_<family>.c/.py`, `core-<family>-check`, suite in `closure.py` -> room (`headroom.sh`,
`resident_sizes.sh`) -> PC = sanitizers = 68000, callers via CORE_TESTING.md ->
`CORE_<FAMILY>.md`. Family pitfalls live in each CORE_* doc. Traps: tigcc cuts `-o` at the
first dot of the path; `ti-cycles` has no AMS `strcmp`; native `rt_save` defers the VAT write
until AMS return (flush before inspecting bytes).

## Stale statements in live docs

The ABI99 records (CORE_PACKAGES.md, campaign/README.md, ENGINE.md, `core_limits.h`) now
carry a "Superseded" line pointing at the code and RESIDENT_BUDGET.md (2026-12-15). Still
open: the frozen contract itself (above) until it is refrozen.

## Live docs

| Doc | Subject |
|---|---|
| [../campaign/README.md](../campaign/README.md) | the shipped campaign, build, controls, screens by entry point |
| [../campaign/CORE_PACKAGES.md](../campaign/CORE_PACKAGES.md) | packages, install, load/resume contract, saves, DEBUG page, native loop |
| [../campaign/BUDGET_LEDGER.md](../campaign/BUDGET_LEDGER.md), [../campaign/CAMPAIGN_PACK_REPORT.md](../campaign/CAMPAIGN_PACK_REPORT.md), [../campaign/PACK1_INVENTORY.md](../campaign/PACK1_INVENTORY.md) | archive budget (generated), eight-pack plan, Chapter I measured inventory |
| [../campaign/RESIDENT_BUDGET.md](../campaign/RESIDENT_BUDGET.md), [../campaign/CORE_OPTIMIZATION.md](../campaign/CORE_OPTIMIZATION.md), [../campaign/CORE_RESOURCES.md](../campaign/CORE_RESOURCES.md) | resident/RAM budget, measured gains to keep, resource ownership |
| [../campaign/FLOW.md](../campaign/FLOW.md), [../campaign/TITLE.md](../campaign/TITLE.md), [../campaign/CHAINS.md](../campaign/CHAINS.md), [../campaign/SAVE_TRANSFER.md](../campaign/SAVE_TRANSFER.md) | pilot sequence/deployment/results, title and slots, battle chains, save exchange |

## History (moved, content kept)

- [../history/campaign/HANDOVER.md](../history/campaign/HANDOVER.md): session journal to 2026-11-24. [../history/campaign/HW3PATCH_USES.md](../history/campaign/HW3PATCH_USES.md): the HW3Patch study.
- [../history/campaign/CHAPTER1_READINESS.md](../history/campaign/CHAPTER1_READINESS.md), [../history/campaign/CHAPTER1_ARCHIVE_PLAN.md](../history/campaign/CHAPTER1_ARCHIVE_PLAN.md): Chapter I checkpoints of 2026-11-24 (map census, platform decision, old projections).
- [../history/campaign/CAMPAIGN_PREREQUISITES.md](../history/campaign/CAMPAIGN_PREREQUISITES.md), [../history/campaign/CAMPAIGN_SIDE_SYSTEMS.md](../history/campaign/CAMPAIGN_SIDE_SYSTEMS.md), [../history/campaign/SCENE_SAVE_FIXES.md](../history/campaign/SCENE_SAVE_FIXES.md): delivered prerequisite queues.
- [../history/campaign/INSTALLED_RAM_ABI99.md](../history/campaign/INSTALLED_RAM_ABI99.md), [../history/campaign/CORE_RAM_MARGIN.md](../history/campaign/CORE_RAM_MARGIN.md): older installed RAM measurements.
- [../history/campaign/CORE_BANKS.md](../history/campaign/CORE_BANKS.md), [../history/campaign/CORE_CAPACITY.md](../history/campaign/CORE_CAPACITY.md), [../history/campaign/CORE_HEADROOM.md](../history/campaign/CORE_HEADROOM.md), [../history/campaign/CORE_RESIDENT.md](../history/campaign/CORE_RESIDENT.md), [../history/campaign/CORE_FACTORIZATION.md](../history/campaign/CORE_FACTORIZATION.md): October-November core checkpoints.
