---
name: fft-next-chapters
description: Everything Final Fantasy Tactics' Chapters II, III and IV still need in games/fft that Chapter I did not - the entry point before any of their battles, scenes, maps, towns or packages. Lists what is missing (techniques' rules, recruits' question, more than thirteen units, upper floors, changing weather, bosses, later shops, portraits, looks, effects), who holds each list, and what the user has already decided or must decide. Use when a later chapter is started, planned, weighed or asked about ("qu'est-ce qui manque pour le chapitre 2"), and add a line here whenever something is left "for a later chapter".
---

# FFT: what Chapters II to IV still need

The engine's rules are in the core and serve every chapter. A chapter brings data: maps, battles, scenes,
texts, people. This file holds what that data will ask for and the game cannot do yet.

**The rule of this file**: whatever is put off "for a later chapter" gets a line here the same day, and
loses it the day it is built. A dated number is true at its date: run the tool again.

## The lists the disc gives (never by hand)

```sh
tools/pyenv/bin/python games/fft/tools/chapter_gaps.py     # battle by battle: references/battles.md
tools/pyenv/bin/python games/fft/tools/ability_gaps.py     # techniques: skill fft-abilities, references/missing.md
tools/pyenv/bin/python games/fft/tools/story_joins.py      # who joins, leaves, and whether the game asks
tools/pyenv/bin/python games/fft/tools/story_encounter.py --zones   # every battle's deployment zones
```

The first two write a file; `make -C games/fft/campaign ability-gaps-test` fails when it is stale.
Events, sheets, portraits, texts: `games/fft/campaign/census/chapter-0N.json`.

## Engine work, in the order the story meets it

| What is missing | First needed | Where to start |
|---|---|---|
| The question "will you take them?" in a plain scene, and the full party's choice | II, its first scene (075) | skill `fft-recruits` |
| A starting party that goes on from Chapter I, Gafgarion and Agrias as guests | II, 075 | `campaign/GUESTS.md` |
| The rules of later techniques: 127, about 80 on a formula the core knows | II, Zaland (08B): Mustadio's three shots | skill `fft-abilities` |
| A chapter pack's descriptors with their own victory flag; a pack with no persistent guest | II, its first battle | `campaign/CORE_PACKAGES.md`, "What the skeleton is not" |
| **More than thirteen units** at the start: fourteen or more with the squad. Seven more battles pass thirteen if everybody an event brings is there at once (bold in `references/battles.md`) | II, Zigolis (0A1); IV, Finath (155) and the cemetery (18B) | `campaign/PORT_LIMITS.md`; to propose to the user: a smaller squad there, or a bigger core |
| **Units on an upper floor**, and a deployment zone there | II, Zirekile (080), Golgorand (0B4) | `campaign/ORIGINAL_RULES.md`, "Still different": one layer a tile today |
| Weather that **changes during a battle** | II, Goug (0A6) | the census's `weather.changes`; `campaign/SURFACE_FX.md` |
| People an event brings in during the fight | II, Goug (0A6), Lionel's gate (0BF) | skill `fft-battle-dialogues`; count them in the thirteen |
| A boss's own body, entrance and transformation | II, Queklain (0C4) | skills `fft-monsters`, `fft-assets` |
| Propositions open (event 075), the bar's rumours 6 and after | II | `campaign/PROPOSITIONS.md`, `campaign/BAR_SERVICE.md` |
| The Fur Shop opens (event 0CB) | III | `current/campaign.md` |
| A map that does not fit: Igros castle inside | IV (1B3) | skill `fft-map-extraction`, depth budget |
| Chapter IV in two packs, cut after Limberry | IV | `campaign/CHAPTER_WEIGHTS.md` |
| Side quests and the Deep Dungeon | IV | the census's `optional` |

## Data each chapter adds to lists that live in the core

A chapter pack cannot fill these alone: **the core is rebuilt and both are sent together**.

