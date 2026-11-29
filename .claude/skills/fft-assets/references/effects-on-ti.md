# Putting an original effect on the TI-89

Everything here is measured: the choreography from the disc with
`tools/effect_anim.py`, the drawing costs from
`.claude/skills/ti89-c-dev/reference/ti68k-performance.md`, which took them
with `ti-cycles` on datasheet timings.

## What changed: the console is no longer in the loop

The decoder now plays an effect's choreography straight from `EFFECT/Exxx.BIN`
-- cells, sequences, emitters, their children, the colour tracks and the effect
camera -- so **an effect can be rendered, measured and budgeted without running
the PlayStation**. `reading an original effect` (`effects.md`) holds what each
section means; this page is only the port.

That matters for budgeting more than for pictures: the numbers below come from
walking the real timeline, not from counting pixels in a video.

## The load, measured

Per 30 fps frame, over each effect's whole run, quads counted with their
`ticks` so a held cell counts on every frame it is up:

    effect   quads/frame   peak   filled px/frame   peak px
    Stasis          50.9    132            25,284    95,125
    Night           76.1    251           193,355   737,896
    Holy           124.8    438            78,089   420,724
    Cure 4          59.5    150            27,306    84,519
    Flare          171.8    237           246,978   351,451
    Haste           53.3    152            13,421    31,185
    Meteor         325.6    488           644,399 1,741,036

"Filled px" is the quads' total area with overlap, at the PlayStation's
256x240. A TI screen is 16,000 px, so Meteor paints **ten screenfuls a frame**
on average and twenty-eight at its peak. That is the real shape of the problem:
not the number of sprites, the fill rate.

## What a quad costs here

At the TI's 0.625 linear scale (160/256), sorted by the longest side:

    effect    <=4px    5-8    9-16   17-32   33-64    >64
    Stasis     2.2%  38.8%   47.9%    7.6%    2.2%   1.3%
    Night      0.1%   0.1%    3.0%   29.5%   64.7%   2.6%
    Holy       3.5%  31.0%   53.3%    4.4%    6.8%   0.9%
    Cure 4     6.9%  25.9%   51.4%   15.0%    0.8%   0.1%
    Flare     27.3%  13.6%   13.9%   21.7%   22.6%   0.9%
    Haste      0.0%  45.5%   51.1%    3.4%    0.0%   0.0%
    Meteor    33.3%  13.0%   20.0%   19.5%   10.4%   3.8%

Two families, and they want opposite treatments:

* **Stasis, Holy, Cure 4 and Haste are made of small quads** -- 80 to 97 % at
  16 px or under. Grey masked sprites: 4,600 cycles at 16x16, 2,700 at 8x8.
* **Night Sword is made of big ones** -- 94 % between 17 and 64 px. Those are
  its blade and its burst, the parts the port exists to show.
* **Flare and Meteor are both**: a third of their quads are 4 px or less
  (sparks) and a quarter are 17 px or more.

## The budget, and the three concessions that buy it

A frame is 360,000 cycles. The scene behind the effect is already on screen and
is restored by its dirty boxes, so call it **230,000 for the effect at 30 fps**.

Drawing every quad as a sprite, nothing fits -- 1.5x over for Haste, 19.8x for
Meteor. Three concessions, each measured:

**1. A spark is a pixel, not a sprite.** A quad of 4 px or less is a pixel OR
at ~200 cycles instead of a 2,700-cycle 8x8 sprite. That is a third of Flare's
and Meteor's quads for 7 % of the price.

**2. A quad over 16 px is a dithered flat, not a texture.** `GrayFastFillRect_R`
does 160x100 in 37,000 cycles -- **2.3 cycles a pixel**. A 32x32 flat costs
~2,400 against 10,900 for a 32-wide masked sprite, a 64x64 one ~9,400 against
~22,000. The texture inside these quads is a glow with a bright core; four greys
of dither carry that, and the white outline rule does not apply to light.

**3. Effects run at 15 fps.** The battle already redraws only what changes, and
an effect that steps every other frame has **720,000 cycles** a step. Nothing in
the choreography depends on 30 fps: the hold counts are in 60 Hz ticks and halve
cleanly.

With all three:

    effect     mean      peak   vs 230k (30fps)   vs 720k (15fps)
    Stasis   211,810   433,296            1.9x            0.6x   fits
    Cure 4   224,738   615,137            2.7x            0.9x   fits
    Flare    469,306   627,206            2.7x            0.9x   fits
    Haste    221,821   555,900            2.4x            0.8x   fits
    Night    317,699   830,651            3.6x            1.2x   trim
    Holy     549,142 1,499,568            6.5x            2.1x   trim
    Meteor 1,078,482 2,155,346            9.4x            3.0x   trim

**Four of the seven fit outright.**

## The three that do not, and what to do with each

* **Night Sword, 1.2x.** It is over on its peak frames only, and what is over is
  the blade. This is the one to let through: the user's standing note on this
  effect is that the blade must be *more* visible, not less. A 1.2x frame at
  15 fps is 830k against a 720k step -- one dropped frame at the burst, nothing
  a player reads as a stutter.
* **Holy, 2.1x.** Its 438-quad peak is the ring stack plus the beam plus the
  wash. Cap the per-frame quad count at ~200, dropping the smallest first: the
  beam and the rings are all in the 9-16 px band and survive, the 31 % of 5-8 px
  motes thin out. Its 360-degree camera turn is already out of scope.
* **Meteor, 3.0x.** Two separate problems. The rock itself is three polygons of
  260x364 -- at TI scale 162x227, a 37,000-cycle flat, and **worth paying for**:
  it is the effect. The other 325 quads a frame are the trail and the embers;
  cap them hard, one in three. The camera's pull-out to x0.40 cannot be
  reproduced, so the rock has to be authored smaller than the file says or it
  fills the screen for two seconds.

## What it costs in bytes

Only quads of 16 px or less become sprites; the bigger ones are flats and cost
nothing but their corners.

    effect   cells   polys   sprite bytes (2 planes + mask)
    Stasis     126     297     5.5 KB
    Haste       34      38     2.0 KB
    Cure 4      58      68     1.8 KB
    Holy        53      57     1.0 KB
    Night       54     112     0.6 KB
    Flare       34      34     0.5 KB
    Meteor      39      63     0.4 KB

**11.8 KB for all seven.** That is an archived data file read in place, not a
problem. The choreography itself -- keyframes, emitters, curves -- is a few
hundred bytes an effect and can ship decoded rather than as the original
section 7.

## What will not be ported, and why

