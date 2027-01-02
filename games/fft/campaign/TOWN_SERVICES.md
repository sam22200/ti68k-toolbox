# A town's services and a field's encounters

## Current services (2026-11-23)

Propositions are an actual mode of management, reached from the Bar when source
Chapter II event075 is bound/completed; accepted picker A, source prose,
dispatch/away/day/recall/saved report/one-shot collect are integrated.
Poaching now feeds separate cap255 `Save.poach`, retained by real battle exit.
The Fur room uses the shared Shop Buy/Sell/detail UI at half source prices,
with atomic funds/bag/stock changes. Access requires source III event0CB,
Dorter9/Warjilis12/Zarghidas14 and an equipped/innate Secret Hunt unit.
The Chapter I pilot intentionally binds neither later service event.

FSV9/4684 migrates FSV2..8, preserving previous offsets and slots. Core owns
ffpr/FPR1, ffpe/FPE1, ffpt/FPT1; chapter owns8-byte ffsv/FSV1 event bindings.
Current proofs/private matching groups are under `x/town-complete/`, detailed
in [history/campaign/HANDOVER.md](../history/campaign/HANDOVER.md). Installed groups are preserved; no current
installed-RAM or16KiB claim. The2026-11-22/20 notes below are historical.

Current follow-up2026-11-22: [playable pilot Bar](BAR_SERVICE.md).
The user selected C/D/C/D for source faces114/115/116/117. The active FSK4
bank and extractor now use the correct Shop/Office/Fur portraits; the Bar
uses its selected owner and the shared campaign continuation cue,
with no numeric counter. The Bar's stored room is in WLDBK, outside MENU TIMs.
Town -> Bar -> source rumor list -> grey reader is now implemented for source
IDs0..2 at progress1, with town masks, original titles, pages/back and FSV8 profile
effects. All six Chapter I rumor conditions now have source-checked event bindings
and actual input/scroll/reentry proof; the pilot still ships only its original
three. Propositions and separate Fur stock remain; later chapter quests are separate.
Installed groups are preserved and need a matching release rebuild. The original
Shop/Office implementation and earlier measurements below are retained.

2026-11-20. The world map's locations do something when Ramza stands on them
and no story battle is pending: a town or a castle opens its **Shop** and its
**Soldier Office**, a field rolls one of its **random formations**. Everything
lives in `worldmap.c` (fftmap), which had the room the battle resident does
not, and reads one new bank, `ffsh` (`tools/shop_assets.py`, FSH3 since
2026-12-06, 1,956 bytes, core group; layout in `shop_stock.h`).

## Source behavior

OBSERVED on the disc, `battle.py` `ITEMS` (12 bytes an item):

- the **price** is a little-endian u16 at offset 8. The bank stores it
  big-endian like every other record we ship. Checked against the Shop Guide:
  Potion 50, Dagger 100, Broad Sword 200, Bow Gun 400, Phoenix Down 300.
- the **stock tier** is the byte at offset 10: 0 never sold, 20 the rare items
  no shop carries, 1..16 the tiers the story opens one after another. 198 items
  are sold at some point; 49 by tier 4, which is as far as Chapter I goes.
- the item's **category** is the byte at offset 5 (1 dagger, 3 sword, 19
  shield, 34 basic item, and so on), and it matches the guide's families
  exactly.

OBSERVED in `world_assets.py` `DOTS`: a location record's flag byte is the kind
of place, **0 a castle, 1 a town, 2 a battle site**. Only the first two have
services; only the third rolls encounters, and the tool refuses a table that
disagrees.

OBSERVED in `battle.py` `gen()` (`GEN_BASE`/`GEN_VAR`): the out-of-battle unit
generator's rows. Row 0 (man) and row 1 (woman) hold the five raw-stat seeds,
their five variances, and the equipment a recruit arrives with: Leather Hat,
Clothes, and a Broad Sword for a man, a Dagger for a woman. `breeding.h`
already runs that generator for monster row 3; the Soldier Office reuses it
unchanged, same draw order, so a recruit and a hatchling come from one routine.

OBSERVED in `WORLD/WORLD.BIN` (2026-12-06, the decompilation's
`world_shop_build_item_list`): **which town sells what is a table of the
source's**, `g_world_shop_item_availability` at 0x8018d844, one big-endian
u16 an item. Location ids 0..14 are the towns and double as shop ids: an item
(id < 0xFE) is on sale in town `t` when its mask holds `0x8000 >> t` and its
stock tier is no higher than story variable **0x6f**. The bank carries the
table verbatim; it replaced the Shop Guide's per-type category lists, which
agreed with it on every town up to tier 3 and differed at tier 4 only, where
the guide sold a Healing Staff the disc sells nowhere. Items of tier 20 have
masks too but are never sold: 0x6f stops at 16.

