# Handover: FFT core milestone (for Codex or any agent taking over)

## Git delivery of the storage study (2026-11-24)

The user invoked ti-commit after the completed measurement/report. Commit only
the four measurement/report tools, CAMPAIGN_PACK_REPORT.md and their related
FFT/working-rule documentation on docs/fft-campaign-pack-study, then push and
merge into main after focused checks. Native/PC evidence is reused by exact
source/artifact hashes; no game/runtime change warrants a new whole-game or
emulator sweep. Preserve all private evidence, commercial art, saves, unrelated
Tenchu/personal changes and their mtimes. Delivery audit lives under
`x/ti-commit-pack-study/`; earlier no-commit statements below describe the
measurement turns before this request.

## Actor/wardrobe measurements and complete pack report delivered (2026-11-24)

Latest user requested measurements and a full Markdown report, allowing costume
variants only below50KB. [CAMPAIGN_PACK_REPORT.md](../../campaign/CAMPAIGN_PACK_REPORT.md) is
the current complete report: accepted eight boundaries, map/scene lists, all38
named-human lifetimes, ownership, text/scenes, bodies/costumes, CPU/RAM scope,
save/pack replacement and remaining authoring gates. Project prose is English.

New tracked tools: `../tools/actor_storage_study.py`,
`actor_costume_increment_study.py`, `actor_parts_bench.c`,
`campaign_pack_report.py`. Private evidence is `x/actor-storage/`: results.json,
costume-choices.json, pc.json/native.log, pack-projection.json, verification.json
and ignored raw/packed fixtures.52 named identity records/38 people plus38
generic job bodies yield5085 converted model/pose pairs.685 source shapes are
empty; two additional converter failures (Rudvich24/SummonerM86) remain explicit.
The extended sample covers regular SHP shapes plus the existing native30 proxy,
not complete source SEQ/attack/SP2 fidelity. Do not treat it as shipped art.

Exact native30 bank controls (38 named+38 jobs): whole312656; two parts333032;
three340824. Extended named coverage: whole539728; two552522; three530595.
These include offset/mirror/recipe/part/bounded-variable overheads. Hybrid
scene-only parts also fail to save bytes. Fixed row bands are not anatomical
heads/legs, especially in attacks/KO. Count-only generic-body substitution
suggests55.7..140.8KB potential but has no rig, selected templates or visual
verdict; no such saving is credited. Keep full sprites in combat.

Forty-five source-converted poses, two directions and three preparations pass
270 PC ASan/UBSan and68000 byte checks, signature7199. Datasheet means:
whole26804, two30335, three30705 cycles; independent maxima42336/45976/46408.
The extra3.5..3.9K mean cache-miss work is not a whole-frame pass (tightest old
margin3168). The simple part workspace needs144 extra transient bytes for two
parts,80 if specialized for three. No actor/cache/ABI/runtime change or new ASM.
No TiEmu operation/screenshot; old native integration evidence remains valid.

User threshold is interpreted as50,000 bytes TOTAL extra wardrobe, not per
person. Whole extended Ramza2/3+Delita2/3 add45808; four portrait/reference
allowances add1424 =>47232, so retain provisionally with a hard50KB envelope.
The six-outfit comparison58973 exceeds it; other clothing stays canonical.
All14 same-name variants include wounded/guest/undead forms too. Existing
converter/source coverage still needs final source-required pose checks; if
hero wardrobes exceed50KB then, revert them to one normal body each. No new
sprite/portrait was installed or granted a visual verdict by this size study.

The report keeps eight boundaries. It proposes one illustrative extra field
inIV-C (Bed Desert, dropping Doguola) to reserve wardrobe margin. One-direction
scene planning is5..10KB/location plus30KB/pack upper camera reserve; the old
8..20KB/location remains a separate conservative control. With50KB wardrobes,
ten optional FX, late nonhuman/boss allowances and131072 reserve, peaks are
2.629MB (one-direction forecast) /2.689MB (conservative scene control). Actual
free Flash/full future maps/poses remain unmeasured; this is not installation
certification. Current ABI99 core remains700273 stored bytes/key10965478... .
No saves/packages changed, no commit/push. Preserve the live emulator and all
historical protected file bytes AND mtimes. See verification.json for the final
hash/mtime audit; difficult16KiB/cache-shrinking work remains deferred.

## Eight packs accepted; scene orientation and actor parts clarified (2026-11-24)

Latest user explicitly accepts the proposed eight main packs. Keep I whole,
II split after Goug, III after Orbonne, IV after Bethla and after Igros; optional
quests/Deep Dungeon remain separately planned. The proposal below is now an
accepted content boundary plan, not a shipped/replayed set of eight packs.

Default to one orientation per scripted scene. Add rare extra orientations only
when source staging needs them. One direction may still need a panorama,
several crops or camera travel; several scenes in one room may need different
framing. Keep existing conservative8..20KB/location allowances until that
inventory is authored. The two-direction measurement sample below is only a
compression probe, not a requirement to ship both views in every scene.

Clarification: the previous estimate used complete sprites, one normal human
body per person without costume variants; it did NOT propose separate feet,
torso and head. The user now suggests pooled secondary bodies with unique
heads, keeping fully unique recruits and major story actors. Explicit examples:
Ramza, Delita, Alma, Agrias, Gafgarion, Orlandu, Meliadoul; retain all recruits'
distinct appearances too. Ovelia/Wiegraf/Dycedarg/Zalbag/Elmdor are sensible
additional candidates, not an exhaustive reviewed importance list.

Recommended first prototype: head + body including feet for a compatible
secondary archetype. Three separate pieces need a measured gain; fixed row
cuts alone are not anatomical extraction, especially for KO/attack poses.
Compose only on bounded pose-cache preparation, then reuse the current single
complete-sprite blit. Keep appearance+pose cache keys, eviction validation,
42 entries, outline/internal mask/cover and complete-frame CPU gates. Parts
must remain physically pooled in shipping data; offline rebaking every variant
would remove the storage saving. No part renderer/cache change is implemented.

Actors who never fight need only their actual scene animations, including any
scripted walk/gesture/injury/death. A small unique scene-only bank may be simpler
than a modular full combat bank. Preserve named portraits and source identity.
Do not extrapolate a complete combat bank for every story speaker. No measured
part-bank saving or new byte reduction is claimed; existing full-body archive
estimates remain the conservative baseline. No runtime/art/package/save change,
new TI check, screenshot or commit. Approved ABI99 and historical proofs remain.

## Refined pack recommendation; one named-human body (2026-11-24)

Latest user instruction: ignore costume changes, keep it simple; refine actual
Flash/scenes/text/character lifetimes and recommend a practical pack split,
including half-chapters if useful. The one-body decision is accepted; the
boundaries below are an agent recommendation, not a user-approved release.

Superseded2026-11-24: the ceiling is now measured, not assumed. `EM_survey`
on the clean Titanium `.sav` reports2,555,826 archivable bytes
(`experiments/archfree/`); TI's2.7MB is `allExceptBaseCode` (2,686,976) and is
not archivable, so the former2700000 budget overstated capacity by144,174
bytes. The package builder now defaults to the measured ceiling and charges a
measured23-byte archive header per archived variable. Other installed apps/files
still subtract from it;131072 reserve remains. Official source: TI support
solution12174. Current stored core remains700273; installed, its36 archived
variables occupy695,696 archive bytes with `fftstory` held in RAM.

New read-only evidence: `x/pack-refinement/{summary.txt,plan.json,text-cast.json,
scenes.json}` and three reproducible Python scripts. Previous broad scene/cast
estimates below are superseded by these assumptions/measurements.2230 linear
message references decode with no cursor/instruction failures; unknown glyphs
remain explicit sizing placeholders, not faithful final text. I/II/III event
text is30995/31833/34852 raw bytes,18432/18535/20567 in <=4KiB ZX0 chunks
including directories. Native cold text decompression is NOT implemented.

Six sampled narrative rooms/two orientations/three widths retain all six
picture planes with PC ZX0 roundtrips.320x100 raw24000 bytes compresses to
3360..8942 (mean5870); row XOR mean5641 saves only~4%, so retain the existing
scene codec. These are source-texture sizing crops, not authored C2 material/
prop/camera approvals.8..20KB per scene-only location allows one/two pictures;
extra required source cuts/pans must still be counted, never silently omitted.

Retail names merge52 human identity IDs to38 people. Select one normal body;
the prior54-sheet candidates also included alternate/unreferenced sheets. The
canonical30-pose sum153034 vs218361 summed source-sheet bytes is a sizing
comparison, not a measured shipping saving (cross-sheet exact pooling differs).
Actual15-model pilot84455 /30-pose proxy64723 =1.305 calibrates extra poses.
Named projections allow1.3..1.8, plus missing/civilian pose allowance. Major
boss forms20..50KB each and late optional nonhuman recruits30..60KB are
explicit unmeasured allowances. Shared generic/stable-human core+ten FX is
estimated1.04..1.19MB, up to1.25MB with late nonhuman recruits. Required native
actor-bank directory/format/code and art/RAM/CPU gates remain open.

Working lifetimes: Algus/Teta onlyI; Draclau/Rudvich onlyII; Barinten/Izlude
onlyIII. Generic-named enemies can already reuse job bodies. Do not discard
Agrias/Mustadio/other recruits because their narrative appearances stop.
Script-only actors/graphics changes still require authored lifetime checks;
anonymous priests are not all Simon. Keep named portraits in shared identity.

Best bet: EIGHT main packs: I whole; II-A ends after Goug/II-B after Lionel;
III-A after Orbonne/III-B after Riovanes; IV-1 after Bethla, IV-2 after Igros,
IV-3 through ending. Story chapter/stock/progression must stay independent of
content-pack phase. Full four-view map counts12/9/6/7/8/10/8/10 include two
extra terrains inI (approved Zeklaus, and Fovoham Plains072 -- the windmill103
is its story battle, the plain its randoms, and the reuse proposal is
withdrawn), two illustrative extras elsewhere. Narrative-only location counts9/9/4/3/5/6/6/4.
Upper core+pack estimates2.51/2.30/1.98/2.03/2.20/2.41/2.33/2.52MB exclude
the131072 reserve; including it the largest is2.652MB. Six packs with lean
random pools can theoretically reach2.699MB including reserve but leave only
1149 additional planning bytes. SplittingI too adds a swap without reducing
the late-pack peak. Quests and Deep Dungeon should be separate optional packs.

These are estimates, not a Flash installation certificate. Future full map
framing/depth, unextracted boss shapes/cameras, actual package metadata and
on-device free Flash remain open. No runtime/art/save/package changes, no TI
test/screenshot, no commit. ABI99 remains the promoted core. Preserve the
user's live emulator and all old proof/save bytes AND dates.

## Campaign storage planning: reduced random pools and ten optional FX (2026-11-24)

User accepts splitting IV in two and retaining only a few additional random
terrains per pack, rather than all earlier-world fields. Count narrative-only
locations as well as battle maps. Prefer at most ten common optional visual
effects; no full FX bank requirement. Their actual popularity is not measured.
User is considering generic bodies for rare named actors, not approving a
blanket replacement. Portrait/name, identity, stats, recruitment and rules stay.

Read-only sizing evidence: `x/chapter-map-counts/revised-summary.txt` and
`revised.json`, reproduced by `revised_plan.py`. With TWO illustrative extra
random terrains, working main-story counts are II11 battle +10 scene-only,
III11+8, IV-A10+8, IV-B12+8. IV split is after Poeskas/before Limberry.
One/two scene compositions are proposed, not four whole views per narrative
location; no needed scene/camera is authorized for omission. Pure campaign
projections are1.27–1.70/1.24–1.63/1.16–1.54/1.32–1.72MB respectively,
excluding actor art/FX and optional quest/dungeon packs. These are planning
ranges, not extracted packages or complete event/camera reachability proofs.

Forty prior FX samples imply31,245 bytes for ten effect data proxies; allow
40–80KB including an unimplemented shared player. No "most used" ranking or
RAM/CPU gate is certified. A one-ENTD occurrence is not one appearance:
recruitable units and alternate forms occur among the eight low-count identity
IDs. Do not treat them as disposable sprites. Prefer a lifetime audit and
chapter ownership for temporary NPCs/costumes before replacing named bodies.
Retiring expired earlier banks is provisionally100–250KB; moving an active
bank between core and chapter saves zero combined installed bytes.

Keeping the previously estimated full accumulated cast core still puts the
main packs around2.60–3.53MB including ten FX and131072 reserve:2.70MB is
not certified. Reduced scene compositions, character lifetimes and actual
ripped bytes remain to resolve. Core remains promoted ABI99; no runtime/art,
save, package or emulator change. The prior ti-commit completed and is merged
at04f244e; these later sizing notes have not been committed.

## Installed RAM measured; corrected ABI99 core promoted (2026-11-24)

Latest instruction: measure RAM and promote, then continue. This is delivered.
[history/campaign/INSTALLED_RAM_ABI99.md](INSTALLED_RAM_ABI99.md) supersedes the candidate-only
status below. Current groups: `x/core-abi99-release/packages/`, key
`10965478d3a2c348c22d2dea8e6ac51d`, core701169 + pilot295145 transport bytes.
The global `packages/core-contract.json` now freezes ABI99/ModCtx400,
State2278/Unit116/Work37790/FSV9 Save4684,29 images, zone9118/companion4132.
Actual TTPack64725 leaves211 bytes. Actor42/depth18488 and C2 remain.

Actual installed Titanium free/max: Orbonne2420/2414, Gariland1420/1414,
Zeklaus13 diagnostic436/430 bytes, including530 bytes of logging storage.
These are settled snapshots, not all-action/future-map minima.16KiB remains
unpassed and difficult cache shrinking stays deferred. All battle allocations
are returned to the supervisor. Pilot Save/Continue and wide13-unit state,
rotations and exit pass without screenshots. Live user PID662887 is untouched;
private sessions/displays are stopped.1267 manifest checks/1256 distinct
protected files retain hashes and mtimes. No commit/push was requested.

The first candidate failed an actual wide allocation despite58376 total free:
its largest block53948 could not hold scene/Work54334 plus overhead. A narrow
bootstrap scene was pinned beside the actor cache. Bootstrap now defers the
scene allocation until the first descriptor is known. Only RESOURCES26 changes
among the images; cold resident setup changes too. No extra retained allocation,
new ABI/layout or cache cut. PC/sanitizers rerun13403 map/allocation checks and
ordinary pilot flows; durable saves match. Package checks42/1023 pass. Repeated
native Zeklaus13 CPU peaks remain339962/356832 exactly; unchanged hot-path and
complete8852-frame native fight evidence is reused. Evidence: `x/wide-ram/`,
particularly `verification.json`, fixed builds/checks and both `*-fixed/ti/`.

`make core-contract-check` and pilot targets default to the promoted groups;
new packaging defaults to `x/build-packages`, preserving old `x/packages`.
Chapter-only packaging reuses this promoted core. The updated archive plan
counts352px Zeklaus and has17623 bytes of dated planning margin, with the two
depth adaptations still open. Next: Sweegy/Fovoham depth fixes, source Chapter I
encounters/scenes and five field formation doors. The pilot is not full Chapter I;
Zeklaus still uses borrowed Gariland actors. Do not promote the earlier
`x/wide-opt/final` groups or overwrite any historical proof tree.


## Human rendering and HUD priorities1/2 delivered (2026-11-23)

Latest instruction: "go1 puis2". [RENDER_OPTIMIZATION.md](../../campaign/RENDER_OPTIMIZATION.md)
supersedes the failing CPU status below. Zeklaus ordinary hard gates now pass:
12 units board/rotation replay peaks331842/327594;13 units339962/356832.
Gariland13 peaks281086/325234. These exclude the existing cold-load/animated
turn classification; thresholds/classification were not relaxed. The tightest
selected margin is3168 cycles, not certification of every future formation.

Humans bypass monster dispatch and reuse their unused monster-cover scratch
for composed rows (`unit_blit.inc`, owner3, word-aligned after its odd start).
Cover regeneration/monster transitions invalidate it; oversized poses, flashes,
water, loot and side clipping retain a fallback. Warm rows blit in pairs. One
render's prepared-pose mask avoids repeating resolved queries, validates the
remembered actor-entry key and never marks a decode-budget-deferred target.
The mask is cleared around the draw pass and at chapter init. No cache shrink,
new heap block or Work growth; two resident bytes hold this transient mask.

Menu/Act camera centring stays resident, avoiding BEATS/RESULTS image churn.
Cold window preload is a separate portable HUD quantum; Math keeps immediate
feedback. Enemy/Guest labels are made separately (`tag_ok`:0/2/1). Actual
human row misses are budgeted before HUD work; warm discount is conservative.
Settled artwork is unchanged; HUD/cursor preparation may finish earlier.

Cold FMB1 validation moved from resident to PARTY16 to fit the program. ABI99
reuses the context union (400 bytes); signature9615. State2278/Unit116/
Work37790/FSV9 Save4684, actor42, depth18488, zone9118 and companion4132
remain. All29 images are rebuilt. Final private groups: `x/wide-opt/final/`,
key `2eea5b271e52aee7272fc26f65b6faa0`, core701247 + pilot295145 transport;
TTPack64727/64936 leaves209 bytes. The candidate contract is a snapshot only;
accepted ABI97 groups/global contract and all old proofs remain untouched.

Verification:1362 row-oracle checks PC/sanitizers/68000;57 actor-cache checks;
24 baseline/current-sanitized replays with8640 equal states and4756 equal
settled pictures;13403 map/allocation checks reused where unchanged. Selected
12/13 native replays pass CPU/picture/identity gates. Full pilot ordinary
fights/towns/Formation/save/continue/defeat/retry pass PC/sanitizers, with the
same Gariland4684-byte save SHA c37b0544... . One native Gariland fight completes
8852 frames without God/skip, saves the same bytes and releases every buffer.
The three final pilot saves also equal the prior pilot. Package checks42
host/1023 C pass.25 module images match ABI98 after signature normalization;
AI0/TARGETS12/PLANNER24 have compiler changes and PARTY16 gains validation.
Evidence under `x/wide-opt/`: `final-render12/`, `final-render13/`, `gariland13/`,
`pc-final/`, `map-check/`, `pilot/`, `package-check/`, `final/contract/`.
Earlier rejected experiments are retained; no new emulator run or commit.

Next: selected installed-RAM milestone for the wider candidate, then remaining
map depth fixes and source Chapter I encounters/scenes. Do not reopen the
difficult16KiB/cache-shrinking hunt. Preserve the live emulator and1267 old
proof/unrelated hashes and mtimes. Only two story battles need13 units per
the user; keep support13 and exercise12 as the common population.

## Twelve-unit CPU comparison (2026-11-23)

The user asks for the top three360k optimization opportunities and notes that
only two story battles need13 units; most need12. Capacity remains13.
Measured12-unit Zeklaus: board mean349628/peak459576; rotation replay ordinary
mean346978/peak432130. Gariland12 peaks368002. All PC/native final pictures
and actor identities agree. Fewer actors alter deferred HUD scheduling, so
peak cost does not decrease monotonically. Candidate CPU gate still fails.
Component profiles prioritize unit rendering (~231k mean at12), then splitting
HUD/menu construction (~78k menu chunks, ~133k HUD-zone peak), then the smaller
scenery-transfer path (~34k mean). These are measured targets, not implemented
gains. See `history/campaign/WIDE_SCENES.md` and `x/wide-core/units-profile/`. No production
engine/package change or TiEmu run in this follow-up.

## Shared wide-scene core candidate; functional pass, CPU gate fails (2026-11-23)

Latest user steering: continue shared-core integration, still PC first. New
[history/campaign/WIDE_SCENES.md](WIDE_SCENES.md) supersedes the previous private-width-only
next step. The actual shared engine now supports per-map320/352px stride and
an independent16544-byte color cap, accepting old R4 and new R5 views. All four
views must agree;352x202 and mixed-width metadata are rejected at packaging
and cold load. Saved approved C2 pixels are unchanged. No new style vote.

Source candidate ABI98/ModCtx400 propagates stride/plane; State2278, Unit116,
Work37790, FSV9 Save4684, actors42 and depth18488 remain. RESOURCES10 handles
the validated scene/Work grow/shrink before resident Work binding, freeing
the old block first; failed growth clears the slot/capacity and supports retry.
Gariland retains53950 scene+Work bytes; Zeklaus uses54334, plus600 navigation.
Zone9118, graphics4132/cold reader3546 share one4132-byte companion block.
`mod_context` is deliberately out of line to fit the packer; cache capacities
are not reduced. Copy rows snapshot the fixed stride to avoid global reloads.

PC/ASan/UBSan pass13403 map/renderer/transition/failure/retry/reentry checks.
Four real-engine C2 pictures exactly match the approved static-width carrier.
Actual pilot ordinary fights/towns/Formation/save/continue/retry pass PC and
sanitizers; a complete native Gariland fight (8736 frames, no God/skip) writes
the same4684 bytes. A final PC route validates the final candidate groups.
Metadata/supervisor checks:42 host/1023 C, PC/sanitizers. R5 package accepted
with an explicit diagnostic continuation; a mixed-width view is rejected.
No source Zeklaus encounter has been authored: diagnostic actors are borrowed.

**CPU is not accepted.** Real68000 Zeklaus13-actor board/rotation replays match
PC checksums905C/1B90 but peak453064/459644 ordinary cycles, over360000.
Even later board frames peak432282. Gariland's source-matched HEAD reference
already peaks371372 (current372140); do not reuse older348k/353k reports as
current acceptance. `check_capacity_render.py --measure-only` records these
failures and still checks pixels/identity; the default assertion remains hard.
Do not promote/freeze/install this candidate until its ordinary CPU gate is
resolved. Installed RAM/free16KiB is also unmeasured. No new TiEmu work.

Private exact build: `x/wide-core/build.json`, core key
`bc4207f51d0d28695a6e587af826bd20`, core700342 + unchanged pilot295145 transport
bytes; actual TTPack64873/64936 leaves63 bytes. All29 images are rebuilt;
unchanged cold programs/art are reused from the preserved source group.
`build_wide_core.py` reproduces this candidate without touching the ABI97
release or global frozen contract. `contract/candidate-contract.json` is a
snapshot only. Core spec/headers describe source ABI98; accepted installed
ABI97/keyac1de6... and its exact saved groups remain in `x/chapter1-ready/`.

Evidence: `x/wide-core/accepted/` (final map PC/sanitizers), `pilot/` (PC/san
and native fight), `final-pilot/` (final groups PC), `wide-measure/`,
`narrow-measure/`, `reference-render100/`, `final-package-check/`, packages
and contract. Earlier failed native logs are retained. The synthetic default
package fixture has pre-existing stale service headers; use actual source
input as the final-package check does, rather than waiving validation.

Next: profile/fix actual dense rendering/update/cache CPU work, retaining C2,
all cells, actors42 and depth18488; then measure installed RAM for this width.
Keep the difficult16KiB hunt deferred. Sweegy/Fovoham depth fixes and remaining
source encounters/scenes are still separate. Preserve all1267 protected and
unrelated files' bytes/dates, the live user emulator and old proofs. No commit
or merge was requested for this candidate.

## C2 approved; full-width Zeklaus PC integration probe passes (2026-11-23)

The user approved **C2** and requested a reusable map-extraction skill plus
continued integration. This supersedes all pending-style notes below.
Canonical skill: `.claude/skills/fft-map-extraction/SKILL.md`, with the exact
recipe/evidence in `references/c2-pipeline.md`. CLAUDE's catalogue and the PS1
skill link to it; a local Codex discovery symlink points to this same directory.
Keep C2's light C tones, geometric ledges, thin white prop silhouettes and
source-material borders. Do not reopen A..E/F choices or generalize MAP076's
palette IDs to other maps. The skill validator passes.

`check_zeklaus.py` / `check_zeklaus.c` now test the actual battle engine in a
private352px/44-byte-row,188-row carrier. Generated include overlays leave the
shipping C headers, ABI97 and packages untouched. Saved approved C2 planes
are reused exactly; source terrain keeps its fixed256-cell layer stride.
Legacy fixture contour tables are hoisted once into private ffcu. This dry
arena needs a real empty WATER table: zero is an invalid descriptor pointer,
as the initial ASan run exposed and the fixture now fixes.

PC and ASan/UBSan (existing signed-shift exclusions) give identical logs:
all180 source cells in four rotations,176 stoppable, exact archive color/depth
decoding, camera/actor bounds and covers,16 directional inputs,8 animated
rotation endpoints, a real4-cell/30-frame movement and two full allocation
lifecycles.13,387 assertions, zero failures. No ordinary fight or source Zeklaus
formation is asserted: the11 Gariland actors are a labelled diagnostic roster.

Actual full-width depth:16880/17280/17088/17056 bytes, within18488. Four R4
raw banks:20737/20891/20981/20733 =83342 bytes, not group transport size.
One68000 compile of the actual native entry through the same private overlays
confirms State2278, Save4684, Work37790, scene colors16544, stride44, rows188.
Relative to Gariland's320x202 scene and150-node navigation: colors+384,
navigation+600 =984 bytes of buffer growth. This is not total installed RAM.
Twenty existing320px candidates still match the HEAD decoder exactly; a
serializer/row-span control is byte-identical. FSV9 and public ABI97 remain.

Evidence: `x/zeklaus-integration/latest/results.json`, `pc.log`, `san.log`,
`source/native-layout.s`, `arena/`, `C2-engine-four-views.png`. That sheet shows
actual PC battle output with diagnostic actors, unlike the earlier illustrative
Python sprite previews. Reproduce: `make zeklaus-check`; add
`ZEKLAUS_FLAGS=--native-layout` for the one layout compilation, no emulator.

Next: production support for coherent per-map width/stride/allocation across
all active maps, followed by bounded native CPU/RAM checks and matching package
rebuild if that interface changes. The private188-row build cannot replace a
core that must also load202-row maps. Blindly widening that global maximum to
352x202 would cost1616 scene bytes instead of384; do not claim it fits the
pilot's1504 free bytes. Preserve actor42/depth18488 caches, existing scene
allocation gains, FSV9 and old proof bytes/dates. No new installed/free16KiB
certification or TiEmu run. The user's live emulator and1267 protected/unrelated
files retain bytes/dates. Sweegy/Fovoham depth gates and encounter authoring
remain separate. No commit was requested for this lot.

## Sand/stone material boundaries added to pending review (2026-11-23)

The user additionally asked to mark the stone/sand border. New offline
`tools/map_material_review.py` derives52 top/top material interfaces from the
actual hash-checked mesh (sand palettes0/1, rock tops2/3/4), reusing the existing
visibility-tested1px ledge renderer. It excludes same-material seams, prop
cards, sky and existing cactus rings. No tile grid or runtime shader is added.

Private `x/zeklaus-materials/` holds `material-comparison.png`
(reference/C/C2/F1/F2 across four cameras), `C2-four-views.png` and
`F2-four-views.png`, all pinned in ti-view. C2 is the user's preferred C base
plus white cactus rings and material borders; F2 applies those borders to the
assistant's F1 mix. The assistant favors C2; this is not user approval yet.
Material masks change711/707/696/747 pixels by view, none outside their mask.
Same source geometry/terrain/depth/cameras/actors; both old review directories
retain bytes/dates. Shared comparison/full-sheet helpers gain optional
labels/titles; their default PNG output still matches the prior review exactly.
Results: `x/zeklaus-materials/results.json`; details in history/campaign/ZEKLAUS_REVIEW.md.
Await visual verdict before integration; the336px framing problem stays open.

## C/A preference and cactus-contour proposal pending (2026-11-23)

The user prefers C, then A, and requested the assistant's own render plus
outlines on protruding props (cacti). This does not approve a final new style.
`tools/map_preferred_review.py` reuses the exact mesh/raster/actor/camera data
and writes only `x/zeklaus-preferred/`: F0 retains a little more texture than C
(14/42/73 source-luminance percentiles), F1 adds a1px external white cactus ring.
The64 original palette9/page2 vertical-card triangles identify the four cactus
objects; no vegetation is invented or inferred from noisy four-grey textures.
Original depth clips hidden prop pixels and prevents rings over nearer surfaces.

Three sheets are pinned in the running gallery: `C-A-my-proposal.png`
(reference/A/C/F0/F1 across four160x100 cuts), `cactus-before-after.png`
(same64x64 patches at4x), and `F1-four-views.png` (complete map at2x).
The ring changes181/171/134/190 pixels by view, none outside its mask.132
previous review files preserve bytes/dates. No source geometry/terrain/depth,
camera/scale, original candidates, shipping banks or live TiEmu are changed.
There is no runtime contour shader or new native/CPU/RAM certification.
Results/hashes: `x/zeklaus-preferred/results.json`; details: history/campaign/ZEKLAUS_REVIEW.md.
Await the visual choice; the336px width problem documented below stays open.

## Zeklaus extraction / five-style review pending (2026-11-23)

After the prior delivery was committed/merged as10bb409, the user requested the
largest Chapter I map and five graphical proposals in all four orientations.
Work continues on `feat/fft-zeklaus-review`; unrelated Tenchu/root files and
the live user TiEmu remain untouched. No commit is requested for this new lot.

MAP076 Zeklaus is widest336px and has the highest dated13-map R2 estimate;
this is not a claim that it is worst in every final-R4/RAM metric. Only its
primary mesh/texture was read. Actual geometry:10x18/180 lower nodes,176 stop
cells, no unblocked upper,716 triangles. Full-width352px review art preserves
the entire mesh; all five proposals reuse the accepted source-camera convention,
same cameras and borrowed approved human sprites as illustrative scale fixtures.
Source textures, contrast+ledges, light sand, softened relief and ink are A..E.

The20 proposals are in `x/zeklaus-review/choose-A-E.png`; individual full maps
are `A-four-views.png` through `E-four-views.png`. All six are pinned in the
existing ti-view gallery for the user's choice. No style is accepted/integrated.
`tools/map_art_review.py` writes private output only, reusing matching hash-keyed
rasters; the only shared helper edit makes `isometric_style.project` use
`extract.SC_W`, preserving its320px result while supporting the352px review.

Follow-up: the user asked for the original as reference and supplied
adamrt/fft-software-renderer. New `tools/map_color_reference.py` adds
`with-reference-A-E.png` (color row plus the unchanged20 proposals),
`reference-four-views.png` and `reference/` images. Explicitly original disc
palette colors reconstructed without lighting, **not a PS1 screenshot**. Same
mesh/UV/projection/cameras and illustrative grey actor fixtures. Three channel
passes reuse `extract.render`; all four views retain exact geometry/depth and
recover the existing unquantized source luminance.46 previous verdict sheets/
R4 banks retain bytes/dates; `reference.json` records checks. Pin the new
comparison/reference instead of the old atlas; A..E full views stay pinned.
Upstream inspected at537d5718c4481b198ef26019df1e98d82250d5ac, not installed or
copied: useful independent PC parser/palette/light/camera reference, but its
own painter-sorting/lighting caveats prevent treating it as a PS1 oracle.
Details and source links are in history/campaign/ZEKLAUS_REVIEW.md. Style choice remains pending.

Actual candidates fit188/202 rows and16656/17056/16864/16848 ragged-depth bytes
against18488. All20 pass actual PC `core_view_rows` and exact color/depth decode.
Their four R4 banks total77056 bytes per style. **Current320px crop excludes one
stoppable corner center per view:**(9,0)/(0,0)/(0,17)/(9,17). This disproves the
earlier suggestion that a simple16px crop was already safe. Keep all terrain
and full art; adapt shared framing/projection after the art choice. Do not
silently shift individual actors, drop cells or resize fixed core capacities.

[history/campaign/ZEKLAUS_REVIEW.md](ZEKLAUS_REVIEW.md) records candidates, measurements and scope.
This is offline extraction/review, not actual battle/CPU/installed-RAM proof.
Await the requested user's A..E choice before further integration/benchmarking.
Next is actual PC framing/cursor/actors/navigation/cover integration of the
chosen treatment; only then decide the minimal native/hardware checks needed.
Sweegy/Fovoham depth and16KiB remain open. Preserve old proof bytes AND dates.

## Repository snapshot committed through ti-commit (2026-11-23)

The user requested committing the accumulated FFT delivery on
`feat/fft-bar-service`. Source commits are `4d2258c` (atomic archived saves and
VAT export), `8f4022f` (PC/TI interchange tool), and `ba7a2a2` (town services,
ABI97 core and pilot checks), followed by the documentation snapshot. Older
"uncommitted" and ABI96 status paragraphs below describe earlier checkpoints.
Keep Tenchu, root/user art, generated `.s` controls and ignored binaries/proofs
outside this delivery. Their working files and the live user emulator remain
intact; no new TiEmu validation is required for a git-only operation.

The commit check reruns PC/sanitizer save interchange in
`x/commit-check/save-transfer/` and verifies the frozen core with the project's
Python environment in `x/commit-check/core-contract/`. Existing ordinary-fight,
native interchange and installed-lifecycle evidence below remains applicable;
the recorded pilot/interchange source hashes match the committed files.

## Bidirectional PC / TI save exchange delivered (2026-11-23)

The user requested reusable saves between PC and TI for play and test setup.
`../tools/save_transfer.py to-ti INPUT.sav OUTPUT.89y --slot 1` wraps the existing
FSV bytes as `main\ffsave1`; `to-pc INPUT.89y PC_DIRECTORY` extracts the same named
slot. All three slots and the session are supported; groups require `--name` if
several saves are present. Existing outputs require explicit `--replace`.
No live variable, emulator or shipping group is touched. Full usage and limits:
[SAVE_TRANSFER.md](../../campaign/SAVE_TRANSFER.md).

Six focused host codec tests pass (all slots, FSV2..9 preservation, ambiguity,
safe replacement, corrupt envelopes/bounds and CLI errors). The actual shared
save reader/writer passes on PC and ASan/UBSan. One small selected68000 run uses
real `rt_ti.c`/AMS VAT I/O to load the PC slot1, atomically replace imported slot2,
export it and reload the result on PC under sanitizers. The real pilot's entire
4684-byte FSV9 remains equal, SHA
`a53b1daa495fe5396e97835a6c2e8206715645081d4da19d05d0425314776e68`.
An FSV8 control migrates equally through the production reader on both targets.
Evidence: `x/save-transfer/final/{results.json,pc.log,san.log,returned-san.log,
native/replay.log,native/ffsave2.89y,roundtrip.sav}`. Repeat with
`make save-transfer-check`, optionally `SAVE_TRANSFER_FLAGS=--native`; use a new
`SAVE_TRANSFER_OUTPUT` to preserve accepted proofs. The first native link attempt
missed the existing tilemap library; the corrected private wrapper links it.

This is portable **campaign saves at existing checkpoints**, not arbitrary
mid-battle snapshots: raw PC `.state` dumps are platform-specific and rejected.
The diagnostic `save_dump.py` now reuses the checked TI reader instead of a fixed
single-variable offset. No engine/save ABI, production memory or accepted visual
change; reuse existing hardware and full-fight evidence. No screenshots/TiEmu.
Chapter readiness priorities remain the maps, authored story content and fields
listed below; do not implicitly start a full battle-snapshot format or RAM hunt.

## Ordinary-combat end-to-end pilot accepted (2026-11-23)

The user requested a top3 and an end-to-end run of existing content, PC first,
then selected TI checks, with logs/memory instead of screenshots. This section
extends the lifecycle milestone below: those older wins used DEBUG skip; the
new run uses **real All allies menu inputs, ordinary AI/combat and held2nd**, with
`dbg=0` throughout, no God, no skip and no forged victory/save. Shipping core,
chapter, ABI97 and accepted graphics are unchanged. No new TiEmu instance was
needed; the user's session was untouched. No screenshots were generated.

`make -C games/fft/campaign pilot-e2e-check` now runs the actual supervisor and
cold title/scene/deploy/battle/world/management processes against matching groups.
Add `PILOT_E2E_FLAGS=--native` for **one** full Gariland68000 replay. Default output
is `x/pilot-e2e/latest`; set `PILOT_E2E_OUTPUT` to another private directory to keep
proofs intact. This is separate from the fast `pilot-route-check` DEBUG control.
Final evidence from this delivery is **`x/pilot-e2e/final/`**, not `latest/`.

Three cases pass on PC and ASan/UBSan: New Game through both ordinary fights and
world Save; Continue the completed pilot; defeat/Continue/retry (only defeat uses
an explicit zero-HP fixture). Canonical input/state CSV traces and all durable
snapshots match between builds. Start/end raw State dumps are retained. The same
campaign session then travels Gariland→Mandalia→Gariland with real map inputs,
buys twice/sells once, opens item detail, hires a real Office recruit, reads all
three currently available rumors (13 pages, longest10), checks the II/III service
locks, opens Formation, equips the purchased item, saves to slot1 and resumes.
The field's existing `Not ripped yet` response is asserted, not called a random
battle. Propositions/Fur trading and monster fights are not part of this pilot;
retain their separate prior service/monster evidence.

Observed ledger: Gariland's seven-person party and2000 gil become4500 gil after
the battle; the Shop costs150 net, the recruit1500, leaving2850 with eight units.
Two route legs advance the calendar fromJan1 toJan3. Ramza's EXP0→70 and Squire
JP173→270 survive Formation and Save/Continue. Formation swaps weapon19→1 and
returns the old weapon to inventory; every other SaveUnit byte stays unchanged.
Continue of the completed pilot preserves the entire final4684-byte Save.
Ordinary Orbonne completes in5025 controller updates and Gariland in8592 (the
runtime also counts real menu-input steps). CSVs record593/1045 state events,
including23/38 HP changes across eleven actors. These are state changes, not a
claim that every one is a separate attack or tactical walk.

The selected native test uses the actual engine with its29 installed module
images and the same real pre-Gariland Save. The controller waits for menu states
instead of replaying absolute PC frame numbers: PIC preparation has a different
cadence. It wins in8736 runtime frames; God/skip remain off, the atomic save is
committed and all owned battle buffers are released. **The full FSV9 Save equals
the PC fight's4684 bytes**, SHA
`c37b0544ac51bdcfa583c23c22ab35208c396ee45f85d3095173a08270cc7d4f`.
This is a native correctness/reentry run, not a new per-frame CPU-budget or
installed RAM measurement. Reuse the previous real Titanium hardware lifecycle
and1704/1504-byte free-memory observations;16KiB remains a deferred target.

