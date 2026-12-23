# Chapter I as one pack: the measured inventory (2026-11-25)

**It fits.** Chapter I's whole content, measured from the local disc through the
production codecs, plus today's core, comes to **1,981,372 archive bytes against a
2,424,754 budget**: 443,382 bytes of margin after the 131,072 reserve, on an empty
Titanium. **Section 7 ripped it** on 2026-11-26 and the figure barely moved:
1,982,457 and 442,297 of margin, with the missing portraits now counted.

Two corrections since the first pass, both enlarging the total:

- **Fovoham Plains (072) ships.** It is one world location with two source
  terrains -- the story battle is fought on the Windmill Shed (103), its random
  fights on the open plain (072, WLDCORE's route rows). An earlier plan proposed
  dropping 072 and rolling the randoms onto 103; that was rejected, because a
  field ambush does not take place inside a windmill. Twelve battle maps, not
  eleven: +73,196 view bytes and +7,862 of per-map geometry.
- **The core moved to the 2026-11-25 checkpoint**, +5,290 archived bytes.

This is sizing only. Nothing here authors art, picks a camera, approves a crop or
touches a shipping bank: the final game gets a human-supervised map/scene extractor.
The figures answer one question — does Chapter I have to be split? — and the answer
is no, on storage. The depth overruns this pass first reported are gone: they were
`map_budget.ragged()` reading `extract.polygons()`, the raw mesh, where the census
reads `extract.shipped_polygons()` and drops the untextured underside. With the
tool corrected, all twelve maps fit 18,520 and `over_depth` is empty.

Reproduce with `games/fft/tools/pack1_inventory.py`; see section 5.

## 1. Verdict

| Component | Bytes | How |
|---|---:|---|
| Core, 36 archived variables | 700,491 | Measured, 2026-11-25 checkpoint |
| 12 battle maps, four views each | 843,544 | **Measured** this pass |
| 9 narrative rooms, one direction, 320px | 46,761 | **Measured** this pass |
| Actor frames, Chapter I cast, native30 | 253,813 | Measured, actor-storage study |
| Referenced event text, 4 KiB ZX0 chunks | 18,432 | Measured, text census |
| Map geometry and descriptors, 12 maps | 94,344 | Carried from the pilot, 7,862 a map |
| World map | 17,674 | Carried from the pilot (`ffwm`) |
| Rumors, pack, save, guest records | 3,714 | Carried from the pilot |
| Archive headers, ~113 variables | 2,599 | Measured rate, 23 bytes each |
| **Total** | **1,981,372** | |
| Budget: 2,555,826 ceiling − 131,072 reserve | 2,424,754 | Measured, `experiments/archfree` |
| **Margin** | **443,382** | |

The margin still has to absorb, and nothing below is in the total:

- flow and dialogue choreography beyond the raw event text;
- encounters, objectives and deployment for the eleven battles;
- chapter portraits still missing from the shared bank;
- the cold text reader and its indexes;
- the ten optional adapted effects;
- the C2 fidelity delta (section 2).

The earlier report put those at roughly 134,000..242,000 bytes together, so the
margin still covers them about twice over, though less comfortably than the
530,205 of the first pass. It assumes an otherwise empty calculator: run
`experiments/archfree/` on the target machine before treating 530,205 as real.

## 1b. What the actor figure covers

The 253,813 bytes are **60 complete bodies**, one per person, 30 poses each: the 38
generic job bodies plus 22 named humans. Chapter I's own cast is Agrias, Algus, Alma,
Delita, Dycedarg, Elmdor, Gafgarion, Larg, Ovelia, Ramza, Simon, Teta, Wiegraf and
Zalbag — every unique appearance the chapter needs, each with its own physical sprites.

It is deliberately conservative: it also front-loads eight recruits who only appear
later (Beowulf, Cloud, Malak, Meliadoul, Mustadio, Orlandu, Rafa, Reis). Chapter I's
cast alone measures **220,903 bytes**, so 32,910 of the total is future chapters paid
early. Keeping it is the safe reading; dropping it would put the margin at 563,115.

Monster families are already in today's core and are not double counted: `ffmb`,
`ffmc` and `ffmd` hold 135,584 bytes of monster bodies inside the 694,818. Chapter I
has no large unique boss form. Named generic-job enemies such as Gustav, Miluda and
Golagros reuse the job bodies; a proper name does not imply a dedicated bank.

Portraits are the one cast item **not** covered: `ffcp` carries 20,669 bytes of shared
portraits in the core, but the chapter portraits still missing from that bank stay in
the not-counted list of section 1.

## 2. Battle maps

Each map is read from the local disc, rastered in the four orientations and packed
with the production R4 view codec (`map_budget.archive()` → `extract.pack_view`), so
the figure already contains the colour, depth and cover planes.

| Map | Name | Four views | Width |
|---:|---|---:|---:|
| 022 | Magic City Gariland | 70,801 | 300 |
| 032 | Slums in Dorter | 77,878 | 312 |
| 034 | Cellar of Sand Mouse | 60,105 | 252 |
| 049 | Fort Zeakden | 72,778 | 264 |
| 056 | Orbonne Monastery | 77,978 | 288 |
| 074 | Sweegy Woods | 80,274 | 276 |
| 077 | Lenalia Plateau | 65,408 | 264 |
| 085 | Mandalia Plains | 60,932 | 264 |
| 091 | Thieves Fort | 68,837 | 264 |
| 103 | Windmill Shed | 72,810 | 216 |
| 076 | Zeklaus Desert (random) | 62,547 | 336 |
| 072 | Fovoham Plains (random) | 73,196 | 276 |
| | **Total** | **843,544** | |

Depth is a separate, runtime constraint and has its own measurement in section 3.

70,295 bytes a map on average. The earlier estimate was 780,736..890,736 for the
eleven maps it counted, and those eleven measure 770,348 -- 10,388 bytes **below**
its low end. Fovoham's 73,196 is a twelfth map that estimate never carried.

**Fidelity.** These views use `extract.views()`'s default four greys, not the approved
C2 treatment. Against the two maps the pilot actually ships: Gariland 70,801 measured
against 78,011 shipped (−9%), Orbonne 77,978 against 74,776 (+4%). Treat the total as
a proxy good to about ±10%, which the margin absorbs several times over.

**The old calibration is wrong.** `packages/chapter1-plan.json` scales legacy R2 view
figures by 112%. Measured against those same maps, production R4 costs 2.00× (map 22),
2.22× (74), 2.41× (34), 2.51× (56) and 2.66× (49) the R2 bytes. Any projection still
using the 112% calibration understates map storage by roughly half. This inventory
supersedes it for Chapter I.

## 3. Depth: every map fits

`FFT_CORE_DEPTH_MAX` is 18,520 bytes: `fft.c` unpacks one view's ragged depth into
`vbuf` and that buffer is the cap. The stream is

    4 * sc_h          one DepthRow per scene row
  + 4 * sum(span)     four planes over each row's even byte span

so a map's cost splits into a term the authoring pass sets (`sc_h`, which
`chapter_files.inc` already reads per map) and a term the source geometry sets.

