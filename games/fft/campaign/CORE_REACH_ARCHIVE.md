# Banded colours in the archive (2026-12-01, by columns since 2026-12-23)

## Stored by columns: a quarter less (2026-12-23)

The views ship as **RC/RD**: the same bands and the same depth, stored by columns. A scenery byte
repeats downwards, so LZSA1 finds longer matches. The layout is written in `tools/band_views.py`;
`view_columns.inc` turns the bytes back into rows, so the scene, `vbuf` and every reader are
unchanged. The sections below describe the by-rows RA/RB form it replaces.

34 views, nine maps, whole files, and one view's load (`unpack_view`, ti-cycles, Orbonne / Gariland,
mean of eight turns; the same turn checksums everywhere):

| variant | bytes | load, cycles |
|---|---:|---:|
| RA, by rows, 16-row bands | 390,770 | 1,354,821 / 1,337,002 |
| colours by byte columns | 343,860 | 1,548,318 / 1,588,825 |
| depth by byte columns | 338,985 | 1,590,560 / 1,586,041 |
| both, bytes, 16-row bands | 292,075 | 1,784,051 / 1,837,858 |
| both, bytes, 32-row bands | 283,597 | 1,724,376 / 1,786,200 |
| colours bytes, depth words, 32-row bands, loops unrolled | 295,081 | 1,501,057 / 1,558,957 |
| **shipped: the same, depth planes XORed too, loops not unrolled** | **291,710** | **1,577,549 / 1,635,658** |

- The depth goes through the scene's two planes, which the colours then fill: no RAM added. It is
  cut in two streams because one is larger than those planes on most maps.
- XORing planes 0 and 2 like the masks packs smaller and leaves one loop instead of two.
- One 32-row buffer of 2,816 bytes replaces the cache of two 16-row ones, same RAM (`FFT_BAND_SLOTS`
  is gone): the rings no longer read the view, so only a load and a large drop of rings decode a band.
- The battle's resident: 64,843 -> 64,751 bytes, margin 674 -> 766: the cache's code going paid for
  the turning code. (With the cache kept 544; with the loops unrolled too, 252.)
- `profile_reach.py`'s run: only the first frame and the turn change (+226k cycles each); the
  median and the count of frames over 360k are the same.

A follow-up to the R4 decision below: the colour planes are **cut into bands and
compressed**, and the engine decodes the band it needs into a small cache instead
of reading raw bytes in place. Measured on the four Gariland and the four Orbonne
views: **89,713 -> 54,405** and **86,478 -> 52,036 bytes, 69,750 saved**, for
a band cache of 2,816 bytes of RAM (two slots of 1,408 bytes, 16 rows of 44,
`fft.c` `FFT_BAND_SLOTS`; four slots, 5,120 bytes, until 2026-12-11, below) and a
frame cost measured below. `make check` passes its 62
replays with the same checksums and state hashes; `make packages` ships the core
at 726,128 and chapter 1 at 225,394 transport bytes (the core grows 814 bytes for
the cache).

## Why a band, and not the whole plane

The planes are raw precisely because three consumers reach into them at random:
`unpack_colours` copies the lot, `scene_rows(y,n)` restores an arbitrary span of
rows, and `ring_into_scene` reads three words of one row. A single compressed
stream serves none of the last two without a pristine 2*SC_PLANE copy in RAM --
16,160 bytes wanted against 9,606 free and a 9,600-byte largest block
([history/campaign/CORE_RAM_MARGIN.md](../history/campaign/CORE_RAM_MARGIN.md)), so it does not fit. A band is an
independent stream: a row costs one band decode, and the measured cost is a cache
question, not a throughput one.

A band holds the light AND the dark rows of the same lines, which resemble each
other, so 32-row bands pack to 38.9 % with ZX0 -- BETTER than the whole plane's
39.2 %.

## The format

`tools/band_views.py` rewrites an R4/R5 bank keeping its eight-byte header, so
`core_view_rows` still reads the sizes the same way:

    'R6','R7','RA','RB', u16 colours_raw, u16 mask, u16 depth,   -- the R4 header
    u16 packed, u16 band_rows, u16 off[bands+1],        -- the band index
    streams..., mask, depth (ZX0 for R6/R7, LZSA1 for RA/RB)

The tag carries BOTH the codec and the row width, because a build decodes one
codec and reads one stride: **R6/R7 = ZX0 narrow/wide, RA/RB = LZSA1
narrow/wide**, depth included since 2026-12-04 (x1.43 on a rotation's depth
decode for +6.3 KB on chapter 1; the former R8/R9, LZSA1 bands over a ZX0 depth,
and R6/R7 are refused by the LZSA1 engine and converted in place by `band_views.py`,
byte-identical to a fresh build). The generated banks stay out of git, so the build
converts an older tree by itself: views in `view_split.py`, actor frames and blades
in `tools/lzsa1_data.py` (`make packed`, a no-op once done). `packed` counts from `band_rows` to the mask, so the mask and the
depth are still found by walking the header without knowing how well the colours
compressed. `view_format.h` splits into `core_view_raw_rows` and
`core_view_banded_rows`; `core_view_rows` returns only what THIS build can read,
so a view packed by the other codec, or a raw one under a banded engine, is
rejected instead of decoded as noise. The conversion is idempotent and runs in
`view_split.py`, after the contour tail is attached (`band_views.py` carries it
across).