* **The effect camera's rotation.** Five of the seven carry one, at least one a
  full yaw turn in twenty frames. The scene is a photograph composed offline per
  orientation; it cannot rotate. (This is the "Holy spins 360, we are not doing
  that" the port set aside from the start.)
* **The camera's zoom.** The tactical view is 0xC00 and effects ask for ONE, a
  x1.33 push-in, and Meteor pulls out to x0.40. A pre-composed scene cannot
  scale. Pan is the only camera move that transposes, as scrolling.
* **Additive blending.** Four greys have no accumulation; a stack of nineteen
  glows is one dithered shape. This is what the `base/2` colour gain already
  approximates on the preview side.
* **Per-particle colour curves.** They fade a particle over its life across
  r/g/b; with four greys that is at best three dither patterns deep.

## The order to build it in

1. **Haste** -- 0.8x, 38 polys, 2 KB, no big quad at all, and its two
   counter-rotating rings of roman numerals are the whole effect. The cheapest
   complete proof.
2. **Stasis Sword** -- 0.6x, already reviewed and approved on the preview.
3. **Cure 4** and **Flare** -- 0.9x each; Flare exercises the spark-as-pixel
   path on 27 % of its quads.
4. **Night Sword** -- the first one allowed to overrun, and the one whose big
   quads prove the dithered flat.
5. **Holy**, then **Meteor** -- both need the quad cap, and Meteor needs its
   rock re-authored for a camera that cannot pull out.

## Pre-rendering the frames instead: measured, and not worth it

The obvious alternative to replaying the choreography is to ship the frames as
2D sprites. Each effect's bounding box clamped to the screen, two planes, at
15 fps:

    effect   frames   TI box     raw       ZX0 est.
    Haste        33    52x73    32.9 KB     9.9 KB
    Flare        38    88x100   81.6 KB    24.5 KB
    Stasis       33   101x100   83.8 KB    25.1 KB
    Night        54    87x100  116.0 KB    34.8 KB
    Cure 4       50   160x100  195.3 KB    58.6 KB
    Meteor       96   160x100  375.0 KB   112.5 KB
    Holy        106   160x100  414.1 KB   124.2 KB

**390 KB packed for the seven, against 11.8 KB of replayed sprites** -- 33x.
And it buys no CPU: ZX0 unpacks at 41 cycles a byte, so a 4,000-byte frame is
**164k cycles**, 23 % of the 15 fps budget before anything is drawn. A ZX0
stream is not random-access either, so each frame would need its own block and
the ratio would fall to 40-50 %, i.e. ~550 KB.

The one exception is **Haste at 9.9 KB** -- small enough to keep as a fallback,
not as a strategy.

## Four greys: quantise the scene once, then draw the effect over it

The preview's `--ti` quantises **scene and effect together**, and that is not
what the calculator does. The scene is already four greys, composed offline;
the effect is drawn on top through its own mask. Quantising the sum lets the
scenery eat all four levels, and a `base/2` keyframe drops the whole screen to
black.

Composing the way the TI will -- scene quantised once, effect laid over it --
the effects read. Four variants tried on Stasis Sword:

    two levels (halo grey, core white)     legible, but merges with pale scenery
    + a black outline around the halo      clearly better: the silhouette reads
    core white only, black outline         sharpest, loses the glow
    dithered halo, white core, outline     best balance

**The black outline is what makes it work.** The project's rule is a white
outline for sprites against scenery; an effect is already white, so it needs
the opposite -- one dilated pixel of black between the glow and the map.

The threshold has to be **per effect**, not global. On the same settings:
Stasis Sword, Night Sword and Flare read perfectly; **Cure 4's sparse halo
turns into hatched noise** because the outline follows every mote, and
**Haste's rings nearly vanish** because its light is faint. Cure 4 wants a
higher core threshold with no outline on the motes; Haste wants a lower one.

## The camera, measured in TI pixels

How far each effect's camera actually moves, converted at 0.625:

    effect    pan x    pan y   zoom min   zoom max
    Stasis        0        0       1.00       1.33
    Night         0        9       1.01       1.33
    Holy          0       27       1.00       1.33
    Cure 4        0        9       1.01       1.33
    Flare         0        0       1.01       2.22
    Haste         0        0       1.03       1.33
    Meteor       19      629       0.53       1.41

* **Horizontal pan is zero everywhere but Meteor (19 px).** Scrolling left and
  right buys nothing.
* **Vertical pan is 9 to 27 px** for Night Sword, Cure 4 and Holy -- trivial as
  a scroll of the composed view, and worth doing: it is the camera leaning into
  the target. Meteor's 629 px is a different animal.
* **Every effect asks for x1.33** at some point, the push-in from the tactical
  view. It can simply be skipped: it adds no information, only emphasis.
* **Only two need a real scale change**: Flare to x2.22 and Meteor down to
  x0.53.

### Simulating the pull-out

Tried on Meteor's scene in four greys: a pan of 30 px works against a composed
view with margin; 60 px runs off it. A x0.53 pull-out leaves the scene occupying
half the screen with black around it -- so it needs a view composed **1.9x
larger than the screen**, 304x190, which is 38x190x2 = **14.4 KB** in two
planes against 4 KB for a screen-sized one. That is affordable, and it is the
shape of the user's suggestion: keep a coarse, wide view for the pull-out and
the normal one for everything else.

## What the seven actually cost, replayed

Sprites are only the quads of 16 px or less (the bigger ones are dithered
flats). Quantised to four greys plus a mask at the TI's 0.625 scale, and
deduplicated:

    effect    unique sprites    bytes
    Stasis               113    4.5 KB
    Cure 4                27    1.5 KB
    Haste                 26    1.6 KB
    Flare                 14    0.5 KB
    Meteor                13    0.4 KB
    Holy                  12    0.5 KB
    Night                  9    0.4 KB
    ------------------------------------
    sum per effect       214    9.6 KB
    pooled across all    204    9.4 KB   (-2%)

**Pooling buys 2 %.** Approximate dedup does not save it either: allowing a
sprite to stand in for another of the same size differing by up to 1, 2, 4 or 8
pixels gives 9.3, 9.3, 9.1 and 8.6 KB -- **9 % at eight pixels of error**,
which is already a visible change at this size. These are animation frames of
one shape shrinking, so every cell genuinely differs. Factoring sprites is not
the lever.

The lever is **not storing the draws**. The choreography can either be
simulated from its own data or baked into a list of (frame, sprite, x, y):

    effect   emitters  seqs  keyframes   simulated   baked at 15 fps
    Stasis         12    11         32      1.6 KB          4.6 KB
    Night           8     6         24      0.7 KB          5.2 KB
    Holy           16    11         32      1.2 KB         30.4 KB
    Cure 4         16    14         41      1.1 KB          7.2 KB
    Flare           6     3         10      0.5 KB         16.1 KB
    Haste           5     4          9      0.5 KB          4.1 KB
    Meteor          9     6         27      0.7 KB         73.6 KB
    ---------------------------------------------------------------
    total                                   6.2 KB        141.2 KB

Baking is **23x** dearer, and simulating costs almost nothing in CPU: a
particle's step is an add, a multiply by the damping and the gravity term --
tens of cycles against the thousands its sprite costs to draw.

### The answer

    sprites        9.4 KB
    choreography   6.2 KB
    --------------------
    seven effects 15.6 KB

Against **390 KB** for pre-rendered frames: **25x less**. 15.6 KB is one
archived data file read in place, and it leaves the per-effect thresholds and
the dithered flats free.

## The thresholds that worked, per effect

Composed the way the calculator will -- scene quantised once, effect over it,
one dilated pixel of black between the glow and the map -- at 15 fps. `core` is
the 65th percentile of the effect's own lit pixels, scaled where its light is
faint:

    effect   halo  core  outline on   dithered halo
    Stasis     12   152  the halo     yes
    Night      12   112  the halo     yes
    Holy       12   105  the halo     yes
    Flare      12   226  the halo     yes
    Meteor     12    88  the halo     yes
    Cure 4     14    28  the CORE     yes
    Haste       5    39  the halo     no

Two needed their own treatment, and both failures were instructive:

* **Cure 4 at halo 28 showed almost nothing**, and at halo 12 with an outline on
  the halo its sparse motes turned into hatched noise -- the outline follows
  every speck. Outlining the **core** only, with the halo dithered, reads.
* **Haste's light is faint**: the generic 65th percentile put its white at 72
  and the rings vanished. At 0.55 of that (39) with no dither -- its glyphs are
  small and a checkerboard eats them -- the roman numerals read.

The lesson for the port: the halo/core split is per effect and belongs in the
effect's record, not in the renderer.


## Reading the camera move before drawing anything

`effect_anim.py --camera` now names what the camera does, because the four
answers have four different prices on a scene that is a photograph: a pan is a
scroll, a zoom a second composed view, a turn impossible. Over the seven:

    Stasis   zoom in x1.33; camera turn 27 degrees
    Night    zoom in x1.33; camera turn 27 degrees
    Holy     travelling 24 px up/down; zoom in x1.33; camera turn 360 degrees
    Cure 4   zoom in x1.33
    Flare    zoom in x2.22; camera turn 27 degrees
    Haste    zoom in x1.33
    Meteor   travelling 593 px up/down; zoom in x1.41; pull-out x0.53; turn 360

The 27-degree "turns" on four of them are a lean, not a spin, and can be
ignored. **Holy's 360 is real** -- it is the spin the port set aside from the
start, found here by reading the file rather than by watching the console.

## The pull-out costs no bytes: subsample the view you already have

Storing a second, wider composed view per orientation would be 4 KB raw and
~1.5 KB packed, i.e. ~6 KB a map for the four -- per map, and the campaign has
many. It is not needed.

A x0.53 pull-out is the normal view with **one pixel in two**, and that reads:
the buildings stay recognisable at 80x50 in four greys. In two 1-bit planes
taking every other pixel is bit decimation over 4,000 bytes, tens of thousands
of cycles once, at the start of the effect -- not per frame.

So: **0 bytes of disk, no second view to author, no extra RAM** if the halved
image is built into a scratch buffer the effect already needs. Only Flare
(x2.22) and Meteor (x0.53) ask for a scale change at all; the other five top out
at the x1.33 push-in, which carries no information and can be dropped.

## The sky stays white, except under a white effect

Map skies are white by the port's own rule. Meteor's camera climbs 593 px off
the top of the composed view, and what fills the gap matters: **with a white sky
the effect disappears into it**, since the effect is white too. Filling with the
scene's own grey while the effect runs keeps it readable -- the black outline
alone is not enough over a white field.

That is a per-effect override of a global rule, and it belongs with the effect's
other thresholds.

## One command for the port's whole reading: `--ti-plan`

Everything above is now derived from the file rather than looked up, so the
port's decisions come out of `effect_anim.py <id> --ti-plan`:

    E163  Stasis Sword
     camera    : nothing to do, 1:1
     quads     : 813 pixels, 1116 sprites, 365 flats
     cost      : 126728 mean, 336789 peak -- x1.5 of a 30 fps frame, x0.7 at 15 fps OK
     sprites   : 125 unique, 4.4 KB
     played    : once per victim (anchored to target), 86 frames for one victim
     contrast  : scene quantised once, effect over it, outline per pixel against
                 the scene under it

    E047  Meteor
     camera    : scroll 553 px, halve the view (x0.40)
     cost      : 928313 mean, 1792392 peak -- x7.8 of a 30 fps frame, x3.9 at 15 fps (trim)
     played    : once (anchored to map centre), 229 frames

    E031  Flare
     camera    : asks x1.66 in -- NOT ported, stay 1:1

Each line is a decision, and each number comes out of the file or out of a
routine cost measured with `ti-cycles`:

* **camera** -- the pan in TI pixels, whether the view has to be halved
  (`scale < 0.70`), and a zoom-in named only to say it is not ported. An effect
  starts from `ONE`, so four of the seven have nothing to do at all.
* **quads** -- how they split between the pixel OR, the grey masked sprite and
  the dithered flat, which is what sets the cost.
* **cost** -- against 230,000 cycles (a frame, less the scene's restore), then
  against the 15 fps the port runs effects at.
* **played** -- `target` anchors replay per victim, `map centre` and
  `cursor tile` play once. The passes do not overlap, so this lengthens the
  animation without raising the per-frame cost.
* **sprites** -- only the quads of 16 px or less, deduplicated.

### The outline adapts to what is under it

Fixing the outline black works over pale scenery and vanishes over dark. Each
outline pixel takes the opposite of the scene beneath it -- scene at level 2-3
gives black, 0-1 gives white. It costs nothing extra: that pixel was being read
to be written anyway.

The same rule saves the lit-victim idea. Forcing the high plane under a sprite's
mask (`hi |= 1`) raises a unit a level -- 0 bytes, one OR in the blit already
being done -- but a unit raised to white **disappears into pale scenery**, and
its usual white outline no longer helps. With the adaptive outline it reads on
either background.


## The budget was wrong, and here is the measurement

Everything above the first time round was built from knowledge-base costs
multiplied by quad counts. That is an estimate. `tools/effect_draw_bench.c`
runs the actual routines at a frame's counts under `ti-cycles`:

    13 grey masked 16x16       59,566    4,582 each    (estimate said 4,600: right)
    13 grey masked 8x8         27,832    2,141 each    (said 2,700: pessimistic)
    4 dithered flats 32x32     26,692    6,673 each    (said 3,155: 2.1x TOO CHEAP)
    10 pixels, ExtGraph        12,926    1,293 each
    10 pixels, by hand          2,008      201 each    (said 200: right, by hand only)
    13 dirty-box restores                 3,303 each   (said 0: MISSING)

Three corrections:

* **a flat is 4.39 cycles a pixel over a 2,179 setup**, fitted on the 16x16 and
  32x32 points -- not the flat 2.3 a pixel the full-screen number implied. At
  these sizes the per-call setup dominates.
* **a pixel is 201 cycles only if the port writes it itself.** Through
  ExtGraph it is 1,293, six times more.
* **the restore was missing entirely.** Every quad drawn has to be undone the
  next frame, and that costs a flat of its own size.

With the measured costs, nothing fits:

    effect      mean       peak    30 fps    15 fps
    Stasis    286,397    686,849     3.0x      1.5x
    Cure 4    308,997    794,480     3.5x      1.7x
    Haste     289,552    723,974     3.1x      1.6x
    Flare   1,220,411  1,643,690     7.1x      3.6x
    Holy      669,704  2,399,866    10.4x      5.2x
    Night   1,215,232  3,233,488    14.1x      7.0x
    Meteor  2,701,384  6,207,724    27.0x     13.5x

The earlier table said four of seven fitted at 15 fps. **None of them does.**
The three cheapest are 1.5-1.7x over, and Night Sword -- which that table had
at 1.2x and called the one to let through -- is at 7.0x, because it is made of
big quads and a big quad now costs twice the draw plus its restore.

### What this changes about the port

The three concessions were right in kind and not enough in degree. What has to
come on top, in the order it buys the most:

* **do not restore with a flat.** Copying the scene's own bytes back over a
  box is a `movem` run, not a fill: the knowledge base measures a 160x100
  two-plane copy at 128k, i.e. ~4 cycles a pixel against the 4.39 plus 2,179
  setup a fill costs. Restoring from the composed scene should roughly halve
  the restore.
* **cap the quads per frame.** The counts are the whole problem for Night
  Sword, Holy and Meteor; the plan already reports the split.
* **merge the dirty boxes.** One restore of a union beats thirteen of 16x16
  when the particles cluster, which is exactly what they do.

None of those is measured yet. **The honest state is: the drawing routines are
measured, the port is not.**

## Keeping the object and dropping the light

An FFT effect is an object wrapped in light: the ice blocks inside a glow, the
rock inside its fireballs, the roman numerals inside a burst. At 160x100 in
four greys **the object is what reads and the light is what costs**, so the
port draws the object and drops the rest.

### The file does not label them

There is no "this part is a glow" bit. `flags & 0x200` is semi-transparency,
and 404 of the disc's 22,916 polygons lack it -- none of them in Stasis Sword,
Night Sword or Holy. The whole cast is blended, so the blend says nothing, and
the tpage's ABR mode only says *how*.

### Two measurements of the texture rank them

`--ti-roles` prints, per emitter, its cost share, its share of the peak frame,
and two numbers read from its atlas window:

* **rim** -- the mean luminance of the texels on the silhouette's edge over the
  window's own mean. A drawn object stops at an edge that is still lit
  (Meteor's rock 1.30, Flare's columns 0.98, Stasis's spike 0.92); a glow has
  faded to nothing before its window ends (Night Sword's balls 0.13, Stasis's
  sparks 0.11).
* **radial** -- the correlation between a texel's luminance and its distance
  from the centre. A blob is bright in the middle: -0.92 for Night Sword's
  balls, -0.01 for Holy's beam.

**They rank; they do not decide.** Haste's roman numerals score like a glow
(rim 0.30, radial -0.63) because a numeral *is* drawn as a soft green light,
and Flare's halo scores like an object. Any rule built on them mislabels at
least two of the seven, so the call is a human one. What the tool gives is the
ranking, the cost each emitter carries, and a contact sheet of its cells.

### `--keep`

`--keep 0,1,2` draws and costs only those emitters; `mesh` keeps the native
renderers. The framing and the length still come from the whole cast, so a
trimmed render lines up frame for frame with the full one.

    effect   kept                 peak full     peak kept   15 fps
    Haste    3,4                    723,974       424,420   1.6x -> 0.9x
    Cure 4   12,13,mesh             794,480       372,048   1.7x -> 0.8x
    Stasis   0,2,3,4,5,6,9,10       686,849       528,855   1.5x -> 1.1x
    Night    0,1,2                3,233,488       617,910   7.0x -> 1.3x
    Holy     mesh,0,1,2           2,399,866       751,618   5.2x -> 1.6x
    Meteor   0,2                  6,207,724     1,367,768  13.5x -> 3.0x
    Flare    5                    1,643,690     1,442,224   3.6x -> 3.1x

Two fit outright and three come within 1.6x. **Flare and Meteor do not move**,
and for the same reason: their object is one ball drawn as ~185 overlapping
quads in a single frame. That is a renderer concession -- one filled disc --
not an emitter trim.

**`ti_plan` does not cost the native renderers.** Holy's pillar and Cure 4's
dome come from `mesh_actors`, which never enters the sprite timeline, so a
`keep` set containing `mesh` reports less than it draws.

### What each effect is, once trimmed

    Stasis Sword  the ice blocks falling, then the spike; no sparks
    Night Sword   the ball above and the blade through it; no explosion blob
    Holy          the pillar of light and the beam; no sparkle cluster
    Cure 4        the dome and its motes
    Flare         one fireball and its ring
    Haste         the two counter-rotating rings of roman numerals
    Meteor        the rock

## Judging an effect on the real battlefield

A solo render on black answers the wrong question. What has to be judged is
whether the effect reads over Gariland's roofs and whether one can tell **which
soldier it lands on**, and only the game can supply that picture.

`campaign/fx_scene_preview.c` boots the Gariland battle (scenario 201), puts the
camera on the first enemy soldier, walks the action's timeline and writes one
160x100 four-grey PNG per frame together with that soldier's screen position.
The decoded effect is then rendered with that position as its anchor and
composed with the port's rules. Build it with `-DFFT_COMBAT_FX`, add
`-DFFT_FX_PLAIN` for the outline rule below.

### Only the victim keeps its white outline

Every unit wears a white outline, which is what lifts it off the scenery -- and
when every unit wears one, nothing says which of them is being hit. During an
action the victim keeps its outline and **every other unit is drawn through the
frame record's INNER mask**, the body without that outline, which the 208-byte
record already carries for the hit flash.

In the compositor it is one `~` on a mask the row loop already builds: no bytes,
no second art bank. **It is not free in the shipped path**, though: ordinary
human poses go through `unit_blit_covered`, a cached pre-composed blit keyed by
the pose, and an outlined and a plain draw of one pose are two different
pictures. A plain unit therefore takes the uncached compositor and pays
`HUMAN_MISS_K`. That is the whole cost, and it falls on the units that are NOT
the victim, during the action only.

### Meteor's pull-out is short, and quantising it made it shorter

The file ramps the scale 1.00 -> 0.398 -> 1.00 over 52 frames of its 229:

    threshold   frames below it   held
    0.60        f 97..124         0.93 s
    0.70        f 91..125         1.17 s
    0.75        f 88..126         1.30 s
    0.80        f 85..127         1.43 s
    0.90        f 78..129         1.73 s

There is nothing between 1:1 and 1:2 at 160x100, so the only choice is *when* to
step. Switching on the 0.70 that decides **whether** an effect needs a half view
showed the pull-back for 1.17 s of a 1.73 s move, and it read as a blink.
`TI_PULL_HOLD = 0.90` holds the half view over the whole stretch the camera is
meaningfully out; `TI_PULL_OUT = 0.70` still decides whether it earns one.

Two things stay true whatever the threshold: the move **is** short in the
original (1.7 s of 7.6), and at its deepest the file asks for x0.40 where a
halved view gives x0.50, so the port is never out far enough at the bottom.

### The effects already in the game are at the budget's edge

This is measured in [COMBAT_FX.md](../../../../games/fft/campaign/COMBAT_FX.md),
not estimated:

    battle-act, no effect layer      263,424 / 360,000     96,576 free
    with the focus dimming           321,476 / 360,000     38,524 free
    the dimming alone                 46,638 a frame, at its floor in C

The Stasis Sword spike the game draws today is **20 rows where E173 asks for
82** -- a quarter of the original's proportion -- and that is a measured limit:
24 rows passes at 354,480, 32 rows fails at 364,110. Composing the dimmed
picture once instead of dimming every frame works and is **refused on one
number**, 397,286 on the composing frame.

So the budget for a decoded effect is not 230,000 a frame. It is **38,524**
beside the dimming, or 96,576 without it. Every figure in the trim table above
is against the 230,000 and therefore optimistic by that much again.

## Does it fit? The table, per feature

The budget an effect really has is what the battle frame leaves, and the battle
frame is measured (COMBAT_FX.md), not assumed:

    360,000  the frame
   -263,424  battle-act's ordinary peak, no effect layer
   = 96,576  with the focus dimming OFF
   = 38,524  with it on (the dimming and the focused unit redraw cost 55,053)

Every ratio below is the effect's peak frame against that. `C` is the whole
cast, `T` the trim; 15 fps assumes the work of one effect frame is spread over
the two display frames it is shown for.

    effet          C30+dim  C30-dim  C15+dim  C15-dim  T30+dim  T30-dim  T15+dim  T15-dim
    Stasis Sword     17.8x     7.1x     8.9x     3.6x    13.7x     5.5x     6.9x     2.7x
    Cure 4           20.6x     8.2x    10.3x     4.1x     9.7x     3.9x     4.8x     1.9x
    Haste            18.8x     7.5x     9.4x     3.7x    11.0x     4.4x     5.5x     2.2x
    Flare            42.7x    17.0x    21.3x     8.5x    37.4x    14.9x    18.7x     7.5x
    Holy             62.3x    24.8x    31.1x    12.4x    19.5x     7.8x     9.8x     3.9x
    Night Sword      83.9x    33.5x    42.0x    16.7x    16.0x     6.4x     8.0x     3.2x
    Meteor          161.1x    64.3x    80.6x    32.1x    35.5x    14.2x    17.8x     7.1x

**None of them fits in any combination.** The best case in the whole table is
Cure 4 trimmed, at 15 fps, with the dimming off: still 1.9x over.

The earlier table in this file read 0.8x to 3.6x because it measured against
230,000 cycles -- a ceiling that was invented here, not measured. Against what
the game actually leaves it is 2.4x more optimistic with the dimming off and 6x
with it on.

### What 38,524 cycles actually buy

With the measured routine costs, draw plus restore:

    a grey masked 16x16   4,582 + 3,303 = 7,885    -> 4 a frame (12 without the dimming)
    a grey masked 8x8     2,141 + 2,460 = 4,601    -> 8 a frame (21)
    a pixel, by hand        201 +   201 =   402    -> 95 a frame (240)
    a pixel, via ExtGraph 1,293 + 1,293 = 2,586    -> 14 a frame (37)

That is the envelope, and it is the same one that caps the game's own Stasis
spike at 20 rows (about 24,400 cycles) out of E173's 82. What the effects ask
for at their peak frame:

    effet       cast complet  px/sprites/flats     objet seul  px/sprites/flats
    Stasis           686,849      38/ 58/ 33          528,855     0/ 50/ 18
    Cure 4           794,480      20/104/  7          372,048    36/ 24/ 24
    Haste            723,974      34/109/  0          424,420    30/ 56/  0
    Flare          1,643,690      80/ 64/ 92        1,442,224    80/ 64/ 80
    Holy           2,399,866      66/238/ 48          751,618     4/ 12/ 20
    Night          3,233,488       0/  0/263          617,910     0/ 11/ 65
    Meteor         6,207,724      60/100/266        1,367,768     0/  0/ 20

Four grey sprites a frame against the 50 Stasis Sword asks for, trimmed. The
trim was necessary and it is nowhere near sufficient: what closes a gap of this
size is a cap on the quads drawn per frame, and that is a renderer decision --
one disc instead of Flare's 144 overlapping quads, one cone instead of Stasis's
50 blocks -- not another emitter to drop.

## The scene does not change during an effect, so stop redrawing it

The 38,524 above is what is left **after the battle frame has rebuilt a picture
that is identical to the one it built last frame**. During a wash with a still
camera the scenery is dimmed the same way, the units that are not acting stand
in the same place in the same pose, and only the focused unit, the effect and
the damage number move. Rebuilding the rest is the single biggest item in the
frame: at the engine's own booking, ten units at `UNIT_K` 20 is 200 of the 332
kilocycles it allows.

### Measured, with `ti-cycles`

    putting the whole 160x100 picture back, both planes
      memcpy                                      36,404
      a hand C loop over longs                    69,024
    restoring one 16x16 box
      by copying the picture back                  2,489
      by filling it (what the cost model charges)  3,303

**Two things follow.** Putting the entire picture back costs less than fifteen
16x16 box restores, and every one of these effects draws far more than fifteen
quads at its peak -- Stasis Sword asks for 68 once trimmed. So for FFT's effects
**boxing loses to blitting the whole kept picture**. Boxing is the right instinct
and the wrong arithmetic at this screen size.

### What a kept picture buys

Per frame, with the finished picture (dimmed scenery and the units that do not
move) kept once:

    332,000  the frame the engine books
    -36,404  the picture put back        (measured)
    -20,000  the focused unit redrawn    (UNIT_K, the engine's own constant)
    =275,596 for the effect              -- 7.2x what it has today

    effet          C30 cuit  C15 cuit  T30 cuit  T15 cuit
    Stasis Sword      2.5x      1.2x      1.9x    0.96 OK
    Cure 4            2.9x      1.4x      1.3x    0.67 OK
    Haste             2.6x      1.3x      1.5x    0.77 OK
    Flare             6.0x      3.0x      5.2x      2.6x
    Holy              8.7x      4.4x      2.7x      1.4x
    Night Sword      11.7x      5.9x      2.2x      1.1x
    Meteor           22.5x     11.3x      5.0x      2.5x

Three fit, trimmed, at 15 fps, and Night Sword and Holy come within 1.4x. That
is the difference between a port that can show these effects and one that cannot.

### What stands in the way, exactly

COMBAT_FX.md built this ("2 compositions, 53 frames served out of a 55-frame
wash, checksum identical to the version without it") and refused it on **one
number**: the composing frame pays the ordinary frame, the dimming and the save
at once, **397,286 against the 360,000 limit**.

Two of its obstacles have moved since:

* `fx_dark_asm` took **4,628 cycles** off the dimming after that measurement.
* The **4,000 bytes of RAM** it was refused on (426 free, measured in TiEmu)
  were for the version that spreads the save over four frames and therefore
  needs a second buffer. A single-frame composition into `W->bg` needs no new
  RAM, and that is the version that was measured working.

So the gap is about **32,658 cycles on one frame**, on a frame where `HUD_K`
(60) and `RING_K` (30) are already deferrable through `W->left`. **This is not
measured and must not be claimed.** It is the experiment to run, and it is worth
far more than any further trimming of emitters.

## The test: the picture kept, measured

`games/fft/fx_keep.inc`, behind `FFT_FX_KEEP`, and measured with the engine's own
cycle harness (`campaign/check_capacity_render.py --case battle-fx --combat-fx
--fx-keep`, 90 frames of a real action on the real battlefield, 13 actors):

                        pic       moyenne    mediane    la moins chere
    sans              338,710     247,140    251,676      ~247,000
    image gardee      337,930     221,316    206,850       139,106

**A served frame leaves 220,894 cycles against the 22,070 the peak leaves
today** -- ten times -- and the peak does not move, so the gate still passes.
Twenty-one frames of ninety were served, three compositions.

    effet                C30        C15        T30        T15
    Stasis Sword        3.1x       1.6x       2.4x       1.2x
    Cure 4              3.6x       1.8x       1.7x     0.84 OK
    Haste               3.3x       1.6x       1.9x     0.96 OK
    Flare               7.4x       3.7x       6.5x       3.3x
    Holy               10.9x       5.4x       3.4x       1.7x
    Night Sword        14.6x       7.3x       2.8x       1.4x
    Meteor             28.1x      14.1x       6.2x       3.1x

### The four things the measurement taught, in the order they cost time

1. **Three bytes in `Work` is three bytes too many.** The first build put the
   state there, and the native run came back `identity 0xff0000` with no battle:
   `sizeof(Work)` feeds `MOD_SIG` and the modules were built without the flag.
   Statics cost the same three bytes and leave the signature alone.
2. **The units are not still during a wash.** With their pose in the signature
   the scenario composed 37 times and served 2 frames: thirteen actors breathe on
   thirteen phases and one of them changes almost every frame. Freezing the pose
   of every unit but the focused one took it to 34 served, 5 composed. That is a
   deliberate visual concession and it is what makes the idea work at all.
3. **The glints are part of the picture.** Frozen with it, 19 pixels of 16,000
   differ from a frame that animates them. The water holding still for a second
   is what "the picture does not change" means.
4. **A partly kept picture is harmless, and that is what pays for it.** The
   composing frame alone is 375,770 -- over. But the units already baked sit
   exactly where the ordinary pass draws them again, so blitting a half-kept
   picture and drawing over it gives the same screen. Spread over four frames
   (`FX_KEEP_SLICES`) the peak returns to 337,930. The engine's own
   quarter-by-quarter save cannot be spread that way, because there `W->bg` holds
   the scene and half a scene is not a scene.

`W->left` is no use as a gate here: it is a reservation, and in the 13-actor
capacity case it books 547k to 619k for a frame that measures 331k, so no frame
ever looks affordable.

### What is still not answered

The gain is on the median and the floor, **not on the peak**: the peak frame of
the action is a composing frame and still costs what it did. An effect drawing
its own heaviest frame on a composing frame has 22,070, not 220,894. Whether the
two peaks can be kept apart -- the composition starts at the wind-up, before the
effect draws anything -- is the next measurement, not a result.

## Two colours during a wash, and what finally fits

Three more concessions, all of them only for the length of an effect: put back
**only the rows the effect touches** instead of the whole picture, hold the
screen in **two colours**, and drop the HUD. Each was measured rather than
reasoned about (`effect_draw_bench.c`).

    putting the picture back        4 greys   2 colours
      100 rows                       34,130      21,122
      40 rows                        13,842       8,642

    the effect's own quads          4 greys   2 colours
      masked sprite 16x16             4,582       2,512
      masked sprite 8x8               2,141       1,222
      flat 32x32                      6,673       3,202
      flat 16x16                          -       1,452
      one 16x16 box restored          2,489       1,656

**The two-colour concession is worth far more on the effect than on the screen.**
Halving the planes halves everything the effect draws -- 45 % off a sprite, 52 %
off a flat -- and it also makes the 42,010-cycle dimming meaningless: black and
white have nothing to dim.

### The three budgets, each from a measured frame

    A  today, at the peak of a real action                       22,070
    B  the picture kept, four greys, whole picture put back     220,894
    C  B + the band only + two colours + no HUD                 312,658

A and B are measured in situ (`battle-fx` peak 337,930, cheapest served frame
139,106). C is built from measured parts: 8,642 to put the band back in one
plane, 20,000 for the focused unit (`UNIT_K`, the engine's booking, not a
measurement), no dimming, no HUD, and the 18,700 the served frame has left over.

### Which fit

At 15 fps, one effect frame's work spread over the two frames it is shown for:

    effet            4 greys (B)              2 colours (C)
                   complet     objet       complet     objet
    Stasis            1.6x      1.2x       0.54 OK   0.41 OK
    Cure 4            1.8x   0.84 OK       0.64 OK   0.29 OK
    Haste             1.6x   0.96 OK       0.59 OK   0.35 OK
    Flare             3.7x      3.3x          1.3x      1.1x
    Holy              5.4x      1.7x          1.9x   0.61 OK
    Night Sword       7.3x      1.4x          2.5x   0.46 OK
    Meteor           14.1x      3.1x          4.9x      1.1x

And at 30 fps, two colours, object only: **Stasis 0.83, Cure 4 0.59, Haste 0.70,
Night Sword 0.91 fit**; Holy 1.2x, Meteor 2.2x, Flare 2.3x.

**Five of the seven fit at 15 fps.** The two that do not, Flare and Meteor, miss
by 10 % and for the reason they have missed at every stage: their object is one
ball drawn as about 145 overlapping quads in a single frame. One filled disc in
place of that pile puts both of them inside the budget with room, and it is a
renderer decision, not another concession to the picture.

### The cut-away: the engine already draws the strict minimum

"Only the victims, the least map possible, two colours" is a regime the engine
already has. `screen_scene()`'s cut-away fills the screen with a flat field and
the unit pass then draws **only the two units the action concerns**; nothing is
dimmed, because a uniform field has nothing to dim. It is wired to tall effects
only (`FX_SPIKE_H > FX_TALL`), and `-DFFT_FX_CUTAWAY_ALWAYS` holds it for the
whole wash so the look can be judged.

Measured on the same harness (`--fx-cutaway`):

                          pic       moyenne    mediane    la moins chere
    sans              338,710       247,140    251,676      ~247,000
    image gardee      337,930       221,316    206,850       139,106
    coupe au decor    339,322       204,464    193,920       145,400

The cut-away and the kept picture buy about the same on the mean and the floor,
and **neither moves the peak**: the peak frame of the action is not a wash frame.
They are not alternatives -- the cut-away is a look, the kept picture is a
technique -- and the cut-away's floor is reached without keeping anything, which
is why it is the simpler of the two to ship.

In two colours the flat field becomes white (the dark plane alone), the effect
is drawn black with its core punched back to white, and the victim keeps the
outline it has. The seven rendered that way are the gallery this section was
written from.

## Masking the map buys nothing. Holding the EFFECT to two levels buys everything

Three things were being confused under "two colours", and the measurement
separates them.

**The screen does not have to be two colours.** What halves is what the *effect*
draws: a masked 16x16 goes 4,582 to 2,512, a 32x32 flat 6,673 to 3,202. The
units and the scenery around it can stay in four greys at no extra cost, because
they are drawn once and then kept.

**Masking the map is not worth it.** The cut-away's cheapest frame measures
145,400; the kept picture's measures 139,106. Erasing the terrain is *worse*
than freezing it, because a flat field still has to be written and the kept
picture is a copy either way. There is no reason to throw the map away.

    effet            MAP MASQUEE                MAP GARDEE
                  effet 4 gris  2 niveaux   effet 4 gris  2 niveaux
    Stasis                1.2x    0.60 OK           1.2x    0.59 OK
    Cure 4             0.87 OK    0.43 OK        0.84 OK    0.42 OK
    Haste              0.99 OK    0.51 OK        0.96 OK    0.50 OK
    Holy                  1.8x    0.88 OK           1.7x    0.86 OK
    Night Sword           1.4x    0.66 OK           1.4x    0.65 OK
    Flare                 3.4x       1.7x           3.3x       1.6x
    Meteor                3.2x       1.6x           3.1x       1.6x

(object only, 15 fps, against the measured floor of each regime.)

**So the configuration the measurements recommend is:** the terrain kept and
frozen in four greys, the units in four greys with only the victim outlined, and
the effect alone held to two levels -- white body, black outline, the outline
taking the opposite of what is under it. Five of the seven fit; Flare and Meteor
miss by 60 % for the reason they always miss, one ball drawn as 145 overlapping
quads.

Two levels for the effect costs it its internal shading: a halo and a core
become one flat white shape. Whether that is worth the 2x is a judgement, and
the gallery renders both sides of it.

## The travelling is not the battle camera moving

Meteor's camera climbs 553 TI pixels. Two ways to follow it were tried on the
real battle, and the first does not exist:

* **moving `st.camy`.** With `cam_clamp` in, the camera stops **53 px** above its
  base -- the map's own bounds. With the clamp taken out, the scene renderer
  **segfaults past about 220 px**: it reads outside its buffer. Measured by
  bisection on `fx_scene_preview ... sweep <dy>`: -220 runs, -240 and beyond
  crash. So the engine cannot be panned there, clamped or not.
* **blitting the kept picture at an offset**, filling the uncovered rows with
  sky. It costs exactly what putting the picture back costs, nothing bounds it,
  and above a map there is only sky. This is what the port should do, and it is
  what the gallery's `meteor_avec_camera` shows: the ground leaves the bottom of
  the frame, the screen becomes sky, the rock arrives, and the map comes back up
  under the impact.

**The pull-out shows less, not more.** Subsampling the kept picture by two gives
80x50 of content in a 160x100 frame; the rest is sky, because one screen of map
is all that is kept. For Meteor that is right -- the camera is in the sky at that
moment anyway -- but an effect that pulls out while looking at the ground would
show a shrunken island. Filling that frame needs the map rendered at half scale,
which is the path that was dropped as too expensive.

### Two things the scroll got wrong, both caught on the picture

**The sky was two different whites.** The picture an effect plays over is
*dimmed*, so nothing in it is pure white any more: the Gariland frame holds
levels 0, 1 and 2 and no 3 at all, and its sky sits at 2. Filling the rows a
scroll uncovers with pure white therefore left a seam against the sky already in
the picture. The sky is now whitened in the picture too, by a **flood fill from
the top edge** -- a test on the level alone takes the walls with it, since they
share it.

**The pan ran backwards.** `shift = dy` moved the picture up where the camera
rising should push it down. Settled on the console capture rather than argued:
the scenery's own vertical motion, measured frame to frame by SAD over
`meteorf/0900..1260` and integrated, goes **up about 17 px and then down**, which
is `shift = -dy`. The integrated figure saturates at -127 because the console
screen becomes sky at f1120 and there is nothing left to track -- which is also
the confirmation that the pan really does empty the map off the frame, exactly
as the port's does.

## Solid or dithered: the rule the tool applies by itself

In two levels a big shape reads as a **hole** -- Meteor's rock came out as one
white mass with no inside. A checkerboard fixes it, and the reason it can be
applied without arbitration is that it is **free**: measured with `ti-cycles`, a
32x32 checkerboard written by hand is **3,150** cycles against **3,202** for the
solid `FastFillRect_R`. (ExtGraph's fill writes the same long on every row, so
it gives vertical stripes for nothing but not a checker; the hand loop beats the
library call at this size anyway.)

So the decision is about how much of the PICTURE one shape replaces with a
single value. `ti_fill_rule(ims)` measures the **largest connected lit region at
the frame where it is biggest**, as a fraction of the screen, and the standard
deviation of the source's luminance inside it:

    effet     % ecran  ecart-type  remplissage  4 gris utiles
    Haste        5.5%        54.6  aplat        oui
    Stasis       5.8%        79.3  aplat        oui
    Night        7.4%        72.6  aplat        oui
    Cure 4       7.7%        22.1  aplat        non
    Flare       30.5%        44.2  damier       oui
    Meteor      50.5%        81.6  damier       oui
    Holy        90.2%        21.3  damier       non

**`TI_FILL_SOLID_MAX = 0.15`**: the gap between 8 % and 30 % is where the
threshold goes, and it is read off the seven rather than chosen. The second
column is a separate question -- how much modelling the source actually has
inside that shape -- and `four_greys_worth_it` (std >= 40) says when paying 2x
for four greys buys something. Holy and Cure 4 are flat inside and gain nothing;
Meteor and Stasis are not.

It must be MEASURED on the rendered frames, not approximated from the quad
boxes: a pile of overlapping quads reads two to three times smaller that way
(Flare 12.8 % from the boxes against 30.5 % from the picture).

### Meteor: 1:1, and only the climb

Two decisions taken on the picture:

* **no pull-out.** The file asks for x0.40, and one screen of map is all that is
  kept, so a half view is a shrunken island in a field of sky. At 160x100 it
  reads as a glitch, not as a camera stepping back.
* **only the upward half of the pan.** The camera dipping back below its start
  shows nothing the frame did not already hold, and the ground sliding for no
  reason is worse than no pan at all.

What is left is the climb, the sky, the dithered rock, and the map coming back
up under the impact.

## Reviewing the seven: what is wrong with them

Measured on the rendered frames, not judged by eye.

### Four frames in ten draw nothing

    effet     images (15 fps)   vides   1er dessin   dernier
    Stasis           43           44%         9         32
    Night            65           51%        14         45
    Holy            115           40%        12         88
    Cure 4           58           47%         5         43
    Flare            54           59%        16         37
    Haste            52           69%         9         24
    Meteor          115           57%         8         71

Two causes, and they need different answers. The timeline is longer than the
object's life, which is real and the port should simply **play the window where
something is drawn** -- that cuts 40 to 69 % of the duration for nothing, and
with it the time the units spend frozen. But Haste's 69 % is a **bad trim**: its
tail is the blue burst, which the object-only set dropped, so the numerals
appear and the remaining 28 images are empty. A kept set that leaves a hole in
the middle of the action is wrong, and that is now a thing to check.

### The effect hides the unit it is happening to

Covered at the peak: Stasis 98 %, Night 100 %, Holy 100 %, Flare 100 %,
Haste 99 %, Meteor 99 %. Only Cure 4 (52 %) leaves its target visible.

The fix is to **draw the victim again after the effect**: 284 pixels on this
frame, and the rows are already composed in the blit cache, so it is as close to
free as anything here gets. It is also what the original does -- its quads carry
a depth and some of them land behind the unit. `victim_over.png` in the gallery
is the two side by side.

### Not a bug, checked

The effects land where they should. The lit centroid is within **1 px** of the
victim horizontally for all six that target one, and 7 to 21 px above the feet,
which is the body rather than the ground. Meteor's -10 is correct: it is
anchored to the map centre, not to a victim.

### Still open, in the order they are worth

1. **The victim over the effect** -- free, and it is the biggest readability win
   left.
2. **Play only the drawn window** -- free, cuts the duration by half.
3. **Wire `ti_fill_rule` into the renderer.** Holy's flash covers 90 % of the
   screen and is still drawn solid in the gallery; the rule says `damier` and
   the dither costs nothing.
4. **The peak is still a composing frame.** A served frame leaves 220,894 and a
   composing one 22,070. Keeping the effect's own heaviest frame away from a
   composition is the measurement nobody has made.
5. **Flare and Meteor at 1.6x** -- one filled disc instead of about 145
   overlapping quads.

## The four fixes, applied and measured

### 1. The trim, corrected where it left a hole -- free

Two of the object-only sets stopped in the middle of the action. Both are fixed
by an emitter that costs **nothing at the peak frame**:

    effet   keep        pic        fenetre jouee
    Haste   3,4         218,928    f9..24   -- 69 % de vide
    Haste   1,3,4       218,928    f9..32   -- 54 %       <- la queue revient
    Flare   5           713,232    f32..76  -- 59 % de vide
    Flare   4,5         713,232    f2..37   -- 33 %       <- le debut revient

Night Sword's tail would cost 2.9x (835,604) for sixteen frames and is left out.

### 2. Play only the drawn window -- free

`ti_window(ims)` returns the first and last displayed frame that draws anything.
Across the seven it cuts **33 to 57 %** of the duration, and with it the stretch
where the units are frozen and the picture kept.

### 3. The fill rule, wired in

Holy's flash and Flare's ball and Meteor's rock are now checkerboards; the four
small effects stay solid. The victim reads *through* the dither, which is the
point.

### 4. The victim over the effect

Drawn again after the effect, 284 pixels on this frame, rows already composed in
the blit cache. Every one of the seven now shows the soldier it is happening to.

## One blob, one primitive: the disc

Flare's ball is about 145 quads on its peak frame; Meteor's rock is of the same
kind. Drawn as a single span-filled checkered ellipse with its outline, measured
with `ti-cycles` at the size they ask for (80x78):

    one checkered disc 80x78        58,650
    Flare's peak as 145 quads      713,232     12x

With its restore (a one-plane put-back of 78 rows, about 17,000) the ball is
**~76,000 against the 220,894 a served frame leaves** -- 0.34x, which fits at 30
fps, let alone 15.

**Two things the measurement cost, both of them rules this project already has.**
Setting the disc pixel by pixel with a shift and a mask: **1,395,602 cycles**,
worse than the 145 quads it replaces. Filling whole bytes and masking only the
two ragged ends: 848,238 -- still absurd, because the half-width was solved per
row with 32-bit multiplies, `__mulsi3` forty times a row. The profile as a
**static table**, one byte a row, is what brings it to 58,650. Never a 32-bit
multiply in a loop, and never a pixel at a time.

## Does it pass? Yes at 15 fps, with one risk left

The disc measured at three sizes, so its cost is read off a curve and not
extrapolated from one point:

    disque 40x40   (1,257 px)   25,248
    disque 80x78   (4,900 px)   56,670
    disque 110x98  (8,466 px)   80,004

Measured peaks (two levels, object only, the corrected keep sets) against the
**220,894 a served frame leaves**:

    effet          pic mesure   avec disque   15 fps   30 fps
    Cure 4             184,140        -         0.42     0.83
    Haste              218,928        -         0.50     0.99
    Stasis             258,483        -         0.59     1.17
    Night Sword        285,004        -         0.65     1.29
    Holy               378,730        -         0.86     1.71
    Flare              713,232     ~73,670      0.17     0.33
    Meteor             699,560    ~100,004      0.23     0.45

**At 15 fps all seven pass, between 0.17x and 0.86x.** At 30 fps four pass and
three sit between 1.2x and 1.7x. Flare's and Meteor's disc figures are the
measured disc plus a one-plane restore of its rows; the other five are measured
end to end.

### The risk that is left, and it is not small

**220,894 is what a SERVED frame leaves. The peak frame of an action is a
COMPOSING frame, and it leaves 22,070** -- ten times less. Three compositions
over ninety frames were measured, and nothing yet keeps them away from the
effect's own heaviest frame. If the two coincide, none of this fits.

It looks cheap to remove: the composition starts when the focus engages, at the
wind-up, where the effect draws nothing yet. **That has not been measured, and
until it is, the table above is a result about served frames and not about the
action.**

## When the composition lands, measured

`fx_keep.inc` now records the `act_t` of every composition. On the capacity
scenario (ACT_WIND 5, ACT_BLOW 13, ACT_HIT 16, ACT_END 44, the action extended
to 46 for a staged ability):

    compositions at act_t 16 and 46, four frames each

And the effects' own peak frames, read from the timeline:

    effet          pic a   fenetre    position   images a plus de 80% du pic
    Haste             30    8..65        39%      12
    Stasis            43   13..85        42%       9
    Holy             161  146..181       43%       9
    Flare             46    3..76        59%      53
    Cure 4            27   10..38        61%      11
    Night Sword       66   26..91        62%      18
    Meteor            99    3..144       68%     106

**No effect peaks at the start**, so the composition that engages the focus never
collides. The one at ACT_HIT does: it lands where four of the seven have their
narrow hot zone, and Flare and Meteor are hot nearly throughout (53 frames of 73,
106 of 141) so for those two it cannot be dodged at all.

Not baking EITHER of the two units the action concerns removes the reason the
ACT_HIT switch invalidated the picture, and it is what lets both of them go on
animating through the effect. Measured: 27 served frames of ninety against 21,
peak 339,994 against 337,930, and against a build without the flag 14 frames of
70 differ by at most 182 pixels -- one frozen pose of a unit the action does not
concern, which is the only concession left.

**What is still not dodged** is the composition at ACT_HIT itself. Four of the
seven can be scheduled around it; Flare and Meteor cannot, and will overrun on
those four frames.

### An engine bug found on the way

`fx_tall()` reads `FX_SPIKE_H > FX_TALL`, which is a compile-time constant and
true since the spike went to its full 82 rows. So the cut-away fires for **every
staged ability** during the ice window, not only for the one that draws a spike:
Wish (`0x098`) empties the map for twenty frames and draws motes on it. Found
because a preview backdrop came back as a flat field.

## `fx_tall()` fired for every staged ability (fixed)

The cut-away's gate read `FX_SPIKE_H > FX_TALL`: two compile-time constants,
true since the spike reached its full 82 rows. So the map emptied for **every**
staged ability during the ice window, not only for the one that draws a spike --
Wish drew motes on a blank field for twenty frames. The test is now the
ability's own phase-3 primitive, `fx_table[kind][3] == FXP_SPIKE`, which needed
`fx_tall()` moved below the table. `battle-fx` is unchanged (checksum 38D4,
338,774 against 338,710) because that scenario really does draw a spike.

`check_combat_fx.c` and `fx_scene_preview.c` both set `st.abil` and not
`st.effect_kind`, and 0 reads as `AB_DAMAGE`, whose phase 3 **is** the spike --
which is why the preview's backdrops came back as flat fields even after the
fix. The combat core sets that field; a harness has to set it too.

## Two things the gallery was saying that were not true

**The units stand on the ground, so they scroll with it.** Drawn at a fixed
place over a scrolling map, Meteor's victim climbed out of the earth as the
camera rose. The actors now take the same offset as the picture.

**A GIF written at 15 fps says every variant runs at 15 fps.** It does not. The
four-grey column now advances at `1/ratio` of the others -- at x1.20 it holds
every sixth frame, at x3.10 it runs three times behind -- so the comparison
shows what the choice costs instead of hiding it. Looking at a fixed-rate GIF
and concluding that four greys are as fast as two is exactly the trap this
removes.

## What each effect ships as (decided on the pictures)

    effet          rendu        x budget   fps reels
    Haste          4 gris          0.96       15.0
    Cure 4         4 gris          0.84       15.0
    Stasis Sword   4 gris          1.20       12.5
    Night Sword    4 gris          1.40       10.7
    Holy           2 niveaux       0.86       15.0
    Flare          2 niveaux       1.61        9.3
    Meteor         2 niveaux       1.58        9.5

Four greys where the halo and the core are what the effect IS -- ice with a
volume instead of a cut-out, a blade with a gradient -- and two levels, **solid,
no dither**, for the three whose shape is big enough that the dither was
protecting the scenery behind it. That protection turns out not to be needed:
the adaptive outline keeps the victim readable even inside Holy's white wipe,
because its outline takes the opposite of what is under it.

`ti_fill_rule` still answers "would one value be a hole here" and still says
`damier` for those three. **The decision overrides it**, and that is the point of
having the number: it says what is being given up, it does not choose.

Flare's and Meteor's 9.3 and 9.5 fps are the quads as drawn. The span-filled
disc measured at 58,650 would take Flare to 0.17x, i.e. back to 15 fps, and it
is the next thing to build.

### A slower effect is slower, not shorter

The first version of the comparison advanced a dearer variant at `1/ratio` and
so **truncated** it: at x3.10 the four-grey column stopped two thirds of the way
through and never showed the impact. An effect that costs more holds each frame
longer and the whole thing takes longer -- 24 source frames of Stasis play as 29
at 12.5 fps -- which is what the calculator does and what the gallery now shows.

## The disc, applied: Flare and Meteor back to 15 fps

The blob is replaced by the ellipse `draw_disc` actually fills, and what is left
of the effect is drawn as before. Costs, measured end to end:

    effet    en quads   en disque   fps
    Flare     713,232      73,520   9.3 -> 15.0
    Meteor    699,560      98,640   9.5 -> 15.0

The disc figure is the measured span fill at the blob's own size (56,670 at
80x78, interpolated to 77,470 for Meteor's 110x98 from the three points) plus a
one-plane put-back of its rows.

What it costs on the picture: the ball loses its lumpy edge and becomes a clean
oval. For Flare that is close to what it already was; for Meteor the rock is
rounder than the original's. **It buys both of them full speed**, which is the
whole of the remaining gap.

## The pan is clamped to the climb

Above a map there is sky, so the kept picture can be slid down into it. **Below
it there is ground**, and sliding the picture up left a white band where the
street should be -- which is what the last frames of Meteor were showing. The
camera dipping under its start is clamped away; the climb and its return are
kept whole.

## The disc pays for four greys everywhere

Measured with `ti-cycles`, the same span fill writing two planes -- a grey halo
and a white core -- instead of one:

    one disc 80x78     2 couleurs   56,670      4 gris    82,664
    one disc 110x98    2 couleurs   80,004      4 gris   127,670

Four greys costs **1.46x**, not 2x: filling whole bytes is cheaper than masking
a checkerboard, so the dither the two-colour version needs eats most of the
difference.

With the three big blobs drawn as one disc each, **every effect fits in four
greys**:

    effet          pic      x budget   fps    comment
    Flare       109,664       0.25     15.0   disque
    Meteor      161,670       0.37     15.0   rocher cabosse
    Holy        237,800       0.54     15.0   disque
    Cure 4      372,048       0.84     15.0
    Haste       424,420       0.96     15.0
    Stasis      528,855       1.20     12.5
    Night Sword 617,910       1.40     10.7

Five at full rate; the two that are not are the two whose cost is many small
quads, where no single primitive helps. 10.7 fps is the floor and it was
accepted on the picture.

### A rock is not a ball

The same half-width table, perturbed by three sines: **57,210 cycles against the
round disc's 56,670**, +1 %. The lumps are free -- it is one table of 99 bytes
either way -- and Meteor's rock stops reading as a balloon.

## Measured on the real Gariland board, with the units still animating

`check_capacity_render.py --case battle-fx --combat-fx [--fx-keep] --actors 11`
-- the original eleven units instead of the capacity worst case's thirteen, with
both acting units animating through the effect:

                      pic       moyenne    mediane   la moins chere
    sans            330,170     238,301    242,276      139,668
    image gardee    331,178     203,541    179,950      121,782

27 frames of ninety served, 3 compositions, at `act_t` 16 and 46. **A served
frame leaves 238,218**, 8 % more than the thirteen-actor figure the budget is
set on, and the peak does not move (331,178 against 330,170, both PASS).

    effet          pic     13 act   fps    11 act   fps
    Flare       109,664      0.25   15.0     0.23   15.0
    Meteor      161,670      0.37   15.0     0.34   15.0
    Holy        237,800      0.54   15.0     0.50   15.0
    Cure 4      372,048      0.84   15.0     0.78   15.0
    Haste       424,420      0.96   15.0     0.89   15.0
    Stasis      528,855      1.20   12.5     1.11   13.5
    Night Sword 617,910      1.40   10.7     1.30   11.6

Spend against the thirteen-actor column. The real board's extra 8 % is margin,
not budget.
