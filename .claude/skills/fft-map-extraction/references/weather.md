# Weather and ambient effects: what is already coded, and where

**Read this before drawing any weather, water or ambient effect for FFT.** Several are already
shipped and were picked by the user from proposals. Reuse them; do not redo them. A new
effect is proposed as two or three versions for the user to pick, with the cycles per
frame beside each, the way rain (E2) and the falls (E5) were chosen.

## Rain: shipped (the user's pick E2, 2026-12-06)

- **The look**: 24 black streaks, 1 x 2 px, falling straight down, drawn **over the
  battlefield and its units, under the menus**. The user chose 24 drops, not the
  original's 32 pairs.
- **Code**: `games/fft/rain.inc`, included by `fft.c` and called once a frame; the scene player's too
  (`campaign/scene.c`, a stage record's `"rain"`: Dorter's scene 021).
  - Since 2026-12-14 it is also the Studio's effect **77 "Pluie droite"**, rain's own effect
    (`SURFACE_FX.md`, "The straight rain is an effect").
  - While the surface layer runs, the battle-start draw decides whether it falls.
  - A scenario storm draws 66b (slanted rain and lightning) instead; snow draws 48.
  - It keeps no state: each drop is a function of its index and the frame clock.
  - Drop i stands in column 3 + 67 i (mod 160) and falls 5 + (i & 3) rows a frame, from row
    37 i, over a 128-row cycle with 14 rows above the screen.
  - The column step was 53 at first. It bunched the drops into three bands, which the 3DS
    reported as KCK_02; 67 covers the whole width (`a8d1c3c`).
- **Cost**: 68000 asm (`bset` on memory, no table): 6.0k cycles a frame on average, 6.4k at
  most. `make -C games/fft rain-test` checks the asm against its C on all 256 frames, under
  `ti-cycles`.
- **When it rains**: the scenario's weather is ATTACK.OUT byte 3 (`attack_scenario_t`).
  `tools/chapter_desc.py` keeps it in the encounter descriptor's `SOURCE_MAP` high byte
  (`c486f80`). `RAIN_ON()` is true for 2 (rain), 3 (storm) and 4 (strong storm): the
  storms draw the same rain, with no lightning yet. Orbonne's opening battle is 2;
  Gariland is 0.
- **Checks**: `make -C games/fft/campaign rain-check-test` (`check_rain.c`): rain on at
  Orbonne, off at Gariland, the source maps unchanged.
- During the AI's thinking (one frame in four), the rain steps by jerks like the rest of
  the picture.
- Docs: `games/fft/README.md` (Rain); card `9d657bc` in ti-view.

## Still water: shipped (A, the glints)

- White 2-pixel glints on a lattice of the scene, sliding 2 px right every 8 frames (a
  current). Only the positions the view shows are kept, once per orientation
  (`make_glints`, about 100 per phase). They are drawn after the view copy, about 13k cycles.
  See `games/fft/README.md` (Water).
- Pace is part of the look: at Igros the glints step every 16 frames, because the basins
  are near-still.
- Units standing in water (depth 1) lose their lower legs and shadow, with a light surface
  edge, including when wading and in wet blows (milestone 27, `x/m27_water.png`).

## Falls: built for Igros (C, the swaying ropes, E5)

- White ropes on light grey, on the light plane only. They cost 18.8k cycles on the frames
  where they move (one in two), 9.6k on average.
- Scene set `ffs3` (`campaign/scene.c`, the WATER step), `make -C games/fft/campaign
  water-scene-test`.
- The formulas, the masks, the pace table and the **lit still water kept for later** (white
  and light grey, the glints XOR the light plane): `games/fft/WATERFALL.md`.
- How to find falls and still water on a map: [water-and-falls.md](water-and-falls.md).
- In battle, the surface layer drew them from the map's own fall faces (59c the sheet, 59e
  these ropes, +49-51k a frame) until 2026-12-18: held while the camera moved, they vanished
  on every pan and were removed (user). The code stays compiled out (`SURF_HAS_FALLS` 0,
  `surface_falls.inc`, `campaign/SURFACE_FX.md` Falls): a falls effect comes back only if
  it can draw on pans.