The run exposed a test-runner limitation: `ti-cycles --save-dir` exported only
`SymAdd` variables, omitting an atomic replacement that rebinds an imported VAT
entry. It now also exports entries whose handle differs from the imported one,
without hot-path tracking or exporting unchanged banks. This does not track
arbitrary in-place edits of unchanged handles. The full native replay proves
that imported `ffsave` is exported and no unchanged input bank is; the existing
14-case atomic writer regression still passes. No game/runtime fix was needed.

Evidence: `final/results.json`, `analysis.json`, PC/san per-case logs, CSV/keys/
State/save snapshots, and `native/{replay.log,results.json,saved/ffsave.89y}`.
The failed fixed-frame control is retained as `native/fixed-frame.log`; do not
mislabel it as a game failure. Current core contract/key still verifies. Preserve
all previous `x/chapter1-ready/` and `x/town-complete/` proof bytes/dates.

Next priorities are the future-map memory/depth/width gates, remaining story
maps/scenes with their bindings, then field formations and whole-chapter replay.
Do not rerun the whole native suite or start a difficult RAM refactor implicitly.


## Requested readiness steps1–3 completed within measured limits (2026-11-23)

This section supersedes the ABI96 package/installed-status figures below.
Branch is still `feat/fft-bar-service`, uncommitted. Do not commit/revert the
unrelated Tenchu/root/user files. The user requested PC-first checks, selected
native checks only, and a bounded RAM search; difficult recovery remains deferred.

### Repeatable actual pilot on PC

`make -C games/fft/campaign pilot-route-check` runs `check_pilot.py` against
`PILOT_PACKAGE_DIR` (default `x/chapter1-ready/packages`). It extracts the matching
installation groups into temporary directories and drives the actual `fp_story`
supervisor plus cold title/scene/deployment/battle/map children. Three cases pass
on PC and ASan/UBSan with identical saves/routes: New Game through the pilot and
world Save; Continue a completed pilot; Continue pre-Gariland, defeat, Continue
again, retry and world Save. Deployment fills five legal tiles; real results and
guest persistence run, existing slot2 bytes stay intact. The driver snapshots the
real pre-Gariland save. Battle wins use the **shipping DEBUG skip**, and defeat
is an explicit zero-HP fixture; this does not certify normal full combat or the
unripped chapter. Native deployment logs now record slot/tile/facing/count.

Final evidence: `x/chapter1-ready/pilot-release/results.json` and per-case logs,
not the older `pilot/`, `pilot-final/` or `pilot97/` intermediate package runs.
No scene art, portraits or accepted menu/glove visuals were changed.

### Real installed Titanium: two failures found and fixed

A private container/display/profile (`tiemu-chapter1-ready`, Xvfb`:100`) loaded the
actual matching core and pilot. The user's container `tiemu` (PID662887, started
2026-11-22T21:38:27) was never restarted or sent keys. `private_ti.py` scopes every
operation to the private PID/display; only that instance is stopped at the end.
Original profile/state/image files and all old proofs retain bytes AND mtimes.
The base's old `heaplow` diagnostic and HOME history were cleared only in the
private profile before launch; the optional512-byte tilog ring remains installed.

1. The combined7264-byte companion made navigation allocation fail. Graphics
   image27 (4128) and a new cold Save reader28 (3542) now share **one preallocated
   4128-byte block**, saving3136 RAM bytes. They never nest. Switching the owner
   invalidates the fast body context/entry; warm graphics keep their fast path.
   No play-time allocation or measured actor/depth cache reduction was added.
   A selected68000 test performs three reader→graphics/body→reader cycles while
   preserving the caller's zone:22 checks,0 failures, digest272.
2. AMS3.10 archives a variable with BOTH archived and locked flags (`0x0208`);
   unarchive clears both (`0xFDF7`). The opt-in atomic writer now rejects only an
   unarchived manual lock before allocation, unarchives/re-fetches an archived
   symbol, then requires both flags clear before rebinding. Its new handle is
   filled before touching the old one. Real New Game/progress/slot replacement
   succeeds. `ti-cycles` now models the observed two-bit archive behavior;
   the selected actual VAT regression passes14 checks,0 failures. It includes
   preserving an explicitly locked unarchived save. No power-loss claim.

The installed final build ran New Game, scene skips, Orbonne, Academy, five-unit
Gariland deployment, Gariland, real result/aftermath/save exits, the world map,
Save slot1, clean exit, reopening the title and Continue directly to the world.
Both `ffsave` and `ffsave1` are actual archived FSV9 payloads (4690 including
six-byte trailer), byte-identical, with flags0/1 and persistent guest Delita/id4.
Their payload SHA is`e3a833825027d042696c9c798db0a38c945c36444427103ea8661e1402df765c`.
Hardware wins also use DEBUG skip, not an ordinary-combat oracle. No screenshot
was needed. Final metadata and all four module bank bytes were read back from
private Flash and compared with the final groups.

| Installed command-window RAM, diagnostic ring present | HeapAvail | HeapMax |
|---|---:|---:|
| Orbonne |1704|1698|
| Gariland |1504|1498|

The same run returns185746 free/max65520 between all first-route children;
reopening from HOME starts185662 after AMS's84-byte history growth. This is a
bounded lifecycle observation, **not16KiB free, a whole-battle stack/peak test or
full-envelope/future-map certification**. A larger navigation graph may need more
RAM than this margin. Keep this explicit and do not silently shrink caches or
start a difficult RAM refactor under the current task. Earlier14KiB/16KiB planning
figures are not measurements of this installed release.

RAM telemetry is one-shot `DBG_HEAP` (bit4), consumed while rebuilding a command
window, with no ordinary-frame heap scan. In PIC/whole-program builds GCC4TI
incorrectly inlined a static variadic logger, dropping its arguments. A local
`noinline` declaration fixes the real stack call; its local C output callback
avoids external relocations. The final numbers agree with the AMS3.10 ROM's
free-list contents. The earlier `battle heap free0 max103760` is an invalid
intermediate diagnostic, never evidence. No hand-written ASM was introduced.

Final native evidence: `x/chapter1-ready/native-check/{shared-final.log,atomic.log}`
and `ti/{orbonne-final.log,gariland-final.log,world-final.log,continue-final.log,
final-results.json,installed-bytes.json}`. The private route scratch driver needed
a resume at Academy because a completed Orbonne had already exited while the
driver polled its state; this was a driver race, not a game failure. Do not restart
the live user emulator to repeat these observations. `private_ti.py start` copies
the protected base profile into its own directory; it never edits the original.

### Frozen core and revised archive plan

Final matching groups are `x/chapter1-ready/packages/fft-core.89g`700091 and
`chapter-01.89g`295145 transport bytes; key`ac1de6c7a4d71264d1bee76df06f489d`.
Native contract: **ABI97,29 images, State2278/Unit116/Work37790/ModCtx396,
FSV9 Save4684**, signature`0x2389`, zone9114, shared companion4128/cold reader3542,
actor cache42/depth18488 unchanged. Actual TTPack input64833 leaves103 bytes.
Module shards are51364/50806/51310/49552 bytes with cuts7/14/21.

`packages/core-contract.json` freezes exact core SHA/key, every shared variable,
public interface hashes, native layouts and ownership/envelope. Run
`make -C games/fft/campaign core-contract-check`. Changed layouts/core bytes fail;
explicit review/rebuild/refreeze is required for a new interface. Chapters remain
matched data-only packages, pooled resources and no saves/configuration. The
packager rejects executable chapter members. Negative checks cover contract drift,
invalid per-map row budgets, archive overflow and remaining depth gates.

The dated13-map/20-battle/20-scene plan now uses cached source row bounds plus8
allowed authoring rows, capped202. This is a declared content budget, not approved
artwork. Projected chapter1845016 versus1869733 allowance leaves**24717 bytes**;
core stored699195 excludes transport headers, with131072 Flash/VAT reserve retained.
Other content estimates remain dated; the full chapter is not built. The budget
command deliberately exits1 for two unresolved depth estimates: **Sweegy/map74
19304 (+816)** and **Fovoham/map72 19176 (+688)** versus18488. **Zeklaus/map76
still needs336→320 width cropping.** Resolve and visually review these during
content authoring, not by raising fixed capacities or treating a crop flag as proof.
See `history/campaign/CHAPTER1_ARCHIVE_PLAN.md` and `x/chapter1-ready/archive/projection.json`.

### What is next

Rip/author the remaining Chapter I scenes and maps with shared resources and
explicit source event/rumor/choice/guest bindings; populate the five field doors
(currently0, not ripped), then replay/assemble the whole chapter. Accepted monster
animations and one readable palette per physical human/monster model remain.
The current pilot/contract is ready for that work; whole-chapter installation,
future map RAM and16KiB free remain open gates. Do not rerun the full old TI suites.
All1255 protected files checked unchanged (bytes+mtimes), including the entire old
`x/town-complete/`, production banks/groups, user saves/ASM and original TI profiles.


## Playable town services delivered (2026-11-23)

This section supersedes the private-backend queues below. Both requested town
services are integrated: **Propositions and separate poach stock/Fur Shop**.
Do not repeat their source census or reopen accepted visuals. Branch remains
`feat/fft-bar-service`, uncommitted; unrelated Tenchu/user files stay untouched.

- `proposition_ui.inc` is an actual mode of `manage.c`, scenario100 (101 after
  a failed native save), with the accepted Bar A/real unit sheet/team list.
  Home/list/source descriptions/worker selection/duration/final No-default
  confirmation/active jobs/recall/origin-town reports/one-shot collection work.
  All96 original descriptions and77 reward names live in FPT1. Reuse the common
  grey reader, dialogue/portrait, menus, animated glove and War Funds.
- FSV9 is4684 bytes, preserving every FSV8 offset. Tail:402-byte missions,
  256-byte stock,2-byte generic-identity bitmap. FSV2..8 migrate with no
  invented job or retrospective poach credit. Office recruits explicitly set
  generic identity. Legacy conversion certifies only representable pilot/Office
  human models; future fixed identities must call `save_generic_source`.
- Away workers cannot deploy, redispatch, change job/equipment/abilities or be
  dismissed. Roster reordering moves their indices; pending receipts block
  manual roster edits. Battle deaths compact both job participants AND frozen
  report participants/speaker. New regression covers a pending report surviving
  another battle and a permanent death before its worker in roster order.
- Completed route legs advance missions exactly once; idle/menu time does not.
  Frozen RNG/receipt is saved before display. PC failure rolls back in memory;
  native child returns2/3 so the supervisor reloads the committed save or shows
  failure, rather than treating a queued write as durable. `RT_SAVE_ATOMIC` is
  opt-in to these campaign frontends; the native writer allocates/fills first,
  unarchives/rebinds an existing symbol and preserves it on allocation/lock/
  unarchive failure. Real Flash fragmentation/power failure is not certified.
- Secret Hunt's post-impact consumer handles ordinary Attack and Charge (the
  existing Counter owner reaches it), keeps the one source loot draw and sends
  the result to `Save.poach`, cap255, never the bag. The actual battle save
  refresh preserves live stock instead of losing it when reloading the file.
  Fur Buy/Sell uses the common Shop renderer, separate stock and half source
  price, atomic funds/bag/stock changes, bag cap99 and stock cap255.
- Source service gates remain:075/Chapter II Propositions;0CB/Chapter III Fur,
  only Dorter9/Warjilis12/Zarghidas14 and a present unit's equipped/innate
  Secret Hunt471. Chapter `service_events` binds original events to one-based
  native flags; ffsv/FSV1 stores their zero-based indices. Missing=255/locked.
  **The Chapter I pilot intentionally binds neither event.** Test flags33/34
  are private injection bindings, not shipping progress.

### Current validation and package

`make town-service-test` passes11 actual PC and11 ASan/UBSan flows,10 identical
screens, Save/Continue-session reentry, dispatch/day/recall/collect, deployment
absence, Fur buy/sell/caps and failed replacement. Slots stay untouched.
Current rules/rewards regressions pass5018/1056 checks, with original source
availability and181 reward pipeline comparisons; new output is under
`x/town-complete/`, never the older protected proof directories.

Selected native checks (`check_town_native.py`, no emulator):397 migration/
metadata checks;75 supervisor/progress checks including service reload after
save failure and relocated archive pointers; actual compositor versus38400
oracle bytes;13 real native VAT writer checks; actual management worker/report
pixels equal PC (D496/D525) and full Save-state hashes. Additional PC/sanitizer
battle regressions prove actual save exit preserves poach stock, repeat exit
cannot duplicate it, and permanent death remaps pending reports. The pilot
results/Orbonne/monster flows pass81/14/81 PC checks with a preserved slot.
The unchanged cached-window modes pass189 PC reference checks. Two actual
13-actor static menu carriers use the matching ABI96 shards and pinned blitter:
PC/TI checksums7262/716D; ordinary peaks319576/310952 cycles, below360k.
Cold/turn peaks1639794/1641128 remain explicitly separate. Evidence is
`x/town-complete/menu-frame/`; this is not a new whole-battle or hardware sweep.

The source preferred-job out-of-bounds fallback remains the documented safe
participant-scan adaptation; no new retail replay claim is made for it or for
full Counter/Charge animations.

ABI96, ModCtx unchanged, Save4684,28 matching images/signature2288. The pinned
companion owns cached-window blit opcode252 without a zone switch. Zone9114,
companion7264, actor cache42/depth18488 retained. Against FSV8/zone8932/
companion5140, fixed requests grow2966 bytes plus256 transient save-stack bytes.
**16KiB and current installed peak/contiguous RAM remain unpassed.** Do not
shrink caches or restart a RAM hunt. Previous successful live boots are dated
baseline evidence, not certification of this new package.

Private coherent release: `x/town-complete/packages/fft-core.89g`699535 bytes +
`chapter-01.89g`295145 bytes; core key522698b3edc1e50102e6ef96b08662bf.
`package-check.json` verifies all28 image signatures and the common shard CRC.
`package-source.89g` is a build intermediate, never an install group.
All native frontends and launcher were rebuilt together; the final SAVE-only
change was re-exported without rewriting the other27 records. Old installed
banks/groups and the live emulator are untouched. The971-file bytes/mtime
snapshot in `x/town-complete/preserved.json` passes unchanged, recorded in
`preservation-results.json`.

### Menu request and next work

User-approved width is retained: Menu52px, Act34px for the reviewed Gariland
fixture, actual longest label+12 rather than cache width. `CHOICE_MENU.md`
now requires small side margins, mandatory animation and **one empty pixel**
before text at maximum right sway. The battle glove moves one pixel right to
follow `CHOICE_HAND_X`; its eight poses return after32 frames. Current pictures:
`battle-width/battle-menu-glove-final.png`, `battle-width/glove-final/menu-glove.gif`
and `services-live.png`, all under `x/town-complete/`.

Next is [history/campaign/CHAPTER1_READINESS.md](CHAPTER1_READINESS.md): repeatable PC pilot/
chapter route and release handoff, remaining Chapter I maps/scenes/field
formations, then assembled archive/full-chapter checks. The new package is
prepared but not installed. Keep portrait C/D/C/D, Bar reader A/campaign cue,
accepted monster animations and one palette per physical monster/human model.
No new combat-family queue or broad TI sweep.

## Propositions frozen rewards/settlement/rollback checked (2026-11-22)

**A remains accepted.** Read [PROPOSITIONS.md](../../campaign/PROPOSITIONS.md), especially the
new frozen-report section. `proposition_rewards.h` now implements score/base/
bonus/day scaling, reporting unit, owned24-byte receipts, origin-town one-shot
collection, capped gil/JP/tJP, packed completion/treasure/land dates, retry
counts, worker release and safe job compaction. `proposition_transactions.h`
rolls back preparation/RNG or settlement on a failed atomic whole-session
write, with a119-byte undo record instead of another4KB Save/heap allocation.
Do not reimplement/re-study these rules in the next step.

Private state is now402 bytes, including dates and receipt (not217 alone).
Private FPE1 scoring/reward bank437 bytes reuses the observed scoring/Faith
overlap. FPR1 remains4079 and byte-identical. **Actual FSV8/Save4024, active
banks/packages/ABI and installed groups are unchanged.** This is a reusable
backend and private4426-byte file proof, not a new campaign save format or a
playable Propositions route. Full Save/companion/module growth remains unmeasured.

`make proposition-rewards-test` passes1056 PC/ASan/UBSan assertions,181 original
pipeline comparisons, random-tier/preferred boundaries, real private-file
temp/rename failure, reload before/after collection, double confirm, caps,
multiple jobs and recall. ONE native executable agrees on244 selected cases,
digest54D3CF1E/state402; no broad sweep/emulator.563 older files keep hashes AND
dates, including all prior `x/propositions-rules/` and accepted review proofs.
Evidence `x/propositions-rewards/` pins runtime and fixture hashes; PC-only runs
reuse the native proof. Do not overwrite the older proof directories.

Source exception is explicit: its preferred-job fallback reads beyond the
participant list. Native safely scans assigned workers and retains the actual
`<61` threshold. Source comparisons disable that undefined fallback and exclude
matching cases; adapted boundaries are checked separately. The level lookup
also crosses the declared source table into Faith bytes: preserve the observed
31-byte span/alias, rather than inventing disjoint level tables.

**Next: mission descriptions and generic sprite-identity eligibility, then
append/migrate durable state into the actual Save and connect accepted A.**
Use the atomic saved prepare/collect adapters; freeze/save RNG+receipt before
displaying a result, and never award from a caller-supplied UI packet. Away
units must be excluded from deployment, redispatch, job changes and dismissal;
block roster changes during a pending receipt. Keep original II/III gates and
the uncleared16KiB target, existing caches and unrelated user/Tenchu dirt.

## Propositions rules/dispatch/day backend checked (2026-11-22)

**A is accepted**, recorded against the reviewed sheet hash in
`x/propositions-review/approval.json`; gallery marker cleared. Do not ask again.
The private backend in `proposition_rules.h` and source builder
`tools/proposition_rules.py` now provide all96 original rules/titles, eligibility,
atomic dispatch/fees, up to eight jobs/three workers, away lookup, daily progress,
recall, origin-town report readiness and safe roster remapping. See
[PROPOSITIONS.md](../../campaign/PROPOSITIONS.md) before continuing. No active frontend routing,
FSV migration, rewards or collection settlement is implemented yet.

Private FPR1 bank4079 bytes; packed backend217 bytes. This is NOT the final save
growth: collection/reward/date state and even layout still need design. FSV8/4024
and installed banks/groups remain exact. A private Save-prefix+jobs snapshot
round-trips funds, profiles, RNG and absence across reload, without modifying
the real campaign save. No reduction of measured caches or16KiB claim.

`make proposition-rules-test` passes5018 PC/ASan/UBSan assertions. Actual original
availability/unpack/zodiac/daily functions are compiled unchanged through a
narrow host environment:4704 availability decisions/96fees/36calendar boundaries/
12day comparisons agree. ONE native backend executable passes153 selected
boundaries, digest99BD7737/state217. Evidence `x/propositions-rules/`, source and
runtime hashes retain native evidence on PC-only reruns. No broad sweep/emulator.

Next: source-backed reward/collection fixtures and explicit generic sprite
identity mapping, then durable append/migration and the accepted A UI routing.
The rules accept an explicit eligible-worker mask; do not substitute type<2 for
the source identity test. Preserve returned-worker absence until origin-town
report/one-shot settlement. Do not enable Chapter II jobs in the Chapter I pilot.
Unrelated Tenchu/user files, old proofs, banks and installation groups stay.

## Propositions A accepted (2026-11-22)

Read [PROPOSITIONS.md](../../campaign/PROPOSITIONS.md). The new worker picker has two PC-only
proposals in `x/propositions-review/propositions-options.png`:
A retains the Bar room and separate Team list; B uses the Formation background
and includes jobs in the list. Mission detail and final confirmation are shared.
The actual management `plate_unit` draws both unit sheets. The user's reply
**A** accepts the Bar room and separate Team list, plus common detail/confirmation.
The approval sidecar pins the exact sheet hash; its gallery marker is cleared.
Proceed with A and do not ask again. B is a historical comparison only.
Keep the accepted C/D/C/D portraits and Bar reader A; those are settled.

Twenty-two PC/sanitizer pictures agree, full Save/file unchanged;459 protected
files retain bytes AND dates. Source record30 is the original Chapter II
Gariland job,600gil/8..11days; it is not enabled in the Chapter I pilot. Source
study now covers candidate restrictions, final-only payment, eight active jobs,
daily progress, recall and origin-town collection. No dispatch/away-state/timer/
reward/save extension is implemented. Backend source fixtures can proceed
independently of UI integration. See the source caveats
and next implementation steps in the new note; do not repeat the source census.

Shared factoring adds `dlg_town_says`, generic `town_reader` and common scroll
marks. Actual worldmap callers preserve the old output. New private proof
`x/propositions-review/shared-ui-check/` passes seven PC/sanitizer full-rumor
images, nine exact pilot pictures and ONE native long-title reader door:
F6D2/state150E9710/Save4024, cached70438 cycles. Native proof hashes include
dialogue/choice helpers. Prior proof directories, active banks/install groups,
emulator and unrelated user/Tenchu dirt remain untouched. No new native sweep.

## Chapter I rumor rules verified; Propositions next (2026-11-22)

Still on `feat/fft-bar-service`, uncommitted. [BAR_SERVICE.md](../../campaign/BAR_SERVICE.md)
now documents all six Chapter I rumor lifetimes. `tools/rumor_rules.py` decodes
the four original final assignment sequences:00C/progress1 enables0/1/2;
02D/8 retires1 and opens3;03A/10 retires0 and opens4/5;075/15 retires0..5 and
opens later6..8. All six texts are decoded: only King1 writes profiles8/9;
the other five have no durable effects. Do not repeat this source study.

Chapter `rumor_events` explicitly binds source event IDs to one-based native
completion flags; the pilot binds only00C ->2 and keeps its3264-byte bank
byte-identical. Later event producers are campaign authoring, not fabricated
progress from reading. The full4669-byte six-rumor fixture uses flags2/33/34/35;
the last three are TEST bindings, not reserved/active shipping flags. Packaging
validates the declared bindings. Missing opening events enable no new records.
The generator supports `--chapter-spec`; unchanged output keeps its dates.

`RUMOR_ROWS=3` retains the accepted list height and adds ordinary shared scrolling
for four active topics, preventing overlap with War Funds at y80. Source title5
is33 characters/124px; the existing name badge fits it exactly. The validators'
title bound is40; generation still enforces124px. No new renderer/style/art,
Save/ABI/heap growth, companion change or cache reduction in this follow-up.

`check_rumor_rules.py --native` passes: seven PC/sanitizer images, all six texts
over19 indexed pages, four source milestones/all43 locations, replacements,
scroll/wrap/back and durable reentry. Nine pilot pictures reproduce the old
Bar proof exactly. ONE selected native long-title/deeper-directory case agrees
in full pixels/state (F6D2,150E9710,Save4024); cached reader70438 cycles.405 older
files keep bytes AND mtimes, including the complete old `x/bar-service/` proof.
Evidence/new gallery sheet: `x/bar-rumor-rules/pc/rumor-transitions.png`;
native proof has its own runtime/bank hashes and can be reused on PC-only runs.
The real `fftmap_pc` builds. No emulator or installed-group operation.

**Next: reusable Propositions dispatch/away workers/day progress/one-shot return,
then poach -> separate Fur stock -> purchase/migration.** Preserve Chapter II/III
unlocks, existing shared menus/unit sheets, all C/D/C/D/A approvals and monster
animation validation. New screens need several proposals as requested earlier;
reuse existing panels before proposing another one. Source leads: event075's
same final sequence sets variable0x91=1 (Propositions, progress15); event0CB
sets0x90=1 (Fur, progress31). These are source assignment observations, not
implemented service unlocks yet. Chapter I rumor gate work is no longer the
first blocker; later scene flag bindings belong to content authoring. FSV8,
the pending matching full release rebuild and the unpassed16KiB gate below
remain. Do not revisit difficult RAM hunting or run a broad TI sweep.

## Playable Bar A, three original pilot rumors and FSV8 profiles (2026-11-22)

Current work is on `feat/fft-bar-service`, uncommitted. Read
[BAR_SERVICE.md](../../campaign/BAR_SERVICE.md) first. `worldmap.c` now routes Town -> Bar ->
Rumor list -> pages, with original source titles0..2, town mask0x1120 and the
existing post-Gariland flag1. LEFT/RIGHT/ENTER/2nd page; SHIFT/ESC unwind one
level. The reader and remembered cursor work on actual input, with cached
town pages and the accepted117/D/A appearance; no new visual decision needed.

Important source finding: rumor1's F5/F6 prefix unlocks Brave Story profiles8/9.
It is NOT wholly passive. Save now appends32 profile-nibble bytes: FSV8/4024,
migrating FSV2..7 and retaining all old offsets/calendar/RNG. Passive0/2 leave
the complete Save unchanged; only the two original profile writes dirty1,
survive exit/reload and are idempotent. The full Brave Story browser remains
separate. `save_profile_set` retains the source >=12 write guard.

Core art ffbr/FBR1 is6360 bytes, equal to the approved room and portrait.
Chapter-owned ffru/FRU1 pools the three source records and offline page offsets
from ffmg. Never copy a whole article into RAM. `../bar_reader.inc` is shared
with the old proposal; its accepted short picture remains byte-identical.
The10-page War article retains2549 bytes/68 lines. Native last-page cold draw
falls2979638 ->788818 cycles; cached reader70438, home76778. Cold transitions
remain outside the360k ordinary-frame budget.

`check_bar_service.py --native`: nine PC/sanitizer screens, four selected native
full-image/state doors,334 save/migration and59 supervisor checks pass.
267 historical bank/save/review files keep hashes AND mtimes; the final PC pass
checks271 including the four new development-bank files. Additional PC/sanitizer
title/management/deployment/battle-save regressions pass, including profile
tail preservation. No broad TI sweep or emulator operation. Evidence:
`x/bar-service/`; approved presentation sheet `pc/bar-service.png`.

RAM/compatibility: current core was ABI95 with42 actor frames and companion
5046/reserve5048 (not the old5376 reserve). FSV8 reader measures5140, so
`FFT_CORE_COMPANION_MAX` is5140 (+92 reserve); Save adds32. Do not shrink caches.
MOD_SIG automatically changes with sizeof(Save), despite unchanged ABI95.
Packaging declares FSV8/FBR1/FRU1 and the new owners. Existing installed groups
are not replaced; release requires matching frontends/battle/all28 images and
new core/chapter keys.16KiB free/peak remains unpassed, no new RAM hunt.

The real `fftmap_pc` entry builds; new development data ffbr/ffru bin/89y pairs
are available with archive attribute3. A private28-image export passes: zone8932,
companion5140; private packed map and battle compile. Installed groups and all
old proofs remain unchanged. Native evidence is retained separately in
`native-results.json`, with source/runtime hashes so a PC-only rerun reuses it.

Scope: only original progress1's enabled0..2 are certified, using the existing
PS1 `world/ram0.bin` and disc extraction. Later rumor conditions/quest effects,
Propositions and separate Fur stock/purchases remain. No Chapter I readiness
claim or full campaign rip. Next: extend the source availability/effect profiles,
then reusable Propositions and poaching/Fur transactions with II/III gates.
Keep all C/D/C/D, A and monster validations; unrelated Tenchu/user files stay.

## Bar reader A accepted; commit the validated visual lot (2026-11-22)

The user explicitly chooses **A: black text on the wide grey panel**, and
requests `/ti-commit` if the town-service work checks out. Record A as settled:
left list, shared command-style grey reader, campaign3x2 blinking prompt,
no numeric counter, selected Bar owner117/D. The old B comparison is not the
default and no new visual vote is needed for these accepted elements.

`preview_town_services.c --bar-a` and `check_bar_a.py` add a bounded PC proof
on the original third WLDMES article.2549 bytes/68 wrapped lines/10 pages are
preserved in order; the short page exactly matches the preceding accepted A
frame.33 PC/sanitizer screens agree, with first/final-page blink differences
confined to(151,91)..(153,92), and exact32-frame return. Complete Save unchanged;
200 prior bank/save/review files keep their bytes and mtimes. No native sweep,
emulator, active bank, ABI/save or installed group changes in this follow-up.
Evidence and the approved sheet/GIF are in `x/bar-reader-a/`. Reproduce with
`rtk proxy tools/pyenv/bin/python games/fft/campaign/check_bar_a.py`.

**Do not report all city services complete.** The Shop and Soldier Office are
functional and their focused tests passed in the preceding lot. The Bar still
needs its actual worldmap route, original titles/town/story eligibility and
real input/persistence. Propositions and the poaching -> separate Fur stock ->
purchase/migration path also remain. The user was told this distinction before
the visual lot's commit. Next is implementation of the accepted Bar A, not more
presentation alternatives or a Chapter I content rip. Preserve chapter unlocks,
C/D/C/D portraits and the untouched installation groups. Details:
[history/campaign/TOWN_SERVICES_REVIEW.md](TOWN_SERVICES_REVIEW.md).

## C / D / C / D accepted; original Bar has graphical paging (2026-11-22)

The user selected C/D/C/D for Shopkeeper114, Guildmaster115, Fur Merchant116
and Bar owner117. `town_service_assets.py` now owns the one shared conversion
and explicit selection; `shop_scene.py` uses the source-correct reader. The
active `data/ffsk.bin/.89y` pair is updated for the three existing rooms.
FSK4 remains8368 bytes with exact original room payloads and directory offsets.
The fourth selected face is used in the Bar prototype; no shipping Bar route
or rumor save state is added yet. All24 review records and the four selected
screens reproduce the accepted evidence exactly.

The user asked whether original long Bar texts display page numbers. The
original init/render/input/scroll-indicator routines show graphical prompt,
up/down and scroll-thumb windows, **no numeric counter**. Both preview styles
now use the campaign's exact3x2 blinking indicator via shared `dlg_continue`
in `dialogue_box.inc`; `beats.inc` calls the same function with unchanged
readiness/coordinates/colour/phase. A fully displayed final page shows the
same ready-to-advance cue. No invented page-number UI remains in the preview.

New private proof: `x/town-services-accepted/` contains selected portraits,
the corrected reader sheet/GIF, production bank and before copies. Run
`rtk proxy tools/pyenv/bin/python games/fft/campaign/accept_town_portraits.py`.
38 PC/sanitizer screens match; blink differences are exactly3x2 and first/final
pages return after32 frames. Actual map service tests pass PC/sanitizers;
campaign dialogue preserves all words over37 pages/35 beats.147 previous
input/review files retain hashes and mtimes. No native sweep, live emulator,
ABI/save change or installed package replacement was performed. Rebuild the
core/package at the next release for these source/data changes; old groups
and their keys are intentionally preserved.

Approval sidecar: `x/town-portrait-contrast/approval.json`, tied to the exact
reviewed sheet. Both old portrait and Bar comparison decision markers are
cleared; pictures/results were not rewritten. The user's choice specifies
contrast and paging policy, not an earlier A/B reader-layout letter. Continue
the actual Bar route and source-filtered rumor/persistence work next, then
Propositions and Fur stock/migration. Do not reopen the accepted portraits or
the existing campaign cue design. See [history/campaign/TOWN_SERVICES_REVIEW.md](TOWN_SERVICES_REVIEW.md).

## Four town faces accepted; five contrast treatments to choose (2026-11-22)

The user's follow-up accepts the speaker identities but dislikes the contrast
and asks for all four faces in five different treatments. The new decision is
`x/town-portrait-contrast/portraits-five-contrasts.png`: column0 is the exact
preceding control, A natural, B balanced, C deeper, D crisp, E midtone dithering.
Each row shows a6x portrait and its actual1x screen. The previous portrait
comparison's decision marker is cleared; its files/evidence remain intact.
The separate Bar A/B letter is not specified by the user's general approval.

Run `rtk proxy tools/pyenv/bin/python games/fft/campaign/review_town_portraits.py`.
Twenty-four PC/ASan/UBSan screens match. The source faces, sampling, contour,
transparency and scene are unchanged; differences stay inside the face.113
input/review files retain hashes and mtimes; complete Save unchanged. The new
`--portraits` door is PC review only. No shipping bank, runtime, TI check or
save schema changes. Keep the task branch open and wait for A..E (one common
choice or per speaker); then integrate the selected records. Details and
source/treatment/proof hashes are in [history/campaign/TOWN_SERVICES_REVIEW.md](TOWN_SERVICES_REVIEW.md)
and the new `x/` directory. Do not rerun the source Bar/rumor study for a
palette choice or reopen the accepted identity selection.

## Town services next: correct portraits and Bar A/B ready (2026-11-22)

The user explicitly moved readiness work to town services and requires the
shared design system, correct speaker portraits and several proposals for
new screens. [history/campaign/TOWN_SERVICES_REVIEW.md](TOWN_SERVICES_REVIEW.md) is the current
entry point. The original two gallery decisions were
`x/town-services-review/portraits-before-after.png` and `bar-options.png`;
the follow-up above supersedes the first.
Do not integrate or benchmark these changed pictures until the user decides.

The correct source faces are114Shopkeeper,115Guildmaster,116Fur Merchant,
117Bar owner. The shipping8/12/9 are wrong story faces. The review fixes the
WLDFACE interpretation: four256x256 pages, forty32x48 faces each, their own
CLUTs. A private FSK4 copy replaces only the portrait records; every existing
room byte stays identical. `tools/town_service_assets.py` holds the reader.

The Bar's original room is **WLDBK set0**,256x240 raw BGR555,60 sectors; sets22
and23 are other styles. The old claim that it had no source picture was wrong.
The proposed unscaled crop keeps the owner and Ramza without moving actors.
The preview uses the actual town `says` and shared dialogue/menu/War Funds/
font-wrap functions. A offers a left list and wide reader; B offers a centered
list and dialogue over the room. The first source rumor's full prose is used,
but topic labels/availability are review fixtures, not source-certified gates.

Run `rtk proxy tools/pyenv/bin/python games/fft/campaign/review_town_services.py`.
PC and ASan/UBSan PNG hashes agree; complete Save unchanged;78 bank/save bytes
and mtimes preserved. No shipping bank, save schema, runtime, ABI, package,
native fixture or live emulator changed. Results/provenance are private in
`x/town-services-review/`. The gallery remains running at port8000.

Next, record the user's choice and integrate portraits/the selected Bar
presentation. Then source-check rumor titles/location/story variables and
implement real list/detail/pagination/back/durable effects, followed by
Propositions and the Fur stock/migration/purchase loop. Keep original unlocks
(rumorsI, PropositionsII, FurIII) and PC-first validation. In WLDCORE,
0x80096A4C points to the masks at0x800970AC; do not serialize the pointer table
as rumor masks. The adult monster flow below is already delivered; older
readiness text claiming selectors still reject alltype3 was stale and is
corrected in the current readiness queue. The16KiB target remains unpassed.

## The type-3 veto is lifted: a grown monster deploys and fights (2026-11-15)

A player's grown monster is now an ordinary party member. The four gates are
gone -- `party_next` and the saved-deployment validator in `save.inc`, and the
placement restore and `deploy_place` in `campaign/deployment.inc` -- and the
egg exclusion stays exactly where it was (`deploy_place` still refuses one,
note 6, now worded "An egg cannot fight").

Two guards replace the blanket veto, so a monster can never fall back to the
human 16-column lookup: `ACTOR_SHOW` passes only objects and humans to
`unit_frame`, and `draw_unit_covered` leaves a monster no bank can draw with
its markers alone instead of a human frame. In practice it never happens,
because the chapter now ships **all sixteen appearances** rather than the ten
its own encounters place: the player may breed any family. They are 135,566
bytes over three banks (`MB_BANKS` is 3, `ffmb`/`ffmc`/`ffmd`), and monsters
cost 149,573 bytes installed in all. Those banks are identical for every
chapter, so they belong in the core package; moving them there is the
packaging step and is not done.

Proofs. `campaign-monster-formation-check` passes with 87 checks: an adult
monster placed on a legal free cell is accepted with no note, an egg is still
refused. `check_monster_body.py` adds seven PC-only party checks (kept out of
the shared digest so both CPUs still agree): `party_next` now returns the
monster slot, `saved_unit_load` builds it with gfx 255, and
`monster_body_of`/`monster_body_active` hand it to its bank. The 35 shared
checks and 19 screens stay 97E50FE8 on PC, ASan/UBSan and the 68000; the four
13-actor board checks keep 0546/ECF7/A87E/AA26; eggs, save, status and scene
tests pass.

## The shared save fixture, repaired (2026-11-15)

`check_flow.py`'s `fixture()` emitted an FSV3 save of 3,138 bytes while `Save`
is FSV7 of 3,992, so every consumer patched the difference back on by hand and
`check_flow_battle`'s raw `rt_load` failed at its first assertion. The
generator now emits the current format outright -- the FSV3 body, then the 66
discovery/raw-current bytes, an all-zero guest block, day one of year one with
no egg, and `save_world_init`'s seed -- and its callers take it as it comes
instead of relabelling it:

- `check_flow.py` writes `fixture()` as `initial`;
- `check_monster_battle.py`, `check_guests.py`, `check_chains.py` and
  `check_objective_runtime.py` drop their `b'FSV4'/b'FSV5'/b'FSV7'` prefixes;
- `check_eggs.py` and `check_egg_native.py` take `fixture()[:3918]`, the shared
  prefix, and keep writing their own world tail with its deterministic seed.