**The first pass of this document reported two overruns here. They were a
measurement error, not a map problem.** `map_budget.ragged()` called
`extract.polygons()`, the raw mesh, where what ships is
`extract.shipped_polygons()` -- the untextured underside dropped, plus the approved
prop drops. The underside is never drawn and never occludes, and removing it took
twenty maps under the cap across the game at once. With the tool reading the shipped
mesh, worst view per map, scene cropped to `SC_HMAX`:

| Map | Worst view | Margin |
|---|---:|---:|
| 032 Slums in Dorter | 18,104 | 416 |
| 074 Sweegy Woods | 16,264 | 2,256 |
| 072 Fovoham Plains | 16,176 | 2,344 |
| 022 Magic City Gariland | 16,168 | 2,352 |
| 076 Zeklaus Desert | 15,264 | 3,256 |
| 049 Fort Zeakden | 15,080 | 3,440 |
| 091 Thieves Fort | 14,784 | 3,736 |
| 077 Lenalia Plateau | 14,552 | 3,968 |
| 085 Mandalia Plains | 13,820 | 4,700 |
| 034 Cellar of Sand Mouse | 12,140 | 6,380 |
| 103 Windmill Shed | 12,080 | 6,440 |
| 056 Orbonne Monastery | 11,592 | 6,928 |

