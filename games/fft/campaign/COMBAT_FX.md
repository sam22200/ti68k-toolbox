# Combat effects: what the spec costs, measured

2026-11-27. The user supplied a combat-FX specification (focus modes, a phase
timeline, a catalogue of signature techniques and classic magic, reusable
primitives) and asked what it would cost, with a ceiling of 300 KB for effects
in the core.

The spec says itself that it inspected neither the code nor the memory budget.
This document supplies both. Nothing here implements an effect; it prices one.

## The answer on the ceiling

**300 KB does not fit, and the catalogue does not need it.**

[history/campaign/CHAPTER1_ARCHIVE_PLAN.md](../history/campaign/CHAPTER1_ARCHIVE_PLAN.md) leaves a planning margin of
**294,559 bytes** (2,700,000 allowance, less the 131,072 reserve, less the
405,033 current core). Spending 307,200 on effects puts Chapter I **12,641 bytes
over**; even reading the ceiling as 300,000 bytes it is 5,441 over.

The catalogue costs about **12,600 bytes**, and roughly 38,000 if the sizing
below is optimistic by a factor of three. **40 KB is the recommended envelope**,
leaving 254 KB of chapter margin.

Sized with the ZX0 ratio measured on this game's own art, 0.68 (613 actor frames,
127,504 raw bytes, 86,673 packed), not an assumed ratio.

| Family | Frames | Raw | ZX0 |
|---|---|---:|---:|
| Slash arcs: Split/Crush Punch, Mighty Sword, physical | 24 at 24x24x3 planes | 5184 | 3525 |
| Crystals and shards: Ice 1-4, Stasis Sword, Lightning Stab | 32 at 16x16 | 3072 | 2089 |
| Orbs and explosions: Ultima, Flare, Dark Holy, Giga Flare, Holy Explosion | 12 at 32x32 | 4608 | 3133 |
| Columns: Holy, Raise, Bolt | 8 at 16x48 | 2304 | 1567 |
| Organic cloud: Bio 1-3 | 6 at 32x32 | 2304 | 1567 |
| Projectile heads: Wave Fist, Earth Slash, Arm/Leg Aim | 6 at 16x16 | 576 | 392 |
| About 45 `EffectDef` records of 8 bytes | | | 360 |
| **Total** | 88 | 18048 | **12633** |

Rings (Haste, Slow, Protect, Shell, MBarrier, Stop), particles (Cure, Raise, the
Night Sword drain), beams, auras, ground waves, flash and shake cost **nothing**:
the spec is right to want them procedural, and that is what makes the catalogue
cheap. Boss-exclusive effects can live in chapter data; the package format
already allows it.

## Storage is the emptiest of the four budgets

| Budget | Available | Estimated need | Source |
|---|---:|---:|---|
| Archive | 294,559 B | ~12,600 B | `history/campaign/CHAPTER1_ARCHIVE_PLAN.md` |
| Module execution zone (code) | 9,510 B | ~6,000 B | `campaign/data/modules.h` |
| Free installed RAM, 13 units | **436 B** | ~224 B | `history/campaign/INSTALLED_RAM_ABI99.md` |
| Frame budget during an action | 96,576 cy | ~11,660 cy | measured below |

Three consequences the spec could not know:

**The effect code cannot be resident.** `fftbat` has 476 bytes left under
TTPack's ceiling ([RESIDENT_BUDGET.md](RESIDENT_BUDGET.md)). The scheduler, the
primitives and the focus layer are kilobytes: they belong in a module image, as
`ffbm`/`ffbn` already are. The image must stay **under 9,510 bytes**, the
execution zone; below that the zone does not change and RAM is untouched, above
it the zone grows byte for byte against the 436 free.

**The darkening cannot have its own buffer.** 4,000 bytes against 436 free is
not a trade, it is a refusal. It must happen in place in the screen copy the
engine already keeps (`bg_usable`, `SAVE_K`) -- which is also what makes it free
on the following frames, since that copy is reused while the camera stands still.

**The spec's plane size is wrong for this build.** It assumes 3,840 bytes a plane
and 7,680 for two. This build uses `RT_DRAW_ROWS=100`: **3,000 a plane, 6,000 for
two** ([history/campaign/CORE_RAM_MARGIN.md](../history/campaign/CORE_RAM_MARGIN.md)). That is exactly the check the
spec asks the reader to make.

## The focus layer, measured

The spec leaves the darkening as "a LUT per byte or bitwise operations". From
`runtime/core/rt.h` -- `grey = light + 2 * dark` -- both of its levels are a few
bitwise ops, verified exhaustively over the four levels:

```
Dark 1   v -> min(v+1, 3)        d' = d | l       l' = d | ~l
Dark 2   0,1 -> 2 ; 2,3 -> 3     d' = ~0          l' = d
```

Measured with `experiments/gray/darken.c`, MC68000 datasheet cycles under
`ti-cycles`, 160x100 and both planes: **46,638** for Dark 1 row-unrolled, 25,234
for Dark 2. The full table, and the two general rules it overturned (pointers
lose to indexing on a five-iteration loop; widening the work to flatten the loop
costs more than it saves), are in
`.claude/skills/ti89-c-dev/reference/ti68k-performance.md`.

**A hand count is not a measurement.** The estimate offered before this ran was
37,000, low by 26%.

## The design falls out of the engine

`fft.c` already keeps its screen copy **a quarter of the rows per frame**
(`W->bg_part`, `RT_H/4`), charged `SAVE_K` = 13 kilocycles, over the same
five-words-per-row geometry; its comment records that halves at 26k went over the
budget. So the dimming is that same quartered pass with two more operations:
**11,660 cycles a frame**, about what the copy already pays. Four frames at 20 Hz
is 200 ms, which lands inside the spec's own "Focus, 150-300 ms, darken
progressively". The progressive dimming is not a feature to build; it is what the
existing structure produces.

TARGET mode follows: darken the copy, then draw the focused unit with the cover
mask `draw_unit_covered` already applies. The spec's warning -- do not simply
redraw the target on top of everything -- is satisfied by the existing pipeline.

## What is left for the animation

Measured baseline during an action, 13 actors, `check_capacity_render.py --case
battle-act`:

| | Mean | Ordinary peak | Free at the peak |
|---|---:|---:|---:|
| `battle-act` | 199,218 | **263,424** / 360,000 | **96,576** |

Dark 1 in one frame would reach 310,062 and still pass. That projection was
**optimistic by more than half**: the measurement of the built layer is below.

## Open, and deliberately not done

- The darkening is C. 46,638 cycles for 500 longs is 93 a long for six
  operations; a `movem` routine would plausibly halve it. That is assembly, and
  the project rule is to ask first.
- Per-effect RAM is estimated, not measured: about 224 bytes of the 436 free for
  the runtime record plus 32 particles. It means **one effect at a time**.
- `battle-act` is a 90-frame diagnostic case, not a played fight.
- Datasheet cycles throughout. No emulator or calculator run.
- No effect, primitive, asset or scheduler exists yet. This is a costing.

## Step 1 built and measured (2026-11-27)

`games/fft/fx_focus.inc`, behind `FFT_COMBAT_FX`, off by default. It dims the
finished picture and redraws one unit at normal brightness through the cover mask
the ordinary pass just used, so the scenery still occludes it. The HUD is composed
afterwards and stays bright. No effect, primitive or asset: this is the focus
layer, the palette and the restoration, and nothing else.

The second, deeper level of the spec was built, reviewed on the picture and
**dropped**: it leaves the scenery on dark grey and black alone and the relief
stops reading. With one level, four greys offer no fade, so the dimming arrives
in a single step; a gradual focus would need dithering, which is not done.

Restoration costs nothing. `W->bg`, the kept screen copy, is never dimmed, so
ending an effect is one assignment and the next frame simply stops dimming. That
also leaves `copy_view()`'s PC invariant -- the copy equals the view -- intact.

### Measured, 13 actors

| | Mean | Ordinary peak | Free at the peak |
|---|---:|---:|---:|
| `battle-act`, focus off | 199,218 | 263,424 | 96,576 |
| `battle-act`, **focus on** | 254,271 (+55,053) | **321,476** (+58,052) | **38,524** |
| `battle-menu`, focus on | 248,903 (+55,053) | 322,864 (+60,774) | 37,136 |

**The headroom for the animation is 38,524 cycles a frame, not the 85,000
projected above.** The projection added the 46,638-cycle dimming loop to
`UNIT_K`, 20 kilocycles for the redrawn unit; measured end to end the layer costs
55,053, of which the redraw is only about 8,400. The budget model now charges the
measured figure (`FX_DARK_K` 55), not the projection.

That is of the order of 30 masked 16x16 blits a frame while a focus is held. The
spec's particles and primitives still fit, but they have to be counted.

Reproduce: `check_capacity_render.py --case battle-act --combat-fx --actors 13`,
against the same command without `--combat-fx`.

### One byte, and why it must stay one byte

The whole state is a single `u8` in `Work`: 0 off, 1..n unit n-1 stays bright,
255 dim everything. It fills the padding byte the struct already had.

This is not tidiness. `MOD_SIG` (`module.h`) is derived from `sizeof(Work)`, so a
`Work` that grows makes the core refuse **every already-built module image** and
the battle never starts -- `game_render()` finds all eight of its pointers null
and draws "Missing data". A first version of this layer used two bytes and did
exactly that, and the failure was first misread as the carrier running out of
room. Ballasting the carrier without the feature disproved it: it still runs at
57,637 bytes, 260 more than the build that failed. Keeping the state to one byte
means enabling this feature never forces a module rebuild.

### Verified

- `make -C games/fft/campaign test` and `packages`: exit 0, `MOD_ZONE` unchanged
  at 9,510. The suite's `sizeof(Work)` assertions pass in configurations other
  than the carrier's, which is what proves the byte really is free everywhere.
- Flag off: checksums `311B`/`7262` and peaks 263,424/262,090, the figures from
  before the layer existed.
- The four reviewed pictures are byte-identical after the repacking.
- The dimming maps are exact on the tone histograms: light grey and dark grey
  land where the table says, and GLOBAL leaves 48 white pixels, which are the HUD.
- A unit outside the view is correctly left alone (`vis`); with the camera placed
  on it, all eleven brighten. Two earlier readings of this said otherwise and
  were wrong: one read a frozen picture, the other let the tick advance between
  the two renders it compared.

## Step 2 built and measured (2026-11-27)

`games/fft/fx_play.inc`, behind the same `FFT_COMBAT_FX`. The spec asks for an
effect scheduler, a result applied exactly once, and reusable primitives. Two of
those three already existed.

### The schedule was already there

`st.act_t` runs the action with named phases, and the spec's timeline maps onto
them without adding a second clock:

| Spec phase | Engine |
|---|---|
| anticipation | `act_t < ACT_WIND` |
| focus | `ACT_WIND` .. `ACT_BLOW` |
| animation | `ACT_BLOW` .. `ACT_HIT` |
| **impact** | **`ACT_HIT`** |
| result, return | `ACT_HIT` .. `ACT_END` |

**The single impact needs no work.** The combat core applies the result at
`ACT_HIT`; the renderer reads it. Skipping or speeding the animation moves
`act_t`, not the result. What had to be proven is the other half -- that
presenting an effect never touches battle state -- and that is what
`check_combat_fx.c` does.

### The primitives carry no state

Every primitive is a pure function of `act_t` and two screen points: a ground
ring (the 2:1 diamond the map's own tiles use, so it sits on the ground instead
of floating), an eight-spoke burst, and a swept slash. **No effect state exists**:
nothing in `Work`, nothing allocated, nothing to reset, and the PC and the 68000
compute the same picture.

That is not elegance for its own sake. `Work` cannot grow without invalidating
every built module image (above), and the installed battle has a few hundred
bytes of RAM free. A stateless primitive sidesteps both. The ring comes first
because Haste, Slow, Protect, Shell, Stop, MBarrier and Cure are all that shape
with another radius and cadence.

### Measured, 13 actors

`battle-act` is the action *menu*, not an action in flight, so pricing the
schedule needed a case that walks the real timeline. `battle-fx` does, **in both
builds**, so the difference is the effect layer and not the action state.

| `battle-fx` | Mean | Ordinary peak | Free at the peak |
|---|---:|---:|---:|
| effects off | 198,684 | 270,598 | 89,402 |
| **effects on** | 252,834 (+54,150) | **322,068** (+51,470) | **37,932** |

Adding the case costs the existing ones 26 cycles a frame (`battle-act` 263,424
-> 263,450, `battle-menu` 262,090 -> 262,116) for the one test that steps the
timeline. Checksums `311B` and `7262` are unchanged, so the pictures are not.

### The acceptance test, and one check deliberately removed

`make -C games/fft/campaign combat-fx-test`, 212 checks, in `test`:

- the units and the RNG are unchanged after **every** frame of the timeline;
- the focus follows the schedule, read back from the one byte that holds it;
- the animation skipped lands on the same state as the animation played, which
  is the spec's acceptance criterion;
- leaving the action releases the focus in one frame.

