---
name: ti-port-ps1
description: "Study a PlayStation game from a local disc and rebuild a small TI-89 interpretation on the Portable Game Runtime. Use for PS1/PSX ports, remakes and reverse engineering; .cue/.bin/.iso images; roms/ps1; SCUS/SLUS/SCES executables; PCSX or DuckStation references; Alundra; and Final Fantasy Tactics or its isometric/tactical maps. Covers disc extraction, headless original-game observations, MIPS analysis, documented behavioral models, milestones, source art, native cycle measurements and PC/TI checks."
---

# ti-port-ps1 (study a PS1 game, rebuild one of its mechanics on the TI-89)

Same spirit as `ti-port-gb`'s big-game track (read `ti-port-gb/reference/big-game.md` once:
measure on the running original, our own engine, a roadmap of small milestones), pushed one
step further. **A PS1 game is never ported**: 33 MHz MIPS, 2 MB RAM, a GPU drawing textured
polygons, hundreds of MB of data on the disc, against a 12 MHz 68000 and 160×100 in 4 greys.
What we take from it is **behaviour and design**: how a mechanic feels and which rules make it
work, measured on the running game, then rebuilt as the smallest system that gives the same
play on the TI. The original guides the design; it never dictates the architecture.

1. **A disc, not a ROM.** `scripts/psxiso.py` reads the `.cue/.bin` (MODE2/2352), lists the
   ISO 9660 files, extracts the boot executable named by `SYSTEM.CNF` and decodes its PS-X EXE
   header (load address, entry). Room data, graphics and often code overlays sit in big
   archive files (`DATA/DATAS.BIN`): leave them alone unless a milestone needs them.
2. **Ghidra reads MIPS out of the box** (no extension): `scripts/psxdecomp.sh` decompiles the
   executable, or a 2 MB RAM dump taken in play (code loaded from the disc at run time is
   only there). A reading aid to answer precise questions, never a source to translate.
3. **The game runs headless on the PC.** `scripts/psxrun.py` drives the pcsx_rearmed libretro
   core from Python with its HLE BIOS (no Sony BIOS): ~2,000 frames per second, key scripts,
   RAM traces per frame, RAM dumps, save states (the injection door), PNG/GIF.
   `scripts/ramdiff.py` finds variables by comparing dumps, `scripts/psxgrid.py` measures a
   rule on a grid of teleported positions (floor heights, walls), `scripts/psxexplore.py`
   walks a room by breadth-first search over real moves (save states as nodes) to reach a
   target or find the exits, `scripts/psxgpu.py` gives a frame's real draw order (GPU log)
   and redraws it with the depth of each pixel. `--memcard` loads a memory card saved by hand in any emulator.
   The running game is the oracle.
4. **Behaviour, not code.** Every finding goes into `RE_NOTES.md` under one of three labels:
   **OBSERVED IN <GAME>** (measured or read), **LIKELY INTERPRETATION** (what it means),
   **TARGET IMPLEMENTATION** (what we build, and why it may differ). Original numbers are
   recorded, then adapted for the TI (frame rate, tile size, readability) with the reason.
5. **Simplest model that plays the same.** Discrete heights instead of continuous, a jump
   lookup table instead of a parabola, rectangles instead of collision volumes, Y + Z sort
   instead of the PS1 ordering tables, our own coordinates. Whenever reproducing the original
   and a simple robust TI design conflict, the TI design wins.

Constraints (`CLAUDE.md`): **1. performance**, **2. visibility** (white outline on the main
sprites), Titanium only, **ASM only after asking**. Answer the user in French, write files in
English.

**Reuse artwork before creating it (FFT user requirement):** before generating or
extracting a new sprite, inspect the game's existing banks for an identical or
visually close character, prop or terrain asset. Reuse or adapt a suitable match
(crop, mirror, palette or scale) before adding another stored asset. Check the
result at TI size and preserve its transparency/occlusion masks. Exact-byte
deduplication alone does not satisfy this visual search.