Ship with `FFT_BAND_LZSA1`, `FFT_BAND_SHIFT 4` (16-row bands) and
`FFT_BAND_SLOTS 2` (four until 2026-12-11: since the rings are drawn band by band,
below, a pass reads at most two bands, and the reach run of `tools/profile_reach.py`
-- scenario 61, 260 frames, ti-cycles -- measures 921,856 cycles opening the reach
against 921,868 with four slots, 55.69 M against 55.70 M in all, same state hash;
2,816 bytes back for the battle). `FFT_RAW_VIEWS` keeps the raw R4 control, and the width-mask
review keeps it too, since the banded format carries no mask. A build flag that
changes the format has to reach the module images as well (`FFT_MODULE_CFLAGS`):
the cold chapter binding validates the views from inside a module, so a banded
core and raw images refuse each other.

## What it costs, measured

ti-cycles, Gariland, identical screen checksums and state hashes throughout.
The codec and the geometry were chosen on this table (RAM = the band cache):

| variant | RAM | manual | rotations | reach | AI (9,500 frames) |
|---|---:|---:|---:|---:|---:|
| raw R4 | 0 | 27,520,248 | 53,680,344 | 94,369,046 | 2,344,138,342 |
| ZX0 32x2 | 5,120 | +3.25 % | +5.11 % | +8.54 % | +5.02 % |
| ZX0 16x2 | 2,560 | +3.27 % | +5.12 % | +8.08 % | +7.68 % |
| ZX0 16x4 | 5,120 | +3.29 % | +5.14 % | +7.05 % | +3.72 % |
| LZSA1 32x2 | 5,120 | +1.64 % | +2.59 % | +4.26 % | +2.71 % |
| LZSA1 16x2 | 2,560 | +1.68 % | +2.63 % | +3.99 % | +3.86 % |
| **LZSA1 16x4** | 5,120 | **+1.70 %** | **+2.65 %** | **+3.61 %** | **+2.17 %** |

LZSA1 costs half of ZX0's cycles for 597 more bytes a map. Four 16-row slots beat
two 32-row ones at the same RAM because a ring display walks far apart rows: the
same 5,120 bytes hold four places in the view instead of two. 32x4 would need
10,240 bytes and does not fit.

The ordinary frame is untouched: the `manual` peak is 325,260 cycles raw against
325,270 banded, both inside the 360k budget. The cost lands on the frames that
were already long:

| frame | raw | banded | |
|---|---:|---:|---|
| opening the reach | 1,999,170 | 3,645,254 | x1.82 |
| a rotation (F5/F1) | 5,176,096 | 5,676,802 | +9.7 % |
| the initial load | 1,618,914 | 2,079,060 | +28 % |

**The x2 is the worst case, not the rule.** Over the AI replay's 105 ring
displays, the ring zone averages 570,386 cycles raw and 931,954 banded (x1.63),
with a worst case of 1,431,596 against 2,898,626 (x2.02). The x2 is the full-map
reach, where every band is touched and the cache turns over; a short reach reuses
its bands.

Both numbers are already over one frame in the raw build: the reach appears all
at once, on the first rendered frame, because input feedback is mandatory work on
that frame ([../GAME_DESIGN.md](../GAME_DESIGN.md)) -- spreading the rings over
later frames is explicitly forbidden there, so this stall is the accepted shape of
the feature and banding makes it 1.6 to 2 times longer.

## Where the ring frame's decodes go, and why pre-warming is not the answer

A decode costs **38,800 cycles** (1,280 bytes at 30.3 c/o). Measured on the
`reach` opening, counting the decodes of that one frame against the cache size:

| slots | cache RAM | decodes | cycles | fits? |
|---:|---:|---:|---:|---|
| 4 | 5,120 | 28 | 1,149,614 | yes (shipping until 2026-12-11; now 2 x 1,408) |
| 6 | 7,680 | 15 | 610,872 | 1,926 bytes of margin left |
| 8 | 10,240 | 7 | 281,674 | no, over the 9,600 block |
| 13 | 16,640 | 0 | 0 | no |

**The view has 13 bands and the frame decodes 28 of them** (43 with a Move 7
reach): the ring loop walks `W->ring_i` in MAP order, so consecutive markers land
far apart on screen and the cache turns over 2.2 times. At 13 slots the frame
decodes NOTHING -- the thirteen bands were decoded once when the view loaded and
simply never get evicted.

