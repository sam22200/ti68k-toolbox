# Reading an original effect, and rebuilding it in four greys

How to find out what one of the original's combat effects actually *does*, and how to put
a recognisable version of it on a 160x100 screen inside a 360,000-cycle frame. Written
from Stasis Sword, where three successive attempts were each wrong in a way the method
below would have caught on the first.

## 1. Never read the motion off the atlas

`tools/effect_rip.py` decodes an effect's sprite atlas, and it is the obvious place to
start. It is also where the first two mistakes came from.

**A sprite's shape does not tell you which way it moves.** `E173`'s atlas shows a tall
cone with its point up. That was read as "a spike rising from the ground", then, when the
user said it comes from the sky, as "a cone descending" -- two guesses, both from the
same picture, neither of them evidence.

The animation records say it, and `effect_rip.py --frames` prints them:

```
E173  17 frames
    0  cell ( 56, 48) 40x136  corners (-20, -26, 20, -26, -20, 110)
```

The quad spans y **-26..110** about its anchor: 26 above it and 110 below. Almost the
whole sprite hangs *under* the anchor, so the anchor is up in the air and the effect
descends from it. That was on screen from the first day and went unread for three
attempts.

## 1b. Read ALL the records, not the first six

The choreography is in the file. `effect_rip.py --frames` prints the animation list, and
until 2026-11-27 it printed `fr[:6]` -- the first six records of however many there are.
Stasis Sword has **42**. Three versions of it were built from a seventh of what the disc
says, with video-watching filling the rest.

`--all-frames` prints them all, and for `E163` they say plainly what no single record can:

```
   16  cell ( 72,120) 40x48  corners (-16, 70,  9, 70, -16, 100)
   17  cell ( 72,120) 40x48  corners (-13, 71, 10, 73, -15,  98)
   ...
   24  cell ( 72,120) 40x48  corners ( -2, 83,  2, 85,  -5,  88)
```

Nine records, **the same cell**, with the quad's corners shearing and closing from a
spread of 25 pixels down to 4. Records 28..38 are another one doing the same. That
convergence *is* the effect -- blocks tumbling in onto the target -- and around it sit
three 16x16 cells and a handful of 8x8 ones: **distinct pieces, not one mass**.

So before anything else: count the records, group them by cell, and look at what the
corners do over a run. A cell repeated with moving corners is an animation; a cell that
appears once is a prop.

## 2. Watch it run, and find it by colour

`tools/effect_capture.py STATE FRAMES OUT` plays the original from a save state and keeps
the frames around each wash, reading the luminance and every unit's HP per frame. What it
gives you is a numbered sequence you can step through.

**Do not diff two frames to locate the effect**: the wash darkens the whole picture, so
every pixel differs and the box is the whole screen. Find it by what makes it an effect --
bright, and its own hue:

```python
a = np.asarray(Image.open(f).convert('RGB'), dtype=int)
bright = (a.sum(2) > 330) & (a[:, :, 2] > a[:, :, 0] + 30)   # bright and blue
ys, xs = np.where(bright)
```

On Stasis Sword that prints the effect walking in from the top of the screen:

```
f2919      8 px   x  85..88   y 115..117
f2925    252 px   x  83..134  y   0..116
f2937   1692 px   x  83..142  y   0..159
f2949   2191 px   x  83..142  y   0..169
```

`y` starting at **0** is the finding: it enters at the top edge of the frame, not above
the target.

## 3. Crop, zoom, and read the phases

Then crop to that box and look at consecutive frames at 3x. A full-screen contact sheet
is not enough -- at 1:1 the effect reads as "a blue column" and that is how two wrong
versions got built. Zoomed, Stasis Sword is plainly **two** movements:

| frame | |
|---|---|
| +24 | a faceted shard of ice enters at the top of the screen, point down |
| +28 | it falls, elongated |
| +32 | it reaches the target **and a pillar of light erupts upward out of it** |
| +36 | the pillar holds: white at the foot, blue climbing, sparks running up it |
| +44 | more shards keep falling into it |
| +56 | it thins away -- in width; the column stays tall |

**The count of movements is the thing to get right first.** Both earlier versions drew one
cone and so replaced the whole sequence with half of it. The second even lost the pillar,
which is what carries the effect, in order to gain the shard.

## 4. Rebuilding it: what four greys and 360,000 cycles allow

- **Span fills, not per-pixel calls.** A solid shape drawn with a dot routine costs a call
  a pixel. Filling whole bytes on both planes is about 1,220 cycles a row of a 24-row
  shape; per pixel it does not fit at all.
- **Dither instead of alpha.** The original's effects blend additively and the unit shows
  through them. Filled solid, the first version hid the very unit the focus had just kept
  bright. A checkerboard mask ANDed into the span costs nothing and reads as a veil.
- **Solid at the core, dithered away from it.** The original is white at the pillar's foot
  and blue as it climbs; four greys say that with density, not with colour.
- **Outline a silhouette, never a scatter.** A one-pixel halo round a one-pixel dot is four
  blacks for one white: it eats the effect. Round a filled shape it is the project's
  ordinary visibility rule and it costs two dots a row.
- **Powers of two for the phase lengths**, and masks rather than `%` for anything per
  frame: a 32-bit divide is about 900 cycles against the 1,220 a row costs.
- **Return early once a phase is over.** A held effect that draws nothing for the tail of
  a long wash pays nothing for it.

## 5. What you will have to drop, and how to choose

There is not room for all of it. Stasis Sword's shards keep falling through the whole
hold; ours fall once, because a second shard is 14 more rows on every frame of the hold
and measured 377,886 against the 360,000 limit.

**Drop the decoration, keep the structure.** The pillar is what the effect reads as; the
extra shards are texture. And measure the choice rather than guessing it: the height of
the pillar was swept (`FX_SPIKE_H` 36 passes with 434 cycles left, 24 passes with 7,250)
and the one with a real margin was taken. In this file a sub-thousand margin has twice
turned out to be a frame the scenario never reached.

## 6. Check the picture, not the checksum

The cycle scenario's screen checksum covers **one** frame. When the dissipation was added
the checksum did not move at all, because the frame it checks falls inside the hold. The
way to know an effect changed is to compare the rendered frames one by one:

```
t=30, t=36   0 pixels   (the hold, unchanged -- expected)
t=42       936 pixels   (thinning)
t=46+    1,728 pixels   (gone)
```

Four separate measurements in this layer have reported a healthy peak for frames where
the feature was not running: a missing `st.abil`, a pair of units `fx_play` rejects as
invisible, a camera orientation with no occluder, and a spike whose growth the walk never
reached. Assume a green number is covering nothing until a second reading says otherwise.

## 7. Where the cycles come from when an effect does not fit

Measured on Stasis Sword, peak out of 360,000, each against the same frame:

| lever | peak | won |
|---|---|---|
| the dimming loop rewritten in 68000 asm | 340,256 | 9,332 |
| **not drawing the units the action does not concern, during the pillar only** | 333,076 | **19,660** |
| **the same, for the whole wash** | 304,128 | **48,608** |

The last two are by far the biggest lever in this layer -- more than the dimming itself
costs -- and they are also the only ones with a visible price: the other units are dim
silhouettes during a wash and they simply vanish. On the original they stay. So it is a
fallback, not a default, and bounding it to the frames where the effect is heaviest keeps
two thirds of the win while cutting the absence from about 55 frames to 18.

Two that did **not** work, so they are not retried:

- **A composed copy of the dimmed picture**, built once and blitted after. It works -- 2
  compositions and 48 frames served out of a 55-frame wash, same checksum -- but it needs
  4,000 bytes and the Titanium has **426 free, 420 contiguous** (measured in TiEmu
  through `fftmem.py set heap on`). It cannot be taken conditionally either:
  `FFT_COMBAT_FX` is in neither `module.py` nor the campaign Makefile, so a `Work` member
  under that flag exists in the core and not in its modules, `MOD_SIG` diverges and the
  core refuses every image.
- **Depth-testing the effect.** `cover_bytes` per row is about 270 cycles and the shape
  is tall: 22,000 against a margin that has never exceeded 20,000.

## 8. Where the information lives

There is **no PS1 Final Fantasy Tactics decompilation**. `Nax/wotl` decompiles the PSP
*War of the Lions*, which is a different build. What exists for the PS1 is modding work:
`Glain/FFTPatcher` patches effect files by offset, and FFHacktics documents the directory
and the graphics.

For an effect's choreography none of that is needed: section 0 of the `.BIN` holds it,
and `effect_rip.py --frames --all-frames` prints it. FFHacktics describes the format as
carrying **animation scripts** as well as the frame records, so there is more in the file
than the 28-byte records -- timing in particular, which is still read off captured video
here. Decoding that script is the way to stop inferring timing from frames.

## 9. The criterion: let the effect's height decide, not the budget

An effect either fits the ordinary picture or it earns a cut-away. The test is **its own
requested height**, because that is a property of what is about to be drawn:

```c
#define FX_TALL 28                      // above this, the picture gets out of the way
static u8 fx_tall(void)
{
    return st.mode == M_ACT && FX_STAGES(st.abil) && FX_SPIKE_H > FX_TALL
           && st.act_t >= FX_ICE_FROM && st.act_t < FX_ICE_FROM + FX_ICE_LEN;
}
```

**Do not gate it on the frame budget.** `W->left` was tried and it is negative all
through a battle scene, so a budget test fires always or never. The height is honest.

**Both halves of that test matter.** Keyed on the ability alone, the cut-away stayed up
for the whole wash, and since the effect plays 23 ticks of a 55-tick hold that left 25
frames of empty grey field with nothing on it. The picture goes away for the *effect*,
not for the ability.

What a cut-away is: the map becomes a flat field, nothing is dimmed (a uniform field has
nothing to dim) and only the two units the action concerns are drawn. Measured, that frees
99,020 cycles -- 28 % of the whole frame budget -- and it is what pays for `E173`'s real
82 rows, where the ordinary picture affords 28.

| | peak | margin |
|---|---|---|
| ordinary picture, 24-row pillar | 352,736 | 7,264 |
| **cut-away, 82-row pillar** | **337,234** | **22,766** |

The sequence reads as wash on the map, cut to the effect, back to the washed map. Note
what it costs in fidelity: the original keeps its scene visible throughout. This is a
trade taken deliberately to get the effect's size right, and it is bounded to the frames
the effect draws on.

## 10. VRAM, the records, and what is still missing

**The console's VRAM can be read**, and `effect_capture.py` now dumps it at every wash
(`vram-NNNNNN.bin` and `.png`, the 1 MB seen as 1024x512). It answers *what is loaded*
while the effect plays, which the file cannot.

It is not the best source for *what is drawn*, though. The pages come out as indexed 4-
or 8-bit data viewed as 15-bit colour, so reading them means recovering each page's depth
and CLUT first. The animation records give cell and quad directly, and there are only 42
of them: start there, and keep the VRAM for questions about residency.

**So no, each effect does not have to be rebuilt by eye.** Its choreography is in its
file, and section 11 reads it.