A fifth check asserted that two renders of the same `act_t` give the same pixels.
It failed, and it deserved to: the engine spreads its HUD and screen copy over
several frames and animates the damage number on its own clock, so consecutive
frames differ for reasons that have nothing to do with this layer. It was testing
the engine, not step 2. It is gone, with that reason written where it was.
PC/68000 equality covers the ground it was aiming at, in `battle-fx`.

### Still not done

- Only three primitives. Beam, aura, ground wave, projectile and particles, and
  the per-ability table that picks between them, are step 3.
- Effects draw over everything rather than sorted by depth.
- The pictures reviewed are from a harness that forces `M_ACT` without a resolved
  action, which is why the damage number reads "Miss" in them.

## Step 3 built and measured (2026-11-27)

The remaining primitives and the per-ability table. One of the three things this
step was supposed to contain is deliberately not in it; that is below.

### The table, which is the point of the step

`fx_table` gives four primitives per outcome category -- gather, travel, impact,
settle -- for 26 of them, four bytes a row, `const` in the module image. No RAM.

It is indexed by `st.effect_kind & EFFECT_KIND_MASK`, the category the engine
already computes for `act_kind()`, so **there is no second classifier**. Moving an
ability to another look is editing one row, and the renderer never learns what an
ability is.

Six primitives now: ground ring, slash, burst, beam, column, motes. All still
pure functions of `act_t` and two screen points, so step 3 adds no state either.
Motes scatter from a hash of the index and the frame, never from the RNG, because
the acceptance test requires the picture not to consume it.

The full dispatch costs **346 cycles** more than step 2's hardcoded sequence.

| `battle-fx`, 13 actors | Mean | Ordinary peak | Free at the peak |
|---|---:|---:|---:|
| effects off | 198,684 | 270,598 | 89,402 |
| step 2, hardcoded | 252,834 | 322,068 | 37,932 |
| **step 3, table and six primitives** | 253,180 | **322,414** | **37,586** |

Each of the six categories rendered at the same frame gives a different picture,
which is what says the table dispatches rather than decorating a fixed sequence.

### Depth sorting: built, then removed

`seen()`, the per-pixel depth test the water glints already use, was wired into a
depth-aware dot so ground effects would sit in the map instead of over it. It is
compiled out when the chapter's water bank is in (`FFT_WATER_BANK`) -- that is,
**in the configuration that ships**. A depth test that does nothing where it
matters reads like a feature, so it was taken out rather than left in.

Effects therefore draw over the scenery. Doing this properly means a depth test
that survives the water bank, and that is its own piece of work.

### Projectile and ground wave are not separate primitives

The spec lists eight. A projectile is a truncated beam that advances and a ground
wave is a ring that grows, so adding them as rows would have widened the table
without putting anything new on screen. They become two rows once their
parameters are chosen, not two primitives.

### Still open

- Depth, above.
- The table covers outcome categories, not individual abilities. The spec's
  signature techniques -- the Holy Sword family, Night and Dark Sword, Dark Holy,
  Ultima -- need their own rows keyed on the ability, not its outcome.
- No asset has been drawn. Everything so far is procedural, which is why the
  archive cost of the whole layer is still zero.

## Checked against the original (2026-11-27)

`games/fft/tools/effect_watch.py` watches the real game play an ability.

**The focus layer is right.** The original dims the scene to night blue and keeps
the caster lit: Wish for 3.02 s, Potion for 1.62 s. Step 1 was built from a
specification and now matches an observation.

**The step 3 table was wrong on one point, and now carries the measurement.**
Thirteen of Gariland's abilities were watched:

| plays in full light | dims |
|---|---|
| Dash, Throw Stone, Attack, **Heal** | Wish 3.03 s, Potion 1.63 s, Antidote 1.63 s, Eye Drop 1.97 s, Echo Grass 1.40 s, Phoenix Down 1.47 s |

**Heal and Antidote both strip a status and the original stages them oppositely.**
So what decides is not the outcome but the kind of action: a physical skill or a
Squire ability plays in full light, an item or an incantation takes the stage --
and `fx_table` is keyed on the outcome. The column is right where it is measured
and honest where it is not: six rows carry `D_NO`/`D_YES` from the original, the
other twenty are marked `D_GUESS`, "NOT OBSERVED". `fx_schedule` now consults it,
so a category that does not dim never takes the focus at any phase.

Re-keying the table on the kind of action is **not** done. Thirteen observations
all come from Gariland and all fall on one side of the skill/item split; deciding
a new axis from them would repeat exactly the mistake just corrected. The
prologue, with Agrias and Gafgarion, is where other kinds of incantation live --
and that is finally a reason to go there.

Timing is still not resolved. The total is now observed -- about 3 s for Wish --
but relating that to an effect file's record count needs the effect number for
each ability, which is the file's name on the FFHacktics list.

## The DIM column is keyed on the wrong thing (2026-11-27)

Agrias's Holy Sword, watched in the prologue through `oracle.py --prologue`,
**dims the scene for 1.00 s**. It deals damage, exactly as a plain Attack does,
and the original stages them oppositely.

So the column cannot be a function of `st.effect_kind`. Its six measured rows
are right only because of which abilities happened to be watched; `AB_DAMAGE`
carries `D_NO` from Dash, Stone and Attack and is wrong for a Holy Sword.

The candidate key is the ability's own flags -- `abilities[a].flags` with
`AF_CAST` and `AF_CHARGE` -- which the renderer can already read through
`st.abil`. Re-keying is **not done**, and the column should not be trusted for a
cast ability until it is. `games/fft/RE_NOTES.md` has the measurements.

## The DIM column cannot be derived (2026-11-27)

Both candidate keys are disproved by measurement, each by a counter-example:

- **`st.effect_kind`**: a Holy Sword deals damage exactly as a plain Attack does,
  and the original dims one and not the other.
- **`abilities[].flags`, `AF_CAST`/`AF_CHARGE`**: Dash and Wish both carry
  `0x00`, and Wish dims for 3.03 s while Dash plays in full light. Night Sword
  dims without `AF_CAST`; nothing observed carries `AF_CHARGE`.

So the column should hold the fact **per ability**, as the original does -- an
ability points at an effect file and the file carries its own staging -- instead
of computing it from a property of the ability. `fx_table`'s `D_GUESS` rows
remain guesses and the measured ones remain right only for what was watched.

Measured so far: Stasis Sword 1.10 s, Night Sword 1.07..5.47 s, Wish 3.03 s,
Potion 1.63 s, Antidote 1.63 s, Eye Drop 1.97 s, Echo Grass 1.40 s, Phoenix Down
1.47 s; Dash, Throw Stone, Heal and Attack in full light.

And the staging is a **colour wash**, not a dim: blood red for Night Sword, night
blue for Agrias. Four greys cannot tint, so which grey each family takes is a
decision for the art, not a measurement. `fx_focus.inc` currently darkens by one
level for everything.

## The staging is stored per ability (2026-11-27)

`fx_play.inc` holds it the way the original does: **a fact against the ability**,
not something computed from one of its fields. Two bitmaps of 64 bytes, `const`
in the module image -- 128 bytes, no RAM:

| | |
|---|---|
| `fx_staged` | one bit an ability: does the original stage it? |
| `fx_known` | which of those bits is **measured** rather than defaulted |

The second map is the point. The table it replaces could not tell a fact from a
blank, and its six "measured" rows were right only by accident of which
abilities had been watched. A reader can now see exactly what was observed.

| measured, stages | measured, full light |
|---|---|
| Wish 3.03 s, Stasis Sword 1.10 s, Night Sword 1.07..5.47 s, Potion 1.63 s, Antidote 1.63 s, Eye Drop 1.97 s, Echo Grass 1.40 s, Phoenix Down 1.47 s | Dash, Throw Stone, Heal, the plain Attack |

**Anything unmeasured defaults to not staged**, and that is a choice with a
number behind it: the dimming costs 55 kilocycles a frame, so spending it on a
guess is worse than leaving an effect plain until somebody watches it. A missing
effect is visible and cheap to fix; a frame over budget is neither.

The header of the table carries both disproved keys with their counter-examples,
so neither is tried again: `st.effect_kind` falls to a Holy Sword and a plain
Attack both dealing damage and being staged oppositely, `abilities[].flags` to
Dash and Wish both carrying 0x00.

`check_combat_fx.c` drives by ability now -- Wish on one side, Dash on the other
-- so it checks two measured facts instead of an invented rule, and one check
holds the two maps together: **every bit of `fx_staged` must also be set in
`fx_known`**. Without it the second map would be a comment, and a staged guess
could be written without anything noticing. 257 checks.

The other half of `fx_table`, which primitive plays at which phase, is **not**
measured: those were chosen. Only the staging comes from the original.

## One wash, and the duration per ability (2026-11-27)

**The grey does not vary per family, and the measurement is why.** The original
stages with a colour wash -- blood red for Night Sword, night blue for Agrias --
and four greys carry no hue. The one axis the LCD does carry is luminance, and
`tools/effect_stage.py` fires on `lum < bright * 0.70`: a **darkening** of at
least 30 %. All eight measured abilities, the five items included, were measured
moving the same way. Giving items a pale wash would have been a pleasing art
rationale contradicting the data it claimed to rest on.

The five candidate maps were rendered on the same Gariland frame and compared
side by side (`ti-view --decision`, 2026-11-27):

| map | verdict |
|---|---|
| **DARK1** `d'=d\|l, l'=d\|~l` | **kept, for every family** |
| LIGHT1 `d'=d&l, l'=d&~l` | contradicts the measurement; the focused unit also loses its white outline against a pale scene |
| DARK2 | already rejected on the picture: the relief stops reading |
| BLEACH | fails symmetrically on the light side |
| INVERT | the unit does not detach; reads as a flash, not a focus |

**What the measurements do separate per ability is the hold.** It is carried over
as a proportion, not as the second itself:

> this engine's action is `[ACT_WIND, ACT_END)` = 39 ticks = 1.30 s at 30 fps,
> and the longest measured wash is Wish at 3.03 s = 91 ticks.

Six of the eight last longer than the whole action, so literal seconds saturate
and stop telling the abilities apart -- the one thing the duration is for. Each
hold is `round(39 * seconds / 3.03)`:

| ability | measured | ticks |
|---|---|---|
| Night Sword `0x0a5` | 1.07 s | 14 |
| Stasis Sword `0x09b` | 1.10 s | 14 |
| Echo Grass `0x178` | 1.40 s | 18 |
| Phoenix Down `0x17d` | 1.47 s | 19 |
| Potion `0x170`, Antidote `0x176` | 1.63 s | 21 |
| Eye Drop `0x177` | 1.97 s | 25 |
| Wish `0x098` | 3.03 s | 39 |

A hold ending before `ACT_END` is not a cut: the kept screen copy is undimmed, so
the next frame simply stops dimming. A sword art's wash now clears just after the
impact and the settle plays in full light.

24 bytes of `const`, no RAM: `Work` is full and growing it changes `MOD_SIG`.
The eight-entry scan runs per staged frame and measured **6 cycles** on the peak.

**Two gaps this closed, and a number to correct.** The `battle-fx` cycle scenario
set no `st.abil`, so once the key moved to the ability it stopped dimming
altogether -- its 271,042-cycle peak was a frame with no wash. Driving it with
Night Sword put the dimming back, at 324,462.

**That second figure was still wrong**, and in the same way: the scenario cast
from unit 0 at unit 1, a pair `fx_play` rejects as not both visible, so the
primitives never drew either. It measured the wash alone. Casting from 8 at 10,
the pair the effect actually plays between:

> **peak 351,090 / 360,000 -- 8,910 cycles of margin.**

That is the real cost of the layer, and it is much closer to the ceiling than
either earlier number suggested. Any further effect work starts from 8,910, not
from the 35,538 the previous line claimed.

**The outline this margin refused (2026-11-27).** The effects are drawn white and
vanish over the pale half of a washed picture, so the project's own visibility
rule -- a one-pixel outline, as every unit sprite gets -- was implemented and
measured. Every primitive is a pure translation of its anchor points, so the
dilation is exact: the same shape drawn black at the four neighbours, all four
before the white centre.

| passes | peak |
|---|---|
| 1, as shipped | 351,090 PASS |
| 2, a single offset | 362,072 over |
| 3 | 373,268 over |
| 5, the full outline | 407,284 over |

**Not even one extra pass fits.** Halving the dot counts to pay for a 2-pass
outline does fit, at 355,368, but the picture does not improve: a one-pixel halo
around a one-pixel dot is four blacks for one white, which eats a scatter instead
of framing it. An outline makes a *silhouette* read, and these primitives have no
interior. The route to readable effects is solid shapes first -- the original's
own crescents, cone and orbs are in `EFFECT/E173.BIN` (Night Sword) and
`E163.BIN` (Stasis Sword), decoded by `tools/effect_rip.py` -- and only then an
outline around them.

`check_combat_fx.c`: 302 checks, including a staged ability whose hold ends
before the action, and an assertion that every staged ability carries one.