## Pieces of the combat-effect layer that cost no archive

Flash, shake, rings, particles, beams, auras and ground waves are procedural
(`campaign/COMBAT_FX.md`). The hit flash is two-tone (`hit_flash`). A storm's lightning
should reuse this flash, not add a new one.

## Measured but never picked (candidates)

These are the demoscene effects in `experiments/demoscene/`, measured in game-techniques §14
(`.claude/skills/ti89-c-dev/reference/ti68k-game-techniques.md`):
- raster wobble, 55k a frame: heat haze, underwater, a warp;
- lake reflection, 117k for 40 rows;
- TV static, 31k to 135k;
- twister pillars, plasma, the bump-mapped torch.

They are references for a new look, not approved designs.

## What the original does (decompilation)

- **Strength**: script variable 0x23. 0 and 1 are none, 2 rain, 3 storm, 4 strong storm
  (`BATTLE_WEATHER_*`). It comes from the scenario's byte 3, or is drawn from the date by
  `battle_weather_randomize_from_calendar` (four seasons, a random adjustment, clamped to
  0..4). Byte 4 is the time of day.
- **Per map** (`battle_map_get_effective_weather`): the map's weather flag word (0x800b6698)
  has two bits:
  - `IGNORE_WEATHER` (0x02): indoors, so no weather at all;
  - `SNOW` (0x01): the strength moves by +3 into snow (5 to 7).

  Both come from the map's `MAP/MAPnnn.GNS` command records (`battle_process_map_gns_record`
  applies them whatever the state): `0x85 SET_INDOOR`, `0x86 SET_OUTDOOR`, `0x88 CLEAR_SNOW`,
  `0x89 SET_SNOW` (the type is byte 5 of each 20-byte record). Only Goland 27, the Colliery
  28-30 and Fort Zeakden 49 set SNOW (decoded 2026-12-20, `mapstudio.gns_snow`); with a strength
  of 2-4, Fort Zeakden's battle snows. The Studio seeds each record's `weather` from both
  (`mapstudio.forced_weather`) and its Météo default from it: rain 77, storm and strong storm
  66b, snow 48 (`FORCED_FX`, user 2026-12-19; 48b and 48c are a choice, never a default), with a badge 🌧 ⚡ ❄ in the lists. The Scene
  Studio applies the same rule to scenes (`scenestudio.scene_weather`, census strength from
  `tools/forced_weather.py`, events' 0x3C WEATHER included: SCENE_STUDIO.md).
- **Particles** (`battle_map_init_weather_particles`): snow is 64 flakes, rain 32 pairs of
  drops. The speeds come from `battle_map_run_weather_command`:

  | weather | fall | primary | rain secondary | extra |
  |---|---:|---:|---:|---|
  | light rain (2) | 3 | 5 | 8 | |
  | rain (3, storm) | 5 | 6 | 9 | thunder sound |
  | heavy rain (4) | 5 | 9 | 18 | random lightning, 60-frame timer |
  | light snow (2 + snow) | 1 | 1 | | |
  | snow (3 + snow) | 1 | 4 | | |
  | heavy snow (4 + snow) | 3 | 16 | | |

- **Lightning**: `MAP_LIGHTNING_ONCE` (command THUNDER) or `MAP_LIGHTNING_RANDOM` (strong
  storm), a 60-frame timer. It changes the lighting through the GTE colour matrices. Read its
  exact look before designing ours.
- **Night**: a night battle loads another GNS map state (`GNS_RESOURCE_STATE_RECORDS`), with
  its own palettes.

## Smoke, lava and windmills: to identify (the user's memory, 2026-12-09)

The user remembers smoke over some towns, a lava map and windmills. Nothing draws them
yet. The disc's animation table (water-and-falls.md) lists, per map, its palette cycles and
its looping texture animations. The Studio's catalogue reads it (`catalog.animations`, the
`animé` tag), so the candidates are listed. None is confirmed: each needs its VRAM rectangle
mapped to the polygons that use it.