The general `CLAUDE.md` portrait and coordinate-handedness rules apply to every
porting milestone: known dialogue speakers need their portraits, and source
camera alignment must include every active rendering/input path. Check an
asymmetric source view before accepting placement or matching PC/TI checksums;
mirroring only the backdrop leaves sprites, depth masks and controls inconsistent.

For FFT map extraction and four-grey scenery, use
[`fft-map-extraction`](../fft-map-extraction/SKILL.md): the user approved C2
(light terrain,1px material/height boundaries and white prop silhouettes).
Keep its recipe/material identities distinct from map framing and native RAM
certification; reuse the approved style when preparing subsequent arenas.

References (read when the step says so):

| for | read |
|---|---|
| the machine as a study sees it (memory map, frame and logic rates, pad, disc layout, overlays, MIPS decompilation pitfalls), the tools and their traps. | `reference/ps1-facts.md` |
| the method: `RE_NOTES.md` layout, the three labels, how to find and measure a mechanic with the tools, stop rules, what not to study. | `reference/behaviour-study.md` |
| the questions to put to the user before any study (defaults). | `reference/grilling.md` |
| read before extending FFT jobs, deferred actions or targeting; preserves the user's twenty-job requirements and implementation status. | `reference/fft-job-actions.md` |
| §0, the tools once per machine: Ghidra for MIPS, building the pcsx_rearmed core and applying `pcsx_vram.patch`, where discs and generated files go | `reference/tools-setup.md` |
| the lessons of Alundra (finding the player's struct, story gates, reading the rule in an overlay, art from the GPU packets, one scale for everything, a whole area as the game's own image, depth from the draw order) | `reference/lessons-alundra.md` |
| the lessons of FFT (terrain from the disc, the game's own textures and units, story battles without playing, stats/AI/abilities/rewards checked on the oracle, frame budgets, the opening) | `reference/lessons-fft.md` |

## 0. Tools (once per machine)

Ghidra (`tools/ghidra`), the pcsx_rearmed libretro core built and patched with
`scripts/pcsx_vram.patch`, discs in `roms/ps1/<game>/`, everything generated in
`sources/<name>_ps1/`: commands and details in `reference/tools-setup.md`.

## 1. The disc (facts only, no study yet)

```sh
P=tools/pyenv/bin/python; S=.claude/skills/ti-port-ps1/scripts
$P $S/psxiso.py roms/ps1/<game>/<game>.cue sources/<name>_ps1/disc   # info.json, files.txt, boot exe
$S/psxdecomp.sh sources/<name>_ps1/disc/info.json sources/<name>_ps1/ghidra_out   # ~1 min
$P $S/psxrun.py roms/ps1/<game>/<game>.cue --frames 2700 --keys boot.txt \
    --shot 590:a.png,1190:b.png,2690:c.png --save play.state      # boot to the first control
```
- Check: the executable decompiles (function count ≈ the number of `jr ra`, 0 failed); a key
  script reaches a scene where the player moves; `play.state` reloads into it (`--load`).
- Write the boot key script and the frames it needs in the game's `RE_NOTES.md` § Tools: the
  injection door of the reference is that script plus saved states made from it (regenerate
  them with the script; never keep a hand-made state whose origin is unknown).
- Take a few screenshots of candidate places for the mechanic (rooms with heights, ledges):
  they are data for the grilling.
- **When the levels are plain data in a documented format** (FFT's battle maps: height,
  slope, surface and flags per tile, `reference/ps1-facts.md`), read them straight from the
  disc with `--file` and a parser in the game's `tools/extract.py`, check each field on the
  map at hand, and skip booting the game: FFT's Gariland is behind the prologue, and the
  terrain file answered every question the milestone had.

## 2. Grill (before any study)

`/grilling` with `reference/grilling.md`: what the experiment is for, which mechanic, how
faithful, the target controls, heights, collision resolution, sprite size, scrolling, the test
room, and **where the art comes from** (the disc's own graphics converted, or placeholders /
our own drawing: ask it explicitly, Alundra's user wanted the disc's art although the engine is
not a port). Questions are technical and specific to the mechanic, each with a default; challenge any
request that grows the scope and propose the smallest useful alternative. **A visual choice
(tile size, sprite scale, view) is answered with pictures, not words**: render the candidates
on the real data with units at scale (a Python mock-up of the 160 x 100 screen and of the whole
map with the screen outlined, a few minutes) and let the user pick; FFT's user turned down
three tile sizes in words, then chose among three PNGs. Record the agreed
constraints in `games/<name>/RE_NOTES.md` § Decisions (and a short summary to the user), then
go on. The grilling must not grow the project.

## 3. Study the original (static + dynamic, only what the mechanic needs)

**Look for a decompilation before you reverse anything.** A matching decompilation turns
guesswork into transcription, and for some PS1 games one exists:

| game | project | state |
|------|---------|-------|
| Final Fantasy Tactics (SCUS-94221) | [adamrt/fft_decomp](https://github.com/adamrt/fft_decomp) | **100 % decompiled, byte-exact**; `include/fft/` names every structure |

Clone it beside the work (`git clone --depth 1`, 18 MB) and grep it. It carries no game
data, only C that rebuilds the original bytes, so it answers what a format *is* rather
than what it looks like. Headers first (`include/`, with their `size_must_be_N`
assertions, which are the layout), then the source for behaviour -- an interpreter's
instruction widths, for instance, are each handler's `pc +=`.

Two rules, learned the hard way on FFT's effect files:
- **check what you derived against it rather than starting over**: a hand-read format
  that matches confirms the reading *and* the tooling around it. On FFT's effects the
  section map, the 24-byte polygon, the signed cell size and the emitter record were all
  right; three things were not, and those three were exactly the ones that mattered;
- **what you could not find is usually in a section you dismissed.** The start delay of
  FFT's effects was not in the emitter record however hard it was read: it is
  `spawn_delay` in the timeline, a section that had been written off as padding.

A decompilation is also the only honest way to settle "is this a sentinel or a colour?"
kinds of question, which a renderer can argue about forever.

Per `reference/behaviour-study.md`:
- **Find the player's variables by experiment**: dumps standing vs moving (`--dump`,
  `ramdiff.py`), then a trace (`--trace ADDR:s2,...`) while a key script moves, jumps, climbs,
  falls. Objects are structs: once x is found, y, z, velocity and state sit next to it.
  **The first struct found is often a copy** (display side, rewritten every frame): search the
  RAM for the same value, poke each copy, keep the one that makes the player move. Teleport
  with x, y **and z** (z set high: the player falls onto the floor there).
- **Maps of a rule**: `psxgrid.py` reloads the state per point, pokes the position, optionally
  holds a key, and prints ASCII maps (floor height, where a move ends).
- **Read the code that writes them**: find the stores to those addresses in `disasm.s`
  (`sh`/`sw` with the struct base in a register: search the offset), or decompile a RAM dump
  taken in play when the code is an overlay. Read to answer one question at a time (when does
  a landing happen? what blocks a ledge?), then write the answer, not the code.
- **Measure, do not derive**: jump duration and apex, horizontal reach, speeds, the height a
  jump clears, what happens against a wall, on landing, when falling, all from traces.
- **Stop** when the next milestone's questions are answered. Any subsystem that grows (combat,
  AI, scripts, menus, sound, cut-scenes): ask "do I need this for the mechanic?" and drop it.