- Random battles: a field's roads in `manifest/encounters.json`, and `ROLLS` / `FSH_ROLLS` (ten rows, all used
  by Chapter I). The rest is read from the disc (`campaign/TOWN_SERVICES.md`).
- Shops: `TIER_FLAG` in `tools/shop_assets.py`, one story flag a stock level (II: levels 5 to 8).
- Story triggers, conditions and the map's places: skill `fft-scenes`, `references/story-triggers.md`.
- The roads the map unveils: `REVEAL_FLAG` in `tools/world_assets.py`, one line a step (skill `fft-scenes`). Some come from
  events instead (075 opens Igros-Zeakden and Dorter-Orbonne), and some close again (Orbonne, Bethla, Zigolis): not coded.
- White names over a dark picture: events 09A, 0C9, 0CB, 0FF, 12C, 14B (`PLACES` in `tools/scenes.py`, skill `fft-scenes`).
- Monsters with a name of their own (Boco...): `unit_name` draws generic names only; theirs is in the ENTD record.
- Objectives (who must fall, who must live): `campaign/OBJECTIVES.md`.
- Techniques a monster gains: the core's catalogue (`campaign/ABILITIES.md`).

## What each battle, scene or person needs, and its skill

| Work | Skill |
|---|---|
| The story battle itself: zones, fighters, opening, end | `fft-story-battle` |
| Its map, look, water and weather | `fft-map-extraction`, `fft-studio` |
| Lines said on the field | `fft-battle-dialogues` |
| Scenes, their triggers, people's poses | `fft-scenes` |
| A new person: sheet of 15 looks, eyes, portrait, gestures | `fft-assets`, `fft-unit-gestures` |
| A monster or a demon | `fft-monsters` |
| Effects, one at a time with the user | `fft-assets`, `campaign/EFFECT_PLAN.md` |
| Music and sounds, both sides | `fft-sound` |
| The checks | `fft-combat-checks` |

A named person speaks with a portrait: the census's `speaker_portraits` gives the new ones (II 8, III 11, IV 25).

## Gestures and effects not built

- Bodies: the parries, Confusion, a hidden item found, the samurai's raised katana, Spin Fist's turn.
- Effects: every effect of the disc is ripped except Mustadio's three shots (0x0d5 to 0x0d7); what the
  calculator holds is chosen one by one (`campaign/EFFECT_CHOICES.md`).
- Drain Touch (0x12a, Gust and Revnant, Chapter II): its look and its flight are chosen and in the engine
  (`flight` 84, arguments in `EFFECT_CHOICES.md`); missing: the rule, formula 0x4d (steal HP), then its row
  in `effects.json`. 0x112 Mutilate has the same formula.
- The dragons' Ice, Fire and Thunder Bracelet (0x151 to 0x153, Chapters III and IV) play Black Ink's bank
  (chosen by the user, values in `EFFECT_CHOICES.md`); missing: the rule, formula 0x4e. No enemy has Fire Bracelet.
- No casting lights on a monster that casts.

## Decided by the user

- One pack each for II and III, two for IV (2026-12-31).
- The end of every battle as its script plays it (who stops, gets up, turns, vanishes): `fft-story-battle`, "The end of
  every battle"; its table gets a row per battle (2027-01-01).
- The battle screens, the player's turn, jobs and JP: `fft-battle-ui` (2027-01-01).
- Water baked into a map (reflection, pebbles, depth) is a choice of its own, map by map, discreet (2027-01-01).
- Riding a chocobo is out, on purpose. Never report it as missing.
- The later characters' looks approved in a batch on 2026-12-25 are to be **improved when their battles come**.
- Effects come last. Scenes are made one by one with the user.

## To ask the user

- Which random fields each pack carries, and the optional characters (45 KB): `campaign/CHAPTER_WEIGHTS.md`.
- How to handle the battles above thirteen units: three for sure, up to ten.