OBSERVED in `EVENT/TEST.EVT` (`chapter_census.py`): the story writes 0x6f --
1 at event 0x00C (the end of Gariland), 2 at 0x01D, 3 at 0x02B, 4 at 0x043 in
Chapter I. The map opens only after 0x00C, so tier 1 is open whenever it runs;
tier 2 opens with the citadel of Igros (0x01D, story flag 7, 2026-12-26), 3 with the room
under the cellar (0x02B, flag 14), 4 with Lenalia Plateau (0x043, flag 22) (`TIER_FLAG`, 2026-12-31).

INTERPRETATION (Final Fantasy Wiki, *Warriors' Guild*): a recruit costs 1,500
gil, 100 less for a woman: 1,000 and what the recruit wears.

## What the runtime does

Superseded for the screens: the store is Buy / Sell / Fitting room / Leave store with six
category tabs (F1/F5), and the office is Male fighter / Female fighter / Change name, then
Hire / Quit / Check status ([SHOP_SCENE.md](SHOP_SCENE.md), `worldmap.c`); the stock rule,
buying by quantity, selling at half and the hired unit's generation below still hold; kept
as the 2026-11-20 record.

A town's ENTER opens **Shop / Soldier Office / Leave**.

**Shop.** One page, seven rows, LEFT/RIGHT switching buy and sell. An item is
on sale by the source's rule above. The stock level stands for 0x6f: the
highest tier whose story flag (the bank's `tierflag`, 0 from the start, 255 no
battle of this build) is set, read once when the bank is bound -- flags only
change in battle -- by `shop_stock_level()`, which management's propositions
share. Before the citadel every town sells its tier 1 (ten items at Gariland, ten others at Igros), after it tier 2 too.

**Buying is the source's three steps** (`world_shop_run_item_purchase_quantity_menu`,
`world_menu_number_entry_thread`): ENTER picks the item, a *Quantity* window
asks how many, then Yes / No over the total. The count runs from 1 to
**min(gil / price, 99 - held)**, where *held* counts the bag **and what the
party wears**; at 99 held the shop says so, and with no gil for one it says
that. The count is set one decimal digit at a time, zero-padded to the limit's
digits as the source draws it: LEFT/RIGHT pick the digit (inverted), UP/DOWN
step it, clamped. The last count is kept when it still fits. No goes back to
the list, SHIFT/ESC one step back. Selling back returns **half** the price, as
FFT does, one at a time, and the row leaves the list with its last copy. Both
write `save.money` and `save.inv`, which the battle already reads.

**Soldier Office.** Four rows: Squire or Chemist, man or woman. Hiring spends
the price and appends a level-1 unit generated by the source generator --
Brave and Faith 40..71, raw stats from the row's seeds and variances, an unused
generic name, a zodiac sign from a drawn birthday -- equipped as the source
equips it. The party stops at 16.

**A field.** One of the location's three formations, drawn from the same
durable world stream that drives breeding. Those doors are authored, like
`world_assets.py`'s `STORY` list; a field without one answers "Not ripped yet".
**Mandalia Plains has the source's own random battles since 2026-12-26** (below): they are met on
the way, and standing on the place starts nothing.