No map needs a shorter scene, and Slums in Dorter's 416 bytes is the tightest in the
chapter. These are upper bounds against each map's own shipped `sc_h`, since the
measurement crops to `SC_HMAX` rather than to the height the authoring pass will set.

**Orbonne is no longer where the cap comes from.** It was, at 18,488 with the raw
mesh; it costs 11,592 shipped. The cap's binding map over the whole 94-map census is
**North Wall of Bethla Garrison (067), at exactly 18,520** -- which is why the cap took
its last 32 bytes. The five maps above it are all optional and out of scope: three
Colliery floors, and the Deep Dungeon's VOYAGE and END.

`games/fft/tools/depth_budget.py` writes the per-row cost of every map, so if an
authored scene ever does need a cut, it is priced before it is made.

### What was ruled out

These re-encodings were measured against the **raw-mesh** figures above, when Sweegy
and Slums still looked like overruns. They are kept because the conclusion holds
either way: none is worth its cycles, and the question no longer arises for
Chapter I. Compressing the height axis looks like the obvious fix and is not: 96% of the stream
is span bytes (20,832 against 808 of row headers on Sweegy), and the rows a shorter
height axis removes are the cheap ones at the top.

Three pixel-exact re-encodings were measured and rejected. A span per depth/mask pair
instead of their union, exact byte bounds instead of bounds rounded out to even, and
two runs per row instead of one span, give 19,264 / 20,736 / 18,326 on Sweegy and
19,822 / 20,292 / 19,286 on Slums. Even all three together clear Sweegy by 162 bytes
and still leave Slums over. Three runs is worse than two: the header grows faster than
the recovered gaps. Spans are 67–70% useful, so the holes are real but small.

They also are not free. Exact bounds lose the word alignment `depth_rows()` relies on
— `x0`, `w` and every derived offset are even today, and that XOR loop runs on each
view change, so it would drop to byte operations during animated rotations. Per-pair
spans and runs add a test to the per-actor-row cover path in `seen()` and the sprite
blend, against a measured 13-unit Zeklaus peak of 356,832 cycles on a 360,000 budget.
Spending 3,168 cycles of margin to gain 162 bytes on one map of two is a bad trade.

Raising the cap is also closed: `history/campaign/INSTALLED_RAM_ABI99.md` measures 436 free bytes on
that same 13-unit case, against the 3,152 Sweegy would need.

## 4. Narrative rooms

Nine scene-only locations, both source directions, three canvas widths, six picture
planes each, ZX0 with a verified round trip. Same bounded probe as the accepted
`x/pack-refinement/measure_scene_compression.py`, so the figures stay comparable.

| Width | 9 rooms, dearer direction | Cheaper direction | Worst room |
|---:|---:|---:|---:|
| 160 | 36,626 | 27,786 | 4,977 |
| 256 | 45,524 | 36,533 | 5,982 |
| 320 | 46,761 | 37,669 | 6,100 |

Section 1 uses the 320px dearer-direction column, since which direction each scene
takes is an art decision this pass does not make. Against the earlier allowances —
45,000..120,000 one-direction, 72,000..180,000 conservative — the measurement comes in
at 46,761, below even the optimistic low end. Scene pictures are not a budget risk for
Chapter I; at 320px they are 2.5% of the pack.

Per room at 320px, direction 0 / direction 2: Citadel of Igros 4,451 / 5,325; Office of
Igros 4,055 / 3,360; Beoulve residence 2,811 / 5,423; Academy Auditorium 4,302 / 5,881;
Orbonne Chapel 4,713 / 6,100; Windmill interior 3,747 / 4,345; Wooden shed 4,581 /
4,805; Stone shed 5,619 / 5,838; Beoulve Room 4,989 / 4,085.

## 5. Reproduction

```sh
tools/pyenv/bin/python games/fft/tools/map_budget.py \
  --maps 22,32,34,49,56,74,76,77,85,91,103 \
  --archive 22,32,34,49,56,74,76,77,85,91,103 \
  --out games/fft/campaign/x/pack1-inventory/pack1-maps.json
tools/pyenv/bin/python games/fft/tools/pack1_inventory.py \
  --maps-json games/fft/campaign/x/pack1-inventory/pack1-maps.json \
  --out games/fft/campaign/x/pack1-inventory/inventory.json
tools/pyenv/bin/python games/fft/tools/depth_budget.py
```