Deliverable: `RE_NOTES.md` § Behaviour, a concise description of the mechanic (OBSERVED,
INTERPRETATION, TARGET per point), plus the original numbers in a table with how each was
measured (the psxrun command).

## 4. The model, then milestones on the runtime

- Write the model in `games/<name>/README.md` (structs, units, per-frame order, the jump
  table, the height and collision rules) and a `ROADMAP.md` of small milestones, each one
  playable and tested on the PC before the next (Alundra's are in `reference/grilling.md`
  § Milestones). Build with `include ../../runtime/rt.mk` like the other games.
- Engine first, presentation last: debug rendering (rectangles, outlines, height numbers, a
  text overlay of x, y, z, ground, vz, state, tile) until the mechanic is right, then the
  16×16 presentation.
- **Art from the disc** (when decided): dump the VRAM in play (`psxrun.py --vram F:vram.bin`),
  find each sprite's texture page, CLUT and UV in the GPU packets the game builds in RAM (or
  by eye on the VRAM PNG), decode 4/8-bit textures with their CLUT, convert to 4 greys, fit to
  the target size, with a white outline; a build tool regenerates it from the local disc
  (`games/<name>/tools/extract.py`), output gitignored, as `ti-port-gb`'s big-game track.
  Recipe that worked (Alundra, `games/alundra/tools/extract.py`): play key sequences from a
  state (walk each direction, stop, jump) and, **every frame, read the character's packets
  from RAM** (textured quads GP0 0x2C-0x2F filtered by its CLUT; the tag word before gives
  the length): each new set of parts is a pose, with its layout (characters are often
  several overlapping quads) and its timing (frames per image). Compose from the VRAM dump,
  anchor at the feet (bottom centre of the lowest part). Scaling ~0.5: map the 16 palette
  entries to 4 greys **by hand** (by material: hair, skin, cloth, outline) then take a vote
  per target pixel over its source area; averaging luminance gives mush. Scenery: 16 × 16
  cells of a clean rendered frame (`psx.image()`), two greys by a luminance percentile,
  grey pairs chosen per surface in the game.
