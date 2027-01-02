---
name: fft-story-battle
description: Add a Final Fantasy Tactics story battle to games/fft, or check one - read its deployment zones (one or TWO) from the disc, its fighters, its final positions, its gear, its victory condition, whether it opens with the camera coming down from the sky, then wire it into the package, the world map and the checks. Use for EVERY story battle added or changed, whenever a deployment screen is involved, and when the user asks how many placement zones a battle has.
---

# FFT story battle: from the disc to the chapter

A battle is one entry of `games/fft/manifest/encounters.json`; everything the disc knows is read from the disc.

## 1. The deployment zones: always the disc's, never written by hand

The user, 2026-12-31 (Fort Zeakden has two): **detect how many deployment zones a battle has, and respect it.**

```sh
tools/pyenv/bin/python games/fft/tools/story_encounter.py --zones 4E    # event 04E: 2 zones, their tiles and limits
tools/pyenv/bin/python games/fft/tools/story_encounter.py --zones       # every scenario of the disc
```

- Source: the scenario table of `EVENT/ATTACK.OUT` (24 bytes a record). The word at byte 9 is the first zone, the word at
  byte 11 the second, 0 when there is only one. Each zone is a 12-byte record: a 5x5 bitmap, its centre, its own limit.
- The build reads them (`story_encounter.squads`, `flow_assets.py`): one zone or two, each with its tiles and its limit.
  An entry with `squad` or `squads` is refused.
- 85 scenarios have two zones, 17 different line-ups; Chapter I: the Cellar of Sand Mouse (027) and Fort Zeakden (04E),
  two units on each side.
- On screen: [ALPHA] goes to the second zone, [ESC] comes back (`campaign/FLOW.md`, `make deploy-test`).
- The cursor pyramids and the arrow also show with one zone: a picture of the original proves nothing.
- Film the deployment of a two-zone battle: both grids, a unit on each side, then the battle's first frame with those
  units on their own side.

## 2. The fighters

- The ENTD holds the scene's people too: read what the opening event does. Who it erases goes in `left`; who it warps or
  walks goes in `placed` with his **last** tile and facing. Fort Zeakden: 11 records, 7 fighters.
