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

**The packs are already decided** (2026-11-24, `history/campaign/HANDOVER.md`, `campaign/CAMPAIGN_PACK_REPORT.md`
section 6): **eight main packs**, I whole, II split after Goug, III after Orbonne, IV after
Bethla and after Igros. **Since 2026-12-31 (the user): five packs, I, II and III whole, IV cut once
after Limberry** (IV-A, IV-B). A pack does **not** carry all of its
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

**Unit rates** (Chapter I, production codecs, 2026-12-04): battle map four RA views 35,399
(27,262 by columns, RC, since 2026-12-23);
per-map data 8,140; random formation 1,806 (upper bound); narrative room 5,219; effect ~1,200 (the ledger now plans 6,000 per shipped effect, `campaign/BUDGET_LEDGER.md`);
actor frame 161 (mean LZSA1 stream 158.6 over 597 frames + its offset); **pose 322** (two drawn
facings, the others mirrored); portrait 348; archive header 23; LZSA1/ZX0 actor ratio 1.137.

**Method per pack**: the listed maps x (view + data); the listed rooms; 5 doors x 4 formations;
the census events whose story progress falls in the pack x (flow 463 + not-yet-measured 2,689);
event text pro rata of those events (0.545 of the referenced bytes); the chapter's new speaker
portraits on its first pack; human bodies as the pack's **measured** native30 bank (report 4.2:
generic jobs, stable humans, active named NPCs, one body each) x 1.137; each non-human boss
form one sprite sheet (6,563) on the pack whose battles first use it.

**Since 2026-12-31** the rates, the calibration and the method above are replaced by measured maps and
bodies and by what the Chapter I package weighs: `campaign/CHAPTER_WEIGHTS.md`.

**First state (2026-12-04)**

Superseded: core 902,105, 1,522,649 bytes of content per pack, Pack I margin 198,882
(180,000 earmarked, 18,882 free) ([campaign/BUDGET_LEDGER.md](campaign/BUDGET_LEDGER.md), generated);
kept as the 2026-12-04 record.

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
| P1.1 | Manifest schema; existing decisions moved out of Python constants and Makefile arguments | output hashes unchanged | **map geometry done** 2026-12-09: `extract.decision()` reads the Studio record for underside, crop and props (OVERRIDE > approved/locked record > constants; a proposal is not in force), `fft-studio check` proves record = extract = constants and Gariland's banks rebuilt from its record are byte-identical; the two random rolls frozen (`manifest/flow-roster.json`, `manifest/opening-units.json`); the rest of the schema open |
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

**v0 done 2026-12-09** (`studio/`, `tools/bin/fft-studio`, skill `fft-studio`): the server
and web client (port 8091), the CLI on the same records (`manifest/maps/NNN.json`,
`FFT_STUDIO_MAP_1`) and an event log both clients follow. Orbonne and Gariland: each
orientation's source-colour reconstruction beside the **shipped** bank decoded (its depth is
the real gate), the records' units placed with the engine's projection, a green / yellow /
red light whose problems carry actions (measure a variant, approve / reject a proposal),
notes pinned on a view (open -> answered -> done), decisions proposed by Claude and approved
or locked by the user. `fft-studio check`: coverage = shipped depth masks on all eight
views (>= 99.6 %, handedness and window), banks = golden, records = `extract.py`. Not yet:
decisions applied by the extractor (P1.1), the other Pack I maps, the animated PS1 side,
try-in-game.