- **Lava**: Bervenia Volcano (75) has two palette cycles (mode 3, 5 frames) and five texture
  loops of 10 frames. It is outside the campaign (unplaced in the census), so it is low
  priority.
- **Windmills**: possibly Fovoham Plains (72), with nine texture loops of 10 frames in mode
  2 (INTERPRETATION). The Windmill Shed battle (103) has no looping animation.
- **Smoke**: not found yet. Zarghidas (47) has eight 4-frame loops, and the Port of
  Warjilis (43) ten 5-frame loops (waves?). Goug and Goland have only the one-frame mode 5
  records, which are not decoded.

As for water, each is proposed in two or three looks with their cycles before anything is
coded. A 2D loop drawn over the view (sails turning, smoke puffs) costs no depth.

## The Studio's surface catalogue: our own effects, not the disc's
## Snow: three looks, one of them the plain default

| id | name | look | cycles a frame, still / panning |
|---|---|---|---|
| 48 | Neige fine | 45 one-pixel flakes, one in two while the map scrolls | 53.8k / 32.5k |
| 48b | Neige à gros flocons | 50 flakes in three sizes, the big ones fall faster, no wind | 63.3k / 66.5k |
| 48c | Neige et vent | 32 flakes in three sizes, blown to the left (46 at first: "garde le moins 30%", the user) | 47.2k / 48.1k |

- The user picked 48b and 48c among four variants on 2026-12-31 ("les mieux c'est A et C"); A is 48b,
  C is 48c. They stay on the map: a flake keeps its place on the ground while the camera moves, and
  every flake is drawn during a pan.
- Colour (the user, the same day, after a black corner then a light grey one everywhere): **white on the
  map, even where the map is white and the flake cannot be seen; light grey only in the void around the
  map**. No outline, no shadow. The view's depth masks tell, at the flake's middle: ~10k cycles for all.
- Code: `surface_fx.inc`, `fx_flakes(t, wind)`: four passes, one a size, each a lattice of flakes
  drawn by one asm loop (`surf_flakes`, its C is the PC's).
- The planes stop at row 99 in the campaign (`RT_DRAW_ROWS` 100): the loop cuts a flake there. Only
  the right side has hidden bytes to spill into.


`MOD_SURF` (`games/fft/surface*.inc`, `campaign/SURFACE_FX.md`) draws the Studio's Eau and
Météo menus (`studio/effects.py`): water textures and life, smoke, snow (48, 48b, 48c, 49) (mist and wind removed 2026-12-18),
and since 2026-12-12 the creatures and sky of ids 54-74 (water bugs, frog, reeds, marsh, sun on
the water, drifting branch, fireflies, birds and their shadows, cloud shadow, ripples or dust
under the steps, the slanted storm and its own whole-screen flash, light shafts, crows,
torches, dead leaves (banners 70 removed 2026-12-19), bats, the surf and its boat, rain splashes). **None of them is
in the original game**: they were drawn for the TI (GIFs reviewed in `x/studio-review`, local),
so an extractor has nothing to look for on the disc and must not attribute them to a map's
data. A map gets them only through its Studio decision (`fx_water`, `fx_weather`), with no
night or darkened variant (one ripped version per map, user 2026-12-12). Since 2026-12-13
the calculator carries the whole catalogue as parts copied in when a battle draws them
(`SURFACE_FX.md` "Base and parts"): a new effect is a case in `surface_fx.inc` and gets its
part from `tools/surface_parts.py`, nothing to add to an extractor.

## Not done yet

- Night (the user ruled out a darkened variant: one ripped version per map). Rain's pattern
  still holds for any new weather:
  - stateless, each particle a function of its index and the clock;
  - in 68000 asm, with a C reference and a `rain-test`-style check;
  - a fixed cost per frame, measured with `ti-cycles` against the 360k frame;
  - two or three versions proposed to the user, who picks one.
- Strength. Today 2, 3 and 4 draw the same 24 drops. The table above gives the original's
  speeds per strength, if the user wants them told apart.
- The Studio's weather decisions (`games/fft/STUDIO_PLAN.md`, P2). They are seeded from the
  scenario byte and the map flags, and they choose among these looks; they do not invent
  new ones.