**Limits.** The abilities classed "full light" mean "no 30 % dip", not "no wash":
a brightening effect would have been invisible to the detector. And Night Sword's
1.07..5.47 s spread is wide enough to deserve a second pass before it is trusted.

## The first solid shape, read off the original's atlas (2026-11-27)

The outline failed on a scatter of dots, so the shapes came first. `E173.BIN` is
Night Sword (**there IS a table**, found 2026-12-03:
`g_battle_effect_ability_ids` maps ability to effect, and `tools/effect_names.py`
inverts it into `effect_names.json` -- 391 of the 401 files named). `tools/effect_rip.py --frames`
gives its animation, and frame 0 is the whole look:

> cell (56, 48), **40x136**, quad spanning y -26..110 about the anchor

A tall spike, point up, base at the target, about three and a half times a unit's
height. At the project's 0.6 sprite scale: **24x82**. `fx_spike` draws that.

**It is cheaper than the dots it replaces**, which is the opposite of what adding
an outline to the scatter did:

| | peak |
|---|---|
| the dot scatter, no outline | 351,090 |
| the dot scatter + a 1-pixel outline | 362,072 (over budget) |
| **the solid spike, outlined and dithered** | **350,714** |

Two things buy that. `fx_span` fills **whole bytes** instead of calling `fx_dot`
per pixel -- one touch per eight pixels on each plane -- and the silhouette's
outline is two dots a row rather than four per lit pixel.

**The body is a checkerboard, not an aplat.** Filled solid, the spike hid the very
unit the focus had just kept bright. The original's effects blend additively and
the unit shows through them; four greys have no alpha, so every other pixel is
left as it was. It costs nothing -- the pattern is ANDed into the span's mask.

Still open: the effect is not depth sorted, the other five primitives are still
the chosen ones, and only `AB_DAMAGE`'s impact and settle use the spike so far.

## The original's order, captured (2026-11-27)

`tools/effect_capture.py` runs the original from a save state and, around each wash,
keeps the frames and reads two things **per frame**: the luminance, which says when
the picture darkens, and every unit's HP, which says when a blow lands. The question
was an ordering, so it was measured as one rather than judged off a screenshot.

Stasis Sword, Orbonne, wash at frame 2901:

| | |
|---|---|
| wash −22 | the scene normal, Agrias at rest |
| wash −12 | she draws |
| wash −2 | **the blade fully raised, in full light** |
| wash +0 | the swing goes out, and **the picture darkens on that frame** |
| wash +36 | **the effect erupts** on the target, 0.6 s later |

Two corrections follow, and both are now in `fx_play.inc`:

1. **The wash starts at `ACT_BLOW`, not `ACT_WIND`.** Starting at the wind-up dimmed
   a preparation the original plays lit, and charged `FX_DARK_K` for eight frames
   that should not have paid it.
2. **The spike plays at phase 3, not at the impact.** The original leaves 0.6 s
   between the darkening and the effect; phase 2 is the four flash frames, so the
   spike belongs after them, from `ACT_HIT + 4`.

The caster stays lit until `ACT_HIT` and the target takes over there: on the original
the lit figure is the caster while the blade travels.

Peak **358,252 / 360,000**, 302 checks. The margin is down to **1,748 cycles** -- the
wash now covers frames where the spike also draws, where before the two barely
overlapped. That is tight enough to be the first thing to look at before any further
effect work.

**Durations, measured again on this run:** Night Sword 1.83 s and 2.52 s, Stasis Sword
1.10 s. The 1.07 s in the hold table was the short end of the spread, and our whole
action window is 1.30 s -- shorter than one of the original's washes. The effects
reading as too quick is a consequence of that compression, not of the hold table.

**A trap on the way.** The first capture returned exit 0 with no events at all. What
said it was wrong was not the absent wash but the absent **HP changes over 3,100
frames**: the save state held a battle that was not advancing. Without that second
reading, "no wash detected" would have looked like a fact about the game instead of a
fact about the state.

## A staged action runs as long as its wash (2026-11-27)

The holds were a proportion because the action window was fixed at 39 ticks = 1.30 s,
shorter than one of the original's washes. Now a staged ability runs its action for as
long as its wash lasts (`fx_act_end`), so **the holds are the measured second itself**:

| ability | measured | ticks from `ACT_BLOW` | action ends |
|---|---|---|---|
| Stasis Sword | 1.10 s | 33 | 46 |
| Echo Grass | 1.40 s | 42 | 55 |
| Phoenix Down | 1.47 s | 44 | 57 |
| Potion, Antidote | 1.63 s | 49 | 62 |
| Night Sword | 1.83 s | 55 | 68 |
| Eye Drop | 1.97 s | 59 | 72 |
| Wish | 3.03 s | 91 | 104 |

An ability that is not staged keeps exactly the length it always had, and the plain
Attack is not staged, so the pacing the rest of the suite checks is untouched.

**The lengthening is cheap**: with no effect drawn it peaks at **341,684**, below the
350,714 of the previous state, because the wash starting at the blow saves more than
the extra frames cost.

### The spike had never been measured at its full height

Walking the action to its real end exposed this. The cycle scenario used to walk
`[ACT_WIND, ACT_END)`, and the frames it reached drew the spike at **32 rows, never at
82**: `grow` had not got there yet. The figures that said "the solid shape is cheaper
than the dots it replaces" were measured on a third of a spike.

At full height it costs about **1,220 cycles a row**:

| `FX_SPIKE_H` | peak |
|---|---|
| 82, the original's proportion | 424,734 over |
| 48 | 383,580 over |
| 32 | 364,110 over |
| 24 | 354,480 PASS |
| **20** | **349,588 PASS** |

So the budget affords **20 rows where E173 asks for 82** -- a quarter of the original's
proportion. The spike is now a cone at the target's feet rather than the column the
original raises. That is a measured limit, not a choice: to draw it at its true size
the cost has to come from somewhere, and the obvious reserve is the 55,000 cycles the
dimming spends every frame.

The scenario now walks to `fx_act_end()`, so the half where the wash and the spike
overlap is covered. **That is the fourth measurement in this file that reported a peak
for frames where the feature was not running**, after the missing `st.abil`, the
invisible unit pair and the rotation with no occluder.

## The dimming is at its floor in C (2026-11-27)

It costs 46,638 cycles a frame and gates everything else: the spike is capped at 20
rows of E173's 82 because of it, and the depth test was refused for the same reason.
So it was attacked. `experiments/gray/darken.c` under `ti-cycles`, fresh:

| variant | cycles |
|---|---|
| dark1 visible 160x100 | 49,212 |
| dark1 flat, 3000-byte plane | 70,534 |
| dark1 visible, pointers | 51,812 |
| **dark1 visible, unrolled (what ships)** | **46,638** |
| dark2 visible, unrolled | 25,234 |

Four things were tried and none of them works:

- **Dimming less area.** Measured on a real battle frame: **no row is entirely black
  and only 6 % of words are ones Dark1 leaves alone**. There is no wasted region to
  skip; the loop does useful work on 94 % of the screen.
- **A cheaper map.** Dark2 is 21,404 cycles cheaper but was rejected on the picture
  long ago -- it leaves dark grey and black alone and the relief stops reading. Every
  cheaper map collapses the four levels to two.
- **Dimming one row in two.** It halves the cost exactly, and at 160x100 it reads as
  **stripes**, not as a half-strength veil: the eye does not blend rows at this scale
  and the focused unit is lost in the banding.
- **A checkerboard** like the spike's. It changes which pixels are written but still
  reads and writes every word, so it saves nothing. Dismissed on the cost, not tried.

What remains is not a C change:

1. **68000 asm.** `movem.l` moves five longs in one instruction where the C loop issues
   five moves. Estimated around 30 %, so roughly 46,638 -> 33,000, which would take the
   spike from 20 rows to about 31. An improvement, not a transformation, and the
   project asks before any asm is written.
2. **Not dimming every frame.** During a wash with a still camera the dimmed scenery
   and the unfocused units are **identical frame to frame**; only the focused unit, the
   effect and the damage number change. Composing that once into `W->bg` (which exists
   and costs no new RAM) and copying it per frame would remove the per-frame dimming
   entirely. It means the kept copy no longer equals the view, which is an invariant the
   PC build checks, and the unfocused units would be baked, so it is a redesign of the
   frame composition rather than a tweak.

### The composed copy: built, proved to work, and refused by the per-frame budget

The second route was tried in full. During a wash with a still camera the dimmed
scenery and the unfocused units are identical frame to frame, so the picture was
composed once into `W->bg` -- the screen copy the engine already blits back every frame
-- and the frames after it skipped both the unit pass and the dimming.

It works. Instrumented over one Night Sword action: **2 compositions, 53 frames served
from the copy** out of a 55-frame wash, and the PC/68000 checksum is **identical to the
version without it** (`D976`), which is the point: the redesign has to be invisible.

Three things it needed, all of them real findings:

- The focused unit must **not** be baked in. It animates, and a new pose drawn over a
  baked old one leaves the old one showing round the edges.
- The PC invariant check in `screen_scene()` calls `copy_view()` over the planes to
  compare and **never puts back what it drew**. That was harmless only while the copy
  and the view were always equal; with a composed copy the PC ended the frame holding
  the plain scene and the 68000 the dimmed one. A non-destructive check is the fix, and
  it is a latent bug for any future divergence of copy and view.
- The save is free if it rides inside the dimming pass, which already reads and writes
  every one of those words. A separate pass afterwards cost 43,000 cycles.

**It is refused on one number.** The composing frame pays the dimming *and* the save at
once: **397,286 against the 360,000 limit.** The frames after it pay nothing, but the
budget is per frame, not per action.

Spreading the save over four frames, the way the engine spreads its own, does not work:
`W->bg` is the live source `screen_scene()` blits from, so a half-composed copy is
blitted, and the frames that then dim normally double-dim the rows already saved.
Keeping the copy out of use while it is built means `copy_view()` at about 105,000 a
frame, which is worse than what is being saved.

**What would make it fit is a second screen buffer** -- compose there, blit from there
-- at 4,000 bytes, where 436 are free at 13 actors. That is the decision this is
waiting on, not more tuning.

**A note on the instrument.** The first run of the counter reported "0 frames served",
and the branch that serves them simply had no counter: a replacement had dropped it.
The conclusion "the cache never engages" was one print away from being written down as
a fact about the design. It is the fifth miscount in this file.

### Measured on the Titanium: there are 426 bytes, not 4,000 (2026-11-27)

The composed copy needs 4,000 bytes and the figure it was being weighed against -- 436
free -- was from 2026-11-24, when `MOD_ZONE` was 9,118. It is 9,510 now. So it was
measured again, in TiEmu, on a live Gariland battle from the `fftgar` state:

```
battle heap free 426 max 420
```

`HeapAvail` **426 bytes**, `HeapMax` **420** -- that is the largest contiguous block.
68 heap blocks, 237,294 bytes allocated, 10 units on the field. Read through
`fftmem.py set heap on`, which fires `DBG_HEAP` on the next cached command window
(`window_cache.inc`), and collected with `ti-mem log`: no screenshot.

**So the second buffer cannot come from RAM.** 4,000 bytes against 426 free and 420
contiguous is not a tight fit, it is an order of magnitude. Nothing in the composed-copy
design changes that, and no tuning of it will.

And it could not be taken conditionally even if the RAM existed: `FFT_COMBAT_FX` appears
in neither `tools/module.py` nor the campaign `Makefile`, so the module images are never
built with it. A `Work` member added under that flag exists in the core and not in its
modules, `MOD_SIG` diverges, and the core refuses all eight pointers -- the TI build
draws "Missing data" and the PC/68000 checksums part company. That is why this layer was
built to add **zero** bytes to `Work`, and the one byte it does use fits in padding the
struct already had.

What is left for the dimming, then, is the asm route (`movem`, about 30 %) or nothing.

### The asm route, taken and measured (2026-11-27)

Authorised, written and measured rather than estimated. `games/fft/fxdark.s`, benchmarked
against the very loop it replaces, same 100 rows and both planes, under `ti-cycles`:

| | cycles |
|---|---|
| the C loop that shipped | 46,638 |
| `fx_dark_asm` | **42,010** |

Identical plane checksums and an equality marker in the bench, so the two produce the
same bytes. **4,628 cycles, 9.9 %** -- not the 30 % that was guessed before anything was
written. The guess was a hand-wave; an instruction-level count said 5 to 8 %, and the
measurement landed at 10.

The reason is structural and worth keeping: the map wants **ten long words at once**,
five of each plane, and the 68000 has eight data registers. `movem` cannot carry both
planes in one go, so the routine works three words at a time and then two, with one
register as the shared temporary. A formulation needing no temporary exists -- `d' =
d | ~l'`, which is exact -- but it costs two extra `not.l` a word, 12 cycles against 4
for the move, so the move wins.

On the real frame, the peak falls from **349,588 to 340,256**, leaving 19,744 cycles of
margin instead of 10,412. The PC build keeps the C loop and the 68000 takes the asm, so
the PC/TI cross-check compares one against the other: it passes with the same checksum
`D976`, which is the equivalence proof on a real picture rather than on synthetic data.

