# Sending files, saved states and big banks: transfer limits and pitfalls

## A long `-send` path aborts TiEmu (verified, 2026-11-26)

`ti-emu start FILE` with **one** file passes that file's absolute path to
`-send=`; with **two or more** it first merges them with `ti-group` into
`tools/tiemu/<calc>/send.89g`, a short path. So a single big group deep in the
tree aborts the emulator before it maps its window, and the only symptom the
script reports is `no window after N s ('Set ROM version' dialog?)` -- while the
container, run with `--rm`, has already vanished, so `docker logs tiemu` answers
`No such container`. Run the same `docker run` without `-d` to see the real
message:

```
*** buffer overflow detected *** : terminated
```

Measured here: `/home/.../games/fft/campaign/x/build-packages/fft-core.89g`
(77 chars) aborts, the same file copied to
`/home/.../tools/tiemu/89t/core.89g` (53 chars) sends fine. This is the same
TiEmu limit as the 2026-11-07 private-mount note below, reached from the other
direction. **Copy a lone group next to the profile before sending it**, or pass
two files so `ti-group` shortens the path for you.

## Transfer pitfalls

- **Short private mount paths (FFT, isolated Titanium, 2026-11-07):** this build
  of TiEmu aborts with a host buffer-overflow error when a deeply nested QA
  directory is used directly for HOME and `-send`. A short container alias
  (`/tmp/fftqa`) for those paths runs the same group. Keep the OS image path
  referenced by the copied `.sav` valid, with a private image overlay. Do not
  infer a precise path-length threshold from this observation. Wait until the
  `Sending var(s)` window disappears before typing; the700KB archived group
  takes over a minute here, and its progress dialog can obscure the LCD.
- **Saving a state** (`ti-emu save`, 2026-11-08): a path typed into the GTK chooser was mangled by
  autocompletion (a folder duplicated, a leading `=` kept): the script types a bare file name and
  moves the saved file. A state holds the RAM and the archive, so a core installed once survives
  every `TI_STATE` restart; rebuild the state whenever the core changes.
- **Large data banks must be archived** before the run: ~150 KB of banks left in RAM made
  the TileMap and GrayDBuf allocations fail (no scenery, HOME showing through every other
  frame). `Archive a,b,c` at HOME after the boot transfer (wait ~20 s for it), then run.
  **More banks than free RAM** (Minish, Titanium, 2026-10-09: 247 KB of banks): set the
  variable attribute byte (offset 0x3C+13 of a single-variable file) to 3 in scratch copies;
  AMS then stores them straight into the archive, and one boot `-send` group carries the
  program and every bank (verified: all received, game ran from them).
- Big files take seconds to transfer (60 KB ≈ 8 s): the next `ti-send` right after fails with
  "the file chooser did not open". Wait ~10 s after a big file, and retry once.
- The calculator RAM fills up after a few 30–60 KB test programs: a send then silently does not
  arrive (`getType(name)` answers "NONE", running it gives "Program not found"). `delvar` old tests, or `ti-emu restart` (the saved state has none). A refused send shows in
  `docker logs tiemu` as "hand-held returned an uncaught error", and the calculator then ignores keys
  for a while.
- A program ended with `ngetchx()` is still waiting after its screenshot: press ESC before the next
  `ti-send`, otherwise the file chooser does not open.
