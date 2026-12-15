# Keys: how `ti-key` types, the PC keyboard shim, key scripts in real time

## How `ti-key` works (if a key does not respond)

- Named keys (2ND, ESC, HOME, CLEAR, arrows…) = **a click on the skin** (coordinates per model in
  `CLICK_89T` / `CLICK_89`, scaled to the window size).
- Text, ENTER, F1–F5, STO, ON = **raw keycodes**: TiEmu matches the hardware keycode against its
  Linux PCKEY table (XFree86 keycodes, US layout: HOME=97, UP=98, DOWN=104…), so this works
  whatever the host keyboard layout (AZERTY here).
- TiEmu menu (right-click on the calculator): F10 = Send file, F11 = debugger, F12 = Set ROM.

## Key pitfalls

- **Playing with the PC keyboard** (the shim below): arrows = TI arrows, AltGr = 2nd, Right Ctrl =
  alpha, Shift = shift, Left Ctrl = ◆, Enter, Esc, Backspace. TiEmu 3.04 reads XFree86 keycodes and
  today's X servers send evdev ones: without the translation the PC arrows did nothing.
- **Stuck keys** (a key the program still sees held after release; FFA's hero walking alone):
  TiEmu clears a key only on its GTK release event, and loses it when the release goes to
  another window or a skin click is released off the key. `tools/tiemu-keyfix.c` (LD_PRELOAD in
  the image) replays releases the X server says happened and moves mouse releases back to the
  press point (**verified**: a synthetic press without release sticks with `TI_KEYFIX=0`, is
  released within 50 ms with the fix). Debug a game's keys by printing `rt_keys` on screen.
- **Modifier corruption (verified, Titanium, isolated TiEmu, 2026-10-14)**: TiEmu
  reference-counts ALPHA, including the implicit ALPHA on PC letters. Replaying a
  missing release then forwarding GTK's delayed release underflows that counter;
  repeated presses without matching releases leave it held. The shim now ignores
  unmatched releases and balances repeated presses while preserving GTK autorepeat.
  `rtk proxy python3 tools/check_tiemu_keyfix.py` reproduces five failures before the
  fix and checks event ordering, remapped keys, overlapping owners and skin releases
  on a private X server. Actual skin clicks show `2ND`, Shift and diamond indicators;
  raw `ti-key` codes type `fft()` correctly with the private server in French layout.
  The test leaves the user's emulator and desktop keyboard layout untouched.
- **Open-loop timing**: measure a key script's tolerance on the PC with its events shifted
  ±40 frames as well as scaled ±5 %; the run started ~0.2 s after `ti-key ENTER` returned.
  Prefer scripts whose first events need no precise timing (let enemies come to the player).
- **End a held-key demo explicitly** (Sonic, Titanium, 2026-10-05): `ti-play`
  releases all keys at the last script event, including the keys named on that
  event. To continue holding RIGHT after frame128 until frame250, append
  `250` with no keys. Headless scripts keep their final state instead: the
  same short file can win headlessly but stop early in a real-time demo.