### The asm's gain spent on the spike (2026-11-27)

The 9,332 cycles the asm freed on the real frame go into `FX_SPIKE_H`, measured again
now the curve has moved:

| `FX_SPIKE_H` | peak | margin |
|---|---|---|
| **28** | **349,936** | **10,064** |
| 32 | 354,778 | 5,222 |
| 36 | 359,566 | 434 |

**28**, not 36. 36 passes, and passes with 434 cycles left, which in this file is not a
margin but a bet that the cycle scenario reaches the worst frame -- and four measurements
here have already turned out to cover frames where the feature was not running at all.
28 restores exactly the margin the layer had before the asm: the gain goes into the
effect, not into the risk.

E173 asks for 82 rows. The spike is now a third of the original's height instead of a
quarter, and the comment that called 28 "136 * 0.6" has been corrected -- that is 82.

### It falls, and it thins away (2026-11-27)

Two faults of movement, both found by looking at the captured original rather than at
our own picture.

**The direction was inverted.** The spike grew upward out of the target's feet; the
original's column comes down out of the sky. `E173`'s frame 0 had said so all along --
its quad spans y -26..110 about its anchor, almost entirely **below** it, so the anchor
is up in the air and the effect hangs from it. What was read instead was the atlas
picture, a cone with its point up, and that was taken for the direction of travel. A
sprite's shape never tells you which way it moves.

**It never ended.** `grow` saturated at `FX_SPIKE_H` and the column then held, unchanged,
for some forty frames. The original is gone by wash+54 while the wash itself runs to +66.
At the old 39-tick action this lasted a few frames; making the duration faithful made the
frozen animation the most visible fault of the sequence.

So the effect now has the original's three phases, in its proportions -- twelve of its
frames is eight of our ticks:

| phase | ticks | |
|---|---|---|
| fall | 8 | the foot descends from a fixed top to the target |
| hold | 8 | full width |
| thin | 8 | the width decays to nothing |

The thinning is in **width**, not height: at wash+54 the original still has a tall
column, only a narrower one. It does not retract towards the sky.

Eight each, so all three are shifts: this runs on every frame of a wash and a 32-bit
divide would cost about 900 cycles against the 1,220 a row already costs. Past the third
phase it returns at once, so the tail of a long hold draws nothing where it used to pay
28 rows a frame for a frozen picture.

Verified on the PC render rather than assumed, pixels changed against the version before:
t=30 and t=36 identical (the hold), t=42 936 pixels (thinning), t=46 onwards 1,728 (gone).
The cycle scenario's own checksum does not move because the frame it checks falls inside
the hold -- which is why the picture was compared frame by frame instead.

### The disc said it all along: 42 records, six of them read (2026-11-27)

Three versions of Stasis Sword were built -- a rising cone, a falling cone, a falling
shard plus a pillar -- and each was wrong about what the effect *is*. The reason was not
that the information is hard to get. It was this, in `tools/effect_rip.py`:

```python
for i, f in enumerate(fr[:6]):
```

`--frames` printed the first **six** animation records of however many a file has. E163
has **42**. The choreography was in the file from the first day and was read at one
seventh, with frame-by-frame video filling the rest.

With `--all-frames`, records 16..24 are the same 40x48 cell over nine frames with its
quad corners shearing and closing from 25 pixels of spread to 4; records 28..38 are
another doing the same. **That convergence is the effect**: blocks tumbling in onto the
target. Around them sit three 16x16 cells and a handful of 8x8 ones -- distinct pieces,
not one mass, which is exactly what "the blocks do not read" meant.

So `fx_spike`'s fall is now three solid outlined diamonds converging on the target
(`fx_blocks`), and the pillar rises out of them. **352,736 / 360,000**, margin 7,264:
the three blocks cost what the single shard they replace cost.

The method, so the next effect does not repeat it, is in
`.claude/skills/fft-assets/references/effects.md`, and its first rule is now "read all
the records, not the first six": count them, group them by cell, and look at what the
corners do over a run. A cell repeated with moving corners is an animation; a cell that
appears once is a prop.

### The effect's height decides whether the picture stays (2026-11-27)

An effect either fits the ordinary picture or it earns a cut-away, and the test is **its
own requested height**: a property of what is about to be drawn.

```c
#define FX_TALL 28
static u8 fx_tall(void)   /* fx_play.inc */
{
    return st.mode == M_ACT && FX_STAGES(st.abil) && FX_SPIKE_H > FX_TALL
           && st.act_t >= FX_ICE_FROM && st.act_t < FX_ICE_FROM + FX_ICE_LEN;
}
```

**Not the frame budget.** `W->left` is negative all through a battle scene, so a budget
gate fires always or never -- that was measured when the composed copy was tried.

**Both halves of the test matter.** Keyed on the ability alone, the cut-away stayed up for
the whole wash; the effect plays 23 ticks of a 55-tick hold, so 25 frames showed an empty
grey field. The picture goes away for the *effect*, not for the ability.

A cut-away is: the map a flat field, nothing dimmed (a uniform field has nothing to dim),
and only the two units the action concerns drawn. The levers measured separately:

| lever | peak | won |
|---|---|---|
| flat map, still dimmed | 344,178 | 8,558 |
| flat map, not dimmed | 302,156 | 50,580 |
| only the two units, whole wash | 304,128 | 48,608 |
| **both** | **253,716** | **99,020** |

The flat map is worth almost nothing on its own -- the scene blit already comes from
`W->bg` and is cheap. What pays is that **a flat field does not need dimming**, which
removes the asm loop's 42,010 cycles. The gain is in what stops happening, not in what
replaces it.

That is what buys `E173`'s real height:

| | peak | margin |
|---|---|---|
| ordinary picture, 24-row pillar | 352,736 | 7,264 |
| **cut-away, 82-row pillar** | **337,234** | **22,766** |

`FX_SPIKE_H` is 82 at last -- 136 * 0.6, the original's own height.

**What it costs in fidelity**, since nothing else in this file does: the original never
cuts away. It keeps its scene visible and dimmed for the whole effect. This is a trade
taken to get the effect's size right, bounded to the frames the effect draws on, and
`FX_TALL` above 82 undoes it.


## The six sword arts, and the bit that cost four of them their budget (2026-11-29)

Orlandu's seven sword arts were observed on the original, trimmed by hand and
baked. Six of them: Holy Explosion is a MIPS routine
(`update_ring_stack_mesh_state`, shared by thirty-one effects) and wants a native
primitive, not a bank.

| ability | file | images | ticks | archive | `battle-fx` peak |
|---|---|---:|---:|---:|---:|
| Stasis Sword `0x09b` | E163 | 24 | 48 | 5,642 | 345,958 |
| Split Punch `0x09c` | E164 | 32 | 64 | 6,185 | 348,222 |
| Crush Punch `0x09d` | E165 | 21 | 42 | 3,859 | 344,632 |
| Lightning Stab `0x09e` | E166 | 13 | 26 | 2,614 | 351,850 |
| Dark Sword `0x0a4` | E172 | 22 | 44 | 3,521 | 347,776 |
| Night Sword `0x0a5` | E173 | 32 | 64 | 6,369 | 340,166 |

28,190 bytes of banks plus a 78-byte index, owned by `packages/core.json`: the
core group goes from 711,634 to 740,196 transport bytes. Peaks are the 13-actor
capacity worst case, PC and 68000 agreeing, against the 360,000 budget.

**Four of them were over it, and the bank was innocent.** `fx_staged` had only
Stasis Sword and Night Sword; the other four were unmarked, and an unmarked
ability **reserves no dimming**. The frame then believes it has room for the
optional work, does it, and pays the dim anyway. Lightning Stab measured 262,165
mean / 425,094 peak unmarked against 196,547 / 351,846 marked -- for the same
screen, checksum `619D` either way.

So all six were watched on the original with `tools/effect_stage_set.py`, which
is `effect_watch.py`'s criterion (the mean screen brightness under 60 % of its
own first frames) fed by `capture_ability.py`'s staging, so it reaches a skill
set no Gariland unit carries. Minima on a 53.5-bright screen: Stasis 21.3, Split
Punch 1.0, Crush Punch 6.9, Lightning Stab 10.2, Dark Sword 1.0, Night Sword 1.1.
All six dim; a plain action never leaves the fifties.

Their hold is the **bank's own tick count**, not a second off a screen: a build
with the bank never reads it (`fx_wash_len` returns `fxb_ticks`), it is the
CATALOG-off fallback, and taking it from the animation keeps the frames and the
hold the same length by construction. `FX_HOLDS` is 12.

`check_capacity_render.py --fx-abil <id>` prices any entry of the `ffex` index on
the same carrier; `--fx-stasis` is kept as it was.

## The victim's pain, on the wash's clock (2026-11-29)

An ordinary blow lands at `ACT_HIT`: the target flashes for `FLASH_FRAMES` and
holds `P_HIT` for `HIT_FRAMES`. Under a wash the action's clock is **held** at
`ACT_HIT - 1`, so that reaction could only start once the hold was released --
`FX_RESULT_LEAD` ticks before the effect's last image -- and the victim stood
there untouched while the blade went through it.

It starts at the **middle of the wash** now. `fx_pain_t()` counts from
`fx_wash_t >= n/2`, `fx_pain(i)` adds what counts as harm, and the two drawing
sites read them: `unit_pose` returns `P_HIT`, `hit_flash` runs the same two-tone
flash on the wash's clock until `ACT_HIT` takes the ordinary one over. The two
windows meet, so the pain outlasts a plain blow: Stasis Sword's 48 ticks give
24 + 12 + 24 frames against a blow's 24.

**Harm is damage or a status landed on the other side.** `effect_damage` is the
engine's own test and already covers the drains; a sword art that inflicts Stop
is no gentler. The status case is restricted to a target on the other team, or
a Haste cast on one's own unit would make it recoil.

**The sprite does not move.** Measured on the original (a plain Attack at
Gariland, `tools/` capture): the reaction is a white flash and the damaged pose,
and the victim's bounding box is still to the pixel from the hit to the end.
There is no positional shake to reproduce -- and a 1-pixel horizontal jitter
would have cost `HUMAN_MISS_K` (16k) every frame, because the unit blit cache is
keyed on `x & 15`.

**It is ONE byte, set once a tick.** `unit_pose` and `hit_flash` run once a
UNIT a frame, and the first version called a predicate there: 7,000 cycles a
frame on a 13-actor board, measured, on frames where no pain was drawn at all.
It is not the predicate -- it is that a call to a function defined 3,000 lines
further down is enough to stop `unit_pose` being inlined into the unit pass.
`fx_wash_hold` writes `fx_pain_on` once a tick instead and the two sites read
the byte.

Cost, `battle-fx` at 13 actors, against 360,000: Stasis 348,658, Split Punch
350,922, Crush Punch 347,332, Lightning Stab 354,550, Dark Sword 350,476, Night
Sword 343,586 -- about +2,700 on the peak, the one recomposition the pose change
costs. **Lightning Stab has 5,450 cycles left**, the tightest of the six.

The gate's own walk now sets `st.hit` too. Without it `battle-fx` priced a MISS:
no pain, no number, a Miss plate -- the one case of an effect whose cost nobody
needs. The `battle-fx` checksums move accordingly (`28A3`, `F8CF`, `32AF` for the
three that changed).


## The canvas was not the screen (2026-11-29)

Split Punch's column came out with a flat top and Lightning Stab's bolt with no
beginning. Neither was the trim: `effect_export.py` rendered onto a 160x100
canvas with the victim's feet in the MIDDLE of it, so an effect had fifty rows
of headroom and everything above them was simply cut -- and the "hauteur
au-dessus des pieds" the camera is framed on was the canvas edge rather than the
effect.

The render is three times as tall now and the feet sit near its bottom. What
that showed is that the originals are far taller than the calculator: **Split
Punch stands 185 pixels above the victim's feet at TI_SCALE, Stasis Sword 162,
Lightning Stab 124**, where the screen has a hundred rows in all. The original
zooms its camera right in; this one keeps the battlefield.

So an effect taller than `--fit` (64 rows by default, 80 for most of them) is
**scaled down, never cropped**, and the camera then puts the victim near the
bottom with the whole effect above her -- `cam_target` frames on
`head + FXB_CAM_PAD`, so a head of 79 leaves her feet at row 93 and the effect's
top at row 14.

A vertical squash was tried first, to keep the width: a tall thin pillar
squashed to 0.38 is a lump and Lightning Stab's diagonal becomes a smear.
Reverted; the scale is uniform.

| | echelle | boite | archive | pic `battle-fx` |
|---|---:|---|---:|---:|
| Stasis Sword | 0.263 | 24x77 | 2,257 | 335,892 |
| Split Punch | 0.237 | 15x75 | 2,058 | 335,910 |
| Crush Punch | 0.530 | 32x80 | 3,994 | 337,086 |
| Lightning Stab | 0.352 | 43x78 | 3,359 | 352,958 |
| Dark Sword | 0.496 | 31x70 | 3,108 | 346,164 |
| Night Sword | 0.440 | 44x81 | 6,379 | 343,498 |