The map pass takes about four minutes, the scene pass about ten; `--scenes-json`
reuses a previous scene run. Outputs live in `x/pack1-inventory/` and stay out of Git
with the rest of the extracted commercial material. No emulator, no installed bank, no
save and no shipping asset is touched.

## 6. What this changes

- Chapter I stays **one pack**. The split contingency in the pack report's gate 1 is
  not needed on storage grounds.
- The pack report's Chapter I high forecast (−22,918 one-direction, −82,918
  conservative against the measured ceiling) was driven by allowance ranges, not by
  content: measured content is 530,205 bytes inside the budget.
- Two maps need a shorter scene, and the numbers say which rows: Sweegy Woods to 165
  rows by losing 43 of sky, Slums in Dorter to 172 by losing 54 of foreground. Slums
  in Dorter is a new finding; the cached thirteen-map census covers map 031 instead.
- Orbonne is not an overrun. `FFT_CORE_DEPTH_MAX` was sized on it, so the earlier
  reading that it exceeded the cap was an artefact of assuming a 202-row scene.
- The previously quoted depth figures came from `map_budget.ragged()`, a second
  implementation of the format that keeps different rows. Section 3 uses the
  production encoder and is confirmed against the shipped Gariland bank.
- `chapter1-plan.json`'s 112% scenery calibration is superseded for Chapter I.

## 7. The rip, 2026-11-26

Sections 1 to 5 size Chapter I from the disc through the production codecs. This pass
**ripped** what can be ripped mechanically and weighed the files, so three lines stop
being carried. Outputs: `x/pack1-rip/` (ignored, like the rest of the extracted
commercial material); `tools/` is unchanged, the rip ran from a scratch script.

| Line | Section 1 | Ripped | |
|---|---:|---:|---|
| Core, 36 archived variables | 700,491 | **701,874** | `make packages`, after the turn-list merge |
| 12 battle maps, four views | 843,544 | **837,954** | 48 banks written and weighed |
| 9 narrative rooms, 320px | 46,761 | **46,761** | reproduces to the byte |
| Map geometry and descriptors | 94,344 | **96,852** | 8,071 a map, from today's pilot package |
| Chapter portraits missing from `ffcp` | not counted | **2,784** | 8 faces extracted, 348 bytes each |
| **Total** | 1,981,372 | **1,982,457** | |
| **Margin** | 443,382 | **442,297** | |

Per map, views then collision columns: 022 70,444/1,208; 032 77,649/1,288;
034 59,773/888; 049 72,389/944; 056 76,539/1,128; 074 78,990/1,064; 077 65,220/976;
085 60,547/1,360; 091 68,682/968; 103 72,439/648; 076 62,086/1,448; 072 73,196/1,016.

**The collision columns are not a new line.** 12,936 bytes over the twelve maps, against
7,862 a map carried from the pilot -- but the shipped chapter group carries no terrain
bank at all: its per-map bytes are the actor directory (`ffga` 748), the encounter
interface (`ffgi` 1,806) and the descriptor (`ffgd` 4,024), with Orbonne's four adding
`ffost`. Measured on today's package that is 8,071 a map, which is what section 1's line
should have been; the collision data lives inside those.

**Edges cost nothing on a battle map.** An R4 view bank is `tag + three lengths +
colours + stroke + ZX0(depth)`, and the colour planes are **raw**: map 022 view 0 is
16,925 bytes = 8 + 13,760 (172 rows x 40 x 2) + 0 + 3,157. Their size follows the row
count, never the picture, so the relief edges drawn into them offline
(`isometric_style.outline()`) add no byte. A narrative room is a ZX0 picture instead,
where a drawn line does cost: that is why the rooms keep none.

**Scene poses are already paid.** The 253,813 are 60 bodies of 30 poses, the chapter's
named cast included, and the scene actors are those same bodies. The pilot ships its own
cast at 84,455 (`ffca` + `ffcb`).

