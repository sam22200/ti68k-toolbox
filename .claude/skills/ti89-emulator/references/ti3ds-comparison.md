# TiEmu against ti3ds-pc: comparing the same keys on both

## TiEmu against ti3ds-pc: what differs is the timing, not the game (verified, 2026-12-04)

`games/fft/tools/tiemu_vs_ti3ds.py` (`make tiemu-vs-ti3ds`) loads the same test state in
both, plays the same keys and reads the battle once it has settled. On FFT's Orbonne, a walk,
the Status sheet, a camera turn and a whole AI round (eight units, random rolls) end on the
same positions, HP, CT, turn order, camera and cursor. The three false differences met on the
way were all in the script, and each is a rule for any such comparison:

- **A ti3ds `/keys` tap lasts 3 emulated frames (50 ms)**: when a game frame is slow (the
  reach being drawn, a turn starting) the press falls between two game updates and is lost.
  TiEmu's `ti-key` holds 120 ms. Hold the same time on both: `/script` with `0 KEY\n7\n`.
- **Keys right after a state load can be ignored** by the game itself (it is finishing a
  frame's work): give both sides the same delay (TiEmu gets its first key ~1 s after boot).
- **Read once the game is at rest**, not when the condition first holds: the camera glides
  for a few frames more and FFT's menu is drawn after it, so a reading taken at once differs
  by a pixel of camera and a missing menu. Wait until camera, cursor, mode and page have not
  changed for 1 s, on both.

What still differs on screen (1-6 % of the pixels) is phase: the glove and cursor blink, idle
animations, and TiEmu's window blending the two grey planes where ti3ds-pc's `/screen.png`
shows the current planes. Whole-RAM differences (2-5 KB) are frame counters, the stack and
the LCD buffers; the State itself differs only by its `tick` byte.

**Speed: TiEmu flatters, ti3ds-pc does not (measured 2026-12-04).** `games/fft/tools/walk_speed.py
OUT.gif STATE=LABEL...` times Ramza's walk from the game's own WALK mode on both (TiEmu: the
mode byte polled from its RAM with the wall clock, its LCD grabbed by x11grab, whose first
frame carries the wall clock, so the film is placed exactly) and builds a GIF, one row per build.
Same 4-tile walk, twice each: before B17's fix (7ca45a4) ti3ds-pc 1.03 s, TiEmu 0.92 / 0.92 s;
today 0.80 s and 0.77 / 0.78 s. TiEmu's cheap `movem` and shifts hid 11 % of the slowdown that
a real calculator shows. **Never judge a pace in TiEmu**; ti3ds-pc with datasheet cycles is
the reference, TiEmu only checks that the game decides the same things.
