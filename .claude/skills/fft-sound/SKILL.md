---
name: fft-sound
description: Wire Final Fantasy Tactics' original music and sounds to anything the player sees, on both sides - the TI game (a field the emulator can read) and the 3DS app (tune, sounds, journal line, test, rebuild). Use EVERY time a screen, menu, scene, battle, popup or animation is added to games/fft or changed, before calling it done, and when a tune or a sound is missing, wrong or late on the 3DS.
---

# FFT sound: every new screen gets its music

The user's rule (2026-12-25): **a new menu, screen, scene or battle is not done until its music and
its sounds are wired, on the TI side and on the 3DS side.** Reference, with every table:
`games/fft/current/audio.md`.

## How it works, in four lines

- The calculator plays nothing and **sends nothing**. The 3DS app reads the game's RAM after every
  frame: which program runs, then the fields of its state.
- So the "event" of a screen is **a field of its state that changes**. No log call, no link, no cycle
  in the game: a byte that tells the truth is enough.
- The app turns the change into a tune or a sound (`tools/ti3ds/src/audio_screens.c`; `audio.c` for
  the battle) and writes it in words in the journal (`jot`, `ti-3ds events -f`, bug reports).
- Which tune: **the original's own data, never the ear or a guess**.

## The checklist

1. **Find the original's tune and sounds.** In this order:
   - a battle or an event: its row of `EVENT/ATTACK.OUT` (bytes 5 and 6) and its script's cues.
     `audio_rip.py` reads both already: a scene that keeps the original's text needs **nothing**;
   - a screen: the decompilation (`sources/fft_decomp`): `main_sound_set_current_music_track(N)`,
     `main_sound_play_sfx(ID)` in the program that draws it;
   - then check it against a published guide by **place** (audio.md, "Checked against a guide").
     GameFAQs refuses automatic reading: ask the user to paste the passage, do not work around it.
2. **TI side.** The state must say it: a program's own state (`rt_state`), or the scene player's
   `State`. A new screen of an existing program is usually a new value of `screen`; a scene that is
   no event is its `set_id`; a prompt is a byte in the state, **not a static** (a static cannot be
   found from outside). New program: `rt_state = &x; rt_state_size = sizeof x` in `game_init`.
3. **3DS side.** `tools/ti3ds/audio_layout.c`: `F(Prefix,Type,field)` for each field read.
   `audio_screens.c`: the tune (`tune[]`, `own[]` for a scene set, or `au_play`), the sounds
   (`UP`, `MOVED`, `answer()`: the key that changed the screen gives cursor, confirm or cancel), the
   name in `journal_screen`. The original was silent there: write that down too, do not add a sound.
4. **The sound itself.** A tune no scenario of the chapter names goes in `audio_rip.py`'s `FIXED`,
   then `make -C games/fft audio` and `ti-3ds audio` (only the new files are sent).
5. **Test.** A step in `tools/ti3ds/test/check_audio.py`: `story()` for a screen (its tune in
   the expected list, its keys' sounds), the battle part for a battle.
   ```sh
   tools/ti3ds/audio_layout.py && make -C tools/ti3ds build/ti3ds-pc
   tools/ti3ds/test/check_audio.py --story games/fft/campaign/x/ti3ds-check/installed-KEY.t3s
   ```
6. **Ship both.** Any field added to a state moves its size: an old app then finds no program and
   stays silent. `tools/ti3ds/build-3ds.sh`, `ti-3ds update`, the user relaunches the app, and the
   game's packages of the same commit go with it.
7. `games/fft/current/audio.md`: the row of the screen in "What plays elsewhere".

## Worked example: Alazlam's introduction (2026-12-25)

No event, so its text is in no script: `open_title_start_new_game_transition.c` says tune 0x22 (34)
and only one sound, `MAIN_SFX_COMPLETE` when it is skipped. TI: `set_id` and `skip_ask` moved from
statics into `State`. 3DS: one line in `own[]`, letters and pages kept silent, "Skip scene?" sounds
for every scene at once. Test: `music 34` between the title's 100 and Orbonne's 51.

## Traps

- **A program loaded again at the same address** (two scenes in a row) looks like the same run:
  compare a field that differs (`set_id`) and start over.
- A map is not a battle: several scenarios share one. `audio_rip.py` takes the map's battle before
  its scenes; two battles on one map (55 and 114, Chapters III and IV) still get the first one's tune.
- A screen's fade draws the old and the new screen in turn: wait for a calm value (`calm`, `still`).
- A held key and its repeat give one sound per change, an ignored key none: sound the change, not the key.
