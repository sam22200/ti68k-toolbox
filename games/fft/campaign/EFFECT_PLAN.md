# Combat effects to rip, by priority (plan V3, 2026-12-14)

**30 nominal effects first, then 20 secondary, then 20 optional if the archive
allows** (user, 2026-12-14). This replaces the flat "75 effects" of the user's
plan V2 (*Plan de ripping : 75 effets de combat*, 2026-11-30, a PDF kept
outside git). V2's rules still hold: no Geomancer, no summons, and spectacle
over minimal variants. V3 changes two things:

- **Monsters move up.** In Chapter I's random battles, 151 of the 156 units are
  monsters (97 %, `tools/chapter_audit.py` on the disc, first-tier formations of
  the five routes). Their techniques are what the player sees most often, while
  V2 gave them 9 of its 75 slots, mostly late bosses.
- **Draw Out leaves the plan** (Murasame, Kikuichimoji). Chapter I's only Sword
  Spirit user is one story unit, so Sword Spirit falls to the optional tier.

**Target: 48 more effects, the nominal and the secondary tiers** (user, 2027-01-01). The
optional tier waits: it fits the tightest pack only without the optional characters, or with
fewer random fields. Nominal first; count again after the first monster techniques.

A tier counts **assets to rip**, not abilities. One asset serves every ability
that the factoring table below maps onto it. The 16 effects already shipped
(`effects.json`) are tier 0 and are not counted in any tier.

## Budget

The rate planned was 6 KB an effect; the 15 shipped with their own bank average 3,613 bytes, and the
47 are earmarked at that in every pack (169,811 bytes, `BUDGET_LEDGER.md`). Chapter I's margin
is 474,736 bytes (ledger, 2027-01-01), which holds all three tiers before new random fields;
the other packs: [CHAPTER_WEIGHTS.md](CHAPTER_WEIGHTS.md).

| Tier | Assets | At 6 KB | Fits Chapter I |
|---|---:|---:|---|
| nominal | 30 | 180,000 | yes |
| secondary | 20 | 120,000 | yes |
| optional | 20 | 120,000 | nearly all: about 65 of the 68 left, with 100 KB kept for the core and the five random fields |

Many monster techniques are short hits (claw, bite, beak), and they should come
in under the 6 KB rate. Measure each one when it is ripped (`effect-to-ti.md`
§0a) and carry the measured size here.

## Tier 0: shipped (30)