Four checks that were failing before any of this work now pass:
`check_flow.py` (81 + 14 checks), `chapter1-monster-battle-check` (382 + 425 +
330 checks over three seeds), `deploy-test` and `manage-test`. `deploy-test`
only needed its size assertion moved off the FSV6 sum to `sizeof(Save)==3992`,
as `test_world_save.c` and `check_guests.c` already state it. `manage-test`
needed `x/check/ffsave_won.sav` regenerated -- the one on disk was an FSV4
party of five from an older run -- after which the Chemist recruit the test
reads sits at slot 3, not 1; every other expectation (Ramza level 2 as a
Squire, 51 HP, the Chemist's 169 JP) still holds untouched.

`check_title.py` was failing too and is fixed here: it asserted the slot Save
writes still starts `FSV5`, and compared a snapshot stripped of `discovered`
against a fixture that did not have the field. Both sides are now stripped and
the magic is FSV7. 22 PC/68000 cases pass.

Also green after the change: `check_eggs.py` (90), `check_strikes.py` (251),
`check_guests.py`, `check_objective_runtime.py`, `check_equipment_save.py`,
`check_affinity.py` (1,883), `check_hands.py` (197), `make test`,
`campaign-monster-formation-check` (87) and `check_monster_body.py`
(97E50FE8, 35 + 7).

### The two PC/68000 divergences were the harness, not the code

`check_flow_menus.py`'s `flowdep` and `check.py --menus-only`'s `manage` ran a
PC build that saw more files than the 68000 build. Both are fixed and both now
pass.

**Missing banks on the 68000 side.** `management_init` nulls `bank` when
`ffeg` fails `egg_art_valid`, and `worldmap`'s `game_init` nulls its own when
`ffwb` fails `world_rules_valid`. The PC gets both through `data_links`, which
symlinks every `*.bin`; the TI runs were handed an explicit bank list that left
them out, so `game_update` took its `if(!flowbank||!bank||!save.n)` exit on
every frame -- 40 frames of input changed nothing, and `update` cost a constant
292 cycles. Instrumenting the 68000 build printed `flowbank` set, `bank` null,
`save.n` 7, magic `FSV7`: the save was never the problem. Adding `ffeg` and
`ffma` to the `manage`/`flowdep` lists and `ffwb` to `worldmap`'s turned
`checksum 1538 state da5d23d3` into the PC's own `EDD0 / 20A22386`.

**The opening's historical view controls leaking in.** `scene.c` falls back to
`resource_file("ffov0")` for its contour art when `ffcu` has no tail. `ffov0`
is an *opening* bank that the campaign package does not ship, but
`data_links`'s default links `opening/data` as well, so the PC drew contours
the 68000 could not have. With those four `ffov*` files removed the PC gives
`0328 / 0x1100` -- exactly the 68000's numbers. `check_flow_menus.py` now links
this chapter's data only, which is the set the TI run is given anyway.

`check_flow_menus.py --deployment-only` passes **15** PC/68000 input, pixel,
state and save replays, and `check.py --menus-only` passes **23**.

### The campaign's scene replays are vacuous: loose `data/` is not package-shaped

Removing the `ffov*` leak exposed the rest of it. `check_flow_menus.py`'s
`flowcin` cases now agree pixel for pixel and state for state on both CPUs --
at `checksum 0328`, which is the screen that reads **"Missing scene set"**. The
state never moves: 0x1100 at frame 30, at 1,600 and at 12,000, and no save is
written, so the `flow==1` assertion fails.

`scene.c`'s `game_scenario` rejects the set when `!contour_gfx`. It looks for
the engine tables in `ffcu`'s tail, then falls back to `ffov0` -- the
*opening's* first view. `chapter_files.inc` (the battle path) falls back to its
own `views[0]` instead, which is why battles were unaffected. In the loose
`data/` directories the tail sits in `ffgv0.bin` / `ffov0.bin`
(`contour_assets.py --attach data/ffgv0.bin`); `tools/chapter_resources.py`
`shared_contours()` hoists it into `ffcu` **only when a package is built**. So
loose campaign data has no contour tail anywhere `scene.c` looks, and the
opening's own data happens to work through the `ffov0` fallback.

Verified: rebuild `ffcu.bin` with `contour_tail`/`shared_contours`'s own layout
(base, pad to even, the tail from `ffgv0`, `FC02` + the three offsets) and the
Academy scene runs -- `checksum CC9A state 15A0` at frame 30, ending at frame
**534** with `flow == 1`, which is exactly what the `academy()` callback wants.

This also meant `check.py`'s own `scene` cases (`narration`, `chapter`,
`academy-complete`) had been passing vacuously on both CPUs: they compared two
"Missing scene set" screens.

**Fixed in the harness, not in shipping code.** `check.py` gained
`shared_contour_banks(dest)`: a folder of symlinks to this chapter's banks with
one real file, an `ffcu` rebuilt exactly as `shared_contours()` builds it
(base, pad to even, the tail from `ffgv0`, `FC02` and the three offsets), plus
its `.89y`. `check.program` takes a `bank_dir`, so the 68000 run is handed the
same bytes. Only the scene replays use it; the battle replays keep loose
`data/`, where `chapter_files.inc` still falls back to `ffgv0`. `scene.c` is
untouched -- its `ffov0` fallback is the opening's own and stays out of the
campaign's path now that nothing links the opening's data in.

**Deliberate reference change.** The three `scene` cases move off the vacuous
`0328`: `narration` CC9A, `chapter` 64AE, `academy-complete` runs to its end at
frame **534**. The pictures were reviewed: the narration caption over the
chapel, then the Academy bridge with its actors. `check_flow_menus.py` now
passes **20** replays (it recorded ten in `FLOW.md`), `flowcin`/`complete` and
`flowtit`/`complete` included, each writing the same save on both CPUs.

## A player's monster, through the real chain (2026-11-15)

With the fixture repaired the chain is provable, and it is proved end to end on
one roster byte: the same party and the same key scripts as the ordinary runs,
with slot 6 turned into an adult Chocobo (job 94, `gfx` 255, `type` 3, nothing
equipped, no secondary set, no learned abilities).

**The deployment program, both CPUs.** `check_flow_menus.py` gains a `flowmon`
run of the real `deploy.c`: the monster is listed with its job name, HP/MP and
Brave/Faith, the same keys pick it, place it and open "Start battle?", and the
committed save holds the same deployment `[0,2,3,4,6]` with slot 6 still
job 94 / `type` 3 / `gfx` 255. PC and 68000 agree on every pixel, every state
and the bytes written: `save 3352f278f22c`. `check_flow_menus.py
--deployment-only` now passes **18** replays, the full run **23**.

**The battle and the results, PC.** `check_flow.py` gains a third pass over the
same Gariland fixture with that roster: `flow 9B48BC6C failures 0 checks 81` --
every assertion the human roster satisfies holds with the monster fielded, and
the settled save keeps 4,500 gil, seven units and the monster's record at slot
6. The board was reviewed against the ordinary one: identical scenery and
allies, the Chocobo's wide body in place of the human at its deployed cell.
Captures under `x/qa/flow/monster/` (planches supprimées le 2026-12-01).

The 68000 side of that battle is not duplicated here: `check_monster_body.py`
already renders thirteen actors with bodies on both CPUs, and the deployment
run above covers the 68000 path into the save.

### The instrumented 68000 fixture went 38 bytes over, and is back under

`check_flow.py --native` could not build `flowgar`
(`-DFLOW_GARILAND_RESULTS_ONLY`): *Program size of 65552 bytes exceeds maximum
by 38*. It built before this branch, so the body engine's additions caused it.
`ACTOR_SHOW` was a macro expanded at four call sites; it is now one
`actor_show(visible,k)` function. The fixture links at **65,505** bytes, 47
saved. Measured: the 13-body peak is the same cycle for cycle whether the
function is inlined or not, the four board checksums stay
0546/ECF7/A87E/AA26, `check_monster_body.py` stays 97E50FE8, and
`check_flow.py --native` passes again. Sharing one body-bank reset loop was
tried first and cost 22 bytes more than the three inlined `memset`s, so it was
dropped.

### The remaining peak, measured properly

`check_capacity_render.py --case monster-body --bodies 13 --body-chapter`
still trips its own 360k gate. With the real chapter banks: average
**312,119**, peak **415,718** at frame 5, and **7** of 89 ordinary frames over
budget -- frames 1, 2, 3, 4, 5, 6 and 8 (382,200 / 376,272 / 375,444 / 374,402
/ 415,718 / 386,496 / 393,510). From frame 10 it settles around 305,000, which
is *below* the same scenario without bodies (the plain `board` case averages
232,272 but peaks at 349,680 and swings between 246k and 350k).

**It is not the box probe, and it is not picture decoding.** `monster_body.inc`
decodes nothing -- it reads the bank in place -- and a temporary counter on the
cold `c->bvalid` path (reverted; it is four lines under an `#ifdef` if it is
wanted again) measured **6 probes and 170 probed rows over the whole 90-frame
run** with thirteen bodies, against 0 for the plain board. The probe only runs
where `depth!=255`, so most bodies never pay it. That hypothesis is dead.

**The cost is per family, not per frame.** Sweeping the body count with the
real chapter banks, where the harness takes one job per family from the bank
itself:

| bodies | ordinary average | ordinary peak |
|---:|---:|---:|
| 1 | 232,272 | 349,680 |
| 4 | 261,322 | 377,962 |
| 8 | 319,062 | **443,888** |
| 13 | 312,119 | 415,718 |

One body costs exactly what the plain board costs, to the cycle. Eight bodies
peak **higher** than thirteen, so the cost is not monotonic in the count: the
harness picks a different job per family for each count, and some families are
far more expensive than others. The marginal cost is roughly 10-12k cycles of
average per body. The next measurement is therefore per family -- box width
and height against the frame cost, one family at a time -- not another guess at
the shared path.

### Measured per family: the cost is the picture's width in strips

`check_capacity_render.py` gained `--body-family F`: scenario `100*F+5+n`
dresses **every** body in the F-th family the banks draw, so each family is
measured on the same thirteen cells. The default (0) keeps the mixed scenario
and the four certified checksums 0546/ECF7/A87E/AA26; mixed thirteen stays
312,103 / 415,704.

Thirteen bodies, one family at a time, with the real chapter banks. `wb` is the
picture width in bytes, so 2 is one 16-column strip and 4 is two:

| fam | job | bank | box | picture widths | average | peak |
|---:|---:|:--|:--|:--|---:|---:|
| 10 | 121 | ffmc/1 | 25x32 | all `wb` 2 | **248,346** | **355,408** |
| 2 | 97 | ffmb/1 | 30x48 | mostly 2 | 268,743 | 370,820 |
| 8 | 115 | ffmb/7 | 31x48 | mixed | 280,675 | 393,204 |
| 9 | 118 | ffmc/0 | 34x48 | mixed | 306,625 | 413,608 |
| 5 | 106 | ffmb/4 | 29x48 | mixed | 316,637 | 447,870 |
| 7 | 112 | ffmb/6 | 29x48 | mostly 4 | 328,156 | 439,590 |
| 1,3,4,6 | 94,100,103,109 | ffmb | 24-29x48 | mostly 4 | 340-349k | 444-465k |
| 14,15,11 | 133,136,124 | ffmc | 27-30x48 | 4 | 372-376k | 482-485k |
| 16 | 139 | ffmd/0 | 33x48 | all 4 | 410,555 | 512,366 |
| 12 | 127 | ffmc/3 | 33x48 | all 4, 23-33 rows | 414,059 | 523,506 |
| 13 | 130 | ffmc/4 | 33x48 | all 4, 25-31 rows | **458,284** | **574,268** |

**The box is not the driver.** Family 10 has the *largest* box of all
(34x48 belongs to family 9; 10's is 25x32) and is the cheapest; the families
with identical 48-column boxes span 248k to 458k. The box is only the probe
window, and the probe almost never runs (6 times in 90 frames).

**The strips are.** Every cheap family draws 16-column pictures, every
expensive one draws 32-column pictures. `monster_body.inc` ends with
`sp.w=16` and one `draw_sprite(x+16*c0,...)` per strip, so a 32-column body
costs two full ExtGraph calls per frame instead of one. Thirteen bodies of a
one-strip family already fit the 360k budget (355,408); thirteen of a two-strip
family are 60% over.

### The 32-wide blit was measured before building it, and it is not enough

`runtime/tests/rbench.c` gained three cases (8, 9, 10) and was run under
`ti-cycles`, whose datasheet counts include the shifts TiEmu undercounts.
Thirteen masked grey sprites of 28 rows at an odd x:

| | cycles | per sprite |
|:--|---:|---:|
| 16 wide | 98,936 | 7,610 |
| 32 wide | 142,214 | 10,940 |
| two 16-wide (the same area) | 197,230 | 15,172 per pair |

So one `GrayClipSprite32_MASK_R` saves **4,232 cycles**, 28 %, over the two
16-wide calls a two-strip body makes today -- 55,016 cycles a frame for
thirteen of them. Applied to the worst family that is 574,268 down to about
519,000 and 458,284 down to about 403,000: **still over the 360k budget.** The
cost is dominated by the per-row shift into the destination, which a wider
sprite still pays. Calibration: ten masked grey 16x16 cost 47,094 here against
the ~4.6k each recorded from TiEmu, so the harness agrees with the knowledge
base. The numbers are now in `ti68k-performance.md` §7.

That measurement also sizes the problem exactly: the blits *are* the cost. With
thirteen two-strip bodies they are 197,230 of a 458,284 average, while the
board they replace draws thirteen humans for roughly 85,000.

### The shifted-body blit, measured: 3x, and it reaches the budget

Rather than guess again, cases 11 to 13 of `rbench.c` blit thirteen 32x28
bodies that are already shifted into aligned 48-bit rows, under `ti-cycles`:

| per body | cycles | each | against today |
|:--|---:|---:|---:|
| two `GrayClipSprite16_MASK_R` (today) | 197,456 | 15,189 | -- |
| three words, `(dest & mask) \| data` | 114,272 | 8,790 | 1.7x |
| first two words as one `long`, third a word | 89,342 | 6,872 | 2.2x |
| the same, solid middle `long` written unread | 65,948 | 5,073 | **3.0x** |

My 3,400-cycle guess was wrong by 2x; the real general figure is the `long`
form at 6,872, and the solid form applies to the rows whose middle long is
fully opaque, which a body's silhouette gives for most of them.

Applied to thirteen bodies of the worst family (13, job 130, average 458,284
and peak 574,268): the `long` form saves 108,121 a frame and the mixed
solid/long form about 131,500, taking the **average to roughly 327,000 --
under the 360k budget** -- and the peak to roughly 443,000, which is still the
opening ramp and still over.

**What this costs to build.** A scratch buffer of 28 rows x 3 planes x 6 bytes
= 504 bytes per actor, 6,552 for thirteen, against the 15,958 bytes still free
under the AMS block ceiling -- so it grows `Work`, which means `MOD_SIG`
changes and `data/ffbm.89y ffbn.89y ffbo.89y` must be rebuilt and their build
output read (the trap recorded above). It re-shifts only when `x & 15`, the
picture or the flags change, the same invalidate-on-key idea as `c->bvalid`.
And it takes over the clipping that `draw_sprite` was doing. The 68000 allows a
`long` at any even address, so a word-aligned destination is enough. The
32-wide pack-format change is then unnecessary: the scratch rows are built by
us either way.

That is a milestone, not a patch, so its first half is landed on its own here:
the blit exists and is proved, and nothing in the renderer uses it yet.

### `games/fft/body_blit.h`: the blit, measured and proved against `draw_sprite`

`BodyRow` holds one body row already shifted into the three words it lands on
(light, dark, mask, `mask` bit 1 keeping the destination exactly as `RtSprite`
does). `body_row_shift()` builds one from a 32-column body's two strips and
`s = x & 15`, in 32-bit arithmetic only; a 16-column body passes an entirely
transparent right strip. `body_rows_blit()` writes `h` of them, clipping whole
words -- the plane is an exact number of them -- and the rows outside the
drawing area.

**It is bit-exact.** `check_monster_body.c` gained a PC-only block that, for
every height 1..12, every sub-word `x` from -20 to 250 in steps of 7 and four
`y` including off the top and bottom, draws the same art with two
`draw_sprite` calls and with `body_rows_blit`, over a non-empty screen, and
compares both whole planes: **4,680 comparisons, all equal**. The shared digest
stays 97E50FE8 with its 35 checks and the 68000 carrier still reports the same
checks and screens.

**It is 2.1x.** Measured under `ti-cycles` with the real header, thirteen
bodies of 28 rows:

| | cycles | each |
|:--|---:|---:|
| two `GrayClipSprite16_MASK_R` (today) | 197,456 | 15,189 |
| the word loop, first version | 181,374 | 13,952 |
| three words unrolled as a `long` and a word | 103,058 | 7,927 |
| the same, row clipping hoisted and pointers walked | **94,894** | **7,299** |

The first version was barely better than ExtGraph: the inner loop over the
three words was not unrolled, which cost almost everything the shift saved.
The unrolled form is an `#ifdef __m68k__` fast path for a body with nothing
clipped sideways, which is the ordinary case; the portable word loop stays as
the general path and is what the PC runs, so the equality test above covers the
code the PC executes. The 68000 fast path is covered once the renderer uses it,
by the nineteen screens.

Two traps found while writing it, both now in the header's comments: the plane
is **big-endian**, so a PC build that reads it through `u16 *` draws different
pixels from the same bytes (`BB_RD`/`BB_WR` say so explicitly and compile to a
plain word access on the 68000); and the 68000 allows a `long` at any even
address, so a word-aligned destination is enough.

### Wired, on the user's call: eight slots, not one per unit

`Work` gained `BodyShift bshift[8]` (5,008 bytes against the 15,958 free under
the AMS block ceiling; one slot per unit would have been 8,034). A slot belongs
to the first unit that claims it and is never released, so those eight hit
every frame: thirteen bodies cycling through eight slots under any eviction
policy would evict each one before its next use and hit nothing.

**2026-12-11: the slots left `Work`.** They are now a tail of the scene block,
one per monster the encounter's unit definitions place (at most eight,
`monster_shift_slots`), taken before the band cache sizes itself. A battle
without monsters (Orbonne, Gariland) holds none: ram-check went from 286 to
2,556 bytes free at Orbonne and from 898 to 1,756 at Gariland, the band cache
taking four slots with the rest. Without room for the slots the battle starts
with none, and a monster without a slot (a party monster) takes the ExtGraph
path: slower, same pixels.

**2026-12-11: the save left the battle's RAM.** The State block carried a whole
`Save` (4,684 bytes) after it. It now carries a `BattleBag`: the four fields a
battle changes (bag, gil, Find Item's places, the Fur Shop's stock) and three
pointers. The rest is read in place from the archived `ffsave`
(`rt_save_view`, looked up by the resident for the PARTY image, which cannot
call it); an older format, a RAM variable or no save take a heap copy, as
before. A victory loads the save again into a block of its own, after giving
back the depth buffer nothing draws with any more, and keeps it until the
program exits (`rt_save` retains it). ram-check: 6,406 bytes free at Orbonne
(from 2,556), 5,606 at Gariland (from 1,756); story-check plays Gariland to the
world map with the save written. The view's check is its size and magic:
`save_world_valid` would have put 1.5 KB of validator into the PARTY image,
which sizes the module zone.

**2026-12-11: five Work tables out of the battle's RAM** (8,020 bytes). The band
cache keeps two slots (`CORE_REACH_ARCHIVE.md`: the same cycles). The world-to-tile
column table is read from the contour tail, now as wide as the core's axis, and rows
through `grid_row` (`TILE_AT`); the tiles' x and z come from the descriptor's new
`NODE_XZ` field (`chapter_desc.py`, 2 x MAP_N bytes, appended so no field moves).
The rotation's spans, sort and grid live in `W->bg`, the kept screen copy a turn
invalidates anyway (`RotScratch`, dropped with the effect's kept picture on every
turn frame), and the blades share `ai_reflect` (`BLADE_CACHE.md`). ram-check:
14,502 bytes free at Orbonne (from 6,406), 13,702 at Gariland (from 5,606). Not
done: packing the window cache's two planes into one row, because a Turn-window row
wider than `ORDER_WIDE` is clipped only at x = 160 and would write into the second plane.
**Done 2026-12-12** (1,410 bytes of Work): light in bytes 0-13 of a row, dark in
16-29 (`WIN_PLANE(p)`, `fft.c`); the window layouts' default text limit is
`ORDER_WIDE` instead of 160 (a window ends by x = 112, so nothing reaches the other
plane), a Turn row stops at the frame's inner edge (10 px), an enemy's before its
diamond (14 px) as before, and the cache is cleared by one `memset`. A long action
name in the Turn list now stops at the frame instead of running past it.
`MOD_RESULTS` is 9,648 bytes, `MOD_ZONE` 9,702 -> 9,654 (`zone_baseline.json`).

**The first key was wrong.** It was the picture and `x & 15`, on the assumption
that most bodies have nothing in front of them -- drawn from the box probe
running only 6 times in 90 frames. That inference was false: the probe is
itself cached, so few probes do not mean few covered bodies. With the key
guarded by `depth == 255` the path never ran, and the measurements came back
unchanged to the cycle. The key is now everything a composed row depends on --
the picture, `x`, `y`, depth, the view rotation, mirror/flash/wet and the
height -- so a covered body caches as well as a bare one, and a frame that
finds the unit unmoved reads neither the scenery nor the picture.

The strip loop fills the slot instead of a second copy of the composition: `l`,
`d` and `m` became `[2][MB_ROWS]`, each strip keeps its composed rows, and the
tail shifts the pairs once and blits. Eligibility is at most two strips, at
most 34 rows and fully on screen sideways, so `body_rows_blit` never declines;
mirrored bodies cache too, because the composed arrays are indexed by the
visual strip either way.

**Measured**, thirteen bodies, real chapter banks:

| all thirteen in | average before | after | peak before | after |
|:--|---:|---:|---:|---:|
| job 130 (the worst) | 458,284 | **352,229** | 574,268 | 500,072 |
| job 139 | 410,555 | **278,327** | 512,366 | 418,930 |
| job 127 | 414,059 | **335,843** | 523,506 | 483,736 |
| the mixed set | 312,103 | **282,423** | 415,704 | 421,742 |
| job 121 (one strip) | 248,346 | 271,852 | 355,408 | 381,420 |
| job 97 (one strip) | 268,743 | 281,336 | 371,624 | 397,646 |

**Every average is now inside the 360k budget**, the worst family by 23 %.

**A better variant exists and does not fit.** Caching only two-strip bodies and
keeping the 68000 shortcut that hands an unchanged strip to `draw_sprite`
straight from the archive measured better everywhere -- job 130 at 335,942 /
478,940, the mixed set at 267,412, and the one-strip families left exactly as
they were -- but `check_native.c -DCHECK_GAR`, the eleven-case Gariland
regression fixture, came out **136 bytes over** the 64 KB variable limit with
both paths compiled in. Dropping the shortcut and caching every body instead
costs those cycles and buys the space. The one-strip families lose 13,000 to
23,000 cycles of average by it; they were, and remain, well inside the budget.

**The peaks are not fixed.** They are the opening ramp, where every body is new
and every slot is being filled, and a fill costs about what the old path cost.
A budget of three fills a frame was tried and made the peaks *worse* (job 130:
478,940 without it, 520,860 with): spreading the fills only adds frames in
which ten bodies still draw the slow way. It was removed.

**Everything still draws the same pixels.** `check_monster_body.py` keeps
97E50FE8 with its 35 checks, 4,687 PC checks and the same nineteen screens on
the 68000; the four certified board checksums stay 0546/ECF7/A87E/AA26;
`check_flow.py` passes 81 + 14 + 81; `campaign-monster-formation-check` passes
87.

Two harness consequences, both recorded because they will recur:

- **`MOD_SIG` holds `sizeof(Work)`**, and this change moved it three times. Each
  time the 68000 came back with `identity 0x00ff0000` -- no units, no `W` --
  while the PC was perfectly happy, because the PC does not use the modules.
  `make data/ffbm.89y data/ffbn.89y data/ffbo.89y` after every `Work` change,
  and read what it prints.
- **`check_capacity_render.c` no longer fits one 68000 variable** with the whole
  battle in it. Its scenarios are now three compile groups -- `CAP_STATUS` (the
  certified four), `CAP_KO` (the monster KO boards) and `CAP_BODY` (the wide
  bodies) -- and the `.py` builds only the group its `--case` needs. `CAP_KO`
  is 262 bytes over on its own and cannot be built at all for now; nothing
  gates on it, those cases are opt-in diagnostics. `--body-family` became
  `--body-job`, which costs far less code: scenario `1000 + job` dresses all
  thirteen in one family.

### The body banks are in the core package now

`packages/core.json` declares `"body_art_format": "FMB1"` and carries `ffmb`,
`ffmc` and `ffmd` beside `ffma`, `ffeg` and `ffwb`; `chapter_packages.py`
`core_package()` requires the declaration, requires `ffmb` first and the three
in order, and runs `monster_body_bank.validate()` on each. They are the same
bytes for every chapter -- the player may breed any family and deploy it
anywhere -- so they belong to the core, and a chapter package no longer has to
reason about them.

### The renderer moved to the companion image, and everything ships

`fftbat` was 528 bytes over the limit with the shifted-body work in it, so the
wide-body renderer now lives in the **companion image** (`MOD_COMPANION`),
which has its own heap block and is never swapped out of it. The resident
reaches it through `companion_body()`, modelled on `special()`: one indirect
call per body, no zone install. `ModCtx` gained what the renderer reads -- the
`body_gfx` banks, the `vbuf`/`vplane` depth (refreshed per call: the scene
buffer moves without the map or the roster moving) and
`unit_flash`/`unit_in_water`/`unit_pose`. The screen planes needed nothing --
`M.rt_light`/`M.rt_dark` were already there; the first attempt added duplicates
and `check_banks` caught them. `body_blit.h` split into a type part
(before `Work`, which embeds `BodyRow`) and a code part included from
`monster_body.inc` after `module.h`, where those names become the context's.
`companion.inc` answers op 253.

**It cost two envelopes, both raised:**

| | before | after |
|:--|---:|---:|
| companion image | 1,612 | **5,024** bytes |
| `FFT_CORE_COMPANION_MAX` (its heap block) | 3,072 | **5,376** |
| module banks | 3 (max 64,896 of 65,000) | **4**: 49,248 / 48,818 / 50,048 / 46,478 |

The fourth bank is `ffbp`, and it is all new: `quad_banks()` and `--fourth` in
`module.py`, `MOD_BANK2_END`, `module_four_valid()` beside the three-bank
validator, the four-way routing in `mod_ready`, then the Makefile rule,
`BANKS`, `packages/core.json`, `closure.py` and the check scripts that list the
banks. The three held 194,584 bytes for 195,000 available -- it would have
balanced, but `module.py` cuts the images into **contiguous** shards by id and
the companion is last, so the arithmetic could not be rescued by a better split.

**Two traps on the way, both now fixed:** `ctx_vbuf` bound only at install time
drew two of the nineteen screens wrong on the 68000, because the scene buffer
moves without the map or the roster moving; and `check_banks.c`'s
`expected_context()` rebuilds the context field by field and had never set
`load_save` -- growing `ModCtx` exposed it as 54 failures, one per zone image
per pass. Its hard-coded `sizeof(ModCtx)` guard moved from 352 to **384**.

**The indirect call costs about 7,500 cycles a frame** at thirteen bodies
(289,912 against 282,423 resident), roughly 600 a body. Caching the context and
entry pointers instead of reading `mod_images` and the image header each time
recovered only 180 of it, so the cost is the boundary itself, not the address
arithmetic.

**Where the numbers land**, thirteen bodies with the real chapter banks:

| all thirteen in | before this branch | now |
|:--|---:|---:|
| the mixed set | 312,103 | **289,912** |
| job 130 (the worst family) | 458,284 | **359,855** |
| job 139 | 410,555 | **285,962** |

The worst family clears the 360k budget by 145 cycles. That is tight enough to
be worth saying out loud: any future growth in the body path puts it back over.

**Everything builds and passes.** `make packages` (core 582,204 transport
bytes, chapter 291,789), `make packages-check` (43 host checks, 915 C checks,
`6B6DB6DB`, PC/sanitizers/68000 agree), `check.py` (37 replays),
`check_flow.py` (81 + 14 + 81), `check_monster_body.py` (97E50FE8, 35 shared +
4,687 PC checks, the same nineteen screens on the 68000), the four certified
board checksums 0546/ECF7/A87E/AA26, formation 87, eggs 90.

### The record of how it got there: the resident was 528 bytes too big

Before the move, `make packages` failed at its first step. `fftbat`
(`native_battle.c`,
`-pack ffbcore`) comes out at **66,042 bytes, 528 over** the limit. Verified by
stashing `fft.c` and `monster_body.inc` and building it again: **the baseline
builds, this branch does not.** The shifted-body work is what overruns it, and
`CLAUDE.md` already warned the margin was 1,509 bytes.

`monster_body.inc` has no `MOD_PART` guard, so the body renderer and everything
it calls sit in `MOD_CORE`, the resident. There is no fat left to trim: the
whole feature is about 470 bytes of code (`body_row_shift`, the unrolled blit,
the key compare, the slot lookup, the fill tail), and the shavings already
taken -- dropping the height from the key, looping the three planes in the
shift, removing the redundant on-screen test -- bought 26 of the 528.

Two ways out, and this is a design decision:

1. **Move the body renderer behind a module boundary.** `CLAUDE.md`'s own rule
   ("keep new mechanics modular") points here, but `draw_monster_body` is on
   the render hot path and would take an `M.` indirection per body per frame.
2. **Find 530 bytes elsewhere in `MOD_CORE`**, which is what the resident
   overlay zones were introduced for.

Until one is done the campaign packages cannot be built. Everything else on
this branch is verified and passing.

**One policy measurement worth keeping.** Replacing `body_shift_slot` with
`i < MB_SHIFT_N ? &W->bshift[i] : RT_NULL` -- slot k for unit k -- saves 16
bytes and costs **58,000 cycles a frame** (the mixed thirteen go from 282,423
to 340,000, worse than no cache at all). The claim-on-first-draw policy follows
the draw order, and that is what matters; it was restored.

**Next:** making the resident fit, then the opening-ramp peak, which is now the
fill cost and nothing else.

## Chapter I needs ten monster families, in two banks (2026-11-15)

The earlier note said four. It was wrong: it scanned six ENTD instead of the
chapter's 33 encounters. `chapter_audit.py` already enumerates them (story
battles ENTD 0x180..0x191 plus the first-tier random formations of Mandalia,
Fovoham, Sweegy, Lenalia and Zeklaus), and they place **ten** appearances:
Chocobo, Goblin, Bomb, Cuar, Pisco Demon, Skeleton, Ahriman, Steel Hawk,
Minitaurus and Dragon. Ghoul is not one of them -- it appears in eleven
encounters elsewhere in the game, none in Chapter I.

Ten families are 83,396 bytes, past one archive variable, so
`monster_body_assets.py` splits them in order and the chapter loader reads
**`ffmb` then `ffmc`** (63,622 + 19,774). A job belongs to exactly one bank and
`monster_body_of` picks it; `body_gfx` is now an array of `MB_BANKS`. All
sixteen appearances would be 135,386 bytes, still two banks.

Ahriman and Steel Hawk are the first flying sheets to ship: their idle is the
original hover and their walk its flight. Pictures pinned for decision under
`campaign/x/monster-body/review/` and `review-c/`.

Measured on the board with those banks (`--body-chapter`): thirteen wide bodies
cost **346,342 average / 460,906 peak** ordinary cycles, six 306,953 / 420,478.
Nine of the 89 ordinary frames are over 360k and they are frames 1 to 9, the
opening ramp the board does without any monster; from frame 10 the median is
340,396 and nothing exceeds the budget. The 35 body checks and 19 screens stay
97E50FE8 on PC, ASan/UBSan and the 68000; the four 13-actor board checks keep
0546/ECF7/A87E/AA26; status/save/scene/actor-cache/map tests pass.

Monsters now cost **97,403 bytes** installed: `ffmb` 63,622 + `ffmc` 19,774 +
`ffma` 13,082 + `ffeg` 640 + `ffwb` 285.

One build note: the native capacity harness no longer fits 64 KB with thirteen
bodies and two banks, so it is built with `FFT_CHECK_NO_ZONES`. The gate reads
`FRAME_END` values, not zone markers; only the per-zone breakdown is lost, and
removing the flag brings it back when a frame needs dissecting.

## Thirteen wide monsters now fit an ordinary frame (2026-11-15)

Read [MONSTER_BODY.md](../../campaign/MONSTER_BODY.md), "CPU of a full board". With the real
Chapter I bank, thirteen wide bodies on the Gariland board cost **353,522
average / 458,402 peak** ordinary cycles, down from 395,033 / 488,982 and from
834,948 / 947,338 when the engine was first written. **Only nine of the 89
ordinary frames are still over the 360k budget, and they are frames 1 to 9**:
the opening, while the banner runs and every unit's cover is read for the first
time. The board's own first frames ramp the same way with no monster at all.
From frame 10 the median is 347,710 and nothing exceeds the budget. Six bodies
cost 296,546 / 417,320, four 282,740 / 397,752. Every picture is unchanged: the
35 body checks and 19 screens agree on PC, ASan/UBSan and the 68000, the four
13-actor board checks keep 0546/ECF7/A87E/AA26, and every body count keeps its
checksum.

What changed: FMB1 now carries **a box per family**, the one every picture of
every pose sits in (validated), so the renderer reads what stands in front of
that box once per place instead of once per picture -- a body changes picture
every three to five ticks, and the probe costs about 1,235 cycles a row.
`Cover` keeps that place, depth, orientation, the covered box rows and their
bytes, so a new picture reads nothing: over 90 frames the probe runs six times
instead of 540. The row loop also lost its per-body `memset`, keeps each
strip's interior plane in a register, and reads a plain word inline instead of
calling out for it.

**It costs 3,320 bytes of `Work`** (266 a unit), which is the whole price of
this result; `Work` is now 33,400 bytes and the AMS block still has 15,958 to
spare, but the installed 16KiB/peak certification moves that much further away.
Say so before packaging.

Two traps worth knowing, both of which cost time here. `MOD_SIG` contains
`sizeof(Work)`, so any change to `Work` makes the prebuilt module banks stale
and the battle then refuses to start with no memory message at all (`vbuf` and
`sbuf` null, the body checks fall to two) -- rebuild `data/ffbm.89y
data/ffbn.89y data/ffbo.89y`, **and read that build's output**, because a
module compile error leaves the old banks in place and `make` reports nothing
wrong. And any constant in `Work`'s layout must be defined where both the core
and a module see it, not behind `MOD_CORE`.

**Next:** the type-3 deployment/party veto (`deployment.inc`, `save.inc`) and
the real deploy/Save/Continue/battle/results flows. The art and the frame
budget are no longer what blocks it.

## Monster art shown for decision, and what it costs (2026-11-15)

`games/fft/tools/monster_body_review.py` decodes a packed `ffmb` and shows what
the game draws: `pictures.png` (every picture of every pose, front then back,
with its wait), `animations-N.gif` (each pose at the bank's own rhythm, the
original facing and its mirror) and `review.json`. Both are pinned for decision
in the gallery, under `campaign/x/monster-body/review/`.

**Nothing worth dropping.** Placed on their feet and compared pixel by pixel,
the closest two of the 99 Chapter I pictures differ by 8 pixels and the median
picture differs from its nearest neighbour by 111, about a seventh of a body.
A 4-pixel tolerance drops none, 8 pixels drops one (324 bytes), 64 pixels --
which would visibly change the animation -- drops eight (2,072 of 31,484).
Shrinking to four greys has not made the source frames collide; pooling the
exact repeats already took 385 KB to 32 KB. Idle and walk cost nothing against
each other (the original plays the same eight pictures at two rhythms, stored
once); the attack is the only large block and the only pose whose 15,280 bytes
nothing else uses. Shortening attacks is the single remaining lever, and it
changes what the player sees.

**Monsters cost 46,427 bytes today**: `ffmb` 32,420 (Chapter I bodies) + `ffma`
13,082 (formation/Status bodies, portraits, 48 aliases) + `ffeg` 640 (eggs) +
`ffwb` 285 (breeding rules). All sixteen appearances would make `ffmb` 135,386,
about 149,393 in all, over three archive variables.

No palette-only copy is in any of it: Chocobo/Black Chocobo/Red Chocobo,
Goblin/Black Goblin/Gobbledeguck, Bomb/Grenade/Explosive and Red
Panther/Cuar/Vampire each share one appearance and keep their own names, stats
and save identities.

## The real monster bodies are extracted and packed (2026-11-15)

Read [MONSTER_BODY.md](../../campaign/MONSTER_BODY.md). `games/fft/tools/monster_body_assets.py`
builds the shipping `ffmb` bank from the disc: it replays each selected family's
retail body timelines with the bounded oracle, converts every displayed frame at
the family's approved scale and palette (checked against the approved FMR1
standing planes), writes four-grey PNGs with a manifest and packs them. Source
waits are halved (the original counts 60 ticks a second, the game about 30); a
flying family hovers for its idle and flies for its walk, so the bank keeps five
poses. `make -C games/fft/campaign data/ffmb.89y` builds the chapter's families,
`MONSTER_BODY_FAMILIES` picks them.

FMB1 grew what the real art needs: **a wait per frame slot** (the original
repeats pictures inside a sequence at different rhythms) and **pooled pictures**
(slots showing the same picture share their bytes, identical whole sequences
share their slots). Offsets are no longer chained and the cold validator checks
every slot from its own header, each wait, each animation's total ticks and that
the pictures end at the bank size. Banks packed before this must be packed again.

The Chapter I bank -- Chocobo, Goblin, Bomb and Cuar, the families Sweegy Woods
and the other Chapter I encounters place -- is **239 slots, 99 pictures, 32,420
bytes**: one archive variable. Pooling is what makes that possible: 385 KB of
repeated frames become 32 KB. All sixteen families come to 135,386 bytes, so a
chapter carries the families it meets, not the whole set.