So the decode cost is **re-decoding, not cold decoding**, and pre-warming the
cache while the turn menu is open is worth almost nothing: the menu frames do
leave ~150,000 cycles of headroom each (210k used of 360k, room for 3.8 decodes a
frame), but warming four bands only moves four of the twenty-eight decodes
earlier, **at most 155,000 cycles, 13 % of the decode cost and 4 % of the frame**.

The two levers were measured; the first one shipped.

**Screen order (delivered).** `ensure_scene` sorts the markers before drawing
them: one pass computes each reach tile's band into `W->ring_band` (256 bytes of
`Work`), then the loop runs band by band. A band is then decoded once, and a
marker that straddles a border finds both halves in the cache, since four slots
hold far more than the two a pass is ever reading. **28 decodes -> 8** on the
reach opening -- 8, not 13, because that reach spans eight of the thirteen bands
-- so 1,149,614 cycles of decoding become 322,768, for a sort pass that costs
126,412.

That pass also made the per-row `band_get` worth hoisting: a marker is twelve
rows and reads one band, two when it straddles a border, so `ring_into_scene`
now asks the cache once or twice instead of twelve times.

| ring frame (Move 4, scenario 61, frame 20) | whole frame | ring zone |
|---|---:|---:|
| raw R4 | 1,999,170 | 1,545,068 |
| banded, map order | 3,645,254 (x1.82) | 3,191,144 |
| + screen order | 3,162,570 (x1.58) | 2,708,480 |
| + `band_get` hoisted out of the row loop | **2,802,204 (x1.40)** | 2,348,114 |

`make check` returns the same 62 checksums and state hashes as the map-order
build, so nothing the checks cover moved; `make packages` ships the core at
726,290 transport bytes (+162) and chapter 1 unchanged at 225,394.

**Six slots instead of four** (+2,560 bytes) was the other lever: -538,742
cycles, no behaviour change, but only 1,926 bytes of free RAM left. Not taken --
the ordering gives more for 256 bytes. Eight slots never fitted anyway: 10,240
bytes is over the 9,600-byte largest block
([history/campaign/CORE_RAM_MARGIN.md](../history/campaign/CORE_RAM_MARGIN.md)), and with the markers sorted the
cache is no longer what limits the frame.

## Clipping the rings to the 160x100 window (measured, 2026-12-02)

The rings live in the 320x202 scene buffer, not on screen, so the obvious saving
is to compose only what the camera frames. Measured on the reach opening with a
**real Move 7** (every unit given Move+3 before its stats are derived, so the
reach really is three tiles wider), instrumenting the sort pass:

| | Move 4 | Move 7 |
|---|---:|---:|
| markers composed | 45 | 80 |
| entirely outside the 160x100 window | 1 | 6 (1 across, 5 down) |
| bands the visible markers touch | 8 | 8 |

So clipping removes **6 markers of 80, 7.5 %** of the ring zone -- about 268,000
cycles of 3,569,634 -- and **not one decode**: the eight bands the frame decodes
are all touched by markers that are on screen anyway.

The isometric projection is why the window is not the constraint it looks like.
A reach step is 24 pixels wide but only 12 across and 6 down, and the camera
frames the acting unit, so even a Move 7 diamond stays almost entirely inside
160x100. And the saving is a one-off against a recurring cost: composed rings
survive while the camera stands still, so clipping to the window means composing
them again on every cursor scroll. Not taken.

**Growing `Work` forces a module rebuild.** `MOD_SIG` is derived from
`sizeof(Work)`, so the 256 bytes of `ring_band` make every previously built
module image refuse the core. The symptom is not a message: the battle simply
never starts -- three `malloc` calls instead of nine and not one measured frame.
Rebuild `CORE_BANKS` (what `make check` does) before measuring anything.

## Only the bands a marker fell in (measured, 2026-12-02)

Decomposing the ring zone of a Move 4 opening (2,352,064 cycles) with temporary
bench zones gave:

| part | cycles | share |
|---|---:|---:|
| `ring_into_scene` (45 calls, avg 38,044) | 1,711,994 | 72.8 % |
| `bg_patch` of the union | 148,420 | 6.3 % |
| sort pass over the markers | 126,412 | 5.4 % |
| second `ring_marker` pass (avg 2,263) | 101,840 | 4.3 % |
| the rest | 263,398 | 11.2 % |

The rest was the band loop: it walked the 256 tiles once **per band**, 13 bands
including the five no marker ever falls in, with `W->ring_i` -- a `Work` field,
so a memory read and write per iteration -- as its counter. Recording the bands
during the sort pass (`band_used |= 1 << (by >> BAND_SHIFT)`), skipping the
empty ones and counting in a local brought the zone to **2,225,930: -122,184,
-5.2 %**, for no RAM at all. Screen checksum `2A81` and the 62 state hashes are
unchanged; `make packages` gives core 726,800 and chapter 1 225,394.

