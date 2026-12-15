# CLAUDE.md — Games and programs for the TI-89 / TI-89 Titanium

We write programs for the TI-89 (Motorola 68000), mostly **in C with GCC4TI**, in **NOSTUB mode**
(run directly as `name()` from HOME, no kernel). Graphics: ExtGraph 2.
**ASM: very rarely, only for heavy computation, and always ask me first.** Exception: common
operations that already have a verified asm version (decompressors in `lib/`: table at the top of `ti68k-asm.md`): C code
calls that version (linked `.s`, or an `asm()` block for a few instructions), not a C rewrite.
**FFT (`games/fft`): asm by default for anything performance-critical** (user's order,
2026-12-12): a hot loop, a per-frame or per-row path, a mask/blit/copy kernel goes to asm
without asking (inline `asm volatile` with register bindings, C fallback under
`#ifndef __m68k__`, PC = TI checksum, cycles measured before/after); cold code stays C.

**Two hard constraints drive every choice: 1. performance (the strongest), 2. visibility.**

**1. Performance. The machine is extremely slow** (68000 at ~12 MHz, no FPU, no cache, 16-bit bus: ~400k cycles
per frame at 30 fps). Every design choice must be performance-driven, using everything already
measured in this project, not re-derived: the verified asm routines (`lib/`, `ti68k-asm.md`), ExtGraph
and its TileMap engine / pre-shifted sprites, the runtime primitive costs (performance §7), the
benchmarks and verdicts of `experiments/` (game-techniques §13):
- **Types**: `unsigned` whenever a value cannot be negative (signed `x % 8` compiles to a full
  division, unsigned to one AND; signed `/ 4` needs a fix-up, unsigned is one shift); the
  **smallest type** that fits for storage (arrays, tables, structs); `short` for computations;
  `long` only when the range requires it.
- **Static lookup tables instead of computing**: trigonometry, rotations, square roots,
  reciprocals, row offsets… generated with `tools/bin/ti-table` (picks the smallest type).
- **Factor code and data whenever practical**: reuse shared rules, renderers and asset records
  before adding another copy. Check the compiled modules too: a shared source file can still
  produce duplicate machine code. Keep factorizations that preserve the reviewed output and
  fit the measured CPU, RAM and executable-size budgets; performance remains the first priority.
  Pool campaign resources across all arenas, scenes and introductions in a chapter;
  classify ownership by reuse, not by the first consumer. Share physical sprites,
  backgrounds and tables through IDs/references rather than copying banks. FFT's
  mandatory shipping pass/audit and reuse rules: `games/fft/campaign/CORE_RESOURCES.md`.
- **Preserve measured cache and allocation gains**: try a remembered cache entry before
  scanning, but validate its current key because another consumer can evict it. Reserve
  scene buffers once for the active set's validated maximum, retaining every colour/depth
  plane; handle shrink, failure and reentry. Test packed buffers through their accessors,
  not an obsolete contiguous layout. FFT's regression rules and measurements:
  `games/fft/campaign/CORE_OPTIMIZATION.md`.
- **Shifts instead of divisions and multiplications**, reciprocal multiplies for constant
  divisors, never a division or a 32-bit multiply in a loop, never a float at run time
  (a float op costs ~7,500 cycles).
- Pointers instead of indexing, ExtGraph instead of AMS drawing, redraw only what changes,
  spread work over frames, cheap heuristics over exact algorithms. Measure hot paths
(`experiments/bench/`) and read the generated asm; details in
`.claude/skills/ti89-c-dev/reference/ti68k-performance.md`.

**2. Visibility.** 160×100 in 4 greys on a small, low-contrast LCD: every sprite must read at a
glance. Main sprites (hero, NPCs, enemies) get a **white outline** (mask dilated by one pixel:
free at run time, `ti68k-c-patterns.md` § sprites), contrast against the background (a busy or
mid-grey scenery behind a black/white character), no detail smaller than 2 pixels that matters.

**Dialogue portraits:** known characters must have their speaker portrait beside the
dialogue box, together with their name, in every dialogue implementation (prototypes,
intro, battle scenes and campaign). Reuse the existing portrait bank; if an identified
speaker's portrait is missing from a chapter bank, extract/adapt it rather than silently
showing only the name. Preserve the reviewed box style, readable text and fitted margins.
Anonymous speakers may use a name-only box. Trimming assets or using a separate renderer
does not waive this rule.

**Coordinate handedness:** keep a documented world-to-screen convention consistent with
the original game's observed layout. Apply it across all active maps, camera orientations
and renderers: isometric, perspective, animated turns, scripted scenes, sprite facings,
depth/cover masks, cursor movement and targeting. Fix the shared projection/conversion,
not individual unit positions; tactical coordinates and rules must remain coherent.
Validate against an asymmetric source landmark and known unit positions, including
left/right input and rotation endpoints. PC/TI checksum equality alone cannot detect a
mirror error shared by both builds. Historical controls retaining the old convention must
be explicitly labelled and must not supply assets or defaults to an active path.

## Workflow

