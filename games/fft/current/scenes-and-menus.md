# Scenes and menus: the current state

Read this first for any FFT screen outside the tactical renderer: menus, unit sheet/card,
management, deployment, world map and towns (Shop, Soldier Office, Fur Shop, Bar,
Propositions), dialogue and story choices, guests, objectives, traps, monsters'
bodies/KO/Formation, breeding, banners, auto-battle, the opening. Checked against the
code on 2026-12-15 (`save_types.h`, `worldmap.c`, `deploy.c`, `manage.c`, `unit_card.h`).

## Rules that bind every screen

- **The twelve menu rules** ([CHOICE_MENU.md](../campaign/CHOICE_MENU.md), mandatory; a
  menu that cannot follow one says why in a comment): one renderer (`choice_menu.inc`);
  width = widest label + 12; same air above/below (`height = 13 + 9*rows` at pitch 9);
  glove at `CHOICE_HAND_X(text_x)` / `CHOICE_HAND_Y(row_y)`, exactly one blank pixel
  at full sway, wholly on screen; glove always animated (`choice_cursor_animated`);
  3-px scroll triangles; picture+list screens composed once, only the glove live;
  one `CHOICE_TAB` look; factor before you add (one plate, card, item/ability detail);
  [MODE] describes the entry; full-screen views replace, never stack.
- **[MODE] describes what the glove points at, in every menu** (rule 10): an item,
  ability, job or command set opens its detail panel; any other command shows the one
  help strip (`help_strip()` in `item_detail.inc`). Exempt: Yes/No, quantities, unit
  and slot lists, lists that already print a description. A new menu without it is a defect.
- **A full-screen view replaces the screen it opens from** (rule 11): keep only the
  bytes that redraw the old one, recompose it on return; only boxes that leave most of
  the screen visible (choice window, detail panel, help strip, note) are drawn over.
  Known breach (read 2026-12-15, awaiting the user's decision): deployment's sheet
  mallocs its own page (`sheet_buf`, 7,680 B, `deploy.c:75`) while the grid's `cache`
  (7,680 B, `manage.c:1125`) stays allocated and is copied back on close; `deploy.c:28`
  calls it an exception that rule 11 does not state.
- **Portraits beside dialogue**: a known speaker always has portrait + name beside the
  box, in every dialogue path (scenes, towns, battle); anonymous speakers may be name-only.
  One box: `dialogue_box.inc` (detached portrait frame, name box, black box white text).
- **Interaction rules** ([GAME_DESIGN.md](../GAME_DESIGN.md)): ENTER = [2nd]; input
  feedback on the first rendered frame; AI turns pause ~1.5 s on a still picture; one
  three-slot file selector; Cancel restores the pre-dialogue state; no bespoke
  "ENTER:yes" panels; deployment cursor stays on legal cells.

## Shared renderers (one each, rule 9)

| File | What | Used by |
|---|---|---|
| `choice_menu.h/.inc` | frame, tab, rows, animated glove | battle, management, world map, towns, deployment, title |
| `unit_sheet.h/.inc` ([UNIT_SHEET.md](../UNIT_SHEET.md)) | plate, tab bar, Eqp./Abil. pages, change emphasis `us_changed` | management (5 tabs, Formation foot), deployment head + sheet, battle Status, shop bench emphasis |
| `unit_card.h/.inc` | `UnitCard` snapshot; layouts `UC_FORMATION/MANAGEMENT/BATTLE_LEFT/RIGHT` | battle HUD (`fft.c`); `UC_STATUS` is gone (Status uses the sheet) |
| `item_detail.inc` ([ITEM_DETAIL.md](../campaign/ITEM_DETAIL.md)) | item panel, ability text, help strip | shop, management, battle Status |
| `menu_help.inc` | battle turn/Act/ability help | MOD_TURN, resident `help_key()` |
| `dialogue_box.inc`, `war_funds.inc`, `bar_reader.inc`, `portrait32.inc` | dialogue box + `dlg_continue` 3x2 blink cue; War Funds plate; Bar reader; 32-px portrait in place | scenes, towns, Bar, Propositions |
| `status_header.inc` | Status plate + tabs, in `MOD_SCREENS`/`MOD_MASTERY` (1,031 bytes out of the packed resident, 2026-12-14) | battle |

`UnitCard` facts (from UNIT_CARD, history): presentation-only snapshot (portrait, name,
job, HP/MP current/max, level, EXP, Brave, Faith); HP/MP <= 999 and bar width <= 60 keep
the bar math unsigned 16-bit; callers own caching (battle keeps five incremental parts
and two panel buffers). `MOD_SIG` includes `sizeof(ModCtx)`, `sizeof(Work)`,
`sizeof(Save)`: any change to them makes every module bank stale (rebuild ffbm/ffbn/ffbo).

## What ships today

**Battle UI.** Turn menu, Act lists, ability lists with [MODE] help. Menu/Act bodies
fitted (52/34 px reviewed). Status screen = the unit sheet with tabs **Eqp. | Abil. |
Status | Jobs**, opens on Eqp.; [2nd] opens the item/ability detail (a weapon's power and
range first). **Jobs** = the read-only job mastery (source JOBSTTS, `MOD_MASTERY`, replaces
the sheet): every human of the player's side, Orbonne's guests included, never an enemy or
a monster; [ENTER] a job's abilities, [F1]/[F5] their kinds. Held arrows scroll every
list of every program (`list_repeat.h`).
Secondary command reaches battle (`set2`, `learned2`, `ACTS_TWO` adds a menu row); the AI
still plans with the primary set only. Turn window lists deferred actions as rows.
**Auto-battle** ([AUTO_BATTLE.md](../AUTO_BATTLE.md)): Manual / This unit / All allies
and FFT's four orders, on the general AI; Shift/ESC during AI turns
cancels all player automation; new battles reset to manual.
**Banners and loot** (from EVENTS, history): banner text reveals 12 px/tick, shade 8
px/tick, full message held 40 ticks, ENTER/2nd skips; strips pre-rasterised offline
(`tools/banner.py`) and read from `ffti`. KO -> crystal/chest: white flash + 32-tick
dissolve after the camera pans, under a strip with the unit's name (black diamond: an enemy;
`loot_draw`, MOD_TURN; no sound of its own, as the original), held 24 ticks more (`MORPH_FRAMES`
56); conversions queue one by one; crystal cycles 8
`OTHER.SPR` images x 4 ticks; chest from `OTHER.SPR` palette 0 box (225,6,23,22) at
14x14, floats 0,0,1,1,2,2,1,1 px x 8 ticks. Doors 69-72 (crystal, chest, two, covered).

