# Equipped movement and terrain: delivery block A

2026-11-03. The complete first delivery block adds fifteen generic-job movement
capabilities: Move+1/+2/+3, Jump+1/+2/+3, Ignore Height, Any Weather, Any Ground,
Move in Water, Walk on Water, Move on Lava, equipped Float, Fly and Teleport.
Block B (equipment/progression) follows; the next work is not another isolated
reaction candidate. The remaining generic R/S/M count is35:12 reactions,
18 supports and five movements (four movement benefits, Move-Find Item).

## Source evidence and bounded native model

`tools/movement_oracle.py` executes unchanged retail MIPS for128 movement
configurations (all15 IDs plus normal controls, Float/Frog/Chicken and weather),
16 Move/Jump bonus boundaries and24 Teleport trials. Original function/disc
hashes and full cost rows are recorded in `x/core-movement/oracle/source.json`.
Weather returns and RNG are controlled; this is not an original full path/AI,
actor-column, mount or animation replay. Existing source terrain and ordinary
movement/Float fixtures remain the reference for unchanged geometry.

Movement selection is loaded before deriving saved-party statistics. One byte
per unit encodes the source ID486..509 as1..24, with zero for none. Three
archived source bytes per job retain innate movement; equipped and innate bits
are ORed. Move/Jump bonuses are additive across distinct bits, with source
stat caps252/7. Battle stats and management previews use the same bonus helper.
The five benefit/discovery IDs remain outside the completed producers.

The fifteen capabilities share navigation and its existing storage. Terrain
costs come from six64-byte original rows; source0 means weather-dependent,
255 stays forbidden, Any Weather fixes weather cost1, and Any Ground flattens
nonzero traversable costs. Severe weather uses the existing effective weather
state. Dry slow surfaces are profiled once at map binding. The ordinary pilot's
previous water surcharge/spare-point adapter is retained where no special
policy, dry slow terrain or severe weather requires the new table path.
Original normal dry-to-water differences remain explicit, as in CORE_FLOAT.md.

Custom costs use the existing eight-bucket search storage and shared destination
cost tags; narrow/wide results are compared on their common bounded-cost domain.
Player reach/path and native AI use the same prepared policy. A default human
with unchanged geometry retains the previous fast path without a new image
load per actor. Capability, job, status, weather and Jump changes invalidate
special preparation. Starting another query resets search ownership.

Ignore Height raises traversal clearance to31 while retaining legal landings,
slopes, body/ceiling tests and the existing one-gap graph. The three water/lava
policies share source costs and landing-depth/lava restrictions. Equipped Float
also supplies innate Float17 at status initialization: Earth immunity applies
and ordinary Dispel cannot remove it. This is distinct from the spell's mutable
Float and its pre-existing height/immersion adaptation. Reviewed actor art and
floor-based targeting/painting are retained; no hover art or new height model.

Fly uses a bounded direct Manhattan range within Move; Teleport enumerates
valid destinations across the current source layer. Both use existing path and
walking presentation, skip intermediate occupancy/obstacles and retain legal
landing/tree/occupied/deep-water/lava filtering. Full original layered routing,
stepping stones, mount/actor columns and flight height animation remain open.
Teleport consumes exactly one source-style random draw after a legal target:
`floor(rand15*100/32768) >= (distance-Move)*10`. Preview/path rejection is RNG
free. Failure leaves the actor in place and still spends Move; both success and
failure disable Move undo to prevent rerolls. Independently armed actions and
ordinary turn settlement retain their existing ownership.

## Code placement and archive contract

ABI64 retains ModCtx360 and the single logical executable zone; there are now
19 images. MOVEMENT18 owns cold graph construction and terrain preparation.
Resident wrappers prepare before entering AI_SETUP or TARGETS; an executing
image never loads another image through a resident callback. Native SCREENS
and portable input share Teleport's undo rule.

