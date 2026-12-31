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
- The lines: skill `fft-battle-dialogues`.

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
  screen, is a sky opening: 20 of the 71 battles, and Orbonne's event 004. No close call in Chapter I: the others
  come down 52 rows at most.
- **Chapter I**: Orbonne 004, Gariland 00A, Sweegy 01F, the Windmill 047, and Fort Zeakden's scene 04F, before the battle. Not
  Mandalia 010, Dorter 022, the cellar 028, the Thieves' Fort 02F, Lenalia 03E.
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

The source, after the last page of the spoils: the dark screen goes, the field stays 60 to 110 frames in its own
colours, the picture fades to black (at Fort Zeakden the camera climbs meanwhile). The user, 2026-12-31: **after every
victory** the field comes back, everyone still, for 1 to 2 seconds, then the view climbs into the sky.

- One page for all battles, nothing to wire: `last_step` in `campaign/brave_faith_ui.inc` (40 frames, the climb, black
  in greys; a key goes straight to black).
- `copy_view` takes 99 rows above the scene, never more: one more wrote past the plane, broke the heap, and the next
  program hung in `HeapCompress` on a black screen. `check_chain_battle.c` holds that bound; when a program ends on a
  new camera position, play **into the next program** before calling it done.
- A battle without spoils (Orbonne, event 006) goes straight to its scene; there the climb is the scene's own last shot
  (320 frames), already in the game.