```sh
export PATH=$PWD/tools/bin:$PATH
ti-cc -o name src.c             # build → name.89z (skill ti89-c-dev)
ti-emu start                    # TiEmu (Titanium by default; TI_CALC=89 TI-89 HW2 AMSpatch, 89u unpatched)
ti-run name.89z [data.89y]      # clean restart from the .sav, files sent at boot, run name()
ti-shot /path/x.png --lcd       # screenshot, then read the image to check
ti-mem log | heap               # live RAM, no screenshot: the tilog event ring (lib/tilog.h), AMS heap blocks
ti-mem wait x.89g               # until a transfer has landed (ti-emu start/restart already wait for their files)
TI_LINK=accurate ti-emu start   # old per-instruction link timeout; default fast link: 5-20x faster transfers, same 68000 code
                                # dev on the PC = TiEmu with the fast link (ti-run, ti-emu); the 3DS/Azahar only for QA on the console
ti-3ds push core.89g ch.89g --run 'fftstory()'  # QA on the 3DS (TI3DS_HOST=<ip>:8089) or Azahar: build as a PC-prepared state
ti-emu save NAME; TI_STATE=NAME ti-run x.89z  # a saved state (e.g. a core installed once), only x sent
ti-gif /path/x.gif 20 &         # animated GIF of the LCD (20 s) while ti-key plays
ti-play keys/win.txt            # a runtime key script played in TiEmu in real time (held keys, diagonals)
ti-view                         # LAN dashboard http://<PC IP>:8000: commit cards to stamp, captures at /images
ti-card HEAD --metrics R --film # the card of a commit/merge: numbers before/after, GIF, checks (skill ti-commit)
ti-push [NAME]                  # "pousse le build à tester": TiEmu restarted on a test state made on ti3ds-pc
                                # (no NAME: the list; FFT's set: make -C games/fft/campaign test-states)
make -C games/fft/campaign tiemu-vs-ti3ds  # same actions on TiEmu (Xvfb :99) and ti3ds-pc: same battle? (~2.5 min)
make -C games/fft/campaign ship-gate       # the merge result before any push to main: red = no push (ti-commit step 10, ~11 min; golden-refresh beside it when extractor inputs change)
ti-view --purge --dry-run       # captures older than 7 days in scratchpads and games' x/ (the server: --auto-purge 7)
ti-cycles [--arg N] [--png F] name.89z   # the program on the PC: datasheet cycles per zone (average, max), screen as PNG
make xcheck                     # runtime game: TI binary under ti-cycles = PC headless, per scenario
```

**FFT battle without screenshots:** `python3 games/fft/tools/fftmem.py watch` prints a live
battle's turns, moves, HP changes and outcome from TiEmu's RAM; `set god|fast on` toggles the
debug flags (hidden DEBUG page: Settings then [alpha]). That page's **Cast action** makes any
unit, ally or enemy, perform one of its own actions on demand -- how a combat effect is put on
screen without waiting for the AI. Saves, skips, the page: `games/fft/campaign/CORE_PACKAGES.md`.

**FFT from the disc alone:** `make -C games/fft from-iso` rebuilds every FFT data file and
both packages in an empty clone (~10 min: checks the disc hash, fetches the pinned
decompilation, builds the pinned PS1 core, ends with `tools/golden.py check` against
`games/fft/manifest/golden.json`). `make -C games/fft golden-refresh` runs it on the
committed HEAD in a throwaway empty worktree (local tools linked from the main checkout) and
re-records `golden.json` here: a generator changed on purpose moves the golden with it.
Random rolls live in `games/fft/manifest/*.json`.

**FFT campaign packaging:** `make -C games/fft/campaign packages` builds separate core and
chapter groups. `make chapter-package` in that directory reuses an existing core without
compiling it. A finished chapter marks the save, says on the world map which
`chapter-NN.89g` to install next, and keeps playing (`make handoff-check`, against the
Chapter II skeleton `make chapter2-packages` builds). Ownership, matching versions,
installation, the handover and save preservation: `games/fft/campaign/CORE_PACKAGES.md`.

**Measure cycles with `ti-cycles`, not TiEmu** (`tools/m68kbench/`): a headless 68000 (Musashi) with
the MC68000 datasheet timings (movem, shifts, mulu/muls: all verified by `test/cyctest.c`), AMS ROM
calls emulated with an estimated cost, zones marked with `bench.h` (`BENCH_BEGIN/END`, `BENCH_SHOT`
for the screen from memory). A 20-million-cycle run takes 0.05 s. Programs run under it must not
touch the I/O ports (build them with a `-DBENCH` variant; runtime games: `make cycles`, `-DRT_CYCLES`).
It also emulates the VAT (`--file data.89y`, saves written by `--save-dir`), the AMS fonts and key
scripts (`--keys`, `--frames`): `make xcheck` checks a runtime game's TI binary against the PC,
same screen checksum per scenario. TiEmu has no CLI, D-Bus or GDB to read memory, so only the
hardware paths (grayscale, keyboard, interrupts) are still checked in the emulator.

**Development flow: tests without UI, the calculator last of all.** The TI emulator is by far the
slowest way to check anything (a restart, keys typed, a screenshot to take and read: tens of
seconds per check, and flaky): avoid it at all costs. In this order:
1. **Unit tests** on the PC, headless: `make test` (`sw_step` + asserts on the state, pixel and
   plane checksums), as much of the program as possible.
2. **Real runs without UI**: PC headless runs (`--headless --keys F --frames N --shot F.png`) and
   the TI binary itself under `ti-cycles` (cycles per zone, `BENCH_VALUE` numbers, the screen read
   from memory as a PNG and a checksum per scenario; `make xcheck` for runtime games, data files
   and saves included). Compare screens by checksum; read a PNG (`ti-cycles --png`, PC `--shot`)
   only when a checksum differs or for an art review.
