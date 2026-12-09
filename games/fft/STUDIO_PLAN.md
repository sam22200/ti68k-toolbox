# FFT on the TI-89: the ISO extractor, the Studio and the budget ledger (plan, 2026-12-04)

What is left between today's playable Chapter I base and a game other people can install:
**a deterministic extractor** (a player gives their own PS1 disc, gets every TI-89 data file
we ship); **a map extractor and a scene extractor run as services** that the user supervises
through a web client and that a Claude Code session can drive and monitor, so the
intelligence costs no API fees; **a try-in-the-game loop** that puts a choice in the real game
in about a minute; **a PS1-versus-TI scene automaton** that plays the original and our port
side by side; the remaining **map and scene rips**; the **effects**; a real **QA pass**; and a
**per-chapter budget ledger** that says at every step how much margin is left for extra effects
and sprite poses.

Inputs: the user's specification *FFT TI-89 Map Studio* v1.0 (2026-10-19) and its annexe
*Scene Editor* (`~/Desktop/FFT_TI89_Studio_Specification_Maps_et_Scenes.pdf`, not in git),
summarised in section 3; the measured Chapter I inventory (`campaign/PACK1_INVENTORY.md` §9);
the existing extraction skills (`fft-assets`, `fft-map-extraction`, `effect-to-ti.md`); the P0
audits (`studio/THIRD_PARTY_AUDIT.md`, `studio/SCENE_FORMAT_AUDIT.md`).

## 1. Non-negotiables

1. **We ship no Square data.** The release is: the engine `.89z`/core code, the extractor, the
   decision manifest. Every byte that comes from the disc is produced on the player's machine.
2. **Deterministic.** The extractor checks the disc image's hash (the USA release we work from),
   then produces files whose hashes equal the reference hashes committed in the repository.
   No LLM or network call in extraction. Intelligence (proposals, triage, review) comes from a
   Claude Code session driving the services, never from a paid API built into them.
3. **One source of truth per map and per scene**: a structured model (tiles, surfaces, groups,
   materials, sprite references; events, tracks, shots), not four independent pictures.
4. **Human in the loop, decisions as data.** The services propose; the user corrects and
   locks. Every approved choice (orientation kept, wall dropped, palette threshold, pose kept,
   crop, shot, effect adaptation) is a committed, versioned record the extractor replays.
   A skill explains *how* to make and read those records; it never *is* the record.
5. **Byte counts come from the real serializer**, never from an estimate, wherever a number is
   shown as measured (Studio counters, ledger, cards).
6. The project's two hard constraints still rule: performance (360k cycles a frame, the
   guard's heap rule, `FFT_CORE_DEPTH_MAX`), then visibility (outlines, four greys).

## 2. Where we stand

**Exists and works**

- Disc readers and converters in `games/fft/tools/` (344 scripts): maps (`extract.py`, the
  approved C2 treatment, banded LZSA1 views), actors and blades (`common_actors.py`,
  `weapons.py`), portraits, UI, text, shops, world map, flow and story scenes, effects as
  recorded programs (`campaign/effects.json`, `COMBAT_FX.md`).
- Some decisions are already data: `extract.PROPS_DROPPED`, `KEEP_UNDERSIDE`,
  `campaign/packages/chapter-01.json`, `effects.json`.
- Machines that can be driven and read without a screen: `psxrun.py` (the original, headless:
  key scripts per frame, save states, RAM traces and dumps, VRAM, screenshots), `ti3ds-pc`
  (the shipped packages on real AMS: `/script` keys, `/mem`, `/screen.png`, states),
  `ti-cycles` (the 68000 binary: cycles per zone, screen from memory, films), TiEmu with
  `ti-mem` and `fftmem.py`.
- Review tooling: `ti-view` (LAN dashboard, cards, `--decision` markers), side-by-side
  renders (`cosmetic_prop_review.py`, `preview_scenery.c`).