Measured on the board with the real bank (`--body-bank data/ffmb.bin`): thirteen
bodies cost 395,033 average / 488,982 peak ordinary cycles, six 315,600 /
446,392, four 307,161 / 442,602. The average fits the 360k budget, the peak does
not; the lever is still the one below. The four 13-actor board checks keep
0546/ECF7/A87E/AA26 with the bank installed, and the 31 body checks and 19
screens stay 93DECFE8 on PC, ASan/UBSan and the 68000.

`check_monster_body.py` and `check_capacity_render.py` now unlink `ffmb.bin`
before writing their own: `data_links` symlinks the chapter's bank and writing
through the link would have overwritten it. `chapter1-monster-battle-check`
fails on its save fixture (line 55) with and without the bank, a third stale
fixture beside `test_manage` and `deploy-test`.

**Next:** the peak frame, then the type-3 deployment/party veto
(`deployment.inc`, `save.inc`) and the real deploy/Save/Continue/battle/results
flows. The art the player's own monsters need is now buildable per chapter.
Packaging `ffmb` into the shipping chapter group belongs with that work, not
before it.

## Wide monster bodies: board CPU measured and cut (2026-11-15)

Read [MONSTER_BODY.md](../../campaign/MONSTER_BODY.md) section "CPU of a full board".
`check_capacity_render.py` now has a `monster-body` case (`--bodies N`,
`--body-scale`) that dresses the thirteen actors of the private descriptor in
wide bodies and replays 90 Gariland board frames under `ti-cycles`. Thirteen
bodies at the selected art's 32x26 bounds cost 834,948 average / 947,338 peak
ordinary cycles; four changes bring that to 349,259 / 490,348, and the 48x40
worst-case shapes from 1,402,592 / 1,522,714 to 490,536 / 650,458. The changes:
FMB1 keeps each plane's 16-column strips contiguous; the scenery in front is
read once per row for every strip, with the view's depth base and stride taken
once per body; a strip nothing changes goes to `draw_sprite` straight from the
archive on the 68000, as the human sprite already did; and `Cover` remembers,
per unit, the pose/place/depth/orientation it probed and the rows each strip
was covered on (16 bytes a unit, 208 bytes of `Work`), so only those rows are
read again -- 93% of a board's rows are covered by nothing. Pixels are
untouched: 31 body checks and 19 screens stay 93DECFE8 on PC, ASan/UBSan and
the 68000, the four 13-actor board checks keep 0546/ECF7/A87E/AA26, and every
body count keeps its checksum. The campaign tests pass except `test_manage` and
`deploy-test`, which fail on their obsolete fixtures exactly as at baseline.

**The average now fits the 360k budget; the peak (490,348) does not.** The
board alone already peaks at 343,150 for a 225,815 average, so there are 17k
to spare before any monster. An ordinary visible body costs about 19,000
cycles; the peaks are the frames where several units change pose at once,
because the remembered span is keyed on the pose. Next lever: make it
pose-independent by probing a fixed feet-anchored box instead of the pose's
own box (a larger probe on a miss, but misses then only follow movement and
rotation), or bound how many wide bodies a battle shows at once.

**Correction for the record:** an earlier note in this session said that
growing `Work` stopped the native battle from starting and that caching the
cover was therefore a RAM decision. That was wrong. `MOD_SIG` contains
`sizeof(Work)`, so the prebuilt module banks had simply gone stale and the
battle refused to start with no memory message (`vbuf`/`sbuf` null). Rebuilding
`data/ffbm.89y data/ffbn.89y data/ffbo.89y` fixes it. Scene + `Work` + 2 leaves
19,070 bytes under the 65,520-byte AMS block ceiling. `Work` is now 30,288
bytes and `MOD_SIG` changed, so the module banks, the shipping core package and
the matching chapter packages must be rebuilt. The installed 16KiB/peak
certification stays open and is 208 bytes further away.

Banks packed before this change must be packed again (`monster_body_bank.py`);
the FMB1 header, tables and validator are unchanged. No save, deployment gate,
shipping group or TiEmu run changed.

## Wide monster body engine (2026-11-15)

The battle renderer now draws FMB1 wide bodies (`ffmb`): see
[MONSTER_BODY.md](../../campaign/MONSTER_BODY.md). Tested with synthetic creatures only on PC,
sanitizers and the 68000. The bank content is packed from local PNG poses by
`tools/monster_body_bank.py`, one command. Still open: CPU of a full 13-actor
frame, the type-3 deployment/party veto and the real flows below.

## Latest handoff to Claude: monster animations approved (2026-11-14)

**The user has approved both monster animation previews.** Their latest message
accepts the visuals and asks to continue with Claude. This closes the visual
gate for the16 selected-family standing/walk/ordinary attack/hurt/Dead poses
and the three flyers' hover/flight shown in `animations-1.gif` and
`animations-2.gif`. Keep the selected palettes and approved family scales;
do not ask for this approval again. Both gallery decision markers are cleared.
`x/monster-combat-review/approval.json` records the verdict and exact approved
image hashes. The older `results.json`/`verification.json` still say pending
because they are preserved capture-time evidence; this approval supersedes
that historical status, without rewriting those proofs or image dates.

**Next work for Claude is implementation, not another visual study:**

1. Read [history/campaign/MONSTER_COMBAT_REVIEW.md](MONSTER_COMBAT_REVIEW.md),
   [MONSTER_FORMATION.md](../../campaign/MONSTER_FORMATION.md), [CORE_RESOURCES.md](../../campaign/CORE_RESOURCES.md)
   and [CORE_OPTIMIZATION.md](../../campaign/CORE_OPTIMIZATION.md). Bind the approved wide
   standing/action/KO bodies into the actual battle renderer. Reuse compatible
   FMA1/ffma standing, portrait and name records across all encounters.
2. Start with `fft.c` (`unit_frame`, `actor_animate`, `draw_unit_covered` and
   the cover invalidation in the main render loop), `actors.inc`,
   `monster_ko.inc`/`.h`, and the two new source-study helpers under `tools/`.
   Handle facing, terrain cover/depth, water, flash, animation-frame cache keys
   and remembered-entry eviction validation together. The existing KO renderer
   uses two16-column halves in the shared cache; it is not an animated wide-body
   implementation. Body bounds reach35x36 before script offsets, so do not
   silently clip to32x26 or shrink each action independently. Record/project
   SEQ offsets consistently; the previews do not certify that projection or
   actual battle hit timing. Additional status/ability poses are still outside
   the approved basic-body set.
3. Preserve16 normal party slots, four separate guests,13 active actors,
   48 actor cache entries and the3072-byte companion reserve. Do not feed
   monster gfx255 into the human lookup. Actual type3 placement and PARTY
   selectors remain blocked in `campaign/deployment.inc` and `save.inc`;
   lift those vetoes only once compatible art/rendering is available, retaining
   egg exclusions and source48-job identities. Then finish actual deployment,
   Save/Continue, battle/results and return-to-map breeding flows.
4. Develop/test primarily on PC with sanitizers. Reuse the completed source
   study and unchanged native evidence. Run only selected native checks for
   new archive/layout/arithmetic/render/cache/CPU paths; no broad TI sweep or
   TiEmu for this documentation handoff. Keep the360k ordinary-frame budget.

No battle renderer, deployment gate, save, bank or shipping group changed in
the review/approval step. Source commits: `8b3ba2b` (oracle/shared converter),
`aa3d878` (previews), `b81786f` (evidence docs), followed by this approval note.
All offline checks below already pass; do not rerun them merely to reproduce
the count. Current release is still the Formation release below. Installed
16KiB/peak RAM certification remains open; the user deferred difficult recovery
of the extra roughly2KiB. Bar/rumors/Propositions and Fur Shop follow playable
breeding, before Chapter I extraction. Human palette-only swaps stay excluded.
Preserve unrelated Tenchu/root work, the four untracked campaign `.s` files,
historical proofs/saves and their bytes/dates. The LAN gallery remains available
at `http://192.168.1.176:8000/`; leave it running.

## Completed source study: wide monster combat bodies (2026-11-14)

Read [history/campaign/MONSTER_COMBAT_REVIEW.md](MONSTER_COMBAT_REVIEW.md). Private PC-only
previews now cover16 selected families/48 real jobs: standing, walk, ordinary
level attack, hurt, Dead, plus hover/flight for the three flying sheets.44
retail-MIPS timelines/278 displayed records replay identically;16 compressed
attack pages match the original decompressor. Attacks must use that separate
page, selected by the SHP attack-start field, rather than idle-page fragments.
All16 approved standing planes remain exact. No new palette choice. Current
study shows1002 body renderings, outlined union35x36 before script offsets;
the64x64 preview canvas is not a shipping/cache format. Four malformed/complete
decoder boundaries pass. No TI build/native sweep/TiEmu or production change.

**Visually approved by the user:** `x/monster-combat-review/animations-1.gif`
and `animations-2.gif`; static poses/flight are alongside. The
GIFs sample body timelines only: script offsets are recorded, not projected;
no source battle timing/effect/impact fidelity is claimed. Then build the wide
battle renderer/cache/cover/water/flash/facing path, preserving48 cache entries
and13 actors, before enabling deployment and actual full breeding flows.
Current shipping remains the Formation release below; type3 vetoes remain.

## Latest: actual monster Formation/Status integrated (2026-11-14)

Read [MONSTER_FORMATION.md](../../campaign/MONSTER_FORMATION.md). Actual management/deployment
now borrow universal FMA1/ffma13082:16 approved body/portrait records,48 job
aliases,255 source monster names. Ten pictures retain accepted checksums on
PC/sanitizers; selected native Formation21E4/Status86E9 agree. Two real PC input
flows cover adult Status, full16 browsing, egg exclusions and human equipment
navigation. F1/F5 skips monsters on human edit pages, avoiding a bypass of their
menu lock. Existing egg dismissal/retry and42 host/867 C package checks pass.
No new allocation/cache, native sweep or TiEmu. The obsolete test_manage fixture
failure (expected3 units, existing FSV4 has5) reproduces at baseline; it and the
fixture remain intact. New actual-input coverage replaces reliance on it here.

Only packed ffmgcore/ffpccore, new ffma and manifests change. Stubs, battle,
28 images and all chapter payloads except ffpack remain exact. ABI92/356/FA04,
Save3992/Work29340/zone8702/companion3072 remain; no installed16KiB claim.
Matching groups: `x/monster-formation/release/`,441437+291789=733226 transport
bytes, key37f0ec2538ccb78ed0b0f20ef00cdedd. Protected19 and both accepted review
sets retain their bytes/dates; proof under `x/monster-formation/verification.json`.

**Next:** compatible wide standing/action/KO battle art and its cover/cache/
water/flash/facing integration, then real monster deployment/Save/Continue/
battle/results. Current placement and party selectors still reject all type3;
do not remove those vetoes before art is available. Actor cache remains48 and
ordinary actor slots16 columns; never pass monster gfx255 to the human lookup.
Use the16 selected family appearances, preserving48 gameplay jobs. The static
deployment picture is injected, not a playable-battle certificate. Do not start
Bar/Fur Shop or extraction yet; human palette-only swaps stay excluded.

## Approved: selected monster visuals and human palette rule (2026-11-14)

The user approved the selected16 monster appearances ("oui tres bien") and
extended the no-color-swap rule to humans. Read [CORE_RESOURCES.md](../../campaign/CORE_RESOURCES.md)
and `docs/working-rules.md`: choose one readable palette per distinct human
character/job sprite model, and share it across palette-only variants rather
than ripping them all. Keep genuinely different male/female designs, named
characters, costumes and story forms. Actual jobs, teams, stats, identities and
dialogue remain distinct; identified speakers retain their portraits. This
records future extraction policy, not a shipping rebuild or measured saving.
Continue the actual monster formation/deployment integration described below.

## Selected: one monster appearance per family (2026-11-14)

Read [history/campaign/MONSTER_FORMATION_REVIEW.md](MONSTER_FORMATION_REVIEW.md). Branch
`feat/fft-monster-formation-review` now prepares16 selected family appearances
for48 real jobs in actual PC Formation/Status/deployment pages. The user asked
for one appearance with the best contrast, distinguishing types by job names,
and delegated the choice. This settles palette selection; do not ask again.
`tools/monster_appearance.py` is the shared selection policy. Actual jobs, names,
stats, skills, breeding and save IDs remain distinct. Private FMR1 references
16 body/portrait pairs through48 aliases,14696 bytes instead of35768.
The full silhouettes fit32x26; Behemoth shrinks uniformly, without cutting its
body to the human16-column format. Proposed monster Status hides human Job Lv
and Total JP. Current pictures: `x/monster-family-review/review.png` and
`atlas.png`; old captures/proofs remain untouched. No production source/bank, save,
ABI, selector, cache, shipping package or CPU/RAM claim changes. Eleven private
page scenarios match PC/sanitizers and preserve Save/session bytes; no TI run.

Continue real formation/Status/deployment binding and the battle
loader's type3 gate together with compatible wider standing/action/palette/KO
art. Current shipping rejects all adult monsters as well as eggs; a placement
picture bypassing that selector is not proof of playability. Keep the approved
egg release and its capacities/budgets below. Share the selected family visuals
without rewriting real job IDs. Do not start Bar/content extraction prematurely.

## Latest: approved persistent calendar and eggs (2026-11-14)

Read [BREEDING.md](../../campaign/BREEDING.md). The user approved both pictures ("tres bien et
cintune"); decision markers are cleared. Actual management/date output remains
9C07/AA1B/E3DF/EAAA on PC/sanitizers/68000. Source egg art is pooled in universal
core FEG2 (640 bytes/four physical frames/eight logical variants), FWB1 rules285.
No cache/allocation growth for pictures; no fictional pilot monsters or eggs.

FSV7 Save3992 (+74) appends calendar69/RNG4/pad1 after the unchanged FSV6 prefix
and guest tail. FSV2..6 migrate to observed Jan1/era0; old elapsed travel is
unknown. One day per completed route leg, no idle/menu/reentry time or RNG.
Offspring are fixed at laying. Approved card/menu, default-No dismissal and
fighter exclusions are integrated. All normal/guest append/rebuild/recruit/
remove/permanent-death compaction paths carry metadata/raw bits. PC atomic
session writes preserve the prior file on failure; native Save pointers live
through deferred flush as before. World PRNG is the saved native xorshift family,
an adaptation of retail's clock reseed rather than a claim of exact PS1 RNG.

PC/sanitizers:271 backend/C0193379,90 migration/2B7ED894, actual map/management/
title Save/Continue/hatch/full16/two-leg/held-input/dismiss/retry flows. Three
real forced-guest battle chains (Save/decline/defeat/Continue) still pass, as do
251 story-scene checks and42 host/855 C package checks. Selected native:90
migration,114 actual SAVE/guest/egg compaction B00EEFA2, four reviewed pictures
and day/birth state380A142A; one13-actor equipment replay AA26/355148 cycles.
No whole TI sweep or TiEmu. New DAT validators account for native six-byte tags.

ABI92/ModCtx356/signatureFA04, Unit112/State2224/Work29340;28 images, splits9/18,
shards62994/63034/64650. Shared reader runs in pre-reserved companion op254
(1612 of3072); resident load_save callback never replaces the executing zone.
Zone8702 (was8842), seven game-block requests99266 (was99332); installed16KiB/
peak remains open. Battle input61491/headroom3445. Core427121+chapter291789=
718910 transport bytes, key 656593affdef2a427bec0030cb75fefd; matching groups
under `x/eggs/release/`. All old chapter payloads except ffpack remain exact.

**Next:** grown-monster formation sprites/status/deployment selection. Current
selectors reject all type3 monsters, so hatching/persistence does not yet make
the full combat breeding loop playable. Reuse/pool chapter art and source job
identities, preserve reviewed UI, and show a new picture if needed. Then Bar/
rumors/Propositions and full Fur Shop remain pre-extraction gates. Keep16 party,
13 actors,48 cache and3072 companion; no hard extra2KiB recovery or battle-family
queue. Protected19 byte/mtime checks and current proof: `x/eggs/verification.json`.

## Latest: calendar and breeding backend (2026-11-14)

Read [BREEDING.md](../../campaign/BREEDING.md). Portable daily calendar/egg/offspring/generation
rules now pass269 PC/ASan/UBSan boundaries,69509ED8; five FWB1 rejection suites
and ten original-MIPS daily-policy/hatch fixtures pass. One small68000 carrier
agrees on layout/pointers/arithmetic. No battle sweep, packaging or TiEmu.

FWB1 is285 universal rule bytes, extracted only under ignored `x/breeding/`;
growth/skillsets remain shared. Proposed WorldParty69 bytes hold calendar,
20 packed timers, birthdays and colors. It is **not appended to Save yet**.
Children are generated once at laying into ordinary16-slot SaveUnits, using
existing seed/raw-current storage. Source order, full-roster draws, guest
parents/donors, hatch exclusion and slot-metadata helpers are checked. This is
backend evidence, not real Save/Continue/travel/deployment integration; current
shipping FSV6/ABI91/Work29340/Save3918/zone8842 and story-choice groups remain.

**Next:** integrate durable calendar/egg migration and actual route-leg arrivals,
with all roster compaction/recruitment producers and egg exclusions; prepare
the real roster/egg/status preview for visual approval before retaining the
new picture. Use actual PC Save/Continue, repeated input/cancel/reentry flows,
then only the changed save/layout/native paths. Source travel adds one day at
each completed location-to-location leg, not each interpolation point or route
cost; script time jumps use a different original routine. Resolve a documented
chapter/event start date for legacy saves and a durable clock/RNG policy.
Current code does not yet recognize eggs outside the backend: do not enable
the generator in worldmap alone. See BREEDING.md for the integration contract.
Then Bar/rumors/Propositions and full Fur Shop remain pre-extraction gates.
The16KiB installed RAM/peak gate remains open; keep capacities and defer hard
RAM recovery. Protected19 bytes/mtime remain; evidence `x/breeding/verification.json`.


## Latest: story choices and conditional scenes (2026-11-13)

Read [STORY_CHOICES.md](../../campaign/STORY_CHOICES.md). The user approved the compact design
("tres bien le design maintenat"): smaller box, no excess top padding, glove
protrudes left like combat. Current production output matches F19D/4580 exactly.
FSC kinds6/7 implement choice/flag branches with forward destinations and pooled
FCX1 records. The prior STORY's fitted final question retains its portrait.
Held confirmation is disarmed; cursor/errors update immediately. Skip walks
forward but stops at unresolved eligible choices, without selecting an answer.

Effects preflight atomically: flags, guest recruit/remove, full-party rejection,
exactly-once markers. Native dirty scene_save stays visible between decisions,
reentry and scene_progress; the deferred pointer remains durable. PC writes a
temporary session and replaces it only after successful write/close/rename.
All three failure phases are injected, preserve the baseline and retry cleanly.
No second Save allocation, format/layout change or battle ABI change.

Backend81/FAD68EE4 remains PC/sanitizer/68000. Actual pooled scene251/1322A29E
passes PC/sanitizers, including actual title Save/Continue children and cold
scene replay. The shared native subset116/0DC86CDC checks pointer lifetime and
input/render/session paths; complete fixture frame peak339426 cycles. Five
host suites and legacy scene regressions pass. No broad native sweep or TiEmu.

Only `ffscore` changes in the core (plus manifest); BEATS3's native body is proven
identical and all battle/other child/content payloads are reused. Scene input
26283 (was21949), ABI91/F8B5, Work29340/Save3918/zone8842 and battle input61381/
headroom3555 stay. Core420024 + chapter291789 =711813 transport bytes, key
668a8d4b8281e62a6087d23389480f73; use `x/story-choices/release/`. No fictional QA
choice is shipped in the pilot. The16KiB installed RAM/peak gate remains open.

**Next:** breeding's reusable world calendar/egg/offspring/full-roster machinery,
then Bar/rumors/Propositions and full Fur Shop stock/purchases. Keep their chapter
unlocks and source rules, departure warnings, future event-specific handlers,
character templates/transitions and real campaign content explicit. Do not start
campaign ripping or a new combat-family sweep merely because choices now work.

## Latest: persistent story guests (2026-11-13)

Read [GUESTS.md](../../campaign/GUESTS.md). Four FSV6 guest slots preserve16 normal party slots.
Shared serialization/restoration retains EXP/JP/levels, equipment, quarter Brave/
Faith and current raw stats. Stable FGP1 keys survive encounter-slot changes;
absent guests remain in reserve. Overflow rejects entry; remove/recruit hooks
are atomic in-memory operations, with full-party recruitment leaving both rosters
untouched. Guest equipment counts toward99-owned stock. The shipping pass now
builds one12-byte `ffgu` from the pilot's `persistent_guests` declaration (Delita4
in Gariland); fixed Orbonne prologue actors remain encounter-local.

PC/ASan/UBSan and actual68000 guest SAVE/restore pass104 checks/11AC3656.
Three real PC/sanitizer child-process chains pass Save, decline and defeat/
Continue with byte-identical snapshots; Delita naturally grows15/EXP91/TJP210
at the checkpoint ->16/EXP0/TJP302. The full16-player roster stays full.
Package checks42 host/831 C pass. Selected native scene/save198/5501566B and
13-actor equipment AA26/355080 cycles pass; no native sweep/TiEmu. Historical
manage-test's three-vs-five-unit fixture mismatch remains known; focused raw-
management guest-tail/job/save checks and title/deployment/world/scene pass.

ABI91/ModCtx352/F8B5, Work29340, Save3918/FSV6,28 images, zone8842;
Unit112/State2224 remain. Native seven game-block requests99332 (+884), actual
battle input61381/headroom3555. Cold result/grid/glyph setup is RESOURCES17..20;
guest bind16 returns before PARTY15 restores. Shared rules/cache capacities stay.
Pilot core416987 + chapter291789 =708776 transport bytes, key
165279dae1c252e57b85cbc33e976fcb. Use matching `x/guests/release/` groups;
old chapter art/encounters remain exact. Protected19 byte/timestamp checks pass.
The16KiB installed free-RAM/peak gate is still open; difficult recovery is deferred.

**Next:** story choice/effect opcodes and recruitment/refusal/conditional flags,
using the guest lifecycle hooks and a durable atomic Save. Show any new choice
presentation for visual approval before integrating it. Then breeding, Bar/
rumors/Propositions and full Fur Shop machinery remain pre-extraction gates.
Authored retail chains, character transitions and remaining monster artwork
are content work; no campaign ripping or generic combat-family queue yet.

The earlier deliveries below retain their dated formats/budgets.

## Current state (2026-11-12): Chapter I actions, 155 of 155 executable

### Latest delivery: consecutive battle checkpoints (2026-11-13)

[CHAINS.md](../../campaign/CHAINS.md): real separate PC battle/title children now exercise
Save/decline and defeat/Continue without a map detour. Fixes: snapshot step flags
before a child relocates the manifest; accept FSV4 in supervisor progress, with
shared per-version length/roster checks. Packaging aligns battle skip_flag/WON
and requires a persisted flag for battle Save proposals. `checkpoint_version:1`
requires the corrected matching core; FKP1/FSV5/ABI90 remain.

Three PC/ASan/UBSan flows pass: six full8553-update wins (26 actions/3 guest
actions each) plus one deliberate protected-guest loss. All session/slot/child
snapshots match byte-for-byte. Full16-party capacity, forced guest AI, player
XP/JP/level carry, reward receipts and eleven undeployed records pass. Each
child invalidates every borrowed manifest pointer; the old supervisor fails
that relocation control. One small native carrier passes38 boundaries/FFFFFB80;
42 host/819 C package checks pass. No native full fights, ABI/render sweep,
overlay rebuild or TiEmu. The fixture borrows one arena twice; it is not retail
campaign extraction or an authored shipping chain.

Only fftstory changes (+74 bytes); all battle/28 image/menu/scene/content bytes
are unchanged. Real pilot core414169 + chapter291735 =705904 transport bytes,
key89b137c4932f78229aec9a87f0965a26. Battle input61317/headroom3619, ABI90/F4D0,
Work29314, Save3204 and zone8698 remain; 16KiB/installed peak is still open.
Private proof/groups: `x/chains/verification.json`, `release/`, `fixture-package/`,
`binary-reuse.json`; capture `review/save-between-battles.png`. Protected files
retain bytes/mtime. Use PC-first `make campaign-chains-check CHAIN_INPUT=...`.

**Next:** persistent story guests, then choices/world-party side systems. Source
read confirms ordinary slots0..15 plus separate guest slots16..19. FSV5 has no
persistent guest records: fixed guests work in battle but their EXP/JP/equipment/
identity progression is recreated each encounter. This is a core gap, not only
future content. Design keyed guest persistence/migration without reducing the
normal16-slot roster or copying art. The imposed-guest row is not fully done.
Do not jump to campaign ripping or route automation; preserve breeding, Bars/
rumors/Propositions, Fur Shop and Brave/Faith departure UI in the queue.

### Latest delivery: large named objectives (2026-11-13)

[OBJECTIVES.md](../../campaign/OBJECTIVES.md): the user approved the large Lato names
("ouais valide"). Ordinary elimination, named target, protected ally and both
are integrated. FGO1 `ffgo` is one optional chapter-wide pooled bank; explicit
slot masks, source roles and final unit names bind after saved party/fixed guests.
RESOURCES26/op15 returns before any turn/outcome image. No frame-time file or
font work; direct archive strips reuse the approved renderer. Do not author
randomly named targets without fixing their identity. One target/protected ally
is the bounded title format; more complex scripted objectives remain content.

Protected loss/ordinary allied defeat/mandatory Ramza loss take priority over
simultaneous target victory. HP0 or permanent removal satisfies the target;
Petrify/hidden/off-camera alone does not. Existing settled action/response/Mime
boundaries remain. Later CT Reraise is not immunity to a settled HP0 script.
Successful result saves now sync the live bag and consume found/stolen queues,
fixing repeat-save loss of awarded bag items and duplicate collected receipts.

PC/ASan/UBSan:19 policy boundaries,25 original-MIPS conditions/outcomes,
61 actual action/save checks0B3C2C52, five bank tests, four exact approved
screens7371/2368/4980/168F. Native checks are selected ABI/layout/archive/
ORDER-PARTY-SAVE/budget carriers, not a whole combat sweep; no TiEmu touched.
The normalized ordinary pilot retains81/AE9CFD31 and14/2CD70391. Save-only
regressions pass PC/sanitizers, including found/stolen repeated settlement.

ABI90/ModCtx352/signatureF4D0; Work29314 (+4) keeps hot fields at their old
offsets by placing the archive pointer at the cold tail. Unit112/State2224/
Save3204/FSV5/FCD5 remain.28 overlays, zone8698; shards63030/64272/61052.
Caches and seven allocations remain (requested game blocks98448). Resident input61317/headroom3619 (+106 program-RAM bytes vs KO); matching
pilot core414095 + chapter291735 =705830 transport bytes,
key09eefbf25ef805acf4e6af9fb71c29a7. Combined-title frame342048 cycles/168F;
13-actor equipment peak355076 cycles/AA26, both below360k.
356 bindings and real ABI89 export rejection pass. The16KiB/installed-peak gate remains open; difficult
recovery is deferred. Do not use the pre-KO15171 estimate as current free RAM.

Evidence: `x/objectives/verification.json`, `final-check/`, `bindings/`,
`capacity/`, `package-check/`, `save-regression/`, `pilot-flow/`, `release/`.
`production-review/` reproduces approved pixels through the actual engine.
The human pilot has no unused `ffgo`; chapter-specific objective metadata and
aftermath are future authored content. Approval is recorded; its marker cleared.

**Next:** authored guest/chain-with-Save integration, then story choices and the
remaining [prerequisites](CAMPAIGN_PREREQUISITES.md). Breeding, Bars/rumors/
Propositions and the Fur Shop remain pre-extraction requirements. Do not jump
to installed-route automation or claim full monster chapter artwork.

### Scope extension before campaign extraction (2026-11-13)

The user added monster breeding, Bar/rumors and poaching to the readiness gate.
[Initial GameFAQs overview and code audit](CAMPAIGN_SIDE_SYSTEMS.md) separates
original unlocks (I rumors, II Propositions, III Fur Shops) from reusable core
machinery required before extraction. Direct GameFAQs fetches are blocked;
the survey uses indexed excerpts and labelled local source reads, not a new
retail oracle. World date/eggs/away workers/Bar state and Fur Shop transactions
are missing; current support471 directly gives party inventory, not shop stock.
Do not mark these complete under generic combat coverage or drop them because
their shops/jobs unlock later. CHAPTER1_READINESS and CAMPAIGN_PREREQUISITES
carry the full queue. Continue target/protect objectives first. No runtime,
ABI/save/package/art or TI change belongs to this documentation addition.

### Latest delivery: approved monster KO rendering (2026-11-13)

[Monster KO rendering](../../campaign/MONSTER_KO.md) preserves the approved tail/flame/feathers
and fallen bodies. Optional chapter FKO1 stores11 physical poses in2876 bytes.
Shaded halves reuse two existing cache entries per KO; validate both remembered
keys and pose/job/feet/depth/camera/immersion. Restore normal cover on revival.
No heap/cache/layout growth. ABI89/Work29310/Save3204/seven blocks98444/zone8698
and all28 overlays remain. Input61211/headroom3725 adds3590 program-RAM bytes;
16KiB/installed peak stays open and older free-RAM estimates predate this growth.
Difficult recovery remains deferred. Matching pilot core412690 + chapter291735,
key0a6f05fdec1f5dd1e3eaf1c97f717351. No unused monster bank is shipped in the
human pilot; `release-with-ko/` is private inspection content. Full standing/
action monster art, other palettes and authored encounters remain.

PC/sanitizers and one actual68000 carrier pass131 checks/59645262,32 equal
screens and24 exact approved pictures. Five selected13-actor cases pass360k
(KO318768, dissolve262086, transition296802; human344308/357644). Seven host
tests, package42+819/94924924 and normalized PC save/aftermath flows pass.
Their old FSV4/FSV5 test-input mismatch reproduces at baseline7bf703c and is
fixed in the fixture. No hardware run or broad native sweep. Evidence:
`x/monster-ko/verification.json`, `verified-integration/`, `verified-capacity/`,
`morph-transition/`, `release/`. Approval is recorded and its marker cleared.

**Next:** targeted/protected encounter objectives, then authored guest/chain-
with-Save/choice content. Keep history/campaign/CAMPAIGN_PREREQUISITES.md complete; do not jump
to installed-route automation or claim full monster chapter artwork.

### Latest delivery: four traps (2026-11-13)

The user approved the trap box. [Four traps and persistent level-down](../../campaign/TRAPS.md)
deliver all four effects, accepted-move/pickup/discovery ordering, KO/Sleep and
source reaction/RNG boundaries. FCD5 identifies the source map per encounter;
FSV5 preserves current raw stats across Degenerator, job changes, levels and saves.
ABI89/ModCtx352/signatureF3CB, Work29310/Save3204; PARTY16/ORDER8 balance the
three existing shards62758/64232/60004. Zone8698, seven blocks98444, actual
input57621/headroom7315. Matching core410040 + pilot chapter291735 bytes.

PC/sanitizers pass632 mechanic checks and the unchanged complete Sweegy trace/
save semantics. Selected real68000 checks pass83 overlay/save assertions with
four equal trap screens,356 bindings, actual88 rejection and the final13-actor
frame cases (peaks337162/357620, ECF7/AA26). Header snapshot reuse fixed the
initial416-cycle equipment-entry overrun. Numeric/layout evidence is reused
where unchanged. No whole sweep, content census, art regeneration or TiEmu.
Private evidence/groups: `x/tile-traps/verification.json` / `release/`.

**Next:** source-specific monster KO poses, then targeted/protected objectives,
authored guest/chain-with-Save integration and story choices. Keep the complete
queue in history/campaign/CAMPAIGN_PREREQUISITES.md; do not jump to installed-route automation.
Brave/Faith warnings/departures and the16KiB RAM/installed-peak gate remain open;
difficult RAM recovery remains deferred. Old88 groups are historical, never mix.

### Resume here (scene/save delivery, 2026-11-13)

The user put [this prerequisite list](CAMPAIGN_PREREQUISITES.md) ahead of the
installed-route automation: scene ESC/confirmation, debug keys, four traps,
monster-specific KO poses, persistent battle results/Brave/Faith/level-down,
chains with Save proposals, imposed guests, objectives and story choices.
[Scene/save fixes](SCENE_SAVE_FIXES.md) deliver the shared safe ESC confirmation
and permanent Brave/Faith/raw-stat persistence. The user approved the box on
2026-11-13. PC/sanitizers, selected real68000 scene/save/binding/layout checks,
two render-budget cases and the final normalized package/save checks pass.
ABI88/ModCtx352/Work29308/zone8698; matching groups rebuilt, previous87 rejected.
True input57275/headroom7661; core406084 + chapter291731 transport bytes.
No hardware session or whole-suite TI sweep. Source audit, remaining work and
private evidence: history/campaign/CAMPAIGN_PREREQUISITES.md / `x/campaign-prerequisites/`.
The user's last story-choice sentence was truncated; an async clarification is
pending. Do not lose the rest of this request or jump straight to automation.

**Original next (traps delivered above):** source-specific monster KO poses, encounter
objectives/guests, consecutive battle/save integration and story choices. The
16KiB goal remains unpassed and difficult RAM recovery remains deferred.

### Previous checkpoint (archive planning; RAM refactoring deferred, 2026-11-12)

**User steering:** look for an easy roughly2KiB RAM saving; if complicated,
proceed to the next step. A bounded source audit found no selected low-risk
saving without touching active buffers, measured caches or the reserved3072-byte
companion envelope. Further RAM refactoring is deferred. The16KiB goal is **not
passed**: installed diagnostic14058/max13042, production estimate15171.

**Latest delivery:** [Chapter I archive plan](CHAPTER1_ARCHIVE_PLAN.md).
A host-only command binds actual package groups/manifests to the current R4
core and combines dated13-map estimates with all raw-colour bytes (no deduction
of the replaced compressed colours). Projected chapter1869336 versus allowance
2163895 leaves294559 planning bytes. All13 cached cropped-depth sets fit;
Zeklaus still needs its width crop. This is an estimate, not assembled content
or actual Flash certification. No new TI checks, engine/layout/ABI changes,
asset extraction or census. `x/chapter1-archive-plan/verification.json`.

**Next:** automate the installed chapter route with PC-first preparation and
one targeted emulator milestone for AMS/link behavior, then interface review.
Full content assembly, Flash and RAM peak/contiguous/reentry certification remain
open. Do not resume extensive RAM work or the native sweep merely to reach16KiB.

### Previous delivery (archive reach colours, 2026-11-12)

**Latest delivery.** [Archive reach colours](../../campaign/CORE_REACH_ARCHIVE.md) removes the
row-backup pool, unused native half buffer and wide sort scratch. Work29282
(-8182), true production input57275/headroom7661 (-456 input), ABI87/ModCtx352/
zone8698. Net simultaneous production RAM saving8638 bytes. R4 keeps raw shared
colour planes in the archive and compressed depth; install matching new groups.
Private production core405033 + chapter291731 bytes, not a full Chapter I pack.

PC/reference/sanitizers agree on384 per-phase reach hashes, the complete Sweegy
fight/save, packages and rendering. Selected68000 checks cover the changed layout,
256-node sort, bindings and frame budgets; ordinary peaks335008/355298. The user
approved the two-pixel dense-range correction caused by the former128-row overflow.
One private **installed supervisor** Titanium run works and returns0; free14058/
max13042 with diagnostics. Estimated production free15171 is still below16KiB;
peak/contiguous/reentry certification remains open. Exit free delta-140 is logged.
Evidence: `x/archive-reach-colours/verification.json`. No103-target sweep repeated;
historical artifacts, unrelated files and the user's emulator were preserved.

**Original next step (superseded by the user steering above):** recover the remaining measured RAM deficit, verify production installed
peak/contiguous RAM, then finish chapter archive assembly, one-command native
chapter route and interface freeze. Do not repeat the old sweep per lot or reopen
generic combat families. The previous ring-backup proposal is now delivered.

### Previous delivery (bounded grayscale RAM, 2026-11-12)

**Previous delivery.** [Battle RAM follow-up](CORE_RAM_MARGIN.md): the fixed hidden
render target now holds100 rows instead of128, with clipping and guarded PC/
sanitizer/native comparisons preserving visible output. Production saves1692
bytes net; true TTPack input57731/headroom7205, ABI86/zone8698/Work37464 remain.
The headroom helper now includes TTPack's two-byte length word; the preceding
57733/7203 report was payload-only (true packed57735/7201).
One private Titanium session verifies grayscale, keyboard rotation, heap blocks
and return cleanup. Instrumented free heap is9606 bytes, **not** the16KiB target
or an installed supervisor-flow peak certification. Only TURN1/RESULTS7 images
change versus Sweegy, with unchanged lengths/header; historical groups/states
are untouched. Evidence: `x/battle-ram-margin/`. No combat sweep was repeated.

**Next:** continue RAM recovery (ring backups, their scratch aliases and further
measured savings), then installed-flow peak/contiguous RAM, archive budget,
one-command native chapter run and interface freeze. The100-row proposal below
is now delivered; old11.4KB and4.6KB-deficit figures are historical.

### Previous delivery (Sweegy rules/save integration, 2026-11-12)

**Latest delivery.** [Sweegy monster battle](CHAPTER1_MONSTER_BATTLE.md): three
complete production-update fights on PC/ASan/UBSan,13 actors on source MAP074
terrain with ENTD180 monsters/guests and frozen generation inputs. Two victories
and one defeat cover114 actions, including46 monster actions and Self Destruct.
Initial fixed-unit Float and reward payment outside Gariland were real bugs,
now fixed in PARTY8/SAVE4. One selected68000 boot/save run agrees with PC
(45 checks/C024ACA4); no full native fights/sweep or live-emulator run.
ABI86/zone8698/input57733/headroom7203 and layouts remain. Evidence:
`x/chapter1-monster-battle/`. PC-first validation below supersedes per-lot sweeps.

