# One TI routine for FFT's ring stacks (prototype, measured)

P5 of the rip-tooling review (2026-12-22). Effects are frozen until the end of
Chapter I, so **nothing here is wired into the game**: no bank, no index entry, no
budget moved. This measures whether one parametrised routine can stand for the
31 effect overlays that run `update_ring_stack_mesh_state`.

## What the disc says

The routine's machine code is the same in all 31 overlays (fft_decomp,
`effect_eNNN_update_ring_stack_mesh_state.c`: identical once the names are
stripped). What differs is the 196-byte geometry entry the timeline hands it, the
overlay's brightness table and the curve rows it reads. `effect_anim.mesh_actors`
finds the entries; 29 effects reach a ring stack from their timeline (E134 and
E242 carry the routine and never call it). For 21 the ring stack is their only
overlay renderer; 8 also run a ring mesh, a polar mesh, a 4x4 grid or a summon
mesh. All of them also draw their own sprites from the data sections, which this
routine does not replace.

## The routine

`ringstack.c`, portable C plus one inline-asm loop (the edge walk), PC = TI:

- the lattice transcribed (five curve lerps, nine rows of eight points, the spin
  and radius drift kept between frames) and the battle camera folded into the
  trigonometry: at the isometric yaw, x - z and x + z of a ring point are r times
  the cos and sin of (angle + 45 degrees), so a row is eight `muls`;
- consecutive bands that take the same grey are one shape: the two end rims'
  octagons and the chains through each rim's leftmost and rightmost points, then
  one span a row. A band whose rims nest (an annulus seen from above) is drawn
  quad by quad so its hole stays open;
- four greys, additive light: a band lightens what is under it to its grey
  (min darkness), so nothing is sorted. Its grey is the brighter row's
  brightness x the colour curve x the texture window's mean light (`gain`, read
  offline from the effect's atlas). No texture, no Gouraud.

## Measured

`make test` (PC): every lattice point of every frame of six effects (68,832
points) within 0.56 px of `effect_mesh.RingStack` through effect_anim's camera
x 0.55. TI = PC: the screen checksums of `make bench` under `ti-cycles` equal the
PC build's for the five frames compared.

`make bench` (`ti-cycles`, datasheet cycles, the ring stack alone over a grey
board, anchor at 80,70), per 30 fps frame of the effect:

| effect | frames | worst | mean | |
|---|---:|---:|---:|---|
| E167 Holy Explosion | 68 | 151,332 | 58,947 | one white column, 16 px wide |
| E041 Reflect | 49 | 78,272 | 27,984 | the violet cone |
| E005 Raise | 78 | 66,918 | 59,642 | two columns, dim texture |
| E248 Blade Beam | 140 | 308,772 | 88,902 | six actors |
| E229 Tornado | 138 | 66,956 | 54,286 | three actors, mostly too dim to draw |
| E257 Finish Touch | 182 | 581,140 | 265,928 | rings ±257 px: full-screen fills |

Where E167's frame goes (per drawn frame, `-DRS_BENCH` zones): lattice 18k, rims
and greys 13k, edges 35k, spans 28k, row setup 5k.

Bytes:

- the routine: 2,986 bytes of code, 1,042 of tables (sine, reciprocals,
  masks), 696 of work RAM;
- the data, all 29 effects: **9,879 bytes** (`make sizes`: 67 bytes an actor
  plus each curve row it reads, cut to its window), 102 to 1,049 an effect.

## What it does not do yet

- The column is a flat white shape where the original is a textured, striped
  translucent beam; the grey thresholds (77/38/15 of 128) are a first guess.
- Its cost is not yet the budget's: a new effect is authored against ~310,000
  for the whole battle frame, and Holy Explosion alone takes 151k here. The span
  and rim loops are still C (FFT's hot loops go to asm); the wide effects need
  the bloom clamp `fx_play.inc` already applies to Holy and Meteor.
- The battle camera's other yaws, the anchor (`placement_flags`) on a real unit,
  and the rest of each effect (its sprites) are not drawn.

## Files

`pack.py` (the disc to `x/rs_data.h`, the reference lattice `x/rs_ref.h`, and
`--sizes`), `ringstack.c/.h`, `sintab.h` and `recip.h` (math only),
`test.c` (PC), `bench.c` (TI under ti-cycles), `sheet.py` (PS1 decode above,
TI frame below). `x/` holds what is read from the disc and is never committed.