Dark Sword keeps `--fit 64` of its own: at 80 its box is 40x78 and the scenario
measured 358,530, which is 1,470 of margin and not a margin.

## Holy Explosion, natively (2026-11-29)

The first of FFT's own routine families drawn by the engine rather than baked.

`effect_e167_update_ring_stack_mesh_state` is **thirty-one of the 199 effect
files** on its own, and its sibling `update_ring_mesh_state` thirty-two more.
The decompilation gives the whole shape in a comment: nine lattice rows of eight
points forty-five degrees apart, mirrored from two rsin/rcos pairs, growing in
radius and height by per-row steps, 8 x 8 textured quads between them, the
texture scrolling in v, a brightness per row. E167's own geometry entry, read
off the disc: radius 16 -> 10 world units, rows 32 units apart collapsing to 0,
spin 48/4096 a frame slowing to a stop, anchored on the target, over the
forty-one frames its timeline gives it.

**What survives at 160x100.** Eight quads around a sixteen-pixel circle are two
pixels each: none of the rotation reads and filling sixty-four of them costs
more than the layer has. What reads is the cylinder -- its width, its height,
and the texture travelling up it. So the lattice is not computed at all (a
cylinder's silhouette is its radius, and the radius is the one number the
lattice would have given), the quads become one span a screen row, and the v
scroll becomes the rings: three-row ellipses crossing the column and climbing
it. Straight sides and straight rings read as a ladder -- that was the first
version -- so the column tapers three pixels over its height.

**It is not free, and the first version was not affordable: 409,278.** A fifth
of that was `y * RT_PBYTES`, three multiplies a row through `fx_span` and
`fx_dot`, and `fx_ring`'s 32-bit divide ten more times on top. Walking the plane
pointers and setting the two edge pixels in place took it to **343,692**, same
checksum, 16,258 of margin.

It costs **nothing in archive**: no bank, no pool, no borrow. The index entry
carries the renderer's id in the byte that used to be reserved and the wash's
length in the first two of the name (`0x09f:@1:72:41`), so adding the next
family is a line in `ffex` and a case in `fx_native`.

Measured staged like the others (`effect_stage_set.py`): it dims, 11.5 of a
53.7-bright screen.

## A direct step arcs (2026-11-29)

Fly and Teleport do not walk. `movement_direct` hands them any reachable tile at
once and `make_path_cell` makes a path of TWO points, so the presentation gave
them a climb: a seven-pixel hop and ten frames, whatever the distance -- a unit
sliding in a straight line through whatever stood between.

`step_frames` now returns `FLY_FRAMES` (18) for a step to a tile that is not
adjacent, which needs no state: a walking path is tile-by-tile by construction.
`unit_feet` lifts the unit along `fly_h`, an arc peaking at **20 pixels**, well
clear of a unit's own 26, and `unit_in_water` leaves it dry while it is up
there.

The flags behind it are the source's own, read from each job's innate movement
and already checked against retail MIPS by `tools/movement_oracle.py` over 128
configurations: `core_movement_config` gives kind 0 for Fly (ability 507) and
kind 1 for Teleport (498/499), and only Fly sets `jump` to 31, so a flying unit
ignores height entirely. **Eleven jobs carry Fly on the disc**: Juravis, Steel
Hawk and Cocatoris; Hyudra, Hydra and Tiamat; the Black Chocobo, Ahriman,
Plague, Flotiball and the Angel of Death. The ordinary Chocobo does not fly --
it walks on water, with the Black and the Red; the Red also ignores height.

**It is not a pose change.** The generic human sheet has no wings and no chapter
shipped so far fields a flying monster, so what the arc has for a subject is a
human crossing a gap. Teleport takes the same arc; the original shows a
distortion there instead (`battle_unit_animate_teleport_distortion`), which is
its own piece of work.


## The old effect came back for the tail (2026-11-29)

Lightning Stab's wash is 26 ticks of a longer action. `fx_bank_return()` drops
`fxb_bank` the moment its last image has played, and `fx_washing()` stays true
until the action's clock leaves the window -- so for every tick in between both
`fx_tall()` and `fx_play()` saw an ability with no bank and **fell back to the
procedural effect**: the eighty-two-row spike, on the empty grey field its
cut-away makes, for the rest of the blow. Frames 36 to 63 of the 13-actor walk.

The index entry outlives the bank now: `fxb_entry` is set from `ffex` and
cleared only when the ability changes, `fx_tall()` returns 0 on it whether the
bank is still open or not, and `fx_play` draws that ability's effect and
nothing else. An effect whose wash is over simply draws nothing.

It is also why the shorter effects were the cheap ones: part of what they were
measured drawing was a cut-away, which is 99,020 cycles the ordinary picture
does not get.


## Flying monsters do NOT hover above their tile (2026-11-29, measured)

The offer was to lift a flying body off the ground when it stands still. It was
wrong, and the measurement says so: in the decoded body frames, with the feet
anchor at row 44 of the 64-row box, the lowest drawn row of the IDLE animation
is

    Chocobo (Walk on Water)   46..47      Goblin (nothing)         44..47
    Bomb (Float)              46..47      Ghoul (Float, Teleport)  44..47
    Steel Hawk (FLY)          45..46      Ahriman (FLY)            45..46

Every family stands on its tile, flying and floating included. The flight is
entirely in the ANIMATION: `monster_body_assets.py` reads the sheet table's own
`flying` byte (`0x80094748 + 4 * sheet`, which matches the Fly innate exactly on
all sixteen ripped families) and substitutes Idle -> Hover (anim 6) and
Walk -> Fly (anim 18). A flying monster beats its wings where it stands and
leaves the ground only to move -- which is what the engine already does, and no
offset was added.

What the Fly frames DO carry is a bob: Steel Hawk's lowest row runs 40..49
across its movement animation, six pixels of lift and back, which comes free
with the art.

## The flight arc takes the distance into account (2026-11-29)

A hop to the next tile and a flight across six of them both rose twenty pixels,
so the long one read as the short one played slowly. The arc is a fraction of
32 now, scaled by `fly_peak()`: `14 + 3 * manhattan`, capped at 40. Two
subtractions on the step's own two cells, no state carried between frames.

## A flying target takes no fall damage (2026-11-29)

`battle_formula_calculate_knockback` sets `NO_FALL_DAMAGE` when the target's
effective movement is Fly, and `FALL_DAMAGE` when that target is a Frog or a
Chicken. Our `knockback()` charged `(levels - Jump) * max HP / 10` to everyone.

`unit_flies()` answers it the way every other capability is read -- the job's
three innate bytes through `core_movement_config`, kind 0 -- and the Frog and
Chicken exception needs no special case: `core_movement_config` already clears
the Fly bit when the status carries either, which is the original's own rule
arriving by the same route.

No scenario under check changes: Gariland fields no flying unit.


## Size, and what the camera can actually use (2026-11-29, second pass)

Fitting every effect into the camera's reach made them **half the size they
should be**, and Split Punch's giant sword -- the whole point of the effect --
became a white blob fifteen pixels across. The two things were being decided by
one number, and they are not the same thing:

| | |
|---|---|
| `--fit` | the height budget the SCALE is chosen for |
| `--cap` | what the CAMERA can frame, 82 rows: `cam_target` uses `head + FXB_CAM_PAD` and the screen has a hundred |

`--fit` is 140 now and `head` in the index is capped at 82, so a tall effect
keeps its size and runs off the TOP of the screen -- which a column survives and
a shrink does not. Stasis Sword goes 0.263 -> 0.472 (24x77 -> 41x136), Split
Punch 0.237 -> 0.414 (15x75 -> 28x131), near enough twice.

**Lightning Stab is the one that cannot grow**, and the reason is the bank
format: a row of an image is stored as ONE run, from its first drawn byte to
its last. The bolt is diagonal, so on most rows the run spans from the column to
the streak and the blit pays the gap between them. 43x78 measures 352,958;
twice as tall is 69x121 and **415,622**, over a 360,000 budget. It stays at
`--fit 80`. Two runs a row in FFX4 would fix it and is its own piece of work.

## Holy Explosion comes DOWN (2026-11-29)

The first version grew a column out of the ground, which is the effect played
backwards. Measured frame by frame off E167's own render, in pixels about the
victim's feet at TI_SCALE:

    frame 29   top -121   bottom -39      the beam hangs in the sky
    frame 34   top -121   bottom   0      its foot reaches her
    frame 41   top -121   bottom  -3      it holds
    frame 57   top -120   bottom -27      it lifts away
    width      16 -> 14 -> 12 -> 10       it narrows throughout

**The top never moves.** It is fixed at 121 rows above her feet -- past the 82
the camera frames on, so the beam comes in from above the screen, which is what
a beam from the sky should do.

And the rings went. Eight quads around a sixteen-pixel circle are two pixels
each: what a spin shows at that size is not rotation but the SEAMS between the
segments travelling sideways. A pattern byte rotated a step a tick is exactly
that and costs nothing, `fx_rs_row` masking with it. The horizontal rings of the
first version drew a ladder.


### The seven, after the second framing pass

| ability | echelle | boite | archive | pic `battle-fx` |
|---|---:|---|---:|---:|
| Stasis Sword | 0.472 | 41x136 | 5,527 | 332,956 |
| Split Punch | 0.550 | 32x175 | 5,099 | 333,826 |
| Crush Punch | 0.550 | 32x83 | 4,186 | 321,454 |
| Lightning Stab | 0.620 | 33x73 | 3,125 | 342,618 |
| Holy Explosion | native | - | 0 | 323,532 |
| Dark Sword | 0.496 | 31x70 | 3,108 | 335,398 |
| Night Sword | 0.440 | 44x81 | 6,379 | 332,752 |


## The sky stays white (2026-11-29)

A 160x100 picture in four greys has exactly one white, and Gariland's sky is most
of the top of the screen. The focus dim was `v -> min(v + 1, 3)` over all four
levels, which takes white to light grey, so every effect greyed the sky out for
as long as it played.

White is left alone now:

    blanc (0,0) -> blanc          gris clair (1,0) -> gris fonce
    gris fonce (0,1) -> noir      noir (1,1) -> noir

    d' = d | l        l' = d

`(b | ~a) & (a | b)` folds to `b`, so it is also **cheaper**: no `not.l` at all,
and since the new light plane IS the old dark plane, `fxdark.s` ORs once a long
word and writes each register file to the other plane's address -- the swap is
free, it is only which `movem` goes where. The seven effects measured 11,000
cycles lighter on their peak frame.

**And it costs something you have to plan for: a white effect on a white sky is
invisible.** Holy Explosion's beam was a solid white column and became two black
lines with nothing between them. The native primitive carries its body in LIGHT
GREY with white kept for a core now, which reads against the sky and against
dark scenery both. The six baked banks were unaffected -- their interiors are
already light and only their cores are white.

## Lightning Stab drops its bolts and grows its blade (2026-11-29)

The blade is what the effect is about; the diagonal bolts were decoration, and
they were also the reason it was the one effect that could not grow (a row is
stored as ONE run, and most rows then spanned from the blade to the streak with
the blit paying the gap between them).

Dropped, and the blade alone is only 65 px above the feet at TI_SCALE, two and a
half units, so it is rendered LARGER than the original -- which is not an
upscale, the decoder draws the original's quads, so a bigger scale is a bigger
render at full resolution.

**And here is where the blit's real price shows.** A solid shape costs about
2,400 cycles per row of its box, and Lightning Stab's blade is solid on every
frame of its wash where the other effects are thin or sparse:

    0.55   31x65   321,472        0.68   34x80   357,666
    0.62   33x73   339,780        0.80   38x94   392,336
                                  0.95   42x111  408,682

0.62 it is: 77 px, three times a unit, 20,220 of margin. The wall is right
there, and it is not the camera or the pool -- it is the per-row blit on a shape
with nothing transparent in it.

## Holy Explosion: the entry, and the beam that would not leave (2026-11-29)

Two faults in the first native version, both of them clock faults.

**It would not leave.** `fx_wash_t` saturates at `fxb_ticks` and stays there
until the action's clock leaves its window, so drawing on `>=` left the last
frame of the beam standing for the rest of the blow -- two black lines down a
picture that had already lit up again. It draws strictly inside the wash now,
and thins away to nothing over its last fifth so the beam LEAVES instead of
being cut.

**It blinked in.** The source's own first frame already spans -121..-39, which
on a screen showing 96 of those rows is most of the picture arriving in one
frame, over a scene that dims on the same frame. Six per cent of the window --
two ticks -- of falling from the top is enough to read as an arrival.


## Split Punch is its sword (2026-11-29)

The sword is the whole point of the effect and it was the one thing that did not
read: a fifteen-pixel dithered sliver beside Lightning Stab's thirty-three.