3. **The emulator, last of the last**: once, at a milestone or a release, and only for what the
   PC cannot run (grayscale driver, keyboard matrix, interrupts, timers, link, real archive
   and Flash, AMS dialogs). Prefer printed numbers; one screenshot at most.
   **In TiEmu, read state from RAM and logs, not PNGs**: `ti-mem wait` for a transfer,
   `ti-mem log` (the program's `tilog` events), `ti-mem heap` for memory, game decoders such as
   FFT's `fftmem.py` for the live state. A screenshot only when the look itself is under review;
   when a check needs one, add the missing log or decoder field instead.
A change is "done" once 1 and 2 pass; code that touches the hardware also gets 3, at the end.
Test on the **Titanium** (default profile); the TI-89 HW2 (`TI_CALC=89`/`89u`) only for a release.

**New games use the Portable Game Runtime** (`runtime/README.md`; roadmap:
`TI68K_Game_Development_Toolbox.pdf`): portable C against `runtime/core/rt.h`, built for the PC
(SDL) and the TI from one Makefile (`make test`, `make pc`, `make ti`, `make bench`).
- Order per game: engine first, then game design, graphics/painting last.
- Test on the PC first: unit tests (`sw_step` + asserts, no window) before any window; the
  emulator last, on the Titanium. The runtime itself is
  already cross-checked (identical plane checksums PC/TI), so game logic needs no TI run per change.
- Every game with state has an **injection door**: `game_scenario(n)` jumps to a precise state
  (`--scenario N` on the PC, `name(N)` on the TI), plus PC state files and input scripts.
- On the TI side, measure and check without UI: `ti-cycles` (cycles, screen from memory), or
  printed numbers (`make bench`, printed checksums); screenshots of drawn scenes only as the last
  step (flow above).

## Skills and knowledge

Collaboration rules (French replies, emulator etiquette, git, notes for other
agents such as Codex; `AGENTS.md` links to this file): `docs/working-rules.md`. The skills below
are plain Markdown (`.claude/skills/<name>/SKILL.md`): any agent reads the matching one before
that kind of task.

- `ti89-c-dev`: write, build and port C code. Its references are the project's knowledge base,
  **read them before writing non-trivial code**:
  - `.claude/skills/ti89-c-dev/reference/ti68k-c-patterns.md`: screen, grayscale planes,
    interrupts (auto-int 1/5, `DUMMY_HANDLER`, timer speed), keyboard (`_rowread` matrix),
    frame loop, fixed point, collisions, memory, portability.
  - `.claude/skills/ti89-c-dev/reference/ti68k-performance.md`: measured costs, optimisation
    rules, frame budget, heuristics, benchmarking method.
  - `.claude/skills/ti89-c-dev/reference/ti68k-game-techniques.md`: game algorithms that fit the
    machine (search/AI, grid puzzles, A*, 3D, raycasting, Mode 7, roguelikes, link cable, data
    encoding).
  - `.claude/skills/ti89-c-dev/reference/ti68k-asm.md`: when and how to write 68000 asm (C-callable
    `.s` recipe, register convention, cycle table, old-source idioms). Ask before using it.
  - `.claude/skills/ti89-c-dev/reference/puzzle-bobble-analysis.md`: a complete game annotated,
    with its bugs.
  - `sources/`: old reference sources (TICT tutorials, TI-Chess, TICT-Explorer, small games),
    indexed in `sources/README.md`. Read-only.
- `ti89-emulator`: drive TiEmu (keys, sending files, screenshots, saved states, pitfalls): the last step only.
- `ti-3ds`: the TI-89 emulator on the user's New 3DS (or Azahar here) from the PC: push a
  build or a state, keys, config, shots/GIFs, RAM/tilog/fftmem over Wi-Fi (`TI3DS_HOST`).
- `ti-3ds-bootstrap`: the real New 3DS from nothing: app, image and pairing over its FTP
  (`ti-3ds install`), FFT pushed and launched, the session watched (`ti-3ds monitor --fft`).
- `ti-3ds-bugs`: the bugs the user reports from the 3DS, kept for good in `~/workspace/ti-bugs`
  (outside git): collect from the console, the `REPORT.md` index, triage, reproduce, then
  `bugs verify-push` the fixes (states on the fixed build) for the console's OK/KO menu.
- `ti-port-sdl`: port an open SDL game (upstream pick, engine + tests on the PC, TI bench and run,
  graphics variants compared on screenshots, TI again, knowledge update, commit).
- `ti-port-tibasic`: remake a TI-Basic game (FFA): extraction, understanding with the guide, part by
  part and room by room, new 16-bit style engine and art, `PROGRESS.md` checkpoints.
- `ti-port-pico8`: port a PICO-8 cart (Celeste Classic…): cart decoded with shrinko8, run
  headless under z8lua for reference traces, `/grilling` on the port decisions, Lua translated
  to bit-exact 16.16 C (`assets/p8num.h`) diffed against the traces, native rendering.
- `ti-port-gb`: port a Game Boy game from its ROM (Bubble Ghost…): decompiled with Ghidra +
  GhidraBoy (headless, pseudo-C per function), run headless under PyBoy for RAM traces and
  VRAM dumps, `/grilling` on the port decisions, every routine translated to C on a flat copy
  of the GB memory (protothreads for the waits, the ROM itself as the data file), traces
  comparing whole RAM regions, a generic VRAM/OAM renderer; skeleton in its `assets/`. Big
  games (MBC, CGB: Metal Gear Solid…) take its big-game track by default: our own engine with
  the behaviour measured on the ROM, a `ROADMAP.md` of milestones, few screen comparisons
  (`reference/big-game.md`). ROMs in `roms/gb/` (local).
- `ti-port-ti83`: port a TI-83/83+/84+ asm game (Desolate…): program file read and its load
  address scored, Ghidra's Z80 processor (headless), the original run headless without a TI
  ROM (`ti83run.py`: Z80 core, LCD, keypad, interrupts, grey, the OS and shell routines in
  Python) for reference screens and dumps, analysis split between sub-agents, `/grilling`,
  the logic rewritten routine by routine in C, light tests (one per mechanic, a bot-played
  walkthrough, TI = PC by `xcheck`). Programs in `roms/ti83/` (local).
- `ti-port-md`: study a Mega Drive ROM with the headless `tools/md/` runner,
  RAM/VDP snapshots and controlled behavior traces; rebuild a small slice in
  portable C through grilling and milestones (Sonic 1 GHZ1, half scale).
  ROM art is extracted offline; performance is checked per TI frame, including
  dense particle spills. ROMs in `roms/md/` (local).
- `ti-port-snes`: the same measured, bounded approach for SNES ROMs through
  `tools/snes/` (pinned Snes9x, WRAM/cartridge RAM, PPU and video snapshots).
  First experiment: Yoshi's Island PAL, level 1-1 over five original view widths;
  portable movement and real-terrain traversal, original collision traces and
  complete PC/TI replay/cycle checks; tongue/capture/egg reserve and ROM
  scenery/animated actors, contact damage, crying Baby Mario bubble, rescue
  and ten-second countdown work; animated coins, idle poses, following eggs
  and aimed throws work.
  Second experiment: Mega Man X USA's opening Highway section, running,
  short/held jumps, wall slide/kick, shots/charge, roller/contact damage and
  outlined ROM animations; original mechanics and native PC/TI replays checked.
  Super FX is a reference dependency; ROMs in `roms/snes/` remain local.
- `ti-port-gba`: the same measured, bounded approach for Game Boy Advance ROMs
  through `tools/gba/` (pinned mGBA, scripted inputs, EWRAM/IWRAM, video-memory
  snapshots and provenance-checked states with cartridge saves). The initial
  instrumentation checks pass on local Advance Wars, Final Fantasy Tactics
  Advance and The Minish Cap ROMs; gameplay mechanics and a native port remain
  game-specific work. `games/minish/` provides a direct original Minish
  Woods study door: native walking, 56,816 offline-decoded map/metatile/type
  bytes matched to loaded RAM, and three 120-frame forest replays pass.
  Its first native traversal covers the 720x320 opening at provisional 1:1
  scale: walking, partial collisions, corner slides, slope speeds and camera;
  M2 adds original scenery, 44 outlined Link poses and canopy occlusion.
  6310 original walking steps and 400 displayed poses match; source art
  matches 16.8M RGB pixels. 3606 PC/TI hashes and 56 screens pass, peak
  frame cost is under 297k cycles. M3 adds ordinary sword swings, 40 attack
  poses and cutting all 53 bush cells: 1947 source steps and 672k additional
  oracle pixels per build pass. M3 100%/70% PC/TI checks cover
  4639/4675 hashes and 216/252 screens, with peaks under 327k/332k cycles.
  M4 adds two opening Octoroks, ordinary shots, sword kills, contact/shot
  damage, recoil, hearts and retry. Twenty original trials check608 targeted
  updates; twenty enemy poses add960k oracle pixels per build. Current
  100%/70% checks pass7521/7557 hashes and346/382 screens, with peaks under
  360k/349k cycles. Hearts keep a one-pixel white outline; nearby targeting
  and larger round balls make shots visible. AI choices and rock impact/expiry are native adaptations;
  original bouncing deflections, drops and other actions remain next.
  M5 adds the original roll (330 source updates), leaf bursts, readable cut
  earth, Octorok death puffs, original knockback poses and a four-phase damage
  flash: 2.35M oracle pixels per scale; 10002/10038 PC/TI hashes and 715/751
  screens, peaks under 359k/345k cycles; ran in TiEmu from archived banks.
  The game now runs only at 70% visual scale (the 1:1 build was retired
  after M5 as too zoomed in): 10920 PC/TI hashes and 752 screens pass,
  peak under 344k cycles; one continuous TiEmu playthrough GIF.
  ROMs in `roms/gba/` remain local.
- `ti-port-neogeo`: the same measured, bounded approach for Neo Geo MVS/AES
  cartridge sets. First preparation case: Windjammers in
  `roms/neogeo/wjammers/`; `tools/neogeo/` checks chip identities, stages a
  lossless reference ZIP and exports the big-endian 68000 program image.
  The pinned FBNeo headless runner now builds, with two-player scripts,
  RAM/VRAM/palette/status exports and replay checks. Original cold boot,
  native inputs, CPU-bus pokes and 120 exact replay frames pass with the
  local BIOS. A two-human Beach serve door, both characters' walking/clamps
  and ordinary disc trajectories pass 1882 replay frames. Exact ordinary wall
  positions, neutral contact boxes/catch classification, Beach points and
  both losing players' next serve pass another 1390 replay frames. The native
  Beach training engine in `games/windjammers/` now runs on the Portable Game
  Runtime: measured neutral movement/ordinary shots/walls/contacts/points,
  ordinary captures/recoil checked through 660 complete action steps, animated
  outlined ROM actors, adapted deflection/service/AI and a full-LCD native court
  with compact two-digit scores, a central countdown, centered numbered 3/5/3
  bands and an outlined net without shadow on plain white sand. Reference scenery decoding
  matches 41,344 original RGB pixels.
  M2b1 adds possession-dependent ordinary strength and automatic releases
  (4058 native fixture steps, 29 trials/7140 exact original replay frames).
  M2b2 adds timed stationary lifts, complete charging/recapture and powerful
  immediate returns (6704 equality steps, 78 trials/10920 original replay
  frames), including high-speed catches. Failed-preparation block flight
  remains adapted. M3a adds lobs, charged Mita/Yoo specials, airborne rebounds
  and counter windows (8573 bounded steps, 62 twice-replayed original trials).
  Normal-lob jitter is conditioned on original targets. M3b adds directional
  arcs, curved flights/wall transitions and immediate/settled returns
  (17764 equality steps, 180 twice-replayed no-write trials).
  M3c adds dash motion (48 twice-replayed no-write trials, 816 equality steps),
  a larger disc, fixed lob targets and explicit charge guidance. Twenty-nine
  PC/TI scenarios plus a replay through clock zero pass 7380 state hashes
  and 30 final screens. Powerful/special flight trails add fading afterimages
  and sparks, with six active-effect PC/TI screen comparisons. Actor planes
  are read in place from wjart.89y.
  Original RGB actor
  decoding matches 1,329,378 pixels across 1256 scenes; peak game frame is
  under the 360k budget (current measurements in the game README). Moving/other action-pose contacts, rear flight and
  remaining Beach/FIX scenery within the requested plain-floor style remain next.
- `ti-port-ps1`: study a PlayStation game and rebuild one of its mechanics small (Alundra's
  jumps and terrain heights in one room): disc read (`psxiso.py`), Ghidra's built-in MIPS on
  the executable or a RAM dump, the disc run headless (`psxrun.py`: pcsx_rearmed libretro
  core, HLE BIOS, traces, RAM diffs, states), `/grilling` first, `RE_NOTES.md` with every
  finding labelled OBSERVED / INTERPRETATION / TARGET, a behavioural model (never a
  translation), milestones on the runtime. Discs in `roms/ps1/` (local).
  **FFT has a complete byte-exact decompilation** (`sources/fft_decomp`,
  github.com/adamrt/fft_decomp, local and not in git): read it before measuring
  anything about the original's behaviour. It names every function and carries
  its geometry in a comment -- that is how the 110 "code" effect files turned out
  to be thirty parametrised generators, four of which cover 113 of them. Second case: Final
  Fantasy Tactics, the Gariland battle map read straight from the disc's terrain data and
  textured mesh (no run needed), drawn per view on the PC in four greys with its depth (ZX0, 39 KB for four views), an
  isometric engine with four camera orientations, an animated rotation and occlusion by cover
  masks from that depth (`games/fft/`).
- `ti-art-refs`: sprite banks to draw from (scenery, characters, UI/HUD/menus/dialogue, portraits),
  the pick per category for 160×100 in 4 greys; references only, redrawn, never committed.
- `fft-map-extraction`: extract FFT battle maps with the approved C2 four-grey
  treatment, source material boundaries and prop silhouettes; preserve full
  geometry/cover and validate shared framing on PC before selected TI checks.
  Its depth-budget section sorts a map into fits / cosmetic / structural and
  gives the arbitration order when one is over `FFT_CORE_DEPTH_MAX`. Its
  `references/weather.md` lists every weather and water effect already coded
  (the shipped rain, glints, ropes) and what the original does: reuse them.
- `fft-assets`: where every FFT asset lives on the disc and how to turn it into
  the TI's four greys: unit and creature sprites, portraits, UI and status icons
  from `EVENT/FRAME.BIN`, weapons, fonts, item and event text. Holds the disc
  catalogue with offsets and formats (`references/disc-map.md`), the 208-byte
  actor frame record, the quantisation and white-outline rules, and the traps
  (`units.sprite()` is human-only; a shape table can be shorter than its sheet).
  Read it before ripping new art or extending the asset builder. Its
  `references/effect-to-ti.md` is the recipe for putting one of FFT's combat effects on
  the calculator, end to end: decode it, keep the object and drop the light, read the
  camera, decide how the big shape is filled, cost it against a measured budget, and
  draw it on the real battlefield.
- `fft-debug`: take a bug seen on the calculator to its line without guessing: build with
  the SHIPPING flags first (a probe or film without them runs other code), PC probes on the
  battle, 68000 films and cycles per frame under `ti-cycles`, TiEmu reproduced by script and
  read by RAM (`fftmem.py` State, `fftwork.py` Work), why `tilog` is a last resort in the
  battle, and how to compare with an older build.
- `fft-studio`: the FFT map Studio, client-server: the user's web client
  (`fft-studio serve`, port 8091) shows each orientation's PS1 reference next to the
  shipped TI view with units, a green/orange/red light and its problems with actions,
  and takes their notes and decisions; Claude reads and answers them with the
  `fft-studio` CLI (`notes`, `reply`, `decide` = proposed, `measure`, `render`, `check`).
  It opens on the rip catalogue: all 109 maps by TI pack, with thumbnail, story, enemies,
  tags, effort and rip state (`catalog`, `next`, `progress N STATE`, `history N`).
  Records in `games/fft/manifest/maps/`; any catalogue map opens (`open N`), and the
  extractor reads its decisions (P1.1). The TI look is tuned live and auto-ranked
  (`look`, `variants`, `auto`), `apply N` builds its banks from the record, `visibility`
  measures hidden units, `undo`/`redo`. The 3DS is a second client (`serve --3ds`,
  `sync`, `push-3ds`, `fft-studio 3ds ACT`): PS1 top, TI bottom, notes either side,
  synced both ways with the web client.
- `fft-combat-checks`: what to run, and in what order, to be sure a battle's actions still
  work -- and above all that an **effect really fires**: the pool check offline
  (`make effect-pool-test`, every bank must fit the smallest map's blocks), the PC suite,
  the film of the TI binary under `ti-cycles` with a key script the game writes itself
  (`make gen-cast-keys`), and the calculator last. The layer fails in silence, so a
  measured frame is the only proof; the skill grows a row per failure found.
- `ti-commit`: commit (Conventional Commits, one concern per commit, docs delta check) on a branch
  per task, push to `github.com/sam22200/ti68k-toolbox`, merge into `main` once the tests pass.
- When you learn something new and verified about the platform, add it to
  `ti68k-c-patterns.md` or `ti68k-performance.md` (mark it **verified** if it was tested in the
  emulator).

## Hard-won rules

- Never hard-code ExtGraph colour values: use `COLOR_*` (their values changed in ExtGraph 2).
- Redirect auto-int 1 to `DUMMY_HANDLER` **before** `GrayOn()`; tear down in reverse order
  (`GrayOff()`, then timer start value, then vectors). Save the timer with `PRG_getStart()`
  (AMS default 0xCC = 19.3 Hz on both models; 0xB2 is the HW1 value).
- Grayscale games: double-buffer with GrayDBuf (no plane copies, no tearing).
- TiEmu's cycle counts are wrong for `movem` (~12 cycles whatever the register count) and
  multi-bit shifts (the 2 cycles per bit are ignored): ExtGraph/sprite/scroll/asm code looks up to
  7× faster than on hardware. Use datasheet counts for such code (performance §1), or time it with the
  16 kHz fine timer (performance §10). The HW2+ grayscale driver copies ~57 planes/s with `movem`
  (~9 % of the CPU on hardware, invisible in TiEmu): budget ~360k cycles per 30 fps frame.
- Never time with empty loops (-Os deletes them); never detect hardware from the ROM base (wrong on
  the Titanium): use `HW_VERSION`.
- Save files: unarchive before rewriting a variable (`SymAdd` keeps the archived flag → corrupt).
- Keep AMS's auto-int 5 (or chain to it) when using the link: replacing it makes `LIO_RecvData`
  timeouts block forever. Frame limiter: sleep with `pokeIO(0x600005, 0x1D)` inside the tick wait.
- Code generated or copied into RAM does not run portably unpatched (HW2: +0x40000 mirror,
  Titanium: HW3Patch): keep code in the program.
- `ngetchx()` needs auto-int 1; inside the game loop use `_rowread`/`_keytest`.
- Program size: AMS 2.xx (TI-89) refuses programs above 24,576 bytes, the Titanium does not. Keep
  data in archived data files read in place, `-pack NAME` beyond that; `malloc` big buffers
  (`-mno-bss` stores global arrays in the program file).
- Recompile old sources; old `.89z` binaries crash on the Titanium.
- Never `free(NULL)` (AMS crashes with an Address Error); statics survive between runs, so reset
  pointers to freed memory at the top of `_main`.
- Use the Docker TiEmu from `tools/bin/ti-emu`, never the system `tiemu` (the image adds
  `tools/tiemu-keyfix.c`: evdev keycodes translated for TiEmu 3.04, AltGr = 2nd, Right Ctrl =
  alpha, lost releases replayed; without it the PC arrows do nothing and keys stick).
- `ti-cc` builds with -Os plus dead-code removal and `-mregparm=5` (asm routines reading stack
  arguments need `__stkparm__`, or `TI_CC_PLAIN=1`). Build with -Os (default `ti-cc`); -O2 can be slower (it turned a 16-bit multiply into a library
  call). Check hot loops for `__mulsi3`/`__divsi3`/float helpers in the asm (`tigcc -S`).
  A `short` shared by several `(long)a * b` products turns them all into `__mulsi3`: use `muls16()`.

## Layout

- `hello/`: reference Hello World. `games/`: ported games (`puzzle_bobble/`) and our own
  (`campfire/`: Chrono Trigger camp-fire scene, TileMap + sprites, asset pipeline in `tools/extract.py`, data packed as ZX0 by `tools/pack.py`; `life/`: Game of Life on the runtime, glider start; `flappy/`: Flappy Bird ported from sdlbird with `ti-port-sdl`; `ffa/`: Final Fantasy Alternative remade from the TI-Basic `ffa_en/` with `ti-port-tibasic`, part I in progress, see its `PROGRESS.md`; `mode7/`: David Coz's Mode 7 demo, decompiled from its binary and optimised, benchmarked with `ti-cycles`, see its `OPTIMISATIONS.md`; `celeste/`: Celeste Classic ported from the PICO-8 cart with `ti-port-pico8`, room 0, its logic bit-exact with the cart run under z8lua; `mgs/`: Metal Gear Solid (GBC) on our own engine with `ti-port-gb`'s big-game track, milestone 1 = VR Sneaking Lv.01, data generated from the local ROM, see its `ROADMAP.md`; `alundra/`: Alundra (PS1) traversal, a test room (jumps, heights, ledges, depth) and the whole village of Inoa (stairs, roofs, scrolling, the game's own image and depth in four data files) on our own engine with `ti-port-ps1`, art, image and map generated from the local disc by `tools/extract.py`, see its `README.md`; `fft/`: Final Fantasy Tactics (PS1) Gariland tech demo with `ti-port-ps1`, the real battle map and its textures from the local disc (`tools/extract.py` -> `map.h`, four archived views with their depth) in four isometric orientations (F1/F5, animated turn), occlusion and Move/Jump, the Gariland battle's eleven units with FFT's stats drawn and computed from the disc (`tools/battle.py`, checked on the original run headless by `tools/oracle.py`) and their sprites (scaled 0.6), FFT's turn order (CT clock checked on the original's first 46 turns, the AT list on [APPS], 39 turns deep scrolled six at a time, enemies marked; [F2]/[F4] step the cursor from unit to unit as the source's START does), the turn menu (Move undoable, Wait with the facing, Status) and transparent outlined portrait/name/HP/MP/level details, bottom-right menus, a Status sheet of three tabs (Eqp. | Abil. | Status) on the shared unit plate, original generic names and active-unit pointer, FFT's Attack (reach with height limits, hit chance by facing, damage with the zodiac, criticals and knockback, KO; 40 previews and 400 attacks of the original as the reference), the units' abilities (what each knows drawn by FFT's rule: Dash, Throw Stone, Heal, Wish, the Chemists' items from the party's bag; checked on the original's cases and trials), KO and the end (death counters, FFT's crystals and chests, EXP / JP / level ups checked on the original, victory, defeat, the results), FFT's AI for the enemies and Delita (its scores, ranking and moves; 129 of the original's 136 AI turns played the same, its move ranges exact: canals waded, jumps) thinking while the picture stands still, with FFT's swing, throw, hit, kneel and KO poses, its original sword/dagger blades and outlined interior hit flash, measured depth-1 immersion with a light water edge and water glints, a diamond above enemies, the cursor and reach rings on each tile's real slope, a camera framing the action, every player frame within the 360k budget (the scene's copy kept while the camera stands still, a frame budget for the optional work) EXCEPT the frames that draw a combat effect, which run from the module image and peak at 418k -- accepted 2026-12-01, `campaign/COMBAT_FX.md`, [2nd] picking the higher of two tiles drawn on the same pixels and the cursor dashed behind the scenery, the original's pace measured on it (walks, blows, EXP and JP, the AI's cursor glide, preview and ability name) and the AI's camera turned when a unit is more than half hidden (read from the map's heights), the reach as FFT's tiles (white, a dark edge drawing the grid) all shown at once, [MODE] drawing them over the scenery; optional fixed close/wide perspective inspection, CATALOG configuration, high-contrast relief and native160x100 low-poly contour turns in a bounded calculator review; compact UI/weapon data with a bounded blade cache, see `games/fft/STORAGE_CLEANUP.md`, `BLADE_CACHE.md` and `TURN_EDGES.md`; optional player Auto-battle reuses the existing AI with safe cancellation; a separate native-checked management prototype provides configurable dense rosters, source equipment icons, local job previews and fitted black/white dialogue, see `games/fft/AUTO_BATTLE.md` and `MANAGEMENT.md`; its combat effects ship as an archived index of RECORDED PROGRAMS -- a list of shape calls per tick, replayed by a module image (MOD_FX) that runs from the execution zone, so an effect costs zero resident bytes and about 1.2 KB of archive and the battle starts with the layer on (`campaign/COMBAT_FX.md`); a separate archived chapter package now plays the Orbonne opening, Academy bridge and Gariland with source-camera handedness, delayed Archer Charge and shared Status/portrait storage, see `games/fft/campaign/README.md`; its world map's towns open FFT's Shop and Soldier Office from the disc's own prices, stock tiers and unit generator, and a field rolls its random formations, see `games/fft/campaign/TOWN_SERVICES.md`; its towns use the source's own ripped rooms with the shared dialogue box, menu and War Funds plate, and **every menu follows the eleven rules of `games/fft/campaign/CHOICE_MENU.md`** (rule 11: a full-screen view replaces the screen it opens from, recomposed on return, never stacked on it) (one renderer, width fitted to the labels, equal air above and below, the glove placed by `CHOICE_HAND_X`/`CHOICE_HAND_Y` and always animated, scroll triangles, pictures composed once, one `CHOICE_TAB` look for every command window, and **factor before you add**: a screen that shows what another screen already shows reuses that renderer -- one unit card, one item detail, one ability detail, one stat plate -- the plate, the tab bar and the Eqp. / Abil. pages are `games/fft/unit_sheet.inc`, shared by the management sheet, Formation, deployment and the battle's Status screen, with the shop's fitting bench on the same change emphasis: `games/fft/UNIT_SHEET.md`, and **[MODE] (the 3DS's Select) describes the entry the glove points at in every menu**: a detail panel for an item, ability, job or command set, the one help strip for a command), see `games/fft/campaign/SHOP_SCENE.md`; FFT's own item descriptions (`EVENT/ATCHELP.LZW`, uncompressed) feed one shared detail panel opened by [MODE] in the shop and in management, see `games/fft/campaign/ITEM_DETAIL.md`; full tactical+perspective native packaging remains separate, see its `README.md` and `ROADMAP.md`)
- `games/fft/CLAUDE.md`: the index of FFT's ~220 documents and its `fft-*` skills, one line
  each from the file's first heading, written by `games/fft/tools/doc_index.py` (`--check` in
  `ti-commit`). Look up an FFT subject there first.
