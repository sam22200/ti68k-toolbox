# Waterfalls and still water (E5)

Decided with the user on 2026-12-06, from the QA proposal E5. **Milestone 1 is built**: the
Citadel of Igros Castle (map 9, view 2, the single camera of event 0x1D) as the review scene set
`ffs3`, with its falls and still water animated by the scene player (`campaign/scene.c`, a WATER
step). It has no actors or dialogue yet and is not in the packages. The prototype GIFs in
`campaign/x/prop/` are local only, never committed, because they carry disc art.

```sh
make -C games/fft/campaign data/ffs3.89y        # tools/igros_scene.py, from the disc
make -C games/fft/campaign water-scene-test     # ropes, glints and holds, on the PC
```

On the 68000, `fftscn(3)`, measured with ti-cycles over 300 frames: the ropes cost 18.8k cycles
on the frames where they move (one in two), 9.6k on average. The glints cost 17.5k at any
speed. The frame
peaks at 121k against the 360k budget. Frame 300 is identical on the PC and the TI (0 pixels
differ). The C is enough, so the ropes are not written in asm; asm could bring the rope frames
to about 7k if a later scene with actors needs the room.

## The pick

- **Falls: C, swaying ropes.** Light grey with white ropes 2 to 3 px wide. Each rope sways by
  one pixel along a 16-step wobble and moves down 1 px every 2 frames.
- **Water tops: A, the shipped water.** The texture is split light/dark at its median, and
  white is kept for the existing slow glints:
  - 2 px dashes on even rows and even columns, phase `((x/2)+3(y/2))&3`;
  - at most 64 per phase, one phase every 8 frames in battle, every 16 at Igros (see "Pace");
  - the same rule and code as Orbonne (`tools/opening_assets.py`, `draw_glints`).

  The user's reason: Igros's falls are not powerful, the water is near-stagnant. Only the
  falling faces get the strong motion.
- **The scenery: C2.** This is the approved map recipe: skill `fft-map-extraction`, file
  `references/c2-pipeline.md`.
  - The light C palette: percentiles 10/34/65 of the **textured** luminance. Leave out the
    untextured skirt: at Igros it is 27% of the pixels, and keeping it puts the 10th
    percentile at 0, which turns the whole picture dark.
  - Height edges from `isometric_style.outline`, plus material edges. Without the edges, the
    user found the basins, walls and platforms unreadable.

## Formulas (screen pixels; X, Y in the scene; t the frame)

```
WOB = [0,0,0,1,1,1,1,1,0,0,0,-1,-1,-1,-1,-1]
falls (C):  yy = Y - t/2;  s = X/8;  u = (X + WOB[(yy+5s)%16]) % 8
            white where u < 2 + ((yy+5s)%14 < 6), light grey elsewhere
```

Both the falls and the glints write the light plane only: the dark plane is 0 on the falls
and fixed on the tops.

## Kept for later: C2 water, the lit still water

The user asked to keep this one documented ("on en aura peut-être besoin un jour"):

- The water tops are lit: the darker half of the texture becomes light grey, the brighter half
  white.
- The glints **invert** the light plane at the same lattice positions: white becomes light
  grey and light grey becomes white (an `eor` on the light plane). They stay visible on both
  tones, with the same pace and density as A. Plain white glints vanish on the white half;
  that was variant C1, rejected.
- It costs about the same as A's glints and writes the light plane only.
- Use it on a map whose stone is darker than the water. At Igros the stone is white under
  C2, so lit water blends into it, and only the black edges separate the two.

Rejected on the way:
- C3b seams on the tops, the earlier pick for strong rivers. It still fits a real river such
  as Zirekile Falls (map 83).
- A dark grey water top with black seams.
- A static 3-grey rip.

## Water masks

FFT's terrain does not mark these falls: map 9 has 45 waterway tiles (0x0E) and no
waterfall tile. The disc's palette animations do. Igros's still water is palette 2, which
cycles slowly. Its falls are palettes 5 and 7, which cycle faster, on side faces, with colour
indices 1 to 4.

That rule finds 927 of the 980 pixels the user circled in red, and nothing outside them. The
method, the record layout and the supervision step (the user circles the falls when the rule
fails) are in skill `fft-map-extraction`, `references/water-and-falls.md`.

## Pace: the speed tells calm from violent water

The user chose, on 2026-12-06:
- ropes at 1 px down every 2 frames;
- glints at a new phase every **16** frames, half the battle's speed.

This came from comparing four versions (`x/prop/e5_igros_speeds.gif`): fixed, current, glints
twice as slow, and both twice as slow.

**The speed is a free lever for mood.** The same art reads as a different place depending only
on how fast it moves:
- Slow glints mean calm, near-stagnant water, as in Igros's basins.
- Faster glints mean a current, a river or a choppy surface.
- Slow ropes mean a low, gentle fall, a short drop.
- Fast ropes mean a high or violent fall, such as Zirekile.

Each water record carries its two speeds: `SPEED` in `tools/igros_scene.py`, as a frame shift
(a new phase every `1 << s` frames). Tuning them per scene changes no code and no art, and costs
nothing at run time. A slower rope even costs less on average, because it is redrawn only when
its phase moves.

## The scene set

`tools/igros_scene.py` writes `ffs3` in the `tools/scenes.py` layout. A WATER step (8) comes
before the STORY step whose picture it animates.

The water record holds:
- the two speeds, as frame shifts;
- the fall bytes, each as its offset in the colour plane, its mask and its phase,
  `(y + 5 * column) % 112`;
- the light-plane pattern of each of the 112 phases, stored twice so that no wrap is needed;
- the glints, in the battle water bank's format.

The scene player handles it as follows:
- It writes the ropes into the picture buffer only when their phase moves:
  `q ^= (q ^ pattern) & mask`.
- It draws the glints on the screen after the picture.
- `game_scenario` checks every offset against the next picture's plane.

## The citadel's water, as the user asks for it now (2026-12-26)

Asked again for the scene 01C: the ropes above on the columns' falls (not Zirekile's cascade), and in the
basins Lenalia's calm water, "Écailles - Light - lente" (2026-12-10): white, light-grey scales
(`studio/look.py` `SCALES`, `scales-light`), its white glints at the slow pace. It replaces variant A there.
White water blends into the light stone: the preview was shown on the scene's picture and on the
C2 picture with its black edges. **Decided the same day: the C2 picture with its edges**, light
scales, rope falls (Studio note 3 of 01c). **In the game since 2026-12-26** as `fftscn(19)` (bank `ffsa`): the scene's
record (`manifest/scenes/stages/01c.json`, key `water`) puts a WATER step before its PLAY step, so the falls and the
scales move under the people and the dialogue. `ti-cycles`, 4,000 frames: falls 28.5k, scales 26.7k, worst frame 412k
(a scene's brief peak, limit 418k).

## Next

Nothing owed for Igros: people, dialogue and its place after the office are done (above). `ffs3` stays the review scene.