**What a rip cannot produce.** Choreography stays authored. Section 8 measures it;
the 9,742 bytes of `ffflow` quoted here first are the whole bank, 6,556 of which are the
shared serif font. The cold text reader and its indexes, the ten optional effects and the
C2 fidelity delta are the lines still outside the total; encounters, objectives and
deployment are **not**, being part of the 8,071 a map above.

**One tool limit found.** `surface_data.terrain()` accepts only a `0x2E01` primary GNS
record, and many maps carry none -- `extract.mesh_blob()` documents the fallback and the
rip uses it. Map 034 is the first Chapter I map that trips it; the shipped `ffgt`/`ffot`
are unaffected, both being maps that have one.

## 8. The underside, put back where it fits (2026-11-26)

FFT leaves the skirt under a map's terrain untextured, and `extract.DROP_UNDERSIDE`
dropped it on every map because it was the one lever that brought 20 of 27 structural
maps under `FFT_CORE_DEPTH_MAX`. A map that never needed that lever was paying for one:
without the skirt the terrain floats, its lower edge dissolving into the white
background; with it the map sits on a block and reads as one object. The user asked for
it back wherever it fits (2026-11-26), so `tools/underside_census.py` measured every map
both ways on its shipping window (`MAP_CROP`, `PROPS_DROPPED`) and
`extract.KEEP_UNDERSIDE` is that census's verdict.

**Nine of the twelve Chapter I maps keep it.** Depth is the gate, and it is a RAM gate:

| Map | Depth dropped | Depth kept | Spare | Archive dropped | Archive kept | Δ |
|---:|---:|---:|---:|---:|---:|---:|
| 022 Magic City Gariland | 16,168 | 18,304 | 216 | 70,444 | 70,801 | +357 |
| 034 Cellar of Sand Mouse | 12,056 | 13,448 | 5,072 | 59,773 | 60,105 | +332 |
| 049 Fort Zeakden | 15,560 | 16,400 | 2,120 | 72,389 | 72,778 | +389 |
| 056 Orbonne Monastery | 16,312 | 18,480 | **40** | 76,539 | 77,978 | +1,439 |
| 076 Zeklaus Desert | 14,560 | 15,616 | 2,904 | 62,086 | 62,547 | +461 |
| 077 Lenalia Plateau | 14,672 | 15,808 | 2,712 | 65,220 | 65,408 | +188 |
| 085 Mandalia Plains | 13,972 | 15,164 | 3,356 | 60,547 | 60,932 | +385 |
| 091 Thieves Fort | 14,624 | 15,608 | 2,912 | 68,682 | 68,837 | +155 |
| 103 Windmill Shed | 11,104 | 12,728 | 5,792 | 72,439 | 72,810 | +371 |
| | | | | **608,119** | **612,196** | **+4,077** |

**It costs 4,077 bytes, not 4,077 a map.** The colour planes of an R4 bank are raw and
always `SC_HMAX` rows, so a taller silhouette adds no colour byte; only the ZX0 depth
grows, and a flat black skirt compresses to almost nothing. Orbonne Monastery's 1,439 is
the dearest, and it is also the tightest on depth: **40 bytes under the cap**. Re-run the
census before touching its window or its props.

**Three refuse it**, all over 18,520 with the skirt: Slums in Dorter 21,792 (+3,272),
Fovoham Plains 19,480 (+960), Sweegy Woods 19,104 (+584). Sweegy already gives up its
tallest tree, so the skirt would cost it a second prop or a shorter scene.

**Quantisation does not move.** `extract.views()` already measures its grey percentiles
on the full geometry (`quant_polys`), precisely so that dropping the skirt could not
re-quantise the map -- the Gariland roofs went black the one time it did. The percentiles
measured with the skirt back are the same three numbers the manifest froze
(29.267, 53.427, 80.617), so the C2 treatment is reviewed against the picture it was
always reviewed against.

**The census covers the whole game**, not just this chapter: 72 of the 109 maps keep
their skirt, 37 cannot, the nearest misses being St. Murond Temple at +16 and +224 and
Roof of Riovanes at +368. `KEEP_UNDERSIDE` carries all 72, so a later chapter inherits
the measurement -- but a map outside Chapter I was measured on the cheapest `SC_HMAX`
window, not on an approved crop it does not have yet, and must be re-measured when it is
actually extracted.