**v1, 2026-12-09 (the "ripper"):** any catalogue map opens in the Studio (`open`); the
extractor reads the record (P1.1 above); the TI look is a decision with knobs and a live
preview (`look.py`: style, percentiles, contrast, brightness, a grey offset per material;
the default reproduces Gariland's banks pixel for pixel), an Auto mode ranks every
variant by scores and proposes the best; `apply` builds a map's four banks from its
record into `x/studio/build/` with a depth report (Gariland: byte-identical to shipped;
Sweegy Woods: 16,272 worst, 41,309 archive); unit visibility per tile and view;
undo/redo; weather and night decisions; notes carry their context (tile, material, greys,
units) and darker/lighter notes act at once; voice notes through the gateway; the 3DS
client (PS1 top, TI bottom, X swaps, notes on either side, approve/reject, rip state, a
map list) synced both ways with the web client (`serve --3ds`, only changed files sent);
a new web client (Preact, three themes, wipe comparator). Not yet: try-in-game, the
animated PS1 side, smoke/lava/windmill identification.

**v0.1, 2026-12-09, after the user's first look:**
- The PS1 side draws the original's sprites in colour. The sheet comes from the actor
  table: `opening_assets.CHARS` for Orbonne, `units.CHARS` for Gariland. The palette is the
  ENTD record's byte 0x17 (Gariland's enemies: 3; Orbonne's: 2).
- A result block heads each map. **Green**: everything passes on this version. **Orange**:
  it passes, with these risks or concessions. **Red**: we must act. Orange replaces yellow.
  The concessions are stated: Orbonne's towers cut by its 192-row window, a dropped
  underside, dropped props, a crop.
- An inventory of every map in the depth census sits under the Studio's maps. A banner
  counts the lights (5 red, all optional maps; 33 orange; 71 green). Each problem map has a
  coloured edge and its reasons. They come from `campaign/x/depth-budget/all-maps.json`, the
  underside census log and the reviews' findings (`mapstudio.KNOWN`, c2-pipeline.md):
  crops and what they cost, Sweegy's tree, Zirekile's falls and orientations, Igros's falls.
- Water now has calm, rapid (twice as fast), falls, frozen and none, and a second decision
  for the tone: dark (shipped) or light (white and light grey, the glints XOR the light
  plane). Both are recorded; the extractor applies neither yet (P1.1).
- Each decision has a plain label and a one-line explanation. Props, for instance: "decor
  pieces such as trees, towers and cacti; dropping one whole frees depth".
- Notes can now say "lighten here" or "darken here".

**v0.2, 2026-12-09: the rip catalogue** (the user: a hundred maps, find them at a glance and
see how far the rip has gone). The page opens on it; `studio/catalog.py`:
- `manifest/maps/catalog.json`, built from the census and the disc (`fft-studio catalog
  --build`, 2 s), one record per map (109):
  - its TI pack (I to IV-B, by story progress), its chapter and its order in the story;
  - its kind: story, random, both, scene, optional or outside the campaign;
  - its battles, with each ENTD's enemies (bosses by name, then jobs and monsters, counted),
    its weather (ATTACK.OUT byte 3) and its night (byte 4);
  - its random fields, with the formations' enemies;
  - its tile surfaces (`MAP_SURFACE_*`), which tag it by themselves: water, falls, snow,
    roofs, marsh, forest, desert, bridge, lava, graves, machines.
  - its animation table (mesh pointer 0x6C: palette cycles and looping textures), which tags
    it "animated" and lists the candidates for the user's smoke, lava and windmills
    (`references/weather.md`).
- `manifest/maps/notes.json`, written by Claude: a nickname ("la cascade", "le moulin"), the
  tags the disc cannot tell (town, castle, interior, church, plain, mountain, ruins, mine),
  and one sentence of story per map.
- `manifest/maps/progress.json`: the rip state of each map. The states are to do, in
  progress, ripped, approved and shipped. Each change is also an event, so a map's history
  is its lines of the event log.
- Thumbnails: each map's source colours in one orientation, cropped. They are made by
  `fft-studio catalog --thumbs` (109 maps in about 40 s, 3.7 MB) and stay local
  (`x/studio/thumbs`, no Square data).
- The page:
  - the overall progress (2 of 87 campaign maps) and a bar per pack;
  - the next map to rip: a map in progress first, else Pack I's next one in story order;
  - filters: search, pack, chapter, kind (story only, random only, both, scenes, optional),
    tags, state, light and effort;
  - a grid of thumbnails per pack;
  - a detail panel: story, battles and enemies, random encounters, light and its reasons,
    the state buttons, the map's history, and "open in the Studio" for a ripped map.
- Effort is short, medium or long, estimated from what is known before the rip: over the
  cap, a thin margin, water or falls, a crop, a dropped underside, roofs or trees.
- The CLI twins: `fft-studio catalog [--pack --tag --kind --state]`, `progress N STATE`,
  `next` and `history N`.
- A loupe on each view: PS1 and TI side by side, x2 to x8, scrolling together.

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
- **Voice notes** (the user, 2026-12-09, as on the 3DS): a MIC button in every note and reply
  field. The page records, encodes 16 kHz mono WAV in the browser and posts it to the Studio
  (`POST /api/transcribe`). The Studio asks SamWhispers' whisper-server through the 3DS
  gateway's own `transcribe()` (`tools/ti3ds/gateway.py`, French model on :8178, English
  on :8179, `audio_ctx` sized to the clip; `ti-3ds gateway --start-whisper` starts it):
  reuse it, do not write a second client. The text lands in the field for the user to fix
  before sending; the WAV is not kept. Two constraints: browsers give the microphone only
  to a secure page (localhost, or HTTPS on the LAN: a self-signed certificate and a
  `--tls` option, as the phone/tablet path needs); whisper down = the button says so in red,
  the typed note still works.
