---
name: fft-abilities
description: What FFT's core still cannot play - the techniques of later chapters' monsters, bosses and unique characters (127 actions on 2027-01-01), by chapter and by formula, and how to add one. Use before starting a new chapter's battles, before putting a monster, a boss or a character in a fight or a random field, when a monster's technique is missing from the Act menu or the AI never uses it, or when asked what is left to code for Chapters II to IV.
---

# FFT techniques: what the core plays, what is left

Three separate things make a technique. Say which one is missing; "not done" alone misleads
(the user, 2027-01-01: "on avait rippé toutes les attaques du jeu" - true of the pictures):

| Part | Where | State, 2027-01-01 |
|---|---|---|
| its rule: who it can hit, damage, status, AI | the core: `tools/common_tables.py` and the battle's images, for every chapter | 263 of 390 |
| its effect, ripped in the Studio | `manifest/effects/E###.json` | all but Mustadio's three shots |
| its effect, as a bank on the calculator | `campaign/effects.json`, a pool in each chapter's budget | the frozen list, one by one with the user |

A technique without its rule is **silent, not broken**: its record is disabled (kind 255), so the menu
greys it and the AI never picks it. The monster still fights with its others. Nothing warns.

## Read the source first, but a measure wins

Every rule of a battle, of the AI and of progression is the original's (the user, 2026-12-31); riding a chocobo and the
view that stays still on the player's turn are the only wanted gaps. Any doubt is settled in `sources/fft_decomp`, never
guessed. **Where the original was measured (`oracle.py`'s move ranges and AI turns, held by `test_fft.c`), the measure
wins over a reading**: a re-read water cost (2027-01-01) put 3 tiles of reach wrong and was taken back. Run `fft_test` and
`make -C games/fft/campaign ai-rules-test` after any change to a rule.

## At the start of a chapter

1. `games/fft/tools/ability_gaps.py` rewrites [missing.md](references/missing.md): by formula, then by the
   first chapter that fights it. `--check` says whether the file is today's.
2. Take the chapter's list, and the guests and recruits it brings ("Not placed in a chapter" holds the
   uniques: Dragoner is Reis, Soldier is Cloud, Temple Knight is Beowulf).
3. Work **by formula**, not by technique: one family of rules opens several lines at once.
4. Chapter I needs none: no group of its random fields (17 formations) nor story battle has one. Its
   three lines are groups the source only draws later in the game.

## Adding a family

1. Read the formula in the decompilation (`sources/fft_decomp/src/battle/`, `battle_formula_*`): area,
   line, direct targeting, evasion, status set (one, all, at random), Undead, Faith or not.
2. Reuse first: a variant of a known formula is a flag or a shape in the core's own code. "known" in the
   table means only the record or the shape is missing. New code goes to the companion image
   (`campaign/COMPANION.md`), never the resident (about 200 bytes left).
3. Write the record in `common_tables.py` with its exact source bytes as the gate, as its neighbours do.
4. Check it: a case in the family's check, the AI choosing it (`check_ai_rules.c`), a battle AI against AI.
   Skill `fft-combat-checks`.
5. Only then its effect on the calculator, with the user (skill `fft-assets`), and its sound (`fft-sound`).

## The other lists a new chapter has to extend

- **Random battles**: `manifest/encounters.json` ("fields") names the places; the groups come from the disc.
  The roads' table ships in the core's `ffsh` (`tools/shop_assets.py`, `FSH_ROLLS`), filled for Chapter I:
  more places mean a new core. `tools/story_encounter.py` reads the tiers of stock levels 1 to 5 only
  (`STOCKS`) and two groups a road; later tiers hold more. A group has at most seven tiles (`FIELD_MAX`).
- **Shops' stock level**: `TIER_FLAG` in `tools/shop_assets.py`.
- **Weather**: each scene's own is written by `tools/scenes.py`; a random battle moves it by the season. Nothing to do.
- **Rules still different from the original**: the last table of `campaign/ORIGINAL_RULES.md`.
