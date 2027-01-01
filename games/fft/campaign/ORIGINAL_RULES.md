# The original's rules, read against the decompilation (2027-01-01)

Every battle, AI and progression rule of the core was compared with `sources/fft_decomp` (the
user, 2026-12-31: "realigne tout ce genre de règles sur l'original"). This file lists what was
wrong and is now the source's, then what still differs. **Where a dated `CORE_*` document says
otherwise, this one is right.** Riding a chocobo is the one gap the user wants.

## Damage, hit and support

- A support innate to the job counts like an equipped one everywhere (`unit_support`): a Monk's
  Martial Arts, Maintenance, Attack/Defense UP, Short Charge, Concentrate.
- Signs: Serpentarius is neutral for everything; opposite signs with a monster on either side are
  "bad", not best or worst. Steal Heart works on a monster whatever its sex.
- The exact diagonal is the side, never the back.
- Steals count Martial Arts whatever the hands hold; stat and equipment breaks bare-handed only.
  A break strikes once a hand with Two Swords; nothing left to break: the second is a blow.
- Holy Sword and the other sword skills add their status 24 times in 100 after a hit.
- A bow or a crossbow loses a quarter of its accuracy in a storm (not a Charge).
- A weapon's spell is never reflected. A drain on an Undead gives the HP to it and takes the
  user's; a healing weapon hurts it.
- Jump can be caught (Blade Grasp) and answered. Golem takes a monster's blow and a Jump too.
- Blade Grasp, Arrow Guard, Weapon Guard, MP Switch and Finger Guard answer once an action.
- Two levels of water or more: no action, reaction or guard, unless the unit floats, rides, moves
  in or on water, or is a Frog or a Chicken (`unit_deep`).

## Statuses and turns

- Poison hurts and Regen heals when the unit's turn **ends**; a Death Sentence falls and Brave
  rises (Chicken) as it opens. Poison's damage wakes a sleeper.
- A jumper's clock runs in the air, up to 99. A Chicken or a pushed unit loses its Charge; a
  spell being cast survives a push. Ramza and immortal units are never pushed, nor is anyone into
  water or onto a slope of 3.
- Silence and MP follow the command the ability is used **from**, the Secondary's included.
- Guests and immortal units leave neither crystal nor chest: they stay knocked out.
- Losing an item takes its statuses and elements with it.

## Moving

- Water keeps the cost measured on the original (1 in, 2 from water to water, never with the last
  point: `RE_NOTES.md`). Trees and rocks are crossed by Fly alone, some monsters never enter
  water, depth is the layer's own. A KO'd unit or a jumper in the air blocks nobody. Teleport 2
  never fails.
- A very steep tile is crossed, never stopped on (`movement_steep`).
- Jump and a Charge may be aimed at an empty tile: the blow falls on whoever is there then, or misses.

## Units of a story battle (`tools/unit_draws.py`, `unit_extra.inc`)

Five bytes a unit, from its ENTD record, behind `UNIT_REWARDS`: immortal, at the party's level
(that is every wild monster, hence a much harder Sweegy), its orders (the unit it looks for,
strikes first), its fixed support and movement; then the lists its secondary command, reaction,
support and movement are drawn from, with the source's odds. A third candidate for a piece of
gear, and the levels of the enemies an event removes (the gil count them), follow.

A record's own primary set (Wiegraf) is known whole.

## AI (`ai_profile.inc`, `ai_peril.inc`, `ai_evaluation.inc`, `area_ai.inc`)

- Each unit's worth, and what each status adds or removes, are the source's tables. A buff goes
  to who is hurt or in danger, a healer walks towards the ally in need, a Secondary is used.
- An area spell keeps its target when it moves. Breaks and steals are worth 51 an item.
- A unit with orders looks for its target first.
- **It remembers** (`ai_keep.inc`): a trap once sprung is avoided, a spell or a Charge under way is
  kept while it still has someone to hit, a fallen unit is raised before its counter ends.
- **Auto-battle's four orders**: Fight for life, Protect allies, Save fading life, Run like a rabbit
  (`../AUTO_BATTLE.md`). `campaign/check_ai_rules.c` holds all of this.

## Progression

- **Crystal** (`crystal.inc`): full HP and MP, **or** what the dead unit knew, each ability with
  its own learn rate, kept for good at the victory. Only the jobs the taker has unlocked; people
  only; the AI always heals itself.
- A member lost as a crystal leaves his gear to the party; as a chest, or gone over Brave or
  Faith, nothing. A spoil beyond 99 owned becomes a quarter of its price.
- **Growth** is the job's at each level: raw statistics are fixed before a job change
  (`manage.c raw_keep`), no longer grown anew from the job held.
- Delita and Algus keep their own base job, name and picture. **They leave** with the event that
  takes them, their gear back in the bag: Algus at flag 20, Delita at 23 (`guests_leave`).
- The Soldier Office renames **monsters only**. The fitting room lists the people who are there,
  guests too, and proposes weapon (WP), shield (evasion), head then body (HP).

## Random battles (`field_battle.inc`, `tools/story_encounter.py`, `TOWN_SERVICES.md`)

- Five fields, by the disc's own table: Mandalia, Sweegy, Fovoham, Zeklaus, Lenalia. Once the shops
  reach the stock level of the source's tier (Lenalia won, for most roads), a road has a second
  group, one battle in three, with people among the monsters.
- Those people are made at the party's level: in each slot one of the items of the highest required
  level their job may hold (`field_gear`), their second command, reaction, support and movement drawn.
- **Weather**: a random battle starts from what the last event or battle left and moves by one draw of the
  season's ten (`calendar_weather`, the save's `SAVE_RAW_WEATHER`). Dry, the picture draws no rain,
  storm nor snow. Night stays the picture's own draw (one battle in four, the user's).

`campaign/check_road_battle.py` draws each group 200 times and eight dates against the disc.

## Still different

| What | Why |
|---|---|
| Riding a chocobo | wanted |
| The rules of 127 techniques, later chapters' monsters, bosses and uniques | none is fought in Chapter I; listed by skill `fft-abilities` |
| Horizontal jumps of up to half the Jump, three tiles at most | `CORE_LONG_JUMPS.md` |
| Upper floors (Zeakden's bridge, one tile of the Thieves' Fort), a Jump onto one | one layer a tile there |
| Fly goes straight, not round a blocked tile | no landing differs on Chapter I's fields (counted 2027-01-01) |