**Previous validated lot.** **`feat/fft-self-destruct-ai`**, based on `main` d2e585a,
validated source head **fea4e51**. Its eight commits add Self Destruct to the area AI
(75fe44b), fix Jump's formula-id collision (6a80b7d), repair drifted core checks
(3f1b160, eb0a617, 59bc8c6) and document the work (1d4af4b, a63cf45, fea4e51).
That sweep's continuation changed documentation only. The user's own uncommitted
files, tenchu, `.gitignore`, `README.md`, `check_*.s`, are not ours: leave them.

**Final sweep completed.** The detached sweep was still running when resumed; it was
left uninterrupted. All **103** `core-*-check` targets selected from the Makefile
(excluding `source`, `packages`, `profile`) finished with rc 0. The shell then ran
`check.py`: all **37 PC/68000 campaign replays** pass, with the exact same result rows
(pixels, state hashes and recorded saves) as the preceding run. `tools/headroom.sh`
reports **input 57,733, headroom 7,203, zone 8,698**, matching the expected build.

**Evidence.** `x/core-sweep-20261112/verification.json` records the tested commit,
all 103 target names, return codes and log hashes. The directory contains copied
per-target logs, the completed `summary` (`ALLDONE`), `replays.log`, `replays.json`
and `headroom.log`; it no longer depends on the old session's `/tmp` scratchpad.
All 18 tracked unrelated modifications/explicit `check_*.s` files retain their
initial bytes and modification times. The live emulator was untouched.
No sweep rerun is pending for this lot. `make -k check`'s known `manage-test` failure
is separate and was not rerun in this continuation.

**Verified on the branch before the final sweep** (each PC = sanitizers = 68000): every
target that had failed, rerun green after its repair: area-ai B10402B5, batch 94558E80,
area-forecast 4B89E4DD, area-ct 11D6FCB4, targets 9F81A9CC, reactions B3886956,
lancer-jump 0D8F8FB5, actions 3BD1B082, elements, incapacity, sleep, percent, weather
67702743; status-strike D0FD4866 / 80C99485 / 9807256F; ai-techniques 95125A29 (1,705
checks); jump E23CBC36. An earlier pass of the other targets (before the id change 100 ->
101) was green except those listed.

**Not done.** The first complete monster rules/save replay now passes, but its
scenery, monster actor banks, event content and installed chapter route remain
content work. Next core-readiness work: remeasure/recover the16KB battle RAM
margin, confirm the final archive budget, automate the installed native chapter
flow and freeze the core interface. The AI's choices on these
techniques were not compared with original AI traces (Self Destruct's rule, Mighty Sword
and the Ruins losing to Attack, Dark Sword and Magic Ruin worth nothing against a
non-caster); exact PS1 AI and possible dead scalar AREA code are separate work.
See `history/campaign/CHAPTER1_READINESS.md`; its11.4KB RAM measurement predates the companion
reservation and subsequent program growth.

Read first: [Chapter I readiness](CHAPTER1_READINESS.md), [Companion](../../campaign/COMPANION.md),
[Holy/Mighty/Dark Sword](../../campaign/HOLY_SWORD.md), [Ruins](../../campaign/RUINS.md), [HW3Patch uses](HW3PATCH_USES.md).

**User decisions (binding).** Titanium + HW3Patch only (TI-89 HW2 dropped; `launcher.c`
refuses to run without HW3Patch). Techniques of non-canonical jobs, monsters and bosses
belong to the core, never to chapter packs. **Nothing of the battle core is duplicated in
the companion image**: a technique that is a variant of a core formula goes into the core's
own code (a flag, a parameter); the companion (`MOD_COMPANION` 27, preloaded block of
`FFT_CORE_COMPANION_MAX` 3,072 bytes) only holds rules the core lacks, and is still empty
(probe only). Emulator checks read RAM/logs (`ti-mem`, `tilog`, `fftmem.py`), not PNGs.
French replies; commit with `ti-commit` (branch per task, explicit paths, merge when green).

**Previously merged on `main`:** HW3Patch check + heap module zone; monster
actions copying verified records (`MONSTER_ATTACK`); companion mechanism + preload; formula
0x4E (formula 0x08 without Faith); Holy Sword 0x2D incl. Holy Explosion's line; Dark Sword
0x2F (MP drain); Mighty Sword 0x2E (strike + equipment break); Ruins 0x1A/0x1B. Bug fixed on
the way: Holy/Dark/Mighty Sword use the raw PA (a knight sword's Attack takes PA x Brave).

**Method that works (repeat it per family).**
1. `tools/chapter_audit.py`: the missing actions and who uses them.
2. Read the retail handler in `sources/fft_decomp/src/battle/` (dispatch table at
   0x8018f610 + 4 x formula; assert the entry in the oracle). Model behaviour, never
   translate.
3. Oracle with Unicorn on the real MIPS (`tools/holy_sword_oracle.py`, `tools/ruin_oracle.py`
   are the templates): controlled RNG hooks, header of compact rows for the C check.
   The retail pre-formula setup fills fields the handler reads: ability block +0x1C base
   hit (100), +0x12/+0x13 target/attacker Faith copies, +0x3E the equipped weapon data;
   attacker/target action data pointers at 0x80192d8c/0x80192d90.
4. Core: find the family it varies (`cast_rules.h` formula bitmaps, `magic_prepare.inc`,
   `magic_math.inc`, `charge_query`/`sword_skill_amount` in `fft.c`, `status_commit.inc`),
   add the exact retail record in `tools/common_tables.py`, register it in
   `check_offensive_magic.py`'s catalogue lists.
5. Check program (`check_ruin.c` / `check_holy_sword.c` pattern): replay the oracle rows
   through the core, then production casts (`cast_order` + `impact`). `make core-*-check`
   runs PC, sanitizers and the 68000 build under `ti-cycles`; these targets are not in
   `make check` (project convention). Then `make -k check`, `check.py` (37 replays),
   `tools/headroom.sh`, `tools/chapter_audit.py`.

**Evasion gate (a mistake made and fixed here).** A handler calling the physical or
magical evade helper does not mean the ability can be evaded: the helper's final stage only
runs when the record's flags_4 has 0x02. Read `raw[6]&2` before giving a record `AF_EVADE`,
and put evasive gear on oracle and check targets (zero evasion hides the difference). Holy,
Mighty, Dark Sword and the Ruins are never evaded; the monster 0x50 strikes (flags_4 0x12)
are.

**Pitfalls met.** A 68000 check program over 65,514 bytes fails to link: pack oracle rows
(u8 inputs) or split the program (`check_dark_sword.c` includes `check_holy_sword.c` with
`DARK_SWORD_CHECK`). A helper used by `magic_prepare`/`action_resolve` must be included
where those compile (module images): `DISP16 <symbol>` from `module.py` means a missing
include (`equip_break.inc` is now included by both). `--pc-only` does not rebuild the data
banks: run through `make`. Check binaries must run inside a data folder
(`check_flow.data_links`). CT abilities return 2 from `cast_order` (deferred). Test sets: use
Brave below 100 (a Brave of 100 hid the knight-sword bug). Known failure, unrelated:
`manage-test` aborts.

**Numbers now.** True resident TTPack input57,731, headroom7205 bytes; zone8698; ABI86. See the two-byte reporting correction above.

**Chapter I actions are complete (155 of 155, 2026-11-11).** The last three (Black Ink,
Look of Devil, Look of Fright; flags_4 0x20 `DIRECT_TARGETING`) resolve one panel through
the weapons' direct trajectory: the resident fetches the recipient from the PLANNER image
before each TARGETS entry (`cast_direct_fetch`, as `hamedo_line`); do not copy the
trajectory into TARGETS (it grew the zone by 1,100 bytes). Details and checks:
[Monster status strikes](../../campaign/MONSTER_STATUS_STRIKES.md).

**The AI uses them (2026-11-11).** `make core-ai-techniques-check` (`check_ai_techniques.c`):
the real planner picks and the production order executes the monster techniques, the
direct-targeting ones (clear line, ally or enemy on the line) and Holy Sword; 95125A29,
1,705 checks, PC = sanitizers = 68000. Not preferred to Attack in that fixture: Mighty
Sword, the Ruins; no value against a non-caster: Dark Sword, Magic Ruin.

Self Destruct is offered too: the caster is one of its own victims, the ordinary sum
decides (not compared with an original AI trace).

**Sweep of the core checks (completed 2026-11-12).** The `core-*-check` targets are not in
`make check`, and several had drifted during the lots above; all 103 selected non-source
targets now pass (evidence above).
One real regression: Odd Soundwave's core id 100 was Jump's (`JUMP_FORMULA`), so Lancer
Jump went through the magic pipeline; the id is 101 now (`core-lancer-jump-check` caught
it). The other failures were fixtures written for the earlier catalogue, repaired:
synthetic records in the monster interval 0x100..0x16F need a monster caster
(`fixture_monster.h`/`.py`: batch, area-forecast, area-ct, weather); cases built on a
weapon skill carrying AREA without being an incantation (Stasis Sword before Holy Sword)
are retired (area-ai, reactions, actions, incapacity, sleep); power-255 overflow profiles
are skipped (bit 7 of the power marks formula 0x4E; retail powers stay below 128:
area-forecast, elements, weather); targets (0x62 and direct targeting are owned shapes);
percent (the catalogue validation is RESOURCES op 14). **Validation policy updated by
the user, 2026-11-12:** PC tests, sanitizer replays and complete gameplay/save flows
first; selected TI checks only for changed native-sensitive paths. Do not repeat
the whole native sweep after each lot; reuse this completed baseline.
Before choosing a core pseudo-formula id, grep the existing ones (99 Throw, 100 Jump, 101
area cleanse). Possible cleanup: the scalar path of a non-incantation AREA skill (the old
cross splash) has no record left and may be dead code in the resident.

**Next.** The complete Sweegy rules/save replay now passes (latest delivery above).
Continue [Chapter I readiness](CHAPTER1_READINESS.md): battle RAM margin, archive budget, a
one-command native chapter run. Other open: 0x4E area/line shapes and its direct oracle; a
direct-targeting cast aimed at an empty panel resolves to nobody (the source can still hit
a body on the way). Test seeds: spread them (`(k*0x9E3779B1)|1`), small xorshift seeds give
tiny first draws and always pick the first random choice. The core id 101 is
`FORMULA_AREA_CLEANSE` (source 0x38 on the batch). A check fixture that goes through
`cast_order` must respect the order's own range and height rules (a flat `W->hs` is not
enough: `map_tiles[].stand`).

**Historical readiness plan (2026-11-10): [Chapter I readiness](CHAPTER1_READINESS.md)** — ragged depth, the map envelope and the RAM message were done (~11.4 KB free before the companion reservation); the hidden gray buffer and ring backups remain to reach 16 KB. Then the archive budget, a one-command native chapter run and a frozen core interface. Use the current headroom above.

Current optimization checkpoint (2026-11-07): [Final pass](../../campaign/CORE_OPTIMIZATION.md).
The shared actor cache tries its remembered entry, validating its current key
before using it. Scene pictures reserve their actual maximum width per set:
Orbonne16800 instead of24000 bytes, Academy/title12000. PC scene reentry frees
old allocations. Board/rotation-replay ordinary averages improve2.1%/2.7%, with
identical pixels; all ordinary13-actor peaks remain below360k. ABI80/layouts,
27 images and zone8690 remain; TTPack64911 leaves25 bytes. Core393176 and
chapter213249 transport bytes. Use matching `x/final-opt-pass/release/` groups;
the core key changes. Evidence: `x/final-opt-pass/verification.json`.

Previous resource checkpoint (2026-11-07): [Shared resources](../../campaign/CORE_RESOURCES.md).
Shipping normalization removes duplicate engine-art tails and legacy encounter
tables, keeps sprites/identities pooled, removes the unused Orbonne title strip,
and shares arena banks and scene blobs across the active chapter. Read the
ownership rules before adding any arena/scene/intro. `resources.json` audits the
delivery. ABI80/348/signature0A92,27 images; RESOURCES26 load10/route11 replaces
NATURE's cold loader, returning before PARTY12. Zone8690 and gameplay/save/heap
layouts remain; actual TTPack64873 leaves63 bytes. Core393134 + chapter213249
transport bytes, net9135 saved versus the preceding two groups, including code.
Use `x/chapter-dedup/release/`, its INSTALL and variable lists. Existing ABI79
cores must be replaced once; later content-only builds reuse the core exactly.
PC/sanitizers/68000 sharing/scene/routing, pilot flow/save and native budget
evidence is in `x/chapter-dedup/verification.json`. The pilot is still incomplete.

Previous distribution checkpoint (2026-11-07): [Core and chapter packages](../../campaign/CORE_PACKAGES.md).
Build `make packages` for separate core/content groups; `make chapter-package`
reuses the exact installed core without compiling. FKR1/FKP1 metadata validates
dependencies and build matching; the chapter supplies sequence and encounter
routes. ABI79/348/signature0991, zone8690, Work37460/FSV4 remain. Shards are
55616/61352/56298; TTPack64893 leaves43 bytes. Only NATURE's cold code changes;
25 other images retain exact bytes after signature normalization. Core384601
and pilot chapter230917 transport bytes; the chapter is not full Chapter I.
Use `x/chapter-packages/release/` and generated INSTALL/variable lists. Preserve
all save slots, core variables and historical evidence when swapping packs.
Next work is campaign content within the existing envelope, not more combat
families. Existing pilot-specific flow/script hooks are documented limitations.

Previous storage checkpoint (2026-11-07): [Shared identities and module factorization](CORE_FACTORIZATION.md).
ABI78/348, FCP2/FMG3/FCD4;46 shared portraits and510 shared names preserve every
reviewed use. The packed package is611132 bytes/44 variables; controlled rebuilt
baseline622372, net-11240. Module shards55616/61352/55200, zone8690; Unit112,
State2224, Work37460, Save3202/FSV4 and48 actor frames stay. TTPack64913/64936
leaves23 bytes: preserve this bound and source/image format matching. Arithmetic
wrappers are retained by two-pass compiler discovery, never by editing opcodes.
Combat completion remains201 actions/78 RSM; no new family/mount queue.

Current combat integration (2026-11-07):
[Shared heights, AI evaluations and stabilization](../../campaign/CORE_FINAL_COMBAT.md) is the
active checkpoint; the remaining-work lists in older entries below are history.
Shared donor heights, friendly panel collateral, origin-dependent Reflect and
mutable/innate status utility now feed the native evaluator. AI work is sliced
and idle menus avoid unnecessary module loads. ABI77/348,26 images, Work37460,
zone8880; actual TTPack64797/64936 leaves139 bytes. Unit112/State2224/FSV4 stay.
All6605 focused checks agree PC/sanitizers/68000; ordinary13-actor frames and
planner quanta pass360k. Cold loads/rotations retain their documented latency.
RAM residency drops13810 bytes on Gariland without reducing the48-frame actor
cache. Status/AI and rotation/reach buffers share storage at exclusive phases;
real grayscale startup and two packed battle boots/exits pass. All99 campaign
regression suites pass without cached results.
Generic coverage is201/201 actions and78/78 R/S/M consumers: no implicit new
combat-family queue, and no mount/rider completion requirement. Content/tools,
future maps and exact PS1 AI remain separate scope. Preserve standard groups,
live TiEmu and protected proof/save bytes AND dates; use private outputs.

## Historical checkpoints

**Historical integration — direct projectile interception, 2026-11-06:**
[CORE_DIRECT_INTERCEPTION.md](../../campaign/CORE_DIRECT_INTERCEPTION.md). Direct weapon rays
resolve the first body instead of returning a blocked shot. Shared panel
preparation, actual-recipient previews and Attack/due Charge/Counter/Hamedo
retain one command/payment/reward root. Direct AI masks conservatively accept
only the intended recipient. Generic nonweapon rays retain their policy.
Normal36/Frog-Chicken24/KO12 boxes exclude absent/airborne actors. ABI75/348,
Unit112/State2224/Work46770/Save3202/FSV4/five blocks/zone8596 remain. Only
PLANNER24 changes (+152 ->6744); shards58230/61718/57068. Actual resident bytes
are identical: input64897 leaves39.50 retail routing controls plus508 logic
and24 HUD checks match PC/sanitizers/68000. All13 affected suites and native
Gariland/Orbonne flows pass. **Interactions remain open:** wider
mounted/cooccupant height producers and innate/collateral/Reflect AI fidelity;
then full-frame/stack/residency/TI stabilization. Generic counts remain201/78.
Preserve live TiEmu, standard groups and protected proof/save bytes AND dates.

**Historical integration — weapon panel victims/previews, 2026-11-06:**
[CORE_PANEL_VICTIMS.md](../../campaign/CORE_PANEL_VICTIMS.md). Every occupant of a validated
weapon panel is prepared before impact, in slot order, one hand at a time.
Existing animations present victims in order; later hands revalidate the fixed
panel. Reactions/rewards remain one root. Each victim keeps its own proc packet;
late invalid targets reject and positive drain cannot implicitly revive a KO
actor. Endpoint cooccupants no longer block a direct weapon ray; intermediate
body blocking is retained. Preview/card follows the actual recipient, with xN
for several listed occupants and Miss0%/no recipient card when blocked.
ABI75/348 supersedes ABI74 ownership: PLANNER1 geometry -> deferred FORMULA14
freeze, PLANNER3/4 previews -> NUMBERS6, PLANNER5 next victim/hand (not RESULTS4).
WEAPON6 remains scalar-cache preparation. Requests16/32 are drained after owners
return; no executing image loads another. left bit128 means frozen victims,
low bits retain remaining hands. Unit112/State2224/Save3202/FSV4/five blocks stay;
Work46770 adds138, zone8596 shrinks8, shards58230/61718/56916. Actual raw64895,
input64897 leaves39 bytes. Focused logic527/8864C62B, HUD33/3FEC3500 and capacity
66/C32255C0 agree PC/sanitizers/68000. **Interactions remain open:** direct
intermediate interception, wider mounted/cooccupant/innate and collateral/
Reflect AI fidelity; then frame/stack/residency/TI stabilization. No generic
family queue is reopened. Preserve standard groups, live TiEmu and protected
save/proof bytes AND dates; private outputs only.

**Historical integration — native ballistic weapons, 2026-11-06:**
[CORE_ARCS.md](../../campaign/CORE_ARCS.md). Bow shots now try lower/upper arcs, source-style
interceptor priority and both terrain layers. Attack/Charge and shared response/
Mime preparation resolve the actual recipient before formula RNG; Hamedo uses
that geometry. The native64-step ballistic model deliberately replaces PS1
trigonometric stepping; it is not exact retail trajectory certification.
128 unchanged retail choice controls plus336 separate model controls and live
integration pass1533 PC/sanitizer/68000 assertionsAEF99E38. AI caches arc/direct
obstruction one eligible pair/update; direct traces are unchanged. Projectile
cursor = origin*16+slot, short-weapon cursor = origin. PLANNER0/1 and WEAPON6
ownership remains ABI74/348; no nested image load. Unit112/State2224/Work46632/
Save3202/FSV4/five blocks and zone8604 remain. Only AI0 and PLANNER24 image bytes
change; shards56364/61580/58740. Actual resident is byte-identical: raw64891,
input64893/64936,43 bytes left. **Interactions remain open:** all overlapping-
panel victims and recipient-aware previews, wider cooccupant/innate/Reflect/AI
fidelity. TI stabilization/release follows. Preserve standard groups, live
TiEmu and protected save/proof bytes AND dates; private outputs only.

**Historical integration — strike/lunge collisions, 2026-11-06:**
[CORE_MELEE_COLLISION.md](../../campaign/CORE_MELEE_COLLISION.md).
Contact/body overlap and two-tile lance windows now handle both intermediate
layers, solid blocking and an intercepted recipient. The shared preparation
owner covers ordinary Attack, Charge, both hands, Counter/Hamedo and Mime;
first-strike direct obstruction also uses that owner. AI caches short-weapon
clearance per origin, four origins/update.1536 original interval decisions feed
1570 equal PC/sanitizer/68000 assertionsF5544F48. ABI74/348 keeps25 images;
PLANNER24 owns preparation/geometry, WEAPON22 scalar-cache op6 and impact.
This supersedes ABI73 cache ownership. Unit112/State2224/Save3202/FSV4/five blocks
remain; Work46632 (+514), zone8604 (+54), shards56358/61580/57032. Actual input
64893 leaves43 bytes. **The interactions delivery remains open:** exact arcs,
complete panel victims and preview recipients, wider cooccupant/innate/AI and
Reflect fidelity. TI stabilization/release follows it. Preserve protected
save/proof bytes AND dates, standard groups and live TiEmu; private outputs only.


**Historical integration — temporal and weapon-planner interactions, 2026-11-05:**
[CORE_AI_INTERACTIONS.md](../../campaign/CORE_AI_INTERACTIONS.md).
The interaction delivery now includes real-clock next-turn estimates for finite/
innate Haste, Slow, Stop and Sleep, zero-Speed safety, Charge risk and bounded
weapon drain/status/spell utility. Free-spell KO refreshes the AT list on both
PC and TI.528 actual-scheduler profiles plus integration pass21127 identical
PC/sanitizer/68000 assertions (5F8E8515). ABI73/348 adds PLANNER24 and260 transient
Work bytes (46118); Unit112/State2224/Save3202/FSV4 and five heap blocks remain.
25 images keep zone8550; shards56268/55488/60238. Actual TTPack64931 leaves5 bytes.
Four-pair cache preparation peaks41476 cycles; full-frame certification remains
open. **The interactions delivery is still open:** exact projectile/lunge and
complete overlapping-panel victims, candidate-origin Reflect utility and broader
AI/innate/reaction fidelity remain. TI stabilization/release follows it; there
is no renewed generic-family queue. Preserve live TiEmu, standard groups and
protected save/proof bytes AND dates; use private outputs/VAT only.


**Historical integration — complete native weapon effects, 2026-11-05:** [CORE_WEAPONS.md](../../campaign/CORE_WEAPONS.md).
The first final combat delivery is complete: weapon elements/strengthening and
absorption, healing/drain with Undead reversal, magical guns, conditional status
addition/removal and spell procs. The19% draw, including proc-zero weapons,
shares preparation across ordinary Attack, due Charge, both hands, Counter,
Hamedo and Mime. Charm uses existing camp restoration; Frog removal is frozen;
late invalid targets reject, and changed statuses refresh the AT list.
FCJI50330 adds128 archived8-byte source records and21 further compatible dual
weapons. ABI72/ModCtx348 adds WEAPON22 and STATUS23, with deferred post-owner
requests rather than nested image loads. Four actor/target forecast pairs per
update keep AI quantities local, with matching PC/TI quanta. Unit112/State2224/
Save3202/FSV4 and five blocks remain; Work45858 adds250 transient cache bytes.
24 images share zone8550 and8/8/8 shards55730/55488/56560. Actual non-BENCH
TTPack input64927/64936 leaves9 bytes; raw64925, packed data39909.
770 retail profiles plus integration supply4741 equal PC/sanitizer/68000 checks
(E4AB8000); the previous2421 physical assertions remain.49 affected suites
close, with all64 area pixel samples and560 protected file bytes/dates retained.
Native Gariland81/
Orbonne14 retain AE9CFD31/2CD70391 and exact private save/pixel parity.
**Two deliveries remain:** remaining collision/panel/innate/AI/CT/Reflect
interactions, then full-frame/stack/residency/TI release validation. Native
proc presentation keeps the existing impact renderer; full PS1 effect scripts,
full campaign/monster content and the original complete RNG dispatcher are not
certified here. Preserve live TiEmu, standard groups and protected proof/save
bytes AND dates. Details and verification: CORE_WEAPONS.md and x/core-weapons/.

**Historical integration — physical weapon formulas, 2026-11-05:** [history/campaign/CORE_WEAPON_FORMULAS.md](CORE_WEAPON_FORMULAS.md).
Source PA/Speed, Brave, MA, variable and mixed-stat weapon bases now feed
Attack/Charge, previews/AI and responses. Ordinary guns71..73 use WP squared,
with guards before their evade bypass. Variable power precedes critical RNG;
previews use the source midpoint. Twenty-six more plain compatible weapons
support Two Swords. FCJH49306 changes27 low hand bits (including bare metadata),
without a format/layout change. ABI71 replaces the old preparation callback
with pure weapon_amount; RESPONSE/COMBAT own preparation and never evict an
executing image. Unit112/State2224/Work45608/Save3202/ModCtx352 and five blocks
stay fixed.22 images/zone8566, shards51140/51952/53456; actual TTPack64929
leaves7 bytes.2421 focused assertions agree PC/sanitizers/68000.
Next: weapon elements, healing/drain, magical guns and status/spell procs,
including the remaining post-formula RNG, plus the named whole-engine gates.
Generic counts remain201/78; recover resident headroom before effects grow.

**Historical integration — source weapon reach, 2026-11-05:** [CORE_WEAPON_REACH.md](../../campaign/CORE_WEAPON_REACH.md).
Attack and Charge now share source strike, cardinal lunge, direct and arc ranges
with AI, Counter/Hamedo and Mime. Effective height includes Float/water movement;
right-hand priority, left-only fallback and Frog are retained. Cardinal masks visit neighbors; ranged masks prepare
the origin once. ORDER owns the shared CT/pending loop, recovering786 resident
bytes before the extension. ABI70/ModCtx352 keeps22 images, zone8566,
Unit112/State2224/Work45608, Save3202/FSV4 and five allocation blocks.
Production TTPack64897/64936 leaves39 bytes. Weapon formulas/procs, exact
trajectories/panel victims, innate/AI fidelity and combined frame/stack/residency/
release remain open. Generic counts stay201 actions and78 R/S/M consumers.

**Historical integration — ranged Hamedo, 2026-11-04:** [CORE_HAMEDO.md](../../campaign/CORE_HAMEDO.md).
Hamedo now uses native weapon reach and projectile obstruction, with resident
preflight before effect images execute. It cancels the unpaid command even on
a missed return, retains pending/CT and cannot create a reaction/Mime chain.
Brave now precedes incapacity/return-range rejection as in the original.
ABI69/ModCtx352 keeps22 images, zone8566, Unit112/State2224/Work45608,
Save3202/FSV4 and five heap blocks. Actual TTPack64917/64936 leaves19 bytes.
Native weapon geometry and overlapping-panel target listing retain the explicit
bounds in CORE_HAMEDO.md. Next: broader weapon/proc/innate/AI fidelity and the
combined frame/stack/residency/release checkpoint, not a new generic-family queue.

**Historical integration — automatic Mime, 2026-11-04:** [CORE_MIME.md](../../campaign/CORE_MIME.md).
Allied Mimes now imitate accepted primary actions after responses/rewards, with
source-facing offsets, live eligibility, their own stats and borrowed weapons.
Copies reuse existing effect/response/render owners, do not chain, and spend no
second MP/item/Throw/katana stock. Math, Elements, due Charge/Jump and one-shot
performance pulses have focused coverage. ABI68 adds20 transient Work bytes
(45608); Unit112/State2224/Save3202/ModCtx352 and five heap blocks stay fixed.
NATURE21 op9 fits the existing22-image/8566-byte zone. Actual production input
64805/64936 leaves131 bytes. Generic counts remain201 actions and78 R/S/M.
Next: the named ranged-Hamedo/weapon/proc/AI fidelity limits and combined
frame/stack/residency/release checks. No missing-generic-family queue remains.
Evidence and explicit native bounds: CORE_MIME.md and `x/core-mime/verification.json`.

**Next agent:** read history/campaign/CORE_WEAPON_FORMULAS.md and CORE_RSM_REMAINING.md first. All four generic R/S/M deliveries are complete; continue the final integration checkpoint. "Adding an action family" below remains the recipe for later scope expansion, not a missing-generic queue.

**Historical Discovery/monster delivery block D, 2026-11-04:** [CORE_DISCOVERY.md](../../campaign/CORE_DISCOVERY.md).
The last six generic R/S/M producers are implemented: Finger Guard448, Train470,
Secret Hunt471, Monster Talk473, Monster Skill478 and Move-Find Item509.
Generic actions remain201/201; bounded R/S/M consumers are78/78. Real source
monster jobs/lists and map/loot records feed executable Chocobo Attack/Cure/
Esuna, recruitment/poaching and once-only discovery. Train respects existing
Invite/immortal/immunity; Choco Attack shares physical forecasts and Golem.
Poaching directly credits capped blue inventory; no Fur Shop UI. Recruited
monsters remain in reserve pending compatible art/content, with no human
sprite/portrait or human job conversion.
FSV4/Save3202 appends64 discovery bytes and migrates FSV3/3138 and FSV2/3110;
old offsets and SaveUnit176 remain. FCJH49306 adds2720 source loot/map/alias/
price bytes. Unit112/State2224 stay fixed; Work45588 adds two16-bit masks;
five allocation blocks remain. ABI67/ModCtx352 has22 images, zone8566 and three
7/7/8 shards51204/51062/49714. Actual TTPack64581/64936 leaves355 bytes; packed data39579.
NATURE21 owns deferred monster updates, cold Math masks and chapter loading;
owners return before loading another image. Source2916 profiles feed17635
logic assertions(4880B193) plus35 management assertions(A633E2AD), equal PC,
ASan/UBSan and actual68000. All35 affected suites close; all nine campaign unit
suites and20 private campaign input/pixel/state/save replays pass. Final native
Gariland/Orbonne retain81/14 checks(AE9CFD31/2CD70391), with exact FSV4 VAT bytes.
Protected522 files retain bytes/dates; actual ABI66 banks reject before execution.
**Next: final generic-core integration**, especially automatic Mime imitation,
the named ranged-Hamedo/weapon/proc/AI limits and whole-frame/stack/residency/
release checks. Full monster encounters/art/actions and a full campaign remain
separate. Do not restart a missing-generic-family queue. Evidence:
`x/core-discovery/verification.json` and CORE_RSM_REMAINING.md.

**Historical Combat/protections delivery block C, 2026-11-04:** [CORE_COMBAT.md](../../campaign/CORE_COMBAT.md).
Twelve generic R/S/M IDs now have native consumers: Concentrate/Throw Item,
Weapon Guard/Catch/Blade Grasp/Arrow Guard, Meatbone Slash/Counter Magic/Hamedo,
and Distribute/MP Switch/Damage Split. Ordinary Attack also shares Abandon and
the four-stage physical evade path. Hamedo cancels the unpaid root, including
both hands and a due Charge; its current reactor policy is melee-only, explicitly
adapted. Catch settles inventory once; MP redirection and frozen sharing retain
secondary ownership, KO/Wall filters and root reward settlement. Throw Stone
also uses physical evasion. Applied area MP damage refreshes the cached label.
572 bounded retail profiles/outer Hamedo trials feed2975 logic+12 UI assertions
and four existing-renderer captures, equal PC, ASan/UBSan and actual68000.
Forty-two affected regression suites close, with six targeted final rechecks;
Gariland/Orbonne remain81/14 checks, AE9CFD31/2CD70391, with exact private VAT
saves, repeat payment and trophy overflow. Protected517 files retain bytes/dates.
ABI66/ModCtx352 uses21 images, zone8730, three7/7/7 FMB3/FMD2 shards:
50728/50240/44748 bytes. Actual TTPack64861/64936 leaves75 bytes;
private packed data39763. FCJG46586 exports weapon physical evade in existing
Item.sev bytes. Unit112, State2224, Work45584, Save3138/FSV3 and five heap blocks
stay fixed. COMBAT20 constructs scalar commands after COMMAND returns;
MOVEMENT18 owns reach/path/aim5/7/8/10; EQUIPMENT6/7 constructs numerical/self
responses. ACTION's sword-skill splash shares a small pure amount helper.
Next: blockD's six producers — Finger Guard448, Train470, Secret Hunt471,
Monster Talk473, Monster Skill478 and Move-Find Item509. Generic actions stay
201/201; native R/S/M consumers72/78. Full ranged Hamedo, broader weapon/proc/
AI fidelity, Mime imitation, whole-frame/stack/residency and release remain
explicit final integration limits. See `x/core-combat/verification.json`.

**Historical Equipment/progression delivery block B, 2026-11-04:** [CORE_EQUIPMENT.md](../../campaign/CORE_EQUIPMENT.md).
Seventeen generic R/S/M IDs now have consumers: eight Equip permissions,
Two Hands, Equip Change, Gained EXP/JP Up, four movement benefits and Gilgame
Heart. Equipment rules are shared by management/battle; a five-slot draft
commits stock atomically, spends Act and preserves live HP/MP. Source457 keeps
its Equip Knife label and grants katanas. Victory now persists the complete
live inventory and surviving deployed units' equipment, without duplicate
transfers. Movement benefits settle once and lock undo; responses freeze damage.
93273 focused assertions and10 interface captures agree PC/sanitizers/68000,
including an actual FSV3/VAT save round trip. Thirty-five affected regression
suites close, with targeted hand/fixture repairs and final Gariland/Orbonne flows.
Equip UI draw peaks293060 cycles; measured input302986; these are bounded
zones, not whole-tactical-frame certification. ABI65/ModCtx360 has20 images,
zone8532 and three FMB3/FMD2 shards7/7/6:50028/44928/42100 bytes.
Actual TTPack64477/64936 leaves459 bytes; private packed data39667.
Unit112, State2224, Work45584, Save3138/FSV3; five heap blocks remain.
FCJF46586 appends2048 archived equipment/support bytes; old FCJE is rejected.
Generic actions stay201/201. Eighteen R/S/M IDs remain: next blockC12, thenD6.
Native right-hand shields, broad weapon-formula/proc/art fidelity, Mime,
whole-frame/stack/residency and release gates remain separate/open.

**Historical Movement delivery block A, 2026-11-03:** [CORE_MOVEMENT.md](../../campaign/CORE_MOVEMENT.md).
All15 traversal capabilities in blockA now have equipped/innate consumers:
Move/Jump bonuses, Ignore Height, terrain/weather/water/lava, Float, Fly and
Teleport. Teleport rolls once, spends Move on failure and cannot be undone;
equipped Float grants innate Float/Earth protection. Source128 configurations,
16 bonus boundaries and24 Teleport trials feed shared native checks, with32
real-renderer pictures in four orientations. Bounded same-layer direct flight/
Teleport and the prior ordinary-water adapter remain explicit adaptations.
ABI64/ModCtx360 has19 images, zone8640 and three FMB3/FMD2 shards6/6/7:
43440/44018/44938 bytes. Actual TTPack64175/64936 leaves761 bytes;
private packed data39327. Unit112, State2224, Work45582, Save3138/FSV3;
five heap blocks remain. FCJE adds864 archived terrain/innate bytes.
Generic actions stay201/201;35 R/S/M IDs remain across B17/C12/D6.
Next: blockB equipment/progression, including the four movement benefits.
Full-frame/cold-query, stack/residency, unique actor and release gates stay open.

**Historical Counter reactions addition, 2026-11-03:** [CORE_COUNTER_REACTIONS.md](../../campaign/CORE_COUNTER_REACTIONS.md).
Counter Tackle436 reuses Dash; Counter Flood437 freezes a terrain-selected
Geomancy area response; Absorb Used MP438 restores the incoming effective MP
cost, frozen at staging. Secondary area commits are once-only, without nested
reactions or rewards. Source60 stages/nine effects/four constructor cases feed
813 logic+34 UI assertions/12 pictures, equal PC/sanitizers/68000.
ABI63/ModCtx360 keeps18 images/9+9 shards, zone8452. RESULTS3 selects reactions,
RESULTS4 owns strike target queries, TARGETS11 prepares Flood; ORDER16 now owns
the existing post-clock reset. Banks63962/63918; actual TTPack64867/64936
(69 bytes left), private packed data39969. Gameplay/save layouts, allocation
formulas, FCJD and201/201 generic coverage stay fixed. Full R/S/M, special actors,
whole-frame/stack/residency and release gates remain open.

**Historical Brave/Faith/Transparent reactions addition, 2026-11-03:** [CORE_BRAVE_FAITH_REACTIONS.md](../../campaign/CORE_BRAVE_FAITH_REACTIONS.md).
Brave Up429 and Faith Up430 add3, capped100; Sunken State425 grants Transparent.
Physical pre-impact eligibility and effective-MP eligibility stay distinct.
Transparent bypasses evasion, hides hostile AI utility and clears on HP damage,
a later acted turn or accepted Jump. The reviewed outlined sprites remain.
Source69 stages/37 effects/three target lists plus evade/removal fixtures feed
1372 logic+98 UI assertions/14 pictures, equal PC/sanitizers/68000.
ABI62/ModCtx360 keeps18 images/9+9 shards/zone8390. FORMULA14 prepares typed
self effects after RESPONSE returns; RESPONSE6/7 owns consecutive strikes;
ORDER16 handles Defend/Transparent turn entry. Banks62374/63840; actual TTPack
64927/64936 (9 bytes left), private packed data40122. Gameplay/save sizes and
allocation formulas stay fixed. FCJD and201/201 generic actions are unchanged;
full R/S/M, cold-frame/stack/residency and release gates remain open.

**Historical self-status reactions addition, 2026-11-03:** [CORE_STATUS_REACTIONS.md](../../campaign/CORE_STATUS_REACTIONS.md).
Caution426 adds Defending, Dragon Spirit427 adds Reraise and Regenerator428
adds Regen through the existing equipped-response/status owners. Caution and
Dragon use pre-impact physical eligibility (including a miss); Regenerator
uses post-HP-damage eligibility. Source60 stages/33 effects/three target lists
feed1159 logic+117 UI assertions with18 pictures, equal on PC/sanitizers/68000.
Status immunity/no-op/Wall, late filtering, timer refresh/expiry, KO revival,
root reward ownership and direct-command rejection are covered. FCJD and
201/201 generic coverage stay fixed; full R/S/M and release gates remain open.
ABI61/ModCtx360 retains18 images,9+9 FMB3/FMD2 shards and zone8390; banks
62170/62930, actual TTPack64905/64936 (31 bytes left). Gameplay/save layouts and all five allocation formulas are
unchanged. Actual packing and the scoped regression/preservation evidence are
in the family note and private verification.json.