The cause was the same as Lightning's, one step removed. Its shard chains
(emitters 1 and 11) reach 185 px above the victim's feet, `--fit 140` scaled the
whole effect to 0.414 to pay for them, and **the sword paid**. Dropped, the
sword and its impact (0 and 8) fit at full TI_SCALE: 32x175, 24 of 24 images,
333,826 -- the same presence Lightning Stab has at 0.62.

The rule that comes out of both: **when an effect has one object, the trim
decides the scale**. An emitter nobody will look at, reaching high, costs every
other emitter its size.


## What the layer costs, archive and resident (2026-11-29)

**The archive**, six banks and the index:

| | .bin | .89y |
|---|---:|---:|
| Stasis Sword `ffe163` | 5,527 | 5,623 |
| Split Punch `ffe164` | 6,677 | 6,773 |
| Crush Punch `ffe165` | 4,186 | 4,282 |
| Lightning Stab `ffe166` | 3,824 | 3,920 |
| Dark Sword `ffe172` | 3,108 | 3,204 |
| Night Sword `ffe173` | 6,379 | 6,475 |
| index `ffex` | 90 | 186 |
| **total** | **29,791** | **30,463** |

29.1 KB of banks, 29.7 KB once they are TI variables. Holy Explosion is in none
of it: the ring-stack renderer costs no archive at all.

**The resident.** `ti-cc -o fftbat native_battle.c ...`, with and without the
three flags:

    la bataille livree                     58,993
    + FFT_COMBAT_FX                        62,377   +3,384
    + FFT_FX_KEEP                          63,405   +1,028
    + FFT_FX_BAKED                         66,174   +2,769
                                           +7,181 for the whole layer

**AMS refuses a program above 65,514, so that was 660 over** -- `ld-tigcc`'s own
limit on a program variable, which `-pack` does not lift because it checks the
unpacked size.

**Found, and not in the effect layer.** `knockback` is 349 instructions of
resident for what a 4 % critical asks for, it already reached the damage maths
through `ModCtx`, and those maths moved into the companion image in this same
work. Moved with them -- `knockback.inc`, companion op 246 -- the battle
program goes **66,174 -> 65,251**: 923 bytes, 263 to spare.

The companion image grows 12,798 and `FFT_CORE_COMPANION_MAX` goes 12,288 ->
13,312. That is heap, where the resident is a hard AMS limit, and it is the
whole point of the trade.

**How to find the next one.** A per-function size list comes straight out of
the compiler:

    tigcc -Os -S -ffunction-sections ... native_battle.c -o x.s

and counting the instruction lines between `.section .text.<name>` markers ranks
every function. `game_render` (2,177) and `update` (1,913) are the two giants and
cannot move; after them `draw_monster_ko` (600), `draw_hud` (596),
`game_scenario` (553), `spread_go` (475), `unit_card_battle` (409),
`knockback` (349).

The thing to watch is therefore not how many effects are baked -- a bank is data
and an index line -- it is the reader, which is paid once and does not grow with
the catalogue.


## ACCEPTED: 418,810 on the frames that draw (user, 2026-12-01)

The layer ships with the frames that draw an effect over the 360,000 budget --
Meteor peaks at **418,810**, +16.3 %, on 79 of the 89 frames of its wash. The
user's call, made against the measurement below and not around it.

What it means on the calculator: an effect plays at roughly 26 frames a second
instead of 30, for the one to two seconds it lasts. Nothing else in the battle
moves: the board, the menus, the AI's thinking and the walks are untouched,
because the image is only entered while `W->fx_sel` is set.

What it does NOT mean: that 360,000 has stopped being the budget. It is still
the number every other frame is held to, and `check_capacity_render.py` still
asserts it without `--fx-image`. With the flag, the carrier builds the shapes
into MOD_FX as the shipped battle does and `--report-only` prints the peak
instead of asserting it -- that is the gate for this exception, and the number
to watch when an effect is added.

**So an effect is authored against about 310,000.** `effect-to-ti.md`'s cost
step takes that as its ceiling now, not 360,000.

## IT STARTS. The layer runs in a real battle (2026-12-01)

Superseded: `AC_N` is 32 (`actors.h`, commit 6a2b431, 2026-12-12) and `MOD_ZONE` 9,900
(`campaign/zone_baseline.json`, 2026-12-13); kept as the 2026-12-01 record.

Measured in TiEmu on a Titanium with HW3Patch, Gariland entered by
`fftbat(261)` from a core installed on the clean `hw3` state. The menu is up,
every block is allocated, 68 blocks and 237,568 bytes:

    program  62,892   scene and Work  53,952   depth  18,522
    companion 12,818  zone   9,538    cache 2,758   nav 3,002

Three things got it there, and the order is the finding:

1. **MOD_FX** -- the shapes, the program player, the keep's blits and the
   dimming, 7,042 bytes in the zone that was already allocated. 70,656 -> 62,892
   of resident.
2. **`FFT_CORE_COMPANION_MAX` 13,312 -> 12,816**, which is 496 bytes of heap
   and therefore 496 bytes of program (the pressure table above).
3. **The decoded banks out of the index** (1,464) and **`AC_N` 42 -> 13**
   (6,148). The cache was walked down in the emulator, not chosen: 28 refused
   with "need 97 KB, free 96 KB", 26 with "need 99, free 96", 13 started.

## IT STARTS AGAIN, with the wash in the image (2026-12-02)

Superseded: `MOD_ZONE` is 9,900 (`campaign/zone_baseline.json`, 2026-12-13) and `AC_N` 32
(`actors.h`); kept as the 2026-12-02 record.

The resident grew ~2,500 bytes over the `perf(fft)` run that followed the entry
above, and the campaign battle stopped starting -- on `main`, with or without
the effect layer. Two changes got it back, and the second is the one worth
keeping in mind.

1. **The wash preparation moved into MOD_FX.** Resolving the ability against
   the archived index, opening its bank, unpacking its parts into the pool and
   giving them back runs at an action's wind-up and at the end of a wash, so it
   belongs with the shapes. Resident 65,329 -> 64,255 (**-1,074**); MOD_FX
   7,502 -> 9,328, `MOD_ZONE` 9,536 -> 9,540. The shared state is one `FxBaked`
   the resident owns and the image reaches through `ModCtx` (`fx_baked.h`),
   exactly as `FxKeep` does -- and that fixed a live bug: the image had been
   redefining `fxb_table`/`fxb_rows` onto statics of its own that were never
   written, so **every table-driven generator effect drew from an empty table**.
2. **The companion block split in two** (`COMPANION.md`), which is where the
   RAM actually was. The block was holding the damage maths AND
   `draw_monster_body`, and reserved their sum; as two images sharing it one at
   a time it reserves the larger. `FFT_CORE_COMPANION_MAX` 12,816 -> 9,512,
   **3,304 bytes of heap**.

Measured in TiEmu, Titanium with HW3Patch, `fftbat(261)` from the clean `hw3`
state. Before the split the message read `need 97 KB, 1 320 B short` (the
message was made byte-precise for the measurement and put back afterwards).
After it the menu is up, 68 blocks and 235,784 bytes:

    program  64,398   scene and Work  53,962   depth  18,522
    companion 9,514   zone   9,542    cache 2,758   nav 3,002

The margin is ~1,940 bytes rather than the ~100 that the alternative -- moving
cold code out of the resident -- would have left. That inventory is worth
recording because it is the reason the companion was looked at at all:
**113 resident symbols are exported to the images through `ModCtx`** and cannot
move, `ModCtx` itself cannot grow (every field costs 4 bytes in every image, so
8 bytes of heap), and an image cannot call another module. What remained was
`chapter_load` (1,360, measured with `noinline`) and `opening_battle` (292),
both of which orchestrate cross-module calls.

### The +16 % is NOT the install, and NOT the block moves (2026-12-01)

Both were tried, measured, and reverted. They are written down because each
looks obviously right and each buys nothing.

**It is not the eviction.** `cam_target()` ends with `mod_call(MOD_BEATS, ...)`
every frame, which would evict MOD_FX from the zone -- except that it already
returns early for an effect the index names (`fxb_headroom`), so an indexed
wash installs the image **once**, counted. (An ability that is staged but has
no index entry does pay it: 84 installs over 89 frames for a Potion, and that
case was over budget before the image existed.) Installing the image at the
wind-up, where the frame is already a known stall, moved the peak by **264
cycles**: 418,810 to 419,074. Noise.

**So moving MOD_FX into the companion would buy nothing either.** The companion
is the right home for code that is evicted; this code is not evicted. The
~7 KB of envelope it would cost -- which the battle does not have, `AC_N` being
at 13 -- would be spent on a problem that is not there.

**It is not the byte-loop block moves.** A module image has no C library, so
`memset` and `memmove` fall back to byte loops, and `fx_program`'s fill is two
of them over `RT_DRAW_BYTES`. Passing the resident's through `ModCtx`, the way
`__divsi3` and friends already travel, shrank the image by 244 bytes and moved
the peak by **nothing** (419,074 against 418,810). Reverted; the two `ModCtx`
entries went with it, because they also pushed the companion image 8 bytes past
its envelope and the whole bank then failed validation -- which is what the
"Missing data" screen says.

What is left is the image's own code: `module.py` builds it `-mpcrel`, and 7,042
bytes of image for 6,315 bytes of the same source in the resident is +11 % of
code. The measured penalty is 16 %, spread over 79 of the 89 frames at a median
of 57,816 cycles, so **an effect is authored against about 310,000, not
360,000** -- and that is a property of running from an image, not of any one
effect.

### The zone call draws the same pixels, and that is checked

`check_capacity_render.py --fx-image` builds the NATIVE carrier with the shapes
in MOD_FX while the PC keeps them in the program, so the checksum comparison is
a check of the zone call itself. **296A against 296A.** The image is installed
**once** per battle (counted), so there is no eviction thrash.

### What it costs in cycles, and this is the open item

The same run, measured: Meteor peaks at **418,810 against 360,000, +16.3 %**,
and 32 of the 89 frames are over. Not an install -- one install, counted -- but
the image's own code: `module.py` builds it `-mpcrel`, every global is reached
PC-relative and `rt_light`/`rt_dark` through `ModCtx`, and the image is 7,042
bytes for 6,315 bytes of the same source in the resident, +11 % of code for
+16 % of time.

So an effect that runs at 99 % of budget in the resident runs at 115 % from the
image. **The budget an effect is authored against is about 310,000, not
360,000**, and that is a number for `effect-to-ti.md` to carry.

The fix is not code. An effect is DATA now -- a recorded program, a list of
shape calls per tick -- so sixteen percent is a decimation of the tape, not a
rewrite of a renderer. That is what the whole move was for.

## The shapes left the resident: MOD_FX (2026-12-01)

The piece that keeps this layer out of the shipped build was never a list of
small functions. `tigcc -S -ffunction-sections` on the battle, with the layer
on, ranks it third in the whole program:

    game_render        2,236      draw_monster_ko      603
    update             2,061      draw_hud             602
    fx_play            1,865      game_scenario        553

`fx_play` is 1,865 instructions because -Os inlines the entire shape toolbox and
the program player into it -- it is the only caller of either. Measured by
stubbing it out and rebuilding: **6,217 bytes**, against the 5,018 the resident
is over the AMS limit. Within it, by stubbing one branch at a time:

| | bytes |
|---|---:|
| the program player and the shapes it calls | 3,850 |
| the procedural staged primitives (`fx_draw`) | 1,332 |
| the dispatch, the bank branch, the shared leaves | 1,035 |

So the mass is the half that DRAWS, and that half touches nothing of the battle
but the two plane pointers. It is now its own module image.

### Where it lives, and why there and nowhere else

Three candidate homes, and two of them were ruled out by measurement, not by
argument:

- **A block of its own.** There is no RAM for one. `ti-mem heap` on a live
  Gariland battle: the battle's own blocks run solid from 0x012A86 to the top of
  RAM, and about **1.4 KB** is free in front of them. (The 426 bytes of
  2026-11-27 were the same finding from the other end.)
- **The companion block**, which is where `companion_body` draws monster bodies
  from, and which is the right profile -- installed once, never evicted, called
  per frame. But its envelope is 13,312 for an image of 12,798, and raising it
  by six kilobytes is the same 1.4 KB problem.
- **The execution zone.** Already allocated, `MOD_ZONE` 9,524 against an image
  of **5,880**, and idle for exactly the frames a wash lasts. No new RAM at all.

The zone it is -- with the one consequence that makes it interesting: the zone
is also **pool block 3**, the biggest block the effects borrow. A recorded
program used to unpack into it, which with the shapes running from there would
be a jump into its own data on the next frame. Programs unpack into block 0 (the
companion's, 13,312 against a program's 9,510 ceiling) now, and a bank taking
block 3 clears `mod_id` so the next call reinstalls rather than calling into
bank bytes.

It is not reached through `mod_call`, either: that walks five pending-request
masks after the call and each can load another image, which would evict this one
from under the next frame. `fx_zone_image` binds and calls, the way
`companion_body` does.

### What it cost to get the PC and the 68000 to agree again

