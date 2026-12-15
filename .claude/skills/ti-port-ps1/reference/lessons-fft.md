# Lessons from Final Fantasy Tactics (the Gariland demo, milestones 13-21, the opening)

- **Final Fantasy Tactics** (`roms/ps1/Final Fantasy Tactics (USA)/`, SCUS-94221, 2026-10-09;
  `games/fft/`): a tech demo of the Gariland battle map, not a mechanic of the player. The
  study was the terrain file alone (MAP022, 10 x 15 tiles, heights 0-10, slopes, canals,
  sloped roofs), extracted at build time; the user asked for the real map but our own art.
  Grilling by pictures: three tile sizes rendered on the real map with units (24 x 12 picked,
  1 h = 6 px, FFT's own height ratio). Engine: world tiles turned into view tiles and corner
  heights renumbered per orientation (units and rules stay in world coordinates, so a turn
  cannot move anything); each view composed once back to front by diagonal into its own
  320 x 218 scene (the four at the first frame, 1.6 s, 70 KB; a one-buffer fallback);
  per frame the camera window copied (131k) and the units drawn through **cover masks** (the
  front tiles' masks in the sprite box, made once per position: 44k for three units instead
  of ~400k redrawing the front tiles each frame); the turn as three flat-polygon frames at
  half resolution (2.1 M each: polygon rows cost ~600 cycles in C, the limit of this design).
  Every hidden-unit claim was a number before a picture: the test counts the unit's visible
  pixels (frame with it minus frame without it) per view, and `fft_test --find` lists the
  tiles hidden in one view and seen in another to place the demo's thief. Static arrays
  count against the 24 KB program limit (`-mno-bss`): allocate the work buffers.
  The runtime gained `K_F1` / `K_F5` (TI, SDL, key scripts, `ti-cycles`, `ti-play`).
  Emulator: `ti-run` typed `fft()` correctly on Xvfb where `ti-key` scrambled it (`fftbc`); the first frame's composition shifts an open-loop `ti-play` script
  by ~50 frames and keys pressed during a turn are dropped: leave wide gaps.
  **Show the game's own textures before settling on drawn art.** Asked why our roofs were
  striped, we drew three roof variants, then the user asked for the real textures: the map's
  mesh (vertices, UVs, palettes, a 256 x 1024 4-bit texture, all in the same map files)
  drawn with a numpy depth buffer in our projection, 4x supersampled, 4 greys by luminance
  percentiles of the whole map, set next to our version at the same camera
  (`x/real_vs_ours.png`). Speckled as it is, the user preferred it at once. It became the
  scenery: four views made on the PC (1.5 s), each a data file of the scene's two planes plus
  its **depth per image byte in two layers** (the two frontmost tile diagonals and their
  pixel masks; one layer missed a house behind its neighbour in the same byte, two are exact
  for 97.5 % of the bytes), archived and read in place. Cover masks and reach rings come from
  that depth; the calculator composes nothing: program 24.0 → 16.7 KB, RAM 70 → 17 KB, start
  1.6 s → none, walking frame 370k → 237k, selection 3.8 M → 0.56 M. A view drawn offline
  with its depth beats a scene composed on the calculator whenever the scenery is static.
  209 KB of archive was too much for the user: tiles deduplicated did not factor (FFT paints
  every face: 616 of 686 tile sprites unique, 601 with 180-degree / mirror flips; 0 and 180
  degrees see opposite walls), ZX0 did: 52 KB → 9-10 KB per view (image 5.5 KB, depth 4.3),
  38.9 KB in all, one view unpacked into RAM per turn with `zx0_asm` (41 cycles per byte,
  0.18 s), screens unchanged. Measure the packer on the real data before designing a
  dictionary.
  Data files bigger than the free RAM go straight to the archive at the transfer
  (attribute byte 3); `ti-run`'s typed command was lost while 209 KB were still arriving:
  type it again once the transfer is over.
  **The game's own units** (FFT, 2026-10-09): battle sprites need no run: `BATTLE/<name>.SPR`
  (16 palettes, a 256-wide 4-bit sheet) and the shared `TYPE1.SHP` (frames as up to 8 sheet
  tiles placed from the feet) and `TYPE1.SEQ` (idle and walk timings); formats from
  FFTPatcher / TacticsTemplateG, checked on the disc. FFT draws two directions and mirrors
  them for the other two (a 256-byte bit-reverse table at draw time). Take the scale from a
  capture of the game against a **geometric** ruler (a canal one tile wide: unit 0.9 of a tile
  width), not textures (doors and windows gave 0-30 %): 0.6, not 0.5. A face 7 px wide loses
  its eyes to any vote (FFT draws them in the outline's colour, 2-3 px apart): find each eye's
  pixel group in the source and place it on its own, a skin pixel between. Hidden units: draw
  only their contour over the building (the mask eroded twice on the covered rows, no
  projection). Teams in 4 greys: an arrow above enemies read at a glance; outline variants
  (inverted, dotted) needed a second look. Water: glints on the visible water pixels (the
  view's depth), chosen once per view, ~13k cycles a frame. 6 KB of sprites put the program
  at the TI-89's 24 KB limit: move them to an archived data file early (`RD16` reads them
  big-endian on both targets).
  **A story battle without playing the story** (milestone 13): the game picks its scenario
  from script variables (`CURRENT_EVENT`, `NEXT_SCENARIO`), found by name in a community
  decompilation (`adamrt/fft_decomp`, cloned in `sources/`); writing them every frame from
  the new game's birthday screen until the game moves on loaded the scene before Gariland,
  where the recruits join, and the battle followed (Orbonne skipped). The core is
  deterministic: one script (`games/fft/tools/oracle.py`, 30 s) rebuilds the state at the
  first player turn, RNG included; keep it a single process (a state saved and reloaded
  between steps gave a slightly different battle). FFT USA confirms with CIRCLE. The AI
  writes trial positions into the real unit records while thinking: trace between turns.
  **Stats from the formula, checked on the oracle** (milestone 14): the decompilation gave the
  draw and stat functions (raw stats of 24 bits, growth, job multipliers, equipment); a Python
  model of them (`tools/battle.py --check`) read every unit's raw stats, job and equipment from
  the oracle's RAM and matched all eleven units' HP, MP, Speed, PA, MA, Move and Jump at the
  first try; the same raw values, written into a fixture, test the C (`oracle.h`). Random
  values cannot be compared one by one: check ranges and candidates on the oracle, then
  distributions over many seeds in C. Eleven units instead of four cost 260k: skip units
  off screen, keep each cover mask until its unit moves, store the mirrored frames so the
  TI draws a unit straight from the archived file (`RtSprite` planes are `const void *`:
  `light + 26` moves 26 bytes, not rows; only the TI path used it, `make xcheck` caught it).
  **Long traces by handing the player's side to the AI** (milestone 15): clearing the units'
  player-controlled flag (FFT: team byte bit 0x08, poked every frame) lets the original play
  the whole battle alone; 40 turns in 20 s, KOs included, logged when the turn flag rises on
  the turn unit. The rule read in the decompilation (FFT's CT clock) then matched every turn's
  unit and every unit's CT at the first try, fed with the original's per-turn CT bonuses
  (derived from consecutive snapshots). Text drawn every frame cost ~40k cycles in the HUD
  (ExtGraph fills and ROM `memcpy` have a high fixed cost): cache the HUD strips and copy them.
  **Menus and panels** (milestone 16): a 1300-frame battle run under `ti-cycles` with every
  player turn through the menu, read through the `max` lines (each zone's costliest call),
  found the frames over budget at once: a status window of AMS text (~30k a line: draw one
  part per frame), a panel whose text was turned a quarter pixel by pixel (78k: turn the
  names once at the start and keep the digits as an already-turned table, 21k), and the scene
  remade at every change of mode (130k: only when the reach rings change). Sideways panels in
  the bottom corners (the user's Metal Gear Solid: Portable Ops reference) keep the map's height;
  a cache that skips a turn's first frame must reset its flag when nothing changed, or a
  change undone before the redraw stops every later one.
  **Formulas against the game's own preview** (milestone 17): a sub-agent read the attack's
  formulas in the decompilation (~5 min) and FFT shows its prediction (hit %, damage) in RAM
  before confirming: poking the attacker's and target's stats, weapon, signs, sexes and facing
  into the two units of one fixed situation gave 40 exact checks in 40 s, and 400 executed
  attacks (each after a different number of cursor moves: every preview draws rand()) gave
  the miss and critical rates in 9 min. Units could not be moved by poking their x / y (the
  game finds a target through its own tile map): poke stats, not positions. The poses came
  from the sprite's `SEQ` file read as (frame, ticks) pairs from 0x406 (hit, swing, kneel,
  lying), not by eye on the 182 frames. Dropping 4 rings by copying the whole scene put an
  attack's first frame at 437k: put back only the rings' boxes when they are few.
  **Abilities by poking the user's skill sets** (milestone 18): giving Ramza another primary
  and secondary skill set and their learned bits in RAM made FFT list them in its own Act menu,
  so one unit and one target served every ability (13 cases in 15 s, 600 trials in 10 min).
  A status poked only in the unit's current set did nothing to a cure: the removal checks a
  second copy (`inflicted_status`); poke both. Some costs land seconds after the visible effect
  (Wish's HP cost to its user ~5 s later): wait long after an action before reading RAM. Read
  what each unit actually knows before scoping (the learn rule left Accumulate and Yell
  unlearnable at Gariland). The `rtk` grep wrapper prefixes line numbers: use
  `rtk proxy grep` when its output is written to a file.
  **Rewards from a handful of actions** (milestone 19): EXP, JP and level-up rules read in the
  decompilation, then six actions from the same state (one poke each: the target's HP to 1 for
  a kill, the user's EXP to 95 for a level up) with every unit's EXP, level and JP slots dumped
  before and after (7 s) checked them all, the JP share to allies included. Random rules with no
  RNG fidelity (crystal or chest) need no run: the code's mask gives the odds. A new drawing
  path must be reached by an `xcheck` scenario or key script: a crystal drawn only on the TI
  hit a GCC4TI miscompilation (a `(u16)` product under a range test folded to a wrong odd
  constant, an address error) that the PC and the unit tests could not see.
  **An AI checked turn by turn** (milestone 20): the decompiled AI (108 `battle_ai_*` files: a
  sub-agent's report, then each rule re-read) runs the real engine per candidate; ours scores
  what an action changes. The reference: the original's own AI turns logged with every unit's
  state at the turn's start (the battle, then built situations from one state with HP and
  status pokes, each replayed 12 times by delaying the last key: other draws) and our plan
  computed from each logged state with the original's units (stats, Brave, signs, what each
  knows) loaded: 129 of 136 the same action. The mismatches pointed at the engine, not the AI:
  measuring the original's move ranges (tile byte 5's destination mark, read once the help
  box is closed; a fresh state load per range, menus are fragile) showed the canals walkable,
  so a map flag read at milestone 11 was wrong, and fitted water costs and a lower jump height
  that the code reading had missed; probing the AI's own workspace frame by frame (its grids,
  candidate tiles, ranked actions) settled the rest (a thrown item needs a clear line; a target
  is used up only once really tried). Statics-free AI work must fit the frame: on the TI a
  turn's thinking (~1 M cycles even optimised) only fits with the picture standing still (no
  animation, the frame not drawn once two frames in a row have the same checksum), a bounded
  step a frame. A struct of `u8` tables with an odd size put the next buffer at an odd address:
  an address error only the TI binary hit (`make xcheck`).
  **The presentation read off the running game** (milestone 21): to know which pose and which
  hit effect an action uses, play it from a state and keep a cropped picture every 2-3 frames
  in one sheet (the camera moves: crop on the actor, then on the target); the poses' frame
  numbers then come from the animation file (`TYPE1.SEQ`'s records), not from guessing on a
  contact sheet of every frame. The budget work: measure every frame of a long self-playing
  battle per state (a `BENCH_VALUE` per frame: state and cycles), not averages: the averages
  hid 590k frames; the fixes were a screen-aligned copy of the scene kept while the camera
  stands still and a per-frame budget delaying the optional work.

### FFT opening / multi-level source stats (2026-10-18)

Verified on the original headless US run and the native 68000 model (not TiEmu):
`games/fft/opening/` shares the existing tactical engine for Orbonne. Source unit
raw stats at +0x72 are already level-grown; a level-1 oracle alone does not prove
that a runtime model can ingest level-9 raw fields directly. Invert each integer
growth step exactly offline before a model which recomputes growth from a base.
Read source resolved sprite IDs/file extents rather than guessing filenames from
job identities (guest Gafgarion maps to H61.SPR here).

For small scripted scenes, deduplicate only required poses, canonicalize mirrors
and keep one decompressed frame per actor. Preserve masks/interior planes when
packing: silhouettes must remain the same shader. Cache scene coverage per
position; a seemingly tiny 16-pixel-per-row visibility loop cost the opening
~0.9M cycles. Reuse inactive UI buffers for dialogue/Status, invalidate their
owners on return, and budget a bounded number of pose misses/text preparations
per frame. `history/opening/BENCHMARK.md` records the measured savings and the remaining
outlier frames. PC presentation GIFs are explicitly not hardware FPS evidence.
