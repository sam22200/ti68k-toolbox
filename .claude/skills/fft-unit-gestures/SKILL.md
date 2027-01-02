---
name: fft-unit-gestures
description: The combat gestures of FFT's characters and monsters on the TI - the minimal set the user chose for humans on Ramza (master gestures, static rule, shared pictures), how the monsters' 47 technique gestures were cut from 53 KB to 35 by reusing the closest picture, what is built, how to add a body, cost it, film it before and after, and the traps met. Use when ripping or costing combat poses, when wiring the gesture an ability, a reaction, a status or a weapon plays, when a gesture bank is too big, or when a unit "does nothing" or shows the wrong body while a technique fires.
---

# FFT combat gestures: the minimal set, humans and monsters

The original's human sheets hold about 80 combat animations. The TI keeps a few **master
gestures**; every other animation plays one of them. The user chose them group by group on
Ramza (2026-12-25) and the same table serves every human character.

**State (2026-12-25): built for the attacker and the charging caster**, the pictures ripped for
Ramza alone (his Orbonne and Academy sheets). Every other body plays the same gestures with
pictures it already has (`units.STAND_IN`): adding one is its sheet in `units.GESTURE_SHEETS`.
Not built: the gestures of reactions and statuses (hidden item, Confusion, the parries), the
samurai's raised katana, Spin Fist's turn (it plays F1).

- Pictures: `units.GESTURES`, after DEFEND in each body's block (`GP_SWAY`..`GP_HALF`).
- Which gesture: `gesture_start.inc`, once an action, in `MOD_ACTION`: each ability's kind from
  `action_anims.gesture_table()` (`gesture_kind` in `weapons.h`, 4 bits each), a weapon's own strike
  by its range (4 and more aim, 3 sways). It writes the poses and their ticks into `Work`.
- Clock: `W->body_t`, the monsters' (`monster_body_hold`): the action waits for the theft (20
  ticks) and for the shot (23); the resident `gesture_pose` only reads `Work`.
- Check: `make -C games/fft/campaign campaign-human-gestures-check`; `check_human_gestures.py
  --film DIR --case N [--before]` writes a gesture's pictures, one a tick.

Animation ids are SEQ script index / 2 (`games/fft/tools/action_anims.py` says which action plays
which, from the decompilation). Frames are TYPE1's, front / back.

## The rules

1. **A static animation stays static.** If the original holds one frame, show ONE frame of the
   master; never animate what the original does not. Judge each facing apart (`0x2b` moves from
   the front and is still from the back).
2. **No new picture without a reason.** First look for a picture the game already has.
3. **Same timing as the original's**, whatever pictures are dropped: the result lands when the
   original's does.