**Historical Lancer Jump addition, 2026-11-03:** [CORE_LANCER_JUMP.md](../../campaign/CORE_LANCER_JUMP.md).
The user re-enabled Jump and authorized simpler terrain rules. All twelve source
upgrades now extend one Jump command: fixed target cell, Speed-based delay,
untargetable/hidden actor with reserved origin, then one ordinary damage/reward
resolution. Another occupant may be hit; an escaped target leaves an empty hit.
Targeting stays on the same terrain layer; no bridge/ceiling or new art pipeline.
Generic coverage is201/201; broader R/S/M and production gates remain open.
ABI60/ModCtx360 keeps gameplay/save layouts. RESPONSE5 owns cold Jump orders,
TURN4/5/6 unchanged target-picking queries. FMD2 omits only zero context bytes
from archives and reconstructs original code offsets, without decompression,
extra heap or a new execution model. Zone8390, banks62018/62010, actual packed
input64883/64936 (53 bytes left); gameplay/save layouts and allocation formulas
are unchanged. See the family note and private evidence.

**Historical critical HP/MP/Quick reactions addition, 2026-11-03:** [CORE_CRITICAL_REACTIONS.md](../../campaign/CORE_CRITICAL_REACTIONS.md).
Equipped HP Restore, MP Restore and Critical Quick now share post-damage
critical/Brave staging, frozen self effects and the bounded response queue.
Wall misses, Undead healing, immutable Critical traits and complete root/Quick
settlement are source-checked.87 original stages/24 effects/three target lists
feed1031 logic and72 UI assertions on PC/sanitizers/68000, with18 pictures.
ABI59/ModCtx360 shares the pure critical predicate through target_query253;
RESPONSE4 owns the unchanged ordinary-attack constructor, recovering resident
room, and drops an unused reward wrapper.18 images/9+9 shards/zone8254;
banks63722/63938. Actual TTPack64847 leaves89 bytes. Gameplay/save layouts
and the five allocations stay fixed.
FCJD/generic189 of201 and user-deferred Jump12 are unchanged. Source, packing,
regressions, preservation and the open R/S/M/full-frame gates are in the family
note and local x/core-critical-reactions/verification.json.

**Historical PA/MA/Speed Save reactions addition, 2026-11-03:** [CORE_STAT_SAVE.md](../../campaign/CORE_STAT_SAVE.md).
Three equipped reactions now reuse post-HP-damage staging, Brave, the bounded
secondary context and ordinary stat labels. They add one PA/MA (cap99) or Speed
(cap50), once per response, without stock, MP, turn credits or reaction EXP/JP.
Thirty-six original finalizer profiles and eighteen original secondary effects
cover the source staging/clamps. FCJD and189/201 generic action coverage stay
unchanged; the twelve Jump entries remain user-deferred.
ABI58/ModCtx360 removes two unused evaluator callbacks and shares pure reaction
eligibility through target_query254. AREA_UI14 now owns existing impact glyph
preparation/drawing; NUMBERS15 retains forecast text/panels. The18 images keep
9+9 shards, with an8254-byte zone and63684/63380-byte banks. Gameplay/save layouts
and five allocation formulas stay fixed. Production input, native checks,
picture equality, narrow margins and remaining R/S/M/full-frame gates are
recorded in the family note and local verification.json.

**Historical Arithmeticks / Math Skill addition, 2026-11-02:** [CORE_MATH.md](../../campaign/CORE_MATH.md).
Eight learned numeric selectors combine CT/Level/EXP/Height with Prime/5/4/3,
then apply one of45 eligible learned White/Black/Time/Yin-Yang spells globally.
The shared action is immediate and MP-free, bypasses Reflect/Counter and retains
magical evasion, frozen impacts, normal status effects and rewards. FCJD adds316
archived bytes (43674 total), with no new source spell IDs or gameplay/save RAM.
195 nonempty source rows include20 Throw/Math selectors;255 commands execute,
129 ordinary cast records are reused, and189/201 generic entries are enabled.
Only the12 Jump entries remain, still user-deferred; the full release gate is open.
ABI57/ModCtx368 replaces the target-validity callback with pure target_query and
removes unused bindings and derives job_sets from the catalogue. TURN1/2/3 own Math menu/Attack range/Math reach;
BEATS4 owns camera target calculation; SCREENS12 owns catalogue validation.
The18 images keep the9+9 split and8254-byte zone, with banks63990/63888 below
64000 each. Acquisition for actors without saved cross-job learning, bounded
stationary AI, original movement/mount limits and whole-frame budgets remain
explicit adaptations/limits. Validation and preservation evidence are in the
family note and local x/core-math/verification.json.

**Historical Throw addition, 2026-11-02:** [CORE_THROW.md](../../campaign/CORE_THROW.md).
The twelve Ninja learning selectors expose80 throwable source items through the
shared menu, stock, Speed/WP/physical/elemental formula, frozen effects and AI.
FCJC retains512 source metadata entries and extends its normalized prefix to640
archive records;187 source rows include12 selectors, while255 commands execute
(175 previous plus80 item adapters).129 owned casts;181/201 generic entries,
20 remain: Arithmeticks8 and Jump12 (user-deferred). ABI56/ModCtx388 reuses an
unused callback for pure resident eligibility. TARGETS owns native reach/path/
range-menu preparation; PARTY14 owns the cold scenario presentation reset.
4309+61 PC/sanitizer/68000 assertions,180 source profiles and60 scoped suites.
Zone8268, banks62300/62554, raw64489/actual TTPack64491/headroom445.
Gameplay/save layouts and all five allocations remain fixed. Source, native
checks, preservation and the explicitly open cold-overlay/RSM/full-core gates
are recorded in the family note and local verification.json.

**Historical Float addition — 2026-11-02:** [CORE_FLOAT.md](../../campaign/CORE_FLOAT.md).
The last ordinary generic spell (id38) reuses formula0x0b and owned status casts:
CT2, MP8, Float17, Earth protection and Dispel.16 original formula profiles,
12 Float moves plus12 normal controls and the actual movement configuration
feed525 PC/sanitizer/68000 assertionsBB53A5B9. Native narrow/wide navigation uses bit2 in its
existing search flags, with no new state/cache/allocation.175 records,129 casts,
169/201 generic entries;32 remain (Throw12, Jump12 deferred, Arithmeticks8).
ABI55/ModCtx388,18 images/zone8312, banks63026/63708. Raw variable64771;
actual TTPack input64773/headroom163. Unit112/State2210/Work45576/Save3138/
FSV3 and five allocation formulas remain fixed. Tile-height rendering/targeting,
equipped movement abilities and the inherited normal-water adaptation retain
the explicit boundaries documented in the family note.

**Historical Charm/Invitation addition — 2026-11-02:** [CORE_ALLEGIANCE.md](../../campaign/CORE_ALLEGIANCE.md).
Steal Heart and Invitation share owned status effects, current/permanent camp,
Charm expiry/damage removal, source inventory ownership, and bounded victory
recruitment.236 original formula profiles,18 team traces, repeated Charm,
outcome/stock observations and416 source job/item immunity records feed the
PC/sanitizer/68000 checks:5866 assertionsCF70C96D. Production174 records,128 casts,168/201 generic
entries (33 remain). ABI54/ModCtx388,18 images/zone8312; input64683/headroom253.
The new Unit.allegiance uses the former byte73 padding: Unit112/State2210/
Work45576/Save3138/FSV3 and allocation requests stay fixed. PERFORMANCE7/8
owns social commits; COMMAND0 receives transient arguments and validates before
State mutation. Jump stays deferred; source and campaign-policy bounds are
explicit in the family note.

**Historical Songs/Dances / Bard/Dancer addition — 2026-11-02:** [CORE_PERFORMANCE.md](../../campaign/CORE_PERFORMANCE.md).
All fourteen performances reuse global frozen area effects and the existing
Performing/deferred slot: HP/MP, Speed/PA/MA, random statuses and CT effects
repeat at their source periods. Movement retains the performance; replacement
commands and cancelling statuses end it. Production172 records,126 casts,
166/201 generic entries (35 remain).180 original formula profiles, six footprints
and repeated clock/Quick traces feed5507 assertions7FF2F648 on PC, sanitizers
and68000. See the family note.
ABI53/ModCtx388,18 images/zone8240, input64665/headroom271. Gameplay/save
layouts and allocation requests stay fixed. PERFORMANCE owns persistent orders,
pulses and mixed commits; SCREENS11 owns cold allocation/bootstrap, PARTY10/13
cold chapter/scenario setup. Jump remains deferred.

**Historical Draw Out / Samurai addition — 2026-11-02:** [CORE_DRAW_OUT.md](../../campaign/CORE_DRAW_OUT.md).
All ten techniques share frozen area effects, HP/MP damage, Murasame healing,
Protect/Shell and Haste/Regen, conditional Slow/Confusion/Sentence, and the
source katana availability/break rules. Kikuichimonji reuses cardinal lines.
142 original formula profiles,36 break groups and12 footprints;4625 assertions
5AF7EF14 agree on PC, sanitizers and68000. Production158 records,112 casts,
152/201 generic entries (49 remain).
ABI52/ModCtx388,17 images/zone8240; input64653/headroom283. Gameplay/save
layouts and allocations remain fixed. SAVE7/8 owns ordinary batch commit;
SCREENS11 owns cold bootstrap with an explicit resident campaign-flow policy.
See CORE_DRAW_OUT.md for source bounds and verification; Jump stays deferred.

**Historical linear attacks / Earth Slash addition — 2026-11-01:** [CORE_LINE.md](../../campaign/CORE_LINE.md).
Shared origin-based line footprints, cardinal command/range/AI selection and
nearest-first formula preparation enable Earth Slash. Source Earth damage,
Float/null/absorption, critical/proc draws and frozen single-victim push reuse
the common packet/commit paths.27 original footprints and75 formula profiles;
2786 PC/sanitizer/68000 assertions59AFCB33. Production148 records,102 casts,
142/201 generic entries (59 remain). ABI51/ModCtx388,17 images/zone8236;
TTPack input64735/headroom201, unchanged gameplay/save layouts and allocations.
Draw Out still needs its full ten-producer/inventory family; Jump stays deferred.
See CORE_LINE.md for verification scope and the remaining source-policy limits.

**Historical Secret Fist addition — 2026-11-01:** [CORE_SECRET_FIST.md](../../campaign/CORE_SECRET_FIST.md).
Formula0x50's generic producer uses MA with physical supports/target modifiers,
no Faith and no evasion (the retail evade flag is clear), then Death Sentence.
Shared frozen status/timer/KO/reward and AI paths;185 original profiles and
4067 PC/sanitizer/68000 assertions1FCD638D. Production147 records,101 casts,
141/201 generic entries (60 remain). ABI50/ModCtx388: PARTY13 groups ordinary
cold setup; core RAM/save layouts and17 images/zone8186 stay fixed.
TTPack input64559/headroom377. All30 direct suites and both native pilot
flows pass; actual prior-ABI49 banks are rejected. Full core remains incomplete;
see the family note for scope and limitations.

**Historical Geomancy addition — 2026-11-01:** [CORE_GEOMANCY.md](../../campaign/CORE_GEOMANCY.md).
All twelve terrain attacks share source formula0x24, elemental damage and a
frozen19% single-status proc. FCJB holds the64-entry terrain mapping; FGS2
appends both source surface types without changing collision columns or core
RAM layouts. Player commands and each AI origin enforce terrain eligibility.
ABI49/ModCtx388; cold scripted setup moves to PARTY12. Production146 records,
100 casts,140/201 generic entries (61 remain). Source279 profiles/128 terrain
calls;8927 PC/sanitizer/68000 assertions4BF14699. Headroom195/zone8186.
Shared area AI now resets its candidate before dispatch. Final closure and
pilot-flow evidence: see CORE_GEOMANCY.md and x/core-geomancy/.

**Historical gil transfers addition — 2026-11-01:** [CORE_GIL.md](../../campaign/CORE_GIL.md).
Gil Taking and Negotiate share the original Speed x level amount, capped by
player-target funds, with physical and Talk accuracy respectively. The existing
Save tail holds the live balance; only victory persists it. No Unit/State/Work,
allocation or FSV3 growth. ABI 48 adds PARTY11 for ordinary/scripted initialization.
Production: 134 records, 88 casts, 128/201 generic entries (73 entries remain).
Source oracle: 134 profiles; 3262 PC/sanitizer/68000 assertions (2020738D).
All 69 suites pass, followed by the seven-suite guest correction closure and
both native pilot flows. Resident headroom211, zone8186; see CORE_GIL.md.

**Historical equipment steals addition — 2026-11-01:** [CORE_STEAL_EQUIP.md](../../campaign/CORE_STEAL_EQUIP.md).
Steal Helmet/Armor/Shield/Weapon/Accessory (formula 0x26): the breaks' slot plus
the accessory (nothing to steal: a forced failure), range 1, physical evasion,
Steal Exp's (Speed' + zodiac(X))%, Maintenance resists. The item and its
bonuses leave the target; a player's thief adds it to the campaign inventory
(99 owned: price / 4 gil). 320 original profiles; `core-steal-equip-check`
4478 assertions, F66BB1DC. Production: 132 records, 87 casts, 126/201 generic
entries. `charge_query`'s formula mask saves ~110 resident bytes: headroom 313,
zone 8148 (NUMBERS). All 68 suites green; only `actions` changes (69BA66A5).

**Historical Magic Break addition — 2026-11-01:** [CORE_MP_BREAK.md](../../campaign/CORE_MP_BREAK.md).
Magic Break (formula 0x2c) leaves its Orbonne adaptation: weapon reach,
physical evasion, the stat breaks' (PA' + zodiac(Y))%, then ceil(max MP x 50 /
100) MP lost, MP clamped at 0; the Knight's set is complete. 74 original
profiles; `core-mp-break-check` 790 assertions, C7D8B92A. Production
unchanged at 127 records, 87 casts, 121/201 generic entries. Headroom 251,
zone 8108. All 67 suites green; only `actions` changes (2B7773A6).

**Historical equipment breaks addition — 2026-11-01:** [CORE_EQUIP_BREAKS.md](../../campaign/CORE_EQUIP_BREAKS.md).
Head, Armor, Shield and Weapon Break (formula 0x25): the slot by ability id
(the weapon of the higher required level), weapon reach, physical evasion,
(PA' + zodiac(WP + Y))%, Maintenance resists; an empty slot becomes the
ordinary Attack. The item and its bonuses are lost (a lost weapon ends its
Charge). 228 original profiles; `core-equip-breaks-check` 3255 assertions,
0AF4C46E. Production: 127 records, 87 casts, 121/201 generic entries. Room:
the resident sends formulas 0x25..0x2b to FORMULA, so the AI/ACTION evaluator
copies drop the breaks, Steal Exp and ACTION's hit evaluation (ACTION 8162 ->
7314); `skill_range` moves from COMMAND to TARGETS. Zone 8108 (AI), headroom
255. FCJ carries the items' required levels. All 66 suites green; only
`actions` changes (2ECB73A6).

**Historical stat breaks addition — 2026-11-01:** [CORE_BREAKS.md](../../campaign/CORE_BREAKS.md).
Speed, Power and Mind Break (formula 0x2b): weapon reach, physical evasion,
then (PA' + zodiac(Y))%; the stat (by ability id) loses X, at least 1. Speed
Break leaves its Orbonne adaptation; Magic Break (0x2c) keeps its own. Martial
Arts applies bare-handed only (source; Steal Exp's hash unchanged). 213
original profiles; `core-breaks-check` 2016 assertions, AE26B19D. Production:
123 normalized records, 87 casts, 117/201 generic entries. All 65 suites green
(`closure.py --all`); only `actions` changes (F091239D, the new records).

**Chapter-loading relocation — 2026-11-01:** the cold part of `chapter_load`
(bank lookups, view footer and descriptor validation, chapter sizes) moves to
`chapter_files.inc`, the SAVE image's op 6 on the TI (resident on the PC); the
resident adopts the image's context afterwards. ModCtx ABI 47 (388 bytes:
`rt_file`, the `chapter_ugfx` output). Headroom 17 -> 331 before the breaks,
185 after (zone 8246). The rest of the start-up code mostly calls other images
(a module cannot call one), so it stays resident; the remaining resident is
hot engine code or 14-byte image stubs. talk-skill and area-impact fit again.

**Historical Steal Exp addition — 2026-11-01:** [CORE_STEAL_EXP.md](../../campaign/CORE_STEAL_EXP.md).
The Thief's Steal Exp: physical evasion, then (Speed' + zodiac(X))%; it steals
min(Speed + Y, 100, target EXP), the thief levelling up at once before the
ordinary reward. 100 original profiles; `core-steal-exp-check` 1038 assertions.
Production: 121 normalized records, 87 casts, 115/201 generic entries. 62 of 64
suites green (hashes unchanged except `actions`, B1F19D7E, from the new entry
only); talk-skill and area-impact check binaries exceed the 68000 limit again:
production headroom 17, a further relocation comes before the next family. The
five stale older suites (casting, incantation, elements, magic, jump) were
repaired first (CORE_TESTING.md).

**Historical module rebalance — 2026-11-01:** Guts had pushed the
FORMULA image to 8392 bytes; the module zone equals the largest image and is
part of every core program (the real production headroom was negative; the
83 bytes noted for Guts were measured against a stale `data/modules.h`).
Turn-end status runtime (ops 4/5/14/15: tick, upkeep, dead turn) moves from
FORMULA to ORDER, which the turn order loads next anyway (one image load less
per turn); the objective/result banners move from NUMBERS (3/4) to ORDER (6/7),
never drawn with damage numbers. `hand_weapon` and `restore_ability` are
shared through ModCtx instead of copied per image (ABI 46), and
`magic_formula`/`magic_status_formula` are 13-byte bitmaps (all 256 ids checked
equal). Images: FORMULA 7016, NUMBERS 7290, ORDER 5130, AI 8094 (now the
zone), ACTION 7940. Zone 8392 -> 8094; resident headroom 235 (scratch raw build
64701). All 37 family suites green with unchanged hashes (`closure.py`);
talk-skill and area-impact fit again. Behaviour unchanged.

**Historical Guts addition — 2026-10-31:** [CORE_GUTS.md](../../campaign/CORE_GUTS.md).
Ramza's Yell (Speed +1), Cheer Up (Brave +5) and Scream (Brave +10, PA/MA/Speed
+1) are immediate owned area casts that always hit, without a draw; a KO,
Petrified or Wall target is a cancelled miss. New AB_SPEED (cap 50); Scream
also raises PA/MA (cap 99). 117 original profiles; `core-guts-check` 1546
assertions. Production: 120 normalized records, 87 casts; Guts is not among the
201 generic entries (114/201). Resident headroom then negative, restored by the module rebalance. Full core remains
incomplete; Jump deferred. Preserve live TiEmu, standard playtest, saves and
old proof bytes AND dates.

**Historical Spin Fist addition — 2026-10-31:** [CORE_PUNCH_ART.md](../../campaign/CORE_PUNCH_ART.md).
Punch Art's area strike: formula 0x31 on radius 1 around the user (excluded),
Attack's physical evasion per victim, a 4% critical without knockback (the
source knocks back only single targets). It rides the owned area pipeline,
the damage reusing `punch_strike`. `core-punch-strikes-check` 6524 assertions.
All 37 family suites green; `actions` changes (E0988BD3) only through the
Spin Fist entry (FCF28AB1 without it).
Production: 117 normalized records, 84 casts, 114/201 generic entries (87
remaining entries are not 87 effects). Resident headroom about 153.

**Historical Talk Skill family — 2026-10-31:** [CORE_TALK_SKILL.md](../../campaign/CORE_TALK_SKILL.md).
Persuade, Praise, Threaten, Preach, Solution, Death Sentence, Insult and Mimic
Daravon are enabled as immediate owned area casts: hit (zodiac(MA) + zodiac(X))%, no
Magic AttackUP or Faith, a sleeping target misses without a draw. Brave/Faith
records carry a signed loss (Foxbird shares the commit), new AB_FAITH clamps
0..100, Persuade writes CT 0 through AB_QUICK; Death Sentence counts the
unit's turns in the end-of-turn upkeep (FORMULA15) and kills non-Undead units
at 0. 344 original profiles and 12 upkeep traces; `core-talk-skill-check` 4616
assertions. Production: 116 normalized records, 83 casts, 113/201 generic
entries (88 remaining entries are not 88 effects). Invitation and Negotiate
stay gated. Three stale checks
(knockback, targets, batch) were repaired first. Resident headroom about 227,
zone 8182. Full core remains incomplete. Preserve live TiEmu, standard
playtest, saves and old proof bytes AND dates.

**Historical Punch Art family — 2026-10-30:** [CORE_PUNCH_ART.md](../../campaign/CORE_PUNCH_ART.md).
Stigma Magic, Chakra, Revive, Wave Fist and Repeating Fist are enabled.
Support (formulas 0x33/0x34/0x35): immediate owned area casts from PA with
Attack UP x4/3 and Martial Arts x3/2, no Faith (99 original profiles,
`core-punch-art-check` 1256 assertions). Strikes (0x31/0x32): single-target
physical skills with Attack's evasion, a 4% critical with knockback and
Repeating Fist's 1..9 hits, behind the exported `charge_query` (276 original
profiles, `core-punch-strikes-check` 4412 assertions). Resident room first:
chapter grid tables moved into PARTY op 10, and `FFT_PRODUCTION_CORE` drops
twelve test-only exported entries from fftbat. Production: 108 normalized
records, 75 casts, 105/201 generic entries (96 remaining entries are not 96
effects). Spin Fist, Earth Slash and Secret Fist stay gated. Resident headroom
about 323, zone 8170. Full core remains incomplete. Preserve live TiEmu,
standard playtest, saves and old proof bytes AND dates.