`ring_into_scene` is the remaining three quarters and is not touched here.

**Superseded** by *Not reading the view at all* below: once the ring pass
stopped reading the view there was no band cache left to order, and the sort,
the band loop and `W->ring_band` were all removed.

## Rewriting `ring_into_scene` (measured, 2026-12-02)

`ring_into_scene` is 72.8 % of the ring zone above. It walks a marker's twelve
rows and, in each, three 16-bit words of the scene. Reading the compiled 68000
showed where the time went, and it was not the blending: the loop rebuilt its
own addresses. Per row it reloaded `scene_l`, `sc_bytes`, `sc_plane` and
recomputed the three `vplane` multiples the four depth planes are reached
through; per word it reloaded `st.over`, re-derived `sc_bytes / 2` for a bound
that cannot change inside a marker, and rebuilt `dt + b` and `scene_l + oo`
from the frame.

Each change measured on its own, on the same reach opening:

| | zone 10 | delta |
|---|---:|---:|
| before | 2,225,930 | |
| the `c == 0` word written without reading the view | 2,215,530 | -10,400 |
| `sc_bytes / 2` and `st.over` hoisted | 2,176,554 | -38,976 |
| the three `vplane` multiples hoisted | 2,118,822 | -57,732 |
| `scene_l` and `sc_plane` hoisted | 2,104,686 | -14,136 |
| the bound folded into the row's mask words | 2,070,132 | -34,554 |
| the depth bytes walked by a pointer | 2,055,732 | -14,400 |
| the word's place in the depth span walked | 2,031,876 | -23,856 |
| the scene word walked by a pointer | **2,022,140** | -9,736 |

**-203,790 cycles, -9.2 %**, no RAM, screen checksum `2A81` and the 62 state
hashes unchanged, `make packages` core 726,800 -> 726,841 bytes.

**What made it slower, and why it is worth recording.** Four rewrites of the
same loop lost against the compiler, every one of them an "obvious" win:

