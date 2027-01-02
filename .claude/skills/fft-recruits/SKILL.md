---
name: fft-recruits
description: People who join the party in Final Fantasy Tactics' story (games/fft) - the "do you want them to join?" questions one after the other, the guests who join without a word, and where each happens in the game, read from the disc. Read it when starting CHAPTER 2 (its title card is followed by three questions - a Squire and two Knights), and for every scene or battle after which someone joins (Boco, Mustadio, Agrias, Rafa, Malak, Orlandu, Meliadoul, Beowulf, Reis, Cloud, Worker 8).
---

# FFT recruits: who joins, when, and whether the game asks

The user, 2026-12-31: do not forget the recruiting screen after the Chapter 2 card, and look for the other places.

## Chapter 2 opens with it (event 075, map 56, read on the disc)

1. The scene at Orbonne goes on where the prologue stopped: Ovelia carried off by Delita, then Ramza and Gafgarion.
2. After Gafgarion's last line the camera climbs into the sky (400 frames; the card starts 100 frames in).
3. The card "Chapter 2" (`SHOW_GRAPHIC 2`; the art: `EVENT/CHAPTER2.BIN`).
4. The screen darkens and the questions come one after the other (`DISPLAY_CONDITIONS 7`), in the record's order:
   **a Squire (M), a Knight (F), a Knight (F)**, all level 8. Each may be taken or refused.
5. The dark screen goes, the picture fades to black, the year advances (`CALL_FUNCTION 2`).

Gafgarion and Agrias join as guests at the same moment, without a question.

## The rule (the source's)

`fft_decomp`, `event/require_party_save_battle_units_and_find_join_candidates.c`. A unit of the event's ENTD record with

| flags (`unit_flags`, byte 1) | |
|---|---|
| `JOIN_AFTER_EVENT` 0x10 alone | the player is **asked** |
| `JOIN_AFTER_EVENT` + `SAVE_FORMATION` 0x01 | joins **silently** (the guests) |

The question is `DISPLAY_CONDITIONS 7`, whether a battle or a plain scene shows it. `CALL_FUNCTION 1` makes all the
event's units join in silence: Chapter I's first party at the Academy (event 008), Beowulf (1d3).
A full party must first dismiss someone (`require_select_party_unit_to_remove.c`).

## Every place of the game

```sh
tools/pyenv/bin/python games/fft/tools/story_joins.py          # the whole game, from the disc
tools/pyenv/bin/python games/fft/tools/story_joins.py 075      # one event
```

Asked in a plain **scene**: 075 (the three above), 0aa Mustadio, 0d5 Worker 8, 12a Rafa and Malak, 176 Orlandu,
1ab Meliadoul, 1e3 Beowulf and Reis as a dragon, 1e9 Reis. Asked **after a battle's spoils**: 07f Boco, 0b3 Agrias, 0de Cloud.
Chapter I asks nothing: its joins are silent.

## What the port already has

- `recruit.h`, `campaign/recruit_ui.inc`: the question, the full party and the dismissal, for a monster or a person
  won over in battle (Invitation). **Reuse them** (one renderer: `campaign/CHOICE_MENU.md`): `recruit_unit()` only
  accepts an invited unit today, so a story join needs the ENTD flag beside it.
- Those pages live in the battle (`MOD_CONFIG`). A plain scene (075, 0aa...) runs in the scene player, which has none:
  decide where the page runs before writing it.
- Silent guests: `campaign/GUESTS.md`.

## Chance: what a new campaign draws

The user, 2027-01-01: the same Chemist and the same Squire ten campaigns in a row. Our first party was one draw of the
original's, frozen. The source makes it again for each campaign, at the Academy (event 008).

- `campaign/first_party.h` draws it: names, Brave, Faith, sign, raw stats, JP, learned abilities, equipment. **Fixed, as the
  source**: four Squires and two Chemists, three men and three women, their levels' range. Only a new campaign draws.
- **Never seed a draw with `rt_ticks()`**: a program's own clock starts at 0 at each launch, so it gives nearly the
  same value every time. `campaign/luck.h` `luck_clock()` reads the calculator's running clock. It serves the first
  party, the map's encounters, the Soldier Office's recruits and every battle's rolls.
- A check that needs the same draw each time sends the archived variable `fftseed`; on the PC the clock is 0.
- `campaign/check_first_party.c` (in `deploy-test`): thousands of campaigns, each rule held, all names met.

## Not checked

Nothing of this is in the game yet for Chapter 2. The texts of the questions (one line a job, eight variants:
message 0x1800 + (identity - 0x80) * 8 + variant) have not been read. How the original looks: film it on the PS1 first.