Holy Sword ×5 (Stasis Sword, Split Punch, Crush Punch, Lightning Stab, Holy
Explosion), Mighty Sword ×4 (Shellbust Stab, Blastar Punch, Hellcry Punch,
Icewolf Bite), Dark Sword, Night Sword, Fire 2 (also plays Fire, since 2026-12-27),
Flare, Haste (Haste 2 has no index row yet), Holy, Meteor, Cure 2 (also plays Cure;
3,965 bytes) and Potion (also plays every consumable but Phoenix Down; 1,588 bytes), both
2026-12-27 at the user's request, ahead of the end-of-chapter freeze. Choco Attack (2,722 bytes),
Choco Ball (4,880 bytes) and Choco Meteor (5,390 bytes), 2027-01-01: the monsters' techniques started, one by one, six versions each (the user's order).
Thunder Soul (5,174 bytes, also Aqua, Ice and Wind Soul and Throw Spirit), 2027-01-02.
Goblin Punch (2,570 bytes, also Tackle, the Squire's Dash, Turn Punch, Eye Gouge and Look of Fright), 2027-01-02.
Tentacle (3,919 bytes, also Bite, Knife Hand, Morbol's Tentacle and Tail Swing), 2027-01-02.
Scratch Up (883 bytes, the streaks alone, also Scratch and Poison Nail), 2027-01-02.
Small Bomb (4,186 bytes, bombs and explosions alone, also the Grenade's and the Explosive's), 2027-01-02.
Self Destruct (6,205 bytes: fireball, flames and embers, one explosion on the caster), 2027-01-02.
Black Ink (3,078 bytes, the small clear cloud, a jet along the line of two tiles), 2027-01-02.
Feather Bomb (1,647 bytes, the spinning feather and its burst), 2027-01-02.
Esuna (3,839 bytes, the columns of light alone, turning round the body), 2027-01-02: the heroes' effects started.

## Tier 1: nominal (8 left of 30)

The "Ch I units" column counts how many Chapter I units carry the technique
(story battles + random battles, from the disc). It counts carriers, not
measured casts.

| # | Asset (effect file) | Also plays | Ch I units | Why |
|---:|---|---|---:|---|
| 1 | Choco Attack (E316) | | 40 | **shipped 2027-01-01**; chocobos, the commonest monster |
| 2 | Choco Ball (E317) | | 17 | **shipped 2027-01-01**; black chocobos |
| 3 | Choco Meteor (E318) | | 17 | **shipped 2027-01-01**; red chocobos |
| 4 | Tackle (E321) | | 34 | **shipped 2027-01-02, played by Goblin Punch**; goblins |
| 5 | Goblin Punch (E322) | Tackle, Dash, Turn Punch, Eye Gouge | 34 | **shipped 2027-01-02**; goblins |
| 6 | Eye Gouge (E324) | | 17 | **shipped 2027-01-02, played by Goblin Punch**; goblins |
| 7 | Scratch (E331) | | 20 | **shipped 2027-01-02, played by Scratch Up** (the user, although its own film is a burst); red panthers |
| 8 | Poison Nail (E334) | | 20 | **shipped 2027-01-02, played by Scratch Up** (the user); red panthers |
| 9 | Bite (E326) | | 13 | **shipped 2027-01-02, played by Tentacle**; bombs |
| 10 | Small Bomb (E327) | the Grenade's and the Explosive's (E237, E238) | 13 | **shipped 2027-01-02**; bombs |
| 11 | Self Destruct (E328) | | 13 | **shipped 2027-01-02**; bombs |
| 12 | Tentacle (E336) | Bite, Knife Hand, Morbol's Tentacle, Tail Swing | 16 | **shipped 2027-01-02**; squids |
| 13 | Black Ink (E337) | | 16 | **shipped 2027-01-02**; squids |
| 14 | Knife Hand (E341) | | 14 | **shipped 2027-01-02, played by Tentacle**; skeletons |
| 15 | Thunder Soul (E342) | Aqua, Ice, Wind Soul, Throw Spirit | 14 | **shipped 2027-01-02**; skeletons |
| 16 | Scratch Up (E356) | Scratch, Poison Nail | 13 | **shipped 2027-01-02**; birds |
| 17 | Feather Bomb (E359) | | 11 | **shipped 2027-01-02**; birds |
| 18 | Look of Fright (E353) | | 8 | **shipped 2027-01-02, played by Goblin Punch**; floating eyes |
| 19 | Potion (E260) | every consumable except Phoenix Down | 5 | **shipped 2026-12-27**, nothing left to point at it |
| 20 | Raise (E5) | Raise 2, Phoenix Down, Revive, Reraise | 12 | KO recovery, every battle |
| 21 | Cure 2 (E2) | Cure, Cure 3-4, Regen, Heal, Wish, Choco Cure | 98 | **shipped 2026-12-27** with Cure; the others are index rows only |
| 22 | Esuna (E14) | proposed: Choco Esuna (Remedy keeps Potion, the user, 2026-12-27) | 31 | **shipped 2027-01-02**; statuses |
| 23 | Ice 2 (E25) | Ice | 7 | Black Mages, chapters I-II |
| 24 | Bolt 2 (E21) | Bolt | 7 | Black Mages, chapters I-II |
| 25 | Protect (E9) | Protect 2, Wall with Shell | 2 | standard buff |
| 26 | Shell (E11) | Shell 2, Wall with Protect | 2 | standard buff |
| 27 | Accumulate (procedural) | Yell, Cheer Up, Scream, Gather Power | 57 | Squire/Guts sets; Accumulate has no effect file on the disc, so the plan uses Yell's (E157) |
| 28 | Dash (E154) | Wing Attack (same file) | 61 | **shipped 2027-01-02, played by Goblin Punch**, Wing Attack not decided; Squire/Guts sets and floating eyes |
| 29 | Steal (E103-E110) | every Steal and Gil Taking | 9 | Thieves |
| 30 | Chakra (E101) | | 5 | Monks, a player favourite |

## Monsters: what is shared, and which pack carries it (proposal, 2027-01-01)

Asked by the user: do not rip twins, and keep a chapter's own techniques out of the core. The
groupings below wait for their word (review pictures 402 to 408); until then the rows above hold.

**Who meets what.** `tools/monster_census.py` counts, per pack, the carriers in the story battles
and in every formation of the pack's fields (after `tools/chapter_census.py`; the fields are
`CHAPTER_WEIGHTS.md`'s proposal). Two surprises: the first chapter's monsters do not leave, they
come back in the random battles of all five packs (Goblin 22 / 35 / 7 / 2 / 17 units in I / II /
III / IV-A / IV-B); and some techniques have no carrier anywhere (the pigs', Circle, Level Blast...).

**Where a bank goes.** The archive holds the core and one pack, so a bank costs a chapter that
uses it the same in either; in the core it also costs the chapters that do not. Core: met in four
packs or more, IV-A (the tightest) among them. Otherwise: in the packs that meet it.

| Asset | Also plays | Met in | Goes in |
|---|---|---|---|
| Choco Attack (E316), shipped | Beak | all | core |
| Choco Ball (E317), shipped | | all (I: one unit) | core |
| Goblin Punch (E322), shipped | Tackle and the Squire's Dash (the user, 2027-01-02), Turn Punch, Eye Gouge, Look of Fright; proposed: Look of Devil, Cat Kick, Wing Attack, Dash (dragon), Stab Up, Triple Attack | all | core |
| Scratch Up (E356), shipped | Scratch, Poison Nail (the user, 2027-01-02) | all | core |
| Tentacle (E336), shipped | Morbol's Tentacle, Knife Hand, Tail Swing, Bite; Sudden Cry once its rule exists (formula 0x31, Chapter IV) | all | core |
| Poison Nail (E334) | Lick | all | core |
| Thunder Soul (E342), shipped | Aqua, Ice, Wind Soul, Throw Spirit (the user, 2027-01-02: Thunder alone covers them) | all | core |
| Drain Touch (E349), look chosen 2027-01-02, wired with its rule (formula 0x4d, Chapter II) | proposed: Sleep, Grease, Zombie Touch | II to IV-B | core |
| Small Bomb (E327), shipped | the Grenade's and the Explosive's Small Bomb; proposed: Shine Lover | all | core |
| Self Destruct (E328), shipped | proposed: Shake Off, Spark, Flame Attack | all | core |
| Feather Bomb (E359), shipped | | all | core |
| Black Ink (E337), shipped | the dragons' breath: Ice, Fire, Thunder Bracelet (the user, 2027-01-02), wired with their rule (formula 0x4e, Chapter III); proposed: Triple Bracelet, Blow Fire, Bad Bracelet | all | core |
| Odd Soundwave (E338) | Mind Blast | I to IV-A | core |
| Choco Meteor (E318), shipped | | II (Zirekile, Bariaus Hill), III (Grog Hill too), IV-A (23 units), IV-B: the red chocobo | core |
| Leaf Dance (E366) | Protect, Clam, Magic Spirit, Spirit of Life | III, IV-A | III, IV-A |
| the heroes' | Choco Cure on Cure 2, Choco Esuna on Esuna, Gather Power on Accumulate, Giga Flare on Flare, Triple Flame on Fire 2, Triple Thunder on Bolt 2 | | core |
| optional | Blaster, Death Sentence, Wave Around, Hurricane, Ulmaguest | IV only | IV |

Sixteen banks left for the monsters instead of the 22 rows of tiers 1 and 2, and some sixty
techniques covered instead of thirty.

**The cap (user, 2027-01-01): 15 banks for the monsters**, so 33 of the 48 for the heroes (tiers 1
and 2 as first written gave the monsters 23). A recruited monster is rare and does not count, in the
census or in any choice. The fifteen: Choco Attack, Choco Ball, Choco Meteor, Tackle, Goblin Punch,
Scratch Up, Tentacle, Thunder Soul, Drain Touch, Small Bomb, Self Destruct, Look of Fright, Feather Bomb
(the user's), Black Ink, Fire Bracelet. Tackle and Look of Fright play Goblin Punch's bank and the
Bracelets Black Ink's (the user, 2027-01-02), so three of the fifteen places are free. Left out unless room is found at the end: Poison Nail (plays
Scratch Up), Odd Soundwave, Leaf Dance, and the optional row.

**What a recruited monster does**: one brought into a pack without its bank plays its gesture and
its result, with no effect. Before the first pack bank ships, `fx_baked_has` must answer no when the bank
is not installed (today the map would dim for two frames and nothing would play), with a check.

## Tier 2: secondary (20)

| # | Asset | Also plays | Why |
|---:|---|---|---|
| 1 | Wave Fist (E97) | | Monk |
| 2 | Earth Slash (E98) | | Monk, played once over the map |
| 3 | Repeating Fist (E96) | | Monk |
| 4 | Fire 4 (E19) | Fire 3 | level 3-4 elementals, V2 |
| 5 | Ice 4 (E27) | Ice 3 | played once over the map, unlike Fire 4/Bolt 4 (effect-to-ti.md §11i) |
| 6 | Bolt 4 (E23) | Bolt 3 | |
| 7 | Slow (E34) | Slow 2 | Time Mage |
| 8 | Stop (E36) | Don't Move | Time Mage |
| 9 | Demi (E45) | Demi 2 | Time Mage |
| 10 | Poison (E28) | | Black Mage, Chapter I |
| 11 | Death (E30) | | Black Mage, Chapter I |
| 12 | Magic Ruin (E204) | Speed, Power, Mind Ruin | Chapter I story |
| 13 | Mbarrier (E222) | | Chapter I story |
| 14 | Deathspell 2 (E175) | | Chapter I story |
| 15 | Odd Soundwave (E338) | Mind Blast | squids (6 random units) |
| 16 | Shake Off (E371) | | 5 random units |
| 17 | Fire Breath | | dragons, later chapters (V2) |
| 18 | Ice Breath | | dragons (V2) |
| 19 | Thunder Breath | | dragons (V2) |
| 20 | Sleep | the Yin-Yang statuses, recoloured | Oracles, chapters II+ |

## Tier 3: optional (20)

Spin Fist, Quick, Reflect, Blood Suck, Bio (Bio 1-3), Quake, Allure, Petrify,
Paralyze, Life Drain, Silence Song, Confusion Song, Blind, Tail Swing (and the
dragon's Dash), Death Sentence, Sword Spirit (Asura and its family, one asset),
Ultima, Dark Holy, Galaxy Stop, Shock!.

## Out of the plan

- **Draw Out** (Murasame, Kikuichimoji): removed (user, 2026-12-14).
- **Geomancer, summons**: excluded, as in V2.
- **Procedural, no asset**:
  - Jump, Throw, Charge and Float (translations, projectiles);
  - Battle Skill's breaks (no effect file on the disc);
  - Throw Stone (no effect file).
- **Factored into another asset** (V2's table, kept):

  | Ability | Played by |
  |---|---|
  | Ether | Potion |
  | Revive, Reraise | Raise |
  | Wish, Choco Cure | Cure 2 |
  | Yell, Scream | Accumulate |
  | Wall | Protect + Shell |
  | Haste 2 | Haste |

  These groupings are rendering choices, not graphics shared in the original.
  Check each one on the PS1 film before relying on it.

## How to keep it current

When an effect ships:

1. Move its row to tier 0.
2. Record its measured bytes.
3. Update the earmark in `budget_ledger.json` (the nominal tier is earmarked).

The Chapter I counts come from `tools/chapter_audit.py` with the effect file
read from `g_battle_effect_ability_ids` (`tools/effect_names.py`).