FMB3/FMD2 retain their existing record layout and zero-context reconstruction.
Three matching shards, ffbm/ffbn/ffbo, replace the nearly full pair, split6/6/7.
All three headers, contiguous IDs, bounds, signatures and common export token
must validate before execution. Old ABI63 exports, missing/corrupt third shards
and mixed exports reject. No decompression, new ASM or additional heap block is
introduced. The catalogue is FCJE: six cost rows and160 innate bitsets add864
archived bytes; existing ability records/order and201/201 generic actions stay.
The save remains FSV3/Save3138/SaveUnit176. Exact compiler layouts, archive sizes,
actual TTPack input and five allocation formulas are recorded in verification.

## Verification and limits

`make core-movement-check` compares original rule rows, real production movement,
saved-party load/stat refresh, map binding, terrain/weather costs, both search
queues, occupancy/incapacity, high destinations, barrier crossing, native AI,
Teleport RNG/commit/undo and equipped Float persistence/Earth protection.
PC, ASan/UBSan and actual68000 images must agree. Real Gariland reach/arrival
screens use the existing renderer in all four camera orientations; no new art,
projection or menu style is introduced.

Scoped legacy navigation/AI/action/status/area regressions, actual three-bank
bindings and prior-export rejection, private Gariland/Orbonne saves/pixels,
management/common-catalogue checks and protected-file evidence are in
`x/core-movement/verification.json`. Cycle zones distinguish cold preparation
from warm queries; these are CPU samples, not full-frame30fps certification.
Cold special reach can exceed one frame. Whole-frame/cold rendering, stack,
combined residency and release gates remain open. The user's live TiEmu and
standard campaign group are not changed.