**There IS a PS1 decompilation**: [adamrt/fft_decomp](https://github.com/adamrt/fft_decomp),
byte-exact on SCUS-94221, 100 % decompiled. `include/fft/effect/` names every structure
this page reverse-engineered. Read it before guessing at a format again. (`Nax/wotl`
decompiles the PSP build, which is a different thing.)

## 11. The animation decoder: an effect read instead of watched

`tools/effect_anim.py` decodes sections 0, 1 and 3, and plays the result. The video is
no longer where the timing comes from.

    effect_anim.py 163 --script      the byte-code, one block per sequence
    effect_anim.py 163 --timeline    tick by tick: which cell is drawn where
    effect_anim.py 163 --render DIR  PNG per frame and a GIF, from the disc alone
    effect_anim.py 163 --render DIR --ti     the same at 160x100 in four greys
    effect_anim.py 0 --audit         decode all 291 data effects and report the misses

**Section 1 is the script**, and it is four opcodes wide:

    0x00..0x7f  <u8 ticks> <u8 flag>   draw that cell of section 0, hold `ticks`
    0x81                                end of sequence
    0x82 <s16 x> <s16 y>                set the position
    0x83 <s8 dx> <s8 dy>                move by (dx, dy)

Its head is `u16 count, u16 0` then `count` u16 offsets **relative to byte 4**. Ticks are
60 Hz, so the common `02` is one frame at 30 fps. **Section 3 is the cast**: `u16 2, u16
count`, 16 bytes, then 196-byte records whose *byte 1 is the sequence they play* -- one
sequence can be cast twice. The rest of the record is still unread.

**Section 0 had been read wrong twice.** An offset points *four bytes before* its record:
the bytes it lands on are the previous record's last corner. A record is `u16 marker, u16
npoly` then `npoly` polygons of 24 bytes -- page, palette, `u, v, w, h`, then **four**
corners, TL TR BL BR. Three consequences, each of which had cost a wrong version:

* records of 52, 76 and 100 bytes are the two-, three- and four-polygon frames. Keeping
  only the 28-byte ones leaves 42 of Stasis Sword's 128 cells, and the dropped ones are
  the interesting ones: the shards are drawn three polygons at a time;
* the fourth corner was being taken from the next record;
* **`w` and `h` are signed**, and a negative one mirrors the cell. 23 of Stasis Sword's
  298 polygons carry one, and read unsigned they index 224 columns into a 128-wide atlas.

**What it buys, measured on the whole disc**: 291 data files, 11,233 cells, 1,537
sequences, 1,893 cast members. Every sequence parses to its `0x81` with no fifth opcode.
One file (E323) has a frame record that is not `4 + 24n`, and six (E105..E110) cast a
sequence their table does not hold -- report those, do not paper over them.

**Stasis Sword, read rather than watched.** Eleven sequences: a sword flash at the
caster, one 48x104 blade falling from y -276 in seven steps of 32 px, four 8x8 sparkles
falling beside it, and five more standing the column. The blade's own sequence is
`move to 0,-276`, seven `cell 2 / move by 0,+32`, then `cell 3` held 30 ticks, then
thirteen cells with `move by 0,-2 .. +2` -- a settle. Total 72 ticks, 36 frames.

**Place the origin, or you will mistake it for a scale problem.** The composite sweeps
y -283..+99 about its origin, so with the origin on the target's feet almost all of it
draws below the screen and the standing column looks three times too short. Called
without `--anchor`, the tool sits the sweep on the canvas and prints where it put it.

## 12. What the decompilation corrected

Every layout section 11 derived by hand matched `fft_decomp`'s headers -- section map,
24-byte polygon with four corners, signed cell size, the four sequence opcodes, 196-byte
emitter records whose byte 1 names a sprite sequence, 6278-byte timeline, 600-byte timing
curves, 24-byte flags, `4 + 15*160` curves. Three things were wrong, and they are the
three that mattered:

* **`0x81` is LOOP, not END.** A sprite sequence runs back to its first byte. Nothing in
  it ends an effect, so "the decoded animation is longer than the game's" was never a
  timing discovery -- it was a missing stop.
* **The third byte of a frame is the ordering-table depth mode**, not a flag: 0
  unchanged, 1 nearer 8, 2 fixed 8, 3 farthest, 4 fixed 16, 5 nearer 16. The original
  sorts its effect sprites, and says so per frame.
* **The atlas is 128 or 256 wide**, and byte 0x403 of section 9 (`wide_image`) says
  which. 20 of the 291 effects are 256 wide; read at 128 they come out as a 512-row
  ribbon with every sprite cut in half. `effect_rip.py` had assumed 128 since the start.

And the start delay that section 11 could not find is **`spawn_delay` in the timeline**
(section 7, offset 0x06), "frames between child spawns", beside `phase1_duration` and
`phase2_duration` and, per particle channel, a 25-keyframe table. It was never in the
emitter record, which is why reading that record harder was never going to find it.

Section 2, which this page had dismissed as 64 constant bytes, is the **effect script**:
a 9-bit-opcode interpreter with counters, branches, child spawning and camera control.
Decoding sections 2 and 7 is what would make the playback the game's.



## 13. The particle model, and how far it was checked

`effect_anim.py --render` plays an effect from its timeline. What that took, and
what each piece is worth, measured rather than argued:

* **the spawn** -- a keyframe's emitter spawns on the keyframe's own frame count,
  which `state.child.step[i] = 0` resets on entering it, so step 0 always passes
  and the gate `step % spawn_interval` lets the first frame through. Stasis
  Sword's shards have interval 49 inside 2-frame keyframes: one spawn each;
* **the death** -- lifetime -1 is `ANIMATION_DRIVEN`, and the particle is freed
  the frame its sprite node's `frame_timer` reads 0. `draw_particle_sprite` runs
  the sequence step *before* that check and reloads the timer with the hold it
  just read, so the timer is 0 only on a `hold 0` op. Every sequence ends on one;
* **the spread** -- `EFFECT_EMITTER_BOX_SPREAD` clear means **on the ellipsoid's
  surface**, not inside it, and that is 1,429 of the disc's 1,893 emitters;
* **the blend** -- bits 5-6 of a part's tpage: 11,743 polygons B+F, 2,041 B+F/4,
  499 B-F, 341 B/2+F/2. One uniform add burns the quarter-strength parts;
* **the tint** -- three colour curves a particle, read at its own frame counter,
  128 neutral. They brighten as well as dim: Night Sword's ball curve peaks at
  255, averages 153.

**Where it lands.** Night Sword's ball in the game measures (240, 177, 171)
against (79, 54, 42) for one cell of it -- **three layers**, which is exactly
what its emitter spawns. The render gives (237, 220, 208): the red matches to
within a percent and green and blue run about a quarter high, which is the
tint's x1.19 average. The model is right; the remaining error is exposure, and
comparing a clean render against a photograph of a television is at the edge of
what the measurement can settle.

**Five corrections behind `--exact`** (`effect_anim.EXACT`, 2026-12-27, seen on Cure 2 and
Potion against their PS1 films). Use it for any new effect whose stars spin or shed dust;
the earlier banks keep the first reading, and their approved bytes:

* `RotMatrix` is Rx.Ry.Rz, so **Z turns the vector first**. Applied last, Cure 2's stars
  leave along a line instead of drawing a ring;
* a child is born where its parent **is** and stays there; following it carried Potion's
  dust 50 px under the feet;
* a **death child** (`flags & 3`, record 0xc0) is spawned: Cure 2's trail, Potion's bursts;
* the homing target is compared with the particle's own position, not its displacement;
* an animation-driven particle ends on its sequence's frozen frame, not with its phase.

**Not modelled**: gravity (a global an opcode sets), and the bloom the console
spreads over a lit scene -- which is most of what still separates the two
pictures.


## 12. Code is not "no data": 110 effects hide theirs behind their MIPS

`effect_rip.py` used to answer "a MIPS routine, not data" for 110 of the 401
non-empty effect files, Holy among them, and that was taken to mean those
abilities have no art to read. It is wrong. **Every one of the 110 carries a
complete data file after its code.** The header is the landmark: `frame_data`
is 40, because section 0 follows the ten-word header, and the nine other
offsets never decrease and stay inside what is left of the file. `data_base()`
scans for it; for the 291 plain data files it returns 0 on the first word.
**401 of 401 now decode.**

### Which file an ability plays, from the disc rather than from its name

Two tables in BATTLE.BIN answer it, and neither was being read:

| symbol | address | contents |
|---|---|---|
| `g_battle_effect_ability_ids` | `0x801b63f0` | 492 s16: ability id -> effect id, masked `& 0x1ff`, negative = no effect file |
| `g_battle_effect_disc_entries` | `0x801b53e8` | `{sector, size}` per effect id, what `battle_effect_load_lba_and_size` reads |

Resolving the sector back to a file name proves the name convention instead of
assuming it: ability 15 (Holy) -> effect 15 -> lba 61383 -> `EFFECT/E015.BIN`.

### What a code overlay still will not give you

Holy decodes to 60 cells, 11 sprite sequences, 16 emitters, 5 particle channels
and a 229-frame timeline -- and its *main* image is in none of them. Its script
registers three native handlers, and `fft_decomp` names them:
`effect_e015_update_ring_mesh_state`, `..._ring_stack_mesh_state` and
`..._textured_quad_grid_4x4`. The first builds a ring of 2x32 textured quads
around the target from three lattice rows of nine points, and spins it:

    work->spin = (work->spin + lerp(spin_speed_start, spin_speed_end, j)) & 0xfff

`0xfff` is 4096, a whole turn, so the ring comes round every revolution -- that
is the full 360 you see on the console, and it is 64 textured quads rotated in
3D per frame. **Read the overlay's handlers before promising an effect**: the
data sections tell you what accompanies the effect, not what it mostly looks
like. For the TI the arbitration is easy here, because the part the renderer
cannot play is also the part that has no answer in four greys at 160x100.


## 13. "Too transparent" was not a layer bug: five checks against the decompilation

A main layer that reads as a ghost -- Stasis Sword's ice block, Night Sword's
blade -- sends you looking for a lost layer. It is worth checking the pipeline
against `fft_decomp` before changing anything, because every lever is named
there and each one can be counted on the disc:

| what | where it is decided | measured |
|---|---|---|
| is the part blended at all | `flags & 0x200` -> POLY_FT4 code 0x2e, else 0x2c | 22,512 of 22,916 blended; **all** of E163, E173, E015 |
| which blend mode | the part's tpage bits 5-6 | 19,092 B+F, 2,630 B+F/4, 727 B-F, 467 B/2+F/2 |
| which palette | `flags & 0xf` CLUT row, `& 0x10` bank, **computed, not stored** | row 0 throughout those three |
| the tint | `battle_effect_update_node_from_work`: a curve, or neutral `0x80` | neutral is x1, as modelled |
| per-texel opacity | the texel's bit 15 (STP) | 252 of 252 palette entries set it: nothing is opaque |

All five came back negative. Note the field order while you are there:
`battle_effect_sprite_part_t` is **`u16 flags` then `u16 tpage`** -- a decoder
that calls the first word `tpage` has them swapped, which is survivable only as
long as nothing reads the first word's bits.

### What was really wrong, and what was not

Really wrong: the renderer accumulated every part in float and clipped once at
the end. The console writes **15 bits**, so each primitive saturates and is
quantised to 5 bits a channel as it is drawn, in order. `_blend` does that now.
It changes little on these two effects -- they rarely cover a pixel twice -- but
it is the hardware's rule rather than a convenient one.

Not wrong at all: the look itself. These are additive sprites, and the render
has **nothing behind them**. Add the same frames to a background of 48 or 96 and
the ice block reads as a solid bright mass, which is what the console shows over
a lit battlefield. Judging an additive effect against black will always call its
broad, dim shapes transparent. Put a floor under them before deciding.


## 14. Transcribing the sprite path: nine levers, eight already right

`schedule()` was written by inference before the decompilation was found, so it
was read back line by line against `battle_effect_render_particle_sprite` and
`battle_effect_submit_sprite_to_ordering_table`. Eight of its nine levers were
already faithful, and each is countable, so the check is repeatable:

| lever | the source's rule | on the disc |
|---|---|---|
| sequence stepping | `frame_timer -= 2` a frame; ops 0x81 loop, 0x82/0x83 move | already transcribed, hold 0 freezing included |
| the spawn gate | `time % lerp(spawn_interval_start, _end, factor)` | every curve nibble is 0, so it is the start value |
| the particle count | `lerp(particle_count_start, _end, factor)` | likewise: 1..3, never curve-driven |
| placement | `work_kind_flags` bits 12-15 pick the list-node kind | the catalogue has only WORLD (2,672) and WORLD\_UNSCALED (555) |
| the camera zoom | `g_battle_camera_zoom` | `battle_camera_init_defaults` sets it to `ONE`; zoomed out is 0xC00 |
| the primitive code | 0x2c, or 0x2e when `flags & 0x200` | 22,512 of 22,916 polygons blended |
| the blend mode | the tpage's bits 5-6 | 19,092 B+F, 2,630 B+F/4, 727 B-F, 467 B/2+F/2 |
| the tint | a curve, else neutral `0x80` | as modelled |
| the frame buffer | 15 bits, saturating per primitive | **this one was wrong**, see section 13 |

### The lever that was not in the engine at all

The renderer shrank the effect to fit its frame: Night Sword's 114x275 sweep
scaled by **0.84** into a 256x240 default. That thins its blade to two pixels
and takes the contrast with it, and the blade then reads as too faint when
nothing about it is. The console draws at 1:1 and lets what overflows overflow.
`--render` now grows the frame instead, and says so. Judging an effect through
a shrink is the same mistake as judging it against black.

### The last two, since transcribed

`node->screen_rotation_angle` and the ordering table's depth modes. Neither
changes how bright anything is -- which is why neither explained a faint layer
-- but both decide what a frame looks like:

* **the turn.** `work_kind_flags` bit 1 orients a particle to its velocity, and
  `submit_sprite` then turns the part's own corners by
  `[[cos, -sin], [sin, cos]] >> 12` before adding the position. **557 of the
  disc's 3,227 emitters set it, across 225 effects** -- Flare turns 2,862 of its
  6,334 draws over a 180-degree spread, which is what gives its ring its
  tangential streaks;
* **the depth.** A sprite's ordering-table index is its projected z over four,
  which the sequence op's third byte overrides: 1 and 5 pull it forward by 8 or
  16, 2, 3 and 4 pin it to 8, the far end or 16. Catalogue-wide: mode 1 on
  21,265 draws, 2 on 3,960, 0 on 1,560, 4 on 664, 5 on 109, 3 on 10. **A
  negative index is not clamped, the sprite is dropped** (`if (depth < 0)
  return;`). Drawing by channel order instead put the 4,743 pinned sprites in
  the wrong layer.


## 15. Three of the twenty-five families, and the limit of an inference

`effect_mesh.py` now carries three of the 25 native renderer families,
transcribed from `src/effect/effect_e015_*`:

| family | what it builds | overlays |
|---|---|---|
| `RingStack` | 9 lattice rows of 8, 8 rings of 8 quads, texture scrolling in v | 31 |
| `RingMesh` | 3 rows of 32, 2 rings of 32, **height shifted left 2** | 32 |
| `QuadGrid4x4` | 16 quads of 64 px in **screen space**, never projected | 27 |

The ring mesh is the stack's renderer with other counts, so they share one
lattice; the source builds one quadrant and rotates it into the other three,
which is the same 32 points as walking the whole turn in 0x80 steps.

### Which routine is which handler: read it, do not infer it

`step_child_timeline` gives `slot = (selector & 7) - 1`, and script opcode 0x06
fills the slots (`command[1] >> 2`). Holy's four registrations hold routines 7,
8, 9 and 8, and **`g_battle_effect_file_ptrs` at 0x801b50d0 in BATTLE.BIN is a
static table of 198 routine addresses** that answers the rest outright:

    [7] 0x801C2500   effect_e015_update_ring_stack_mesh_state
    [8] 0x801C39F8   effect_e015_update_ring_mesh_state
    [9] 0x801C4FC8   effect_e015_update_textured_quad_grid_4x4

It had been inferred -- ids ascending onto the overlay's functions in address
order -- and the inference was right, which is luck rather than method. The
table costs one read and needs no luck.

### What actually made them slabs

Not the mapping. **These are POLY_GT4**: each vertex carries its own colour and
the hardware interpolates it across the primitive. Painting the whole quad in
one of the four turns a graded wash into a flat plate, which is what the 4x4
grid and the ring mesh looked like, and it flattened every sprite quad too.
`_tri` interpolates the three corner colours barycentrically now, 0x80 neutral,
and all three renderers run by default.


## 16. Where an emitter sits: the spawn position and its seven anchors

`battle_effect_interpolate_emitter_spawn_position` lerps three words --
`spawn_position_start` at 0x14 against `spawn_position_end` at 0x1a -- by the
curve the caller read, and `placement_flags` bits 9-11 then name what that
position is measured from:

| anchor | emitters | a preview can place it |
|---|---|---|
| target | 1,717 | yes, it is the point drawn about |
| caster | 525 | yes |
| parent particle | 347 | **no** |
| map centre | 267 | **no** |
| cursor tile | 186 | yes |
| world | 132 | yes |
| tracked entity | 53 | yes |

**614 of the 3,227 anchor somewhere a preview has no way to find**, and saying
so is better than drawing them at the origin and calling it done.

### Read the curve before believing the pair

3,154 of the 3,227 have `start != end`, which looks like almost every emitter
walking across its effect. It is not: only **262 carry a spawn-position curve**,
and without one the factor is 0 and the lerp returns the start for ever. The
pair that actually moves anything is the **260** that have both, across 138
effects -- Holy and the three Cures among them, neither sword. Counting the
pairs alone would have overstated it twelve-fold.


## 17. The unit system, and why nothing was oversized

`battle_effect_resolve_target_render_coords` is the last place a scale factor
could have hidden, and there is none in it. It is a pure translation:

    tile centre = (tile_x * 28 + 14, -(tile->height * 12), tile_y * 28 + 14)

A unit target copies the unit's own screen-coordinate record; with the terrain
flag set, Y is lowered to the tile's surface including its depth. **A tile is 28
world units across and a height level is 12**, Y negative upward. A preview that
draws about the target is already standing on that point, so it needs nothing
from this function -- which is the useful answer, not a disappointing one.

### Measure a mesh in tiles, not in pixels

The ring mesh looked alarming at "511 x 650 px" until it was put back into the
game's own units, where it is nothing of the kind:

| what | at its widest | in tiles |
|---|---|---|
| the beam (ring stack, f10..110) | 30 x 368 | 1.1 wide, **13.1 tall** -- 30.7 height levels |
| the second beam (f152..176) | 128 x 304 | 4.6 x 10.9 |
| the flash (ring mesh, f80..116) | 510 x 472 | **18.2 x 16.9** |
| the ring on the victim (f132..152) | 68 x 32 | 2.4 x 1.1 |
| the halo (4x4 grid) | screen | 256 x 256, no world at all |

A column thirteen tiles tall rising out of the victim and a ring eighteen tiles
across are exactly what the console shows: the beam leaves the top of the frame
and the flash fills it. **Pixels on a canvas you chose the size of say nothing**
-- the frame was 256x618 here and 256x240 there. Convert to tiles before calling
a mesh too big.


## 18. Five families of twenty-five, and what wiring one still needs

`effect_mesh.py` carries five now, transcribed from their own sources:

| family | what it builds | where | overlays |
|---|---|---|---|
| `RingStack` | 9 rows of 8, 8 rings of 8 quads | world | 31 |
| `RingMesh` | 3 rows of 32, 2 rings, height `<< 2` | world | 32 |
| `SummonMesh` | 9 rows of 17 that **narrow by the cosine and climb by the scaled sine** -- a dome, 8x16 quads | world | 12 |
| `QuadGrid4x4` | 16 quads of 64 px | **screen** | 27 |
| `PolarMesh` | 6 rings of 5 mirrored into four quadrants, 80 quads, the centre drifting by a velocity that gains an acceleration **between rings** | **screen** | 23 |

That is 125 of the 198 handler instances. The dome's view is the ring mesh's
but for the row-radius terms a dome has no use for, so they share a class; the
polar mesh has its own, where `radius_start` sits at 0x20 and the angle at 0x44.

**One detail that is easy to lose**: in the polar mesh every curve is read at
the handler's own frame counter, which advances once an update -- except the
scroll, which the source reads at the caller's frame. They are not the same
number once a keyframe repeats.

### Wiring them all: one offset and one address an overlay

**Every one of the 110 overlays loads at the same address, 0x801c2500.** So a
routine pointer in `g_battle_effect_file_ptrs` is really an *offset into
whichever overlay is loaded*, and `target/effect.yaml` says which function sits
at that offset in a given overlay, and where that renderer's own brightness
table is. `effect_handlers.py` reports the pair into `effect_handlers.json`,
committed so the decoder does not need the decompilation checked out:

    offset = g_battle_effect_file_ptrs[id] - 0x801c2500
    family, table, width = overlays[effect][offset]

125 handlers over 85 overlays, and no ordering, no guess.

### Walk the phase channels, not only the child's

With that table in hand only **25** effects resolved a renderer, which was the
reading and not the table: `mesh_actors` walked `child_channels` alone. The
parent timeline runs phase 1, then the child, then phase 2, and each has its own
five channels; a handler called from a phase channel is called the same way.
Walking all three took it to **84 effects and 195 wired instances** -- ring stack
61, polar mesh 43, ring mesh 40, 4x4 grid 38, summon dome 13 -- and fixed the
child's own windows, which were short by phase 1's frames.

**An effect's picture can be entirely native.** E071 has no sprite timeline at
all, so a renderer driven by that timeline produced nothing for it; its length
is its handlers' windows instead.


## 19. The colour: six stages checked, no defect, and a claim withdrawn

Cure 4 renders cyan and I said it should be green. That was memory, not a
reference, and the disc disagrees. Every stage of the colour path, against the
source and counted on the disc:

| stage | the rule | what the disc says |
|---|---|---|
| the texel | BGR555: bits 0-4 R, 5-9 G, 10-14 B, 15 blend | as decoded |
| transparency | texel index 0, and a raw 0x0000 | as decoded |
| the CLUT | `flags & 0xf` row, `& 0x10` bank; the meshes pin `clut = 0x7b00` | row 0 throughout; **the palette section's second CLUT is all zeros in every effect checked** |
| the curve rows | `(curve_data + track * 0xa0 + offset)[4]` -- 160 a row, ramp at +4 | 15 rows in 401 of 401 effects |
| the channel order | `red = table[k & 0xf]`, green `>> 4`, blue `>> 8` | see below |
| the tint | 0x80 neutral, multiplied into the texel | as modelled |

**The channel order is the one that would be easy to get backwards**, and there
is a measurement for it: 2,622 emitters carry colour curves, and of their 7,866
channels only 21 red, 29 green and 35 blue name a row that is empty. A reversed
order would pile those on one channel; spread evenly, they are deliberate.

Cure 4's polar mesh reads `colour_curves = 0x66e`: red from row 14, green and
blue from row 6. **Row 14 is all zeros.** Its red really is off, and the cyan is
the file's own.

### The coincidence that hid a wrong model

`curves()` read the section's leading word as a row count. It is not one -- it
is row 0's own four-byte header -- but it holds 15 in every effect on the disc,
and every section holds exactly 15 rows. Two coincidences that make a wrong
model look right, and it only takes one effect built differently to break it.
The count comes from the section's length now, capped at the sixteen a four-bit
nibble can name.


## 20. Cure 4 on the console: the reference, and the claim it settles

`capture_cure4.py` stages the spell on the original the way `oracle.py` stages
the others -- Gariland has no Priest -- and keeps the frames:

* the caster's primary skill set poked to **White Magic (0x0a)**, whose list
  opens Cure, Cure 2, Cure 3, **Cure 4**, Raise, Raise 2;
* **the learned bitmap is wider than `skill_setup` writes.** Filling
  +0x99..+0x9e left "No Abilities can be used" and the set greyed out; +0x90 to
  +0xb0 opens it. That is the whole of what blocked three attempts;
* **MP was never the blocker.** Cure 4 costs 10 and the caster had 16 -- the
  spell list shows the costs, which is the cheapest way to find out. MP sits at
  +0x2c with its maximum at +0x2e beside HP at +0x28, and a poke there sticks
  (99 after 125 frames);
* the turn menu is **Move / Act / Wait / Status / Auto-battle**: the sets are
  one level in, behind Act. Two downs from the top is Wait, which ends the turn
  and was how two runs quietly threw themselves away.

### What it shows

The spell washes the field dark blue for 541 frames, flashes the screen
white-blue with a four-pointed star over the target, and settles to a blue-white
glow and the healing number. Of the brightest pixels at the flash:

    RGB (158, 201, 236) -- blue strongest, red weakest

**It is blue-white, not green.** The render was right and the memory was wrong;
the file had already said so (`colour_curves = 0x66e` takes red from row 14, and
row 14 is all zeros), and the console agrees. An effect's colour is a
measurement, like everything else here.


## 21. The two swords on the console: same shapes, and a field we never draw

`capture_ability.py OUT SET INDEX` stages any ability the same way -- Stasis
Sword is `0x1d 0`, Night Sword `0x20 0`, Cure 4 `0x0a 3`.

| | console | our render |
|---|---|---|
| Stasis Sword, its pillar at full height | **118.1** mean luminance | **5.9** |
| Night Sword, its blade at full height | **186.0** | **14.4** |

The shapes match and the colours match: the console's ice pillar is the same
white-blue column our decoder draws, its brightest pixels measuring RGB
(185, 223, 253). What does not match is everything around it. **The console
whitens the whole field while the effect plays** -- Night Sword's terrain, units
and sky all go white -- and the blade then sits on a lit scene, where ours sits
on nothing. Twenty to thirty times the luminance, from the background alone.

That whitening is not bloom and not an artefact: it is the effect's own
**colour tracks**. `battle_effect_code_script_28_step_child_timeline` recolours
"the affected units, the caster, the current target and the screen" from four
tracks of the timeline, each with its own keyframes, duration and preset -- the
state for them (`color_keyframe[4]`, `color_remaining[4]`) is decoded here and
**nothing applies it**.

So the answer to "the main layer is too transparent", after the blend model, the
15-bit frame buffer, the shrink-to-fit and the black background, is this: the
layer is right and the field is missing. Transcribing those four tracks is what
is left, and it is worth more than any sixth mesh family.


## 22. The four colour tracks, decoded -- and why they are not the missing field

`battle_effect_code_script_28_step_child_timeline` recolours four things, and
`--tracks` now reads all four: **affected units, caster, target, screen**. They
sit after the child timeline's five keyframe tables and three sound tracks, at
section 7 + 0x32e; a palette track is 0xc8 bytes and the screen's 0x12c, each 33
keyframes of `duration`, `colour[3]` as **signed bytes** and `preset`. A
keyframe lasts `duration * 8` frames, a duration of 0 lasting one, and `preset`
bit 7 says the colour is an **offset** applied through one of
`battle_map_blend_background_gradient_color`'s eleven modes -- current,
current/2, its grey, base, restore and the rest.

### Correction: they do carry it, and reading one keyframe hid it

An earlier pass here concluded these tracks were "overwhelmingly negative" and
could not be the console's bright field. **That was wrong**, and wrong for a
precise reason: a keyframe does not set a colour, it *starts a fade*
(`battle_map_blend_background_gradient_color(mode, duration, r, g, b)`), and
sampling one keyframe at a frame lands in whichever the effect is sitting in.
Night Sword sits in a long `(0, 0, 0)` tail, and its flash is a **one-frame**
keyframe of `(63, 63, 63)` -- doubled to `(126, 126, 126)` -- three keyframes
earlier. `track_offsets` walks them with the fade now.

Night Sword's screen track reads, in frames:

    0..8    base/2   offset (-64, -64, -64)
    8..40   current  set    (0, 0, 0)
    40..48  base/2   offset (-64, -64, -64)
    48..49  base     offset (63, 63, 63)
    ...
    91..595 base     offset (0, 0, 0)

Overwhelmingly **negative**: the effect *darkens* what it plays over. Painting
those offsets as a background makes the picture blacker, which is what trying it
did -- Stasis Sword's mean luminance did not move off 5.9 against the console's
118.1.

What they modulate is the **map**: `battle_map_color_field` for the units,
`battle_map_modify_background_gradient` for the sky. The console's bright field
is the battlefield itself, lit, with the effect's own additive sprites
saturating over it. A preview has no battlefield, and no track supplies one.
Applying them would mean inventing a map to offset, so they are decoded, dumped
and left alone.

**That closes the "too transparent" thread.** The layer is right, the blend is
right, the colours are right; what is missing is the scene underneath, and
nothing in the effect file holds it.


## 23. Drawing an effect on the map: `--over`, and what still differs

`effect_anim.py 163 --render DIR --size 256x240 --anchor 112,150 --over SCENE.png`
starts each frame on a picture of the battlefield instead of black and draws the
effect's parts B+F against it, exactly as against anything else. A capture frame
of the darkened field works as the scene -- `capture_ability.py` leaves plenty.

Stasis Sword, our decode on the map against the console at the same moments:

| | ours | console |
|---|---|---|
| the pillar rising | 26.2 | 31.2 |
| at mid height | 30.2 | 34.0 |
| **at the flash** | **33.0** | **118.1** |
| the spike fading | 29.3 | 33.3 |

Shape, position, colour and timing match, and the mean luminance is within
about 15 % for three of the four. **The flash is where it parts company**, and
for a reason a fixed background cannot fix: on the console the effect *lights
the scene* -- its flare raises the terrain, the units and the sky together --
while a composite can only add to a photograph of them. The console's picture is
also softer and wider, which is its bloom.

So the honest statement of where the decoder stands: it reproduces what the
effect **draws**. It does not reproduce what the effect **lights**, and nothing
in the effect file would let it -- the light belongs to the map renderer.


## 24. The tracks applied to the map: what matches and what does not

`--over` now applies two of the four tracks to the scene it draws on, and only
to it -- without a map there is nothing to recolour. The screen track offsets
the background gradient; `battle_map_color_field` colours the map and its units
from the affected-units track.

Night Sword against the console, mean luminance:

| | ours | console |
|---|---|---|
| the blade appearing | 8 | 7 |
| rising | 8 | 8 |
| at full height | 27 | 12 |
| **the flash** | **64** | **200** |
| after it | 56 | 171 |

**The blade matches to a point or two all the way up**, and the flash arrives on
the frame it should. It first came out **red where the console is white**, and
the read settled it in one line: `base` is
`g_battle_map_background_gradient_transition.colors[i]` -- **the map's own
gradient colour, which a fade never touches** -- and not the colour last
applied. Taken for the latter, the keyframe after the flash offset (126, 126,
126) by (0, -128, -128) and kept the red; from a constant base it offsets black
and clamps away. The same read gives the fade's length, `duration * 8` frames,
and a duration of 0 snapping instead.

With `base` read right:

| | ours | console |
|---|---|---|
| the blade appearing | 8 | 7 |
| rising | 9 | 8 |
| at full height | 12 | 12 |
| **the flash** | **165**, RGB (166, 163, 164) | **200**, white |
| the warm tail | 106 | 171 |

Three moments exact, the flash white and within a fifth. What is left of the
difference is the base a preview does not have -- the map's gradient is black
here -- and the console's bloom. Stasis Sword lands at 131.0 against 118.1 the
same way.

Stasis Sword comes out the other way: a peak of 159.6 against the console's
118.1, brighter rather than dimmer, which is the same arithmetic seen from the
other side. Both are off by a factor the modes decide, so neither is tuned here:
**a magic multiplier that makes one picture agree is how a decoder stops being a
transcription.**

## 25. The parent timeline: its own emitters, its own colour tracks

Section 7 is read through **two** structures, and only one of them was being
read. `battle_effect_tick_channels_t` is the **child** timeline, eight bytes
into the section: five particle channels at 0x004, three sound tracks at
0x284, then its four colour tracks at 0x326, 0x3ee, 0x4b6 and 0x57e.
`effect_timeline_t` is the **parent**'s view of the very same bytes, with its
own `particle_channels[2][5]` at 0x82a, `sound_tracks[2][3]` at 0xd2a and
`color_tracks[2]` at 0xdde -- 0x384 apart, which `main` at 0x14e6 confirms to
the byte.

`battle_effect_code_script_29_step_parent_timeline` steps the first set while
its frame counter is below `phase1_duration` and the second once phase 2 has
begun, through the very `battle_effect_step_emitter_timeline` and
`battle_effect_advance_map_background_track` the child calls on its own. So an
effect runs **three stages in turn** -- phase 1, the child, phase 2 -- and each
stage has five particle channels and four colour tracks of its own.

Reading the child's alone is invisible on a file that keeps everything there,
and total on one that does not:

| | emitters | what was missing |
|---|---|---|
| Stasis Sword, Night Sword, Holy, Flare, Haste | child only | nothing drawn; their phase tracks are a terminator |
| Cure 4 | both | six of its emitters, and the white flash |
| **Meteor** | **phase 1 only** | **the whole effect: not one sprite drawn** |

Meteor is the proof. Its nine emitters are all in phase-1 channels, its
timeline is 229 frames long and rich, its atlas holds a meteor and three
glows -- and the renderer drew an empty frame, because the five channels it
read were the child's and the child's hold only display actions.

There is one gradient, not three, so the stages chain: a stage picks the fade
up where the one before it left off, and writes only inside its own window
(`stage_offsets`). Wiring it changed nothing at all for Night Sword and Holy,
and 18 of Stasis Sword's 66 frames by at most 15 of 255. It took Cure 4's peak
from 57 to 205 against the console's 182, and Meteor's from 150 to 228 against
252.

**A track's last keyframe is a terminator**: `(-128, -128, -128)` with the
offset bit clear and a duration of 70-odd, i.e. hundreds of frames of black. It
always starts at or after its stage's last frame, which is what makes it
harmless -- and what makes clamping each stage to its own window necessary
rather than cosmetic.

### What the file does not hold: the camera

Two of the five spells differ from the console in a way no track explains.
Haste's console frames are **zoomed onto the receiver** and the field around it
darkened; its own colour tracks are empty (every keyframe `(0, 0, 0)` mode 5,
then the terminator), so the darkening is not the effect's. Meteor fills the
whole screen on the console because the camera flies into the rock; ours keeps
the battle camera and the meteor stays the size the quads make it.

Both are `effect_camera_keyframes_21_t main`/`cleanup` at 0x14e6 and 0x16b6,
advanced by `battle_camera_advance_effect_tracks(frame)` -- the one part of the
timeline the preview does not play. Naming it is the point: these two are not
decoding errors.

## 26. The emitter's motion is written as a curve, not as a number

`battle_effect_spawn_emitter_particles` reads **every** geometry field as a
start/end pair lerped by the curve its `curve_indices` nibble names, and it
indexes that curve with the emitter's own step inside the keyframe -- `frame`
is the channel counter the timeline hands it, reset to 0 on entering the
keyframe, and the function's first line is `frame = frame % 160`. The
particle's age drives its colour and nothing else.

    curve_indices[0]  nibble 0 spawn position   1 spawn spread
                             2 velocity base angle  3 velocity spread
                             7 radial speed  (bits 28-31)
    radial speed      min 0x5c, max 0x5e; their ends at 0x60 and 0x62
    base angle        0x2c, end 0x32        spread 0x38, end 0x3e

Reading the starts alone leaves still every emitter whose motion is written as
"from nothing to something". **Haste is exactly that**: its two helices of
roman numerals are emitters 3 and 4, radial speed `0 -> 1280` behind nibble 7
and a base angle whose Z turns `2048 -> 6144` and `0 -> 4096` behind nibble 2 --
one full turn each, half a turn apart, which is the counter-rotating pair the
console draws. With the starts alone both spawn 22 numerals on one spot and the
preview showed a single motionless green block where the original rings the
target.

The third angle matters too. The engine builds the direction with
`RotMatrix(rotation)` over `(0, speed, 0)`, and our sin/cos pair was that
matrix with its Z dropped -- correct wherever the Z is zero, which is every
effect the preview had been checked against, and fatal to Haste, whose whole
ring is that Z.

Without a bound curve the stored **spread is halved** and the start is used
as-is; with one, the lerped value is used whole.

Measured, re-rendering each effect before and after: Stasis Sword, Night Sword
and Holy move by at most 1.2, 2.5 and 2.7 of 255 on their most-changed frame
(47, 53 and 176 frames touched out of 66, 107 and 212), Meteor by 2.3, and
Flare -- which binds a speed curve of its own -- by 22.1.

### An effect lasts its timeline, not its last sprite

`render` stopped at the last tick a quad was drawn on. The parent script keeps
stepping the colour tracks through phase 2 after every emitter is spent, and
that is where Meteor's two seconds of white screen live: the console holds a
flat 252 of mean luminance for about 145 of its 60 Hz frames, between the
impact and the damage numbers. The render window is now
`phase1 + child + phase2` frames at least, which takes Haste from 65 frames to
104 and Meteor from 173 to its full 229.

What is still camera, and still not ours: Haste's zoom onto the receiver, and
Meteor's fly-in -- its first stage is a small rock falling, then the camera
travels up to uncover the real one. Both are `effect_camera_keyframes_21_t`
(§25), and they are why our ring is about twice the radius the console's looks:
the console is zoomed in on the same ring.

## 27. The effect camera, played

`battle_camera_advance_effect_tracks(frame)` drives three tracks -- rotation,
position and zoom -- off three keyframe tables of the same 22n + 2 shape:

    main             0x14e6, 21 keyframes, while frame < phase1_duration
    for each target  0x6b2,  17 keyframes, repeating every spawn_delay per hit
    cleanup          0x16b6, 21 keyframes, relative to the end of that window

**The field names in `effect_camera_keyframes_21_t` are swapped.** The
dispatcher reads `main.position[k]` for `battle_camera_execute_angle_command`
and `main.target[k]` for `battle_camera_execute_position_command`, so the array
called `position` carries the ANGLES and the one called `target` the position.

Each keyframe's selector holds a source in bits 0x1e0 (the effect target, the
caster, the map centre, the current camera, the saved one, a vector given
outright...) and a mode in bits 0x1e00: snap, cosine, cosine q12, linear, three
adds and three shakes. The scanner looks *ahead* -- it arms the first keyframe
still in front of the current frame, with `threshold - frame` as the duration --
and a track is only armed while it is idle, so a keyframe never interrupts a
move still running.

### The tactical view is 0xC00, not ONE

`battle_camera_zoom_map` has two levels and two only: `ONE` (4096) zoomed in and
`0xC00` (3072) zoomed out. A spell is cast from the zoomed-out one, so an
effect whose first keyframe says `zoom = ONE` -- Haste and Meteor both do -- is
asking for **x1.33**, not for nothing. Starting a preview at ONE makes every
such keyframe a no-op, which is what hid Haste's zoom. Measured independently:
correlating the console's own frames onto the scene before the spell gives a
best fit at 1.4-1.6, and that is the 1.33 within the precision of a measurement
taken through a fade.

With the camera played (`effect_anim.py --eye`), Haste's frames sit at the
console's own framing, and Meteor performs the choreography the player sees:
the camera climbs to y = -1197 by frame 54, falls back while the zoom pulls out
to x0.40 by frame 118 -- which is how a rock that large fits on screen -- then
snaps back to x1.06 for the impact and returns to the tactical view by frame
174. Past the edges of the scene picture the preview fills with black, which is
what the console shows there as well.

### The map centre, and the one vector a preview needs

Seven of Meteor's nine emitters are anchored to **the map centre**, not to the
target (the other two hang off the parent particle) -- emitter 0 is born at
y = -1450, a hundred and eleven frames of falling. Its camera asks for the same
place: `map centre` is the source of four of its position keyframes. A preview
is drawn about the target and has no idea where the map centre is relative to
it, so without help the rock is placed as though the two coincided.

`EFFECT_EMITTER_ORIGIN_MAP_CENTRE` adds `max * 14` on x and z and **leaves the
height at 0** -- a tile is 28 units wide, so that is the middle of the
battlefield at ground level. For Gariland `g_battle_map_max_x/y` read 10 and 15,
so the centre is (140, 0, 210); the roof tile the preview is anchored on sits at
(98, -96, 210), which makes the vector from target to centre **(42, 96, 0)**.
That is what `effect_anim.py --map-centre 42,96,0` passes, and it reaches both
the emitters and the camera.

Of the seven effects decoded so far only Meteor is anchored that way, so the
option changes nothing for the other six.

**It is not what the rock was waiting for.** With the vector passed, the
emitters do move onto the field and the camera's `map centre` keyframes resolve,
but the console's huge red sphere still does not appear. Two guesses died on the
way and are worth not making again:

* *the ordering table was dropping it* -- it was not. Emitter 0's depth runs
  `ot` 2, 93, 185, 276 over its fall: in range the whole way.
* *emitter 0 is the rock* -- it is not. Its sequence holds **cell 0, which has
  no polygons at all**, for 180 ticks, and only then draws cell 38 for 42. It is
  a timer, visible once, at frame 123.

Emitters 5 and 3 are not it either: they are nuees of 2 particles a frame over
spawn ellipsoids 256 and 137 units across, with no speed to speak of -- the
embers around the impact, which is why the preview painted flat red there.

## 28. An emitter can be the child of a particle

`battle_effect_code_script_25_update_all_particles` walks every live particle
once a frame and calls `battle_effect_spawn_emitter_particles` **again** when
the particle's flags ask for it:

    flags & 0x000c == 0x4 or 0x8   ->  child_emitter_mid_life (0xc1), every frame
    flags & 0x0003 == 0x1 or 0x2   ->  child_emitter_on_death (0xc0), once, at death

The particle itself is passed as the `transform`, which is what
`EFFECT_EMITTER_ORIGIN_PARENT_PARTICLE` anchors to -- so the child rides its
parent. And the frame handed over is `record->frame_counter`, the effect's own
clock, not the keyframe step a timeline emitter gets: a child reads its curves
and its spawn gate off the global frame.

**No timeline channel ever names a child emitter.** Reading the channels alone
therefore leaves them unborn, and that is the whole of Meteor's missing rock:

    emitter 0  flags 0x0044  mid-life child 1   a TIMER: its sequence holds a
                                                cell with no polygons for 180
                                                ticks, then draws once
    emitter 1  anchor parent particle           5 particles a frame, sequence 1:
                                                the rock and its trail
    emitter 2  flags 0x0004  mid-life child 4   same pattern, 4 rides 2

Wiring it takes Meteor from 6,086 draws to 27,536 -- emitter 1 alone is 16,650
of them, emitter 4 another 4,800. Measured on the effects already reviewed, the
same change moves Night Sword by at most 3.7 of 255 on its worst frame (81 of
130 frames touched), Stasis Sword by 1.9 (48 of 86) and Haste by 1.3 (53 of
104): they have children too, smaller ones.

The recursion is bounded at two generations (`CHILD_DEPTH_LIMIT`), which is all
any file on the disc uses and which keeps a file that makes a particle its own
child from running away.

Still unmodelled, and visibly doing work in the original: emitter 0 falls at 27
world units a frame -- 13991/512, straight out of `radial_speed` with no curve --
and ends 2,400 units below the field. The drag at 0x7c is not integrated.


### The "2" spells are separate abilities with separate effects

`g_battle_effect_ability_ids` keeps them far apart, so capturing one says
nothing about the other:

    0x01f Flare      E031        0x0df Flare 2    E235   (a monster skill set)
    0x020 Haste      E032        0x021 Haste 2    E033
    0x14e Giga Flare E385        0x15d Nanoflare  E408

What has been captured and rendered so far is Flare and Haste -- the console's
own `Effect / Flare` banner and the Time Magic list's entry 0, with `Haste 2`
the line below it, both read off the capture rather than inferred. E235 and
E033 both parse (12 and 9 emitters, 223 and 137 frames) and are unrendered.

### Meteor's remaining emitters, and where its light actually is

    em 6  seq 5  cell 37 alone, two 103x191 quads mirrored -> 206x191 on screen
                 1 particle a frame, motionless at (216, 88, 0), frames 130-166
    em 7  seq 4  5 a frame, life 19, spread 192, 8 units/frame   frames 4-32, 158-173
    em 8  seq 4  4 a frame, life 16, spread 176, born at y = -448 frames 30-68

So emitter 6 is the one big sprite in the file and the other two are nuees of
the same shrinking 39 -> 3 px ball (sequence 4, shared with emitters 4 and 5).

**Cell 39 is the giant one** -- three polygons, 260x364, 260x364 and 185x259 --
and **no sequence plays it**. E047 is an overlay: `effect_handlers.json` gives
it a native `quad_grid_4x4` renderer over frames 130-166, and that is what the
cell belongs to. `mesh_actors` does instantiate it.

Two measurements worth keeping, taken with the render aligned f0 = console 1000:

    frame      90     100    110    120    130    140    150    200
    ours      3.6    30.6   39.5   30.9   47.5  208.7  228.5  154.4
    console 104.2   111.4  105.0   99.2   79.3   67.3   67.7  252.0

* **the white flash is about 55 render frames early, and never ends.** The
  console holds 65-110 through that stretch and only saturates at its frame
  1400; ours is at 208 by frame 140 and never falls below 150 again.
* **between frames 90 and 130 most of the light is missing** -- 30 against 105.

Both point the same way: the file's timeline is 229 frames (458 at 60 Hz) and
the console spends about 550 of its own frames on the spell. Something stretches
it that the preview plays straight through, and until that is found the frames
cannot be compared one to one.

### A native renderer's keyframe is not a particle spawn

`battle_effect_code_script_28_step_child_timeline` reads a keyframe's
`selector & 7`: zero means an ordinary particle emitter, anything else is
`slot = (selector & 7) - 1` and the handler in that slot takes the keyframe
over. `mesh_actors` already honoured it; `schedule` did not, and drew those
keyframes **a second time** as particles.

That is worse than a duplicate, because the geometry record is then read
through the wrong view. For a textured-quad renderer 0x14 and 0x16 are
`texture_u` and `texture_v` (`effect_textured_quad_geometry_view_t`), not a
spawn position. Meteor's emitter 6 carries (216, 88) there, and the preview
flew its 206x191 quad to (182, 246) -- right off a 256x240 frame -- while
`mesh_actors` drew the real one in place.

Skipping them removes 540 ghost draws from Meteor, 2,160 from Holy (emitters 3,
4, 5, 7, 8 and 13 were all phantoms) and 66 from Cure 4. Stasis Sword, Night
Sword, Flare and Haste have no native renderer and do not move.

### The battle's drawing area starts at x = -128

`battle_state_init_deployment_display`:

    SetDefDrawEnv(&g_main_gfx_draw_envs[0], -0x80, 0, width + 0x80, height);
    SetDefDispEnv(&g_main_gfx_display_envs[0], 0, second_y, width, height);

The drawing area's origin is **-0x80**, so a primitive written at x = 0x80 is
drawn at pixel 0. That is why the 4x4 quad grid writes `(column << 6) + 0x80`:
its 128..384 is exactly the 256-wide screen, not a band off to the right.

The preview had been centring screen-space quads on its own frame, which put
Meteor's rock three quarters off the right edge -- the renderer was running, its
sixteen quads were being built correctly, and they were simply drawn in the
wrong place. `SCREEN_ORIGIN_X = -0x80` is the whole fix.

### The script outlives the timeline

Holy's and Meteor's scripts have the same shape, and it is not a straight run:

    1e jump_after_total_duration -> the tail
    29 step_parent_timeline
    25 update_all_particles
    00 jump_and_yield            -> back to 1e
    (tail:)
    25 update_all_particles
    16 jump_if_particles_eq 0    -> end
    00 jump_and_yield            -> back to the tail

Once the timeline's frames are spent the script keeps calling
`update_all_particles` **until no particle is left**. An effect therefore lasts
its timeline *plus* however long its last particles take to die, which is part
of why the console spends about 550 frames on Meteor where the file's timeline
is 458. The preview cuts every particle's life at the end of its phase
(`die = min(span, born + life)`) and so cannot show that tail.

No unknown opcodes in any of the seven effects decoded so far.

### The particle tail, and what it is worth

`_emit` clamped every particle's death to the end of its own phase
(`min(span, born + life)`). A stored lifetime now runs its full count instead,
which is what the script's tail does in the original. Two corrections came with
it:

* **the spawning**, not the living, is what the phase bounds. A keyframe's `to`
  can run far past its phase -- Holy's reach 600 against a 229-frame timeline --
  because `battle_effect_step_emitter_timeline` only steps the channel while the
  phase's counter runs.
* **an animation-driven particle (-1) is still clamped to its phase**, and that
  is an approximation. Its real bound is its sequence's frozen frame, but some
  sequences loop back *before* reaching one -- Holy's sequence 0 does -- which
  makes the particle immortal on this reading: emitter 10 drew 12,340 times out
  to frame 811. Whatever frees it is not in
  `battle_effect_code_script_25_update_all_particles`.

The tail is worth little in practice, because most particles are
animation-driven: Meteor gains 225 draws, Cure 4 twelve, the other five none.

### Where Meteor's rock is NOT, after four eliminations

With `SCREEN_ORIGIN_X` applied, Meteor and Holy render **byte for byte the same**
-- 0 of 229 frames differ. The 4x4 grid was never drawing anything to move, so
the origin fix is correct and invisible. The rock is still missing, and these
four readings are now ruled out:

* **not emitters 5, 3, 7 or 8** -- nuees of 2 to 5 particles a frame over spawn
  ellipsoids 137 to 192 units across, playing the shrinking 39 -> 3 px ball of
  sequence 4. Embers.
* **not the native renderer.** E047 has exactly one (`src/effect/` holds a
  single `effect_e047_*` file), and all sixteen of its quads share ONE texture
  window -- the source writes `u = scroll_u + texture_u`, `u + texture_width`
  for every cell. With `texture_width` 7/2 = 3 that is a 3x3 texel window
  stretched over the screen: a wash, not a rock. And at (216, 88) the atlas is
  empty -- alpha 0 across the window -- so it draws nothing at all.
* **not a lost half of the atlas.** E047's section 9 is 66,564 bytes with
  `0x403 = 1`, so the picture is **256x256**, and `effect_rip` reads it as such.
  The cells' own polygons reach u = 239, well inside it.
* **not a frame group.** `battle_effect_render_particle_sprite` indexes cells
  through `frame_group_index`, a per-emitter table selector -- but section 0
  opens with a group count of **1** in every effect decoded so far, and all
  their emitters carry group 0.

### Found: the cell table was being read one slot early

`battle_effect_render_particle_sprite` looks a cell up in **two** steps, and
they were being collapsed into one:

    g_battle_effect_frame_data = (u8*)header + header->frame_data + 4;   /* set_frame_data_pointer */
    frame = *(u16*)(fd + sprite_frame_index * 2
                       + *(s16*)(fd + frame_group_index)) + fd;

So `fd` is **four bytes into section 0**; the halfword there is the frame
GROUP's offset (2 in every effect read so far, one group per file); and the cell
table starts at `fd + that`, i.e. at section 0 + 6. Reading it from section 0 + 4
-- "two head words, then the offsets" -- shifted every cell one slot early, and
invented a trailing one out of whatever followed the table.

That is the whole of Meteor's missing rock. Its emitter 0 falls for 111 frames
playing sequence 0, which asks for cells **0 and 38**, and read correctly both
are three polygons of 260x364, 260x364 and 185x259 -- the rock that fills the
screen. One slot early, cell 0 landed inside the table (drawn as nothing at all,
which is what made emitter 0 look like a "timer") and cell 38 landed on an 8x8
spark.

E047 has **39** cells, not 40; the fortieth was the table's tail read as a
record, which is where the 166-polygon, 30545x26882 nonsense came from. Every
effect loses its phantom cell the same way: Stasis Sword 128 -> 127, Night Sword
56 -> 55, Holy 60 -> 59, Cure 4 63 -> 62, Flare 35 -> 34, Haste 35 -> 34.


## 29. Three more things the decompilation settled about the rock

Finding the cell table was not enough: the rock was decoded and still never
appeared. Three separate readings were wrong, each confirmed against the source
or against the console's own memory.

### The camera matrix has three signs we did not have

`g_battle_camera_matrix` (0x80098a24), read out of a saved Gariland state at
tilt low and the isometric yaw:

    [ 2896     0  -2892 ]     / 4096 = [  0.707   0.000  -0.706 ]
    [-1292  3661  -1294 ]             [ -0.315   0.894  -0.316 ]
    [ 2584  1830   2588 ]             [  0.631   0.447   0.632 ]

A plain `Rx(pitch) * Ry(yaw)` gives the x of the depth row, and the z of the
first row, and the x of the second, with the opposite sign. It did not show on
anything checked so far because almost every effect moves along world y, where
the signs agree. It showed on the rock, which is born 1,354 units up:
`battle_effect_render_particle_sprite` ends with `if (depth < 0) return;`, and
the wrong row put it just below zero.

### The depth is measured from where the camera IS

That same function takes its depth from `RotTrans` through the **current**
camera matrix, translation and all. The preview applies the effect camera to
the screen as a 2D pan and zoom, so it has to subtract the camera's position
before measuring depth, or every sprite is judged from a camera that never
moved.

### A held cell still moves

`play_window` returns one entry per cell *change*, and a cell can be held for
hundreds of ticks -- the rock holds one for 180 while it falls 2,400 units. The
engine re-runs `RotTrans` every frame. One entry placed at the particle's birth
is drawn in the wrong place for the rest of the hold and, worse, judged for
depth there: the rock read as behind the lens on the frame it was born and was
dropped for its entire fall. A moving particle is now emitted frame by frame
(`_per_frame`), which takes emitter 0 from 1 draw to 107 and Meteor from 27,217
to 30,163.


## 30. A cell's width and height are UNSIGNED, and the wrap is the mirror

`battle_effect_submit_sprite_to_ordering_table` writes

    quad->u1 = quad->u3 = quad->u0 + frame->width;
    quad->v2 = quad->v3 = quad->v0 + frame->height;

into a POLY_FT4's **u8** fields, and `battle_effect_sprite_frame_t` spells both
`width` and `height` as `u8`. Reading them signed -- which this decoder did, to
explain the cells whose quad "mirrors" -- is wrong twice over:

* the mirroring is the **wrap** of that u8 addition. u0 = 39 plus width 224
  gives u1 = 7, and a quad whose u runs 39 -> 7 interpolates backwards. No sign
  is involved.
* a width read as -96 sends the window off the left of the atlas. Meteor's rock
  carries `u, v = 8, 8` and `w, h = 160, 224`; read signed that is a window at
  u = -88, which samples nothing, and the rock drew as a black hole with a red
  halo around it. **Read unsigned, that window is the rock** -- an incandescent
  mass with the same ragged dark holes the console shows.

So the renderer now takes `u1 = (u + w) & 0xff` and `v1 = (v + h) & 0xff`, which
gives the mirror where the addition carries and the true window where it does
not.

While confirming it: the dark core of those fireballs is in the data. The centre
texel of each is palette index 255, and `palette[255] = 0x0000` -- transparent.
The console fills it by stacking the cell's three polygons, two of them additive
copies of each other.

## 31. A colour mode does not just add: `base/2` halves the scene

`battle_map_blend_background_gradient_color`'s mode picks what the target
colour is BUILT FROM, and two of the five modes these files use halve it:

    case MAP_COLOR_MODE_BASE_HALF:
        target_red = (colors[i].red << 15) + (red << 16);   /* base/2 + offset */

Taking `base` for black -- "a preview has no map" -- collapsed every one of
those into its offset alone. Since a `base/2` keyframe is written as a small
offset on top of a halved gradient, **a darkening read as a brightening**.
Flare is the clearest case: the console drops from 52 to 16 mean luminance over
its charge while the preview climbed to 62.

It is not a corner case. Across the seven decoded effects, of 330 offset
keyframes:

    mode 5 base/2     226        mode 4 base        61
    mode 8 restore     37        mode 0 current      5
    mode 1 current/2    1        (no grey mode is used at all)

Each rendered frame now carries `(gain, r, g, b)` and the scene is multiplied
before the offset is added.

**The two tracks' gains must not compound.** `affected_units` colours the units
and `screen` the background gradient; a preview puts both on one picture, so
their offsets add but applying each gain in turn halves the scene twice over
(0.25). That mistake flattered the effects that need darkening and broke the
two that need white.

Measured against the console, root-mean-square of the mean-luminance curve at
each effect's best alignment:

    effect   no gain   gain twice   gain once   peak    console
    Stasis      10.7         10.1         3.9   150.7     136.1
    Night       35.1         21.1        20.9   188.1     194.7
    Cure 4      32.2         14.0         6.9   183.1     181.6
    Flare       25.3         16.7        12.7   138.4     152.0
    Haste       21.2         10.6         4.8    51.8      74.7
    Holy        29.9         42.1        35.6   198.9     252.0
    Meteor      58.4         76.6        71.8   237.7     252.0

Five improve, two do not, and the mean goes 30.4 -> 22.4. **Holy and Meteor are
the two whose console peaks saturate at 252**, and the gain holds them under
it. The model is an approximation -- the engine applies the gradient to the
map's own polygons through `battle_map_color_field`, not to finished pixels --
and that is where the remaining error for those two lives.

## 32. A particle is only tinted when its emitter asks to be

`battle_effect_update_node_from_work` reads the colour curves for a work record
carrying `EFFECT_WORK_FLAG_COLOUR_CURVES` -- bit 6 of the geometry entry's
`flags`, copied onto the record -- and hands every other particle a flat
neutral:

    if (work->flags & EFFECT_WORK_FLAG_COLOUR_CURVES) {
        battle_effect_render_particle_sprite(work->data,
            g_effect_palette_table[work->colour_curves[0]].factor[work->palette_frame], ...);
    } else {
        battle_effect_render_particle_sprite(work->data, 0x80, 0x80, 0x80);
    }

14 of the 72 emitters across the seven decoded effects do not carry it and were
being tinted by whatever palette row their `colour_curves` nibbles happened to
name. Measured: only Cure 4 moves (75 of 116 frames, at most 4.1 of 255);
Stasis Sword, Night Sword, Flare and Haste are identical to the pixel.

### What the audit ruled OUT, with its numbers

So the same ground is not walked again:

* **the camera's rotation track.** Five of the seven effects carry one and at
  least one turns a full 4,096-unit yaw in twenty frames. It cannot be played:
  the preview's scene is a photograph, not geometry. (It is also the "Holy spins
  360, we are not doing that" the port set aside from the start.)
* **the `caster` and `target` colour tracks.** They recolour unit sprite
  palettes, and a preview draws no units.
* **`EFFECT_EMITTER_VELOCITY_TOWARD_TARGET`.** Not one of the 72 emitters uses
  it -- 60 are `outward`, 12 `inward` -- and the case is empty in the source.
* **homing** (2 emitters of 72), **velocity-oriented sprites** (3), and the four
  **grey colour modes** (0 keyframes).

### Still open

`battle_map_color_field` applies the gradient to the map's own polygons; the
preview applies it to finished pixels. That is where Holy's and Meteor's
remaining error lives -- they are the two whose console peaks saturate at 252,
and the `base/2` gain holds them under it.