**Packaging checked.** `make -C games/fft/campaign packages` builds clean, the only
build that sees the resident's hard limit: core 708,319 transport bytes, Chapter I
295,145, 1,001,914 stored together. The skirt is view data and 95 wall-shade bytes in
`art.h`, so nothing moved in the resident -- but the check is cheap and the limit is the
one that bit the turn-list merge.

**Regenerating after an extraction change touches three directories, in order.**
`extract.py` feeds the pilot, the opening and the chapter, and `prepare_iso()`
asserts its own quantisation against `fftv{rot}.bin`, so a half-propagated change
fails there (`assert pack(original) == source[:plane*2]`) rather than shipping
mismatched banks:

```sh
make -C games/fft map.h fftv0.bin fftv1.bin fftv2.bin fftv3.bin tiles.bin
make -C games/fft/opening assets          # map 56's views: ffov0..3, ~9 min
rm -f games/fft/x/isometric-style/variant-*.raw games/fft/x/isometric-style/original-*.bin
make -C games/fft/campaign data/ffgv0.bin data/ffgv1.bin data/ffgv2.bin data/ffgv3.bin
```

The opening is easy to forget and silent about it: its four views come from map 56
through its own 192-row window, and with the skirt back they compress to **exactly
the same four sizes** (30,482 / 18,524 / 18,439 / 18,985) while every one of their
contents changes. Compare hashes, never sizes.

Verified on the rebuilt set: `make -C games/fft/campaign test` passes and
`make -C games/fft/campaign packages` builds without a TTPack overrun --
core 708,513 and chapter 295,145 transport bytes, 1,570,871 planning bytes left
after the reserve.

**Approved on the picture, 2026-11-26.** The user reviewed the four orientations
at the scene framing (`x/underside-review/scene-four-views-with-base.png`,
rendered by `preview_scenery.c`) and accepted them. The decision markers set with
`ti-view --decision` are cleared.

The 442,297 margin absorbs the 4,077 without moving the verdict.

## 9. Re-measured with the production codecs (2026-12-04)

The views now ship banded (RA: LZSA1 colour bands, LZSA1 depth) instead of raw R4
colours, and the actor frames and blades are LZSA1. The twelve maps were re-extracted
with today's `extract.views()` (four greys, first `SC_HMAX` rows, underside per
`KEEP_UNDERSIDE`) and converted by `band_views.py lzsa1 --rows 16`; the FC02 contour
tail is not counted, the packager strips it.

The views were measured again on 2026-12-23, stored by columns (RC): the same twelve maps weigh
863,986 as R4, 448,281 by rows (RA, what the 424,789 of 2026-12-04 had become) and 327,146 by
columns. Per map RC / RA is 0.69 to 0.78, 0.73 together. The map lines and the totals below are RC.

| Line | Bytes | How |
|---|---:|---|
| Core, 51 variables | 780,399 | Measured, `make packages` |
| 12 battle maps, four RC views | 327,146 | **Measured**: 863,986 as R4 |
| Per-map data, 12 x 8,071 | 97,680 | Section 7 |
| Random formations, 33 x 1,806 | 59,598 | Upper bound: one `ffgi` each |
| Actor frames, full cast, LZSA1 | 288,773 | 253,813 x the measured 1.137 |
| 9 narrative rooms, one direction, 320px (ZX0) | 46,968 | Section 4 |
| Event text | 18,547 | Section 1 |
| Missing portraits | 2,784 | Section 7 |
| Scripts, flow, world map, rumors, save | 41,681 | Today's chapter package |
| **Total** | **1,663,576** | 23-byte header per variable included |
| **Margin** against 2,424,754 | **761,178** | 519,178..627,178 after section 1's unmeasured 134..242 KB |

The random fields are Mandalia, Fovoham, Sweegy, Lenalia and Zeklaus (`TOWN_SERVICES.md`):
three are story maps already counted, Fovoham (072) and Zeklaus (076) are the two extra.
Depth with this generic crop: Slums in Dorter view 2 reaches 19,232 and Orbonne view 3
18,528 against `FFT_CORE_DEPTH_MAX` 18,520 -- a RAM cap, not storage; Orbonne ships at
18,488 with its authored window, and Slums needs its underside dropped (section 8).
Scratch measurement script, not a tool: re-run section 5 for the R4 figures.