**Deployment** (`deploy.c`). Legal cells only, white floor tile; placed units blink;
hollow wedge (56,75)-(61,87)-(84,87), 2-px contour. Keys (2026-12-09, source
TRIANGLE/SQUARE): [diamond] picks the unit on the cursor tile, [MODE]/[APPS] open its
sheet (Status/Eqp./Abil., read only), [alpha] opens Start Battle / Return. Notes sit over
the plate; the key that closes a note does nothing else. A placed unit's portrait is one
step darker. Adult monsters deploy and fight; eggs are refused ("An egg cannot fight").
The screen comes in as the original's (`attack_deploy_run_screen.c`): the plate from above, the
grid from below, 0.65 s over black, keys ignored (`deploy_slide`).

**Management** (`manage.c`, `fftmng`). Layout A (classic grid) from the `management/`
lab ([MANAGEMENT.md](../MANAGEMENT.md)). Item, Order Unit, Formation Menu, Learn/Change
Job confirmations go through one `overlay_at()` fitted to labels, disabled rows in
`C_DGRAY`. Secondary offers every unlocked job's set but its own and Mime's. A still
modal detail panel costs nothing once both planes are settled.

**World map and towns** ([SHOP_SCENE.md](../campaign/SHOP_SCENE.md) for the screens,
[TOWN_SERVICES.md](../campaign/TOWN_SERVICES.md) for the source rules). Town menu
**Shop / Soldier Office / Fur Shop / Bar / Leave**. Rooms are 1:1 160-px windows of the
source's pre-rendered TIMs (store `BK_SHOP`, office `BK_FITR`, fur `BK_HONE`; Bar from
`WORLD/WLDBK.BIN` set 0, crop (50,65), 15th/97th pct, gamma 1.2), composed once per
change. Portraits: source WLDFACE faces 114 Shopkeeper, 115 Guildmaster, 116 Fur
Merchant, 117 Bar owner, treatments C/D/C/D (approved 2026-11-22). WLDFACE is four
256x256 4bpp pages of 40 32x48 faces (faces 63..82 use the row-250 CLUT block).
- **Shop**: Buy / Sell / Fitting room / Leave store; six category tabs (F1/F5), 8x8 icons,
  6 rows + triangles; stock = disc table `g_world_shop_item_availability` by town mask and
  tier <= story var 0x6f (tier 1, then 2 after Igros's citadel); Buy by quantity
  (1..min(gil/price, 99 - held), digit by digit, Yes/No); Sell at half; Buy's [diamond]
  "Who can equip" bench; Fitting room = one bench (Best fit + Try it on, `unit_stats.inc`; the people who are there, weapon then shield, head, body);
  the Soldier Office renames monsters only;
  Eqp./All plate beside the War Funds.
- **Soldier Office**: Male fighter / Female fighter / Change name / Leave store, then
  Hire / Quit / Check status / Ask name again; recruit from the source generator
  (`breeding.h` routine); no letter-by-letter name entry (`SaveUnit` holds a name index).
- **Fur Shop**: shared Shop UI, half source prices, separate 255-cap `Save.poach` stock;
  unlocked by source III event 0CB + Secret Hunt (locked in Chapter I).
- **Bar**: Rumor / Leave bar (+ Propositions once source event 075 is bound); rumor list
  -> grey reader, pages L/R, no numeric page counter. Six Chapter I rumor lifetimes
  source-checked ([BAR_SERVICE.md](../campaign/BAR_SERVICE.md)); the pilot ships rumors 0..2.
- **Propositions** ([PROPOSITIONS.md](../campaign/PROPOSITIONS.md)): picker A, dispatch /
  days / recall / frozen report / one-shot collection, durable in FSV9; Chapter II gate.
- **Fields**: random-formation roll in place; every Chapter I field holds 0 formations
  ("Not ripped yet").

**Dialogue, scenes, story choices.** Scene player with CHOICE (two answers, effects
applied atomically, saved answer wins) and BRANCH steps
([STORY_CHOICES.md](../campaign/STORY_CHOICES.md)). Face-to-face split for distant
speakers: **on where the scene's Studio record says so** (`staging` = `face`: Orbonne's gate, Gariland;
+35k a frame at Orbonne's gate, [FACE_TO_FACE.md](../campaign/FACE_TO_FACE.md)). [MODE]
moves any dialogue box to the top of the screen and back, the name tab under it.
Opening (chapel, Orbonne battle): [opening/README.md](../opening/README.md); the abduction after it is scene set 22 (`003@6`), whose map **turns between its views** with the battle's own low-poly code, one picture a quarter turn, nothing stored (a TURN step, `campaign/scene_turn.inc`, skill `fft-scenes`); before it, after New Game, Alazlam's introduction (`ffs9`, `tools/prologue.py`, [FLOW.md](../campaign/FLOW.md)). Every new screen also gets its music: skill `fft-sound`.

**Campaign systems.** Persistent guests, FGP1 ([GUESTS.md](../campaign/GUESTS.md));
named-target/protect objectives, FGO1 ([OBJECTIVES.md](../campaign/OBJECTIVES.md));
four traps + Degenerator ([TRAPS.md](../campaign/TRAPS.md)); calendar, breeding, eggs
([BREEDING.md](../campaign/BREEDING.md)); monster Formation/Status FMA1
([MONSTER_FORMATION.md](../campaign/MONSTER_FORMATION.md)), battle bodies FMB1
([MONSTER_BODY.md](../campaign/MONSTER_BODY.md)), KO poses FKO1
([MONSTER_KO.md](../campaign/MONSTER_KO.md)). The type-3 deployment veto is lifted
(2026-11-19, commit 751f1a5).

**Shared white font** (from SHARED_FONT, history): FQF2 glyph bank is the default
(`lib/bitmap_font.c`, DejaVu Serif Bold at 8/9/10/11/12/15, kerning, shadow, grey->white
reveal); `FFT_LEGACY_SERIF` builds the old FQF1 control only for reviews. The bank holds
only the glyphs current strings need: a new location name extends the generator input.

## Save: FSV9, 4,684 bytes (`campaign/save_types.h`)

FSV2..8 migrate on read; old offsets never move. `SaveUnit` 176 bytes, 16 ordinary slots.

| Version | Size | Appended |
|---|---:|---|
| FSV5 | 3,204 | 2-byte current-raw (Degenerator) party bitmap |
| FSV6 | 3,918 | at 3204: 4 guest ids (8), raw bitmap (1), reserved (1), 4 guest SaveUnits |
| FSV7 | 3,992 | `WorldParty` 69 (calendar, egg timers, birthdays, colours) + 4 RNG + pad; header byte 4 = surface-fx options |
| FSV8 | 4,024 | 32 bytes: 64 Brave Story profile nibbles |
| FSV9 | 4,684 | 402 Proposition state, 256 Fur stock, 2 generic-identity bytes |

## Banks (archive, read in place)

| Bank | Magic | Owner | Bytes | Holds |
|---|---|---|---:|---|
| ffsh | FSH3 | core | 1,938 | prices, tiers, kinds, town masks, office rows, formations |
| ffsk | FSK4 | core | 8,368 | three rooms (~2 KB each, ZX0), 32x29 portraits (348 B) |
| ffbr | FBR1 | core | 6,360 | Bar room 6,000 + portrait 348 |
| ffru | FRU1 | chapter | 3,264 | pilot rumors (full Chapter I fixture 4,669) |
| ffpr / ffpe / ffpt | FPR1 / FPE1 / FPT1 | core | 4,079 / 437 / 16,148 | proposition rules / rewards / texts |
| ffsv | FSV1 | chapter | 8 | source event -> native flag bindings |
| ffid | FID3 | core | ~57 KB | FFT's item (253/256), ability (489), effect (137 items: 47 weapons' range, 23 shields' and cloaks' evades), an ability's reach (366), job, command-set texts |
| ffgu / ffgo | FGP1 / FGO1 | chapter | 12 pilot / 16 B per route | guests / objectives |
| ffko | FKO1 | chapter | 2,876 | 11 physical KO poses (6 pairs + mirrors) |
| ffma | FMA1 | core | 13,082 | 16 appearances + portraits, 48 jobs, 255 names |
| ffmb / ffmc / ffmd | FMB1 | (to move to core) | 63,786 / 60,904 / 10,876 | battle bodies, 16 appearances |
| ffme | FMG1 | core | 35,214 | the monsters' 47 technique gestures |
| ffeg / ffwb | FEG2 / FWB1 | core | 640 / 285 | eggs / breeding rules |