**Historical protection family — 2026-10-30:** [CORE_PROTECT.md](../../campaign/CORE_PROTECT.md).
Reraise and Golem are enabled together. Reraise (status set 33) survives KO;
at a KO unit's turn it revives with max HP/10 (one upkeep draw; 0 HP spends it
and keeps the counter). Golem (formula 0x14) fills its side's pool with the
caster's max HP; a primary Attack/Charge on that side is absorbed whole and
drains the pool (source BLOCKED_BY_GOLEM, ability 0's range data). State gains
`golem[2]` (4 bytes): MOD_SIG changes, older banks are rejected. 28 original
formula/finalizer profiles and six Reraise upkeep traces; `core-protect-check`
460 PC/sanitizer/68000 assertions. Production: 103 normalized records, 72
casts, 100/201 generic entries (101 remaining entries are not 101 effects).
End-of-turn upkeep moves into FORMULA15; resident headroom about 443. Float
waits for L1 movement with Jump. Full core remains incomplete. Preserve live
TiEmu, standard playtest, saves and old proof bytes AND dates.

**Historical control family — 2026-10-30:** [CORE_CONTROL_STATUS.md](../../campaign/CORE_CONTROL_STATUS.md).
Frog, Blind Rage (Berserk), Confusion Song and Foxbird (Brave -30, Chicken
below 10) are enabled together. Shared handlers: a cached STATUS_NO_CONTROL bit
hands Berserk/Confusion/Chicken units to the AI (Chicken flees, Berserk Attacks
its nearest enemy, Confusion draws ability and target of any team); source
physical XA order (Berserk x3/2, Frog XA 1, target Chicken/Frog x3/2);
Confusion halves base hit and is cleared by HP damage; a Frog fights
bare-handed (reach 1) and may only Attack or cast Frog, Frog toggles; Brave
clamps 0..100 and gains +1 per turn below 10. 56 original formula/finalizer
profiles; `core-control-status-check` 1509 PC/sanitizer/68000 assertions.
Production: 101 normalized records, 70 casts, 98/201 generic entries (103
remaining entries are not 103 effects). Resident room was recovered first:
`opening_after` compiles into BEATS, Wait arrows into ORDER, `ai_choose` into
AI_SETUP5, `ai_clear` uses MULS. Resident input about 64451 (headroom about
485, from 7); zone 8116 (AI). ABI 45 rejects older banks. Stale sleep,
incapacity and area-impact checks were repaired (area-impact's native binary
fits again). No frog/chicken sprite. Next grouped family: Reraise and Golem
(Float belongs with deferred L1 movement). Full core remains incomplete.
Preserve live TiEmu, standard playtest, saves and old proof bytes AND dates.

**Historical decisive family — 2026-10-30:** [CORE_TERMINAL.md](../../campaign/CORE_TERMINAL.md).
Death, Quick, Zombie and Petrify are enabled together as one shared target/
status/clock family. 56 original formula/finalizer profiles and 12 upkeep
traces pin Death (Dead plus nominal max-HP damage, Undead healing), Quick
(CT255 handed to the Quick-priority scheduler), Petrify (statue keeps HP/CT/
tile, leaves ordinary elimination, curable) and Zombie (Undead bit; KO-expiry
revival draw). 1702 family assertions (1292/5DEE6FD1 rules, 410/C4AE09F8
edges) agree on PC, sanitizers and 68000. KO-counter and end-turn CT-credit
policies move unchanged from resident code to FORMULA14/15; the Wait arrows
use a 16-byte Jacobian table (-34 bytes). Production: 97 normalized records,
66 casts, 94/201 generic action entries (107 remaining entries are not 107
effects). ABI 44/signature 1438, 17 images split 8+9, static zone 8228 (not
heap). Private group 539377 bytes (+1571); resident input 64929, headroom 7:
the next resident growth needs a relocation first. Unit/State/Work/FSV3 and
five core allocations fixed; 27 other data banks identical. Both native pilot
save/results flows, old frames and 18694 preserved paths pass. Next grouped
family: Reraise/Frog/Float/Berserk/Confusion and Brave/Faith control. Full core
remains incomplete; Jump remains deferred. Preserve live TiEmu, standard
playtest, saves and old proof bytes AND dates.

**Historical resource-restoration family — 2026-10-30:**
[CORE_RESTORATION.md](../../campaign/CORE_RESTORATION.md). Hi-Potion, X-Potion, Ether, Hi-Ether
and Elixir are enabled together; Potion/Phoenix Down use the same seven-producer
scalar pipeline. All 14 ordinary Item records are enabled. Frozen paired HP/MP
quantities reuse existing packet bytes; action-start forecast invalidation and
no-effect item rewards are fixed. Original evidence: 80 formula/finalizer
profiles and 38 actual HP/MP store traces. Undead Elixir damages HP and still
restores MP. The 2481 family assertions agree on PC, sanitizers and 68000;
relocated menu/view controls retain State/Work and the 1.5-second AI pause.
Production: 93 normalized records, 62 casts, 90/201 generic action entries.
The 111 remaining entries include upgrades/categories, not 111 distinct effects.
ABI 43/376/signature 1181, 17 images split 8+9, static resident zone 8172
(+966, not heap). Private group 537806 bytes (+5982); resident input 64829,
headroom 107. Unit/State/Work/FSV3 and five core allocations stay fixed;
27 other data banks stay identical. Scoped callers, 20 layouts, 12 old frames
and both native pilot save/results flows pass. Full core remains incomplete:
remaining control/barrier/job families, R/S/M, special actors, campaign/objectives,
formats/tools and worst-case RAM/stack/frame gates. Jump remains deferred.
Preserve live TiEmu, standard playtest, saves and old proof bytes AND dates.

**Historical cleansing family — 2026-10-29:** [CORE_CLEANSE.md](../../campaign/CORE_CLEANSE.md).
Esuna, Dispel Magic, Maiden's Kiss, Soft, Holy Water and Remedy ship together.
A frozen ordinal subset spans all five status bytes inside the existing effect
quantity: no new Unit/State/Work/save field or heap block. Innate protection,
source cancellation eligibility, timers, statues, one item debit, CT/MP,
Reflect and actual AI have 1711 PC/sanitizer/68000 assertions and 78 original
profiles. Production has 88 executable records, 62 casts (47 spells/15 summons)
and 85/201 generic action entries. The 116 unavailable entries include upgrades
and categories, not 116 distinct effects. ABI 42/ModCtx 376/signature 924,
17 images, split 9+8, static resident zone 7206 (+86, not a heap allocation).
Cold forecast formatting/cache and unchanged Wait arrows move to NUMBERS;
32 arrow cases and six new cache boxes retain exact pixels. Private group:
531824 bytes (+4415), resident input 64885/headroom 51; 27 other banks unchanged.
Full core/content gates remain open: HP/MP item restoration, remaining status/control/barrier and
job families, R/S/M, special actors, campaign/objectives, formats/tools and full
frame/stack/residency budgets. Keep families grouped and Jump deferred. Preserve
live TiEmu, standard playtest, saves and old proof bytes AND modification dates.

**Historical percentage/resource-transfer batch — 2026-10-29:**
[CORE_PERCENT.md](../../campaign/CORE_PERCENT.md). Demi, Demi 2, Lich, Spell Absorb and Life
Drain ship together: 60 casts, 82 normalized records and 79/201 generic action
entries. The 122 remaining entries include upgrades/categories, not 122 effects.
2396 PC/sanitizer/68000 assertions cover 57 original paired-result profiles,
production records, CT/MP, Reflect, Undead, AI, capped/empty pools and bootstrap.
Caster returns reuse the existing packet; MP effects remain separate from HP.
ABI 41/ModCtx 376/signature 667, 17 images, zone 7120. The unchanged catalogue
validator moves to SAVE5 before Work allocation. The image zone is static
resident storage, not a heap allocation; Unit/State/Work/FSV3 and the five heap
allocations stay fixed. See the linked note and private verification report for
sizes and scoped closure. Private group: 527409 bytes (+1392); resident packed
input: 64845, with 91 bytes of headroom. Full core/content gates remain open:
remaining status/control/barrier and job families, R/S/M, campaign/objectives,
formats/tools
and full frame/stack/residency budgets. Keep effects grouped and Jump deferred.
Preserve live TiEmu, standard playtest, saves and old proof bytes AND dates.

**Historical compatible buff/status batch —2026-10-29:** [CORE_BUFFS.md](../../campaign/CORE_BUFFS.md).
22 retail producers ship together:55 casts,77 normalized actions and 74/201
career action-table entries (127 unavailable entries, not 127 effects).
5682 PC/sanitizer/native checks cover the batch, including 13 distinct actors;
67 original formula profiles/10 Protect cases and 4843 bitmap-kernel checks pass.
Skipping empty status bytes reduces 13-victim impact 441270→296906 backend cycles.
ABI 40/376/sig 410,17 images/zone 7020; shared menu composition moves unchanged to
RESULTS. Private 526017 (+2753), resident 64915/headroom 21.
Full core/content gates remain open. Next compatible family: five
percentage/resource-transfer entries. Keep Jump deferred and preserve live
TiEmu, standard playtest, user saves and old gallery/group bytes AND dates.

**Historical healing family —2026-10-29:** [CORE_HEALING.md](../../campaign/CORE_HEALING.md).
Cure1–4/Raise1–2/Moogle/Fairy are enabled together:33 executable casts,
55 normalized actions and52/201 generic entries (149 unavailable entries,
not149 effects). Source formula0c/0d, Undead, ceil resurrection, source RNG,
Reflect, shared area/AI and once-only MP/impact use one common pipeline.
2110 PC/sanitizer/native assertions11072857 plus75 original formula/finalizer
profiles pass; original25 retain2736/77DAC288. Unchanged banners move to NUMBERS,
with32 exact plane comparisons; old12 screens/20 layouts/native pilot saves
pass. ABI39/376/sig153,17 images/zone6650; private523264(+2925), resident64927/
headroom9.27 other data banks/assets unchanged. Next compatible buffs/status
batch must include required resident relocation, not a separate empty milestone.
Broader core/RSM/campaign/formats/tools/full budgets remain open; Jump deferred.
Preserve live TiEmu/standard group/saves/gallery bytes AND dates.

**Previous Reflect batch —2026-10-29:** [CORE_REFLECT.md](../../campaign/CORE_REFLECT.md).
All25 ordinary offensive casts are executable (15 spells/10 summons), including
11 newly enabled reflectable spells. Generic actions44/201,157 entries remain;
entries are not distinct effects. Shared source Reflect uses one MP payment,
original caster stats/origin, one endpoint/no recursive bounce and the existing
response queue, with no extra state/heap.2736 PC/sanitizer/native assertions
77DAC288,22 bounded original endpoint/guard cases, affected callers/loader,
20 layouts/12 old screens and native pilot saves pass. ABI38/372/sig65428,
17 images/zone6398; private520339(+1512), resident64887/headroom49. Reflect/Carbunkle
producers, remaining magic/status/RSM/campaign/formats/tools/full budgets remain
open; core is incomplete. Next healing/resurrection batch8; Jump deferred.
Preserve live TiEmu/standard group/saves and gallery bytes AND dates.

**Previous family-batch checkpoint —2026-10-29:** [history/campaign/CORE_OFFENSIVE_MAGIC.md](CORE_OFFENSIVE_MAGIC.md).
Retail casts are now enabled: Fire4/Bolt4/Ice4, Meteor and ten offensive summons,
through one source-field classifier and the existing approved area pipeline.
1290 PC/sanitizer/68000 checks08E75784 exercise all14 production records, real
learned lists, unit/panel orders, CT/payment, Silence, HalfMP, team/self filters,
once-only impacts and actual AI inclusion. Generic careers:33/201 action-table
entries enabled,168 remain (entries include upgrades/categories, not distinct
mechanics). All normalized records:36 enabled, including14 casts. Eleven
reflectable formula08 actions remain one gated batch. Other magic/status/heal/
special families remain incomplete; full core is not done. Invocations use
approved generic impacts, not original summon cinematics. Private group518827,
zero growth: only ffcj changes; all runtime code, ABI37/372/sig65171, RAM and
27 other non-code banks are unchanged. Follow the grouped backlog in the linked
note; do not return to a milestone per named ability. Preserve live TiEmu,
standard playtest, user saves and old gallery bytes AND dates. Jump deferred.

**Previous incapacity checkpoint —2026-10-29:** [CORE_INCAPACITY.md](../../campaign/CORE_INCAPACITY.md).
Ordinary elimination now respects source KO membership and native presence;
statues keep HP/tile occupancy but do not sustain a camp. Petrify forecasts,
ordinary impact/splash immunity, queued reactions and actual AI targeting pass
193 PC/sanitizer/68000 checks55D44C55 against30 original outcomes/4 finalizers.
Node255/count256 and terminal injection doors are checked; clipped map contexts
are restored before playable setup. ORDER1 owns the pure outcome query, ORDER0
keeps AT. ABI37/372/sig65171,17 images/split8+9/zone6316(+52), same core layouts/
FSV3/five allocations. Private518827(+245), raw banks40664/39940, resident64765/
headroom171;28 data banks stable. TURN/BEATS/RESULTS/AREA_AI compiler drift has
isolated declaration controls. Scoped actions/reactions/scheduler/tempo/magic/
area CT/bindings/layouts/12 old frames/pilot saves pass. Outcome cold/warm15922/
5172 and wake318536 are backend-only; full frame/stack/residency stays open.
Petrify infliction/cure/presentation/persistence and general source importance/
original-team objective metadata remain gated, as do broader core/content gates.
Jump deferred. Standard playtest/live TiEmu/saves/gallery bytes AND dates stay
unchanged. Evidence: x/core-incapacity/verification.json.

**Historical Haste/Slow checkpoint —2026-10-28:** [CORE_HASTE_SLOW.md](../../campaign/CORE_HASTE_SLOW.md).
Public tempo states, real CT gain and finite/innate AT segments pass748 PC/
sanitizer/68000 checks30A798F0 (45 original gains,4 charge phases,33 AT lists).
Slow wins; real Slow1 can gain0 while AT retains source minimum1. Expiry,
Stop/Sleep waits, cures/immunity/cancel, KO/revive and unscaled Charge work.
ORDER0 replaces FORMULA6: ABI36/372/sig64914,17 images/split8+9/zone6264; directory
+4, same core layouts/FSV3/five allocations. No new reciprocal data. Private
518582(+650), raw banks40644/39636, resident64803/headroom133;28 data banks
unchanged. Cold/warm AT39086/29724, CT phase max8778 and wake266028 are backend
costs, not full-frame/stack/residency certificates. Scoped scheduler/deferred/
public status58/area CT/bindings/12 old frames/layouts/pilot saves pass.
RESULTS/AREA_AI compiler drift is reproduced with unused-declaration controls.
Retail spells and full-core/content gates remain closed; Jump deferred. Next
other status/incapacitation/response/AI, campaign, formats/tools and budgets.
Preserve standard playtest/live TiEmu/saves/gallery bytes AND dates. Evidence:
x/core-haste-slow/verification.json.

**Historical scheduler checkpoint —2026-10-28:** [CORE_SCHEDULER.md](../../campaign/CORE_SCHEDULER.md).
Quick255 now consumes0 CT and can interrupt a settled charge wave before the
next due root. Permanent-freeze/Speed0/KO-guest clocks yield safely; mutable
Stop/Sleep resume without duplicate turns or credits. Ordinary entry remains
synchronous, idle searches use8 ticks and waking updates at most16. Shared Quit
and rotation remain usable.263 PC/sanitizer/68000 checks3056BFD2 and two nonempty
browse-identical HUD hashes pass; wake quantum max256892 cycles is not a full
frame/stack certificate. ABI35/ModCtx372/sig64657,16 images/split8+8/zone6264;
State/Work/Unit/FSV3/five allocations unchanged. FORMULA+14, AI_SETUP-6 and
same-size TURN changes are isolated with compiler controls. Raw banks41080/38606,
private517932(+195), resident64683/headroom253;28 data banks unchanged. Deferred,
controls, owned area CT/restarts, AI pause, bindings/rejection,12 old frame hashes,
layouts and both pilot save flows pass. Next broader status/reaction/targeting
and AI families, campaign contracts, formats/tools and worst-case budgets.
Retail Quick/casts remain gated; full core/content production remains incomplete.
Jump deferred. Standard playtest/live TiEmu/user saves and old gallery bytes/dates
are preserved. Evidence: x/core-scheduler/verification.json.

**Historical approved area-impact integration —2026-10-28:**
[CORE_AREA_IMPACT.md](../../campaign/CORE_AREA_IMPACT.md). Shared per-victim quantities/Miss,
absorbed healing, hit poses/flash, covered centre pulse and Oil feedback now
reuse existing sprites/font. No fake caster result on an empty footprint;
secondary reactions suppress root effects and retain EXP/JP/terminal draining.
416 candidate captures match the accepted review. Native full-render1012 checks
12D9C238/64 individual screens agree;13-victim/two-floor/node255/signed/centre
bounds pass154 checksC56EC8B9. Cache412 aliases idle ai_gain512; State/Work/Unit/
FSV3/five core allocations unchanged. ABI34/ModCtx372/sig64400,16 images/split8+8,
zone6264; NUMBERS2416 also owns unchanged scalar number drawing. Raw shards
41072/38606, private517737(+2173), resident64473/headroom463. Package/affected regression evidence is
in x/core-area-impact/verification.json. No new bitmap bank or retail unlock.
Cold view decompression/full-frame/stack/residency gates stay open;13-number
backend timing is not a full13-actor frame certificate. Next shared scheduler/
status edges (Quick/clock liveness), broader families/AI/campaign/formats/tools.
Full core remains incomplete; mass content production is gated. Jump deferred. Standard playtest,
old review/gallery bytes and dates, user saves and live TiEmu remain untouched.

**Historical approved area-UI integration —2026-10-28:** [CORE_AREA_UI.md](../../campaign/CORE_AREA_UI.md).
The accepted panel/target-list/Unit-or-Panel flow now runs in the shared PC/68000
engine.499 PC/sanitizer/native checks67EED097, eight HUD hashes and four actual
full-screen/state replay checkpoints agree. The list only inspects victims;
Unit/Panel selects centre binding. AreaUi228 aliases idle256-byte AI scratch;
State2192/Work45576/Unit112/FSV3/five allocations stay fixed. ABI33/ModCtx372/
sig64143,15 images/zone6264, shards41066/36084. Private515564(+6146), resident64719/
headroom217;28 non-code banks unchanged. AI camera moved unchanged to AI_SETUP
(1321 native-equal checks); old actions, forecast/CT/magic/AI/pause and pilot saves
pass. First13-unit whole-map HUD peaks375252 cycles: interactive full-frame/
stack/residency gates remain open. Next reviewed per-victim/empty-centre impact
presentation, then remaining families/campaign/formats/tools. Retail casts and
full core/content gates stay closed; Jump deferred. Approved review PNG/GIF and
standard playtest/live TiEmu/gallery bytes/dates remain intact.

**Historical AI-pause checkpoint —2026-10-28:** [CORE_AI_PACING.md](../../campaign/CORE_AI_PACING.md).
User accepts roughly one-second thinking inside the requested frozen AI pause.
The1.5-second elapsed-clock minimum now includes planning instead of adding48
frames afterwards; slow plans add no second full pause.171 PC/sanitizer/native
checks58CBDE4E pass. All14 images/ABI32/State/Work/FSV3/five allocations unchanged;
resident timestamp adds2 static bytes. Private509418(-24), resident64467/headroom469.
The prior general setup peak remains measured, but is not a30fps blocker while
frozen. Next reviewed area targeting/per-target/empty presentation. Worst total
plan latency, other core and production gates remain open; Jump deferred.

**Historical cached area-AI checkpoint —2026-10-28:** [CORE_AREA_AI.md](../../campaign/CORE_AREA_AI.md).
The actual AI now chooses ordinary hostile formula08 area centres, including
empty panels, with cached current effects, friendly-fire and absorption scoring.
676 PC/sanitizer/native checksD04607FA;12 bounded original HP/accounting profiles,
five rank comparisons and three empty-panel visits. This is the immediate-HP
subset, not a complete original future-CT/status/Reflect/MP-utility chooser.
ABI32/ModCtx364/signature63878,14 images/zone6218; State/Work/FSV3/five allocations
unchanged, idle scratch reused. Private509442(+4838), input64447/headroom489,
28 non-code banks unchanged. New area quanta max319968 cycles; general setup
stage0 reaches12059828, so C07/L4 performance explicitly remains open. Next bound
general AI setup/reach, then reviewed targeting/per-target/empty presentation.
Retail casts/full production gates stay closed; Jump deferred. Standard playtest,
live TiEmu and existing gallery bytes/dates are preserved.

**Historical owned-area checkpoint —2026-10-27:** [CORE_AREA_CT.md](../../campaign/CORE_AREA_CT.md).
Supported formula08 areas now use command/CT/automatic impact and existing response/
reward drain, with one60-byte Work packet.353 PC/sanitizer/native checks11D6FCB4,
5 Orbonne retry checks00000230;13 equal-tick roots, explicit unit/tile centres and
pure late rejection. Retail area producers/AI/forecast/presentation remain gated.
ABI29/ModCtx364/signature63107/largest6204; Work45576(+60), State2192/Unit112/packet22/
FSV3 stable; same5 allocations, scene+Work and totals+60. Private504139(+533), shards
33782/31632, input64927/headroom9;28 non-code banks unchanged. Next area forecast/AI
and reviewed per-target/empty presentation, with a resident budget first. Broader
families and C07/L4 frame/residency remain open. Jump deferred; standard group/
live TiEmu/gallery bytes and dates untouched.

**Historical archive-bank checkpoint —2026-10-27:** [history/campaign/CORE_BANKS.md](CORE_BANKS.md).
FMB3 splits the same13 images into33772/31234 archived bytes; one6204-byte execution
zone remains. All image code is unchanged except ABI28 signature62790/ModCtx364.
Startup validates both ranges/export token before execution; six bad/missing/mixed
pair cases reject.130 PC/sanitizer/native parser checks and112 native full-context
checks pass; fixed callbacks share a const template, dynamic fields still refresh.
Native directory52 replaces6 bytes; State2192/Unit112/Work45516/packet22/FSV3 and five
allocations unchanged. Private503606(-27), input64845/headroom91;28 non-code banks
unchanged. Next durable area-batch ownership/CT/command/AI/impact routing and reviewed
presentation. Resident growth and C07/L4 frame/residency still need budgets; Jump
stays deferred. Standard group/live TiEmu/gallery bytes and dates untouched.

**Historical compound-cast checkpoint —2026-10-27:** [CORE_BATCH.md](../../campaign/CORE_BATCH.md).
Formula08 batches prepare all outcomes before HP, pay once, commit once and reuse
stable response/reward drain.13 original compound groups/1202 PC/sanitizer/68000
checks94558E80; private13-slot carrier, no retail area command/AI/presentation.
Caller packet60 bytes; no State/Work/Unit/FSV3 growth or new batch heap allocation.
ABI27/thirteen images/ModCtx364/largest6204; private503633 (+3027), resident input64783/
headroom153, raw bank64984.28 non-code banks unchanged; future growth needs a bank
budget. Next durable batch ownership, area CT/command/AI/impact routing and reviewed
presentation; remaining families and C07/L4 full-frame/residency gates stay open.
Jump deferred; live TiEmu, standard group and gallery bytes/dates untouched.

**Historical radial-target checkpoint —2026-10-27:** [CORE_TARGETS.md](../../campaign/CORE_TARGETS.md).
Read-only ordinary formula08 target sets pass79 original footprints/42 column
boundaries and1193 PC/sanitizer/68000 checksFC02B091. Nearest-layer/ties, whole-map,
follow coordinates, presence and panel-level team filtering are source-checked.
One-floor maps skip upper reads; no damage/MP/RNG/State changes or live area producer.
ABI26/thirteen images/ModCtx364/largest6172; State2192/Unit112/Work45516/packet22/FSV3
unchanged. Private500606 (+1564), input64749/headroom187;28 non-code banks unchanged.
Next batch preparation/commit in source order, one payment, per-target responses/
rewards/presentation before retail activation. C07/L4 cold-HUD/frame/residency and
broader core/content gates remain open. Jump deferred; playtest group/live TiEmu/
existing gallery bytes and dates untouched.

**Historical formula08 environment checkpoint —2026-10-27:** [CORE_WEATHER.md](../../campaign/CORE_WEATHER.md).
Weather/Float and prepared protected Oil removal now share prediction/AI/
execution.254 original profiles and6493 PC/sanitizer/68000 checks pass. Preserve
PS1 Oil's no-double-damage bug and signed per-step weather narrowing. Retail
spells/climate/status producers remain gated; weather/Float movement are separate.
ABI25/ModCtx364/largest6172; State2192 (+2), Unit112/Work45516/packet22/FSV3 stable.
Private499042 (+279), input64735/headroom201; all28 non-code banks unchanged.
FORMULA11 owns unchanged forecast-cache drawing; full cold forecast costs up to
92032 in the fixture, so full-frame/cold-HUD/residency gates stay open. Next area
target sets and per-target effects/reactions/rewards/presentation. Standard group,
live TiEmu and existing image bytes/dates remain untouched.

**Historical affinity-data checkpoint —2026-10-27:** [CORE_AFFINITY.md](../../campaign/CORE_AFFINITY.md).
Source job/equipment affinities now rebuild a65-byte derived battle cache;
Unit stays112 bytes, State grows66 including alignment, FSV3/Work stay unchanged.
178 original aggregation profiles and1881 PC/sanitizer/68000 checks pass. FCJ9
stores416 references to32 shared masks in582 bytes, rejects FCJ8/bad references
and preserves all existing ability semantics. This is data/cache preparation:
elemental damage, absorption/healing, nullification and retail spells stay gated.
Native stats now execute locally in PARTY/ACTION/RESPONSE; no stat callback
can evict an executing image. ABI22/ModCtx348/largest6060; five allocation requests.
Private495758 (+2709), input64859/headroom77;27 non-code banks unchanged.
Next: typed elemental outcomes through prediction/AI/impact/responses, with
source rounding/capping, then magic evasion/areas/presentation. Full core and
residency gates remain open. Standard group/live TiEmu untouched; Jump deferred.

**Historical magical-scalar checkpoint —2026-10-27:** [CORE_MAGIC.md](../../campaign/CORE_MAGIC.md).
Formula08 now shares source-checked MA/support/Shell/zodiac/Faith arithmetic
between prediction, execution and actual AI. A private normalized Holy record
exercises vulnerable casting, one payment, one impact and Auto-Potion settlement;
production Holy/Fire and all AF_CAST producers remain disabled.104 original-MIPS
profiles and1352 PC/sanitizer/68000 assertions pass. No element affinities,
magic-evasion spells, monster zodiac or new status/trait producers are enabled.
ABI21/ModCtx348/largest5882; battle/save layouts and five allocations unchanged.
Private493049 (+503), input64919/headroom17;28 non-code banks unchanged.
Pure math remains resident; cold banner/cache setup uses PARTY7/8. Next:
element/target eligibility and magic evasion, then areas and reviewed casting
presentation. L2/L3/L4 and residency gates remain open; Jump stays deferred.
Standard playtest group and live TiEmu remain untouched.

**Historical incantation checkpoint —2026-10-27:** [CORE_INCANTATION.md](../../campaign/CORE_INCANTATION.md).
Single-centre casts now retain a fixed tile or stable unit slot through actual
CT, interruption, one MP payment and root/reaction settlement. Exact-cost paid
effects also fix the preceding preview-affordability recheck. Private carriers
exercise the backend; no retail Holy/Fire formula or binding UI is enabled.
ABI20/twelve images/ModCtx344/largest5862; State/Unit/Work/FSV3 unchanged.
Private492546 (+1481), input64859/headroom77;28 non-code banks unchanged.
COMMAND3/4 own validation/arming/due preparation, with arguments outside State.
Next magical formulas/traits, area target sets and presentation. Broader core/
residency gates stay open; standard group/live TiEmu untouched. Jump deferred.

**Historical casting-resource checkpoint —2026-10-27:** [CORE_CASTING.md](../../campaign/CORE_CASTING.md).
Player/forecast/AI share effective MP eligibility; COMMAND pays once at effect
start, after arming returns. Half MP and preparation timing have original-MIPS
fixtures. This enables no new Holy/Fire effect or caster producer. ABI19/twelve
images, ModCtx336/largest5860; Unit/State/Work/FSV3/five allocations unchanged.
Private491065 (+686), input64743/headroom193;28 non-code banks unchanged.
Cold range construction moves unchanged to COMMAND2; pure cost callback cannot
evict its caller. Spell targeting/formulas/AoE and broader scheduler gates remain
open. Standard group/live TiEmu untouched; earlier checkpoints are history.

**Historical deferred-dispatch checkpoint —2026-10-26:** [CORE_DEFERRED.md](../../campaign/CORE_DEFERRED.md).
Due Charges drain iteratively, in source slot order, before expiry/next CT.
Busy roots preserve the packet; later invalidated casters are rechecked. No new
State/Work/save fields, queue or ABI: ABI18/twelve images unchanged. Private490379
(+8), input64857/headroom79. Source unit-versus-tile coordinates are observed;
magic/MP/AoE, Quick255 priority and all-permanent-freeze liveness remain open.
Jump stays deferred; standard group/live TiEmu untouched. Earlier notes are history.

**Historical dual-Charge checkpoint —2026-10-26:** [CORE_CHARGE_HANDS.md](../../campaign/CORE_CHARGE_HANDS.md).
All eight Archer Charge powers now resolve per hand with source criticals,
shared potential forecast/AI and delayed validation of both weapons.586 targeted
PC/sanitizer/68000 checks; eight original initializations and sixty scalar cases.
Pending's spare byte holds the off weapon: State2124/Unit112/Work45516/FSV3 and
five allocations unchanged. ABI18/twelve images, ModCtx332, largest5814.
Private490371 (+1570), packed input64845/headroom91;28 non-code banks unchanged.
Pure math stays resident; cold pickup moves to PARTY6. Broader targeting,
weapon procs/elements, action/status families and combined residency remain
open. Jump stays deferred; standard group/live TiEmu untouched. Earlier dated
checkpoints below are historical; see history/campaign/CORE_ROADMAP.md for current priorities.

**Historical hands checkpoint —2026-10-26:** [CORE_HANDS.md](../../campaign/CORE_HANDS.md).
Ordinary supported Two Swords and dual Counter now use independent hands;
forecast/AI share potential damage and Sleep wake. Management returns an illegal
left weapon to stock.196+16 targeted PC/sanitizer/native checks; FSV3 unchanged.
FCJ8 adds20 innate bytes/reuses Item.pad; ABI17/twelve images split COMMAND and
RESPONSE from impact. Native State2124 (+30), Unit112/Work45516 unchanged.
Private488801 (+5387), input64821/headroom115, zone5750. Further resident growth
still needs a module budget. Broader weapon/skill/element/proc and original AI
families remain open; full L2/L3/content/residency gates stay open. Jump deferred.
Standard group/live TiEmu untouched. Earlier checkpoint numbers are historical.

**Current consecutive-strike checkpoint —2026-10-26:** [CORE_STRIKES.md](../../campaign/CORE_STRIKES.md).
The bounded ordinary-Attack engine entry resolves two primary impacts before
one response drain and best-EXP/one-JP settlement;250 PC/sanitizer/native checks.
Normal commands still request one: independent hands, preview/AI and the actual
Two Swords producer remain open. ABI16/ten images, CoreAction34/State2094 (+2),
Unit112/Work45516/FSV3 unchanged. Private483414 (+836), input64923/headroom13,
zone5830; data/pictures unchanged. Relocate further resident growth first.
Next: hand-specific policies and more reaction families; full L2/L3/content and
residency gates remain open. Jump deferred; standard group/live TiEmu untouched.
Earlier checkpoint numbers below are historical.

**Current reaction checkpoint —2026-10-26:** [CORE_REACTIONS.md](../../campaign/CORE_REACTIONS.md).
Counter/Auto-Potion now queue, revalidate, execute and restore the primary packet.
Equipped party IDs load from FSV3. Shared stock, secondary suppression, deferred
root rewards and terminal ordering are covered by267 PC/sanitizer/native checks.
ABI15/ten images, State2092 (+46), Unit112/Work45516/FSV3 and allocation count
unchanged. Private482578 (+4008), input64605/headroom251, zone5742; data unchanged.
Next: source strike sequencing and more reaction families; general L2/L3/content
and timing/residency gates remain open. Jump deferred; live TiEmu untouched.
Earlier checkpoint numbers below are historical.

**Current action-context checkpoint —2026-10-26:** [CORE_CONTEXT.md](../../campaign/CORE_CONTEXT.md).
Live roots protect costs/impact/settlement; a hit or miss commits once, and a new
command cannot reset an active action.357 PC/sanitizer/68000 checks cover source
reaction guards and bounded per-actor response primitives. Reaction effects,
packet restoration, producers and multistrike remain next; full L2 stays open.
ABI14/nine images, State2046 (+32), unchanged Unit112/Work45516/FSV3 and allocation
count. Private478570 (+434), input64727/headroom209, zone5742. FCJ7/data unchanged.
Jump deferred; standard group/live TiEmu untouched. Older notes are historical.

**Current Sleep checkpoint —2026-10-26:** [CORE_SLEEP.md](../../campaign/CORE_SLEEP.md).
Sleep now shares source60-tick CT freeze, Charge cancellation, physical XA
vulnerability before zodiac and protected wake at successful HP-damage impact.
1070 PC/sanitizer/68000 assertions pass. No new producer/art or allocation;
Unit112/State2014/Work45516/FSV3 unchanged. ABI13/nine images, private478136
(+112), input64837/headroom99, zone5742. FCJ7/data banks unchanged.
Next: explicit action/reaction contexts; broader effects, timing/residency and
content-production gates remain open. Jump deferred. Earlier notes are history.

**Current control checkpoint —2026-10-26:** [CORE_CONTROL.md](../../campaign/CORE_CONTROL.md).
Stop pauses CT/Charge; Don't Move/Don't Act share player/preview/AI restrictions,
source CT credit and due-time Charge validation.594 targeted PC/sanitizer/native
checks pass. Cached flags reuse existing fields; ABI12/nine images, unchanged
Unit/State/Work/FSV3. Cold AT/glyph setup moved to existing images, with a safe
scene-to-battle return boundary. Private478024 (+1340), input64847/headroom89;
FCJ7/data banks unchanged. Next: Sleep damage/wake and action/reaction contexts.
Full L2/content gates remain open; Jump deferred. Older notes are historical.

**Current Poison/Regen lifetime checkpoint —2026-10-26:** [CORE_STATUS_LIFETIME.md](../../campaign/CORE_STATUS_LIFETIME.md).
Source counters, application/renewal/removal, clock expiry and end-turn HP upkeep
now pass4140 PC/sanitizer/native assertions with13 actors. KO cancels mutable
timed/command effects; menus pause CT. FCJ7 remains unchanged; ABI11/nine images,
Unit112/State2014 (+210 RAM bytes), unchanged Work/FSV3 and allocation count.
Private group476684 (+1168), packed input64789/headroom147. Next: incapacitation,
cast interruption and action/reaction contexts. Full L2/content gates stay open;
Jump deferred. Earlier checkpoints below are historical.

**Current status-state checkpoint —2026-10-26:** [CORE_STATUS_STATE.md](../../campaign/CORE_STATUS_STATE.md).
Canonical forty-bit storage/filtering, immunity and innate-protected cures now
share source policy; Charge/Defend command state is consistent. Gameplay effects
remain a restricted subset; expiry/upkeep and reaction contexts are next.
FCJ7/ABI10, Unit96/State1804 (+218 RAM bytes), Work45516/FSV3 unchanged.
Private group475516 (+1877), packed input64673/headroom263.4842 targeted
PC/sanitizer/native checks pass. Earlier checkpoints below are historical;
Jump stays deferred. Standard bundle and live TiEmu are unchanged.

**Darkness/Silence checkpoint —2026-10-26:** [CORE_STATUS_RULES.md](../../campaign/CORE_STATUS_RULES.md).
Physical preview and commit now apply attacker Darkness and target Defend through
one rule. Player/preview/AI share the source Silence flag/menu restriction.
FCJ6 adds224 archived menu bytes and strict length/version rejection; no new
battle/save fields or heap allocation.433 native status checks plus existing
primary actions/Charge pass. Private group473639 (+1174), ABI9/nine images,
packed input64575/headroom361. Full status policy, poison upkeep and reaction
contexts remain open; Jump deferred. Standard bundle/live TiEmu stay unchanged.

**Shared primary actions checkpoint —2026-10-25:** [CORE_ACTIONS.md](../../campaign/CORE_ACTIONS.md).
Impact commit is separated from animation; combat, AI and healing forecasts share
pure HP/status transitions. Existing primary effects and six action pictures
remain identical before/after on PC/68000. ABI8/nine images; no State/Work/Save or
heap growth. Private group472465 bytes (+464); resident packed input64177,
headroom759. Impact relocation costs extra CPU (scoped peak33480 cycles).
Next: source-backed status policy/action contexts. Full L2/L1 and production
gates remain open; Jump refinements deferred; standard group/live TiEmu untouched.

**Common compact topology closed —2026-10-25:** [CORE_COMPACT.md](../../campaign/CORE_COMPACT.md).
ABI7/nine images use36-byte lower-only or68-byte two-floor row storage, with
four cached neighbors per node. Native Gariland heap requests fall1798 bytes;
Orbonne1678. Actual ordinary search CPU is preserved; wider searches are about
1.6% cheaper in the scoped two-map comparison. Generic/Work search now represents
cost6 and32-link rows; live gameplay still emits one-gap links. Work45516 (+2),
State1586 and FSV3 unchanged. Private group472001 bytes (+119),28 identical data
banks, accepted Status/range views preserved; packed input64825/headroom111.
**User priority: Jump is minor. Finish this common-storage verification, then
advance L2 actions/statuses; defer Jump refinements.** Full L1 and production
readiness remain open; standard group/live TiEmu are unchanged.

**Current consolidated roadmap:** [history/campaign/CORE_ROADMAP.md](CORE_ROADMAP.md). L1 is
advanced but incomplete; L2/L3 still require major rules work, and L4 production
gates remain open. Dated checkpoint notes below retain their historical scope.

**Resident capacity / actor-column checkpoint —2026-10-25:** [history/campaign/CORE_RESIDENT.md](CORE_RESIDENT.md).
SAVE is split from encounter/party initialization (new PARTY image); unchanged
Status keys now run in SCREENS. ABI6/nine FMB2 images reduce the reserved zone
6074→5734. Wider-cost search is now linked by default, with unchanged Work/State/
Save layouts and fast ordinary movement. Private group471882 bytes (+1438),28
unchanged data hashes. Packed input64831 bytes leaves105 below TTPack's limit;
new build reports expose this separately from compressed size. Targeted flow,
save, Status, search and accepted-view checks pass.88 original actor-column
queries also feed a99-check PC/sanitized/68000 prototype. Runtime still has
one-gap links: bounded longer links, actor-record production and wet costs
remain next. Standard group and live TiEmu are unchanged.

**Wider-cost search prerequisite —2026-10-25:** [CORE_SPAN_SEARCH.md](../../campaign/CORE_SPAN_SEARCH.md).
An optional eight-bucket linked frontier supports abstract costs1..5 while
reusing the existing queue storage.27592 focused PC/sanitized/68000 checks pass;
actual Work/caller tests pass1219 Gariland and1065 Orbonne checks, including
cost/predecessor equality, representation restarts and an abstract cost5 path.
Fresh native Search1054/Work45514/State1586/Save3138 sizes are unchanged.
`FFT_NAV_SPANS` is TEST-ONLY in the bound battle build: making it resident exceeds
TTPack's64936-byte input ceiling. The ordinary package builds at470444 bytes
(+37), with28 unchanged non-code variable hashes and accepted views unchanged.
Before enabling longer jumps, solve resident code headroom, bounded links and
all-intermediate actor bodies together. Shipping still has one-gap jumps.
The standard group/live TiEmu are untouched; no exhaustive audit rerun.

**Accepted movement/cache milestone —2026-10-25:** [CORE_STEPS.md](../../campaign/CORE_STEPS.md).
Forward source edges, asymmetric slope/headroom gates and ordinary water exits
replace stand-height approximations. User accepted Gariland's changed rings;
Orbonne remains unchanged.112 original endpoint fixtures feed451 kernel checks;
80 battle checks and cached-versus-reference graph/search checks (628/588) pass
PC/sanitizers/68000. Scratch reuse cuts cold graph CPU by30.77%/28.18% over
Jump1..4 with no extra allocation or fields. Private group470407 bytes (+178),
42 variables; ABI5/FMB2/FSV3 unchanged. All28 non-code hashes match the previous
group. Standard bundle and live TiEmu remain untouched; no exhaustive rerun.

**Next long-span gate:** [CORE_LONG_JUMPS.md](../../campaign/CORE_LONG_JUMPS.md).22 original full
spread trials feed278 geometry checks on PC/sanitizers/68000. Ordinary Jump is
capped at7 (static config evidence), allowing up to3 intervening cells. This is
a test-only prototype: shipping still supports one gap. Before activation,
extend bounded link storage, queue cost support and all-intermediate actor
checks together. Actor/special movement, raster, action/status pipeline, peak
combined residency and production formats/editors remain open.

**Previous recoil/test-scope checkpoint —2026-10-25:** [CORE_KNOCKBACK.md](../../campaign/CORE_KNOCKBACK.md).
Source-bound recoil selects the highest eligible floor by facing edges and
headroom, with no fallback after chosen-floor occupancy/targetability rejection.
The cached single-floor fast path remains.68 focused original queries feed172
PC/sanitized/68000 geometry checks;82 actual battle hit/placement/cache checks
pass. Private `x/core-knockback/fftcampaign.89g`:470229 bytes (+395),42 variables;
ABI5/eight modules and storage fields remain unchanged. All28 non-code variable
hashes match the prior group. No full scene/decoder/profile sweep was rerun;
[CORE_TESTING.md](../../campaign/CORE_TESTING.md) is the default impact policy, with2574 focused
profile checks and an explicit `--deep` exhaustive certificate. Endpoint/long-
jump/actor/raster/action contexts remain open; standard group/live TiEmu unchanged.

**Previous per-map layer checkpoint —2026-10-25:** [CORE_MAP_PROFILE.md](../../campaign/CORE_MAP_PROFILE.md).
User accepted CORE_JUMPS; its Decision marker is cleared. The new census covers
109 event/random-referenced maps and214 terrain variants:77 lack upper stop
cells,66 can omit upper movement queries,64 can omit positive-height upper ray
queries. Cached independent flags skip those paths without removing lower-floor
height/slope rules.3,234,825 PC/sanitized/68000 equivalence checks pass;169
accepted images remain identical. ABI5/eight FMB2 images reduce the resident
module zone7406→6074; Work45514 and the five battle heap requests are unchanged.
Private `x/core-single-floor/fftcampaign.89g`:469834 bytes (+734, including the
accepted jump rule). Full upper traversal/raster cover, action/status mechanics,
combined residency and production formats remain open. Standard group/live
TiEmu are unchanged; production stays closed.

**Previous source-surface checkpoint —2026-10-25:** [CORE_SURFACES.md](../../campaign/CORE_SURFACES.md).
Both chapter descriptors now contain validated source solid spans. Straight-ray
AI collision keeps upper solids even without a walkable node; ordinary movement
filters endpoint headroom.9294 original-MIPS queries feed9462 portable/native
checks;55 battle integration checks and1846 boundary checks pass. Existing
movement/replays pass and169 images remain identical. A data-derived classifier
removes Gariland's extra cold ceiling cost with an identical graph. Private
`x/core-terrain/fftcampaign.89g`:469100 bytes (+3033); native Work45514 (+4),
five Gariland blocks116094, maximum nodes/current scene121182. ABI4/FMB2,
FSV3 unchanged. Full source upper paths, raster bridge masks, special movement,
ballistic/player targeting, action/status pipeline and combined residency remain
open. The production gate is closed; standard bundle/live TiEmu are unchanged.

**Previous256-node tactical checkpoint —2026-10-24:** [CORE_FULL_GRID.md](../../campaign/CORE_FULL_GRID.md).
The battle now supports13 actors/256 compact nodes with16-bit counts/endpoints,
valid node255, complete AI origin/selection iteration, range completion and
rotation sorting.3181 PC/sanitized/68000 checks pass, including two floors and
allocation-failure rollback;37 campaign and24 opening/scene/control replays pass
and169 reference images remain identical. AI origin merge sorting preserves the
frozen tie order and makes the pathological setup zone about9.25× faster.
Topology is a fifth heap block; Gariland requests116090 bytes (+4770), maximum
nodes with the current scene121178, excluding full residency/stack. Largest block
61670; Unit remains80 bytes. Private `x/core-256/fftcampaign.89g`:466067 bytes
(+501). Source upper-floor traversal/LoS/cover, full-scene extrema, maximum
combined residency and formats/editors remain open; the production gate stays
closed. Standard groups and user-owned live TiEmu are unchanged.


**Previous battle-cell milestone —2026-10-24:** [CORE_CELL_STATE.md](../../campaign/CORE_CELL_STATE.md).
Canonical cells now drive units/cursor, compact paths, movement undo, Charge,
knockback, AI placement and feet-cache keys.128 actual battle checks plus68
FMB2 module-bank checks pass on PC/sanitizers/68000; the256-node kernel still
passes13887 checks and91186 old movement comparisons agree.37 campaign and24
opening/scene/control replays pass;169 images remain identical. Unit remains80
bytes, State1480, Work48046; four battle blocks request111320 bytes (+3598),
not combined residency/stack. Seven overlays reduce the largest image to7404.
Private `x/core-floors/fftcampaign.89g`:465566 bytes (+746 versus geometry).
Full256-node battle counts/arrays, source upper-floor traversal/LoS/cover and
matching archived topology remain open; the production gate is closed. Standard
groups and the user-owned live TiEmu are untouched.


**Previous geometry/search checkpoint —2026-10-24:** [history/campaign/CORE_GEOMETRY.md](CORE_GEOMETRY.md).
Shared compact identity and graph search support256 IDs across two floors;
13887 PC/sanitized/native checks pass, including upper node255 and all256 pending
targets. Active battles use this search and bounded path extraction.91186 checks
preserve old distances/predecessors;1837 boundary checks,37 campaign and24 opening/
scene/control replays pass. The four13-actor pictures are unchanged. Actual unit/
cursor/target/cover adapters remain150-slot/lower-floor and are next, not complete.
Work44434, State+deferred-save allocation4632; four requested heap blocks107722
bytes, excluding combined residency/stack. Save bytes remain FSV3/3138 and survive
Work release; modules/signature must match. Native cancel/rotation/Charge/flow
checks pass. Private group `x/core-grid/fftcampaign.89g` is464820 bytes (-2605
versus the preceding capacity candidate). Artifacts are under `x/core-grid/`; standard groups and the
user-owned live TiEmu remain untouched.

**Previous actor-capacity checkpoint —2026-10-24:** [history/campaign/CORE_CAPACITY.md](CORE_CAPACITY.md).
Descriptor-driven1..13 battle actors, capacity-sized caches/AI/masks/rewards,
FCD3 per-actor results and matching module ABI are implemented. Existing maps
retain11 actors.1813 PC/68000 boundary checks, four13-actor renderer cases,
37 campaign and24 opening/scene/control replays pass; nine fixed11 control
pictures are identical. The private candidate is467425 bytes (+1380), at
`x/core-capacity/fftcampaign.89g`. Battle heap requests total102936 bytes across
four blocks, including the new1494-byte State allocation; combined residency,
stack and fragmentation remain unmeasured. Compact256-node/two-floor gameplay
is next and remains unimplemented. Live TiEmu and standard bundles are untouched.

**Accepted reduced envelope —2026-10-24:** read
[PORT_LIMITS.md](../../campaign/PORT_LIMITS.md) and `../core_limits.h` first for workstream4.
User selects13 actors (eleven-Monk random encounter excluded),256 compact8-bit
tile IDs across both floors,16-bit count/endpoints and separate missing-node
validity. Keep source coordinates/elevation/IDs separate. Raw21-slot/512-cell
research below is not the target. All retained retail geometry candidates fit
225 nodes after test-map exclusions; source maximum stoppable upper-bearing
map is MAP029155+4=159, maximum upper is MAP05318. Community MAP120 is labelled
fake and counts differ from US flags.16 validator tests pass; the current core
supports13 actors but still has one tactical layer. See the current milestone
above for packaging and native evidence.

**Active workstream4 —2026-10-24:** the user accepted all latest UI reviews
("bien pour tout"); their Decision markers are cleared. Begin core production
work from [history/campaign/CORE_AUDIT.md](CORE_AUDIT.md), not an assumed16-unit hard limit.
The read-only retail census finds21 simulation slots (16 ENTD+5 deployed),
16 Formation+4 guest records, two256-cell terrain layers, observed18-cell axes,
and40 status policies. Concurrent active maximum and deployment event445 remain
explicit research questions.15 census/fixture validator tests and1070 current
eleven-unit PC/68000 boundary checks passed at that audit checkpoint; the13-actor
implementation above supersedes this baseline.16/21-unit gameplay is out of scope.
Size/native decoder benchmarks and the20-case fixture plan are linked there.
The466045-byte playtest group and the user's live TiEmu remain unchanged.

**Required interaction rules:** read [GAME_DESIGN.md](../../GAME_DESIGN.md) before
UI/render work. The2026-10-24 hardware QA adds deployment latency/input/legality,
immediate range cancellation,1px-only edges, map texture/magnet/save slots and
management animation/shared confirmations/white unavailable jobs/visible JP.
The shared glyph-font review is accepted. The live TiEmu remains user-owned.

**Latest implementation —2026-10-24:**
[history/campaign/QA_FOLLOWUP_2026-10-24.md](QA_FOLLOWUP_2026-10-24.md) records deployment cache/
legality/ALPHA/white-cell/blink fixes, first-frame range cleanup,1px-only banks,
corrected multi-rectangle world texture, stronger magnet/shared Data files,
management diamond/common confirmations/white jobs/visible JP and the
source-observed light-column job effect. Shared font is integrated. New group
is466045 bytes; native checks pass. Live TiEmu is untouched. Five GIFs and
three PNG reviews in `x/qa-followup/review/` are pinned Decision; visual review
and hardware playthrough are pending. Notes below are chronological history.

**Shared font / B01 —2026-10-24:** [history/campaign/QA_STATUS.md](QA_STATUS.md) is authoritative;
the historical batches below are not an all-fixed claim. The472686-byte group
is running in the user's Titanium TiEmu; do not send keys or restart it.
[history/campaign/SHARED_FONT.md](SHARED_FONT.md) records the implemented portable glyph-font
candidate,6556-byte shared bank and4014-byte combined flow/title-B data saving
(not a measured total-package saving). Six actual-C before/after GIFs plus a
sheet under `x/shared-font/` are pinned Decision, superseding `x/white-titles/`.
PC sanitizers and37 PC/68000 screens pass; visual approval must precede native
consumer packaging/optimisation. Title A/B remains separate. B01 retains the
full-resolution renderer the user says looked good: both chapters' real F1/F5
paths now pass144 checks,80 framebuffer hashes and81840 independent geometric
corner checks. No new LCD timing claim. Both1px/2px scenery widths remain
available for the user's gameplay verdict; B06/B07 remain unreproduced/open.

**Perspective retired / selectable scenery —2026-10-23:** the user keeps
perspective in [experiments](../../../../experiments/fft-perspective/README.md),
outside the campaign. [history/campaign/EDGE_WIDTH.md](EDGE_WIDTH.md) records the temporary
Gariland1px/2px choice through MODE, current tests and the472686-byte group.
Both widths remain for the user's actual test; no final width verdict.
SVG remains an offline old-banner generator, not a runtime perspective library.

**UI size study —2026-10-23:** [dynamic lettering, optional1/2px edges and
close/wide perspective](UI_SIZE_STUDY.md) records the latest measured costs.
The old SVG font converter is now shared at `lib/svgfont.py`; old banner output
is byte-identical. No new font renderer, edge setting or perspective campaign
integration is claimed.

**Title A/B and QA follow-up —2026-10-23:** [history/campaign/QA_TITLE_FOLLOWUP.md](QA_TITLE_FOLLOWUP.md) records the normal-start memory failure reproduced on private Titanium and the corrected packed path reaching Agrias, plus native Continue/Data2. Academy pan clamping, shortcut99 joining the full Gariland/map route, and the first-frame premature-victory fix are implemented. Serif title/result reveals and1px/2px scenery are marked review candidates. A/B remain isolated; campaign perspective is explicitly still absent and B06/B07 remain open.29 campaign +18 opening/chapel native replays,18 current/A and29 B title cases and split native flow checks pass.

**Package memory check —2026-10-23:** [history/campaign/PACKAGE_CHECK.md](PACKAGE_CHECK.md) records an isolated Titanium run. Plain archived map/management retained36550bytes under the supervisor; packed stubs reduce that pair to2020bytes. Deployment → battle → map/management twice → battle passes, with repeated returns stable at186980bytes free and the second battle visibly playable. The pre-title candidate group is452879bytes. Title-enabled full packaging/presentation and B06/B07 remain open; no live session or real save was changed.

**Title/three-save candidate —2026-10-23:** see [TITLE.md](../../campaign/TITLE.md). Source PS1 title art, New Game/Continue, shared animated hand and three isolated slots are implemented. Legacy saves are preserved/imported explicitly; overwrite defaults to Return.18 title PC/68000 cases and the88-assertion battle flow on slot2 pass.29 campaign +18 opening/scene replays retain all139 reference PNGs. Requested work order is2(package),1(QA/title),4(core mechanisms). Review images are under `x/qa/title/review-1`; final title packaging/presentation awaits the visual verdict.

**User approval —2026-10-23:** deployment review-11 is accepted, including A's2px arrow with horizontal lower edge. The decision marker is cleared. This closes that visual review; full native campaign packaging/heap/presentation checks and B06/B07 ghost reports remain open.

**Arrow A selected:** the doubled2px contour is now active, with both lower vertices at y87 to make its bottom edge horizontal. Tip/placement/menu remain unchanged. Review-11 supersedes review-10's A/B decision marker. Deployment unit and15 PC/68000 replay checks pass; see CHOICE_MENU.md.

**Arrow A/B pending:** `review_deploy_arrow.py` generates isolated current/A/B builds: A doubles the contour, B reduces height12->10px. Active deployment stays unchanged. Six PC/68000 cases pass; changes stay within the arrow region. Marked `x/qa/flow/review-10/deployment-arrow-ab.png` (planche supprimée le 2026-12-01) supersedes review-9; see CHOICE_MENU.md.

**Placement triangle shape:** review-9 increases the arrow height8->12px, preserving its accepted tip position and making the hollow triangle clearer. Vertices(56,75),(61,86),(84,87). Only its silhouette changes. Review-9 supersedes review-8's decision marker; see CHOICE_MENU.md.

**Placement arrow height:** raised11px from review-7, leaving the tip about2px below the grid; left offset and shape retained. Footer separator is continuous again. Review-8 supersedes review-7's decision marker. See CHOICE_MENU.md.

**Placement arrow offset:** moved30px left following the annotated screenshot, keeping shape/height and hand/menu unchanged. Footer gap/help follow the arrow. Review-7 supersedes review-6's decision markers; see CHOICE_MENU.md.

**Source-photo deployment refinement:** the straight-down indicator was rejected. A long inclined ground-plane wedge now sits below the grid, as in the user photo. The shared animated hand is closer to text; confirmation height33->27px. Existing geometry/stats/placement are unchanged. See [CHOICE_MENU.md](../../campaign/CHOICE_MENU.md). Review-6 PNG and actual-frame GIF supersede review-5; other decisions remain pending. Scoped unit/native checks are recorded there.

**Latest direction/menu follow-up:** [CHOICE_MENU.md](../../campaign/CHOICE_MENU.md). The orientation indicator now points south, centered below the grid. Start Battle / Return uses the shared tabbed menu and white hand. Layout, frame/rows, selector and wrapping navigation are shared with battle, management and world map; owners retain validation and caches. Review-5 supersedes review-4; other pending visual decisions remain. Campaign/root/opening unit suites pass, including648 walking poses.29 campaign +18 opening/scene +8 deployment PC/68000 replays pass, with all139 preserved reference PNGs byte-identical. Gariland/Orbonne flow retains74+14 assertions and matching saved bytes/payout guards. PC entries build; no live emulator or shipping bundle changes.

Session of 2026-10-21/22, branch `feat/fft-shared-engine`, code checkpoint `dba2fbc`
(handover commit `6100fb4`). Read first:
`CLAUDE.md` (technical rules), `docs/working-rules.md` (collaboration rules), this file, then
`ENGINE.md` (the one-engine design and its milestones), `README.md` (build and checks) and
`../MANAGEMENT.md`.

**Latest shared-panel/placement follow-up:** [history/campaign/UNIT_CARD.md](UNIT_CARD.md).
`unit_card.h/.inc` + `portrait32.inc` share presentation data, portraits,
formatting, alignment and bars across Formation/deployment, management headers,
battle HUD and Status. Five layouts; callers retain caches and incremental parts.
Status uses a new core callback; `MOD_SIG` now includes `sizeof(ModCtx)`. Keep
matching new `ffbm` and core together.29 campaign +18 opening/scene native replays
pass with every preserved reference PNG byte-identical.88 flow assertions/save
checks and five deployment replays pass; Status/cache and deployment pass ASan/
UBSan with legacy shift/leak exclusions. Flow native checkers are split by chapter
to fit the variable limit without dropping checks. Placement adds the depth0
grid, bottom-left orientation arrow and complete white rims/dark outer keylines.
The marked review-4 sheet supersedes review-3; other decisions stay pending.
No shipping bundle, heap/FPS claim, live emulator changes or handwritten asm.

**Latest placement-only revision:** omit all light-gray nondeployable cells and
increase legal slab side depth2→4px. No rule/save changes. Deployment unit tests
and five PC/68000 input/pixel/state/save replays pass. New marked comparison:
`x/qa/flow/review-3/new/deployment-slabs-review.png` (planche supprimée le 2026-12-01); previous placement sheet/GIF
markers cleared. Other pending decisions retained. No bundle or TiEmu changes.

**Latest user refinements:** Gariland's location title is on black (`ffs2`35B).
Deployment and Formation call one shared detail renderer, so their stats layout
is identical. Deployment has raised white-rimmed slabs and depth-sorted actors;
the former loop could erase actors' feet. F1/F5 is verified in both directions,
including wrap, with an actual-input GIF. Trophy icon/name rows are centred.
Updated88 battle checks (Gariland `8B4BB22B`) and10 UI/save replays agree PC/68000.
Replacement comparisons/GIF were marked decisions in `x/qa/flow/review-2/new` (planches supprimées le 2026-12-01);
old flow markers are cleared. `review_white_edges.py` proposes white on gray
faces, black on white, in four isolated Gariland views; active scenery remains
unchanged. Await the new verdict before packaging/benchmarking presentation.
`tools/deployment_research.py` confirms85 source scenario records with two squads,
including event39/MAP034 capacity2+2; Gariland remains count1/ID256. Source Start
advances squads, Cross returns, L1/R1 changes units. The pyramids/arrows are also
cursor/orientation graphics. Later native maps still need real multi-area data,
per-group capacities/upper-level bits and safe save/runtime capacity; no fake
second Gariland grid was introduced. See FLOW.md and RE_NOTES.md. No TiEmu changes.

**Latest flow candidates —2026-10-23:** [FLOW.md](../../campaign/FLOW.md) documents V01/S01/S02
and user-reactivated V02. New actual result pages use live source rewards/icons;
Orbonne has no results. Dark Academy narration/chapter/location, Gariland title,
pre/post dialogue and playable5-from7 deployment are wired into both supervisors.
FSV3 adds funds/phase/deployment, migrates FSV2, and preserves reserves/ordinaryKO.
The seven-member initial party is a fixed observed source roster, not a native
random generator.74 Gariland +14 Orbonne PC/68000 checks and10 menu replays pass;
campaign unit tests and PC entry builds pass. The four real-renderer flow sheets
are marked gallery decisions and verified first in the served listing. Await
their verdict before integrating/benchmarking presentation further. No new full
bundle, live emulator changes or hardware/FPS/combined-heap claim. Older statements
below that deployment is absent or V02 deferred describe earlier checkpoints.

Follow-up validation:29 campaign +12 opening battle +6 original title/chapel
replays pass after the shared state/save changes; existing title references were
not refreshed. ASan/UBSan passes the production result-confirmation fixtures
(legacy shifts/leak accounting excluded). Five active PC entries execute
headless and all resume checkpoints pass. The isolated native supervisor builds.
Opening regression captures now preserve unchanged image timestamps too.

**Latest integration —2026-10-23, user selected67%:** `world_assets.py` now
defaults to2/3 for the source texture, all43 locations/48 routes and existing
Ramza idle poses. The18,066-byte FWM3 bank is byte-identical to the approved
review-4/67 bank; the Gariland picture matches its preview exactly. Map cache/
sprite heap is11,532bytes (previously16,652). No runtime resizing or new sprite
rip. Progression still only shows implemented story locations; the Igros review
fixture was not installed.696 PC/68000 pixel/cache/pose/decor checks and7 map
replays pass; the trip's save still matches. Roads/markers are now painted once
into decoded strips: all7 replay pictures and256 cold/warm reference comparisons
are pixel-identical. Full-frame idle rendering drops from470,237 mean cycles to
190,977 including entry, warmed max177,586; cold entry render is1,808,576 cycles.
Free-pan cache misses can still exceed the30fps frame target (render peak415,666
plus update); do not claim a universal frame budget. These are MC68000 CPU
measurements, not LCD FPS. Map67% decision markers are cleared; other pending
reviews remain. The native map program/archive are rebuilt separately; the
complete oldFCJ4 group and user's live TiEmu are untouched. No bundle/push.

**Previous user verdict —2026-10-23, map zoom review:** keep **source texture /
stronger road contour**; the contrastA/B alternatives are rejected. Change Job
also loses the gray bars under every actor, in addition to its removed diamond.
`make manage-test` passes. `tools/world_zoom_review.py` creates isolated75% and
67% banks from the existing FWM3 texture and five decoded idle poses, with no new
sprite rip or runtime resizing. Both use the actual world-map C renderer and
the same Gariland location/camera center. The north-context row deliberately
shows the Mandalia-Igros route, without unlocking Igros in the active campaign.
Igros's center sits at screenY1/13/17 for100%/75%/67%; the latter two fit its
marker and route.75% is recommended; user selection remains pending. Candidate
banks are21,622/18,066bytes, not shipping package or performance results.
Comparisons and reduced-idle GIF: `x/qa/review-4/new`. Active `data/ffwm.bin`,
save and live TiEmu are unchanged. Do not integrate/benchmark the zoom until the
visual verdict. Review-3 map contrast/roads and carousel markers are superseded.

**Previous follow-up —2026-10-23:** Change Job clarification is resolved: no
carousel diamond; Formation retains a double-thickness floor diamond and loses
its gray floor lines. The map has stronger road clearance, a battle-style menu
and a glove outside its text. New contrastA/B pictures under `x/qa/review-3/new`
await user selection; source texture is still active. FWM3 is33,218bytes versus
51,416, with eight-row ZX0 strips and a16,652-byte cache/sprite allocation.
`world-storage-check` checks248 PC/68000 source-pixel/cache/pose cases; actual
cursor update/glide testing passes1088 checks across32 Move/Attack/Throw Stone/
Charge/player/AI/view cases (hash81047F76). The mandatory mask fix is immediate
in the framebuffer; persistent ghosts and actual new LCD presentation remain
open. Old review images are preserved; new publishing skips identical bytes
and247 existing images retained exact timestamps on a repeated generation.
The running gallery now displays full file modification dates; its listing
version refreshes old browser pages. Current gallery PID is recorded locally
in `/tmp/fft-gallery-pid`, log `/tmp/ti-view-decisions.log`.
See QA.md's third batch for compression controls, tests and remaining gates.
No bundle/relaunch/push. The user's live TiEmu remains the oldFCJ4 group.

**Latest QA continuation (2026-10-22):** read [QA.md](../../campaign/QA.md) first. Every report in
root `fft_bugs/` is tracked there. Current candidates fix full item names (FCJ5,
39,610bytes, Item30), first-frame cursor masking including AI, Wait arrow handedness,
top camera padding and the Gariland scenery-style packaging regression. Campaign
turns now use native160x100 geometry; the wrapper selects the existing fixed-address
copy presenter.15,902 PC/68000 checks and40 turn pictures pass; the actual new LCD
presentation order/duration remains unverified. Shared unit tests and45 campaign/
opening/scene native replays pass, including27 rerun with restored Gariland edges.
ASan/UBSan passes the extended QA reproducers. No golden files were refreshed.

Visual candidates are in `x/qa`: battle/scenery comparisons, rotation GIF, three
world-map options, neutral five-column Formation/compact Status/carousel and three
victory layouts. Management/world-map/victory sketches do not implement their
behaviors. Source cinematic ordering and deployment remain work; after-victory
enemy cleanup/ally staging is explicitly deferred. Persistent ghost silhouettes
are still unresolved: the tested knockback caches are fresh. The latest request
for a rotating job carousel supersedes the earlier static-management choice.

Do not rebuild the shipping group or launch into the user's TiEmu before review.
It still runs the requested FCJ4 group; no keys/restart were sent. The new banks
must never be mixed individually into that session. Recheck TTPack/heap/costs
after review; earlier size/timing claims below are historical. No public push.

**Previous working-tree review:** [CHARGE.md](../../campaign/CHARGE.md). All eight Archer Charges
have 48 original preview/initial-CT fixtures, each replayed twice. The actual
PC/68000 evaluator and scheduler checks pass; bare-hand power and the order of
Charging/zodiac rounding are corrected. Long action lists scroll safely in the
existing buffers. **Five-row scrolling is approved**; its requested continuation
indicators await review at `x/charge/scroll-indicators-review.png`. Do not ship
or build further presentation on those indicators until approved. The
working bank is FCJ4 (rejects the old power-as-CT-index engine); descriptors and
management stay FCD2/FMG2. At the user's request, `x/fftcampaign.89g` was rebuilt
for manual TiEmu review: 33 variables, 430,593 bytes, matching FCJ4 programs/banks
and archive flags verified. This is not visual approval; the FCJ3 measurements
below remain the previous validated checkpoint. All 45 prior replays keep
their frame counts/screens/states/saves. Mandalia's source scenario/ENTD and its
remaining action/unit-count constraints are recorded in CHARGE.md.

**User review follow-up:** five-row scrolling is approved; the user requested
above/below indicators. The cached triangles are prepared at
`x/charge/scroll-indicators-review.png` and await approval. The user subsequently
requested removing the white backing and keeping the bottom arrow inside the
frame: backings are removed and the bottom arrow is raised one pixel. Updated
first/middle/last cache pixels match PC/68000, hash `276A2090`; the updated
comparison remains pinned as **Décision** in ti-view. All 45 existing native
replays and the 48 Charge fixtures pass. Do not replace the user's live TiEmu
session: it is theirs after the requested FCJ4 campaign launch. The package has
not been rebuilt with indicators. [history/campaign/CORE_STATUS.md](CORE_STATUS.md) is the current
completion checklist. `tools/mandalia_preflight.py` reads the original deployment
table and disc: four player slots + eight ENTD records = twelve declared maximum;
full Mandalia conditional deployment remains to observe before changing NUNIT.

**2026-10-22 continuation (working-tree changes):** read [ABILITIES.md](../../campaign/ABILITIES.md).
Core step 3 now has its shared catalogue, source-ID battle migration and modular
evaluator for the existing encounters. `ffcj` is FCJ3 (512 source entries, 224
packed sets and normalized execution records); descriptors are FCD2; `ffmg` is
FMG2 (32-byte job records, names/lists/costs from the catalogue). Battle IDs and
learned action bits are 16-bit. Unimplemented actions stay unavailable and their
learned bits survive. This does not implement all FFT formula families.

27 campaign + 18 opening/scene PC/68000 replays pass, including the new Phoenix
Down ID/bit-position save replay. A separate 29,391-frame audit preserves every
pixel and logical state after canonicalizing only the changed ID representation.
No regression reference was refreshed. The native group has 33 variables,
430,437 bytes. The uncompressed battle is 63,427 bytes (1,509 bytes of TTPack
margin). Six modules: AI, TURN, SCREENS, BEATS, SAVE, FORMULA. Generation runs
with SAVE; stats stay resident; AI evaluates locally without evicting its image.
The matched 9,500-frame profile adds about 0.2% mean cycles; old budget overruns
remain (details and raw local evidence in ABILITIES.md / x/id-migration).

User remarks have regressions: 20 generic careers, not 160; KO counters 3..0
survive both save paths and return with full HP/MP; only crystal/chest/gone units
leave. Ramza's 51 versus the original capture's 52 comes from different raw HP
(0x07C272 versus 0x07E86D); both round-trip and display correctly. No +1 was added.

The user's "continue" was taken as authorization to finish the core migration.
Do not re-ask the old scope question. Next: source-check the additional formula
families needed by Chapter I and extract Mandalia as data. Previous visual
approval remains pending at `x/core-review/pending-review.png`; this migration
preserves those pixels. An isolated Titanium AMS 3.10 run of the archived group reaches playable
Gariland through `fftstory(99)`; see `x/id-migration/tiemu/handoff-ready.png`.
The first launch command was missed during transfer; retry after confirmed HOME
readiness passed. The user's live emulator was untouched. No public push.

## Next families (2026-11-03)

Full remaining inventory and planning estimate: [CORE_RSM_REMAINING.md](../../campaign/CORE_RSM_REMAINING.md).
For20 generic jobs,35 R/S/M IDs remain:12 reactions,18 supports and5 movement
benefit/discovery capabilities. BlockA delivered15. Continue with blockB17,
then C12 and D6; the final broader-core/Mime/budget checkpoint is separate.
The earlier50..90-hour R/S/M estimate described all50 missing IDs before blockA;
it is not a fresh remaining-hours estimate.201/201 action entries is not
whole-core completion.

All201 generic action entries are enabled, including Jump under the explicitly
accepted same-layer terrain simplification. Jump is no longer user-deferred.
PA/MA/Speed Save, critical HP/MP/Quick and self-status Regenerator/Dragon Spirit/
Caution, Brave Up/Faith Up/Sunken State, Counter Tackle/Counter Flood and
Absorb Used MP now work. The user requested larger coherent batches because
one-family-at-a-time delivery was taking too long, then requested further
consolidation. Follow the FOUR delivery blocks in CORE_RSM_REMAINING.md:
A movement/terrain (15 IDs), B equipment/progression (17), C combat (12),
D discovery/monsters (6), then final broader-core/Mime/budget integration.
BlockA is complete. Begin blockB: all eight Equip permissions, Two Hands,
in-battle Equip Change, EXP/JP supports, four movement benefits and Gilgame Heart. The ten
technical units are internal steps, not ten required user handoffs. Finish
the active block with its interactions and affected checks; capacity work
belongs with that block. Do not revert to the three immediate reaction
candidates or the superseded ten-delivery-batch plan.
Read CORE_COUNTER_REACTIONS.md for the implementation checkpoint;
CORE_LANCER_JUMP.md explains FMD2 reconstruction.

## Adding an action family (recipe, 2026-11-01)

Remaining disabled generic entries: none (201/201). Jump uses the user-authorized
same-layer native policy, documented in CORE_LANCER_JUMP.md. Recent examples to copy: CORE_MATH.md, CORE_THROW.md, CORE_FLOAT.md, CORE_ALLEGIANCE.md, CORE_PERFORMANCE.md, CORE_DRAW_OUT.md, CORE_LINE.md, CORE_SECRET_FIST.md, CORE_GEOMANCY.md, CORE_GIL.md, CORE_STEAL_EQUIP.md,
CORE_MP_BREAK.md, CORE_EQUIP_BREAKS.md.

1. **Source rules**: read the formula and its helpers in `sources/fft_decomp/src/battle/`
   (a clone of github.com/adamrt/fft_decomp; `target/battle.yaml` lists the formulas by
   address). Dump the records: `surface_data.battle.Disc(...).at(ABILITY_RANGE+14*id,14)`.
2. **Record**: a `*_record(r)` in `tools/common_tables.py` that accepts only the exact bytes
   seen, a branch in `battle_records` keeping the source formula id; a new kind in `fft.h`'s
   AB_ enum if no existing one fits. Rebuild `campaign/data/ffcj.89y` **and**
   `make -C ../opening data/ffcj.89y` (`cell` loads the opening's copy).
3. **Engine**: COMMAND (`command.inc`: rolls, `st.hit`/`st.dmg`), the evaluator (`formula.inc`:
   forecast hit/amount; `formula_call` in `fft.c` routes 0x25..0x2c to FORMULA), ACTION's
   commit (`action_resolve.inc`), numbers (`numbers.inc`) and forecast (`forecast_text.inc`).
   New physical percents usually reuse `charge_query` -> `punch_strike` (its formula mask).
   The scalar AI rejects new kinds in `ai_score` unless the family is scored.
4. **Oracle**: `tools/<family>_oracle.py`, copied from the nearest one (`steal_equip_oracle.py`):
   runs the original formula + finalizer under unicorn on profiles, writes
   `campaign/x/core-<family>/oracle/source.h` (gitignored, rebuilt by make).
5. **Native test**: `campaign/check_<family>.c` (profiles vs the oracle, a production action,
   forecast, reach, Silence/Frog gates, AI policy) and `check_<family>.py` (copy
   `check_steal_equip.py`). The label passed to `trial()` must equal the one the C prints.
   Makefile target `core-<family>-check`; add the suite name to `SUITES` in `closure.py`.
6. **Room**: `tools/headroom.sh` (after rebuilding the banks) prints the TTPack input, the
   headroom and the zone; `tools/resident_sizes.sh before.txt` / `after.txt` and a diff show
   which resident functions grew. `module.py`'s output line lists the 18 image sizes
   (order: AI TURN SCREENS BEATS SAVE FORMULA AI_SETUP RESULTS PARTY ACTION COMMAND RESPONSE
   TARGETS AREA_AI AREA_UI NUMBERS ORDER PERFORMANCE); the zone is the largest.
7. **Verify**: `make core-<family>-check` (PC = sanitizers = 68000), then
   select direct callers with CORE_TESTING.md and `python closure.py SUITES -j 12`.
   `--all` explicitly runs the full76-suite census. Catalogue-driven `actions`
   can change; restore only the new normalized records in an isolated control
   to distinguish data additions from regressions.
8. **Docs**: `CORE_<FAMILY>.md` (source behavior, implementation, room, not modelled,
   evidence), the "Current addition" block of README/ENGINE/HANDOVER/CORE_ROADMAP/CORE_AUDIT
   (the previous one becomes "Historical"), `CORE_TESTING.md`,
   `.claude/skills/ti-port-ps1/reference/fft-job-actions.md`.

Pitfalls met:
- Throw uses archived item-command IDs512..639, not new source learning IDs.
  FCJC has640 normalized records but still512 source primary/name entries.
  Eighty item records execute;12 source selectors require an actual item. Skillset20
  puts Ball at learned bit1, not type-table index11. Use `known(who,255)` for a
  one-pass count, and do not overflow the fixed17-entry AI candidate list.
- ABI56's former unused opening_after slot binds pure resident can_use. All
  executing images call it without loading another image. TARGETS6/7/8/10 own
  Attack range/path/reach/aim, PARTY14 cold scenario finish. Never call their
  resident loader wrappers while an image is executing; use local bodies there.
- New target rejection controls must use still-gated Jump formula0x62, not
  Throw0x63. Physical evasion retains all four source stages/draws and keeps
  the third-product remainder until the class factor; premature rounding loses
  a percentage point. Throw's larger generic-menu/range picture is checked,
  but cold-overlay/full-frame budgets remain open (see the paired control).
- Float uses canonical bit0x40 in status byte2 (id17); Reraise is bit0x20.
  CORE_NAV_FLOAT=4 is a search policy, not an equipped movement ability. It
  masks water/cost3 tags once per search without invalidating geometric edges.
  The old invalid-search flag witness is now8. Existing normal water entry
  uses the inherited adaptation; do not assert its source control as native
  equality. Float's12 original adjacent moves match both queue modes exactly.
  Raw variable size excludes the two-byte length prefix counted in TTPack input.
- COMMAND0 now receives cast_actor/cast_ref/cast_ability from ModCtx's transient
  union. It returns4 on rejection before changing State. Do not seed the old
  State.formula request instead. Native can_use is now the pure resident
  callback (ABI56); PERFORMANCE5 retains its compatibility query entry. Neither
  path may load another image from inside an executing image.
- Charm/Invite commits use PERFORMANCE7/8 even though the magic-status bitmap
  includes their formulas. Other status batches still use FORMULA12. Return
  before loading a new image; the source rule is shared across these paths.
- Unit.allegiance occupies former byte73 padding; do not append another byte
  and accidentally grow the112-byte native stride. Current camp drives targeting
  and AI, permanent camp drives items/victory/roster, original spawn camp drives
  the fixed enemy-level bonus. Gil uses current camp in the original; do not
  replace every team query mechanically. Charm restores camp on cure/expiry/
  damage/KO; Invite remains permanent and uses AI until the next battle.
- FCJB appends416 byte rows for Invite/Charm immunity of160 jobs and256 items;
  flags1/2 are read from live job/equipment without a new RAM cache. Old shorter
  catalogues reject. The two producer rows plus this tail are the only changes.
- Party compaction must remap live Unit.slot values. Newly invited actors get a
  slot only after a successful bounded roster append; repeated saves must not
  duplicate them, remove another identity or overwrite a full16-member roster.
- Current archive shards are62018/62010 bytes, each bounded by64000.
  Both archive and resident budgets remain constrained (CORE_LANCER_JUMP.md); do not
  expand either limit silently. All non-Jump generic entries are enabled.
  Jump12 is enabled with same-layer targeting; R/S/M and wider production gates remain open.
- Song/Dance orders use PERFORMANCE3, not COMMAND3; their resource/stat/status
  commits use PERFORMANCE7/8. No image can call the loader while executing.
  A due performance reloads its period even if Don't Act skips that pulse;
  Stop freezes the period. Movement retains it. Quick interrupts only after
  the complete frozen area action has settled.
- Capacity tests use thirteen native slots. Original performance geometry has
  eleven actors: explicitly hide the two extra slots, rather than reading past
  the fixture or changing original masks. Target rejection controls must use
  a still-gated formula (Jump0x62), not enabled Throw0x63,0x29 or0x1c.
- Bootstrap allocation failure must reach the separately compiled image:
  check_core_boundaries uses a C allocator hook in ti-cycles' synthetic ROM
  table, restored after initialization. A resident malloc macro cannot inject
  an image allocation failure. This hook is a headless checker only.
- Draw Out rolls katana loss before each target; the last staged value wins,
  and a late invalid-target finalizer clears it. No hit cancels all losses.
  Formula0x20's random status is frozen beside the bounded damage; do not
  recompute it at impact or charge an HP payload to MP.
- Shared module builds do not inherit the resident's FFT_CAMPAIGN_FLOW define.
  SCREENS11 receives that build policy explicitly in CoreBoot. Loading files
  from an image must not trigger resident callbacks that load another image.
- Native rt_save defers the actual VAT write until AMS return. A checker which
  inspects persistent bytes must flush that private pending write first;
  ordinary live inventory changes must still precede persistence.
- Linear footprints are based at the caster; commands use cardinal selectors,
  while the pure source query permits two rays for a diagonal reference. Keep
  victims and displayed panels on the same predicate; an opposite origin floor
  can be selected even though the actual caster panel is excluded.
- Linear formula preparation is nearest-first, stable by slot on ties. Do not
  reuse radial centre pruning across origins: the direction changes. Earth
  Slash ignores evasion but still rolls critical/amount before nullification,
  then a proc roll on non-null results despite an empty status set.
- The final radial loop retains a monotonic slot cursor; only lines need
  distance ranking. Do not add repeated from-zero scans to ordinary batches.
- Only a sole line victim prepares scalar push; act_start clears it for every
  other owned batch. Avoid repeating formula/element guards inside commit:
  the redundant checks grew the largest image and overflowed the Talk carrier.
- Secret Fist calls physical evasion in the source, but its flags4=0 bypasses
  evade multipliers and draws. Read the retail flag before enabling AF_EVADE.
- Share its MA-based physical modifiers in magic_xa; a separate resident
  evaluator overflowed renderer/Talk test carriers. PARTY13 now groups ordinary
  cold setup (ABI50), preserving unit/bag/funds/save/story order.
- Geomancy needs FGS2 source surface tails; historical FGS1 fixtures intentionally
  disable that family. FCJB appends its64-byte surface mapping; rebuild both
  chapter descriptors and opening catalogue when changing these formats.
- Native check tables can exceed the per-variable limit. Split carriers without
  dropping assertions and recombine their rolling digests (check_geomancy.py).
- Reset an AI ability's best candidate before any early area dispatch. Evaluate
  terrain availability at candidate origins, not only at the starting tile.
  Rejected origins consume the scan budget. General eligibility is checked at
  setup; the per-origin terrain check uses pure magic_heal query4 (167456
  cycles for64 rejected origins, versus294256 through repeated can_use).
- Module images have no `memcpy` (no array initialisers in module code) and no 32-bit
  division (`__udivsi3`): keep module arithmetic 16-bit when the range allows.
- Keep about 250 bytes of production headroom: some 68000 test binaries (area-impact) are
  larger than production and overflow first.
- A module cannot call another one; code needed by two images is compiled into both, or
  stays resident, or the result travels through `ModCtx`/`st`.
- tigcc cuts `-o` at the first dot of the whole path (a `tmp.XXXX` directory sends the
  binary to `/tmp/tmp.89z`).
- `ti-cycles` does not emulate AMS `strcmp`: compare strings by hand in 68000 tests.

## Where we want to go

The user's goal is a **"core" milestone**: one battle engine, one management-menu engine, one
scene engine, a world map and a campaign save, shared by every chapter. Chapters hold **only
data** (maps, scenes, descriptors). Titanium only, engine plus PIC modules. Once the core is
done, the next step is to **rip every Chapter I map and scene** as data.

The battle engine will grow a lot (many FFT jobs and abilities missing), so program size and
RAM are permanent constraints, not one-off problems (see "Limits").

## Initial session results (committed and pushed before this continuation)

| Commit | What |
|---|---|
| `579469c` | M4: one battle program `fftbat` plays every chapter (`fftbat(100+door)` Orbonne, `fftbat(200+door)` Gariland) |
| `f584d25`, `d1097c1` | Campaign save `ffsave` (now FSV2, `save.h`), shared by every program |
| `d6c09ad`, `7baa225` | Management menus `fftmng` (bank `ffmg`, `tools/management_data.py`) |
| `cb6c7ea`, `c4de233`, `13659e8`, `f5deb7d` | World map `fftmap` (bank `ffwm`, `tools/world_assets.py`), save keeps the location, motifs on land and sea |
| `d7dda58`, `cda534e` | One Status page for every chapter, with job names |
| `6ae104f` | Jobs and items shared by FFT id across chapters (bank `ffcj`, `tools/common_tables.py`) |
| `dba2fbc` | Battles take the player's party from the save |

The chain, `launcher.c` (`fftstory`): `fftscn(0)`, `fftbat(100)`, `fftscn(1)`, `fftbat(200)`,
then a loop on `fftmap()`, which returns 0 (quit), 1 (open `fftmng`) or a battle door (run
`fftbat`). It resumes after the last saved victory. `fftstory(1)` starts a new game; door 99
is the test chain.

TiEmu (Titanium) was checked once at the end:
- a full Gariland victory followed by door 216;
- a job change in `fftmng` that persists;
- the map loop: travel to Mandalia, the menus, then back, resuming at Mandalia.

## Decisions the user made (do not re-ask)

- Management menus: **layout A, no animation**. Four actions: Placer les capacités, Équiper,
  Apprendre, Changer de métier. All **20 generic jobs**.
- World map: **simplified geography** (land and sea from the original texture, without the
  parchment's lines and lettering), travel, menus, enter a location. Then "un peu de motif"
  (sparse land stipple, sea waves, checkered shallows, black coast).
- One Status page for all chapters (Orbonne's text page and Gariland's page are unified).

## Open items

1. **Visual validation pending.** The user has not yet approved the screens of `fftmng`, of
   `fftmap` (with motifs) or of the unified Status page. Show before/after images and get an
   OK before building more on them.
2. **Step 3 baseline done: source IDs, sixteen action bits and modular evaluation.**
   - All 512 catalogue entries and 224 skill sets are available as data.
   - Existing encounters use source IDs; sixteen action bits survive saves.
   - Formula evaluation lives in FORMULA and locally in AI, never overlaid during
     an executing AI call. Enabling more actions still requires source checks.
   - Keep the real native size and frame measurements in ABILITIES.md current.
3. After the core: rip Chapter I's maps and scenes. `world_assets.py STORY` lists which
   location shows after which story flag, and the battle door it enters.

## Architecture in one page

**Battle engine `fft.c`**
- `FFT_CHAPTER` builds read a descriptor `cdesc`/`CD(field)` (`tools/chapter_desc.py`
  generates `chapter.h`).
- PIC modules live in the bank `ffbm` (`tools/module.py`): MOD_AI 0, TURN 1, SCREENS 2,
  BEATS 3, SAVE 4, FORMULA 5.
  - Their context is `ModCtx` in `module.h`. A new core function a module needs goes there.
  - Parts are marked `MOD_PART(k)` / `MOD_CORE`.

**Campaign save `save.h` (FSV2)**
- Big-endian, FFT's own ids everywhere.
- Header and inventory: 256 story flags, `n`, `loc` (location id + 1), `inv[256]`.
- 16 `SaveUnit` records of 176 bytes:
  - job, gfx (0xFF none), type (0 male, 1 female, 2 Ramza), name, level, exp, brave, faith,
    zodiac;
  - secondary, raw[5][3], eq[5] (0 none), reaction, support, movement;
  - jp[20], tjp[20], learned[20][3].
- Learned bit = `0x800000 >> pos`: positions 0..15 are actions, 16..21 are
  reactions/supports/movement.
- Battle side: `save.inc` (`save_campaign`, `save_party`, `party_update`, `party_load`) runs as
  the SAVE module.

**Descriptor fields added this session**
- `PARTY`: bit 1 writes the party at the victory, bit 2 reads it at the start; test door 70
  reads it too.
- `WON` (flag + 1), `LOCATION` (id + 1).
- `BAG_ITEM`, `RSM_POS`: remaining chapter mappings. `SET_POS` / `SET_ID` are legacy
  extraction fields; the active battle reads source sets directly. FCD2 adds
  descriptor-local 28-byte unit definitions and RNG draw masks (`DRAW_BASIC`).
- `DEFEND_ID`, `EQUIP_CHANGE_ID`, `EQUIP_CHANGE_POS`.

**Descriptor fields removed**
- Now in `ffcj`: STATUS, JOBS, ITEMS, NJOB, NITEM, JOB_ID, JOB_NAME, WEAPON_RANGE, SHIELD_EVADE.

**Banks** (built from the local disc, **never committed**)

| Bank | Built by | Contents |
|---|---|---|
| `ffcj` | `common_tables.py` | "FCJ5", 39,610 bytes: Job[160] internal records (20 generic careers), job names/skill sets, Item[256], all ability metadata and packed skill sets. Written to both `opening/data` and `campaign/data`; see ABILITIES.md. |
| `ffmg` | `management_data.py` | "FMG2", 41,231 bytes: 21 job records of 32 bytes (careers 0..19, Ramza at 20), items, icons, 41 sprites, 41 portraits, font, generic names. Ability/set names, lists and costs come from ffcj. |
| `ffwm` | `world_assets.py` | "FWM3", 33,218 bytes: compressed 8-row source-texture strips, five reused idle poses, 43 locations, 48 routes and the story list; 16,652 decoded bytes. |

## Discoveries (verified, save the time)

**Disc tables**
- Do not scan blindly: use the names in the public decomp **adamrt/fft_decomp** (GitHub).
- `WORLD/WLDCORE.BIN` is loaded at 0x80067000.
  - The locations' dots are at 0x2DDFC.
  - The route table is at 0x2E008.
  - A map position + (263, 186) is the texture pixel.
- `WORLD/WORLD.BIN` 0x8E1A0: the location names.
- Name lists in `BATTLE.BIN`: jobs 0xFAD41, items 0xFB2C3, abilities 0xFCB88, skill sets 0xFE93A.
- `WORLD/WLDTEX.TM2`: 2048-byte sectors, each a 12-byte header then 1010 words.
  - It holds four 8-bit pieces, each starting with its palette.
  - The pieces' heights are uneven (241 vs 242 rows): crop them.
  - Each piece's first 8 columns are not map.
  - Route ends can be 2 px off their location (Bariaus Hill): the check allows 3 px.

**Engine**
- Ramza keeps sprite 40 and `UG_RAMZA` in every job.
- Move is 5 with Battle Boots: this is not a bug in the management test.
- A unit's job and equipment are now FFT ids, so Gariland's state hashes changed. This was
  expected: the references `open_m3.json` and `camp_m3.json` were updated.
- The `Item` layout (26 bytes) is asserted in three places that must change together:
  - `opening/opening.inc`;
  - `tools/campaign_assets.py`;
  - `tools/common_tables.py`.
- The `font` symbol clashes with `rt_ti.c` (hence `menu_font`). TI builds of the menus and the
  map need `tilemap.a` in the link.
- The contour tables in `water_dump` need `--attach`.

## Limits (lasting)

- **TTPack input limit: 64,936 bytes. `fftbat` is 63,427 bytes: 1,509 bytes left.**
  - Every new feature goes into a module (`ffbm`) or into data, not into the core.
  - Measure the size after every change.
- RAM: the Titanium has ~188 KB free, and Gariland already needs ~183 KB. Prefer archived data
  read in place. Plan overlays and split programs for growth.
- Modules sit one at a time in `MOD_ZONE`, sized by the largest module image. A large formula
  interpreter raises that zone: check it.

## How to verify

```sh
export PATH=$PWD/tools/bin:$PATH
make -C games/fft/opening assets check      # 12 + 6 replays
make -C games/fft/campaign assets           # needs the local disc
make -C games/fft/campaign check bundle     # 27 cases incl. won, party, wide, manage, worldmap
make -C games/fft/campaign save-test manage-test map-test
```

- A change counts as done when the PC tests and the PC/TI replays (ti-cycles) pass, with
  checksums equal to the references.
- If a reference changes, it must be a deliberate, explained change.
- The previous agent's wrapper (`verify.sh` rebuilding both chapters) was in its scratchpad
  and is not in the repo: use the make targets above.
- TiEmu is used last, once per milestone: Xvfb `:99`, and `ti-run` with a clean `.sav`.

## Do not

- Keep new mechanics modular: only 1,509 bytes of TTPack margin remain.
- Do not commit anything derived from the disc (`*.bin` banks, sprites, texts).
- Do not build on an unvalidated visual change. Show side-by-side images first. Identical output
  needs no validation.
- Do not animate the management menus. Do not re-ask the decisions listed above.
- Do not write asm without asking the user. Do not use TiEmu before PC tests and ti-cycles.
- Do not use `pkill -f` with a pattern that matches your own command (it killed the scan
  itself). Never start or kill `kwin_x11` for Xvfb captures: it broke the user's desktop.
- Do not scan the disc by brute force for tables (false positives): find them by name in the
  decomp.
- Do not reintroduce per-chapter tables (jobs, items, Status) or `FFT_OPENING`-style `#if`s:
  chapter differences belong in the descriptor.
- Do not change Gariland's bit-identity silently. Its replays are the regression net.

## Working with the user

- Reply in French with correct accents; files, code and commits stay in English.
- Commits: Conventional Commits, one concern per commit, on this branch, then push
  (`ti-commit` skill).
- The user prefers short questions with options and sometimes answers with a free scope instead.
  Do not ask more than needed.
