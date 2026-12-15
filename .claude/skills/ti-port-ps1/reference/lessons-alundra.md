# Lessons from Alundra (the first study of this skill)

- **Alundra** (`roms/ps1/Alundra (USA) (Rev 1)/`, SLUS_005.53, Matrix Software / Working
  Designs 1997; first test of this skill, tools verified 2026-10-04): one MODE2/2352 track,
  19 files, the boot executable 1.2 MB loaded at 0x80020000 (entry 0x80036044) of which only
  ~130 KB is code (Ghidra: 547 functions, 0 failed, 43 s); `DATA/DATAS.BIN` (104 MB) holds the
  rest. The HLE BIOS boots it; headless at ~2,000 frames/s: START at 600, 900, 1200 (logos,
  title, START), CROSS at 1500-2400 (intro text) reaches the ship prologue at frame ~2700;
  a state saved there reloads.
  First study (same day, ~1 h): the player's physics object at `801ac7e0` (x, y, z 16.16, vz)
  found after a display copy at `80133990` that ignored pokes; the jump read off one trace
  (vz 5.0, gravity 0.5, apex 27.5 px, 60 Hz logic, full air control); the floor map on an 8-px
  grid by teleporting (heights in multiples of 16, ramps, blocks not aligned to the 16-px
  graphic tiles). The ship's deck was a poor place for ledge tests: railings and cabins are
  walls separate from the height map and hid the ledge rule. Pick a place with plain steps.
  Advancing the story headless is the slow part: SQUARE talks, any other button closes a
  text box, but the prologue's next door was out of reach of every walk the search tried
  (5,000 positions). Teleporting by pokes froze the player near walls (stale collision
  cells). A save made by hand in a windowed emulator (`--memcard`) is the cheap way past
  story gates; automated play only for short, known sequences.
  **Reading the rule in the code won** (~30 min): the executable is only a loader, the field
  engine is an overlay; a RAM dump decompiled with every prologue as a seed
  (`psxdecomp.sh ram.bin OUT LO-HI`, 1,428 functions) showed the player as object 0 of a
  global array, so grepping the globals' names and then the struct offsets (`sw ...,0x138(`)
  led to the floor sampler, the vertical step and the wall test in four functions. Then
  **synthetic test geometry**: poking map cells (height, flags) next to the player verified
  the rule in five runs (walk/jump into +16 and +32), no need to find such a place in the game.
  Corners (milestone 5): the resolver's switch on the facing direction gave the corner
  rounding (one front corner blocked → a sideways nudge of ~1/3 the walk speed, both → stop),
  verified with one synthetic cell straddled by the box; target: a 4-bit corner mask and a
  1 px nudge, ~2k cycles per frame more on the TI.
  Art (milestone 6, ~1 h): Alundra's whole sheet sits in VRAM at page (320, 256), CLUT
  (192, 497); the scenery is 24 × 16 4-bit sprites in layers. 36 poses read from the packets in
  4 sequences, 0.48 scale to 20 px tall at the game's proportions (~11 wide), readable with
  the outline; extraction 24 s. Render 55k cycles per frame with sprites and textures.
  A memory card save got past the story gate: the user's `.gme` (DexDrive; `psxrun.py
  --memcard` keeps the last 128 KB of any header format) loaded through CONTINUE and the
  save-book room in ~5 runs; the house it starts in took `psxexplore.py --all` (every exit
  saved with a picture: the stairs came first, the door was on the floor below). Outdoor
  scenery (grass, retaining walls) reads far better in 4 greys than the ship's planks: take
  the scenery from the place that has the terrain the mechanic is about. The shadow matters
  to the user as much as the sprite: measure it (size, offset to the feet, in the air) and
  draw it as a one-grey darkening, the PS1's semi-transparency.
  **One scale for everything**: the user judged the speed against Alundra's body, not the
  tiles. Pick the sprite's scale (here 22 / 42 = 0.524) and scale every measured distance
  and speed by it (walk per axis, keeping the game's slower depth axis; jump apex; level
  height; corner nudge); "same tiles per second" on tiles drawn larger than the sprite felt
  1.4-2× too fast. A shadow must also stay readable on every floor: measure the greys under
  it and pick the drawing (two greys darker on light floors, black with a light ring on dark).
  Scale sprites into a wide canvas anchored at the feet, then cut each image to its own
  16-column window and keep the offset: the game's images sway around the feet, a fixed
  16-wide box clips them. Look for idle animations (Alundra breathes: 40/10/4 frames) by
  standing still a few hundred frames and logging the poses. Milestone 7: restore only the
  player's last rectangle per hidden plane (two alternate) instead of copying the room: render
  84k → 36k cycles; prove it with a frame-by-frame checksum test against the full copy.
  TiEmu needs an X display: a session without one (no `/tmp/.X11-unix/X0`) cannot do the
  emulator step; leave it for the user's desktop.
- **Original rooms are not test rooms** (Alundra milestone 8, 2026-10-04): the village and the
  ship have no +1 steps, only terraces 3-4 units apart joined by stairs (ramps); the +1 jump
  serves objects and puzzles. A 3-level engine without ramps can only compress them (terrace
  2, stairs 1, ground 0: the retaining wall stays unclimbable, the stairs become jumps): find
  that out from the map before promising a faithful room, and ask which compromise. Keep the
  highest level out of the screen's first rows (a level-2 tile in row 0-1 puts a 25-px player
  above the top of a 100-row screen).
- **A whole original area** (Alundra milestone 9, 2026-10-04): resample the game's height map
  in the build tool, then sort its values by how many tiles hold them (terraces) before
  mapping them to levels: the rare heights are objects or roofs. Height maps mix the solid
  and the walkable (Alundra: roofs and stairs are both slope cells; a stair joins two
  terraces, a roof does not). For the look, paste the game's screens into one image of the
  area (teleport over a grid, each screen placed by its camera = the player's position minus
  his feet on screen, read from the GPU packets) and classify or cut textures from it.
  **To look like the game, show the game's own image** (Alundra's village, 2026-10-05):
  textured blocks on a simplified map never did. Paste the screens (keep only those where the
  player's pose is the same in both GPU packet buffers and the camera has not moved for a few
  frames; move the other objects out of the map each frame: the NPCs vanish), take the
  median of several screens per pixel (the player vanishes), scale by the sprite's scale
  (area average), 4 greys by luminance percentiles, smooth only the noisy material (grass).
  Then the collision must use the game's true heights (a level = the game's unit × scale,
  kept exact in 1/16 px), or the image and the floor disagree on the high terraces. The
  image is big (656 × 494 × 2 planes: two 40 KB data files, read in place); the view is copied
  from it each frame shifted to any pixel (~150k cycles in C), and the image again over the
  player where tiles in front cover him (one span per tile column).
  **Depth from the game's own draw order** (Alundra milestone 10, 2026-10-05): the GPU packets
  left in RAM are a mid-frame mess (two buffers, half-linked chains); log what the GPU really
  executes instead (`psxgpu.py`). Alundra redraws everything every frame through one ordering
  table whose entry is 16 × the map row + 5 or 6 for the scenery and + 10 for the player (z
  plays no part): each pixel's entry, stitched like the colours, says which map row drew it,
  and the player is behind what a row in front of his drew. Stored per image byte (the
  frontmost row as a threshold + the mask of its pixels: two more data files), the cover is
  exact to the pixel (trees, fences, house corners) for ~40k cycles. Check the image and the
  collision share their z origin: a game height of 1 unit for the TI's level 0 shifted the
  whole picture half a tile against the player. Hole-fill the pasted image (teleports that
  land in a wall or never settle leave gaps): try points around each one not seen yet.
  For the TI's LCD, flatten the commonest ground (the grass by hue, saturation and a low local
  deviation: foliage is greener, lighter and textured) to one light grey, make the paving
  white only where the depth says a terrace floor drew it (not the slate roofs), and drop
  lone pixels. **Roofs**: check the game before walling what looks solid (Alundra: a roof is
  an unflagged cell, the player dropped on it stands and walks there).
  A first version (milestone 9 before) drew the world once with the game's own tile drawing
  (`games/alundra/tools/bake.c`, `-DBAKE`), cut into 16 × 16 tiles for `draw_tilemap`: the
  same pixels, ~80k cycles for the view, but only for a world drawn from tiles.