- **The effect pipeline already does, for one effect, what the Studio must do for maps and
  scenes** (skill `fft-assets`, `references/effect-to-ti.md`): decoders of the disc's effect
  files (`effect_mesh.py`, `effect_anim.py`, `effect_program.py`), a decision record per
  effect (`effect_manifest.py`, `campaign/effects.json`), the original filmed headless in a
  real Gariland battle from a save state and cached (`effect_film_ps1.py`), the decision
  tile with both panels on the real terrain (`effect_review.py`), and the PS1-left/TI-right
  reel with bytes and fps (`swordart_gif.py`). Sections 5 and 7 generalise these tools
  rather than writing new ones.
- Measurement: `pack1_inventory.py`, `map_budget.py`, `depth_budget.py`, `make packages`.

**Gaps**

- **The loop from the ISO is not closed.** Nothing proves yet that an empty clone plus the disc
  gives back today's files byte for byte. Some generated banks had no make rule at all
  (`ffca`, `ffcb`, `ffcw`: patched by `tools/lzsa1_data.py` on 2026-12-04).
- **The engine still compiles disc-derived headers** (`weapons.h`,
  `campaign/data/slot_icons.h`, the `map.h`/`battle.h` family...). Plan: move that data into
  archived `.89y` descriptors (the direction `chapter_desc.py` already took), P1.3.
- Decisions are scattered: Python constants, Makefile arguments, skill prose, memories.
  Scene facts are partly hard-wired in C and Python (`beats.inc:100-101`,
  `opening_assets.py:246`, `opening.inc`), where the Studio cannot edit them.
- No service a client or Claude can drive; review today is one script and one PNG at a time.

## 3. The user's specification, condensed

**Map Studio** (v1.0): structured map model; four orientations 0/90/180/270 synchronised;
classification of surfaces and objects with a confidence score, low-confidence areas listed;
selection by semantic group by default, by tile/surface on Alt+click, multi and rectangle
selection; group actions (material, sprites, contrast, merge/split, rename, lock); a
categorised sprite bank with stable IDs; a deterministic reuse proposer (exact duplicates,
allowed symmetries/palettes, similarity, *marginal* cost after compression) with three
profiles (max fidelity, balance, min memory) and A/B comparison; byte counters before/after
every action from the real export; a true 160x100 preview; export of map, sprite refs,
tactical data and memory report. Versioned JSON while editing, a compact export distinct
from it. Out of scope: water animation, new maps, a full gameplay editor, an embedded LLM,
45-degree rotations, fully automatic output.

**Scene Editor** (annexe): one application, two modules sharing the bank, characters,
terrain, TI preview, memory accounting and export. For each scene and shot, the **four
original PS1 orientations** as references (rendered from the data or the original; a
reconstructed view is labelled, never passed off as a capture). The TI scene may use one
fixed shot. A player (play/pause/step/event-step/scrub), tracks (camera, actors, animations,
dialogue, effects, annotations), stable event IDs, PS1/TI sync by narrative anchors.
Annotations by instant/interval/event with category and status, exported as a **correction
package** an agent applies locally (patch proposal, preview, before/after with byte delta,
accept/reject, undo). Scenery edits open in the Map Editor; explicit scene variants.
Simplification modes (fixed shot, recropped, a few shots, complex). The scene script format
question (A native / B interpreted / C compiled) is answered by measurement (section 8).

