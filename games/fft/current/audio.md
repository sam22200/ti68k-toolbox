# Audio: the original music and sound effects, on the 3DS emulator only

The TI build, TiEmu and the PC build stay silent: the game holds no sound code and sends nothing.
The 3DS app (`tools/ti3ds`) reads the calculator's RAM after every emulated frame and plays the
original's sounds. As of 2026-12-25: battles, story scenes, every screen, spells and ambiences.

## Pieces

| Piece | What |
|---|---|
| `tools/audio_rip.py` (`make audio`) | the disc booted in the pinned PS1 core, its own sound driver called as a jukebox; writes `audio/` (git-ignored, 144 MB). IMA ADPCM, stereo, 32,728 Hz |
| `music_NN.ffa` | the tunes; `music_100` is the title's, the end of its movie's CD audio (`OPEN/FFTST.STR`, by ffmpeg) |
| `sfx.ffb` | the game's 168 effects (`SYSTEM.SED`), then its 27 ambiences (`ENV.SED`); a sound that never ends has a loop |
| `spell_NNN.ffb` | effect file NNN's own sounds on its own timeline: its start, its strike, its next target. A file each: the app takes 16 MB at most in one transfer |
| `tables.bin` | from the disc: each map's tunes; the items' types; swing, hit and guard by weapon type; ability to effect file; every event's messages (hashed) and the music, noises and ambiences that follow each |
| `manifest/audio.json` | sha256 of what the core rendered: every run compares with it (`--write` re-records) |
| `tools/ti3ds/src/audio.c` | the battle's `State` to sound events, no sound itself: also in the PC host, for the tests |
| `tools/ti3ds/src/audio_screens.c` | the same for the title, saves, scenes, deployment, world map, towns and formation |
| `tools/ti3ds/audio_layout.py`, `.c` | the fields' offsets, compiled from the game's structures by `build-3ds.sh`: an app is always the current game's. Nothing of the game's build, tests or merge gate runs it |
| `tools/ti3ds/src/audio_3ds.c` | the player: a thread on core 0; music streamed from the SD on channel 0 (748 ms ahead), effects and spells on 1-6, short tunes on 7, ambiences on 8-10 |

Never committed: any sound file, any capture, the console's DSP firmware.

## On the console

1. `make -C games/fft audio`, then `ti-3ds audio` (~144 MB; files already there are skipped).
2. The DSP firmware, once: `sdmc:/3ds/dspfirm.cdc` (Rosalina menu, Miscellaneous options, Dump DSP firmware).
3. Relaunch the app. Options > Son: the two volumes (`vol_music`, `vol_sfx`, 0-4). Without the
   files or the firmware that page says what is missing, and the app runs as before.

Silent while the microphone records, paused with the emulator.

## What plays in a battle

Read from the decompilation, not guessed. Numbers are the original's sound ids.