- **`for (k = 0; k < 3; k++)` is load-bearing.** Replacing it with `k0`/`k1`
  bounds computed once per marker -- strictly less work -- cost **+177,000**
  cycles. With a constant trip count GCC 4.1 indexes everything off one
  induction register; with a variable start it keeps the two bounds live and
  rebuilds the bases. The bound belongs in the data (mask the row's words), not
  in the loop.
- **One induction variable too many undoes the gains.** Carrying `vl`/`vd` for
  the view beside the five other walking values cost +84,000; interleaving the
  mask and colour words behind one more pointer cost +220,000. The 68000 has
  fifteen registers and -Os spills what does not fit.
- **Loading the view's band lazily saved nothing.** 458 of the 1,020 words
  written are occluded, and they fall in every band the pass decodes, so the
  decode happens anyway and the test costs +50,000.

The rule that came out of it: hoist what is *read* again (globals, derived
constants), not what is *walked*. A measurement per change, kept or dropped on
its own number.

## Correction: the band order does change two screens (2026-12-02)

[The band-ordered traversal](#only-the-bands-a-marker-fell-in-measured-2026-12-02)
was recorded as producing the same picture as the map-ordered one. It does not.
Two of the 62 replays differ, and have differed in `main` since that commit:

| case | map order | band order |
|---|---|---|
| `reach` (260 frames) | 2A81 | 2A81 |
| `reach-settings` (200) | 9D62 | 9D62 |
| `reach-menu` (44) | C744 | C744 |
| **`reach-contour` (70)** | **BBB7** | **E5CE** |
| **`wide` (90)** | **9694** | **51A2** |

Isolated by building `main` unchanged with the band loop forced back to map
order (`ring_band[i] = 0` for every drawn tile, `band_used = 1`), banded R8
views on both sides: only the order moved, and `reach-contour` went back to
`BBB7`. The raw-R4 control (`FFT_RAW_VIEWS`, modules rebuilt with the same
flag) gives `BBB7` too, because `FFT_RAW_VIEWS` also compiles the band loop
out -- which is what made the view format look like the culprit at first.

**Why order matters at all.** A marker is 24 pixels wide for a 12-pixel tile
step, so neighbours overlap by half. Where the second marker's pixels are
occluded, `ring_into_scene` writes the *view* back over them -- over the first
marker's ring if it drew there. Whoever draws last wins, so the traversal order
decides. With full rings the two orders agree everywhere measured; in contour
style each marker is a partial edge, and the overlaps stop cancelling out.

**How big.** Eight pixels of 16,000 on the contour screen, in two spots, none
of them a missing or misplaced ring: `x=130..133,y=40..41` and `x=73..75,y=88`.
Side by side the two frames are indistinguishable. The band order is kept: it
is worth 827,000 cycles on the reach opening, against eight pixels on one
optional style.

**The process failure is the part worth keeping.** Both that commit and the
later `perf(fft): key the terrain graph on its inputs` claimed "checksums
identical", and both compared their run to a `make check` log taken before an
unrelated change had landed. `make check` cannot catch this: it asserts PC ==
TI, not PC == yesterday. **Compare against a log from the commit you are
building on, and diff all 62 lines**, not the last one that happens to be on
disk.

## Not reading the view at all (measured, 2026-12-02)

The three sections above all shave the ring pass. This one removes most of what
was left, and it removes the band order with it.

`ring_into_scene` wrote the ring's pixels, and for the pixels the scenery stands
in front of it wrote **the view's own colours** back over them. That write is
what made the pass read the view: `ol`/`od` per row, hence `band_get`, hence the
eight band decodes that are 30 % of the zone.

But the scene buffer **already holds those colours**. `scene_rows` restores the
view's rows before the rings are drawn, so the occluded pixels are already
right: the pass can simply leave them alone.

```c
u16 mv = (u16)(mw & ~c);                 // the ring's pixels, minus the hidden ones
u16 v  = (u16)(l3[k] & mv);
WR16(q, 0, (u16)((RD16(q, 0) & ~mv) | v));
WR16(q + splane, 0, (u16)((RD16(q + splane, 0) & ~mv) | v));
```

With the view unread, the band cache is untouched by the ring pass, so the band
order has nothing left to buy: the sort pass, the second `ring_marker` per reach
tile, the per-band map scan and the 256 bytes of `W->ring_band` all go, and the
markers are drawn in map order again.

| reach opening (scenario 61, frame 20) | whole frame | ring zone |
|---|---:|---:|
| band order, view restored | 2,479,248 | 2,022,140 |
| map order, view never read | **1,747,364** | **1,290,240** |

**-731,884 cycles, -29.5 % of the stall frame** (~207 ms -> ~146 ms at 12 MHz),
and 256 bytes of `Work` back. What it is made of: 389,228 of band decodes that
no longer happen, 126,412 of sort pass, 101,840 of second `ring_marker`, the
rest the per-word view reads and the band bookkeeping.

**What changes on screen.** The same eight pixels of the section above, and
nothing else. Where two contour markers overlap and the second one's pixels are
occluded, the first one's ring now survives instead of being painted over with
scenery -- which is exactly what map order did before the band order landed, so
`reach-contour` goes back to `BBB7`:

| | before | after |
|---|---|---|
| `reach` (260 frames) | 2A81 | 2A81 |
| `reach-settings` (200) | 9D62 | 9D62 |
| **`reach-contour`** (70) | E5CE | **BBB7** |
| `reach-menu` (44) | C744 | C744 |
| `wide` (90) | A640 | A640 |

Diffed pixel by pixel on the rendered frames: 8 of 30,720, at `x=130..133,y=40..41`
and `x=73..75,y=88..89`. Side by side at 6x the two frames are indistinguishable.

The `FFT_EDGE_WIDTH_REVIEW` tint of the restored view pixels went with the
restore; it only ever recoloured pixels that are no longer written.

**The rule.** The cheapest read is the one that is not done. Before writing a
value back into a buffer, ask whether the buffer already holds it -- and if it
does, mask those bits out of the write instead of sourcing them. Here it also
deleted a cache, a sort and a second pass that existed only to make that read
cheap.

## Composing the rings over several frames (measured, 2026-12-02)

Cutting the pass by 36 % still left one frame of 1,747,364 cycles: five times
the 360,000 budget, 146 ms with the picture standing still. The remaining work
is irreducible -- 45 markers at ~23,000 cycles each -- so the answer is not to
make it smaller but to stop doing it all at once.

**Why it can be spread at all.** The rings are composed into `scene_l`/`scene_d`,
which is off screen. The screen is served by `screen_scene` from `W->bg`, the
screen's own copy, and `W->bg` only learns about the rings when `bg_patch` runs.
So the composition can stop on the budget and go on next frame without anything
showing: the rings still appear **all at once**, on the frame the patch runs,
which is what GAME_DESIGN.md requires ("old ranges disappear in this render,
never row-by-row over later frames"). The game keeps animating meanwhile.

The machinery was already there and had been short-circuited: `W->ring_i` is the
resume index and `W->left` the frame's budget. What the pass needed was

- the union to survive between frames (`W->ring_x0`/`ring_x1`, 4 bytes), since
  it was a local;
- the `memset` of `ring_bits` and the union's reset done only when the pass
  starts (`W->ring_i == 0`);
- a floor of `RING_MIN` markers a frame so the pass cannot drag, **except on the
  opening frame**, which already carries the reach being computed;
- `bg_patch` on its own frame when the budget cannot hold it as well
  (`W->ring_patch`, `PATCH_K 150` -- the union measured at 148,420);
- and a guard: spreading only while `bg_usable()`, because without the screen's
  copy `screen_scene` draws the scene itself and would show the rings half
  composed. Then the pass runs to the end in one frame, as it used to.

| reach opening (scenario 61) | worst frame | frames | ring zone |
|---|---:|---:|---:|
| before the view read went | 2,479,248 | 1 | 2,022,140 |
| view read gone, one frame | 1,747,364 | 1 | 1,290,240 |
| **spread** | **536,116** | 10 | 1,296,336 |

**-78 % on the worst frame**, for 2,400 cycles of bookkeeping over the whole
pass and five bytes of `Work`. The frames in between are 341,000 to 365,000:
`max zone 10 = 151,692`, so the ring work itself now fits the budget every time.

**What is left in the 536,116 is not the rings.** `max zone 1 update = 241,482
at call 20`: the Move reach being computed. That flood fill is two thirds of the
frame and is the next thing to spread, not another ring optimisation.

The ring frame used to set `frame_stall`, which takes a frame out of the budget
metric entirely; that marking is gone, so what the reach opening costs is now
visible in the numbers instead of being excused by them.

The five reach scenarios render the identical final screen, spread or not.

## What the reach opening is really made of (measured, 2026-12-02)

With the rings spread, `max zone 1 update = 241,482 at call 20` was two thirds
of what the opening frame still spent. Temporary bench zones inside
`compute_reach` and around `spread_start`/`spread_go` broke it down:

| part | cycles |
|---|---:|
| `movement_ready` + `mod_call(MOD_MOVEMENT, 255)` | 51,134 |
| the spread itself, `core_nav_step(0xFFFF)` | 90,134 |
| `spread_start` (the blocked cells, `core_nav_begin`) | 4,704 |
| the unit and tree exclusions, in the module's op 8 | 37,080 |
| **total `compute_reach`** | **183,052** |

Two things came out of it.

**`edges()` was never called.** `movement_poll` already builds the step graph
four tiles a frame while the turn menu is open, so by the time Move is picked
the graph is cached and `movement_cached()` returns at once. The 51,134 is the
three `mod_call`s into MOD_MOVEMENT, not the graph.

**`REACH_K` was 90 for something that costs 183.** The budget was charging half
the truth, so `W->left` stayed positive on the opening frame and the ring pass
composed markers there instead of deferring. Set to the measured 183, the pass
backs off and the frame drops **536,116 -> 487,808**.

**The exclusions were reading `W` on all 256 tiles.** `W->move_kind` and
`W->hw[i]` were fetched through the `Work` pointer every iteration, `map_tiles`
indexed from the frame, and `UNIT_CELL` computed three times per unit. Walking
pointers, with `move_kind` tested once outside the loop: **37,080 -> 29,868**,
and the frame **487,808 -> 480,402**.

**Where the floor is.** An ordinary frame of this scene costs 204,000 to render.
With `compute_reach` at 175,840 the opening frame cannot go below ~438,000
whatever is done to the rings -- and the rings now contribute almost nothing to
it.

**What breaks that floor** is spreading the spread itself, and the section below
does it. It is a change of contract, not a local optimisation, so it starts with
the audit the contract needs.

# Spreading the Move spread (measured, 2026-12-02)

`spread_go(n)` already takes a tile count -- the AI drives it that way over
several frames (`spread_go(AI_SPREAD)`). The reason Move did not was that
`st.reach` would be **incomplete for a few frames**, and a partial reach means
wrong rings and moves allowed that should not be.

**The audit says who would see it.** Every runtime read of `st.reach`, tests
excluded:

| reader | where | sees a partial reach |
|---|---|---|
| the ring composition loop | `fft.c` `ensure_scene` | yes |
| the contour edge bits of a marker | `fft.c` `ring_marker` | yes |
| the reach bit scan | `fft.c` `ring_marker` | yes |
| `make_path_cell` -> `core_nav_path` | `path_menu.inc` | yes |
| the destination confirm | `fft.c`, the cursor's `[2nd]` | yes |
| `pickable()` / `target_ok` | `target_pick.inc` | yes |
| the AI mask `W->ai_m` | `fft.c` `ai_move` | no (not the player's turn) |
| the aim confirm and the HUD forecast | `fft.c` | no (aiming modes) |

The three that matter are **all in one place each**: the first three are inside
`ensure_scene`, which one `if (W->reach_wait) return;` covers, and the last three
are inside the single `input_pressed(K_A | K_ENTER)` block of the cursor --
`pickable()` is called there and nowhere else, **on input, not every frame**,
which is what makes the whole thing work.

**So the contract is: spread opportunistically, finish on demand.** The rings
wait; a reader forces the spread to its end in its own frame. The worst case is
one frame at the old cost, and only when the player is faster than the spread.
Leaving M_TARGET drops the pending spread: `W->from_who` is already 0 while it
runs, so whatever reads `st.reach` next rebuilds it from scratch.

**Only the player's Move opening takes this path.** The scenario setup, the
auto-battle screens, the AI's own Move and the nested `compute_reach` inside
`make_path_cell` all still call `compute_reach`, which is now `begin` plus a
loop of `step`, and pay it at once.

**What a slice costs, measured.** `reach_open`'s preparation -- the module
installed into the execution zone, the graph made ready, the frontier seeded --
is **60,420**, and cannot be cut: it is one `movement_ready` and one
`spread_start`. The spread itself is ~2,580 cycles a tile, so a slice of 8 tiles
is ~21,000; the Gariland opening takes **five slices**, and the last one also
pays the unit and tree exclusions (29,868), which is why it is charged
`REACH_END_K` and not `REACH_STEP_K`.

**Three details decided the result, and each was worth more than the split.**

*The preparation does not go on the frame that opens Move.* That frame closes
the turn menu and redraws the whole scene; it costs ~303,000 on its own.
`reach_open` only arms the spread (`W->reach_wait = who + 1`, `W->reach_go = 0`)
and the preparation runs on the next frame, a still one. **363,552 -> 336,232**.

*The frame that empties the frontier does not also start the rings.* It already
pays the exclusions, and a ring marker costs as much again. `W->reach_go = 2`
marks the spread done without clearing `W->reach_wait`, so `ensure_scene` still
returns that frame and the rings begin on the next. **375,976 -> 234,874**.

*The ring pass stops while a marker can still be paid for.* The budget test
`W->left < 0` is made **before** composing, so it overshoots by a whole marker,
~30,000 -- which is exactly how much the first ring frame was over. Testing
`W->left < RING_K` instead: **369,962 -> 326,876** on that frame, for one extra
frame of composition.

**The result.** Measured on `check_native` at Gariland, the reach opening
(`--arg 61`, `range.keys`), worst frame of the opening window:

| step | worst frame |
|---|---:|
| start | 2,479,248 |
| the view no longer read | 1,747,364 |
| the ring composition spread | 536,116 |
| `REACH_K` made honest, the exclusion loops | 480,402 |
| **the spread spread** | **336,300** |

**-86.4 % overall**, ~207 ms down to ~28 ms, and **the reach opening no longer
has a single frame over 360k**: the two it still had (480,402 and 364,754) are
gone from the run's over-budget list, and the frames that remain over it
(900,016 at f130, 392,824 at f45, and three around 365,000) are other scenes,
unchanged to within the noise. The screen checksum is identical at every step:
**2A81**.

# Reach colours in the archive (2026-11-12)

This follows [bounded grayscale](../history/campaign/CORE_RAM_MARGIN.md). The production battle now
restores reach rows directly from immutable archive colours. Native Work drops
8,182 bytes and resident input drops456: **8,638 bytes saved together**.
The16KiB free-RAM gate remains open. Evidence lives in
`x/archive-reach-colours/verification.json` and its adjacent logs.

## Storage and ownership

R4 retains the eight-byte ragged-view header: magic `R4`, big-endian u16 colour
length, optional width-mask length, unpacked ragged-depth length. It stores two
raw320-pixel colour planes (40 bytes/row), an optional raw one-plane width mask,
then the existing ZX0 depth stream. Depth, cover, scene dimensions, art and
coordinate convention are unchanged. Cold byte-wise validation checks lengths,
row capacity and the fixed20,480-byte depth envelope.

`view_split.py` converts existing R2/R3 losslessly and idempotently, preserving
the compressed depth and rebasing the contour tail. The eight current views
retain every colour/depth byte. Their local bank sizes grow80,043 bytes including
alignment; shipping still strips the common contour tail into `ffcu`.
There is one physical colour payload per shared view, without a second compressed
copy. Exact chapter-wide resource pooling remains mandatory.

The core spec declares `view_format: R4`, changing its manifest key. Build and
install matching core/chapter groups; a content-only build cannot reuse an old
core. Packaging resolves aliases before rejecting non-R4 views. FSV4/3202 saves
and configuration are outside both groups and unchanged. R2/R3 decoding survives
only in the explicitly selected historical PC control. Optional width-mask
handling is retained for isolated review fixtures; production remains1px.

## Runtime and budgets

`ring_into_scene` reads the original colours of `scene_rot` from the archive;
`scene_rows` copies any changed span back without a128-row pool. Rotation keeps
its required full-resolution scratch, removes the unused half-resolution buffer
in the native low-poly configuration, and stores clamped sort keys and buckets
as bytes. Legacy/configuration/texture experiments retain their half buffer.

The stable counting sort accepts256 nodes: cumulative positions wrap only after
the final slot. If a sole bucket has256 nodes, its histogram wraps to0 and its
start is correctly0; forward placements still visit0..255 exactly once. Other
bucket populations fit bytes. Do not consume the final bucket values as counts.

| Native production quantity | Before | Current |
|---|---:|---:|
| Work |37464|29282|
| Scene colours + Work allocation |53624|45442|
| Seven requested game blocks |106596|98414|
| True TTPack input, including length word |57731|57275|
| Input headroom below64936 |7205|7661|

ABI87/ModCtx352/signature61867 replaces ABI86. Zone8698, Unit112, State2224,
48 actor frames, depth20480, navigation5120 and companion3072 remain. There are
28 images in three banks63768/61648/57504 bytes; the companion image is390.
Production groups built privately in `x/archive-reach-colours/release/` occupy
405033 core +291731 chapter =696764 transport bytes (core stored bytes404445).
Core key: `df78af11aa63c652776de37962b10015`. Never distribute `source.89g`.
Historical packages, saves, captures and the user's emulator profile are preserved.

Archive cost is a RAM/performance trade. A deliberately conservative extension
of the old roughly1.03MB Chapter I estimate adds all raw colours for13 maps,
without crediting their former compressed bytes:13*4*202*40*2 =840320 bytes,
roughly1.87MB total. This is below the2,163,895-byte chapter planning allowance
(2700000 -131072 reserve -405033 core). It is **an estimate**, without optional
width masks, not an assembled/full-chapter Flash certification. No109-map census
or source artwork re-extraction was repeated.

## Validation and approved pixel correction

PC and ASan/UBSan come first. `make archive-reach-check` compares production
with the historical algorithm using a202-row pool, sufficient for the entire
scene. Each selected Orbonne/Gariland and synthetic-mask profile checks64 full
scene plus64 LCD hashes through dense/sparse/global reach, both styles and
width modes, cancel, forced reload and depth immutability. All384 per-phase
comparisons agree. The one selected68000 carrier matches all128 hashes of the
mask profile and5586 checks/hash74B2ABF3. Header boundaries and5 distributions
at1/255/256 sort nodes are included (5105 sort checks).

The old128-row control could overflow, then sample already-painted ring pixels.
A whole-run aggregate hash hid paired differences; independent per-phase hashes
exposed them. The real Gariland review changes exactly two visible pixels in a
dense global range, at x38..39/y88. The user approved the before/after image with
`cest bon`; `review/decision.json` records its scope and image hash. This is an
approved overflow correction, not a claim that every old marker pixel is retained.
The independent ring compositor passes168 exact full-scene checks with both
storage layouts. Base scenery is unchanged.

Other affected checks:

- A complete ordinary Sweegy fight agrees PC/sanitizers and the previous trace:
  14697 frames,43 actions,16 monster actions,129 moves,40 HP changes, victory,
  382 checks/hash453E560F and identical FSV4 save. This caught and fixed a loader
  loop reusing the returned terrain-section offset; the final reader keeps it.
- 256-node native/PC/sanitizer fixture:3185 checks/hashAD6C1C88. Byte buckets and
  node255 are exercised explicitly.
- All28 native image bindings pass356 checks; a real ABI86 export is rejected
  before execution. Fresh normalized packages pass42 host +819 C checks on
  PC/sanitizers (94924924). Cleanse rendering passes192 checks/8357FD26.
- 13-actor native rotation ordinary peak335008/average247699 cycles; equipment
  peak355298/average145828. Screen checksums ECF7/AA26 remain. Cold rotation peak
 4962432 is separate; these zones exclude presentation as in the baseline.
- One16160-byte Gariland colour transfer takes97244 datasheet cycles instead of
 914868 for ZX0, with identical output. This is a transfer microbenchmark, not
  whole-frame or loading latency. No full combat-family/native sweep was repeated.

## Installed Titanium control and remaining gate

**Verified in a private Titanium TiEmu session:** matching installed diagnostic
core/chapter manifests, archived banks and an FSV4 route fixture resume Gariland
through the real `fftstory(2)` supervisor. Keyboard, grayscale and quit/return
work. RAM/logs were the primary evidence; one progress screenshot was captured.
The private container/Xvfb were then stopped; the gallery remains available.

At `runtime ready`: **14058 free, largest block13042**. Diagnostic resident heap
is57860 bytes; its production counterpart is estimated57277, and the log
variable occupies530. Merely removing these diagnostic costs predicts15171
free, still below16384; that is an estimate, not a production measurement.
The older9606-byte result used a direct caller and a different installed set:
do not subtract those two readings to infer a like-for-like gain.

Supervisor free heap is185236 before the call and185096 after return (delta-140),
with largest block65520 restored. Seven game blocks are released; the remaining
140-byte AMS/runtime change is recorded, not silently normalized. No repeated
entry/leak or worst-flow peak certification is claimed by this one run.

Follow-up user decision (2026-11-12): a bounded audit selected no simple extra
roughly2KiB saving; defer further difficult RAM refactoring and proceed.
[Archive planning](../history/campaign/CHAPTER1_ARCHIVE_PLAN.md) now provides a reproducible host-only
projection. The16KiB target and production installed peak/contiguous/reentry
certification remain open. Next is the installed chapter route, PC-first.
Preserve actor/cache/scene allocation gains; do not reopen a generic combat queue.