`FX_DRAW_HALF` is **opt-in** (`FFT_FX_IMAGE`), and the first version was not.
`FFT_MODULES` is defined for every carrier built for the 68000 -- the capacity
gate, the QA programs -- and a carrier has no module bank to load an image out
of, so keying the split on `FFT_MODULES` silently took the shapes out of the
gate's own TI build. It drew nothing, and the gate said so immediately: PC 1261
against native EADB. Only the battle the campaign packages ships passes the flag.

The second divergence was the other way round, PC 77C9 against native 296A, and
it was the PC's mirror of the pool: `pc0` was sized 4,132 from `FX_POOL`, which
is an export budget for a bank's PART. A program is not a part -- it takes the
block alone and may be 9,510 bytes -- so Meteor did not fit on the PC and fitted
on the calculator. The mirror is `FFT_CORE_COMPANION_MAX` now.

With both fixed the three effects are bit-identical to before the split:
**A1D3 336k, 1261 355k, 296A 358k**, all under 360,000, and `combat-fx` 510,
`fx-parade` 28, `catalog-fx` 5 with no failure.

### The keep and the dimming followed the shapes (2026-12-01)

`fx_play` was not the only thing in the resident that runs ONLY during a wash.
Measured by stubbing one body at a time:

| | bytes |
|---|---:|
| `fx_keep_save` | 564 |
| `fx_apply` (the dimming and the unit it spares) | 490 |
| `fx_slide_bg` | 364 |
| `fx_slide_rows` | 208 |

All four draw, all four are reached only while `W->fx_sel` is set, and MOD_FX
is installed for exactly that window. They are in it now: the image is **7,042
bytes** of a 9,536-byte zone, and the resident is **64,341**.

Two things had to cross with them. The keep's six statics became one `FxKeep`
(fx_keep.h) that the image reaches through `ModCtx`, because an image's own
statics do not survive a reinstall and a banked effect clears the zone. And
`fx_apply`'s three branches became one: the two that leave the picture lit had
the same body as each other, so the schedule now decides `lit` -- `fx_tall() ||
fx_wash_tail()` -- and the image draws once.

`FX_DRAW_HALF` moved into `fx_args.h` on the way: `fx_focus.inc` is read before
`fx_play.inc`, so a selector defined in the latter was simply undefined in the
former, and the PC build quietly lost its dimming.

### THE CEILING, FOUND BY BISECTION -- and it is not where it was thought (2026-12-01)

Four runs in TiEmu on a Titanium with HW3Patch, each from a core installed on
the clean `hw3` state, the chapter and a save sent after it, Gariland entered by
`fftbat(261)`. Same state, same procedure, only the battle program differs:

| program | the scene's 53,952-byte block | |
|---:|---|---|
| **57,994** (no layer) | present | **plays** |
| 59,882 (`FFT_COMBAT_FX` + MOD_FX) | absent | "need 103 KB, free 67 KB" |
| 63,252 (+ `FFT_FX_BAKED`) | absent | the same |
| 64,341 (the whole layer) | absent | the same |

**The battle has under 1,888 bytes of program headroom**, and the geometry says
about 1,100: the big free region runs from the top of the program to the first
block allocated downwards from the top, and the scene (53,952) plus the buffer
that follows it (8,906) have to fit in it. At 57,994 that gap is 63,952 against
62,858 needed.

An earlier "64,315 plays" reading was NOT a counter-example, and the heap says
why: that run had **no companion block at all** (13,314 absent from its listing),
so `mod_ready()` had failed against a stale bank and the battle ran without its
modules -- and without `COMPANION_RAM` in what it asked for. A degraded run is
not a measurement.

**And heap is not a place to move code to.** The program is allocated at the
bottom, the zone, companion and depth from the top, and the scene has to fit
between: a kilobyte added to a heap block costs exactly what a kilobyte added to
the program costs. That is why MOD_FX worked -- it used the zone that was
*already* allocated -- and why putting `draw_monster_ko` in a bigger companion
would buy nothing at all.

So the arithmetic that is left:

    the layer, with MOD_FX carrying 7,042      6,347 bytes of resident
    what the battle has spare                  ~1,100
    unused room in the zone (9,536 - 7,042)     2,494   -- the last free capacity
    still to find                              ~2,750

The 2,494 are free because MOD_ZONE is set by the largest OTHER image; anything
of the layer that can be reached only during a wash can still go there. The
~2,750 after that cannot be MOVED anywhere -- there is no free RAM to move it
into. They have to be code the battle no longer compiles, or buffers it no
longer reserves. The big reservations are the scene and `Work` (53,952), the
depth (18,522), the companion (13,314) and the zone (9,538); the big resident
functions outside the layer are `draw_monster_ko` (603 instructions),
`draw_hud` (603), `game_scenario` (553), `spread_go` (474) and
`unit_card_battle` (433).

### The ceiling moves with the RAM, 1:1, and that is proven (2026-12-01)

`FFT_CORE_COMPANION_MAX` was 13,312 for an image of 12,810 -- 502 bytes nobody
used, left over from the measurement before ABI100 added three context entries.
`core_limits.h` already says what to do with that: "reserve the measured image".
It is **12,816** now, and the same build that failed before passes:

| program | companion envelope | |
|---:|---:|---|
| 59,882 | 13,312 | no scene block, refused |
| **59,882** | **12,816** | **the scene block is there, it plays** |

496 bytes of heap given back bought 496 bytes of program headroom, exactly. So
the rule is not a guess any more: **a byte anywhere in the heap costs what a
byte of program costs**, because the program is allocated at the bottom, the
zone/companion/depth from the top, and the scene has to fit between.

Which settles two moves that look obvious and are not:

- **`draw_monster_ko`** (603 instructions, ~1,970 bytes) can go to the companion
  -- it is the same family as `draw_monster_body`, which already draws from
  there, and the companion is the only image never evicted. But the companion's
  envelope is now exact, so it would grow by what the resident loses. **Net
  zero.** It was only ever worth doing while those 502 bytes of slack existed,
  and they have been spent on something that costs nothing at all.
  *2026-12-06:* it went to `MOD_BODY` instead, the block's smallest peer: the block did
  not grow and the resident lost 1870 bytes (`RESIDENT_BUDGET.md`).
- **`game_scenario`** (553 instructions) cannot move into a zone image at all:
  it calls `mod_call(MOD_PARTY, 13, n)` and `mod_call(MOD_NATURE, 1, 0)`, which
  load another image into the zone -- it would evict itself mid-call. That is
  the rule `campaign/COMPANION.md` states for companion code, and it applies to
  any image: an image may not load an image.

### The pressure table, and why the bank path is not the answer (2026-12-01)

Program and companion envelope eat the same hole, so the thing to compare is
their SUM. Five runs, same state, same procedure:

| program | envelope | pressure | |
|---:|---:|---:|---|
| 57,994 | 13,312 | 71,306 | plays |
| **59,882** | **12,816** | **72,698** | **plays** |
| 59,882 | 13,312 | 73,194 | refused |
| 63,252 | 13,312 | 76,564 | refused |
| 64,341 | 13,312 | 77,653 | refused |

The ceiling is inside a 496-byte window: **72,698 passes, 73,194 does not**. With
the envelope at its measured 12,816 that is a program ceiling of 59,882, and the
whole layer is 64,341. **The deficit is about 4,200 bytes, not 2,750.**

And the bank path is worth far less than it looks. Measured by stubbing:

| | bytes |
|---|---:|
| `fx_pool_pack_poses` | 672 |
| `fx_baked_draw` | 528 |
| the FFZ5 reader and `fx_bank_borrow`'s loop | 78 |
| **the whole bank path** | **1,278** |

Most of `FFT_FX_BAKED`'s 3,370 is the index and the program player -- the part
that makes seventy-five effects a data change -- not the banks.

Moving those 1,278 into the zone instead of deleting them is strictly worse:
five of the nine banks use four parts, so pool block 3 IS the zone, and the
image cannot live there while a bank does. The banks would have to be
re-exported against a three-block pool (verified offline: E163 keeps 23 of its
26 frames), and the result would still be 63,063 against a 59,882 ceiling.

**So code motion is finished.** The zone's 2,494 free bytes have nothing left to
put in them: the bank path was the last wash-only code in the resident, and
deleting it beats moving it.

### What actually closes the last four kilobytes

Only two kinds of thing are left, and both are a decision, not a tuning:

| | worth | what it costs |
|---|---:|---|
| delete the bank path | 1,278 | the nine decoded effects fall back to the staged primitives |
| `AC_N` 42 -> 32 (212 bytes a frame) | 2,120 | ~15 % more pose decoding; the 48 -> 42 trade is already recorded above |
| `AC_N` 42 -> 28 | 2,968 | more of the same |
| the per-ability tables to `ffex` | ~246 | one more archive reader |
| `FX_SLIDE_MAX 0` | 176 | the camera rebuilds instead of sliding |

Banks out plus `AC_N` 42 -> 28 is 4,246 against a ~4,200 deficit, and nothing
smaller gets there. That is the shape of the choice: **the layer costs the nine
baked effects and a quarter of the pose cache**, or it waits for the battle to
need less RAM for another reason.

### Where the last four kilobytes are, and are not

    ceiling (measured)                 59,882 plays; under 60,378
    the whole layer, with MOD_FX       64,341
    still to find                      ~4,000

What is left to take them from, with what each is worth:

| | bytes | what it costs |
|---|---:|---|
| the zone's unused room (MOD_ZONE is set by another image) | 2,494 | nothing, but only wash-only code may go there |
| `fx_baked_draw` + `fx_pool_pack_poses` | 1,166 | the nine decoded banks stop drawing |
| shrinking the largest zone image below the next one | ~392 | that image's own work |

Everything else in the resident's top twenty is a `ModCtx` callback -- the
modules call `spread_go`, `ensure_scene`, `unit_card_battle`, `status_header`,
`weapon_amount` -- so it is resident by contract, not by accident.

And the layer cannot be shipped in pieces either, because the cycles decide
that: `FFT_COMBAT_FX` alone peaks `battle-fx` at **386,504** against 360,000,
and with `FFT_FX_KEEP` at **364,036**. The kept picture is what pays for the
dimming, and the index is what the kept picture was tuned against. 60,917 for a
combination that does not fit the frame is not a milestone.

### What was measured before, and still holds

The layer was still off here, and this is the measurement of the wall from the
far side -- kept because nothing else measures it. In TiEmu on a Titanium with
HW3Patch, Gariland entered by `fftbat(261)` from an installed core:

| program | heap at the battle | |
|---|---|---|
| **64,315** (`fx_play` stubbed) | block 53,952 present | **the battle plays** |
| **65,443** (MOD_FX, everything else in) | no 53 KB block | "need 103 KB, free 66 KB" |

`BATTLE_RAM_BYTES` is 102,784 on both sides. What differs is that the battle
unpacks into one AMS block and the scene allocation needs another, and a
thousand bytes of program decide whether the second one still exists. **Linking
is not the test**; this table is.

So the next piece is about 1,100 bytes and has to come out of what is left,
which is now only three lines (against 57,959 with no layer):

| | bytes |
|---|---:|
| `FFT_COMBAT_FX` -- dimming, focus, schedule | 2,036 |
| `FFT_FX_KEEP` -- the kept picture | 1,960 |
| `FFT_FX_BAKED` -- index, banks, programs | 3,450 |