| Moment | Sound |
|---|---|
| battle's opening, battle | the map's tunes, a 60-frame fade between them (a random battle, or a map the story never fights on: 4, 5, 14 or 15, drawn) |
| victory / defeat | fade 60 then tune 43, a random battle's too (Orbonne: fade 120, no tune) / fade 90 then tune 50, kept through the Game Over screen |
| the spoils' pages | the bonus rolls in with 4, cut after 60 frames or at the next page; another page 1 |
| Orbonne's door, before the battle | 0x4C as it opens, again once the three are out (`st.quit` COME_IN) |
| the world map unveils | a road 0x76, which loops until its end; the place 0x77 (`wm.road` 1, then 2) |
| menus | cursor 3, confirm 1, cancel 2, refused 5, status 0x71, its pages 6 |
| [F1] / [F5] | 0x0B / 0x0C while the view turns, 0x0D at its end: the player's turns and the game's, on anybody's turn |
| the facing at the end of a turn | 3 as it turns, 1 once chosen, 2 back to the menu |
| a crystal or a chest taken, by anyone | 0x85 |
| walking | silent: a flat step, a small rise (a hop), an AI's turn and its walk have no sound of their own in the original |
| jump, landing | a rise of 8 half units or more at the tiles' edge: 0x27, then 0x29 (0x23 in water); a drop of 7 or more: the landing alone; a small hop into water: the splash |
| a spell, an item, a skill | (its file asked for as the action begins: `AU_LOAD`) its effect file's sounds: the first when the effect starts (`ACT_HIT` - 1), its strike when the damage lands, an area's next victims one by one |
| the lights round a caster, before a spell's effect | 0x1F, a summon's 0x21, as long as they play (`Work.charge`, `Work.gest[1]`, `fx_charge.inc`); the command itself, which only starts the wait, is silent |
| rain (weather 3 or 4) | ambience 2, looped; at 4 a thunderclap (3 or 0xE) one frame in 480. Drizzle and snow are silent |
| attack | the weapon type's swing, then its hit; critical 0x72; monsters 0x92 |
| a miss | a weapon or a shield in the way: the weapon type's guard; an accessory, the class's evasion, nothing to steal: 0x30; the hit roll itself lost: nothing. The game says which in `State.push_cell` (`magic_evasion.inc`; a blow that misses pushes nobody) |
| KO | 0x9A man, 0x45 woman, 0x46 monster |
| level up | tune 45 over the music, which fades out and comes back where it was |
| dialogue | 0x73 as letters appear; its pages turn in silence (0x2D is for the text windows without a portrait: a rumor's pages) |

## What plays elsewhere

Each program's state is found through the instruction that names it (`rt_state = &x`, a scene's
`memset`) in the blocks AMS has loaded, so nothing is added to the game and a new build needs no
address. A state whose size is not the one of `audio_layout.h` is not found: silence, not noise.
A block may still hold the last scene's code past the program's own: a scene found after another
program's code is a leftover (the formation kept the map's tune, 2026-12-25).