- **Text first for Claude** (the project's rule: logs and memory over pictures). Every note,
  proposal and result carries what Claude needs to act without opening a PNG, read from
  the data rather than the image:
  - a note's point: its tile (x, z), height, slope, surface and walk flags, water;
    the face hit (top or which wall) and its source material (palette, texture page);
    the PS1 colour and the TI grey there; the depth diagonal; the units within a tile;
  - a view: grey histogram, how many source materials fell into each grey,
    the rows' depth cost around the point;
  - try-in-game: numbers and RAM fields (ti3ds-pc `/mem`, `fftmem.py`, `ti-cycles` zones),
    and the frame as a diff against the previous build: changed pixels per grey and per
    region, instead of a screenshot;
  - the PS1 side, once animated: psxrun RAM and VRAM reads (palette cycles, the animated
    texture's frame index), never a film to watch.
  `fft-studio notes` prints that context under each note. A PNG is fetched only when the
  note is about the look itself.
- **Claude drives, the user mostly talks to Claude** (2026-12-09). The page is where the user
  looks and notes small things, as on the 3DS bug reporter; the decisions and the runs go
  through Claude. So every page action has a CLI twin, and two are still missing:
  - `fft-studio try N [--variant V]`: builds the map's banks for a variant, installs them on
    a ti3ds-pc test state (`ti3ds_states.py`, `ti-push`), plays the 6v6 battle headless and
    answers with numbers. Those are the depth gate, the frame cycles peak and the RAM headroom
    (`ti3ds_check.py --json`), plus a screen diff against the shipped build. `--show` leaves
    TiEmu on that state for the user, the way "pousse le build à tester" works today.
  - `fft-studio variants N`: the rip strategies of the next item, rendered and measured.
- **Rip strategies: a few proposed, one picked, then local edits** (2026-12-09). For each
  map, Claude proposes two or three treatments, all at the same camera, scale and units, each
  with its depth and archive bytes:
  - **C2** as approved (light ground, source textures, height and material edges, white prop
    rings);
  - **C2 light**: the quantisation thresholds raised, so the ground and walls go one grey
    lighter;
  - **C2 flat**: the textures merged per material into flat greys, with the edges kept. It
    is the cheapest to read on the LCD and costs nothing in depth.
  The user picks one as the map's base (a `style` decision). The "lighten here" and "darken
  here" notes then become offsets on that base, for a region **of that map**. They are
  stored as data in the record, like `PROPS_DROPPED`, and replayed by the extractor. The
  thresholds stay pinned to the full geometry (c2-pipeline.md, the requantisation trap).
- **A note can sit on either side, PS1 or TI, and both mean the same thing** (the user,
  2026-12-09). The web page already takes notes on both. Both sides share the projection,
  so a point on either resolves to the same tile, face and source material (palette,
  texture page). Claude reads both kinds the same way:
  - on the PS1 side, the note names the source, for instance "this stone of the monastery
    should be darker";
  - on the TI side, it names the result, for instance "the monastery as rendered is too
    white".

  Either way the edit is an offset on that material, or on the region circled, **within that
  map**. The note's text context gives both readings: the PS1 colour and the TI grey at the
  point, plus the material's share of each grey in the view.
- **No material catalogue shared across maps** (rejected 2026-12-09). The idea was to
  decide one grey per source material and apply it to every map that uses it. Three
  reasons kill it:
  - the shared-piece experiment (`scenery/README.md`) changed 28 to 40 % of the pixels on
    Gariland and Orbonne;
  - the same texture does not give the same grey: wall faces get their own shade, and the
    four-grey thresholds are percentiles of each view;
  - a material change would reopen every map already approved.
  Edits stay per map.

**Next, in this order** (the user's agreement, 2026-12-09):
1. **Close the loop, and show which lights changed.** An "Apply" action has the extractor
   read the record, rebuild the banks, measure depth and archive, and compare with the
   golden. After any change to the extractor, all 94 maps are measured again, and the Studio
   lists the lights that moved ("3 maps went from orange to red"), so a fix on one map cannot
   silently break another. This is P1.1; without it the other items only produce opinions.
2. **Unit visibility, measured** (the second hard constraint). For each walkable tile and
   each view, the share of a 26-row unit hidden by scenery in front, a head cut by the
   window, and the contrast between the sprite and the ground grey under it. The result is
   a heat map on the TI view plus numbers ("view 1: 18 % of the tiles hide a unit"). It
   decides orientation pruning on data (Zirekile) and turns the orange "rows of head lost"
   into the tiles that lose them.
3. **Vertical 2D props: find them, outline them, decide each one.** FFT draws trees,
   cacti, banners and posts as vertical textured cards (MAP076's cacti: palette 9, page 2,
   64 triangles). The Studio finds them:
   - near-vertical polygons with transparent texels, standing on one tile;
   - the prop rule of `depth_budget.py` (`test_prop_rule.py`): rising above the ground,
     free-standing, not part of the enclosure.

   It lists them as a layer you can select. Each prop shows its tile, height, polygon count
   and **its depth cost**: the bytes saved by dropping it whole, since a half prop saves
   zero. Per prop, one decision: keep with the C2 white outline, keep without an outline,
   shrink (60 % keeps both woods), or drop. These are stored in `PROPS_DROPPED` and a new
   `PROPS_SHRUNK`. The outline is the existing one-pixel ring, drawn at final size and
   clipped by nearer geometry (`map_preferred_review.py`). An outline the props share with
   the units' outline rule reads at a glance on the LCD.
4. **The TI look: contrast, brightness and offset, and Claude's auto mode** (the user,
   2026-12-09). The user found Orbonne "very flat" next to Gariland. The numbers agree:

   | shipped TI view | white | light | dark | black | grey changes per pixel | mean step |
   |---|---:|---:|---:|---:|---:|---:|
   | Orbonne (4 views) | 4-8 % | 36-39 % | 32-34 % | 20-25 % | 0.37-0.41 | 0.25-0.27 |
   | Gariland (4 views) | 14-32 % | 16-22 % | 20-29 % | 26-41 % | 0.50-0.55 | 0.33-0.39 |

   The cause is known, and it is not the source: the source luminance of both maps is
   alike (mean 38-67 and 42-61). Orbonne still ships the opening's own quantiser from
   2026-10-18 (`opening_assets.battle_greys`). It keeps the scenery in the two middle greys
   on purpose: 1 % black, 4 % white, a threshold at the median. Grass and stone fall in the
   same dithered light grey. It predates C2 and was never re-ripped. Gariland is C2.
   **Orbonne's first fix is the C2 rip**, with the remedies of `fft-map-extraction`, because
   its depth margin is only 32 bytes.

   What the Studio adds:
   - **Controls per map**, on the chosen strategy: contrast (how far the four-grey
     thresholds spread), brightness (all of them shifted), and an offset per grey band
     (move the light/dark cut alone). They are decisions like the others, rendered live
     on the TI side, measured for depth (more texture breaks mean more depth bytes), and
     replayed by the extractor. "Lighten here" and "darken here" notes become offsets on a
     region.
   - **The auto mode, "the magic wand", run by Claude**, for a session that starts with
     "rip map N". Claude searches the controls and the strategies, scores each candidate
     with numbers, and only then reads the two or three best pictures. The scores:
     - grey balance, with each of the four greys used;
     - grey changes per pixel and the mean step, the flatness the table above measures;
     - material separation: each source material should keep its own grey, so two
       materials side by side, such as grass against stone, must not share one;
     - height edges kept;
     - unit contrast against the ground (item 2);
     - the depth cost against the margin.

     Claude proposes the winner with its numbers and its picture next to the shipped one.
     The user approves it or annotates it. Nothing is applied without the user's OK.
   - The scores are also shown for every shipped map, so a flat map is visible in the
     catalogue before anyone opens it.
5. **A 3DS client: a review station driven by Claude** (the user, 2026-12-09; after the
   closed loop and the first rip variants, when there are versions to choose between).
   The PC keeps the server and stays the main post; the 3DS is a second client of the same
   records, like the web page and the CLI.
   - **What it reuses from ti3ds** (`tools/ti3ds/README.md`):
     - the pairing and its token, and the PC gateway (:8790);
     - `PUT /fs` to drop files on the SD;
     - the red pen with undo and redo;
     - the microphone, transcribed by whisper through the gateway;
     - the "Correctifs" menu: a list with thumbnails, one item in detail, a verdict and a
       note, then a send to the PC that is retried while the PC is away;
     - the emulator itself, to load a battle state on the map.
   - **PS1 on top, TI below, at once** (the user's layout, 2026-12-09). A view is 320 x 192
     to 202 pixels. The top screen (400 x 240) shows the PS1 view whole at 1:1, centred. The
     touch screen (320 x 240) has exactly its width and shows the TI view, so the pen
     annotates the TI view at scale 1. Both screens have the same pixel size (0.192 mm, and
     0.266 mm on the New 3DS XL), so the PS1 view sits exactly above the TI one at the same
     physical size. Nothing to flip:
     - a point drawn below shows as a crosshair above, since both views share the
       projection. The note keeps its tile and its PS1 colour;
     - zoom x2 shows the same 160 x 120 region on both screens, moved with the circle pad,
       like the PC loupe;
     - the 38 to 48 rows left under the TI view hold one strip of buttons (note kind, MIC,
       approve, reject, rip state). A shoulder button hides the strip for a whole view;
     - one key swaps the two screens **at any time**, in the zoom and while drawing. The touch
       screen is the one annotated, so either side can take a note, as on the PC;
     - during "Essayer", the game takes the top screen as usual.
   - **The loop:**
     1. `fft-studio push-3ds N` sends the map's review set (views, result, Claude's
        proposals and questions) and opens a "Studio" menu on the console.
     2. The user goes through the four views with L/R (PS1 above, TI below), zooms x2,
        draws, dictates, approves or rejects, and sets the rip state.
     3. **▶ Essayer** loads the battle on that map in the emulator: the real TI rendering
        with the units, on a small screen, where readability is judged most honestly.
     4. The notes reach the Studio like the web client's (`fft-studio notes`); Claude
        answers and pushes the next version.
   - **Payloads, measured on Orbonne and Gariland** (limit set by the user: 20 MB per send):

     | send | direction | size |
     |---|---|---|
     | one map: 4 PS1 + 4 TI views | PC -> 3DS | ~100 KB (zlib RGB565 + 2 bpp), ~200 KB as PNG |
     | the 109 catalogue thumbnails | PC -> 3DS | ~1 MB, once |
     | a try-in-game state | PC -> 3DS | ~260 KB (T3SD against the installed build) |
     | notes, pen strokes as points, decisions | 3DS -> PC | a few KB |
     | a voice note, 60 s at most | 3DS -> PC | <= 2 MB |

     At the console's measured 545 KB/s a map arrives in under a second. The app has no
     inflate yet: add zlib (a devkitPro portlib) or send raw RGB565 (~1 MB a map, ~2 s).
   - **Scope, kept small.** The full catalogue and its filters stay on the PC. The 3DS lists
     the maps Claude pushed, plus a plain list per pack.
   - **Cost:** on the PC, gateway routes and the push command. On the 3DS, a new screen in
     C on the model of the Correctifs menu, checked in Azahar before the console.

**Weather and time of day, read from the disc and adjustable** (the user, 2026-12-09):
- What the original does (decompilation):
  - Each battle scenario carries its weather and time of day, in bytes 0x03 and 0x04 of the
    0x18-byte record in `EVENT/ATTACK.OUT` (`attack_scenario_t`,
    `attack_load_scenario_conditionals`). `chapter_census.scenarios()` already reads that
    table; it only needs the two bytes.
  - Otherwise `battle_weather_randomize_from_calendar` draws a strength of 0 to 4 from the
    date: four seasons, a random adjustment.
  - `battle_map_get_effective_weather` returns none on an indoor map, and moves the
    strength into the snow range when the map's snow flag is set.
  - `battle_map_init_weather_particles` draws snow as 64 flakes, rain as 32 pairs of drops.
    `battle_map_run_weather_command` gives the speeds per strength, and the strong storm's
    random lightning (a 60-frame timer). All of it, and every effect already coded:
    `fft-map-extraction`'s `references/weather.md`.
  - A night battle, or a different weather, also selects another GNS map state, with its
    own palettes (`GNS_RESOURCE_STATE_RECORDS`). The Studio should render that state, not
    the day one.
- What the Studio does with it:
  - it shows each map's weather and time of day as found, with their source (scenario,
    calendar, indoor);
  - two decisions, `weather` (none, rain, storm, snow) and `weather_strength` (0 to 4),
    seeded from the disc and changeable, like water;
  - the TI look is a light overlay of particles, budgeted in cycles per frame against the
    360k frame, and checked by `fft-studio try` like any other effect;
  - a night battle is a separate look to decide (darker thresholds or the night palettes),
    with the same base-plus-edits flow as the rip strategies.
- **Effects reuse the approved designs, not new ones** (the user, 2026-12-09). Water, falls
  and weather start from what was already reviewed:
  - still water: A, the shipped glints (`draw_glints`), their pace per scene;
  - falls: C, the swaying ropes, white on light grey, the light plane only;
  - the pace table and the four compared versions: `games/fft/WATERFALL.md`;
  - the looks and how they were picked: `fft-map-extraction`'s `water-and-falls.md`.

  "Rapid" is the same art at twice the pace.
- **Rain is shipped; storm and snow have to be coded.** The rain is the user's pick E2
  (2026-12-06), in `rain.inc`, and is not redone:
  - 24 black drops, 1 x 2 px, falling straight down;
  - drawn over the units and under the menus;
  - stateless 68000 asm, 6.0k cycles a frame (`make rain-test`);
  - on when the scenario's weather byte is 2 to 4, so on at Orbonne.

  Storm and snow follow its pattern: stateless particles, asm with a C reference, a fixed
  cost per frame against the 360k frame.
  - The storm is the same rain plus lightning, reusing the combat layer's flash, which costs
    nothing.
  - Snow comes once the map's snow flag is found on the disc.

  Each new look is proposed in two or three versions and picked by the user, like E2 and E5.
- **History, undo and redo** (the user, 2026-12-09). `x/studio/events.jsonl` already
  records every change, and each decision keeps its previous value. The Studio adds:
  - a timeline panel listing each change with its author and time;
  - Undo, which writes the inverse change as a new event: a decision back to its previous
    value, a note withdrawn, a reply removed. History is never rewritten;
  - Redo, which replays an undone change. A new change made after an undo clears the redo
    list, as in an editor;
  - the CLI twins `fft-studio history`, `undo` and `redo`.

  Measures and try-in-game runs are results, not changes, so they are not undone. This
  stays small because every change already passes through `decide`, `annotate`, `reply`,
  `set_state` and `set_units`.
- **The output is the TI version plus its recipe** (the user, 2026-12-09). A finished map
  produces two things:
  - the TI banks;
  - the descriptor of how to make them from the ISO: the record (`manifest/maps/NNN.json`),
    the disc's hash, the map id, the extractor's code hash and every decision, crop,
    dropped or shrunk prop, style, regional edit, water, weather and orientation.

  The descriptor is committed; the banks never are (no Square data). `make from-iso`
  replays the descriptors to rebuild every bank from the disc alone and ends on the golden
  check, as it does today for the shipped maps. A map is done when its descriptor rebuilds
  its banks byte for byte in an empty clone.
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
depth overrun (19,232 > 18,520, view 2) was settled here by the crop `[194, 60]` (view 2 at
18,384, margin 136; shipped 2026-12-18).

### P5. Scene extractor and the automaton (annexe)

Needs: the scene format benchmark (section 8, first step); the PS1 message-wait flag and
actor/camera RAM fields from `fft_decomp`; save states before each scene. Orbonne intro first:
the scene model and tracks, PS1 references (four orientations where the original or the map
allows, labelled otherwise), the player and annotations, the correction package and its
apply/undo loop, the automaton and comparison of section 7, scenery round-trips through the
map module, the versus shot (section 3: marked on the timeline, one renderer in the scene
player, first used on Orbonne's two camps). Done when the Orbonne intro passes the anchor comparison and its reel is approved.

**Scene maps: a Scene Studio, not the map ripper** (user 2026-12-09). The map ripper of P2
is for the maps fought on (catalogue kinds story / random / both / optional: `catalog.COMBAT`).
A map only the story's scenes use -- kind `scene`, and `other` (unused, tutorial): Igros
Castle's office, Igros's fountain on the pier, the Chapel of Orbonne... -- is ripped later in
a Scene Studio that reuses the ripper's knowledge (C2 look, rim, depth budget, notes) under
other constraints:
- **one orientation**, the scene's own camera, not four;
- **the source's surroundings trimmed**: walls and extra pieces around the playable part
  that the scene never shows (the monastery's walls along its main alley);
- **a cinematic mode**: the real scene played (actors, camera, dialogue) on the map being
  ripped, to judge what has to stay, rather than a still view.
The ripper hides these maps by default (web filter "Combats", the 3DS list); they stay in
the catalogue, labelled "studio de scènes".
Started 2026-12-19: `studio/SCENE_STUDIO.md` (milestones; M1 = the chapel, done).

### P6. Chapters II-IV

Each pack (II to IV-B): census confirmed, cold estimate frozen in the ledger, maps and scenes through the
services, the automaton on every scene, the chapter package and handover checked.

### Track E (parallel). Effects

Each new or adapted effect gets a manifest record (source effect, parameters, adaptation), its
golden hash, its pool check (`make effect-pool-test`), its measured frame, its ledger line;
spending earmarked margin is the user's call, one decision per effect.

### Continuous gates

Every ship: `make guard`, `make test-states`, the card before commit (`make tiemu-vs-ti3ds`
retired 2026-12-15: it never differed; optional for a hardware-path doubt).
From P1 on, `make from-iso` against `golden.json`; from P5 on, the scene automaton on every
approved scene; `tools/budget_ledger.py --check`.

## 11. Decisions needed from the user

| When | Decision | Recommendation |
|---|---|---|
| now | Client-server architecture (section 5) instead of Tauri/GaneshaDX | yes |
| decided 2026-11-24 | Pack boundaries: eight main packs, five field doors each, quests and Deep Dungeon optional (section 9) | applied to the ledger |
| decided 2026-12-31 | Five main packs: II and III whole, Chapter IV in two instead of three, cut after Limberry (`campaign/CHAPTER_WEIGHTS.md`) | applied to the ledger and the catalogue |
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