- **`FFT_FX_KEEP`** cannot simply go: it is what pays for the dimming, and the
  three gates are at 336k, 355k and 358k of 360,000 with it.
  It could FOLLOW the shapes into the image -- it runs only during a wash, the
  same window -- but its state (`fx_keep_on`, `fx_keep_what`, `fx_keep_slice`,
  the slide's three) is resident statics bound to `W->bg`, and an image's
  statics do not survive a reinstall. Putting them in `Work` changes `MOD_SIG`.
- **`FFT_FX_BAKED`** is the bigger number, and part of it is the FFZ5 bank
  reader, which nine of the twelve effects still use and which is the route the
  index was meant to replace. The index and the program player are what make
  seventy-five effects a data change; a bank is 3.3 KB of archive apiece against
  a program's 1.2 KB packed.

Both are the user's call, not a tuning decision. The slide is 176 bytes, for
reference, and that is the scale of what is left to find by tidying.

## The layer was OFF in the shipped chapter, and the emulator was why (2026-11-30, superseded)

It was turned on, it links, and **it does not run**. 65,237 of the 65,514 AMS
allows is not the test that matters.

Measured in TiEmu on a Titanium with HW3Patch, the shipped groups installed and
`fftstory()` walked from a new game to Gariland:

    with    -DFFT_COMBAT_FX -DFFT_FX_KEEP -DFFT_FX_BAKED
            "Not enough RAM: need 103 KB, free 66 KB"
    without "Not enough RAM: need 103 KB, free 101 KB"

`BATTLE_RAM_BYTES` is 102,784 with the flags and without them, so the layer
costs **nothing** in what the battle asks for. What it costs is the PROGRAM:
58,993 -> 65,237. The battle unpacks into AMS's largest block, which the log
prints as 65,520, and the core then leaves no hole big enough for the ~53 KB
scene allocation -- heap block 137, present in the run without the layer and
absent in the run with it. The battle stops before it starts.

**And note the other half: without the layer it is already only 2 KB clear.**
This is a battle that needs room made for it, not a flag to flip. The flags are
commented in `campaign/Makefile` with this measurement beside them; turn them on
again once about 6 KB of cold code has left the resident. The per-function size
list in "What the layer costs" says where to look next: `draw_monster_ko` (600
instructions), `draw_hud` (596), `game_scenario` (553), `spread_go` (475),
`unit_card_battle` (409).

What did survive the run: `fftstory()` reaches Gariland, HW3Patch is detected,
the core and chapter install from the shipped groups, and `tilog` reports every
transition -- so the only thing between the effects and a real battle is those
six kilobytes.

**CATALOG turns it off at run time.** A new row, "Effects: decoded" /
"Effects: plain", toggles `SCENERY_NO_FX`, and `fx_baked_for` reads that bit
before it looks anything up: no bank is opened, `fxb_entry` stays clear, and
`fx_washes()` then sees only `FX_STAGES` -- which is exactly what a build
shipping no `ffex` does. The sword arts play their ordinary staged action off
the hold table.

`catalog-fx-test` holds it, in `make test`: with the bit set there is no entry,
no bank and no native primitive, the wash length comes back to the hold table's
33 ticks for Stasis Sword, and nothing is left borrowed from the pool.

### Two effects that are drawn and not stored (2026-11-30)

Holy (`0x00f`, `@2`) and Meteor (`0x02c`, `@3`) join Holy Explosion on the
native side of `ffex`: `fx_holy` and `fx_meteor` in `fx_play.inc`, no bank, no
pool block, **zero bytes of archive**. Both failed `effect-to-ti.md` §0b's
mechanical tests outright -- Holy stands 128 px above feet the camera reaches
82 above and keeps sixteen of its seventy-seven images; Meteor's own file
halves the view and pans 593 px into the sky -- and both are routines on the
PlayStation too (E015 is three mesh overlays, E047 one).

**What they look like was accepted before it was coded.** The review films
`x/fx-review/holy-procedural.gif` and `meteor-procedural.gif` showed it -- the
decoded effect in four greys over the real board with its one big blob replaced
by a drawn shape -- and **they were deleted 2026-12-01**, so this paragraph is
what is left of the decision. What ships draws that shape, and `ti-cycles`
films it frame by frame from the 68000 binary whenever it has to be seen again
(`.claude/skills/ti89-emulator/SKILL.md`). A wide white column with dark seams, and a white dome with a grey
shoulder and a black outline, dented for Meteor. The first version of these
primitives invented something else (a dither ladder washing the whole screen
white) and that was a regression, not a simplification: a flat wash has no edge
and no centre.

**What they cost is the frame, not the disc**, and no early version fit it:
451,944 and 739,536 cycles for the wash, 619,440 and 562,420 for the shape.
What brought them down, in order of how much it was worth:

- the blast's row loop written out INLINE: the four thousand bytes a flat wash
  writes for 14,000 cycles cost 100,000 through a per-row helper, which is
  86,000 of arguments, re-derived masks and four calls;
- the column's byte masks hoisted: its x range is the same on every row, and
  deriving them per row cost 123,000 cycles for a shaft 25 px wide;
- the three masks LOOKED UP instead of shifted (`fx_lmask`, `fx_rmask`,
  `fx_pix`): a variable shift is 6 cycles plus 2 a bit;
- wide rows in `u32`, aligned to an even byte and no further;
- the embers only while the cloud thins, and the column gone once the dome
  covers it.

...and then the shape itself was measured against the accepted film rather
than guessed: its dome is a wide FLAT ellipse covering about 70 % of the
screen, not a ball, which is both what the film shows and sixty rows instead
of a hundred. The grey shoulder is two masks a side and not three pixels
(42,000 cycles a frame), and Meteor's camera climbs to meet the rock and comes
back down with it (`fx_cam_rise`, the original's 593 px pan as 46 rows of
framing).

Final: **Holy 293,170** and **Meteor 339,096**, beside Lightning Stab's
342,416. `effect-to-ti.md` §11k carries the rules; `EFFECT_CHOICES.md` carries
the readings of the original they are drawn from.

**Flare is the one entry of the index that does not pass this gate**: 405,114
cycles. It predates both primitives and is a bank, not a routine.


### The kept picture and the cut-away, reconciled (2026-12-01)

`fx_keep_serve` decided its ban from `fx_tall()`, a per-frame question, so an
action whose cut-away began late composed the kept picture and then abandoned
it -- the churn this file already blamed for a PC/68000 divergence, and it was
still live. The ban now comes from `fx_cutaway_action()`, which asks the
ability and answers the same on every frame.

That is what makes Meteor possible at all. Its camera climbs to meet the rock
and comes back down with it, a moving camera makes the kept picture useless
(139,000 cycles a frame), and an action that takes a cut-away cannot keep its
picture anyway -- so the cut-away has to cover the WHOLE wash, which is also
what the original does: the map at 4.8 of 52.9 for 1.52 s.

    sans rien           416 960      ni image gardee ni cut-away
    cut-away partiel    379 414      la carte revient au dernier quart
    cut-away complet    300 034      <- retenu

Every other effect is unchanged: Night Sword 344,074, Stasis Sword 343,418,
Holy 316,624, Holy Explosion 334,914.


### `FX_POOL` lied for a week, and the nine banks drew nothing (2026-12-02)

The pool the exporter is told and the pool the engine owns are **one contract**,
and it broke silently. `fx_play.inc` went to `FXP_MAX 2` when the pose cache's
tail and the module zone stopped being lent -- the zone because the shapes now
RUN from it for the whole of a wash -- but `campaign/Makefile` kept saying

    FX_POOL := 4132,3000,6448,9510        # four blocks, 23,090 bytes

So `effect_export.py` fitted every bank to four blocks and wrote three or four
parts; `fx_baked_open` rejected all nine on `fxb_parts > FXP_MAX` and returned
with `fxb_frames = 0`. The banks shipped in the package, the archive paid for
them, and every ability fell back to its procedural primitive. **No build error,
no failing check**: eight of the nine effects this branch exists to restore were
simply not there.

Fixed both ways round:

- `FX_POOL := 9512,3000` and `FX_GAIN_POOL := 4756,1500` -- the companion block
  as the split left it (`COMPANION.md`) and `navbuf`. The **length of the list
  is the engine's block count**, so the exporter can no longer emit a part with
  nowhere to go.
- **And `navbuf`'s 3,000 had to be made true.** `nav_reserve` sizes that buffer
  from the loaded map, `MAP_N * 20` bytes, so the figure the exporter was quoted
  was simply Gariland's: Orbonne's 140 nodes give 2,800, Stasis Sword's second
  part is 2,841, and the bank stood down at `raw > cap` on that map alone --
  same build, same ability, drawn at Gariland and not at Orbonne (QA.md B10).
  `NAV_FLOOR` (`fft.c`) floors the buffer at the quoted size whenever
  `FFT_FX_BANKS` is compiled in, 200 bytes on a map smaller than Gariland's, and
  `make effect-pool-test` now refuses any bank a block cannot hold.
- `data/.fxpool` is a stamp holding both pool strings and a prerequisite of
  every bank rule. Before it, changing the pool rebuilt nothing: the banks were
  older than the Makefile only by accident.

What the nine cost once they fit (`--pool` on each export line):

| banque | images retenues | parts | archive |
|---|---|---|---|
| `ffe032` Haste | 28/28 (100 %) | 9 059 | 5 450 |
| `ffe165` Crush Punch | 21/21 (100 %) | 9 390 + 2 237 | 4 075 |
| `ffe166` Lightning Stab | 13/13 (100 %) | 7 716 | 3 653 |
| `ffe172` Dark Sword | 22/22 (100 %) | 6 607 | 3 108 |
| `ffe163` Stasis Sword | 22/26 (85 %) | 9 454 + 2 809 | 4 842 |
| `ffe164` Split Punch | 20/32 (62 %) | 8 939 + 2 958 | 5 201 |
| `ffe173` Night Sword | 18/32 (56 %) | 9 231 + 2 808 | 4 102 |
| `ffe017` Fire 2 (gain) | 16/38 (42 %) | 4 680 + 1 088 | 3 201 |
| `ffe031` Flare (gain) | 5/36 (14 %) | 4 118 + 1 230 | 2 003 |

35,635 bytes for the nine. **The retention loss is structural, not a bad cut**:
the pool went from 23,090 bytes to 12,512, and dropping a `--keep` layer buys
back almost nothing (Split Punch `--keep 0,1` is still 20/32 for 0.9 KB less;
Night Sword `--keep 0,1` is 20/32 instead of 18). `--scale 0.85` makes it worse
(9/32 and 10/32): the frames that survive are the ones that pack, and scaling
changes which ones those are. The only lever on retention is the pool, and the
pool is this size because the battle has to start at all.

Verified, capacity gate, thirteen actors, `--fx-banks --fx-baked --combat-fx`,
each bank unpacked and blitted (checksums differ from the procedural build:
Stasis Sword AFC4 against 08A7 without the bank):

    0x011 Fire 2         349 930   PASS
    0x020 Haste          365 198
    0x0a4 Dark Sword     378 796
    0x09d Crush Punch    398 066
    0x09b Stasis Sword   403 630
    0x09e Lightning Stab 417 384
    0x09c Split Punch    417 734
    0x0a5 Night Sword    419 922
    0x01f Flare          543 420   <- 1,5x le budget

**Flare is the outlier and it is not a rounding error.** This file already noted
it as "the one entry of the index that does not pass this gate" at 405,114 --
that reading was taken while its bank was being refused, so it measured the
fallback. Drawn for real, with five images out of thirty-six, it is 543,420 --
**557,072 in the configuration the package ships** (`--fx-image`, the shapes
running from MOD_FX). Night Sword, the next worst, is 420,882 there against the
418,810 accepted on 2026-12-01: a shipped budget question, not an accident.

`make packages` RC=0 (core 764,230 transport bytes, chapter 1 225,394,
1,584,895 planning bytes after reserve) and `make check` RC=0 (62 replays,
combat-fx 510, catalog-fx 5, fx-parade 28, actor cache 28, unit-blit 1362,
storage 696, no failure).


### The palette was read two colours late (2026-12-02)

`effect_rip.atlas` took the atlas's colours from offset 4 of the palette
section. They start at 0: `battle_effect_init_palette` hands
`battle_map_load_palette_data` the section's own pointer, and the second block
is at `EFFECT_FILE_PALETTE_SECOND_BLOCK_OFFSET` = 0x200. So every ripped sprite
was shifted by two palette entries, **and the two it lost are the darkest**.

The tell was there to read: index 0 is the transparent one, and at offset 0
there is exactly one zero in Stasis Sword's palette where at offset 4 there are
two.

What it cost, on the frames the nine banks actually ship (halo 12, core at the
65th percentile x 0.90, the rim by dilation):

| bank | pixels changed | what you see |
|---|---|---|
| E031 Flare | 8.03 % | the drop was a solid white block; it is a white core in a grey halo again |
| E017 Fire 2 | 1.73 % | a pixel or two of edge |
| E032 Haste | 1.66 % | a pixel or two of edge |
| E172 Dark Sword | 0.21 % | nothing visible |
| E163 Stasis Sword | 0.00 % | identical |

The four others are identical to the pixel. The sheet is
`games/fft/x/palette-review/palette-offset.png`, pinned with `ti-view
--decision` and approved; `EFFECT_CHOICES.md` carries the verdict.

The grey it gives back is what the visibility constraint asks for -- a shape
that reads instead of a blob -- and it is also cheaper: the nine banks go from
35,636 to **33,036 archive bytes**, three of them keep one frame more
(Fire 2 16 -> 17, Flare 5 -> 6, Split Punch 20 -> 21), and the core package
drops from 764,230 to 761,631 transport bytes.

At the gate, thirteen actors, in the configuration the package ships
(`--fx-banks --fx-baked --combat-fx --fx-image`), the two readings that have a
before:

    0x01f Flare        557 072  ->  489 024   (-12,2 %)
    0x0a5 Night Sword  420 882  ->  421 516   (+0,15 %)

Flare costs twelve per cent LESS with the right palette: the drop is a grey
halo round a smaller white core, so the blit writes fewer of the levels it
cannot skip. It is still 36 % over the 360,000 budget and 17 % over the 418,810
ceiling, and that remains its own open question -- the effect is 7,623 px at its
widest, twice what the budget buys.

First readings in that configuration, with no before to compare: Fire 2
404,764, Haste 394,342. Their pictures moved 1.7 per cent, so there is no reason
to read a palette effect into them.

**`effect_rip.py` is now a prerequisite of the nine export rules.** It was not,
so correcting the reader rebuilt nothing: the banks were older than the code
that makes them, and only `effect_export.py`, `effect_anim.py` and the pool
stamp forced a re-export.