Monster total installed: 149,573 bytes. Shared font (2026-10-24): flow bank 13,126 -> 9,736,
title B 1,820 -> 1,196; the font is 6,556 bytes of it (6 faces, 116 glyphs), 13 title
strings 326 bytes. Banner strips: `ffti` 4,128-byte section (`ffti` 16,284, `fftu` 57,200
as of 2026-10-17).

## Measured costs (ti-cycles, MC68000 datasheet, 360k budget)

| Screen | Cycles | Note |
|---|---:|---|
| Shop, composed page | 77,682 | whole redraw was 418,766; page 6,000 B beside the map strip cache |
| Map idle / town menu / Office | 198,436 / 149,136 / 242,054 | 2026-11-20, before the composed town page; unverified since |
| Bar home / reader | 76,778 / 70,438 | cold last-page composition 788,818 (2,979,638 unindexed) |
| Battle Menu / Act static, 13 actors | 319,576 / 310,952 | cold/turn 1,639,794 / 1,641,128 (2026-11-23) |
| Battle Status, 360 frames | 28 full copies | was 360; 222 frames copy the glove band, 110 copy nothing |
| Management detail open, 20 frames | 1,441,272 | was 2,185,844 (settled planes) |
| Auto-battle party replay | 353,624 peak | defeat 359,782; autoplay win 15,809 updates, 80 turns, 48 actions (2026-10-18) |
| Banners / loot (2026-10-17) | start 318,842, victory 249,672, defeat 247,734, crystal 306,976, chest 307,586, two queued 289,232, covered 304,334 | replays 350,610 / ff 356,180 / defeat 357,096 |
| Story choice entry | 339,426 | |
| Traps, 13 actors | 337,162 / 357,620 | cold rotation stall 4,961,118 |
| Equipment replay AA26, 13 actors | 355,148 | 2026-11-14 |
| Monster KO, 13 actors | 318,768 (13 KO) | dissolve 262,086; KO->revival 296,802 |
| 13 monster bodies, Chapter I families | 346,342 avg / 460,906 peak | six bodies 306,953 / 420,478; only frames 1-9 exceed 360k, median from frame 10: 340,396 |
| Management lab (`management/`) | 270,258 cached peak | full rebuild 657,250; 18,637-byte program |