Final family evidence:9556 source-rule assertions (9E393AA0),288 runtime
assertions (D31EBB7C),113 UI assertions (58EFA3C4) and32 pictures agree on PC,
sanitizers and actual68000 images:9957 assertions total. Real-map cold reach
peaks at3243404 cycles and warm reach at316986 in these fixtures; geometry and
archive loads account for the cold path (superseded by the 2026-12-02 section below:
that cost was a cache-key miss rebuilding an identical graph; keyed on the graph, a
Move+3 reach opening's update-zone peak is 357,218 cycles). The UI assertion does not certify a
whole rendered frame at30fps.

Native layouts are Unit112/State2224/Work45582, SaveUnit176/Save3138;
State grows14 bytes and Work6. The five allocation formulas remain, including
5362 bytes for battle State+Save and61742 bytes for scene+Work. The logical
image zone is8640; the three archives are43440/44018/44938 bytes, leaving
20560/19982/19062 below64000. FCJE is44538 bytes. Actual non-BENCH TTPack input
is64175/64936 (761 bytes left), confirmed both by the raw production variable
and the packed TP header; packed data is39327 bytes. The instrumented raw
carrier differs and must not supply the production headroom number.

## The cold rebuild a Movement ability forced (2026-12-02)

"Cold special reach can exceed one frame" above was a cache key, not a cost.
`edges()` builds the terrain graph once and `movement_cached()` decides whether
to keep it; its key was **the actor** -- `move_who`, status, weather, movement
code and job. So any Movement ability missed the key and rebuilt the whole graph
from scratch, in the one frame that opens the reach.

Measured on scenario 61 (Gariland), with every unit given Move+3:

| frame 20, the reach opening | whole frame | max update zone |
|---|---:|---:|
| no Movement ability | 2,803,428 | 239,694 |
| Move+3, actor key | 5,808,838 | 3,280,936 |
| Move+3, graph key | **2,912,058** | **384,156** |

The rebuilt graph was **identical**: both builds return checksum `2A81` and
state hash `32`. Three million cycles -- eight frames of the 360,000-cycle
budget -- bought nothing.

**Key a cache on what it is built from, not on who asked for it.**
`edge_signature()` (movement_edges.inc) hashes exactly what `edges_tables` and
`edges_rows` read and a turn can change: the jump they will actually walk with,
the body height the move kind clears, and `W->hw[i] & 3` over the map. `edges()`
compares it with `W->edge_sig` (4 bytes of `Work`) and skips both passes when
they agree; `movement_poll` does the same before starting its resumable slices,
and stores the signature when it finishes one.

The mask is the whole point. A Movement ability **does** rewrite `hw`, but only
its cost nibble and its landing bit, which the BFS reads and the graph does not:
`edges_rows` looks at `hw[next] & 1` (walk) and `& 2` (water), nothing else.
Hashing the full byte -- the first attempt -- changed the signature on every
ability and saved zero cycles. Hashing `& 3` saved 2.9M.

What is left of the cliff is `movement_begin`'s own 256-tile pass over the cost
table: the terrain costs really are the actor's, and they really do change. The
graph is not.

**That pass cannot go, but most of it can.** Its landing bits are read by the
ring display (`reach_menu.inc`), so skipping it changes what is drawn -- checked
by skipping it. Caching it on the policy it derives (move kind, cost row, cost
flags, weather, the three water/lava rules) saves **nothing**: there is one
`movement_begin` per opening, so the key can never hit. That attempt was
dropped. What did work was making the pass itself cheaper:

| the pass, frame 20 with Move+3 | surcharge over no ability |
|---|---:|
| as written | 108,978 |
| cost row turned once into a 64-byte bit table | 90,908 |
| the two invariant tests and the layer pointer hoisted | **79,904** |

The cost row becomes `tb[64]` -- blocked, cost nibble, lava landing -- before
the loop, so no `core_movement_cost` call per tile; `move_kind == 0` gets its own
two-operation loop; and `W->grid->position` is dereferenced once instead of
`node_layer()` and its two tests per tile. **The update zone's peak goes from
385,284 to 357,218, back under the 360,000-cycle frame budget.**

**A 256-byte `terrain[]` was the next idea, and it is slower.** The surface
column a tile stands on never moves while the map is bound, so the terrain id
looks cacheable: 256 bytes of `Work`, filled once, and the pass reads one byte
instead of three indexed bytes, a shift and a layer lookup. Built and measured:
the frame went from **79,904 to 101,008 cycles**, +21,104. Splitting one pass
over 256 tiles into two -- fill, then read -- costs more than the indexing it
removes: a second loop prologue, 256 stores and 256 loads that did not exist.

Filling it at map binding instead would move that cost out of the frame, and
the remaining pass would be worth roughly 24,000 cycles less than today's. It
was not taken: 256 bytes off a 9,606-byte margin and an invalidation to keep
right at three binding points, for 24,000 cycles on a zone already under budget.
The binding call also does not link cleanly -- `terrain_table()` would sit in
one module image and be called from another, which the single-section module
format refuses.

Two probes that looked cheaper were both wrong, and worth remembering: feeding
the pass a constant terrain, or a terrain read from another byte array, changes
`hw`'s cost and landing bits, which changes the reach the search returns and the
rings the frame draws. The zone-10 and zone-6 totals move with it. There is no
way to measure that pass without computing exactly what it computes.

The signature costs 1,224 cycles on the most expensive frame of a battle with no
Movement ability at all (2,448 over 260 frames), because it is only computed
where a rebuild was already being considered.

`W->edge_sig` is cleared wherever `hw` is rewritten outside `movement_begin`
(`battle_bind_grid`, `battle_bind_surface`, `chapter_grid`); 0 means "no graph".
Growing `Work` by those 4 bytes changes `MOD_SIG` and invalidates every prebuilt
module image, so `CORE_BANKS` must be rebuilt before measuring anything
([CORE_REACH_ARCHIVE.md](CORE_REACH_ARCHIVE.md)).

`make check` passes 62 replays with checksums and state hashes byte-identical to
the run before the change; `make packages` ships the core at 726,487 transport
bytes (+197) and chapter 1 unchanged at 225,394.

**With a real Move 7** -- the ability applied before the stats are derived, so
the reach is three tiles wider and not just the graph rebuilt:

| frame 20, scenario 61 | whole frame | max update | ring zone |
|---|---:|---:|---:|
| Move 4 | 2,805,216 | 240,474 | 2,348,114 |
| Move 7, actor key | 7,157,458 | 3,397,764 | 3,544,074 |
| Move 7, graph key | **4,233,740** | **474,046** | 3,544,074 |

The freeze goes from 19.9 frames of budget (662 ms) to 11.8 (392 ms). The ring
zone is untouched by this work and is now what the frame is made of: 3.54M of
4.23M. The update zone is over budget again at Move 7 (474,046), this time
because the search itself walks a wider reach, not because of the graph.