- `games/tenchu/`: contextual perspective laboratory on the Portable Game Runtime:
  height raycasting, filled polygons, bounded room portals, software plane mapping
  and hidden-line variants, four common fixtures, sprite scaling/cache profiles.
  Local PS1 training geometry is streamed from a 29,638-byte archive bank; walking,
  jumps and ledge traversal are adapted. PC/TI framebuffers and datasheet cycles
  checked; original HW2 stock AMS launch verified in a private emulator. Full
  training fidelity, native visibility partitioning and original art remain next.
  See `README.md`, `BENCHMARK.md`, `RE_NOTES.md` and `ROADMAP.md` in that directory.
- `games/sonic/`: Sonic 1 (Mega Drive) traversal prototype: first 4.8 GHZ1 view
  widths, half scale, C on the runtime, measured original flat physics, real
  collision terrain, rigid bridge, rings, three enemy types, damage and ROM graphics
  (four greys, animated actors, white outlines). `tools/md/` runs the
  original under a local pinned Genesis Plus GX core; ROM-derived data stays
  local. Decisions and milestones: its `README.md`, `RE_NOTES.md`, `ROADMAP.md`.
- `runtime/`: Portable Game Runtime (core API, PC software/SDL backends, TI backend, `rt.mk`,
  self-tests, demo). `tools/sdl2/`: SDL2 headers extracted locally (the library is the system's).
- `lib/`: shared code to link into programs: `tilog.h` (opt-in event log read by `ti-mem log`),
  `unpack68k.s`/`.h` (ZX0, LZSA2 and LZSA1 decoders in asm, the last two in their own strippable sections; the frontier is measured in `ti68k-performance.md`; LZ4/LZ4W removed 2026-12-14, unused),
  `zx0pack.py` (ZX0 packer on the PC, LZSA1/LZSA2 use Emmanuel Marty's own `lzsa -f 1 -r` / `-f 2 -r`; ZX0 recipe in `ti68k-c-patterns.md` §10), archived proportional
  bitmap fonts (`bitmap_font.c`/`.h`/`.py`, `BITMAP_FONT.md`) and the offline SVG outline
  converter (`svgfont.py`, `SVGFONT.md`).
- `experiments/`: small verified tests (`hwinfo/`: HW version, AMS, timer values; `archfree/`: the real free archive Flash via
  `EM_survey` (TI's 2.7 MB is not archivable) and the per-variable archive overhead; `bench/`:
  micro-benchmark harness, `bench7.c` PRNGs and bit-sliced CA; `codegen/`: what C compiles to; `tables/`: table-driven rotation and
  atan2 demo; `timers/`: int-5 rate per start value; `gray/`: GrayDBuf; `keys/`: keyboard latch;
  `files/`: save-file round trips, manual and stdio; `dll/`: DLL loading per model; `errors/`: TRY/FINALLY
  and CPU exceptions; `bigprog/`: size limits, packing, data files read from archive; `heapcode/`: running code from the heap; `link/`: link timeouts;
  `sprites/`: ExtGraph mirror routines; `tilemap/`: TileMap engine + pre-shifted sprites; `fonts/`: AMS fonts read in place; `hwsync/`: LCD sync bit and 16 kHz fine timer; `demoscene/`: ideas from the pouet.net TI-68k demos measured (voxel terrain, raster wobble; `gamefx.c`: bump-mapped torch, lake reflection, twister, TV static, plasma title as GIFs), game-techniques §14; `render/`, `ai/`, `struct/`, `compress/`, `maps/`: the
  measured ideas of game-techniques §13; `bench/m7row.s`: C-callable asm example). `sources/`: old reference sources.
- `tools/ti3ds/`: TI-89 Titanium emulator for the New 3DS (TiEmu 3.04's core fetched by
  `fetch-core.sh`, PC host `build/ti3ds-pc`, `build-3ds.sh` -> `.3dsx`, Azahar via `azahar.sh`),
  HTTP control API driven by `tools/bin/ti-3ds` (push builds as PC-prepared states, states,
  keys, shots/GIFs, config) and `TI_TARGET=3ds` for `ti-mem`/`fftmem.py`: `README.md`.
- `tools/m68kbench/`: `ti-cycles` sources, `bench.h` markers, self-test. `docs/INSTALL.md`: toolchain install (Ubuntu, macOS).
- `tools/bin/`: `ti-cc ti-emu ti-run ti-send ti-group ti-key ti-shot ti-gif ti-play ti-table ti-view ti-card ti-push`, `ti-cycles` (host 68000 cycle counter, built from `tools/m68kbench/` with Musashi in `tools/musashi/`), `zx0`/`dzx0` (host ZX0 v2 packer and unpacker). `tools/pyenv/`: Python venv
  (numpy, scipy, pillow) for asset pipelines.
- `tools/gcc4ti-bin/`: installed GCC4TI (HTML docs in `doc/html/`); `tools/build-gcc4ti.sh`
  rebuilds it in Docker (GCC 4.1.2 does not build with the host gcc).
- `tools/extgraph/`: ExtGraph 2. `tools/patches/`: HW3Patch. `tools/rom/`: official OSes + AMSpatch.
- `tools/tiemu/{89t,89,89u}/`: TiEmu profiles (config, image, `.sav` state; absolute paths, do not move).
- `ti89decode.py`: TI-Basic file decoder (`ffa_en/`: the TI-Basic game it was written for).
- Local only, not in git (`.gitignore`, see `README.md`): `games/ffa_ct/` (FFA with Chrono Trigger
  sprites, an art test: `.git/info/exclude`, state in its `PROGRESS.md`), `games/bubble_ghost/`
  (Game Boy Bubble Ghost ported with `ti-port-gb`, commercial: `.git/info/exclude`, state in its
  `README.md`), `games/desolate/` (TI-83 Desolate ported with `ti-port-ti83`, freeware whose
  readme forbids redistribution: `.git/info/exclude`, state in its `README.md`), `sources/`,
  `ffa_en/`, third-party and
  generated tools (`tools/gcc4ti*`, `extgraph`, `rom`, `tiemu`, `pyenv`, `sdl2`, `tarballs`,
  `patches`, `musashi`, `shrinko8`, `z8lua`, `ghidra`, `pcsx_rearmed`), `roms/` (commercial ROMs, TI-83 programs), `tools/bin/zx0`/`dzx0`/`ti-cycles` (host builds), `runtime/platform-sw/amsfont.h` (extracted
  from the TI OS by `make`), build outputs.
- `docs/resources.md`: tutorials, game sources, sites, sprite/tileset/map sites for assets.

## Environment

Linux host with X11, AZERTY keyboard, xdotool installed, Docker available, no passwordless sudo.
