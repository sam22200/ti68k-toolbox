# Audio: the original music and sound effects, on the 3DS emulator only

The TI build, TiEmu and the PC build stay silent: the game holds no sound code and sends nothing.
The 3DS app (`tools/ti3ds`) reads the battle in the calculator's RAM after every emulated frame
and plays the original's sounds. As of 2026-12-25: milestone 1, the battles.

## Pieces

| Piece | What |
|---|---|
| `tools/audio_rip.py` (`make audio`) | the disc booted in the pinned PS1 core, its own sound driver called as a jukebox; writes `audio/` (git-ignored): `music_NN.ffa`, `sfx.ffb`, `tables.bin`. IMA ADPCM, stereo, 32,728 Hz |
| `manifest/audio.json` | sha256 of what the core rendered: every run compares with it (`--write` re-records) |
| `tables.bin` | from the disc: each map's opening, battle and victory tunes; the items' types; swing, hit and guard sounds by weapon type |
| `tools/ti3ds/src/audio.c` | `State` to sound events, no sound itself: also in the PC host, for the tests |
| `tools/ti3ds/audio_layout.py` | the fields' offsets, generated from `tools/state_layout.c`; `--check` runs in the campaign's `test` |
| `tools/ti3ds/src/audio_3ds.c` | the player: a thread on core 0; music streamed from the SD on channel 0 (748 ms ahead), effects on 1-6, short tunes on 7 |

Never committed: any sound file, any capture, the console's DSP firmware.

## On the console

1. `make -C games/fft audio`, then `ti-3ds audio` (~96 MB; tunes already there are skipped).
2. The DSP firmware, once: `sdmc:/3ds/dspfirm.cdc` (Rosalina menu, Miscellaneous options, Dump DSP firmware).
3. Relaunch the app. Options > Son: the two volumes (`vol_music`, `vol_sfx`, 0-4). Without the
   files or the firmware that page says what is missing, and the app runs as before.

Silent while the microphone records, paused with the emulator.

## What plays in a battle

Read from the decompilation, not guessed. Numbers are the original's sound ids.

| Moment | Sound |
|---|---|
| battle's opening, battle | the map's tunes, a 60-frame fade between them (a map the story never fights on: the random battles' 4, 5, 14, 15) |
| victory / defeat | fade 60 then tune 43 (Orbonne: fade 120, no tune) / fade 90 then tune 50 |
| menus | cursor 3, confirm 1, cancel 2, refused 5, status 0x71, its pages 6 |
| [F1] / [F5] | 0x0B / 0x0C while the view turns, 0x0D at its end; the game's own turns are silent |
| jump, landing | 0x27, then 0x29 (0x23 in water); flat steps are silent, as in the original |
| attack | the weapon type's swing, then its hit; critical 0x72; a miss has no hit sound; monsters 0x92 |
| KO | 0x9A man, 0x45 woman, 0x46 monster |
| level up | tune 45 over the music, which fades out and comes back where it was |
| dialogue | 0x73 as letters appear, 0x2D at a new page |

## Not there yet

- Landing on grass, wood or a rug has the default landing sound (the original: 0x28, 0x3A).
- An ability's hit plays one generic blow (0x18): the original's come from its effect file (milestone 3).
- Story scenes outside a battle, world map, shops, title: silent (milestone 2).
- **An app older than the game**: `State` moved, so the app finds no battle (its size differs) or,
  when only the order changed, plays wrong sounds. Update the app with the game.

## Checks

- `tools/ti3ds/test/check_audio.py --state BATTLE.t3s` (in `make -C tools/ti3ds test`, ~5 s): a
  battle driven by keys and by fields written in RAM; every event against the table above.
- `make -C games/fft/campaign audio-layout-check` (0.1 s, in `test`): the offsets are the game's.
- By film in Azahar, in emulated time (its `-d FILE.mkv`): the recorded sound correlated with the
  rendered tunes. 2026-12-25: right tune at r 0.84-0.999 outside the fades, no underrun, 1.4 % of a core.