| Screen | Tune |
|---|---|
| title / its save screens | 100 / 41 |
| Alazlam's introduction (scene set 9) | 34; its letters and pages are silent, as in the original |
| deployment | 42 |
| world map, town | 27 |
| a random battle met (screen `SC_MET`) | the music fades in 60, then 0x6C once with the effect; no arrival sound, as in the original |
| a story battle entered (screen `SC_STORY`) | the same with 0x6D |
| store, shop, fitting / fur shop | 28 / 30 |
| office / bar and its propositions | 29 / 33 |
| formation | 31; a job change: 49 over it |
| a story scene | its event's row, then its script's own changes |
| a set of titles only (a battle's name) | 3 |

**Scenes**: the message on screen, hashed (its first 24 letters), names the original event and how
far it has got. The script's cues placed after that message play when the player leaves it, a wait of
at most 90 frames kept (three quarters of the wait for event 90, the chapter's last scene, which
keeps the original's pace: its blasts are seen); a noise whose moment is gone is dropped, a tune or an ambience never is.
Checked on Orbonne and the Academy: every message found, in order. A scene ripped later needs
nothing as long as it keeps the original's text.

**"Skip scene?"**, over any scene: it opens 1, No/Yes 3, closed 2, skipped 0x85.

**Menus**: the key last pressed gives the sound once the screen has answered it: arrows 3, [ENTER]
or [2nd] 1, [SHIFT] or [ESC] 2, F1-F5 and a sheet's tabs 6, help 0x12, refused 5 or 0x30, gil that
changes hands 0x97, equipped 0x0A, learned 0x98, dismissed 9, saved or deployed 0x85, a journey 1
then 0x43 at its end, into a battle 0x6C. A path that opens, 0x76: once, when the map comes back after a won
story battle, never after a random one. An ignored key is silent. The music fades out when no screen is found
for 4 seconds (the game is left).

**A new screen**: skill `fft-sound`, both sides, every time.

## Checked against a guide

The tunes come from the disc (`EVENT/ATTACK.OUT` bytes 5 and 6 of each scenario, the scripts, the
programs), so what can be wrong is our reading of them. Cross-check by place, 2026-12-25, with the
[RPGClassics soundtrack notes](http://shrines.rpgclassics.com/psx/fft/soundtrack.shtml): GameFAQs'
two music guides (32355, 24181) refuse automatic reading and are **not** checked.

| Tune | Places on the disc | The guide |
|---|---|---|
| 3 | Gariland; Grog Hill | "Back Fire": Gariland, Grog Hill |
| 7 | Dorter, the only battle of Chapter I | "Decisive Battle": only Dorter in Chapter I |
| 36 | Lenalia Plateau; Bethla Garrison's two walls | "In Pursuit": Lenalia Plateau, Bethla Garrison |
| 11 | Windmill Shed; about once a chapter | "Antipyretic": once a chapter, the Windmill's Wiegraf |
| 34 | the title program, New Game | "Backborn Story": the Lion War introduction |

Chapter I's battles, opening tune then battle tune: Orbonne 52, 12; Gariland 3; Mandalia 6 (40
once it is won); Sweegy 2; Dorter 59, 7 (its hut after the victory 57); Sand Mouse's cellar 8; Thieves' Fort 10; Lenalia 36;
Windmill 11 (its scenes: 63 before, 68 after); Fort Zeakden 6, 12 (its opening scene: 6, then 12 as the
fight nears; the chapter's last scene: no tune, then 79 from its second blast to the map, the Save screen's 41 between). Lines played during a battle (`MS_CUE`) keep its battle tune. The guide gives no battle tune for Mandalia, the cellar, the Fort
or Zeakden: those four rest on the disc alone.

A map is not a battle. Until 2026-12-25 the first scenario of a map gave its tune, even a mere scene:
wrong for four battles of Chapters II to IV (maps 12, 55, 57, 114), right for all ten of Chapter I.
A map's battle now comes first; maps 55 and 114 hold two battles each, the second still plays the
first one's tune.

## The journal

The same observation, in words: `tools/ti3ds/src/journal.c` writes the turns, actions, hit points,
places, screens and dialogue into the emulator's event list, beside the AMS errors. `ti-3ds events
-f` follows it from the PC and every bug report ends with its last 60 lines. It needs no sound
file, costs nothing in the game, and is off in the PC host unless asked (`--journal`). A place or a
screen is told once it has held still: the AI tries tiles before it moves, the map's fade draws two
screens in turn.

## A spell's sound on time

The event is on time; what was late (2-3 s heard on the console, 2026-12-25) was the effect file, up to
790 KB read from the SD in the audio thread. It is now read into memory, 32 KB a turn of the thread, from the
action's first frame (or as soon as an ability is picked), the last four files kept. `/status` says how it went:
`spell_load_ms`, `spell_late_ms`, `spell_late_max` (what the sound still had to wait).

## Not there yet

- Landing on grass, wood or a rug has the default landing sound (the original: 0x28, 0x3A).
- An effect file lowers the music while it plays in 31 cases (summons mostly): not done.
- The original's thunder rolls on until a voice is taken; here it dies in 6 s.
- Two events that share a short message (51 on the disc) are told apart by the scene around it.
- **An app older than the game**: `State` moved, so the app finds no battle (its size differs) or,
  when only the order changed, plays wrong sounds. Rebuild the app with the game (`build-3ds.sh`
  reads the new offsets itself).

## Checks

- `tools/ti3ds/test/check_audio.py --state BATTLE.t3s` (in `make -C tools/ti3ds test`, ~10 s): a
  battle driven by keys and by fields written in RAM; every event against the tables above.
- `check_audio.py --story INSTALLED.t3s` (~15 s, by hand): the campaign from the title to the world
  map, a store, the formation; the tune of each screen, in order.
- `tools/ti3ds/audio_layout.py --check`: the app's offsets are still the game's (0.2 s; by hand, never in the game's tests).
- Cost for the emulator, measured on the PC around `audio_frame`: 1-5 us a frame in a battle or on the
  map, 12 us at the HOME screen, for ~1,000 us of emulation.
- By film in Azahar, in emulated time (its `-d FILE.mkv`): the recorded sound correlated with the
  rendered files. 2026-12-25: battle tunes r 0.84-0.999; title 0.98, map 0.98, Stasis Sword 0.90,
  Holy 0.96, rain 0.99 and steady past its loop; no underrun, 2.4 % of a core.