**What the source does there** (`wldcore_map_roll_random_encounter`, `wldcore_map_step_route_travel`; read
2026-12-26, for the build of Mandalia's). At each end of a road, after the place's events: 19 places x 3 roads
(WLDCORE.BIN 0x2fa40, 24 bytes a row: road, squad, four tiers of threshold / chance / mask, 8 ENTD, map, variable).
The tier is the first whose threshold reaches variable 0x6f (the shops' stock level); then `chance >= rand 0..99`,
then one formation drawn among the mask's bits, the high bit being the first ENTD. Mandalia is map 85, 30 % on
every road; **while the stock level is 1 to 3, one formation a road**:

| Road | ENTD | Enemies (always there + one chance in two each) |
|---|---|---|
| 1, to Igros Castle | 0x9D | Goblin, Red Panther + 3 Goblins, 3 Red Panthers, 2 Chocobos |
| 2, to Thieves Fort | 0xA1 | Goblin + 2 Goblins, 5 Chocobos, 3 Red Panthers (one of the Chocobos on the other flag, 0x40) |
| 3, to Magic City Gariland | 0xA5 | Goblin + 2 Goblins, 3 Chocobos, 3 Red Panthers |

A presence flag of 0x40 alone is left out half the time, 0x80 is always there (`battle_unit_load_entd_units`), and
the source stops at the party's squad + 7 enemies. Level 254: the party's.

**Built for Mandalia (2026-12-26)**, the three roads above. `encounters.json` `"fields"` names the field, its map and
its roads; `story_encounter.py` reads the formations from the disc into one route (band 11, prefix `e`, on the shipped
map's banks), `shop_assets.py` puts the rolls after the stock (`FSH_ROLL`: place, road, chance, door).
`worldmap.c road_encounter` rolls at each road's end, after the story's own door; the session is saved, the effect
plays, then `fftdep` and `fftbat` run the door. `field_battle.inc field_draw` (MOD_SCENARIO, the
cold load: in PARTY it cost every battle ~500 bytes of zone) draws who is there and the levels: the party's highest, less an eighth, plus 0 to an eighth. What follows from the source:

- **the number of enemies does not depend on how many units the player deploys**, only on the draws (1 or 2 always
  there; at most 5, 6 and 6 by road: the formation's size and the core's units);
- **guests never come** (Delita, Algus): the source's deployment refuses the roster's slots from 16 up;
- the deployment cannot be left, and there are no trophies: the gil is 100 x the levels of the enemies that were
  there. One left out by its draw has level 0 and pays nothing.

**Every field of Chapter I, and the later groups (2027-01-01).** The roads come from `encounters.json`, the
rest from the disc: Fovoham (roads 5, 6; band 15, prefix `3`, two views), Zeklaus (10; band 23, prefix `0`), Lenalia
(4, 5; band 24, prefix `w`). A road's second group has the first's door + 10; `FSH_ROLL`'s fourth byte is
the stock level from which it is met one time in three (0: none):

| Field | Doors | Second group from stock level |
|---|---|---|
| Mandalia | 1101, 1102, 1103 | 1111 and 1113 from 4 |
| Sweegy | 1301, 1302 | 1312 from 4 |
| Fovoham | 1501, 1502 | 1511 from 5 |
| Zeklaus | 2301 | 2311 from 1 |
| Lenalia | 2401, 2402 | 2411 and 2412 from 5 |

Seven tiles at most (`FIELD_MAX`). People among the monsters, their gear, the weather: `ORIGINAL_RULES.md`.

**Sweegy Woods (2026-12-26)**: map 74, 30 % on its two roads (the disc has no third): 11, to Dorter, ENTD 0x19, door 1301;
12, to Gariland, ENTD 0x1D, door 1302. Same code, band 13, prefix `x`.

Check: `check_road_battle.py` (20 s: 200 draws a door, presence, levels, gear, the gil, the weather by season), `make map-test` (the chance), and
`tools/ti3ds/test/check_audio.py --story` plays one on the calculator.

**The encounter's effect on the map** (`wldcore_menu_step_event_transition_level`, mode 0, sound 0x6C): the music fades,
the whole picture turns by 2 degrees, shrinks and drifts by a pixel a frame towards a random corner, over its own trail, an
update every 3 frames (16 updates); it comes back turning the other way at twice the pace, flashes to half white, then goes white.
The TI's (`encounter_fx.inc`): computed, no picture stored (about 1.7 KB of the package), turning either way at random, 28 steps of 2 frames, about 2 s. The turning picture is 70 % of the screen, the user's choice
(2026-12-26, against the whole screen and a circle). It borrows the map's memory: the map's caches are freed first, and
without room for it the battle simply starts. It is drawn into the party's place on the map (the user, 2027-01-01), where
the source keeps a fixed point of the screen and drifts to a corner; on the way back it comes out of the same place.

A story battle (mode 1, sound 0x6D) plays the way in alone, then darkens: screen `SC_STORY`, the same code, 16 steps and the
black, about 1.3 s. Every battle door, and the scene before Zeakden (event 04E); the other scenes fade (mode 2).

## Cost

Superseded for the Shop: the steady shop frame is 77,682 cycles since the screen is
composed once into an off-screen page ([SHOP_SCENE.md](SHOP_SCENE.md)); kept as the
2026-11-20 record.

Measured with `ti-cycles` on the TI binary, steady frames, 360k budget:

| screen | cycles a frame |
| --- | --- |
| map, idle | 198,436 |
| town menu | 149,136 |
| Soldier Office | 242,054 |
| Shop | 306,638 |

Two things were needed to get there. Walking the 256 item ids every frame to
build the list cost **1,276,832 cycles a frame**, three and a half times the
budget; the list is now a 256-bit set rebuilt once per trade or page switch,
and walked by skipping empty bytes. Framing the screen with two full-screen
fills (`panel(0,0,160,100)`) cost about 130k more for nothing, since the
cleared screen is already the panel's inside: the border is four thin
rectangles.

## Checks

- `make map-test`: every town's stock at every value of 0x6f against the
  source's rule and the disc's counts, Gariland's stock and prices, buying by
  quantity (its bounds, digits, Yes / No, the kept count), with and without the
  gil, selling back at half, the Soldier Office's prices, a refused hire, a
  hire and the unit it writes, and a field with nothing ripped.
- `check.py` (`--menus-only`): five new PC/68000 replays -- `town`, `shop`,
  `shop-sell`, `office`, `hire` -- with identical pixels and identical state,
  the recruit included. 28 map/menu replays pass.
- `make packages` / `packages-check`: 43 host checks, 927 C checks.

A TI data variable reports its trailing tag bytes as well as its payload, so a
bank's size check must be "fits", not "matches": the first 68000 run bound no
shop at all because `ffsh` reported 1,474 bytes for 1,468.