- No `placed` tile may be a deployment tile.
- An enemy with a proper name but a generic job can be invited: Algus at Fort Zeakden (`campaign/CORE_ALLEGIANCE.md`).
- More than two candidates for one piece of gear: `never` leaves some out.
- `view`: the one that hides nobody, measured at the `placed` tiles (`fft-studio visibility N` measures the ENTD's).
- The lines, who looks where, the starting poses, the faces and names: skill `fft-battle-dialogues`, read from the disc.
- **The way in from the world map**: the map is drawn in, spinning, then goes to black, without the way back (LOAD_EVENT mode 1;
  the way back is a random battle's, mode 0). It lands on the party's place on the map (the user, 2027-01-01), not in the disc's random corner. `STORY_SPINS` in `campaign/worldmap.c`: every battle door, and a scene's only when the
  disc says mode 1 (04E, before Zeakden). Its sound is 0x6D, a random battle's 0x6C.

## 3. Where a new battle is written

| File (`games/fft/`) | What |
|---|---|
| `manifest/encounters.json`, `manifest/objectives.json` | the battle, its named target |
| `campaign/packages/chapter-NN.json` | route, guests, steps, variables; `completion_flag` if it is now the last (and the next chapter's `requires_flag`) |
| `campaign/Makefile` | `STORY_BANKS`, `STORY_MAPS`, the dependencies of `ffsh` and `ffflow` |
| `tools/world_assets.py` `STORY` | when the place shows, its door |
| `tools/ti3ds_ram.py` `HAND`, `TRAVEL` | the walk to it, for `ram-check` |
| `tools/shop_assets.py` `TIER_FLAG` | if the shops change after it |
| `tools/story_triggers.py`, `tools/common_portraits.py`, `tools/units.py` | its state, a new speaker, a new body |
| `campaign/test_chapter_packages.c`, `test_worldmap.c`, `check_handoff.c`, `check_chapter_packages.py`, `check_package_routing.py` | its steps |
| `tools/ti3ds/test/check_audio.py` (repository root) | its tunes |

Then: `make -C games/fft/campaign packages`, the guard and `fluidity-check` (skill `ti-commit`), `check_audio.py --story`.

## The start: down from the sky, where the original does it

Many battles open on the sky, the camera coming down to the field before the first line (the user, 2026-12-31:
applied wherever the original does it, and only there).

```sh
tools/pyenv/bin/python games/fft/tools/sky_openings.py          # every battle: its opening event, SKY or not, rows and frames
tools/pyenv/bin/python games/fft/tools/sky_openings.py 47 4F    # some events
```

- **Read from the disc, never set by hand**: the camera moves (op 0x19) of the opening event before its first message.
  A battle is a stub event (the deployment) then its opening, the next event. 120 rows down or more, half the PS1's
  screen, is a sky opening.
- **An opening that turns around the field** becomes a descent from the sky too, to where the turn ends (the user,
  2027-01-01: « ils font une rotation de 360, mais nous, on peut pas faire ça »). The tool finds those as well.
- **Chapter I**: Orbonne 004, Gariland 00A, Sweegy 01F, the Windmill 047, and Fort Zeakden's scene 04F, before the battle;
  for their turn, Mandalia 010, the Thieves' Fort 02F and Lenalia 03E. Not Dorter 022, nor the cellar 028.
- **A new battle needs nothing**: `story_encounter.py` and `chapter_desc.py` ask the tool and set `MS_SKY` on the first
  sequence. The engine (`map_fall`, `mapcold.inc`) starts in the white above the whole map, whatever height the PS1's
  camera started from. A key lands at once.
- **One move, never two** (the user, 2026-12-31: "fast, slow, then super fast to the story" was refused): the first
  line's framing is computed before the fall, which ends on it: 5 rows a frame, slowing over the last twenty only. When
  that line is split, the screen opens 20 rows higher and its halves go on to their places at the same pace.
- **A roof the canvas cuts** (Orbonne's tower, 104 rows above its view): `tools/sky_art.py MAP ROT OUT` takes it whole as
  one full sprite, 1.4 KB in the descriptor (`SKY_ART`), drawn during the fall alone. `band_views.with_head` (5 KB, 64 rows
  at most: Dorter, the Windmill) is for a view the player's own camera climbs in.
- **A scene that opens so** (04F) is the scene player's: `OPENING[S]` in `studio/scenepilot.py` (skill `fft-scenes`).
- Sums of consecutive moves count, not the first camera alone: 04F cuts to the sky in the middle of its script.
- Checked by `test_scene_sky.py` (the disc's list) and `check_flow.py` (`sky_opening`: white at first, never back up, no
  line before it lands, nothing moves after it, a key lands on the same row). Look at a new one on film: a view that stores rows above its window
  (`VIEW_HEAD`) starts that much higher.

## The end of every battle

Between the victory and the rewards the source plays an event **on the field as the fight left it** (the user,
2027-01-01: "respecte tout ça"). Eight questions, all answered by its script, none by hand:
`story_encounter.py` reads them from the disc for each `after` sequence (`endings`, `leaves`, `turned`), the engine
plays them (`map_cue.inc` `MS_MORE`, `mapbeats.inc` `map_pose`, `mapcold.inc` `opening_after`).

1. **How does it chain?** The fight's own picture, the words, then Congratulations. **Never a black or white frame, nor
   a loading screen, in between**; the source has none in any event. Orbonne has no rewards: its event goes on into
   the abduction, in the same place, without a loading screen either (`campaign/launcher.c`).
2. **Does everyone stop? Yes, always, before the first line**: `UNIT_ANIM 0x101, 2` (STAND) on our side, `0x103` on the
   others. Nobody marches on the spot any more, in the dialogue nor under Congratulations. Who is KO lies.
3. **Who stays crouched?** STAND skips the statuses of check set 8 (Crystal, Dead, Undead, Jump, Petrify, Invite, Treasure,
   **Critical**): a unit at a fifth of its HP or less stays crouched, and keeps the way it faced.
4. **Who gets up?** `INFLICT_STATUS id, 0` on a KO person: 1 HP, Critical, so **crouched**, never standing. Only those
   named there, nearly always Ramza, often Delita or Algus; a KO recruit keeps lying, and so does a guest the script
   does not name. They still turn to the speaker.
5. **Who crouches or falls to speak?** `UNIT_ANIM id, 0x16` before a line (Delita's last one at Lenalia); `falls` in
   `encounters.json`: the beaten speaker on one knee, then lying (Miluda, Algus at Zeakden).
6. **Who do they turn to, and do the enemies vanish?** `FACE_UNIT` on a group: a person, not always the speaker
   (Miluda at the fort, where Ramza talks); `FACE_TILE`: a tile; neither: nobody turns. `CALL_FUNCTION 4`: every
   enemy, lying or standing, darkens and is gone in 2 s, before the line it precedes; never called: they stay.
7. **How long before the first word?** The script's own waits, 0 s (Orbonne) to 3.2 s (Sweegy): `story_encounter.py`
   `pause`, in the after sequence's fifth byte (`map_cue.inc` `QUIET`, by 8 steps). The camera and the turns go on
   meanwhile, no box is open (the user, 2027-01-02: "trop rapide").
8. **Nothing above the heads in a dialogue**: no stars over the KO, no status icon; the source draws its bubbles in the
   battle's own states only (`fft.c` `draw_unit_markers`).

### Then the victory screens: three pages, always the same

The victory event calls `DISPLAY_CONDITIONS` (op 0x78) with 2, 3, 4 (5 Brave/Faith changes, 6 departures, 7 who joins).
`campaign/result_ui.inc` draws them, `brave_faith_ui.inc` `result_keys` paces them; nothing to write per battle:

1. **Congratulations!**, then half a second later **This battle is complete!** (the source: 30 then 180 frames of 60).
2. **Bonus money**: 100 gil times the levels of the enemies. The digits roll and stop one by one, the last digit first;
   the ticking sound is this page's only.
3. **War Trophies**: the battle's own gil first, and **only if there is any**, then its items one by one with their icon.
   No gil and no item: the page is not shown. Never « 0 GIL ».

Each page passes by itself, or at once with a key. The gil and items of each battle: `campaign/BATTLES.md`, read from
the disc. Orbonne's event (006) shows none of the three. An item already owned 99 times pays a quarter of its price.
Chapter I: page 3 is empty at Sweegy Woods and Fort Zeakden, has no gil at Mandalia and the Windmill.
Before the battle, the same op with a value of 8 or more is the « Conditions for Winning » banner (`EVENT/BONUS.BIN`),
then 0 is « Ready! »: we do not draw them.

Chapter I, from the disc:

| battle | event | get up, crouched | everyone turns to | enemies leave |
|---|---|---|---|---|
| Orbonne | 006 | Ramza, Agrias, Gafgarion | the back door, second line | before the first line |
| Gariland | 00C | Ramza, Delita | nobody | before Ramza's line |
| Mandalia, Algus standing | 017 | Algus, Ramza | Algus | never |
| Mandalia, Algus KO | 016 | Ramza | Algus | never |
| Sweegy Woods | 020 | Ramza | Ramza | never |
| Dorter | none | | | |
| Cellar | 029 | Ramza | tile (10, 0) | never |
| Thieves' Fort | 032 | Ramza, Delita, Algus | Miluda | never |
| Lenalia | 043 | Ramza, Delita | Miluda | never |
| Windmill Shed | 04B | Wiegraf, Ramza | Wiegraf | after the seventh line, with Wiegraf gone |
| Fort Zeakden | 058 | Ramza, Delita | Algus | never |

Two differences kept: the source raises Ramza at the Windmill, and the three of Orbonne, after the first line, here they
are up from the start; and Algus KO at Mandalia is helped up after the first line, on the same field, since the source's
next scene shows it. For a later chapter: add the encounter, read its row with `story_encounter.endings(disc)`, film it
once as won and once with the named people KO. Check: `make -C games/fft/campaign battle-after-test`.

After the rewards: the dark screen goes, the field stays 60 to 110 frames in its own
colours, the picture fades to black (at Fort Zeakden the camera climbs meanwhile). The user, 2026-12-31: **after every
victory** the field comes back, everyone still, for 1 to 2 seconds, then the view climbs into the sky.

- One page for all battles, nothing to wire: `last_step` in `campaign/brave_faith_ui.inc` (40 frames, the climb, black
  in greys; a key goes straight to black).
- `copy_view` takes 99 rows above the scene, never more: one more wrote past the plane, broke the heap, and the next
  program hung in `HeapCompress` on a black screen. `check_chain_battle.c` holds that bound; when a program ends on a
  new camera position, play **into the next program** before calling it done.
- A battle without spoils (Orbonne, event 006) goes straight to its scene; there the climb is the scene's own last shot
  (320 frames), already in the game.