4. A new gesture, or a shared picture, is shown to the user next to the original before it ships.
5. **Factor before you cut.** Attacks of one body share whole passages (the user saw it on the
   Pisco Demon and on the Chocobo's wing beat): look for them across the body's gestures, not
   inside one.

## The table

| Original | What it is | On the TI |
|---|---|---|
| `0x03` `0x04` `0x05`, `0x0c` `0x0d` `0x0e` | idle, walk, their haste and slow speeds | the walk, already there |
| `0x02` | standing still (Stop, Petrify, pause) | the walk picture, frozen |
| `0x30` `0x31` `0x23` | short hop, climb | one walk frame, static |
| `0x39` `0x1b` | arm up (item), hands up (healed, Blade Grasp) | **C8**'s arms-up frame, static |
| `0x65` `0x2c` `0x74` `0x73` `0x3c` | Truth, spell release, Yin Yang, Draw Out, Teleport | **C8**, without its lift |
| `0x1c` `0x1d` | level up | **C8** itself, with its lift (`cheer.inc`) |
| `0x1e` `0x1f` `0x75` `0x76` | jump, fall, the Dragoon's Jump up and down | **C8** |
| `0x25` | Confusion | **C8**, looped |
| `0x2b` `0x2a` `0x66` `0x69` | charging, cast start, Heal/Yell/Wish, Chakra/Stigma/Revive | **K4** (`0x2b` from the back: static) |
| `0x6c` `0x56` `0x57` `0x28` | talk, book, instrument, Sing | **K4** (`0x28` itself) |
| `0x18` | dodge | **E2**: the guard picture |
| `0x17` `0x58` `0x59` `0x5a` | Defending, the three parries | **E2**'s guard picture, static |
| `0x5b`..`0x63` | the attacker's recoil when its blow is parried | **E2** |
| `0x40` `0x41` `0x42` `0x77` `0x78` `0x79` `0x4c` | swing, bag and cloth, throw | **F1** (`0x41` itself) |
| `0x3d` `0x3e` `0x3f` | bare hands | **F1** |
| `0x4d` `0x4e` `0x4f` | spear, pole | **F1** |
| `0x53` `0x54` `0x55` | bow, crossbow | **J2** (`0x53`), 2 pictures a facing |
| `0x71` `0x72` | Steal, Steal Heart | **L1** (`0x71`) |
| `0x16` `0x6d` | crouch (Accumulate), Seal and reactions | **L1**'s crouch (`0x16`: static) |
| `0x33` | hidden item found | **L1**'s crouch, then **C8** |
| `0x19` `0x24` `0x1a` `0x34` `0x35` | hurt, kneel, down, death, revive | kept, all five |

**Medium list (perhaps, with fewer frames):** Repeating Fist `0x68` and Spin Fist `0x67`. Both use
the plain punch's pictures only; Spin Fist alternates its last front and back frames every 4
ticks. The same trick on F1's (90 / 139) costs no picture.
**No art of its own:** Dash `0x6a` (built and approved by the user 2027-01-01, `GEST_DASH`): the guard, then a run shoulder first, the body
slid onto the target and back (`dodge_slide`); the raised arms it played before are only ever a fallback.

**Accepted as proposed** ("go avec tes recommandations", 2026-12-25):

| Original | On the TI |
|---|---|
| `0x50` `0x51` `0x52` gun | J2 |
| `0x22` half crouch, `0x20` landing | L1's half-crouch picture (19 / 20) |
| `0x09` `0x0a` `0x0b` in water two deep | the walk picture frozen, cropped by the water as today |
| `0x29` `0x6f` Dance (women only) | not ripped by default: 0.8 KB for the Dancer's one body with 5 pictures |
| `0x32` riding a chocobo | no TI conversion of frames 74..83 yet |

## The pictures

Pixels that differ between the TI versions of two pictures, on Ramza (Delita, Algus and Agrias
agree within a few tens). A body is about 200 pixels.

| Master | Its pictures | Closest one already in the game | Pixels apart |
|---|---|---|---|
| L1 crouch | 21 / 22 | 72 / 73, the kneel | **6 / 0**: the same picture |
| J2 draw | 119 / 168 | 86 / 135, F1's wind-up | 44 / 47 |
| J2 aim | 121 / 170 | 87 / 136, F1 | 54 / 61: loses the bow's arm |
| L1 reach | 47 / 53 | 27 / 29, C8's arm forward | 72 / 69 |
| L1 half crouch | 19 / 20 | none under 111 | keep |
| K4 | 35 36 / 37 38 | none under 90 | keep: the sway (53 / 19 pixels) is the gesture |

| Set | New pictures a body | Ramza | The 36 generic job bodies |
|---|---|---|---|
| Every master complete | 14 | 2.4 KB | 83 KB |
| **With the shared pictures** (accepted) | 8: 35 36 37 38 121 170 19 20 | 1.4 KB | 48 KB |

## Who gets what

A body gets only the gestures its fighter can play (the user, 2026-12-25): Elmdor never jumps
like a Lancer, Wiegraf never casts. Read it from the disc: the job's command, the ENTD row's
second command, the weapons held. Costs with the shared pictures, estimated 2026-12-25:

| Fighters | Gestures | Cost |
|---|---|---|
| A character the player keeps (Ramza, Agrias, Mustadio, Rafa, Malak, Orlandu, Meliadoul, Beowulf, Reis, Cloud): keeps its body in any job | all 8 pictures | 1.2 to 1.4 KB each, 13.2 KB for the ten |
| A named guest or enemy who casts (Delita, Gafgarion, Dycedarg, Zalbag, Elmdor...) | K4 | about 0.7 KB |
| Algus (Heal, crossbow) | K4, J2 | 1.0 KB |
| Balk (gun) | J2 | 0.3 KB |
| Wiegraf, Izlude (sword skills only) | none | 0 |
| The generic job bodies, **their own job only** (shipped 2026-12-31, in the core) | below | in the 38 bodies' 177 KB |
| The generic job bodies, every gesture | all 8 | 51 KB |

Generic bodies by job: K4 for Squire, Chemist, Monk, Priest, Wizard, Time Mage, Summoner,
Mediator, Oracle, Geomancer, Samurai, Calculator and Bard; J2 for Archer, Chemist and Mediator
(gun); L1 for Thief; nothing for Knight, Lancer, Ninja, Dancer (without the Dance) and Mime.
**A raised arm is C8's, everywhere** (the user, 2026-12-25: "pour C on peut tout regrouper sur C8 (qu'on
a déjà en vrai)", repeated 2026-12-31): the throw's 28 / 30 and the armed blow's middle picture 87 / 136
show 31 / 33, the cheer's (`units.ARMED_AS`, `units.FRAMES`); in the blow it is on
screen for one tick. A body without J2 aims with the blow's last picture, never arms up (`STAND_IN`). A mage's (TYPE2) middle picture is its
blow's last one. Before ripping a body, check its pictures against this table AND against one another.
A generic with a second command outside its job (a Knight who steals) then falls back on
pictures every body has: a spell on C8's arms up, a bow on F1, a theft on the kneel.
**Shipped in Chapter I** (Dorter, 2026-12-27): KNIGHT_M (none, 5,169 bytes of LZSA1), ARCHER_M (J2, 5,367),
WIZARD_M (K4, 5,472; its rod drawn on frame 84). The first two wear the disc's palette 2 (`units.PALETTE`), as at Orbonne.