## Checks

```sh
make -C games/fft auto-battle-check events-check management-check
make -C games/fft/campaign test map-test status-frames-test shop-review
make -C games/fft/campaign rumor-rules-test proposition-rules-test proposition-rewards-test
make -C games/fft/campaign campaign-guests-check campaign-objectives-check story-choices-check
make -C games/fft/campaign campaign-traps-check campaign-breeding-check campaign-eggs-check
make -C games/fft/campaign campaign-monster-formation-check campaign-monster-ko-check campaign-monster-body-check
make -C games/fft/campaign chapter1-monster-battle-check shared-font-check
```

`chapter1-monster-battle-check` (from CHAPTER1_MONSTER_BATTLE, history): Sweegy (MAP074,
ENTD180: Delita, Algus, 2 Goblins, Black Goblin, 2 Bombs, Red Panther + 5 saved party =
13 actors), full `game_update`, nothing injected: ordinary 3/3 14,697 frames, 43
actions / 16 monster actions, victory; second seed 15,257 / 43 / 15 victory; outmatched
1/12 12,041 / 28 / 15 defeat. Native carrier `check_monster_boot.c` 45 checks, C024ACA4.
Fixed then: `fixed_units` seeds statuses (Bomb's innate Float); rewards settle at every
persistent-party battle, not only Gariland. `shared-font-check`: 6,602 assertions, 37
screens, `EBD63473` PC = 68000. Town-portrait acceptance: `accept_town_portraits.py`
(38 screens); Bar reader A: 33 screens reviewed (the 2,549-byte War article =
68 lines, 10 pages; its one-shot proof `check_bar_a.py` retired 2026-12-15).

## Open problems and next

- Monster body banks belong in the core package (packaging step not done); the first
  9 frames of a 13-body board exceed 360k.
- Fields have no ripped random formations; later rumors/propositions are content to bind
  to the flags their source events write (never the 33/34/35 fixture flags).
- Face-to-face split: shipped at Orbonne's gate, Gariland (before the battle) and Igros (01C, in the scene player).
- Shop fitting bench has no full unit plate (no room without covering the approved room).
- Letter-by-letter name entry needs a name per slot in Save (a new FSV).
- The installed 16 KiB free-RAM / peak certification remains open.

## Live docs of this domain

Every live doc is linked where its subject appears above. [MANAGEMENT](../MANAGEMENT.md)
is only for the `management/` lab and its dialogue-capacity study (2,230 entries, 3,573
pages, longest portrait page 103 characters). The live docs' build sizes (ABI, zone,
shards, package keys, transport bytes) are per-delivery snapshots: do not quote them.

## History

- [TOWN_SERVICES_REVIEW](../history/campaign/TOWN_SERVICES_REVIEW.md): portrait/Bar
  proposals and the five contrast treatments; decisions C/D/C/D and reader A applied.
- [SHARED_FONT](../history/campaign/SHARED_FONT.md): shared white font review, accepted 2026-10-24.
- [CHAPTER1_MONSTER_BATTLE](../history/campaign/CHAPTER1_MONSTER_BATTLE.md): first monster battle replay (2026-11-12).
- [UNIT_CARD](../history/campaign/UNIT_CARD.md): unit card factoring and deployment-wedge reviews (2026-10-23).
- [EVENTS](../history/EVENTS.md): banner and loot animation delivery (2026-10-17).