- **A purpose-built test room**, designed to exercise every rule (open ground, each height,
  a reachable ledge, an unreachable one, a drop, corners, narrow passages), not an imported
  original room. An approximation of an original room is an optional last milestone:
  read the game's height map from RAM (its cell size, height unit and wall flags found in
  the floor code), resample a screen-sized window to the target tiles in the build tool
  (the most common cell per tile; Alundra: `games/alundra/tools/extract.py` `room_levels`),
  and expect to compress: real rooms are rarely built like a test room.
- **Render budget from the first milestone**: a room of raised blocks drawn as rectangles
  every frame cost 381k cycles on the TI (Alundra milestone 3, over the ~360k budget); the room
  is static, so compose it once into a background (`rt_light`/`rt_dark` pointed at two
  `RT_PSIZE` buffers, as `games/desolate`), copy it each frame (u32 unrolled), draw the
  player, then redraw only the tiles in front of the player's row that overlap it: 68k, same
  pixels (xcheck checksums unchanged).
- Tests (`make test`): unit tests on each rule (`sw_step` + asserts: a jump's z per frame, a
  landing on each height, blocked by a ledge one level too high, a drop, walls on both sides of
  every edge, corners, collision during ascent and descent), key scripts that walk the test
  room (one winning route over every ledge, one that fails a too-high ledge), the injection
  door (`game_scenario(n)`: the player placed at each test spot).

## 5. PC, then TI without UI, then the emulator once

As `ti-port-gb` §5-8 and the big-game track: `make pc` (SDL, feel check side by side with the
original running in a windowed emulator if needed), `make cycles` under `ti-cycles`,
`make xcheck` (TI = PC per scenario), budget ~360k cycles per 30 fps frame with grayscale; one
review PNG per milestone; the emulator once at the end (`ti-run`, one screenshot or printed
numbers, a demo GIF with `ti-play` + `ti-gif`; the route made of wall stops, not timed to the
frame). No comparison against the PS1's screens: the presentation differs by design.

## 6. Conclude, knowledge, commit

Report (French): what was learnt from the original (the behaviour summary), what the target
does differently and why, tests, cycles per frame, `.89z` size, limits. Update
`games/<name>/README.md`, `RE_NOTES.md`, the root `README.md` and `CLAUDE.md` layout, verified
platform facts in the knowledge base, a lesson below, then `/ti-commit` (our code and notes
only: nothing extracted from the disc).

## Lessons

Per game, in `reference/lessons-alundra.md` and `reference/lessons-fft.md`. The rule that
applies to every port:

- **Scale as a parameter**: keep every size and speed in one macro of the reference scale
  (`SC(v)`), computed in `long` (`int` is 16 bits on the TI: `128 * 22 * 42` overflowed and
  only the TI binary differed, caught by `make xcheck`).