Whole game, that way: about 46 KB (generic 20, played 13, the other named humans 12). Chapter I:
about 25 KB (generic 20; Ramza, Delita, Algus, Wiegraf, Agrias and Gafgarion 5). The Lucavi and
Reis's dragon have sheets of their own: not counted here, not covered by this table.

Sheets without the combat frames (Ovelia as an event actor) share nothing with the pictures above.

## What the original draws besides the body

The SEQ code `0xf2` queues a second sprite. Without it a gesture can look wrong with the right pose:

- `0x73` **Draw Out: the katana held up** (weapon sprites `0x56`, `0x57`). C8's pose alone shows a
  Samurai with empty hands: the blade has to be drawn over it. Not on the TI yet.
- `0x58` `0x59` `0x5a`: the parrying weapon. `0x5b`..`0x5d`, `0x61`..`0x63`: the parried one.
- `0x6d`: the weapon. `0x4c`: the thrown object.

**Every family of weapons draws its own** (2026-12-31, no new pose): `tools/weapons.py` `ROWS`, 14.9 KB in `ffcw`. Fifteen rows: knife;
sword (ninja blade, knight's sword and katana show it too); axe; rod; staff; flail; gun; crossbow; bow; instrument; book; spear; pole;
bag; cloth. F1's weapons follow the original's `WEPn.SEQ` script (swing, thrust, bag); J2's and K4's are one picture held all along, chosen
where the hand of OUR pose is. One way is stored, the calculator mirrors the other. `gesture_start` leaves the row in `W->gest_blow`.
An aimed weapon's shot: `charge_shot` (`fx_charge.inc`), a bow's in an arc. Anchors: `games/fft/campaign/CORE_WEAPONS.md`.

## Adding a character, or checking one

1. `tools/pyenv/bin/python games/fft/tools/action_anims.py --abilities` lists what each ability
   plays (charge hold, cast start, action); `--anim 0x73` the uses of one animation.
2. The look comes first: the poses are made after the user has picked the character's look on its sheet of fifteen
   (`fft-sprites variants PERSON sheet.png`, skill `fft-visual-design`).
3. Check the shared pictures on that body before relying on them:
   `spritestudio.ti_frame(sheet, frame)[0]` of both, count the pixels that differ. More than a
   handful for 21 / 72 means that sheet needs its own.
4. Cost with `spritestudio.set_cost(sheet, frames)`: a picture that mirrors another is free.
   A whole body stays about 5 KB, no shadow, no picture stored twice (skill `fft-assets`, "The
   budget of a human body").
5. An ability id with no row above is a bug: every animation a human ability, weapon, reaction or
   status selects in the original was checked against the table on 2026-12-25.

## The monsters: 47 gestures in 35 KB

A monster's technique plays its own animation; the plain attack and the techniques struck "with
the weapon" play the family's. Bank `ffme`, format and clock: `games/fft/campaign/MONSTER_BODY.md`,
"Each technique's own gesture". Generator: `games/fft/tools/monster_gestures.py`.

The complete bank was 53 KB: 216 new pictures of about 216 bytes (46.6 KB), the rest tables. It
holds the whole game's monsters once, in the core. What was tried, on the same bank:

| Way to cut | Pictures | Bank | Verdict |
|---|---|---|---|
| Merge near-duplicates (up to 25 % of the pixels) | - | under 5 KB saved | too little |
| At most 4 / 3 / 2 new pictures a facing | 188 / 165 / 132 | 47 / 42 / 35 KB | hurts long gestures, spares useless pictures |
| **Best gain per KB over the family** (`thin()`), `WORTH` 10 | 137 | **35 KB** | the user's choice, 2026-12-25; 3 % of the pixels off on average |
| The same, `WORTH` 20 / 30 | 101 / 60 | 27 / 18 KB | 7 % / 14 % off; the panther's Scratch loses its claws |

How `thin()` chooses, for a family:

- a new picture's gain = the share of the body it corrects x the ticks it shows x the root of the
  number of techniques that use the gesture, over what the kept pictures already show in its place;
- the best gain per KB is kept, again and again, until it falls under `WORTH`;
- the body bank's own pictures are candidates for free, and a kept picture serves every gesture of
  the family;
- a facing that moves in the original keeps two pictures at least;
- the replacement is drawn at the same feet, and the waits do not change: the result lands on time.

At 35 KB, 25 gestures of 47 are unchanged and 37 differ by less than 5 %. The furthest: Stab Up
(22 %), the dragon's Dash (17 %), Wave Around (15 %), Cat Kick, Goblin Punch. The same method
applies to a human sheet if the generic bodies cost too much.

### The preparation, and the rule of the sprites (user, 2027-01-01)

**Never double a sprite.** Before giving a monster a gesture for an effect, draw the sheet of
everything its family already ships (body bank and `ffme`) beside the original's frames, and
build the gesture from those. Rip a picture only when none of them does the job, and only that one.

In the original every technique but Blaster and Blood Suck first plays a preparation
(`battle_state_enter_pre_attack_animation`, SEQ `0x2a`; the Chocobo beats its wings), which
the first `ffme` left out. `PREPARE` in `monster_gestures.py` gives it back, family by family,
when the family's effects are ripped. All sixteen from their own frames would cost 12.6 KB.

Done, the Chocobo: raised wing and blow down to the ground, taken from Choco Meteor's gesture, for 790 bytes
in all. Two pictures had to be ripped (`MUST`: frames 93 and 36, the wing at the very bottom):
`thin()` had replaced them by a neighbour 40 to 50 % wrong, and the user saw it. Its double peck was
there already: the attack animation holds two, and a technique plays it whole.

## Showing a gesture to the user

- Compare variants in ONE GIF, side by side: front and back, game speed first, then three times
  slower, with the new pictures and the KB of each under its name. Give the choice on the worst
  gestures, not on the average ones, and include the technique the user asks about.
- In the game: `check_human_gestures.py --film DIR --case N --dir 0|1 [--before]` and
  `check_monster_gestures.py --film DIR --ability N [--before]`, one PNG a tick. Both compile the
  battle at each call (up to a minute): for many films run the built `x/human-gestures/pc CASE DIR`
  (+100: before) in a folder prepared by `check_flow.data_links`.
- These films draw the body alone: the blade is a separate sprite, say so.

## Traps

- **The wrong body, frozen, during a blow** (2026-12-25): `unit_frame`'s `k` is `cheer_t`'s 255
  while an armed pose plays, and a test `k >= P_GEST` took it for a gesture. The clock and pose
  checks passed; only the film showed it. The check now compares the actor key on screen with the
  pose's own: keep that assertion for any new gesture.
- The weapon is guarded by `blade_pose`, not `armed_pose`: bare hands play the blow without one, and a
  weapon held through its gesture (`gest_blow` bit 7: J2, K4) has no armed pose at all.
- `W->body_t` runs only while an action does; a charging caster sways on `st.tick`.
- After a change to `units.GESTURES` or `gesture_table()`, `units.h` and `weapons.h` come first,
  then `opening/data/assets.stamp`, then the banks: `UNIT_BODY_N` must agree in `units.h` and
  `opening/data/units.h`, or every armed picture is another body's.
- Resident bytes are heap: the choice first cost 392 of them, 138 once in `MOD_ACTION`. A new
  gesture is a row of `gesture_start.inc`'s table, not a branch in `fft.c`.
- A gesture that lengthens an action changes how a whole AI battle unfolds: a check that goes red
  far from any action (pose-fair, 2026-12-25) may have met a new situation, not a broken gesture.
  Trace the frame it names first.