**Versus shot** (the user, 2026-12-06; PSX QA, Orbonne's intro item 3b): where two camps
talk across the map, or two speakers stand too far apart for one 160x100 shot, the original
pans between them; the TI can instead cut to a **VS screen** in the manner of Advance Wars on
the GBA: the two sides face each other, each with its speaker's portrait and name, split by a
"VS" band, the dialogue running underneath. In the Scene Editor the user marks it on the
timeline ("a VS here", an instant or an interval, the two sides chosen from the scene's
actors or camps), exactly like an annotation, and Claude can propose one where the automaton
finds two speakers out of frame. It is a TI-only shot: labelled as such against the PS1
reference, an explicit scene variant, its bytes counted like any other (portraits from the
shared bank, never a copy). The alternative the same item named -- a scroll from one camp to
the other and back to the speaker -- stays available as a camera track.

**Where this plan departs from the spec, and why**

- *Architecture*: client-server instead of a desktop app (Tauri or a GaneshaDX extension).
  A Python service on our pipeline serves a web client (the user) and a CLI (Claude); the
  TI preview and byte counters are our real renderer and serializer. GaneshaDX is GPL-3.0
  and C#-only, so it is read as a format reference, not extended (`THIRD_PARTY_AUDIT.md`).
- *AI*: no classifier model and no API key. "Intelligence" is a Claude Code session using
  the service's CLI: it reads state, proposes decisions, runs try-in-game, reads results.
  Deterministic grouping (connectivity, texture, height, the disc's own terrain types)
  comes first and is measured on real maps.

## 4. Architecture

```
                         +------------------ fft-studio server (Python, local/LAN) ------------------+
 player's disc --------> | reader -> model (map | scene) -> transform -> export (.89y + memory report)  |
                         |    ^            ^                      |                                    |
                         |    |       manifest/ (decisions)       +--> try-in-game runner              |
                         |    |                                   |     (make, ti-cycles, ti3ds-pc)    |
                         |  psxrun (the original, headless)       +--> scene automaton (PS1 vs TI)     |
                         |  job queue, event stream, logs, state, renders                              |
                         +---------------------------------------------------------------------------+
                               ^ HTTP + events                       ^ same API
                        web client (the user)                 `fft-studio` CLI (Claude, scripts, make)
```

- `fft-extract DISC OUT/` is the player's single command: no server, no UI, the same
  transform code path, so every build exercises it.
- The **manifest** (`games/fft/manifest/`): one JSON per map, scene, actor/pose set, effect
  and chapter pack, schema-versioned. Each decision carries its state (`proposed` by Claude or
  the automatic pass, `approved` or `locked` by the user), author, date, the review picture's
  hash. Automatic passes never touch a locked record.
- **Golden hashes** (`manifest/golden.json`, `tools/golden.py write|check`): every output's
  SHA-256 for the reference disc, plus the toolchain (Python, numpy, Pillow, the `lzsa`, `zx0`
  and `ttbin2oth` binaries). A toolchain change regenerates golden through review only.
- **Engine free of disc data**: every disc-derived table the core compiles today moves into
  an archived descriptor read at load, each move charged to the ledger and the heap rule.

## 5. The extraction services: client-server, driven by the user and by Claude

One server process (`fft-studio serve`), two modules: the **map extractor** and the **scene
extractor**. They share the model store, the sprite bank, the TI preview renderer, the memory
accounting and the export. Two clients use the same API: the web client (the user's views,
selections, annotations) and the `fft-studio` CLI (Claude Code, `make`, scripts). No feature
exists only in the web client: anything the user can click, Claude can call.

**API surface** (JSON over HTTP, as `ti3ds-pc` and `ti-view` already do)

| Area | Examples |
|---|---|
| Model | `GET /maps`, `GET /maps/<id>` (tiles, surfaces, groups, confidence), `GET /scenes/<id>` (events, tracks, shots) |
| Decisions | `POST /decisions` (proposed by Claude, approved/locked by the user), `GET /decisions?state=proposed`, undo/redo history |
| Renders | `GET /render/ps1?map=&view=&frame=` and `GET /render/ti?...` (PNG, the real TI renderer), side-by-side and overlay |
| Jobs | `POST /jobs` (extract, export, try-in-game, scene-compare), `GET /jobs/<id>` (state, result, artefacts) |
| Monitoring | `GET /events` (server-sent events; the same stream appended to `x/studio/events.jsonl`), `GET /jobs/<id>/log`, `GET /machines` (psxrun, ti3ds-pc, ti-cycles in use) |
| Memory | live RAM of the running TI image through ti3ds-pc `/mem` and `fftmem.py` fields; PS1 RAM through psxrun traces and dumps |
| Budget | `GET /budget` (the ledger), `GET /budget/delta?decision=` (what a choice costs, from the real export) |

**How Claude drives it without API costs**: a Claude Code session runs `fft-studio` commands
(`fft-studio maps`, `fft-studio propose --map 056 ...`, `fft-studio try <decision>`,
`fft-studio wait <job>`, `fft-studio events --follow`), reads JSON results, logs, RAM fields
and, only when the look is under review, a PNG. A skill (`fft-studio`, written with P2)
documents the commands and the review protocol. Claude's decisions land as `proposed`; only
the user approves or locks.

**Reuse, not rewrite**: the map module's PS1 reference starts from the effect pipeline's
battle filming (`effect_film_ps1.py`: the original at a chosen battle moment, from a state,
cached) and its decision tile (`effect_review.py`, both panels on the real terrain); its
decision records follow `effect_manifest.py`; the scene module plays a scene's effect
instructions with the effects' recorded programs. Effects become the services' third
module (Track E) on the same API.

**Event-first monitoring** (the project's rule: logs and memory over screenshots): every job
emits typed events (`job.started`, `export.bytes`, `gate.depth`, `gate.cycles`, `try.screen`,
`compare.anchor`, `job.failed` with the failing rule). A screenshot is an artefact a job
returns, never the way to learn whether it worked.

## 6. Try it in the game

A choice is judged in the real game in about a minute, not after a release:

1. `fft-studio try <decision>` (or the web client's *Try* button) applies the decision on a
   scratch copy of the manifest.
2. It rebuilds only what the decision touches (the map's views, a pose bank, a scene set),
   then compares against golden: what changed, byte for byte.
3. It runs the gates on the real binaries: export bytes and the ledger delta, depth against
   `FFT_CORE_DEPTH_MAX`, cycles per frame under `ti-cycles` at the affected moment (360k).
4. It starts the shipped packages on `ti3ds-pc` from the matching test state (the
   `make test-states` set: `ramza-move`, a cast, a scene step), plays a short key script and
   returns the numbers, RAM fields and one screen.
5. The report says *fits / does not fit* with the reason. On the user's word, `ti-push NAME`
   puts the same build in TiEmu for a hand check.

Accepting then writes the decision as `approved`; rejecting leaves the manifest untouched.
Target: under 60 s for a map or pose change, measured in P2.

## 7. The scene automaton: the original and the port, frame against frame

For each scene, the same story is played twice and compared at its narrative anchors:

1. **PS1 side** (`psxrun.py`, headless): from a save state before the scene, an automaton
   reads RAM to know when a message box waits for input (the flag found in `fft_decomp`),
   holds it **0.5 s** (30 frames), then presses CROSS. It records per frame: the message
   index and text, the speaker, every actor's tile, height, facing and pose, the camera
   registers, and the displayed frame.
2. **TI side** (`ti-cycles` for the film and cycles; `ti3ds-pc` for the shipped packages):
   the same scene with ENTER after the same 0.5 s hold, recording the same fields from our
   beats and RAM, and the 160x100 frame.
3. **Comparison at each anchor** (a message opening, an actor's arrival, a fade): same text
   and speaker; same set of actors; same tiles, facings and poses through our documented
   world-to-screen convention (`CLAUDE.md`, coordinate handedness); event order identical.
   Between anchors, actor paths are compared resampled in time (the TI runs at its own
   frame rate). A failure names the anchor and the field.
4. **The film for the eye**: a side-by-side reel (PS1 top, TI bottom, as the annexe asks),
   frames aligned anchor to anchor, so the user reviews what the numbers cannot judge.

This also extends today's practice: the opening's beats are already positions sampled from the
original at each message, and the effect pipeline already films the original headless from
a save state (`effect_film_ps1.py`) and builds the PS1/TI reel (`swordart_gif.py`). The
automaton generalises those two tools from one effect to a whole scene; it is the scene
module's regression test once a scene is approved.

## 8. The scene script format (P0.6 audit, `studio/SCENE_FORMAT_AUDIT.md`)

Today scenes are data built offline and interpreted on the TI (C at build time feeding B at
run time); no scene is C code. Orbonne's intro: `ffs0` 6,931 bytes (picture 4,182, beats
1,965), `ffost` 2,156; the scene player `ffscore` 18,975 packed. The script runs in ~2 % of a
scene frame, so CPU will not decide; bytes, RAM and debuggability will. **Expectation: B1, a
~12-opcode bytecode authored as JSON in the manifest**, the hard-wired cases moved into data so
the Studio can edit them. To confirm by the benchmark at P5's start (B0 today / B1 / A native
module / C compiled to both), identical screen checksums required.

## 9. The budget ledger: a cold estimate per content pack

The user intends to spend the margin on extra effects and sprite poses, so the margin is
tracked per installed content pack, before and during the work, and every deviation is visible.
**`campaign/BUDGET_LEDGER.md`**, generated by `tools/budget_ledger.py` from
`campaign/budget_ledger.json`, the last `make packages` report and the chapter censuses.

**The packs are already decided** (2026-11-24, `HANDOVER.md`, `campaign/CAMPAIGN_PACK_REPORT.md`
section 6): **eight main packs**, I whole, II split after Goug, III after Orbonne, IV after
Bethla and after Igros (II-A, II-B, III-A, III-B, IV-A, IV-B, IV-C). A pack does **not** carry all of its
chapter's common content: random battles use the pack's own field maps plus one or two listed
extra terrains (five field doors at most, as in Chapter I), and optional quests and the Deep
Dungeon are separate optional packs, outside these rows. Each pack's map and room lists are
the report's section 6.2.

**Rules**

1. Each pack gets a **cold estimate** before its content is ripped (method below), with the
   inventory's 112 % calibration.
2. Each line is replaced by its **measured** value once ripped, the estimate kept beside it.
3. Any deviation and any core growth is stated on the commit's card (`ti-card --risk`) and the
   ledger regenerated in the same change.
4. The margin is split into **earmarked** (effects, poses the user chooses, one decision
   each) and **free**. Nothing is earmarked silently.

**Budget per installed pack**: ceiling 2,555,826 archive bytes on an empty Titanium
(`experiments/archfree`), minus the 131,072 reserve = 2,424,754; the core (780,500 at the
2026-12-04 packages) stays installed while a pack replaces the previous one, so each pack has
**1,644,254 bytes of content**. Core growth is paid by every pack.
(`make packages` still prints a 2,700,000 *planning* budget; the ledger uses the measured one.)

**Unit rates** (Chapter I, production codecs, 2026-12-04): battle map four RA views 35,399;
per-map data 8,140; random formation 1,806 (upper bound); narrative room 5,219; effect ~1,200;
actor frame 161 (mean LZSA1 stream 158.6 over 597 frames + its offset); **pose 322** (two drawn
facings, the others mirrored); portrait 348; archive header 23; LZSA1/ZX0 actor ratio 1.137.

**Method per pack**: the listed maps x (view + data); the listed rooms; 5 doors x 4 formations;
the census events whose story progress falls in the pack x (flow 463 + not-yet-measured 2,689);
event text pro rata of those events (0.545 of the referenced bytes); the chapter's new speaker
portraits on its first pack; human bodies as the pack's **measured** native30 bank (report 4.2:
generic jobs, stable humans, active named NPCs, one body each) x 1.137; each non-human boss
form one sprite sheet (6,563) on the pack whose battles first use it.

**First state (2026-12-04)**

| Pack | Counted | Margin | Main lines |
|---|---:|---:|---|
| I | 1,222,820 | **421,434** | half measured; 12 maps |
| I (control) | 1,346,374 | 297,880 | Chapter I by the census method: 10 % above row I, so the method is conservative |
| II-A | 1,008,116 | **636,138** | 9 maps, 9 rooms, 53 events |
| II-B | 749,152 | **895,102** | 6 maps, 4 rooms, 31 events |
| III-A | 820,892 | **823,362** | 7 maps, 3 rooms |
| III-B | 935,951 | **708,303** | 8 maps, 5 rooms |
| IV-A | 1,048,054 | **596,200** | 10 maps, 6 rooms, 25 new portraits |
| IV-B | 933,304 | **710,950** | 8 maps, 6 rooms |
| IV-C | 973,040 | **671,214** | 9 maps (Doguola dropped), 3 boss forms |

**Pack I is the tightest** and is the one the user keeps whole; the others leave 0.6-0.9 MB.
Maps dominate every pack (43,539 bytes each with their data, x1.12), then the human bank
(~280 KB), then the not-yet-measured scene work (2,689 an event, an upper bound from Chapter I).
These margins are against the 780,500-byte core of today: what moves into the core (ten optional
effects, generic bodies, recruits; the report's 1.04-1.19 MB projection) comes off every pack
at once, and the user's own calculator (HW3Patch, other files) comes off the ceiling.

*Superseded*: the first draft of this ledger (same day) assumed every chapter package carried
all its random fields and its whole cast, and found III and IV over budget. That assumption
contradicted the accepted pack plan and is withdrawn.

## 10. Phases and what each needs

Order: a sound baseline, the closed loop, the services and try-in-game, then the ripping with
them. Effects run in parallel throughout (they touch other files).

### P0. Baseline, census, audits (in progress)

| # | Work | Status |
|---|---|---|
| P0.1 | QA pass on the shipped Chapter I: every suite, an end-to-end run | **done** (`campaign/QA.md`, P0.1 section): no game failure; `ti-cc` lost its output under any dotted path (worktrees), fixed; the package harness capped at 64 variables, fixed; `qa-check` and three opening checks have aged, open |
| P0.2 | Golden hashes of today's generated files | **done**: 230 files, 3,216,974 bytes, disc and toolchain hashes (`tools/golden.py`); unchanged after a full rebuild of every suite |
| P0.3 | Census of Chapters I-IV from the disc | **done** (`tools/chapter_census.py`, `campaign/census/`): Chapter I control reproduces the 12 maps and 9 rooms; chapter boundaries from the title cards, membership from story progress 0x6e |
| P0.4 | Ledger tool and unit rates | **done**: `campaign/BUDGET_LEDGER.md`, per accepted pack; every pack fits, Pack I tightest at 421 KB (section 9) |
| P0.5 | Third-party audit | **done**: libfft (BSD-2) the only reusable code, GaneshaDX (GPL-3) a format reference, the rest weak or missing |
| P0.6 | Scene format audit and benchmark design | **audit done**; the benchmark runs at P5's start |

### P1. Extractor v1: the closed loop (in progress)

Needs: P0.2 golden; the census (to know every file a chapter needs).

| # | Work | Done when | Status |
|---|---|---|---|
| P1.1 | Manifest schema; existing decisions moved out of Python constants and Makefile arguments | output hashes unchanged | **started**: the two random rolls frozen (`manifest/flow-roster.json`, `manifest/opening-units.json`, outputs identical to the states'); the schema itself open |
| P1.2 | A make rule for every generated file | `make -n` from an empty tree lists every output | **done for the shipped set**: effect programs, monster reviews, the Academy bank, the cold-boot oracles, missing prerequisites; dev labs keep their own targets |
| P1.3 | Disc-derived data out of the `.89z` into archived descriptors | the core holds no disc bytes; heap and cycles unchanged or charged | open (touches TI code) |
| P1.4 | `fft-extract DISC OUT/`: disc hash check, pinned toolchain, one command | `make from-iso` in an empty clone matches `golden.json` | **done** 2026-12-04: `make from-iso` (games/fft), 9 min 39 s; two independent empty clones give 195/195 identical files and byte-identical packages; re-run on main 2026-12-06 after 15 merges: the extractor held, the record had gone stale on the battle's module images (code, now out of the record: 186 files) and one report; again on main 2026-12-09 after the 3DS lots: only `ffid` moved, by design (FID3, item effects) |
| P1.5 | Distribution form (Docker vs plain Python with ported packers) | decided; a dry run on another machine | open |

**Decided 2026-12-04, "Mixte".** Random rolls (generic stats, Ramza, recruits) are frozen
as numbers in the manifest; choreography and the title are replayed from cold boot by
the pinned PS1 core (pcsx_rearmed `c881679`, `tools/build-pcsx.sh`, HLE BIOS, scripted
keys, no `.state` shipped: replays verified byte-identical); static decoding through the
decompilation waits for P5.

**What the extractor reads besides the disc** (P1.5 must carry them): the TI OS image
(`tools/rom/`, AMS fonts for `interface.h` and the management fonts), gcc4ti (module
images, `ttbin2oth`), `lzsa`/`zx0`, inkscape with Lato Black (`banner.py`) and DejaVu
Serif Bold (flow), the pinned decompilation (`tools/fetch-decomp.sh`, `83c1e00`, symbols
for the MIPS run under Unicorn) and the pinned PS1 core.

**What the empty clone found.** The golden now holds what the extractor produces
(written in the clone after `make from-iso`; `golden.py check` lists a dev tree's
extras without failing). Against P0.2's record of the dev tree: 180 files unchanged;
42 dropped (stale banks no rule writes, lab and fixture outputs); 7 added (review
pictures). 8 changed: Holy's and Meteor's shape tables (`ffsh_*`, then `ffpz_*` and
`ffex`) were shipped from before the 2026-12-02 atlas fix, so today's decoder gives
other big-shape ellipses (Holy 1-3 px, Meteor's falling rock up to 13 px narrower,
hugging the rock instead of its glow) -- **accepted 2026-12-04** on a side-by-side battle
film (`campaign/x/review/meteor-rouge-vert.gif`): the rebuilt tables ship;
`campaign/data/fftw.bin` was an absolute symlink into another checkout;
`opening/data/storage.json` listed whatever an earlier build left in `data/`. Order bugs
fixed: the opening's scenes read the Academy bank, and the campaign pools the opening's
actor frames (`campaign_assets.py --academy-only`, then the opening, then the campaign);
`isometric_style` run inside another script inherited its map; Gariland's views were
read before their LZSA1 conversion; the water dump ran before the maxima. The committed
`pcsx_vram.patch` was rtk-compacted text and did not apply; regenerated.

### P2. Studio server, map extractor, try-in-game (spec P0 + P1)

Needs: P1.1 manifest; the test states (`make test-states`); ti3ds-pc and ti-cycles as job
runners. Orbonne first, then Gariland.

- The server, the job queue, the event stream and logs; the `fft-studio` CLI and its skill.
- The map model (tiles, surfaces, groups with confidence from deterministic grouping); four
  synchronised views; group/tile selection; corrections and locks written to the manifest.
- Water as a group class: still water and falls proposed from the disc's palette animations
  (mesh 0x6C), shown as an overlay, confirmed or circled by the user when the rule misses
  (Igros's falls, 2026-12-06), the verdict kept per map and view
  (`fft-map-extraction` skill, `references/water-and-falls.md`).
- Renders: PS1 reference and TI preview from our renderer, side by side and overlaid.
- Try-in-game (section 6) with its gates, its ledger delta and its ti3ds-pc run.
- Done when: the spec's section 11 criteria pass on Orbonne and Gariland; re-exporting an
  untouched map gives its golden hash; Claude completes a map review loop from the CLI alone
  (propose, try, read the report); try-in-game under 60 s for a map change.

### P3. Sprite bank and optimisation (spec P2 + P3)

Needs: P2's server and renders. The bank browser (stable IDs, usage across maps and scenes),
the reuse proposer with marginal-cost measurement, three profiles, A/B with byte delta, locks.
Pose review: each pose at TI scale with its outline, kept or dropped as a decision, its 322
bytes (or its measured cost) charged to the ledger through try-in-game.

### P4. Rip the rest of Chapter I through the Studio

Needs: P2-P3. Twelve battle maps, nine narrative rooms, each proposed (by the automatic pass
or Claude), reviewed, locked, hashed, its ledger line moved to measured. The Slums in Dorter
depth overrun (19,232 > 18,520, view 2) is settled here.

### P5. Scene extractor and the automaton (annexe)

Needs: the scene format benchmark (section 8, first step); the PS1 message-wait flag and
actor/camera RAM fields from `fft_decomp`; save states before each scene. Orbonne intro first:
the scene model and tracks, PS1 references (four orientations where the original or the map
allows, labelled otherwise), the player and annotations, the correction package and its
apply/undo loop, the automaton and comparison of section 7, scenery round-trips through the
map module, the versus shot (section 3: marked on the timeline, one renderer in the scene
player, first used on Orbonne's two camps). Done when the Orbonne intro passes the anchor comparison and its reel is approved.

### P6. Chapters II-IV

Each pack (II-A to IV-C): census confirmed, cold estimate frozen in the ledger, maps and scenes through the
services, the automaton on every scene, the chapter package and handover checked.

### Track E (parallel). Effects

Each new or adapted effect gets a manifest record (source effect, parameters, adaptation), its
golden hash, its pool check (`make effect-pool-test`), its measured frame, its ledger line;
spending earmarked margin is the user's call, one decision per effect.

### Continuous gates

Every ship: `make guard`, `make test-states`, `make tiemu-vs-ti3ds`, the card before commit.
From P1 on, `make from-iso` against `golden.json`; from P5 on, the scene automaton on every
approved scene; `tools/budget_ledger.py --check`.

## 11. Decisions needed from the user

| When | Decision | Recommendation |
|---|---|---|
| now | Client-server architecture (section 5) instead of Tauri/GaneshaDX | yes |
| decided 2026-11-24 | Pack boundaries: eight main packs, five field doors each, quests and Deep Dungeon optional (section 9) | applied to the ledger |
| now | Margin policy: how much of each pack to earmark for effects and poses | Pack I first, the tightest |
| P1.5 | Extractor distribution | Docker if a native tool cannot be ported byte-identically, else plain Python |
| P2 | Studio reachable from the LAN (like `ti-view`) or local only | LAN |
| P5 | Scene script format | after the Orbonne benchmark; B1 expected |

## 12. Risks

- **Byte-exact determinism across machines**: float rounding, library and packer versions.
  Pinned toolchain, integer-only transforms where a float decides a pixel, golden checked on a
  second machine (P1.5).
- **Disc variants**: only the USA release; any other hash is refused with a clear message.
- **The automaton's anchors**: the message-wait flag and actor fields must be found in RAM
  (`fft_decomp` names them); a scene with a scripted 3D camera has no TI equivalent shot, so
  its comparison is on actors and text, not on camera.
- **Moving data out of the core** costs load-time reads and possibly cycles; measured per move.
- **Scope**: the scene extractor is the largest piece. It comes after the loop, the map
  services and try-in-game, so the work before it pays off even if it slips.
- **Licences**: libfft reusable with its notice; GPL and CC BY-NC projects read for facts only.
