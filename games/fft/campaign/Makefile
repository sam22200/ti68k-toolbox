NAME := fftscn
SRC := scene.c
include ../../../runtime/rt.mk
PY := ../../../tools/pyenv/bin/python
BUNDLE_OUTPUT ?= x/fftcampaign.89g
BUNDLE_BUDGET ?= x/core-audit/budget.json
BUNDLE_NATIVE_BUDGET ?= x/core-audit/native-budget.json
PACKAGE_OUTPUT ?= x/build-packages
PACKAGE_CHAPTERS ?= packages/chapter-01.json
PACKAGE_BUDGET ?= 2700000
PACKAGE_RESERVE ?= 131072
PACKAGE_COMBINED ?=
PACKAGE_CORE ?= $(PILOT_PACKAGE_DIR)/fft-core.89g
DISC := $(ROOT)/roms/ps1/Final Fantasy Tactics (USA)/Final Fantasy Tactics (USA).cue
# The nine ripped abilities, one decoded bank each (effect-catalog.md: every one
# of them is a PICTURE, so none of them may ever ship as a drawn primitive).
FX_BANKS := ffe002 ffe014 ffe017 ffe031 ffe032 ffe163 ffe164 ffe165 ffe166 ffe172 ffe173 \
	ffe168 ffe169 ffe170 ffe171 ffe260 \
	ffe316 ffe317 ffe318 ffe322 ffe327 ffe328 ffe336 ffe337 ffe342 ffe356 ffe359
BANKS := ffs1 ffs2 ffsa ffsb ffsr ffs9 ffflow fftitle ffbm ffbn ffbo ffbp ffbq ffmg ffwm ffcj ffgv0 ffgv1 ffgv2 ffgv3 ffga ffgi ffgd ffcp ffcu ffcw ffca ffcb ffcc ffcd
# The battle core is five module banks (four before 2026-12-20), built by one rule.
# Eighty-two checks asked for three of them: a change to the core rebuilt ffbm/ffbn/ffbo
# and left ffbp from the run before, and the check then ran against a mixed set -- a TI
# screen that matched nothing.
CORE_BANKS := data/ffbm.89y data/ffbn.89y data/ffbo.89y data/ffbp.89y data/ffbq.89y
BANKS += ffwb ffeg ffma ffmb ffmc ffmd ffme ffsh ffsk ffid ffbr ffru ffpr ffpe ffpt ffsv
# The effect layer: its index and one bank an effect. They are CORE resources --
# an ability's effect does not belong to the chapter the battle is in -- and adding
# one is a line in `ffex` plus its bank, here and in packages/core.json.
# The banks travel by the hundred (tools/effect_group.py: a variable costs battle RAM).
FX_GROUPS := $(addprefix ffeb,$(sort $(foreach h,0 1 2 3 4 5,$(if $(filter ffe$(h)%,$(FX_BANKS)),$(h)))))
BANKS += ffex $(FX_GROUPS)
# The picture between two programs (loading.c), copied by fftstory to its stack.
BANKS += ffload
# The surface effects' parts (SURFACE_FX.md "Base and parts"): every effect's code, the masks
# but the water's and the battle-start draw, copied in by the door when a battle draws them.
BANKS += ffsurf1 ffsurf2
# The maps the Studio shipped (games/fft/studio/ship.py): their banks and the rule that makes them.
include shipped.mk
# u, the Windmill Shed's: built for its story battle (STORY_MAPS), its 6 v 6 does not ship (4.7 KB less).
BANKS += $(filter-out ffu%,$(SHIPPED_BANKS))
# The staged story battles after Gariland (manifest/encounters.json) and the random battles of the
# same places: Mandalia Plains, routes y and e, on the shipped route d's map; Sweegy Woods, 4 and x (z is the Studio trial's: studio/trial.py),
# on k's; Dorter, 5 on l's; the Windmill Shed, 6 on u's; the Cellar of Sand Mouse, 7 on n's;
# the Thieves' Fort, 8 on q's; Lenalia Plateau, 9 on v's; Fort Zeakden, 2 on 1's; and the battles' named objectives.
# Random battles too on h's, j's and v's maps: Fovoham 3 (two views), Zeklaus 0, Lenalia w.
STORY_BANKS := $(foreach r,y e 4 x 5 6 7 8 9 2 0 w,$(foreach p,v0 v1 v2 v3 a i d,ff$(r)$(p))) $(addprefix ff3,v2 v3 a i d)
STORY_MAPS := $(foreach r,d k l u n q v 1 j,$(foreach p,v0 v1 v2 v3 a i d,data/ff$(r)$(p).bin)) $(addprefix data/ffh,v2.bin v3.bin a.bin i.bin d.bin)
BANKS += $(STORY_BANKS) ffgo
TI_FILES := $(addprefix data/,$(BANKS:=.89y))
# Serial, except for the checks run by ../tools/run_checks.py (make test-j, guard-j,
# test-guard-j): it builds every input serially first, then runs only the checks with
# CHECKS_PARALLEL=1 and each input marked "do not remake" (make -o).
# The battle checks' flags (below, "THE BATTLE COMPILED ONCE"): the parallel run's, serial or not.
PROBE_CFLAGS := $(filter-out -O1 -g,$(PC_CFLAGS)) -O0 -ffunction-sections -Wl,--gc-sections
ifndef CHECKS_PARALLEL
.NOTPARALLEL:
else
# The parallel run's checks compile the whole game each (~15 s at -O1 -g, ~6 s at -O0; the
# battle checks link it compiled once, probe-*) and run it for a second or three: unoptimised,
# the suites take half the time, same verdicts (the sections are collected because -O0 keeps
# unused static functions and their calls).
# The inputs stay serial although the core banks' rule is grouped (&:): lzsa1-data and
# contour-assets rewrite banks in place behind make's back (ffgv0.bin --attach), and several
# inputs run sub-makes in ../opening and .. that would race (measured 2026-12-15: ~2 min after
# a change to fft.c, module.py and the opening banks the longest).
PC_CFLAGS := $(filter-out -O1 -g,$(PC_CFLAGS)) -O0 -ffunction-sections -Wl,--gc-sections
endif
# The checks' binaries share data/ffsave.sav and x/qa/fxdata: they run one at a time.
# A NEW CHECK MUST RUN IN PARALLEL: its inputs as prerequisites (| fxdata for the data links),
# never generated in its recipe; its own output names; $(RUN_LOCK) before its binary when
# it touches a shared directory (skill fft-combat-checks, "Running the suites in parallel").
RUN_LOCK = $(if $(CHECKS_PARALLEL),flock $(CURDIR)/x/qa/.run.lock)
.PHONY: test-j guard-j test-guard-j fxdata ship-gate
test-j guard-j:
	$(PY) ../tools/run_checks.py $(@:-j=)
test-guard-j:                           # both suites, each check once
	$(PY) ../tools/run_checks.py test guard
# THE MERGE GATE (skill ti-commit, step 10; ../tools/ship_gate.py): run on the merge result
# just before it is pushed to main; any red stops the push. main went red unseen on 2026-12-15
# (studio-test), two merges calling it "already broken". Its lane comes from the diff against
# GATE_BASE (../tools/gate_classify.py, unsure = full): light (docs, Studio web/servers, checks:
# seconds), fast (content rips: inputs rebuilt, moved files against golden.json, the checks
# the content reaches, 2-4 min warm), full (the doc index, inputs, both suites, fluidity: ~6 min
# warm). GATE_LANE=full forces the full gate; a weaker lane than the diff needs is refused.
# from-iso + golden in an empty tree runs nightly (tools/bin/fft-gate nightly), not here.
# Merges normally go through the queue (tools/bin/fft-gate submit), which runs this target.
GATE_BASE ?= origin/main
ship-gate:
	$(PY) ../tools/ship_gate.py --base $(GATE_BASE) --lane $(or $(GATE_LANE),auto) --trials $(or $(GATE_TRIALS),auto)
# The gate's lanes on real merges' file lists (<1 s, in `test`), and the queue keeper on a
# scratch repository (batch, bisection, conflict, main moving: ~4 s, run on a change to
# tools/bin/fft-gate; checks_outside.txt).
.PHONY: gate-test gate-keeper-test
gate-test:
	$(PY) ../tools/test_fft_gate.py Classify
test: gate-test
gate-keeper-test:
	$(PY) ../tools/test_fft_gate.py
# Every data file linked where the battle checks run (theirs and the opening's).
fxdata:
	@mkdir -p x/qa/fxdata
	@ln -sf $(CURDIR)/data/*.bin $(CURDIR)/../opening/data/*.bin x/qa/fxdata/
# THE BATTLE COMPILED ONCE PER FLAG SET. A check that `#include`d battle.c compiled the whole
# game (~6 s at -O0) for its own 200 lines; on a set below it reads x/probe/SET/battle.h
# instead (the battle's types, macros, variables and functions, declarations only) and links
# x/probe/SET/battle.a (the game at those flags, its statics made global), ~0.2 s
# (../tools/probe_build.py). SAME CODE: the set's flags are the check's, the check compiles
# with them too, and a check whose own #defines change the battle (GLINTS_HOOK, malloc, FFT_SURFACE,
# STATUS_BLIT...) keeps its own build. A probe-SET target runs every time and rebuilds only
# when the battle's preprocessed text or the flags changed. A new check on a set: its rule as
# fx-twice-test's, `#ifdef FFT_PROBE` around its include as check_fx_twice.c's.
PROBES := probe-ship probe-keep probe-garfx probe-gar
# Built by run_checks.py's parallel phase, after every serial input (they read its headers).
PARALLEL_INPUTS := $(PROBES)
PROBE_SRC_ship = battle.c
PROBE_FLAGS_ship = -w -DRT_DRAW_ROWS=100 $(SHIP_FX)
PROBE_SRC_keep = battle.c
PROBE_FLAGS_keep = -w -DRT_DRAW_ROWS=100 -DFFT_COMBAT_FX -DFFT_FX_KEEP -DFFT_FX_BAKED
PROBE_SRC_garfx = gariland.c
PROBE_FLAGS_garfx = -w -DRT_DRAW_ROWS=100 -DFFT_COMBAT_FX -DFFT_FX_KEEP -DFFT_FX_BAKED
PROBE_SRC_gar = gariland.c
PROBE_FLAGS_gar =
# battle.c's checks #define these two before it; gariland.c's nothing
PROBE_DEFS = $(if $(filter battle.c,$(PROBE_SRC_$*)),--define FFT_CAMPAIGN_FLOW --define FFT_PRODUCTION_CORE)
.PHONY: $(PROBES)
probe-ship probe-garfx: data/ffex.bin
probe-gar: data/ffcj.bin data/ffgd.bin ../oracle.h
$(PROBES): probe-%:
	@$(PY) ../tools/probe_build.py --src $(PROBE_SRC_$*) --out x/probe/$* $(PROBE_DEFS) -- \
	  $(CC) $(PROBE_CFLAGS) $(PROBE_FLAGS_$*)
# $(call probe_cc,SET,BINARY,SOURCE): a check compiled on SET's flags, linked to its battle
probe_cc = $(CC) $(PROBE_CFLAGS) $(PROBE_FLAGS_$1) -DFFT_PROBE='"x/probe/$1/battle.h"' \
	  -o $2 $3 x/probe/$1/battle.a
.PHONY: campaign-breeding-check
campaign-breeding-check:
	$(PY) -m unittest discover -s ../tools -p test_breeding_rules.py
	$(PY) check_breeding.py

.PHONY: campaign-eggs-check
campaign-eggs-check:
	$(PY) check_eggs.py

.PHONY: campaign-monster-formation-check
campaign-monster-formation-check:
	$(PY) check_monster_formation.py

.PHONY: scene-staging-test
scene-staging-test:                     # MS_FACE from the scene records (tools/scene_staging.py), <1 s
	$(PY) -m unittest discover -s ../tools -p 'test_scene_*.py'
	$(PY) ../tools/story_faithful.py
test: scene-staging-test

# THE OPENING'S OWN CHECKS (../opening `make check`; the user, 2026-12-20: "ajoute-le"): its
# unit, visual and regression tests, 12 PC/TI pixel cases and 6 scene-player replays. Out of
# every gate until then, it had rotted over several merges. Its inputs -- the five module
# banks, the opening's banks and builds -- are made in run_checks' serial phase, so the
# parallel phase never regenerates a bank another check reads.
.PHONY: opening-check opening-inputs
opening-inputs: $(CORE_BANKS)
	$(MAKE) -C ../opening ti pc
opening-check: opening-inputs
	$(MAKE) -C ../opening check
test: opening-check

.PHONY: story-choices-check
story-choices-check:
	$(PY) -m unittest discover -s ../tools -p 'test_story_*.py'
	$(PY) check_story_choices.py
	$(PY) check_story_scene.py

.PHONY: campaign-guests-check
campaign-guests-check:
	$(PY) -m unittest discover -s ../tools -p test_guest_bank.py
	$(PY) check_guests.py

.PHONY: campaign-chains-check
CHAIN_INPUT ?= $(PACKAGE_OUTPUT)/source.89g
campaign-chains-check:
	$(PY) check_chains.py --input $(CHAIN_INPUT)
.PHONY: campaign-objectives-check
campaign-objectives-check:
	$(PY) check_objectives.py
	$(PY) -m unittest discover -s ../tools -p 'test_objective_bank.py'
	$(PY) check_objective_runtime.py
.PHONY: campaign-monster-ko-check
campaign-monster-ko-check:
	$(PY) -m unittest discover -s ../tools -p 'test_monster_ko_*.py'
	$(PY) check_monster_ko.py
.PHONY: campaign-monster-gestures-check
campaign-monster-gestures-check: data/ffme.89y $(CORE_BANKS)
	$(PY) check_monster_gestures.py --native
.PHONY: campaign-human-gestures-check
campaign-human-gestures-check:
	$(PY) check_human_gestures.py
.PHONY: campaign-monster-body-check
campaign-monster-body-check:
	$(PY) check_monster_body.py
.PHONY: campaign-prerequisites-native-check
campaign-prerequisites-native-check: $(CORE_BANKS)
	$(PY) check_campaign_native.py
.PHONY: campaign-prerequisites-check
campaign-prerequisites-check:
	$(PY) check_campaign_prerequisites.py
.PHONY: campaign-traps-check
campaign-traps-check:
	$(PY) ../tools/trap_oracle.py
	$(PY) check_traps.py
	$(PY) check_campaign_prerequisites.py --only raw-management --out x/tile-traps/raw-management
# Every shipped map's traps and Move-Find items, walked on in the real battle (~20 s).
.PHONY: ground-check
ground-check:
	$(PY) check_ground.py
.PHONY: campaign-traps-native-check
TRAP_DATA_DIR ?= x/tile-traps/shipping-data
campaign-traps-native-check:
	$(PY) check_traps_native.py --data-dir $(TRAP_DATA_DIR)
.PHONY: pilot-route-check pilot-e2e-check core-contract-check
# The reviewed group the contract is frozen on. x/core-abi99-release holds the
# 2026-11-23 one, kept whole because its RAM and route measurements are quoted.
PILOT_PACKAGE_DIR ?= x/core-abi99-1125/packages
PILOT_ROUTE_OUTPUT ?= x/pilot-route/latest
PILOT_E2E_OUTPUT ?= x/pilot-e2e/latest
pilot-route-check:
	$(PY) check_pilot.py --packages $(PILOT_PACKAGE_DIR) --out $(PILOT_ROUTE_OUTPUT)
pilot-e2e-check:
	$(PY) check_pilot.py --packages $(PILOT_PACKAGE_DIR) --out $(PILOT_E2E_OUTPUT) --combat auto $(PILOT_E2E_FLAGS)
core-contract-check:
	$(PY) ../tools/core_contract.py --packages $(PILOT_PACKAGE_DIR)

# The chapter handover, through the real fp_story: it needs a group holding both the
# Chapter I pack and the Chapter II skeleton, which PACKAGE_CHAPTERS builds.
.PHONY: handoff-check chapter2-packages
CHAPTER2_OUTPUT ?= x/build-packages2
chapter2-packages:
	$(MAKE) packages PACKAGE_CHAPTERS="packages/chapter-01.json packages/chapter-02.json" PACKAGE_OUTPUT=$(CHAPTER2_OUTPUT)
handoff-check:
	$(PY) check_handoff.py --packages $(CHAPTER2_OUTPUT)

.PHONY: zeklaus-check wide-core-candidate
ZEKLAUS_OUTPUT ?= x/wide-core/latest
zeklaus-check:
	$(PY) check_zeklaus.py --out $(ZEKLAUS_OUTPUT) $(ZEKLAUS_FLAGS)
wide-core-candidate:
	$(PY) build_wide_core.py

.PHONY: chapter1-archive-budget
chapter1-archive-budget:
	$(PY) ../tools/chapter1_budget.py --packages $(PACKAGE_OUTPUT)/packages.json
.PHONY: archive-reach-check
archive-reach-check: | contour-assets
	$(PY) ../tools/view_split.py opening
	$(PY) check_archive_reach.py
.PHONY: battle-ram-check
battle-ram-check:
	$(PY) check_battle_planes.py
.PHONY: chapter1-monster-battle-check
chapter1-monster-battle-check: data/ffcj.bin data/ffgd.bin data/ffgi.bin data/ffflow.bin
	$(PY) check_monster_battle.py
.PHONY: core-area-impact-check
core-area-impact-check: $(TI_FILES)
	$(PY) check_area_impact.py
	$(PY) check_impact_bounds.py
.PHONY: area-impact-review
area-impact-review: data/ffcj.bin
	$(PY) review_area_impact.py
.PHONY: core-area-ui-check
core-area-ui-check: $(TI_FILES)
	$(PY) check_area_ui.py
	$(PY) check_area_ui_replay.py
	$(PY) check_ai_camera.py
.PHONY: area-target-review
area-target-review: data/ffcj.bin
	$(PY) review_area_target.py
.PHONY: core-ai-pause-check
core-ai-pause-check: $(TI_FILES)
	$(PY) check_ai_pause.py
.PHONY: core-audit core-audit-test core-audit-bench core-boundaries-check core-capacity-render-check port-limits
.PHONY: core-grid-check core-cell-check
core-cell-check: $(CORE_BANKS) data/ffgd.89y
	$(MAKE) -C ../opening data/ffod.89y
	$(PY) check_cell_state.py

core-grid-check: $(CORE_BANKS) data/ffgd.89y
	$(MAKE) -C ../opening data/ffod.89y
	$(PY) check_tactical_grid.py
	$(PY) check_grid_movement.py
port-limits:
	$(PY) ../tools/port_limits.py "$(DISC)"
core-audit:
	$(PY) ../tools/core_audit.py "$(DISC)"
	$(PY) ../tools/port_limits.py "$(DISC)"
	$(PY) ../tools/core_fixtures.py
core-audit-test:
	$(PY) ../tools/test_core_audit.py
	$(PY) ../tools/test_mesh_blob.py
	$(PY) ../tools/test_effect_anim.py
	$(PY) ../tools/test_effect_mesh.py
core-boundaries-check: $(CORE_BANKS) data/ffgd.89y
	$(MAKE) -C ../opening data/ffod.89y
	$(PY) check_core_boundaries.py
core-capacity-render-check: $(CORE_BANKS) data/ffgd.89y
	$(PY) check_capacity_render.py
core-audit-bench:
	$(PY) ../tools/core_budget.py --native --group $(BUNDLE_OUTPUT) --out $(BUNDLE_NATIVE_BUDGET)
.PHONY: range-cancel-check
range-cancel-check:
	$(PY) check_range_cancel.py
.PHONY: shared-font-check shared-font-review rotation-check
rotation-check:
	$(PY) check_rotation.py
shared-font-check:
	$(PY) check_shared_font.py
shared-font-review:
	$(PY) review_shared_font.py
.PHONY: qa-check
qa-check: $(TI_FILES)
	$(MAKE) -C ../opening banks
	$(PY) check_qa.py
.PHONY: assets bundle
check: pc test $(TI_FILES)
	$(PY) check.py
check: common-check
check: charge-check
.PHONY: world-storage-check
world-storage-check: data/ffwm.89y data/ffmg.89y
	$(PY) check_world_storage.py "$(DISC)"
check: world-storage-check
.PHONY: charge-check charge-source-check
CHARGE_STATE := $(ROOT)/sources/fft_ps1/gariland_t1.state
$(CHARGE_STATE):
	$(MAKE) -C .. ../../sources/fft_ps1/gariland_t1.state
x/charge/source.h: ../tools/charge_oracle.py $(CHARGE_STATE)
	$(PY) ../tools/charge_oracle.py "$(DISC)" $(CHARGE_STATE) x/charge/source.json
charge-source-check: $(CHARGE_STATE)
	$(PY) ../tools/charge_oracle.py "$(DISC)" $(CHARGE_STATE) x/charge/source.json
charge-check: x/charge/source.h $(TI_FILES)
	$(PY) check_charge.py
.PHONY: charge-review
charge-review: data/ffcj.bin data/ffgd.bin | contour-assets
	@mkdir -p x/charge
	$(CC) $(PC_CFLAGS) -o x/charge/preview preview_charge.c $(RT_CORE) $(RT_SW)
	cd data && $(RUN_LOCK) ../x/charge/preview ../x/charge
	$(PY) -c "from PIL import Image,ImageDraw; from pathlib import Path; p=Path('x/charge'); b=Image.new('RGB',(1464,324),'white'); d=ImageDraw.Draw(b); [(b.paste(Image.open(p/n).resize((480,300),Image.Resampling.NEAREST),(492*i,24)),d.text((492*i+6,5),t,fill='black')) for i,(n,t) in enumerate([('first.png','First: more below'),('middle.png','Middle: more above and below'),('last.png','Last: more above')])]; b.save(p/'menu-review.png')"
.PHONY: baseline-history-test
# The targets' history (baseline_history.py): a drifting re-record refused, an accepted one the
# anchor, a run logged once per packages; the committed log anchored at 7af9610. <1 s.
baseline-history-test:
	$(PY) test_baseline_history.py
.PHONY: common-check
common-check: data/ffcj.89y
	$(PY) check_common.py
test: status-test
test: baseline-history-test
test: save-test
test: abilities-test
test: manage-test
test: map-test
test: dialogue-test
test: scene-test
test: water-scene-test
test: actor-cache-test
test: unit-blit-test
test: combat-fx-test
test: catalog-fx-test
test: effects-check
test: key-labels-test
.PHONY: key-labels-test
# On-screen key labels name TI keys, never PlayStation buttons (a 3DS report: "L/R page").
key-labels-test:
	$(PY) ../tools/key_labels_lint.py
.PHONY: combat-fx-test
# The combat-effect layer draws and decides nothing: the spec's single-impact
# acceptance test (campaign/COMBAT_FX.md). Only this target builds FFT_COMBAT_FX.
combat-fx-test: data/ffex.bin | fxdata
	$(CC) $(PC_CFLAGS) -w -DRT_DRAW_ROWS=100 -DFFT_COMBAT_FX -o x/qa/combat-fx-test \
	  check_combat_fx.c $(RT_CORE) $(RT_SW)
	cd x/qa/fxdata && $(RUN_LOCK) ../combat-fx-test
.PHONY: fx-parade-test
# The parade is PRESENTATION ONLY: the batch commits once and the scalar state
# the drawing reads is re-armed from it per victim. If that slips, an area cast
# deals its damage twice, so the check walks one and asserts no HP moved.
fx-parade-test: probe-garfx | fxdata
	$(call probe_cc,garfx,x/qa/fx-parade,check_fx_parade.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../fx-parade
test: fx-parade-test

.PHONY: view-format-test
# The raw R4/R5 view header's boundaries (rows, colours, mask, depth, truncation) against
# core_limits.h: bytes only, no data file (view_format.h).
view-format-test:
	@mkdir -p x/view-format
	$(CC) -std=gnu99 -O1 -w -o x/view-format/check check_view_format.c
	x/view-format/check
	$(CC) -std=gnu99 -O1 -w -DFFT_BANDED_VIEWS -DFFT_BAND_LZSA1 -o x/view-format/banded check_view_format.c
	x/view-format/banded
test: view-format-test
# RC/RD views packed and turned back into rows by the engine's code, PC and 68000. ~2 s.
.PHONY: view-columns-test
view-columns-test:
	$(PY) check_view_columns.py
test: view-columns-test

.PHONY: debug-cast-test
# The hidden DEBUG page's cast: an enemy handed the turn and one of its own actions, through
# the real keys (debug_battle.inc). It is how an effect is filmed on demand.
debug-cast-test: probe-garfx | fxdata
	$(call probe_cc,garfx,x/qa/debug-cast,check_debug_cast.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../debug-cast
test: debug-cast-test

.PHONY: gen-cast-keys
# The key script for one DEBUG-page cast, written by the PC build (gen_cast_keys.c),
# then replayed on the TI binary: see .claude/skills/fft-combat-checks.
gen-cast-keys: | fxdata
	$(CC) $(PC_CFLAGS) -w -DRT_DRAW_ROWS=100 -DFFT_COMBAT_FX -DFFT_FX_KEEP -DFFT_FX_BAKED \
	  -o x/qa/gen-cast-keys gen_cast_keys.c $(RT_CORE) $(RT_SW)

.PHONY: effect-pool-test
# EVERY SHIPPED BANK MUST FIT THE POOL THE SMALLEST MAP CAN OFFER. Block 1 is the
# pathfinding buffer, sized `MAP_N * 20` by the loaded map, so a map smaller than
# the one the banks were exported against makes a bank stand down in silence:
# the wash runs, the map dims, nothing is drawn (QA.md B10). Offline, no build.
effect-pool-test: data/ffex.bin
	$(PY) ../tools/effect_pool_check.py $(CURDIR)/data
test: effect-pool-test

.PHONY: fx-navbuf-test
# A TWO-PART BANK UNPACKS OVER THE TERRAIN GRAPH. Block 1 is `navbuf`, which holds
# `W->eg`/`W->via`; the graph must be forgotten when it is overwritten, or every
# reach after the wash spreads over the effect's bytes (QA.md B11). The only PC
# build WITH banks, so block 1 is the live buffer as on the calculator.
fx-navbuf-test: probe-ship | fxdata
	$(call probe_cc,ship,x/qa/fx-navbuf,check_fx_navbuf.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../fx-navbuf
test: fx-navbuf-test

.PHONY: still-pose-test
# STOP, PETRIFY AND DEFEND HOLD A STILL FRAME: a stopped unit kept walking in place, a
# defending one kept breathing (3DS 9482dc53, 60fd6457). Stop and Petrify hold the idle frame,
# standing straight (the user, 2026-12-20); Defend the source's DEFEND (SHP 25 / 26), fftw's
# record at Gariland, no idle frame.
still-pose-test: probe-ship | fxdata
	$(call probe_cc,ship,x/qa/still-pose,check_still_pose.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../still-pose
test: still-pose-test

.PHONY: cheer-test
# THE LEVEL-UP CHEER (SEQ 0x1c, the user's "hourra", 2026-12-20): the user of an action that
# levelled it up jumps, arms up, once from the "LvUp" on, its shadow left on the ground.
cheer-test: probe-ship | fxdata
	$(call probe_cc,ship,x/qa/cheer,check_cheer.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../cheer
test: cheer-test

.PHONY: fresh-statics-test
# THE SHIPPED fftbat SKIPS game_init's RESETS (FFT_FRESH_STATICS, fft.c): the -pack launcher
# starts it from its image at every launch. Fails if the flag reaches a link without -pack, or
# if a static reset there is not declared with its reset value. Text only, <1 s.
fresh-statics-test:
	$(PY) check_fresh_statics.py
test: fresh-statics-test

.PHONY: order-browse-test
# THE TURN WINDOW'S PAGE WHOLE ON EACH [down], AND THE MAP BROWSED ON ONE'S OWN TURN SHOWS THE
# CURSOR'S PLATE, NOT THE ACTING UNIT'S (3DS 9e8fdc34, f92ca831); [up]/[down] held scroll it,
# no tile cursor is drawn while a unit walks, and [alpha] held over the Move's dots, or with
# the free cursor, is the clear view (fft.c CLEAR_VIEW, 2027-01-01).
order-browse-test: probe-ship | fxdata
	$(call probe_cc,ship,x/qa/order-browse,check_order_browse.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../order-browse
test: order-browse-test

.PHONY: battle-after-test
# After a victory: the enemies stay until the source's event removes them; Orbonne's first lines.
battle-after-test: probe-ship | fxdata
	$(call probe_cc,ship,x/qa/battle-after,check_battle_after.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../battle-after
test: battle-after-test

.PHONY: battle-keys-test
# The battle's keys as README.md's Controls table states them (QA.md B12).
battle-keys-test: probe-keep | fxdata
	$(call probe_cc,keep,x/qa/battle-keys,check_battle_keys.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../battle-keys
test: battle-keys-test

.PHONY: cam-dynamic-test
# The camera turns by itself on the AI's turns only, never on the player's; every action framed;
# an AI move alone turns to its hidden unit's best view before the walk (33ec1740).
cam-dynamic-test: probe-keep | fxdata
	$(call probe_cc,keep,x/qa/cam-dynamic,check_cam_dynamic.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../cam-dynamic
test: cam-dynamic-test

.PHONY: move-seen-test
# A map's MOVE_SEEN table (a dialogue's view, mapcold.inc map_view) against every view's depth on
# Orbonne and Gariland, by the rings' own rule.
move-seen-test: probe-keep | fxdata
	$(call probe_cc,keep,x/qa/move-seen,check_move_seen.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../move-seen
test: move-seen-test

.PHONY: turn-actions-test
# The Turn window's deferred actions (3DS KCK_19): a charged Fire's row, [diamond] held on it,
# its row gone when cancelled or resolved, [right]/[left]'s preview from an ability list (none on Act).
# SHOT_KCK19=<dir> writes the review PNGs there.
turn-actions-test: probe-keep | fxdata
	$(call probe_cc,keep,x/qa/turn-actions,check_turn_actions.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../turn-actions
test: turn-actions-test

.PHONY: job-mastery-test
# The battle's read-only job mastery (3DS lot 6, mastery.inc: the source's JOBSTTS), the sheet's
# Jobs tab: there for Ramza, a guest and Orbonne's six (the PS1's jobs and levels, the plate's
# too), not for an enemy nor a monster; its rows against the record, its keys, held arrows, a
# bow's range on its page, nothing changed. SHOT_LOT6=<dir> writes the review PNGs there.
job-mastery-test: | fxdata
	$(CC) $(PC_CFLAGS) -w -DRT_DRAW_ROWS=100 -DFFT_COMBAT_FX -DFFT_FX_KEEP -DFFT_FX_BAKED \
	  -o x/qa/job-mastery check_job_mastery.c $(RT_CORE) $(RT_SW)
	cd x/qa/fxdata && $(RUN_LOCK) ../job-mastery
test: job-mastery-test

.PHONY: rain-check-test
# The scenario's rain is on at Orbonne (ATTACK.OUT weather 2) and off at Gariland (rain.inc).
rain-check-test: probe-ship | fxdata
	$(call probe_cc,ship,x/qa/rain-check,check_rain.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../rain-check
test: rain-check-test

.PHONY: units-drawn-test
# EVERY UNIT ON SCREEN IS DRAWN, ON EVERY FRAME, with the SHIPPING effect flags
# (QA.md B16: FFT_FX_KEEP left the last attacker and target out between actions).
units-drawn-test: probe-ship | fxdata
	$(call probe_cc,ship,x/qa/units-drawn,check_units_drawn.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../units-drawn
test: units-drawn-test

.PHONY: over-test
# A defeat's climb into the night (../over.inc) on every Chapter I battle and view: black at the
# end, the right person named, the save untouched. The screen after it: title-test.
over-test: probe-ship
	$(call probe_cc,ship,x/qa/over,check_over.c)
	$(RUN_LOCK) $(PY) check_over.py x/qa/over
test: over-test

.PHONY: pose-fair-test
# Every idle unit on screen takes a new pose within about 2 s, cropped and far ones included
# (bug 89dc10ddad38cf75: actor_animate's odd frames go round the units).
pose-fair-test: probe-ship | fxdata
	$(call probe_cc,ship,x/qa/pose-fair,check_pose_fair.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../pose-fair
test: pose-fair-test

SHIP_FX := -DFFT_COMBAT_FX -DFFT_FX_KEEP -DFFT_FX_BAKED -DFFT_FX_BANKS
.PHONY: fx-twice-test battle-live-test guard
# EVERY EFFECT DRAWS EVERY TIME IT IS CAST, not only the first (QA.md B13).
fx-twice-test: probe-ship | fxdata
	$(call probe_cc,ship,x/qa/fx-twice,check_fx_twice.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../fx-twice
test: fx-twice-test
# A monster's technique plays its effect when the AI casts it.
.PHONY: monster-fx-test
monster-fx-test: probe-ship | fxdata
	$(call probe_cc,ship,x/qa/monster-fx,check_monster_fx.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../monster-fx
test: monster-fx-test
# WHOLE BATTLES PLAYED BY THE AI ON BOTH SIDES stay sound: every turn's Move reach is a
# fresh graph's (B11), no turn stalls and the battle ends (B14), every walk step lasts
# WALK_FRAMES/CLIMB_FRAMES (the original's pace).
battle-live-test: probe-ship | fxdata
	$(call probe_cc,ship,x/qa/battle-live,check_battle_live.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../battle-live
test: battle-live-test

.PHONY: rotation-covers-test
# After every camera turn the units' covers are the new view's from the first frame (B18).
rotation-covers-test: probe-ship | fxdata
	$(call probe_cc,ship,x/qa/rotation-covers,check_rotation_covers.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../rotation-covers
test: rotation-covers-test

.PHONY: reaction-tag-test
# The aimed unit's reaction (Counter, Counter Tackle...) shows under the forecast, a black
# tag (user 2026-12-22, choice B); none without a reaction, under Stop or in the area box.
reaction-tag-test: probe-ship | fxdata
	$(call probe_cc,ship,x/qa/reaction-tag,check_reaction_tag.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../reaction-tag
test: reaction-tag-test

.PHONY: move-dots-test
# The Move's dots read on the finished screen in every view of Orbonne and Gariland: a mark on
# every pixel a dot owns, inverted where the scenery hides it, plain in sight (user 2026-12-14:
# dots lost under Agrias's and Gafgarion's heads, a terrace's dots inverted by hidden ones).
move-dots-test: probe-ship | fxdata
	$(call probe_cc,ship,x/qa/move-dots,check_move_dots.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../move-dots
test: move-dots-test

.PHONY: kept-views-test
# A map shipping only some of its views: the camera never turns to a missing one (Studio orientations).
kept-views-test: probe-ship | fxdata
	$(call probe_cc,ship,x/qa/kept-views,check_kept_views.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../kept-views
test: kept-views-test

.PHONY: glints-pan-test
# The water glints keep shining while the cursor pans the camera (3DS bug 6651b142).
glints-pan-test: data/ffex.bin | fxdata
	$(CC) $(PC_CFLAGS) -w -DRT_DRAW_ROWS=100 $(SHIP_FX) -o x/qa/glints-pan check_glints_pan.c $(RT_CORE) $(RT_SW)
	cd x/qa/fxdata && $(RUN_LOCK) ../glints-pan
test: glints-pan-test

.PHONY: fx-pan-test
# Every surface effect shown stays shown while the camera pans (user 2026-12-18): each effect
# alone, then every set of the battle-start draw on Gariland's board (check_fx_pan.c).
fx-pan-test: data/ffex.bin | fxdata
	$(CC) $(PC_CFLAGS) -w -DRT_DRAW_ROWS=100 $(SHIP_FX) -o x/qa/fx-pan check_fx_pan.c $(RT_CORE) $(RT_SW)
	cd x/qa/fxdata && $(RUN_LOCK) ../fx-pan

.PHONY: surface-fx-test
# The water and terrain surface effects (campaign/SURFACE_FX.md): all 60 of the catalogue
# forced on Gariland's board draw and animate (a baked one draws nothing), the effects live
# while scrolling (SN_TILE, SN_PAN) cut by their tiles as the plane cuts them, then the masks
# rebuilt from the depth against the Studio's truth in the four views (~3 s after the build).
test: surface-fx-test                   # every surface effect draws, masks = the Studio's (~20 s)
surface-fx-test: data/ffex.bin | fxdata
	$(CC) $(PC_CFLAGS) -w -DRT_DRAW_ROWS=100 $(SHIP_FX) -o x/qa/surface-fx check_surface_fx.c $(RT_CORE) $(RT_SW)
	cd x/qa/fxdata && $(RUN_LOCK) ../surface-fx
	cd x/qa/fxdata && $(abspath $(PY)) $(CURDIR)/check_surface_masks.py ../surface-fx
	$(PY) check_fxpick.py --engine x/qa/fxdata/surface-draw.txt

.PHONY: surf-sparks-test
# surface_sparks.inc's 68000 (the sparkle effects' anchor walk and pixels) against its C version:
# 300 random walks (every 2 and 5, h wrapping, tile cut, mask, none) give the same planes on the PC and
# the TI binary under ti-cycles (`ti-cc` writes into the current directory, hence the cd). ~2 s.
test: surf-sparks-test
surf-sparks-test:
	@mkdir -p x/qa
	$(CC) $(PC_CFLAGS) -w -o x/qa/surf-sparks check_surf_sparks.c
	./x/qa/surf-sparks | tee x/qa/surf-sparks.txt
	cd x/qa && $(abspath $(ROOT))/tools/bin/ti-cc -o surfspk $(CURDIR)/check_surf_sparks.c
	$(ROOT)/tools/bin/ti-cycles x/qa/surfspk.89z | tee -a x/qa/surf-sparks.txt
	@awk '/^sparks:/ {p = $$2; c = tolower($$5)} /^value/ {v[++n] = $$2} /^value/ && n == 2 {h = $$3} \
	  END {gsub(/[()]|0x/, "", h); while (length(h) < 8) h = "0" h; \
	       if (n != 2 || v[1] != p || h != c) {print "surf-sparks-test: TI differs from the PC"; exit 1} \
	       print "surf-sparks-test: PC = TI, " p " anchors"}' x/qa/surf-sparks.txt

.PHONY: fx-worst
# The surface effects' worst case per chapter battle (fx_worst.py): every set the engine can
# draw (surface_pick.inc on the shipped SURF_FX blocks, every option and seed), its cost and its
# RAM, the costliest and biggest overall and among the fixed Designs, the catalogue key the
# checks' targets are saved under. ~7 s, cached by key. Not a check: what the checks force.
fx-worst: packages
	$(PY) fx_worst.py packages/chapter-01.json

.PHONY: fxpick-test
# The battle-start draw (surface_pick.inc) compiled for the PC against studio/fxpick.py's pick:
# 17,496 cases on 9 maps (options, scenario rain, a carried subset; Finath and Dorter's slums,
# the heaviest) and the rules each set keeps (campaign/SURFACE_FX.md, "Drawn on the TI"). ~14 s.
test: fxpick-test
fxpick-test:
	$(PY) check_fxpick.py

# The tactical engine's own suites (games/fft): the demo battle, the reach cache, Auto-battle
# and the 68000 rows against their C versions. A campaign target fft-NAME runs games/fft's
# NAME, one check each so the parallel run spreads them (run alone they went stale for three
# days, 2026-12-03..06: a field moved under FFT_CHAPTER and nothing compiled them).
FFT_SUITES := fft-test auto-battle-test rings-test numbers-test number-asm-test ring-asm-test dots-asm-test forecast-asm-test rain-test scene-asm-test f2f-test studio-test sprite-studio-test
.PHONY: $(addprefix fft-,$(FFT_SUITES))
fft-fft-test:
	$(MAKE) -C .. fft_test
	cd .. && ./fft_test
$(addprefix fft-,$(filter-out fft-test,$(FFT_SUITES))): fft-%:
	$(MAKE) -C .. $*
# games/fft's generated headers (art.h...) built once, in run_checks' serial phase: built by
# fft-fft-test alongside the others, a fresh clone's art.h was rewritten while rings-test
# compiled fft.c (SLOPE_ROWS undeclared, 2026-12-17)
.PHONY: fft-suite-inputs
fft-suite-inputs:
	$(MAKE) -C .. fft_test
$(addprefix fft-,$(FFT_SUITES)): | fft-suite-inputs
test: $(addprefix fft-,$(FFT_SUITES))

.PHONY: suites-check zone-check
# Every *-test / *-check target of this Makefile and of games/fft's runs in a suite, or is
# listed with its reason in checks_outside.txt: a check nothing runs goes stale unseen
# (check_town_complete.py: 106 s and broken by FSV9, outside every suite).
suites-check:
	$(PY) ../tools/check_suites.py
test: suites-check
# The module execution zone is resident RAM taken from every battle's heap: it must not grow
# without a decision (9540 -> 9598 went by unseen). A deliberate growth: --save-baseline.
zone-check: data/ffbm.bin
	$(PY) ../tools/check_zone.py data/modules.h zone_baseline.json
test: zone-check
test: packages-check
test: town-service-test

# THE BATTLE GUARD: run before every commit that touches games/fft (skill ti-commit,
# fft-combat-checks). The rules a player notices, on the SHIPPING flags, in seconds:
# effects fit the pool and draw on every cast, the reach is right after any effect, an
# area cast ends, every unit on screen is drawn, the keys do what the README says, whole
# battles end at the original's walking pace; three whole Sweegy battles (monsters, the
# trajectories' tile lookup on an 11x12 map, the save after a victory or a defeat) replayed
# with and without sanitizers; the module banks every battle loads (their parser, each
# image's bound context, corrupt banks refused before anything runs).
guard: effect-pool-test fx-navbuf-test fx-twice-test monster-fx-test fx-parade-test debug-cast-test \
       battle-keys-test turn-actions-test units-drawn-test pose-fair-test battle-live-test rotation-covers-test move-dots-test glints-pan-test combat-fx-test catalog-fx-test real-check \
       ram-check fx-limits-check packages-routing-check chapter1-monster-battle-check resident-check \
       core-banks-check move-turn-check
	@echo "guard: every battle rule holds"

.PHONY: move-turn-check
# ON THE PLAYER'S TURN ONLY [F1] / [F5] TURN THE VIEW (the user, 2027-01-01), AND A HALF TURN COSTS
# NO MORE THAN AN [F1] QUARTER TURN (3DS 6e0c6cf3; "Oui, dans la gate", 2026-12-20): on the shipped
# packages (ti3ds-pc, datasheet cycles), at Orbonne, an [F1] turn, Move opened (no turn) and a half
# turn (a dialogue's, st.turn 2): no more animation frames than [F1] and at most 10 % more cycles
# (check_move_turn.py TOLERANCE). ~1 min.
move-turn-check: packages ti3ds-pc
	$(PY) check_move_turn.py $(PACKAGE_OUTPUT)/fft-core.89g $(PACKAGE_OUTPUT)/chapter-01.89g --keep x/move-turn

.PHONY: real-check
# THE SHIPPED PACKAGES ON THE CALCULATOR'S OWN SOFTWARE, headless (ti3ds-pc: TiEmu's core,
# the real AMS heap/VAT/archive, MC68000 datasheet cycles), two scenarios in parallel:
# Orbonne as the user reported it (Ramza drawn on Gafgarion's turn, his reach after the
# effect) and two minutes of AI-played battle against ti3ds_baseline.json (frames per
# second, dropped frames, heap margin), no AMS error, no stalled turn. ~25 s after packages.
# The battle plays under the catalogue's costliest draw on Orbonne that a fixed Design makes
# and that installs whole (fx_worst.py), forced from RAM; the baseline is keyed by the catalogue
# and that set: after a catalogue change it is STALE (exit 3), regenerated with --save-baseline.
real-check: packages ti3ds-pc
	$(PY) ../tools/ti3ds_check.py $(PACKAGE_OUTPUT)/fft-core.89g $(PACKAGE_OUTPUT)/chapter-01.89g \
	  --worst packages/chapter-01.json --baseline ti3ds_baseline.json --keep x/ti3ds-check --json x/ti3ds-check/result.json

# ti3ds-pc, built once for every check that runs it (an input of the parallel suites: two
# checks each making it raced on build/gen/cpuemu.c).
.PHONY: ti3ds-pc
ti3ds-pc:
	$(MAKE) -C $(ROOT)/tools/ti3ds build/gen/cpuemu.c
	$(MAKE) -C $(ROOT)/tools/ti3ds

.PHONY: ram-check
# EVERY BATTLE OF THE CHAPTER STARTS AND PLAYS IN THE CALCULATOR'S RAM, read from RAM only.
# Orbonne starts with ~290 bytes of AMS heap free, Gariland with ~900: the margin is the
# map's, so a change that fits one can stop another at "Not enough RAM". The shipped
# packages on ti3ds-pc walk the story through every battle its steps list (victory set in
# State), then each battle plays 20 emulated seconds AI against AI in its own server: the heap at
# its first frame and its lowest block in play, against ram_baseline.json (a drop of over
# 512 bytes fails), no block under 128 between two game frames once the surface layer is in,
# no AMS error. ~2 min after packages (fx_worst.py enumerates every draw, ~15 s cold).
# The heap is walked on every emulated frame (ti3ds monitor.c); the battle-start draw's own
# frame (its part taken with no air, given back within that frame) has its own floor (> 0),
# must be seen where a forced set draws (every Chapter I battle today), in one window, with the
# same blocks on every walk (ti3ds_ram.py DRAW_FLOOR, the proof).
# Each battle plays under the biggest draw in RAM a fixed Design makes that installs whole,
# forced from RAM (fx_worst.py), and every draw the engine can make (every option and seed,
# under its RAM rule) must install whole in the battle's heap hole, each part leaving 256
# bytes (user 2026-12-15: the draw keeps to what fits, surface_pick.inc); the baseline is
# keyed by the catalogue and the forced set (STALE, exit 3, after a catalogue change).
# A new map is covered by its chapter's steps, with nothing to add here.
.PHONY: fx-limits-check
# THE SURFACE EFFECTS AT THE LIMITS (user 2026-12-13): the catalogue's heaviest map with water,
# Finath River (088: 18,352 of 18,520 depth bytes, 52 water tiles, the scenario's storm),
# ripped as a Studio trial route (no record written) with the engine's whole unit table
# (FFT_CORE_UNIT_MAX, 13), on the shipped core, played on ti3ds-pc twice at once: the scenario's
# storm, and the Settings' Weather forced to cloud with Design "fixed 2" (bottom 8 + clouds 63,
# the heaviest set the core's MOD_SURF carries). Each: MOD_SURF's image in the heap exactly when
# the draw keeps a set, 20 s of AI, no stall, no AMS error, a free block over 128 bytes, 18 fps
# or more. ~30 s after packages.
fx-limits-check: packages ti3ds-pc
	$(PY) check_fx_limits.py

.PHONY: fx-costs-check
# The surface effects' cost model against the engine (check_fx_costs.py): each effect alone on
# Gariland, the shipped packages on ti3ds-pc, standing and over 30 game frames of a camera glide;
# fails when studio/effects.py TI_K / PAN_K or surface.inc SURF_SLIDE_K is cheaper than the
# measure (10 % and 3k, 6k panning). ~1.5 min after packages (raw measures cached per build: a
# second run only compares).
fx-costs-check: packages ti3ds-pc
	$(PY) check_fx_costs.py $(PACKAGE_OUTPUT)/fft-core.89g $(PACKAGE_OUTPUT)/chapter-01.89g packages/chapter-01.json

.PHONY: fluidity-check
# THE BATTLE'S SPEED, HELD (user 2026-12-14): Gariland on the shipped packages (ti3ds-pc,
# ram-check's first-frame state), without a surface layer and with the catalogue's costliest
# draw a fixed Design makes that installs whole (fx_worst.py), each held to its own numbers in
# fluidity_baseline.json (the committed code, 2026-12-15): at most 10 % slower (a short count:
# three frames, the layout noise, check_fluidity.py JITTER), 5 % fewer fps. Read from RAM: the cursor over four enemies (each plate within PLATE_MAX), two
# quarter turns, [SHIFT] to the turn menu, Move (reach tiles), the walk, Wait, then two AI turns;
# a lost key press, a later plate, menu or reach, a slower walk, turn or AI phase, or a slower
# player's part fail. Required before an FFT commit, after the guard (ti-commit). ~3 min after
# packages; a deliberate change of pace rewrites the target with check_fluidity.py's
# --save-baseline (its docstring). The target is keyed by the catalogue: after a change of the
# surface effects' catalogue the check says STALE (exit 3) instead of failing on pace.
# fluidity-check, real-check and ram-check log each run and re-record in baseline_history.jsonl,
# and refuse a re-record that drifts from the anchor without --accept-drift (baseline-history-test).
fluidity-check: packages ti3ds-pc
	$(PY) check_fluidity.py $(PACKAGE_OUTPUT)/fft-core.89g $(PACKAGE_OUTPUT)/chapter-01.89g packages/chapter-01.json

.PHONY: fx-limits-bench
# The same battle under every surface option (no layer, the original rain alone, a baked bottom,
# the heaviest set, the Scroll settings, a new draw): fps, dropped frames, longest frame, RAM,
# a table in x/fx-limits/bench.md (campaign/SURFACE_FX.md "At the limits"). ~35 s after packages.
fx-limits-bench: packages ti3ds-pc
	$(PY) check_fx_limits.py --bench --seconds 30

.PHONY: story-check
# Chapter 1's story on the shipped packages, by RAM (ti3ds-pc): Orbonne's first turn (B6, B3,
# E1), the Academy's save prompt and no slot before it (D3), the deployment, Gariland, the
# world map. Optional, ~20 s after an install (~35 s cold); STATES=DIR keeps every moment as
# the 3DS verification set (ti-3ds bugs verify-push).
story-check: packages ti3ds-pc
	$(PY) ../tools/ti3ds_story.py $(PACKAGE_OUTPUT)/fft-core.89g $(PACKAGE_OUTPUT)/chapter-01.89g \
	  --keep x/story-check $(if $(STATES),--states $(STATES))
ram-check: packages ti3ds-pc
	$(PY) ../tools/ti3ds_ram.py $(PACKAGE_OUTPUT)/fft-core.89g $(PACKAGE_OUTPUT)/chapter-01.89g \
	  packages/chapter-01.json --baseline ram_baseline.json --keep x/ram-check

.PHONY: test-states
# Moments of the shipped packages for the person to test in TiEmu: prepared on ti3ds-pc,
# opened with `ti-push NAME` (title, Ramza's menu, his Move, the DEBUG page...). Not in the guard.
test-states: packages
	$(MAKE) -C $(ROOT)/tools/ti3ds build/gen/cpuemu.c
	$(MAKE) -C $(ROOT)/tools/ti3ds
	$(PY) ../tools/ti3ds_states.py $(PACKAGE_OUTPUT)/fft-core.89g $(PACKAGE_OUTPUT)/chapter-01.89g --keep x/ti3ds-check

.PHONY: tiemu-vs-ti3ds
# The same actions on TiEmu (Xvfb :99) and ti3ds-pc from the test states: the battle as the
# game sees it must match; the screens side by side in x/tiemu-vs-ti3ds. Stops a running TiEmu.
# Optional, not a shipping step since 2026-12-15 (always SAME): for a hardware-path doubt only.
tiemu-vs-ti3ds: test-states
	$(PY) ../tools/tiemu_vs_ti3ds.py

.PHONY: resident-check resident-prof placement-test
# THE RESIDENT AND THE MODULE BANKS UNDER THEIR LIMITS, said in the guard's output: the program
# variable against ld-tigcc's 65,514 bytes, each bank against 65,000, the largest functions with
# their calls a frame (resident_report.py; the build prints the same). A crossed limit fails.
resident-check: packages
	$(PY) ../tools/resident_report.py report
# The report's and the placement tool's own tests, offline (<1 s).
placement-test:
	$(PY) ../tools/test_placement.py
test: placement-test
# The calls a game frame that resident_report.py and placement.py read: three profiles of the
# shipped packages on ti3ds-pc (a walk, 60 s of AI turns, a camera scroll), the program located
# by the dumps the build kept. Not in the guard (~1.5 min after packages); then
# `placement.py functions` lists the cold code and where it could go.
resident-prof: packages ti3ds-pc
	$(PY) ../tools/ti3ds_prof.py $(PACKAGE_OUTPUT)/fft-core.89g $(PACKAGE_OUTPUT)/chapter-01.89g x/resident/fftbat.log --keep x/ti3ds-check --top 0 --json x/resident/prof-walk.json
	$(PY) ../tools/ti3ds_prof.py $(PACKAGE_OUTPUT)/fft-core.89g $(PACKAGE_OUTPUT)/chapter-01.89g x/resident/fftbat.log --keep x/ti3ds-check --top 0 --auto 60 --json x/resident/prof-auto.json
	$(PY) ../tools/ti3ds_prof.py $(PACKAGE_OUTPUT)/fft-core.89g $(PACKAGE_OUTPUT)/chapter-01.89g x/resident/fftbat.log --keep x/ti3ds-check --top 0 --scroll 'DOWN:40 RIGHT:40 WAIT:240' --json x/resident/prof-scroll.json
	$(PY) ../tools/resident_report.py report

.PHONY: walk-prof
# Where a walk's frame goes, per function, on the shipped packages and datasheet cycles:
# ti3ds-pc's profiler and the linker's own symbol dump (skill fft-debug). Not in the guard.
walk-prof: packages
	$(MAKE) -C $(ROOT)/tools/ti3ds
	@mkdir -p x/prof
	$(ROOT)/tools/bin/ti-cc -o x/prof/fftbat $(FFT_DEBUG) -DFFT_SURFACE -DFFT_COMBAT_FX -DFFT_FX_KEEP -DFFT_FX_BAKED -DFFT_FX_BANKS -DFFT_FX_IMAGE native_battle.c $(RT_CORE) ../fxdark.s $(ROOT)/lib/unpack68k.s $(ROOT)/tools/extgraph/lib/tilemap.a --dump > x/prof/fftbat.dump
	$(PY) ../tools/ti3ds_prof.py $(PACKAGE_OUTPUT)/fft-core.89g $(PACKAGE_OUTPUT)/chapter-01.89g x/prof/fftbat.dump --keep x/ti3ds-check $(PROF_ARGS)

.PHONY: catalog-fx-test
# CATALOG's own switch: with the effects off the battle must play exactly what a
# build with no `ffex` plays -- the one bit, read where it decides (fx_play.inc).
catalog-fx-test: probe-garfx | fxdata
	$(call probe_cc,garfx,x/qa/catalog-fx,check_catalog_fx.c)
	cd x/qa/fxdata && $(RUN_LOCK) ../catalog-fx
.PHONY: unit-blit-test
unit-blit-test:
	@mkdir -p x/qa
	$(CC) $(PC_CFLAGS) -DRT_DRAW_ROWS=100 -o x/qa/unit-blit-test check_unit_blit.c
	$(RUN_LOCK) ./x/qa/unit-blit-test
.PHONY: secondary-test
secondary-test: probe-gar
	$(call probe_cc,gar,x/qa/secondary-test,check_secondary.c) -w
	cd data && $(RUN_LOCK) ../x/qa/secondary-test
test: secondary-test
.PHONY: encounter-reactions-test
# An encounter unit's reaction as the source loads it (unit_setup.inc unit_reaction): ENTD
# 0x1FE = Counter Tackle when learned, a fixed ENTD id as is, a monster job's innate Counter,
# never saved (check_encounter_reactions.c); the ENTD codes from the disc (test_battle_reactions.py).
encounter-reactions-test: probe-gar
	$(call probe_cc,gar,x/qa/encounter-reactions,check_encounter_reactions.c) -w
	cd data && $(RUN_LOCK) ../x/qa/encounter-reactions
	$(PY) -m unittest discover -s ../tools -p test_battle_reactions.py
test: encounter-reactions-test
.PHONY: permanent-states-test
# What a job or an item gives for good (Undead monsters, immunities), loaded as a battle loads
# it (unit_traits.inc): check_permanent_states.c; every row against the disc: test_battle_reactions.py.
permanent-states-test: probe-gar
	$(call probe_cc,gar,x/qa/permanent-states,check_permanent_states.c) -w
	cd data && $(RUN_LOCK) ../x/qa/permanent-states
test: permanent-states-test
.PHONY: ai-rules-test
# What the AI remembers (traps), keeps (a spell under way) and is told (Auto-battle's orders).
ai-rules-test: probe-gar
	$(call probe_cc,gar,x/qa/ai-rules,check_ai_rules.c) -w
	cd data && $(RUN_LOCK) ../x/qa/ai-rules
test: ai-rules-test
.PHONY: ability-gaps-test
# What later chapters need: the techniques the core cannot play yet (skill fft-abilities) and
# their battles (skill fft-next-chapters) are today's.
ability-gaps-test:
	$(PY) ../tools/ability_gaps.py --check
	$(PY) ../tools/chapter_gaps.py --check
test: ability-gaps-test
.PHONY: status-frames-test
# The reference hash is the one a build that redraws everything produces
# (-DFFT_NO_SETTLE); the two must stay equal.
# 0xA1E1D4AC until the sheet's plate moved to its third chunk: the plate alone was
# 196,704 cycles and, on the first frame beside the tab bar and the sheet's own first
# render, took it to 476,894 -- over the 360k budget. The settled picture is the same
# (core-capacity-render-check's FD25 and E2C3 are unchanged); the first two frames show
# the tab bar and the page before the plate arrives.
# 0x57512F12 until 2027-01-01: a fourth tab (Jobs) and the experience beside the level.
status-frames-test: data/ffcj.bin data/ffgd.bin
	$(CC) $(PC_CFLAGS) -w -DSTATUS_FRAMES_HASH=0x50A51F76UL -o x/qa/status-frames-test \
	  check_status_frames.c $(RT_CORE) $(RT_SW)
	cd data && $(RUN_LOCK) ../x/qa/status-frames-test
test: status-frames-test
test: deploy-test
test: title-test
.PHONY: title-test
title-test: data/fftitle.bin data/ffmg.bin data/ffcp.bin
	@mkdir -p x/qa
	$(CC) $(PC_CFLAGS) -o x/qa/title-test test_title.c $(RT_CORE) $(RT_SW)
	$(RUN_LOCK) ./x/qa/title-test
.PHONY: deploy-test
deploy-test: data/ffflow.bin data/ffmg.bin data/ffcj.bin
	@mkdir -p x/qa
	$(CC) $(PC_CFLAGS) -o x/qa/deploy-test test_deploy.c $(RT_CORE) $(RT_SW)
	$(RUN_LOCK) ./x/qa/deploy-test
	$(CC) $(PC_CFLAGS) -O2 -o x/qa/first-party-check check_first_party.c $(RT_CORE) $(RT_SW)
	$(RUN_LOCK) ./x/qa/first-party-check
.PHONY: flow-menus-test
# Deployment and the scene player replayed with real keys on the PC and the 68000: the
# committed party, its save and the screens must match (check_flow_menus.py, ~21 s).
flow-menus-test: $(TI_FILES)
	$(PY) check_flow_menus.py
test: flow-menus-test
.PHONY: water-scene-test
water-scene-test: data/ffs3.bin data/ffs1.bin
	@mkdir -p x/qa
	$(CC) $(PC_CFLAGS) -o x/qa/water-scene-test test_water_scene.c $(RT_CORE) $(RT_SW)
	$(RUN_LOCK) ./x/qa/water-scene-test
.PHONY: scene-test
scene-test: data/ffs1.bin data/ffs9.bin data/ffsa.bin data/ffsb.bin
	$(CC) $(PC_CFLAGS) -o fftscn_test test_scene.c $(RT_CORE) $(RT_SW)
	$(RUN_LOCK) ./fftscn_test
.PHONY: scene-pack-test
scene-pack-test: data/ffs1.bin ../tools/scene_pack.py
	$(PY) check_scene_pack.py
test: scene-pack-test
# no scene stores a pose a few cells from one already stored, nor one it never draws, ~5 s
.PHONY: pose-doubles-test
pose-doubles-test: data/ffsa.bin
	$(PY) ../tools/pose_doubles.py
test: pose-doubles-test
.PHONY: actor-cache-test
actor-cache-test:
	@mkdir -p x/qa
	$(CC) $(PC_CFLAGS) -o x/qa/actor-cache-test test_actor_cache.c
	$(RUN_LOCK) ./x/qa/actor-cache-test
.PHONY: dialogue-test
dialogue-test:
	$(CC) $(PC_CFLAGS) -o fftscn_dialogue_test test_dialogue.c $(RT_CORE) $(RT_SW)
	$(RUN_LOCK) ./fftscn_dialogue_test
# The party a Gariland victory saves (check.py's "won" case, PC and 68000 alike): map-test,
# manage-test and town-service-test start from it. Made once when missing, never remade by the
# suites (`make check` remakes it): undeclared, those checks passed only in a tree where
# `make check` had run once, and failed in every fresh worktree (2026-12-15). ~25 s.
WON_SAVE := x/check/ffsave_won.sav
$(WON_SAVE): | $(TI_FILES)
	$(PY) check.py --won-only
.PHONY: map-test
map-test: data/ffflow.bin data/ffwm.bin data/ffmg.bin data/ffwb.bin data/ffsh.bin data/ffsk.bin data/ffid.bin $(WON_SAVE)
	$(CC) $(PC_CFLAGS) -o fftmap_test test_worldmap.c $(RT_CORE) $(RT_SW)
	$(RUN_LOCK) ./fftmap_test
.PHONY: manage-test
manage-test: data/ffmg.bin data/ffcj.bin data/ffeg.bin data/ffid.bin data/slot_icons.h $(WON_SAVE)
	$(CC) $(PC_CFLAGS) -o fftmng_test test_manage.c $(RT_CORE) $(RT_SW)
	$(RUN_LOCK) ./fftmng_test
fftmng_pc: manage.c pc_manage_entry.c ../common.h data/slot_icons.h
	$(CC) $(PC_CFLAGS) $(SDL_CFLAGS) -o $@ manage.c $(RT_CORE) $(RT_SW) pc_manage_entry.c $(SDL_LIBS)
.PHONY: save-test
save-test: probe-gar
	$(call probe_cc,gar,fftgar_save_test,test_save.c)
	$(RUN_LOCK) ./fftgar_save_test
.PHONY: job-share-test
# The JP an action spreads to its side in the actor's job, whatever theirs, and a new unit's
# starting JP (rewards.inc, job_share.inc, start_jp.h): who gets them, the cap, a victory only.
job-share-test: probe-gar
	$(call probe_cc,gar,x/qa/job-share,check_job_share.c)
	cd data && $(RUN_LOCK) ../x/qa/job-share
test: job-share-test
.PHONY: status-test
status-test: probe-gar
	$(call probe_cc,gar,fftgar_status_test,test_status.c)
	$(RUN_LOCK) ./fftgar_status_test
.PHONY: abilities-test
abilities-test: probe-gar
	$(call probe_cc,gar,fftgar_abilities_test,test_abilities.c)
	$(RUN_LOCK) ./fftgar_abilities_test
../oracle.h:
	$(MAKE) -C .. oracle.h
# What campaign_assets.py (and the chapter_desc/common_* steps it runs) reads, as an
# empty tree showed (2026-12-04): headers it compiles, banks it pools, the scene oracle.
# chapter_desc's water dump links rt_sw.c, which includes the local AMS fonts (2026-12-15).
assets: data/ffcj.bin data/ffcp.bin data/slot_icons.h data/now_loading.h ../creature_art.h ../contour.h ../fftmesh.bin \
        ../ffti.bin ../fftu.bin ../fftw.bin ../battle.h ../fftiso.bin ../x/opening/choreography/scene-06.json \
        ../opening/data/ffoa.bin $(RT)platform-sw/amsfont.h
	$(PY) ../tools/campaign_assets.py "$(DISC)"
# The Academy bank alone, which the opening's scene sets read: the opening is built
# between it and the rest of the campaign (common_actors.py pools both chapters' frames)
SPRITE_LOOKS := $(wildcard ../manifest/sprites/*.json)
data/ffac.bin data/academy.h &: ../tools/campaign_assets.py ../tools/units.py $(SPRITE_LOOKS) ../ffti.bin ../x/opening/choreography/scene-06.json
	$(PY) ../tools/campaign_assets.py "$(DISC)" --academy-only
../opening/data/ffoa.bin:
	$(MAKE) -C ../opening assets
# The shared actor and blade banks: tools/common_actors.py writes ffca..ffcd and ffcw into both
# data folders, run by either chapter's generator. `packed` converted these before the
# opening's banks, whose assets rerun when their Python changes and rewrote the .bin behind
# them (ship-gate 2026-12-19: "ffca: conflicting data directories", battles that never
# started). The opening's assets come first; its own make says whether they are stale.
# Their own recipe: the pattern rule below is looked up before that stamp has written a bank new
# to this tree, finds no .bin, and the target passed as made (ffcc, 2026-12-31).
ACTOR_89Y := $(patsubst %,data/%.89y,ffca ffcb ffcc ffcd ffcw)
$(ACTOR_89Y): data/%.89y: ../opening/data/assets.stamp
	$(BIN_TO_89Y)
define BIN_TO_89Y
cd data && ../../../../tools/gcc4ti-bin/bin/ttbin2oth -89 dat $*.bin $*
python3 -c "from pathlib import Path; p=Path('$@'); b=bytearray(p.read_bytes()); b[0x49]=3; p.write_bytes(b)"
endef
../opening/data/assets.stamp: FORCE
	$(MAKE) -C ../opening data/assets.stamp
.PHONY: FORCE
FORCE:
../x/opening/choreography/scene-06.json:
	$(MAKE) -C ../opening ../x/opening/choreography/scene-06.json
# fftiso.bin also leaves x/isometric-style/variant-*.raw, which campaign_scenery.py
# reads; built in its own process, because extract.MAP is the campaign map by then
../fftmesh.bin ../ffti.bin ../battle.h ../fftiso.bin:
	$(MAKE) -C .. $(notdir $@)
# The unit frames follow the Sprite Studio records (../Makefile, units.h / weapons.h): asked
# every time, so run_checks' serial phase rebuilds them before its parallel checks (a first
# gate after a merge bringing newer records rebuilt units.h in a parallel check and left the
# opening's ffca stale: "ffca: conflicting data directories"). Up to date, the sub-make is a no-op.
../fftu.bin ../fftw.bin: FORCE
	$(MAKE) -C .. $(notdir $@)
data/%.89y: data/%.bin
	$(BIN_TO_89Y)
fftscn_pc: scene.c pc_entry.c $(RT_CORE) $(RT_SW)
	$(CC) $(PC_CFLAGS) $(SDL_CFLAGS) -o $@ scene.c $(RT_CORE) $(RT_SW) pc_entry.c $(SDL_LIBS)
pc: fftintro_pc fftgar_pc fftbatflow_pc fftdep_pc fftmap_pc fftmng_pc ffttitle_pc
ffttitle_pc: title.c pc_title_entry.c over_code.h ../portrait32.inc data/ffcp.bin save.h save_slots.h mgtext.inc ../choice_menu.h ../choice_menu.inc data/fftitle.bin data/ffmg.bin
	$(CC) $(PC_CFLAGS) $(SDL_CFLAGS) -o $@ title.c $(RT_CORE) $(RT_SW) pc_title_entry.c $(SDL_LIBS)
fftbatflow_pc: flow_battle.c ../fft.c ../fft.h save.h flow.h
	$(CC) $(PC_CFLAGS) $(SDL_CFLAGS) -o $@ flow_battle.c $(RT_CORE) $(RT_SW) pc_entry.c $(SDL_LIBS)
fftdep_pc: deploy.c manage.c deployment.inc save.h flow.h first_party.h luck.h start_jp.h
	$(CC) $(PC_CFLAGS) $(SDL_CFLAGS) -o $@ deploy.c $(RT_CORE) $(RT_SW) pc_entry.c $(SDL_LIBS)
fftmap_pc: worldmap.c save.h
	$(CC) $(PC_CFLAGS) $(SDL_CFLAGS) -o $@ worldmap.c $(RT_CORE) $(RT_SW) pc_map_entry.c $(SDL_LIBS)
fftmap_pc: chapter_end.inc flow.h flow_draw.inc ../scene_fade.inc
fftmap_pc: bar_bank.h ../bar_reader.inc ../dialogue_box.inc ../choice_menu.inc ../item_detail.inc
fftmap_pc: data/ffbr.bin data/ffru.bin
fftbatflow_pc: $(wildcard ../*.inc *.inc *.h) ../opening/opening.inc
fftdep_pc fftmng_pc: $(wildcard *.inc *.h)
fftdep_pc fftmng_pc: ../job_mastery.h ../job_mastery.inc
fftbatflow_pc fftdep_pc fftmng_pc fftgar_pc fftintro_pc fftmap_pc: ../unit_card.h ../unit_card.inc ../portrait32.inc ../choice_menu.h ../choice_menu.inc
fftbatflow_pc fftdep_pc fftmng_pc fftgar_pc fftintro_pc fftmap_pc: save.h save_slots.h
fftbatflow_pc fftdep_pc fftmng_pc fftgar_pc fftintro_pc fftmap_pc ffttitle_pc fftscn_pc: save_types.h
fftscn_pc: flow.h flow_draw.inc save.h ../route_part.h ../view_window.inc ../rain.inc ../snow.inc ../surface_data.h ../bolt.inc
fftmap_pc fftscn_pc fftgar_pc fftintro_pc fftbatflow_pc: ../dialogue_box.inc
fftscn_pc fftgar_pc fftintro_pc: ../beats.inc ../poly_fill.inc ../turn_map.inc ../low_poly.h
fftscn_pc: scene_turn.inc
fftgar_pc fftintro_pc: ../stats.inc ../unit_setup.inc ../formula.inc
fftgar_pc fftintro_pc fftbatflow_pc: ../action_effect.h ../action_resolve.inc
fftgar_pc fftintro_pc fftbatflow_pc: ../status_rules.h ../common.h
fftgar_pc fftintro_pc fftbatflow_pc: ../status_policy.h ../status_unit.h ../status_policy.inc ../status_lifetime.h ../status_control.h ../status_runtime.inc ../turn_order.inc ../setup_glyphs.inc
fftdep_pc fftmap_pc ffttitle_pc fftscn_pc fftmng_pc: ../common.h
fftdep_pc fftmng_pc fftgar_pc fftintro_pc fftbatflow_pc: ../raw_stats.h ../trap_rules.h
fftgar_pc fftintro_pc fftbatflow_pc fftscn_pc: ../core_limits.h ../view_format.h ../archive_art.h ../scene_skip.h
fftgar_pc fftintro_pc fftbatflow_pc: ../chapter.h ../chapters.h ../module.h
fftintro_pc: ../opening/opening.c ../fft.c ../fft.h ../opening/opening.inc pc_entry.c
	$(CC) $(PC_CFLAGS) $(SDL_CFLAGS) -o $@ ../opening/opening.c $(RT_CORE) $(RT_SW) pc_entry.c $(SDL_LIBS)
fftgar_pc: gariland.c ../fft.c ../fft.h
	$(CC) $(PC_CFLAGS) $(SDL_CFLAGS) -o $@ gariland.c $(RT_CORE) $(RT_SW) $(RT)platform-sdl/rt_sdl.c $(SDL_LIBS)
# AMS retains each archived executable's RAM copy until the supervisor returns.
# Keep every child entry a small packed stub, including repeatedly visited menus.
# The blocks that lie idle through a wash, in the order they are given back:
# the companion block (it can be taken back at the impact, so it holds the EARLY
# images), then navbuf. See the fft-assets reference, "the scratch pool".
# Every effect is fitted to this one pool -- that is what makes the recipe hold
# for fifty of them.
#
# TWO BLOCKS, AND IT MUST MATCH THE ENGINE (`fx_baked.h`, FXP_MAX 2). This read
# 4132,3000,6448,9510 until 2026-12-02 and the engine had already dropped the
# last two: the tail of the pose cache is 416 bytes since `AC_N` 42 -> 13, and
# block 3 IS the execution zone MOD_FX runs from, so a bank unpacked there is a
# jump into its own data on the next frame. Eight of the nine ripped banks came
# out in three or four parts and `fx_baked_open` refused every one of them
# (`fxb_parts > FXP_MAX`), so the effects the branch existed to restore drew
# nothing. The numbers are now the blocks that exist: `FFT_CORE_COMPANION_MAX`
# and Gariland's `nav_reserve(MAP_N, 2)`.
#
# RAISE THESE ONLY WITH THE ENGINE. Block 0 is `core_limits.h`; block 1 is the
# map's own envelope, so it is the SMALLEST map a bank has to play on and not
# the biggest -- the engine checks the live `nav_capacity` and stands the bank
# down where it does not fit.
# THE MANIFEST IS THE SOURCE OF TRUTH FOR EVERY EFFECT'S COMMAND.
# `effects.json` holds one line an effect -- the trim a human chose, the pool it
# was judged against, the camera head, and the SHA-256 of the bytes it produced.
# The rules below call it instead of repeating the arguments, because the
# arguments used to live here AND in EFFECT_CHOICES.md and they drifted: E163
# lost its `--fit 400` here while the sheet still claimed it. `make effects-check`
# rebuilds every bank from the ISO and compares the hashes.
FX_MANIFEST := effects.json ../tools/effect_manifest.py
FX_POOL := 9512,3000
# Half of it, as a DECIMATION TARGET and not as a real pool: an effect exported
# against it keeps about half its images and unpacks into the full pool at run
# time exactly as any smaller bank does. It is how a verdict of "take the five
# kilobyte one" is written down (campaign/EFFECT_CHOICES.md).
FX_GAIN_POOL := 4756,1500
OPENING_BANKS := $(addprefix ../opening/data/,$(addsuffix .89y,ffov0 ffov1 ffov2 ffov3 ffoa ffoi ffost ffod ffs0 ffsq))
.PHONY: packed package-probe
package-probe:
	@mkdir -p x/package
	$(ROOT)/tools/bin/ti-cc -o x/package/heapprob probe_package.c
# Generated actor/blade banks have no rule from their scripts, so a tree built before
# 2026-12-04 keeps ZX0 streams the engine misreads: converted in place, a no-op after.
.PHONY: lzsa1-data
lzsa1-data:
	$(PY) ../tools/lzsa1_data.py "$(DISC)"
packed: lzsa1-data data/now_loading.h $(TI_FILES)
	$(MAKE) -C ../opening banks
# THE EFFECT LAYER IS ON, AND THIS IS WHAT IT TOOK.
#
# Linking was never the test: the battle unpacks at the bottom of the heap, the
# zone, companion and depth are taken from the top, and the scene's 53,952-byte
# block has to fit between. Measured in TiEmu on a Titanium with HW3Patch, each
# from a core installed on the clean `hw3` state, Gariland by `fftbat(261)`:
#
#   57,994  no layer                     the scene block is there, it PLAYS
#   59,882  FFT_COMBAT_FX + MOD_FX       refused, until the companion envelope
#                                        gave back the 496 bytes it reserved
#                                        and did not use -- then it PLAYS
#   62,892  the whole layer              PLAYS, with `AC_N` at 13
#
# Three things paid for it, in this order:
#
#   MOD_FX          the shapes, the program player, the keep's blits and the
#                   dimming: 7,042 bytes inside the zone that was ALREADY
#                   allocated. 70,656 -> 62,892 of resident. The only kind of
#                   move that pays -- a kilobyte added to any other heap block
#                   costs exactly what a kilobyte of program costs.
#   the companion   FFT_CORE_COMPANION_MAX 13,312 -> 12,816, the measured image.
#   the banks       the nine decoded effects leave `ffex` (1,464) and `AC_N`
#                   goes 42 -> 13 (6,148), walked down in the emulator: 28
#                   refused with "need 97 KB, free 96 KB", 26 with "need 99,
#                   free 96", 13 started.
#
# WHAT IS STILL OPEN: the image costs +16 % on the frames that draw (Meteor
# 418,810 against 360,000), because `module.py` builds it `-mpcrel`. It is not
# the install and it is not the byte-loop block moves -- both were measured and
# reverted, `campaign/COMBAT_FX.md` says so. `check_capacity_render.py
# --fx-image` is the gate that sees it; without the flag the carrier keeps both
# halves and passes.
#
# THE RESIDENT'S ROOM IS PRINTED BY EVERY BUILD (2026-12-15, RESIDENT_BUDGET.md "The report"):
# the link runs under resident_report.py, which keeps ld-tigcc's statistics and last dumps in
# x/resident/fftbat.log and prints the program's margin, the module banks' and the largest
# functions -- and, when ld-tigcc refuses the program, which functions to look at.
	$(PY) ../tools/resident_report.py link --log x/resident/fftbat.log -- \
	  $(ROOT)/tools/bin/ti-cc -o fftbat -pack ffbcore $(FFT_DEBUG) -DFFT_FRESH_STATICS -DFFT_SURFACE -DFFT_COMBAT_FX -DFFT_FX_KEEP -DFFT_FX_BAKED -DFFT_FX_BANKS -DFFT_FX_IMAGE native_battle.c $(RT_CORE) ../fxdark.s $(ROOT)/lib/unpack68k.s $(ROOT)/tools/extgraph/lib/tilemap.a
	$(ROOT)/tools/bin/ti-cc -o fftscn -pack ffscore native_scene.c $(RT_CORE) $(ROOT)/lib/unpack68k.s $(ROOT)/tools/extgraph/lib/tilemap.a
	$(ROOT)/tools/bin/ti-cc -o fftdep -pack ffpccore native_deploy.c $(RT_CORE) $(ROOT)/tools/extgraph/lib/tilemap.a
	$(ROOT)/tools/bin/ti-cc -o fftmap -pack ffwmcore native_worldmap.c $(RT_CORE) $(ROOT)/lib/unpack68k.s $(ROOT)/tools/extgraph/lib/tilemap.a
	$(ROOT)/tools/bin/ti-cc -o fftmng -pack ffmgcore native_manage.c $(RT_CORE) $(ROOT)/tools/extgraph/lib/tilemap.a
	$(ROOT)/tools/bin/ti-cc -o ffttitle -pack ffttcore native_title.c $(RT_CORE) $(ROOT)/lib/unpack68k.s $(ROOT)/tools/extgraph/lib/tilemap.a
	$(ROOT)/tools/bin/ti-cc -o fftstory $(STORY_LOG) launcher.c
	python3 -c "from pathlib import Path; files=[Path(n) for n in 'ffbcore.89y ffscore.89y ffpccore.89y ffwmcore.89y ffmgcore.89y ffttcore.89y fftdep.89z fftscn.89z fftbat.89z fftmng.89z fftmap.89z ffttitle.89z'.split()]; [(lambda p,b: (b.__setitem__(0x49,3),p.write_bytes(b)))(p,bytearray(p.read_bytes())) for p in files]"
bundle: PACKAGE_COMBINED = $(BUNDLE_OUTPUT)
bundle: packages
	$(PY) ../tools/core_budget.py --group $(BUNDLE_OUTPUT) --out $(BUNDLE_BUDGET)

.PHONY: packages chapter-package packages-check core-packages-check packages-routing-check
.PHONY: core-resources-check
core-resources-check: packages
	$(PY) check_chapter_resources.py --input $(PACKAGE_OUTPUT)/source.89g --out $(PACKAGE_OUTPUT)/resources
packages: packed
	@mkdir -p $(PACKAGE_OUTPUT)
	$(ROOT)/tools/bin/ti-group $(PACKAGE_OUTPUT)/source.89g fftstory.89z ffttitle.89z ffttcore.89y fftmap.89z ffwmcore.89y fftmng.89z ffmgcore.89y fftdep.89z ffpccore.89y fftbat.89z ffbcore.89y fftscn.89z ffscore.89y $(OPENING_BANKS) $(TI_FILES)
	$(PY) ../tools/chapter_packages.py --input $(PACKAGE_OUTPUT)/source.89g --out $(PACKAGE_OUTPUT) $(if $(PACKAGE_COMBINED),--combined $(PACKAGE_COMBINED),) $(foreach spec,$(PACKAGE_CHAPTERS),--chapter $(spec)) --budget $(PACKAGE_BUDGET) --reserve $(PACKAGE_RESERVE)
packages-check:
	$(PY) -m unittest discover -s ../tools -p test_route_containers.py
	$(PY) check_chapter_packages.py --out $(PACKAGE_OUTPUT)/check
core-packages-check: packages-check
chapter-package:
	$(PY) ../tools/chapter_packages.py --reuse-core $(PACKAGE_CORE) --data-dir data --data-dir ../opening/data --out $(PACKAGE_OUTPUT) $(foreach spec,$(PACKAGE_CHAPTERS),--chapter $(spec)) --budget $(PACKAGE_BUDGET) --reserve $(PACKAGE_RESERVE)
packages-routing-check: packages
	$(PY) check_package_routing.py --input $(PACKAGE_OUTPUT)/source.89g --out $(PACKAGE_OUTPUT)/routing

.PHONY: contour-assets
# The tail is shared: ffov0 must match ffcu's, so the opening's copy is attached
# with ours. Without it a change to contour.h leaves the opening banks on the old
# size, archive_art_tail rejects them, and the scene player loads nothing at all -
# which surfaces as a null scene set rather than as a missing picture.
# A frozen package group ages the same way: PILOT_PACKAGE_DIR carries its own
# ffcu, so once contour.h grows, pilot-route-check compiles today's engine
# against yesterday's tail and dies on that same null set at scene(0). Rebuild
# the group (make packages) before reading the failure as a route bug.
contour-assets:
	$(PY) ../tools/view_split.py campaign
	$(PY) ../tools/contour_assets.py --attach data/ffgv0.bin
	$(MAKE) -C ../opening contour-assets
# Ripped artwork, generated like units.h and never committed. Every chapter build
# needs it, because fft.h includes it for FFT_BATTLE.
../creature_art.h: ../tools/other_actors.py
	@test -f "$(DISC)" || { echo "missing the local disc roms/ps1/Final Fantasy Tactics (USA) (not in git)"; exit 1; }
	$(PY) ../tools/other_actors.py --header $@
fftgar_pc fftintro_pc fftbatflow_pc: ../creature_art.h ../status_art.h
pc test cycles ti packed regression-check visual-check: | lzsa1-data contour-assets ../creature_art.h
fftgar_pc: ../config.inc ../contour.h ../contour_art.inc

../contour.h ../contour_art.inc &: ../tools/contour_assets.py ../art.h ../setup_glyphs.inc ../fft.c ../poly_fill.inc ../turn_map.inc ../fft.h ../config.inc ../creature_art.h
	$(PY) ../tools/contour_assets.py
	@touch ../contour.h ../contour_art.inc

fftintro_pc fftgar_pc fftgar_status_test: | contour-assets

# The selected style is an actual bank prerequisite, so .89y wrappers cannot
# silently retain older colours after a phony preparation target runs.
# Gariland's views are its Studio record's approved look (tools/record_views.py, user 2026-12-18)
STUDIO_VIEW_DEPS := ../tools/record_views.py ../studio/build.py ../studio/look.py ../studio/mapstudio.py ../tools/extract.py ../tools/band_views.py
data/ffgv0.bin data/ffgv1.bin data/ffgv2.bin data/ffgv3.bin &: ../manifest/maps/022.json $(STUDIO_VIEW_DEPS)
	$(PY) ../tools/record_views.py 22 data/ffgv
	$(PY) ../tools/contour_assets.py --attach data/ffgv0.bin
	for v in 0 1 2 3; do $(PY) ../tools/band_views.py lzsa1 data/ffgv$$v.bin data/ffgv$$v.bin; done
	touch data/ffgv0.bin data/ffgv1.bin data/ffgv2.bin data/ffgv3.bin
# ...and its turn frames' shades (record_views.py --tiles); `assets` makes the bank itself
data/ffgi.bin: ../manifest/maps/022.json ../tools/record_views.py ../studio/trial.py ../studio/look.py
	$(PY) ../tools/record_views.py 22 --tiles $@
	touch $@
# ffgv0 carries contour.h's archive tail, and contour.h is regenerated after the views
# (fft.c, config.inc, creature_art.h): re-attached before anything reads them, or the
# water dump finds no tail and no map (chapter_desc.py exits 1) and the packages see
# artwork that differs from ffcu, as a tree built before 2026-12-04 did. The opening's
# `banks` does the same for ffov0. Idempotent: rewrites the bank only when it changed.
x/ffgv0-tail: ../contour.h data/ffgv0.bin
	$(PY) ../tools/contour_assets.py --attach data/ffgv0.bin
	@mkdir -p x && touch $@
data/ffgv0.89y: x/ffgv0-tail

# One decoded effect, baked into the frames the TI blits (games/fft/fx_baked.inc).
# E163 is Stasis Sword; its keep set is the one `--ti-roles` and a human settled on.
# A POOL CHANGE MUST RE-EXPORT EVERY BANK. The rules below take the disc and the
# exporter as their prerequisites, not this file, so the two pool values ride in
# a stamp that is rewritten only when they actually change (2026-12-02: they did,
# and nothing re-exported).
data/.fxpool: Makefile
	@printf '%s|%s\n' '$(FX_POOL)' '$(FX_GAIN_POOL)' > $@.new
	@cmp -s $@.new $@ && rm -f $@.new || mv $@.new $@

data/ffe163.bin data/ffe163.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x09b --out data/ffe163.bin

# E173 is Night Sword, the other sword art: same family, same ground anchor.
data/ffe173.bin data/ffe173.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x0a5 --out data/ffe173.bin

# THE FOUR MIGHTY SWORD ARTS (skill set 0x1e), ripped 2026-12-03. Each one is a
# PICTURE in effect-catalog.md, so each ships as a bank and never as a drawn
# primitive. The trims were judged on the PS1-vs-TI reels of `swordart_gif.py`,
# filmed on a duel board; the rows and the numbers are in EFFECT_CHOICES.md.
#
# Shellbust Stab keeps its blade (0) AND its smoke (1). Emitter 4 was dropped:
# it is the impact's light pillar, the vertical column that stood at the end of
# every take. 0.50 and not TI_SCALE because the blade is 73 px wide and a solid
# shape pays by the row.
data/ffe168.bin data/ffe168.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x0a0 --out data/ffe168.bin

# Blastar Punch, and emitter 5 is the half of it that was missing: without it
# the blade fell and vanished in eight images, with it the animation runs 15
# images over 30 ticks and the blade STAYS PLANTED.
#
# `--fit 164`, which is TWICE the camera's reach and deliberate. The original
# sweeps a curved blade down across the WHOLE screen, its top off the edge; at
# `--fit 82` the whole trajectory was squeezed into the camera's 82 rows and the
# blade came out a 30x72 sliver. Fitting it to 164 doubles the render (0.215 ->
# 0.440, box 54x147) and the index carries the 82 cap instead, so the top of the
# fall rides off the top of the screen exactly as it does on the PlayStation.
# `--scale` is the wrong lever here: the fit dominates it.
data/ffe169.bin data/ffe169.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x0a1 --out data/ffe169.bin

# Hellcry Punch: the blade is 5 and emitter 1 is the SMOKE AT THE BASE of it --
# rim 0.00, radial -0.77, the signature of a diffuse emitter. It was missing at
# first and what read as smoke was 5's tip dissolving at the TOP, the wrong end.
#
# EMITTER 9 WAS DROPPED on the 2026-12-03 verdict. It is a 44 px lumpy glyph
# that sits ON TOP of the blade for the whole impact, and against the original
# -- a clean blue lance rising out of a white burst at the feet -- it reads as a
# second puff of smoke at the wrong end. Dropping it also brings the head from
# 88 px to exactly 82, the camera's reach, so nothing rides off the top any
# more, and the bank from 6,400 to 4,723 bytes.
data/ffe170.bin data/ffe170.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x0a2 --out data/ffe170.bin

data/ffe171.bin data/ffe171.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x0a3 --out data/ffe171.bin

# The rest of Orlandu's sword arts, each trimmed the same way: the emitters that
# carry the OBJECT are kept, the haloes and loose sparks dropped (the per-emitter
# sheets `--keep <n>` draws are what the choice is made on). Holy Explosion 0x09f
# is deliberately absent: it is a MIPS routine (update_ring_stack_mesh_state), not
# a cast of quads, and wants a native primitive rather than a bank.
data/ffe164.bin data/ffe164.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
# Split Punch is its SWORD, and the sword was the one thing that did not read:
# at 0.414 it was a fifteen-pixel sliver beside Lightning Stab's thirty-three.
# Emitter 11's shard chain was what cost it that scale. Dropped, the sword (0),
# its three rising glyphs (1) and its impact (8) fit at full TI_SCALE: 32x175,
# 32 of 32 images, 333,826 -- the glyphs are free, same peak frame either way.
	$(PY) ../tools/effect_manifest.py build 0x09c --out data/ffe164.bin

data/ffe165.bin data/ffe165.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x09d --out data/ffe165.bin

data/ffe166.bin data/ffe166.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
# Lightning Stab drops its bolts and keeps its BLADE, which is the thing that
# reads. They were also what made it the one effect that could not grow: a row
# is stored as ONE run, the bolt is diagonal, and most rows then spanned from
# the blade to the streak with the blit paying the gap -- 69x121 measured
# 415,622. The blade alone is 31x65 at TI_SCALE, so it is rendered LARGER than
# the original instead: the decoder draws quads, so a bigger scale is a bigger
# render and not an upscale. 0.62 puts the blade at 77 px, three times a unit,
# and measures 339,780; 0.68 is 357,666 and 0.80 is 392,336 -- a solid shape
# costs about 2,400 cycles a row of box and the wall is right there.
	$(PY) ../tools/effect_manifest.py build 0x09e --out data/ffe166.bin

data/ffe172.bin data/ffe172.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x0a4 --out data/ffe172.bin

# Fire 2, the first spell that is not a sword art, and the first trim where
# "keep the object, drop the light" MISFIRES. Emitter 0 is the biggest by far
# (1,716 sprites) and emitter 1 carries 290 flat quads -- the signature of the
# light -- so the first pass kept 0 and dropped 1, and the fireball disappeared:
# emitter 0 is only the trail that descends, and the explosion everybody
# remembers IS the flat-heavy emitter 1. On an elemental spell the big flat quad
# is the object. Look at the frames; the quad census does not decide this.
#
# Scale 0.55 and not higher. A blade is a thin run of one or two bytes a row and
# a fireball is a solid block of six, so the same frame count costs three times
# as much -- the picture is already SHORTER than the sword arts (40 px above the
# feet against Stasis Sword's 82) and what it costs is width, not height.
# Flare, at the "small" variant: eight of its thirty-six images. The verdict was
# that a fireball reads by its shape and not by its frame rate, and 3 KB against
# 6.3 is worth the 3.3 fps.
data/ffe031.bin data/ffe031.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x01f --out data/ffe031.bin

# Haste, and its trim is the finding: its identity is the green roman numerals
# rising around the unit -- emitter 2, six hundred sprites -- which the first
# trim `1,3,4` threw away for the two rings. The scale comes from filming the
# original in a real battle (effect_film_ps1.py): 58x64 px against a soldier's
# 35, so x1.6 a unit, which on a 26 px unit is 34 px above the feet = 0.55.
# The 0.9 that was tried first was twice too big and nothing in the decoded
# data could have said so.
data/ffe032.bin data/ffe032.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x020 --out data/ffe032.bin

# Cure 2, also played by Cure; Potion, also played by every consumable but Phoenix Down
# (`shared` rows of effects.json: an index line, no second bank).
data/ffe002.bin data/ffe002.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x002 --out data/ffe002.bin

data/ffe260.bin data/ffe260.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x170 --out data/ffe260.bin

# The monsters' techniques (EFFECT_PLAN.md, tier 1)
data/ffe316.bin data/ffe316.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x109 --out data/ffe316.bin

data/ffe317.bin data/ffe317.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_mesh.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x10a --out data/ffe317.bin
data/ffe318.bin data/ffe318.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_mesh.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x10b --out data/ffe318.bin
data/ffe322.bin data/ffe322.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x10f --out data/ffe322.bin
data/ffe327.bin data/ffe327.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x114 --out data/ffe327.bin
data/ffe328.bin data/ffe328.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x115 --out data/ffe328.bin
data/ffe336.bin data/ffe336.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_mesh.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x11d --out data/ffe336.bin
data/ffe337.bin data/ffe337.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x11e --out data/ffe337.bin
data/ffe342.bin data/ffe342.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x123 --out data/ffe342.bin
data/ffe359.bin data/ffe359.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x134 --out data/ffe359.bin
data/ffe356.bin data/ffe356.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x131 --out data/ffe356.bin

data/ffe014.bin data/ffe014.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
	$(PY) ../tools/effect_manifest.py build 0x00e --out data/ffe014.bin
data/ffe017.bin data/ffe017.89y &: $(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool
# ...and --speed, because 76 ticks is 2.53 s and the sword arts run 26 to 44.
# The engine shows image `(wash_t - 1) * frames / ticks`, so a shorter tick count
# plays the SAME thirty-eight images in less time: 1.40 s, and not one byte
# different. It is the one lever here that costs nothing at all.
	$(PY) ../tools/effect_manifest.py build 0x011 --out data/ffe017.bin

# The ability -> effect index the engine reads. An `@N` entry is NATIVE: Holy
# Explosion (0x09f) is a MIPS routine, not a cast of quads, and it is drawn by
# fx_play.inc's own ring-stack renderer -- no bank, no archive, no pool.
# Holy (0x00f, @2) and Meteor (0x02c, @3) are drawn for the opposite reason:
# they CANNOT be baked. Holy stands 128 px above feet the camera reaches 82
# above and keeps sixteen of its seventy-seven images; Meteor's own file halves
# the view and pans 593 px into the sky. Both measured in EFFECT_CHOICES.md.
# Meteor carries the `*`: its emitters are anchored to the map centre, so it
# plays once over the area and the victims are then walked for their numbers.
# The ability -> bank index the engine reads. Adding an effect is a line here and
# its bank; removing one is deleting the line. No code change either way.
# A `*` after the head marks an effect the original plays ONCE OVER THE AREA,
# after which the victims are walked for their numbers alone; without it the
# animation replays on each victim in turn. It is read off the effect's own cast
# records (`effect_anim.py --ti-plan` prints it as "played") and none of the
# seven below carries it -- all seven are per-victim effects.
# THE SHAPE TABLES ARE DATA, AND THEY RIDE IN `ffex`. One row per TI frame,
# five bytes -- the camera and the largest blob's centre and radii, straight out
# of the decoder (`effect_shape.py`). Compiled into the program they were 385
# bytes for Holy and 320 for Meteor plus a rebuilt core for every effect added;
# in the archive they are read in place and cost the battle resident nothing,
# which is what `fx_bank.h` promises this index costs.
# `effect_anim` reads the pictures through `effect_rip` and `effect_mesh`: both are
# prerequisites, or a reader fix (369647d, the palette offset) rebuilds no table and the
# manifest records programs drawn from the old one.
FX_SHAPE_TOOLS := ../tools/effect_shape.py ../tools/effect_anim.py ../tools/effect_rip.py ../tools/effect_mesh.py
data/ffsh_holy.bin: $(FX_SHAPE_TOOLS)
	$(PY) ../tools/effect_shape.py 15 --name holy --keep 'mesh,0,1,2' --bin data/ffsh_holy.bin
data/ffsh_meteor.bin: $(FX_SHAPE_TOOLS)
	$(PY) ../tools/effect_shape.py 47 --name meteor --centre 42,96,0 --keep '0,2' --bin data/ffsh_meteor.bin

# A RECORDED PROGRAM, which is what an effect becomes once its drawing has been
# captured. The per-effect logic -- phases, ramps, hashes, constants -- is
# resolved once here, offline, and the engine replays a list of calls. The
# recording is taken from the primitive ITSELF (`-DFFT_FX_RECORD`), so the
# replay is bit-identical by construction: Meteor 296A, Holy 1261.
# Ring, Holy and Meteor are recorded from their native primitives (FXN_RINGSTACK 1,
# FXN_HOLY 2, FXN_METEOR 3, `-DFFT_FX_PRIMITIVES -DFFT_FX_RECORD`) by the same
# `effect_record.py` as the nine shapes below: re-recorded 2026-12-04, byte-identical
# to the programs shipped since 2026-12-01. Holy and Meteor's natives read their
# shape tables; Ring has none.
data/ffpz_ring.bin: ../tools/effect_record.py ../tools/effect_program.py
	$(PY) ../tools/effect_record.py 0x09f --prim 1 --table ring --ticks 41 --head 82 --out $@
data/ffpz_holy.bin: ../tools/effect_record.py ../tools/effect_program.py data/ffsh_holy.bin
	$(PY) ../tools/effect_record.py 0x00f --prim 2 --table holy --ticks 77 --head 66 --out $@
data/ffpz_meteor.bin: ../tools/effect_record.py ../tools/effect_program.py data/ffsh_meteor.bin
	$(PY) ../tools/effect_record.py 0x02c --prim 3 --table meteor --global --ticks 150 --head 66 --out $@

# THE INDEX IS PROGRAMS ONLY (fx_play.inc: "THE DECODED BANKS ARE OFF").
#
# A bank is one effect's frames, decoded and packed: 3.3 KB of archive apiece,
# four pool blocks to unpack into, and one of those blocks is the execution zone
# the shapes now run from. A recorded program is the same effect as a list of
# shape calls: 1.2 KB, one block, nothing in the resident. For the seventy-five
# of the ripping plan that is 90 KB of archive against 250 KB and a conflict.
#
# So the nine banked abilities leave the index until they come back as programs,
# and their banks stay in `data/` for the recordings to be taken from. Bringing
# one back is its line here plus -DFFT_FX_BANKS; the engine reads this file and
# nothing else.
#	0x011:ffe017:40 0x01f:ffe031:44 0x020:ffe032:34
#	0x09b:ffe163:82 0x09c:ffe164:82 0x09d:ffe165:82 0x09e:ffe166:77
#	0x0a4:ffe172:63 0x0a5:ffe173:79

# THE NINE RIPPED ABILITIES, AS TABLES AND NOT AS BANKS.
#
# They were exported as decoded banks (FFZ5, 3 to 7 KB apiece) and left the
# index when the drawing moved into MOD_FX: a bank wants the ZX0 unpacker and
# the blitter in the battle RESIDENT -- 1,387 bytes, measured 2026-12-02, which
# puts it 614 over the AMS limit -- and four pool blocks, one of them the zone
# the image runs from. `effect_shape.py` takes the same original and keeps what
# an effect of this kind IS: the largest blob's centre and radii per TI frame,
# five bytes. 68 to 193 bytes each, read in place, drawn by `FXN_SHAPE` (@4).
# The banks stay in `data/` because the sheets were judged on them.
FX_SHAPES := swordstasis swordsplit swordcrush swordstab sworddark swordnight \
	haste fire2 flare
data/ffsh_swordstasis.bin: ../tools/effect_shape.py ../tools/effect_anim.py
	$(PY) ../tools/effect_shape.py 163 --name swordstasis --keep 0,2,3,4,5,6,9,10 --bin $@
data/ffsh_swordsplit.bin: ../tools/effect_shape.py ../tools/effect_anim.py
	$(PY) ../tools/effect_shape.py 164 --name swordsplit --keep 0,1,8 --bin $@
data/ffsh_swordcrush.bin: ../tools/effect_shape.py ../tools/effect_anim.py
	$(PY) ../tools/effect_shape.py 165 --name swordcrush --keep 0,3,5 --bin $@
data/ffsh_swordstab.bin: ../tools/effect_shape.py ../tools/effect_anim.py
	$(PY) ../tools/effect_shape.py 166 --name swordstab --keep 0,1,8 --bin $@
data/ffsh_sworddark.bin: ../tools/effect_shape.py ../tools/effect_anim.py
	$(PY) ../tools/effect_shape.py 172 --name sworddark --keep 0,3,4 --bin $@
data/ffsh_swordnight.bin: ../tools/effect_shape.py ../tools/effect_anim.py
	$(PY) ../tools/effect_shape.py 173 --name swordnight --keep 0,1,2 --bin $@
data/ffsh_haste.bin: ../tools/effect_shape.py ../tools/effect_anim.py
	$(PY) ../tools/effect_shape.py 32 --name haste --keep 1,2,3,4 --bin $@
data/ffsh_fire2.bin: ../tools/effect_shape.py ../tools/effect_anim.py
	$(PY) ../tools/effect_shape.py 17 --name fire2 --keep 0,1 --bin $@
data/ffsh_flare.bin: ../tools/effect_shape.py ../tools/effect_anim.py
	$(PY) ../tools/effect_shape.py 31 --name flare --keep 4,5 --bin $@


# AND THE PROGRAM EACH OF THEM SHIPS AS. `FXN_SHAPE` draws what the table says
# and nothing else, so the recording is one `blob` a tick -- 262 to 400 bytes
# packed, against 3 to 7 KB for the same ability as a decoded bank, and against
# the 1,387 bytes of battle resident a bank's unpacker and blitter cost.
# These are EXPLICIT rules on purpose: `data/ffpz_%.bin: data/ffpg_%.bin` would
# otherwise look for a recording that no `-DFFT_FX_RECORD` run of the shape
# primitive ever writes under that name.
data/ffpz_swordstasis.bin: ../tools/effect_record.py ../tools/effect_program.py data/ffsh_swordstasis.bin
	$(PY) ../tools/effect_record.py 0x09b --prim 4 --table swordstasis --ticks 48 --head 82 --out $@
data/ffpz_swordsplit.bin: ../tools/effect_record.py ../tools/effect_program.py data/ffsh_swordsplit.bin
	$(PY) ../tools/effect_record.py 0x09c --prim 4 --table swordsplit --ticks 64 --head 82 --out $@
data/ffpz_swordcrush.bin: ../tools/effect_record.py ../tools/effect_program.py data/ffsh_swordcrush.bin
	$(PY) ../tools/effect_record.py 0x09d --prim 4 --table swordcrush --ticks 42 --head 82 --out $@
data/ffpz_swordstab.bin: ../tools/effect_record.py ../tools/effect_program.py data/ffsh_swordstab.bin
	$(PY) ../tools/effect_record.py 0x09e --prim 4 --table swordstab --ticks 26 --head 77 --out $@
data/ffpz_sworddark.bin: ../tools/effect_record.py ../tools/effect_program.py data/ffsh_sworddark.bin
	$(PY) ../tools/effect_record.py 0x0a4 --prim 4 --table sworddark --ticks 44 --head 63 --out $@
data/ffpz_swordnight.bin: ../tools/effect_record.py ../tools/effect_program.py data/ffsh_swordnight.bin
	$(PY) ../tools/effect_record.py 0x0a5 --prim 4 --table swordnight --ticks 64 --head 79 --out $@
data/ffpz_haste.bin: ../tools/effect_record.py ../tools/effect_program.py data/ffsh_haste.bin
	$(PY) ../tools/effect_record.py 0x020 --prim 4 --table haste --ticks 56 --head 34 --out $@
data/ffpz_fire2.bin: ../tools/effect_record.py ../tools/effect_program.py data/ffsh_fire2.bin
	$(PY) ../tools/effect_record.py 0x011 --prim 4 --table fire2 --ticks 42 --head 40 --out $@
data/ffpz_flare.bin: ../tools/effect_record.py ../tools/effect_program.py data/ffsh_flare.bin
	$(PY) ../tools/effect_record.py 0x01f --prim 4 --table flare --ticks 72 --head 44 --out $@

$(foreach g,$(FX_GROUPS),data/$(g).bin data/$(g).89y) &: ../tools/effect_group.py $(addsuffix .bin,$(addprefix data/,$(FX_BANKS)))
	$(PY) ../tools/effect_group.py data $(addsuffix .bin,$(addprefix data/,$(FX_BANKS)))

data/ffex.bin: ../tools/effect_index.py $(FX_MANIFEST) data/ffpz_ring.bin data/ffpz_holy.bin data/ffpz_meteor.bin \
               $(addsuffix .bin,$(addprefix data/,$(FX_BANKS)))
	$(PY) ../tools/effect_index.py data/ffex.bin $$($(PY) ../tools/effect_manifest.py index)

# AND THE HASHES ARE A GATE. The export is deterministic -- same disc, same
# arguments, same bytes -- so a bank that comes out different means the pipeline
# changed, and somebody has to say so. Needs the local ISO; without it the
# command says which entries it could not rebuild and checks the rest.
.PHONY: effects-check
effects-check: $(FX_MANIFEST)
	$(PY) ../tools/effect_manifest.py check


data/ffgd.bin: data/ffgv0.bin data/ffgv1.bin data/ffgv2.bin data/ffgv3.bin   # its SC_H and surface pool read them
data/ffgd.bin: water_dump.c ../ring_scene.inc   # its glints and MOVE_SEEN table (seen.bin)
# (that dump compiles fft.c: the bodies' names, ../units.h, first -- the gate, 2026-12-26, a new one)
# ... and it copies data/actors.h's numbers, which the opening's assets write (common_actors.py)
data/ffgd.bin: ../fftu.bin ../fftw.bin ../opening/data/assets.stamp
data/ffgd.bin: ../tools/chapter_desc.py ../tools/scene_staging.py ../tools/sky_openings.py $(wildcard ../manifest/scenes/*.json) ../tools/surface_data.py ../tools/surface_fx.py ../studio/effects.py ../studio/fxpick.py ../core_limits.h data/battle.h data/interface.h ../map.h data/actors.h data/ffcj.bin data/ffcp.bin $(RT)platform-sw/amsfont.h | x/ffgv0-tail
	$(PY) ../tools/chapter_desc.py campaign

# the poses' numbers (../units.h) and each ability's gesture (data/weapons.h), generated: a tree kept
# from before a new pose compiled the modules on the old ones (the gate, 2026-12-25)
data/ffbm.bin data/ffbn.bin data/ffbo.bin data/ffbp.bin data/ffbq.bin: ../fftu.bin ../fftw.bin ../opening/data/assets.stamp
data/ffbm.bin data/ffbn.bin data/ffbo.bin data/ffbp.bin data/ffbq.bin &: data/surface_set.h data/surface_parts.h ../tools/module.py battle.c ../fft.c ../fft.h ../core_limits.h ../chapter.h ../module.h ../unit_card.h ../choice_menu.h ../action_effect.h ../status_rules.h ../status_policy.h ../status_unit.h ../status_lifetime.h ../status_control.h ../reflect_rules.h ../common.h $(wildcard ../*.inc ../*.h *.inc *.h) ../opening/opening.inc
	$(PY) ../tools/module.py data/ffbm.bin battle.c 37 --second data/ffbn.bin --third data/ffbo.bin --fourth data/ffbp.bin --fifth data/ffbq.bin --companion MOD_COMPANION --companion-peer MOD_SAVE_READER,MOD_BODY --own MOD_SURF,MOD_SCENARIO
	@touch data/ffbm.bin data/ffbn.bin data/ffbo.bin data/ffbp.bin data/ffbq.bin data/modules.h
# MOD_SURF's parts, from the same sources (the base, in ffbm, reads surface_parts.h)
data/ffsurf1.bin data/ffsurf2.bin data/surface_parts.h &: ../tools/surface_parts.py ../tools/surface_fx.py ../tools/module.py ../surface_ids.h battle.c ../fft.c ../fft.h ../core_limits.h ../module.h $(wildcard ../*.inc ../*.h *.inc *.h)
	$(PY) ../tools/surface_parts.py
	@touch data/ffsurf1.bin data/ffsurf2.bin data/surface_parts.h

data/ffcp.bin ../opening/data/ffcp.bin &: ../tools/common_portraits.py ../tools/identity_assets.py ../tools/management_data.py ../tools/units.py ../tools/opening_assets.py $(SPRITE_LOOKS)
	$(PY) ../tools/common_portraits.py "$(DISC)"
	@touch data/ffcp.bin ../opening/data/ffcp.bin
data/slot_icons.h: ../tools/slot_icons.py
	$(PY) ../tools/slot_icons.py "$(DISC)" $@

data/now_loading.h: ../tools/now_loading.py
	$(PY) ../tools/now_loading.py "$(DISC)" $@

data/ffload.bin: ../tools/loading.py ../tools/module.py loading.c pack_check.c pack_format.h data/now_loading.h
	$(PY) ../tools/loading.py $@

data/ffmg.bin: ../tools/management_data.py $(SPRITE_LOOKS) ../tools/battle.py ../tools/units.py ../tools/interface.py data/ffcp.bin
	$(PY) ../tools/management_data.py "$(DISC)" $@

data/ffcj.bin ../opening/data/ffcj.bin &: ../tools/common_tables.py ../tools/battle.py ../tools/management_data.py
	$(PY) ../tools/common_tables.py "$(DISC)"

data/ffwm.bin: ../tools/world_assets.py $(SPRITE_LOOKS) ../tools/management_data.py ../tools/units.py ../tools/interface.py
	$(PY) ../tools/world_assets.py "$(DISC)" $@

data/ffsh.bin: ../tools/shop_assets.py ../tools/story_encounter.py ../manifest/encounters.json data/ffdd.bin data/ffkd.bin data/ffld.bin data/ffud.bin data/ffnd.bin data/ffqd.bin data/ffvd.bin data/ff1d.bin data/ffhd.bin data/ffjd.bin ../tools/world_assets.py ../tools/management_data.py packages/shipped.json
	$(PY) ../tools/shop_assets.py "$(DISC)" $@

data/ffid.bin: ../tools/item_help.py ../tools/management_data.py
	$(PY) ../tools/item_help.py "$(DISC)" $@

data/ffsk.bin: ../tools/shop_scene.py ../tools/town_service_assets.py ../tools/units.py ../tools/common_portraits.py
	$(PY) ../tools/shop_scene.py "$(DISC)" $@

data/bar-assets.stamp: ../tools/bar_assets.py ../tools/rumor_rules.py ../tools/town_service_assets.py ../tools/shop_scene.py packages/chapter-01.json data/ffmg.bin
	$(PY) ../tools/bar_assets.py "$(DISC)" data --chapter-spec packages/chapter-01.json
	@touch $@
# A rule edit must not change dates of identical reviewed artwork/data variables.
data/ffbr.bin data/ffru.bin: | data/bar-assets.stamp
	@test -f $@ || $(PY) ../tools/bar_assets.py "$(DISC)" data --chapter-spec packages/chapter-01.json

.PHONY: bar-test
bar-test:
	$(PY) check_bar_service.py
.PHONY: rumor-rules-test
rumor-rules-test:
	$(PY) -m unittest discover -s ../tools -p test_rumor_rules.py
	$(PY) check_rumor_rules.py

.PHONY: proposition-rules-test
proposition-rules-test:
	$(PY) check_proposition_rules.py

.PHONY: proposition-rewards-test
proposition-rewards-test:
	$(PY) check_proposition_rewards.py

.PHONY: town-service-test town-service-native-test
town-service-test: $(WON_SAVE)
	$(PY) check_town_complete.py

# Explicit opt-in: changed layout/pointers/supervisor/compositor, no emulator.
town-service-native-test:
	$(PY) check_town_native.py

.PHONY: shop-review
shop-review: data/ffwm.bin data/ffmg.bin data/ffwb.bin data/ffsh.bin data/ffsk.bin
	@mkdir -p x/shop-review
	$(CC) $(PC_CFLAGS) -o x/check/preview_shop preview_shop.c $(RT_CORE) $(RT_SW)
	cp x/check/ffsave_won.sav data/ffsave.sav
	cd data && $(RUN_LOCK) ../x/check/preview_shop ../x/shop-review ../x/check/ffsave_won.sav
	rm -f data/ffsave.sav

data/ffwb.bin: ../tools/breeding_rules.py
	$(PY) ../tools/breeding_rules.py "$(DISC)" $@
data/ffeg.bin: ../tools/egg_art.py
	$(PY) ../tools/egg_art.py "$(DISC)" $@ --pooled
data/ffma.bin: ../tools/monster_formation_bank.py ../tools/monster_appearance.py x/monster-family-review/ffmr.bin
	$(PY) ../tools/monster_formation_bank.py x/monster-family-review/ffmr.bin $@
# The selected-family bank and rows, and the private animation review the bodies are
# gated on: both from the disc (the review runs retail MIPS under Unicorn, symbols from
# sources/fft_decomp, tools/fetch-decomp.sh), no human input (STUDIO_PLAN.md P1).
# Both reviews rewrite their files only when they change: touched after, or a script newer
# than their output ran them on every guard (~60 s under load, 2026-12-15).
# A family's look approved in the Sprite Studio (monster_appearance.approved_look) redraws it;
# the other characters' records do not.
MONSTER_LOOKS := $(wildcard $(foreach k,cyoko gob bom hyou ika sukeru yurei arli tori uri ki minota mol behi dora1 dora2,../manifest/sprites/$(k).json))
x/monster-family-review/ffmr.bin x/monster-family-review/results.json &: ../tools/monster_formation_review.py ../tools/monster_eyes.py ../tools/monster_appearance.py $(MONSTER_LOOKS)
	$(PY) ../tools/monster_formation_review.py "$(DISC)" x/monster-family-review
	@touch x/monster-family-review/ffmr.bin x/monster-family-review/results.json
x/monster-combat-review/results.json: ../tools/monster_combat_review.py ../tools/monster_eyes.py x/monster-family-review/results.json $(MONSTER_LOOKS)
	$(PY) ../tools/monster_combat_review.py
	@touch $@
# The wide battle bodies (MONSTER_BODY.md). All sixteen appearances, not just the ten
# the chapter's own encounters place: the player may breed any family and deploy it.
# They pass one archive variable, so the loader reads ffmb, ffmc then ffmd.
MONSTER_BODY_FAMILIES ?= all
data/ffmb.bin data/ffmc.bin data/ffmd.bin &: ../tools/monster_body_assets.py ../tools/monster_eyes.py ../tools/monster_body_bank.py ../tools/monster_appearance.py x/monster-family-review/ffmr.bin x/monster-combat-review/results.json $(MONSTER_LOOKS)
	$(PY) ../tools/monster_body_assets.py --families $(MONSTER_BODY_FAMILIES) -o data/ffmb.bin --preview x/monster-body/sheet.png
	@touch data/ffmb.bin data/ffmc.bin data/ffmd.bin
# The techniques' own gestures: references into the three banks above, and what they lack.
data/ffme.bin: ../tools/monster_gestures.py ../tools/action_anims.py effects.json data/ffmb.bin data/ffmc.bin data/ffmd.bin
	$(PY) ../tools/monster_gestures.py -o $@

FLOW_STATE := x/mandalia/gariland-deployment.state
$(FLOW_STATE):
	$(PY) ../tools/mandalia_preflight.py "$(DISC)"
# The roster's random rolls (recruits' raw stats, inventory, deployment record) are
# frozen in the manifest: the extractor reads only the disc. `make flow-fixture`
# re-freezes them from the emulator's Gariland door (STUDIO_PLAN.md P1).
FLOW_FIXTURE := ../manifest/flow-roster.json
$(STORY_BANKS:%=data/%.bin) &: ../tools/story_encounter.py ../tools/event_staging.py ../tools/unit_draws.py ../manifest/encounters.json ../tools/battle.py ../tools/chapter_desc.py ../tools/sky_openings.py ../tools/units.py ../tools/surface_data.py $(STORY_MAPS)
	$(PY) ../tools/story_encounter.py "$(DISC)"
data/ffgo.bin: ../tools/objective_bank.py ../tools/banner.py ../manifest/objectives.json
	$(PY) ../tools/objective_bank.py ../manifest/objectives.json $@
data/ffflow.bin: ../tools/story_encounter.py ../tools/event_staging.py ../manifest/encounters.json data/ffdd.bin data/ffkd.bin data/ffld.bin data/ffud.bin data/ffnd.bin data/ffqd.bin data/ffvd.bin data/ff1d.bin data/ffhd.bin data/ffjd.bin
data/ffflow.bin: ../tools/flow_assets.py ../tools/common_portraits.py ../tools/scene_staging.py $(wildcard ../manifest/scenes/*.json) ../tools/shared_font_assets.py $(ROOT)/lib/bitmap_font.py $(FLOW_FIXTURE)
	$(PY) ../tools/flow_assets.py "$(DISC)" --fixture $(FLOW_FIXTURE)
.PHONY: flow-fixture
flow-fixture: $(FLOW_STATE)
	$(PY) ../tools/flow_assets.py "$(DISC)" $(FLOW_STATE) --write-fixture $(FLOW_FIXTURE)
data/fftitle.bin: ../tools/title_assets.py
	$(PY) ../tools/title_assets.py "$(DISC)"

data/ffbm.bin: $(ROOT)/lib/bitmap_font.c $(ROOT)/lib/bitmap_font.h
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../low_poly.h ../tactical_grid.h
fftscn_pc fftbatflow_pc: $(ROOT)/lib/bitmap_font.c $(ROOT)/lib/bitmap_font.h

data/ffs2.bin: ../tools/scenes.py
	$(PY) ../tools/scenes.py
# the story scenes between the battles (tools/scenes.py CHAPTER), their poses in ffsr: the stage
# records, the looks of their people, and the common banks they borrow poses from; a scene on a map
# that is fought on reads that battle's views (scene_stage.battle_view)
STAGES := $(filter-out ../manifest/scenes/stages/001.json,$(wildcard ../manifest/scenes/stages/*.json))   # (001: the opening's)
# (Orbonne's views are the opening's: remade first when its record or the look changed, or the
# scenes on it compare themselves with yesterday's water)
../opening/data/ffov0.bin: ../manifest/maps/056.json ../studio/build.py ../studio/look.py
	$(MAKE) -C ../opening data/ffov0.bin
data/ffsa.bin data/ffsb.bin data/ffsr.bin data/ffs1.bin &: ../opening/data/ffov0.bin ../tools/scenes.py ../tools/scene_pack.py ../tools/scene_stage.py ../tools/scene_picture.py ../tools/band_views.py ../tools/still_picture.py ../tools/blast_assets.py ../tools/effect_anim.py packages/shipped.json $(STORY_MAPS) ../studio/look.py $(STAGES) ../tools/igros_scene.py $(SPRITE_LOOKS) ../opening/data/assets.stamp
	$(PY) ../tools/scenes.py chapter
# ffs9, Alazlam's introduction, before Orbonne (tools/prologue.py)
data/ffs9.bin: ../tools/prologue.py ../tools/scenes.py ../manifest/prologue_words.json data/ffcu.bin
	$(PY) ../tools/prologue.py "$(DISC)"
# ffs3, the Citadel of Igros with its waterfalls (WATERFALL.md milestone 1): the review set the
# water's own test plays; the game's is the scene 01c of ffsa
data/ffs3.bin: ../tools/igros_scene.py ../tools/scenes.py ../tools/extract.py ../tools/isometric_style.py
	$(PY) ../tools/igros_scene.py "$(DISC)"

.PHONY: white-title-review
white-title-review: $(TI_FILES) $(OPENING_BANKS)
	$(PY) review_white_titles.py

data/ffbm.bin fftbat_pc fftgar_pc fftintro_pc fftbatflow_pc: ../module_bank.h

.PHONY: core-full-grid-check
core-full-grid-check: $(CORE_BANKS) data/ffgd.89y
	$(MAKE) -C ../opening data/ffod.89y
	$(PY) check_full_grid.py

.PHONY: core-surface-check
core-surface-check: $(CORE_BANKS) data/ffgd.89y
	$(MAKE) -C ../opening data/ffod.89y
	$(PY) check_surface.py
	$(PY) check_surface_battle.py

.PHONY: core-jump-check
core-jump-check: $(CORE_BANKS) data/ffgd.89y
	$(MAKE) -C ../opening data/ffod.89y
	$(PY) check_jump_surface.py
	$(PY) check_jump_battle.py
	$(PY) check_jump_graph.py

.PHONY: core-profile-check core-profile-deep-check
core-profile-check:
	$(PY) check_surface_profile.py
core-profile-deep-check:
	$(PY) check_surface_profile.py --deep

.PHONY: core-knockback-check
core-knockback-check: $(CORE_BANKS) data/ffgd.89y
	$(PY) check_knockback_geometry.py
	$(PY) check_knockback_battle.py

.PHONY: core-step-check
core-step-check: $(CORE_BANKS) data/ffgd.89y
	$(PY) check_step_geometry.py
	$(PY) check_step_battle.py

.PHONY: core-step-cache-check core-long-jump-check
core-step-cache-check: $(CORE_BANKS) data/ffgd.89y
	$(PY) check_step_cache.py
core-long-jump-check:
	$(PY) check_long_jump.py

.PHONY: core-span-search-check
core-span-search-check: $(CORE_BANKS) data/ffgd.89y
	$(PY) check_tactical_grid.py --out x/core-span-search/kernel
	$(PY) check_span_battle.py

data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../surface_geometry.h
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../knockback_geometry.h
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../step_geometry.h
data/ffgd.bin: ../tools/surface_data.py ../surface_geometry.h ../tools/surface_fx.py ../studio/effects.py ../studio/fxpick.py ../manifest/maps/022.json
# MOD_SURF's image compiles the effects chapter_desc.py names there (surface_fx.py CARRIED)
data/surface_set.h: data/ffgd.bin

.PHONY: core-jump-actors-check
core-jump-actors-check:
	$(PY) check_jump_actors.py

.PHONY: core-jump-cost-check
core-jump-cost-check:
	$(PY) check_jump_cost.py

.PHONY: core-compact-check
.PHONY: core-actions-check
.PHONY: core-status-rules-check
.PHONY: core-status-state-check
x/core-status-state/oracle/fsp00.bin: ../tools/status_state_oracle.py ../tools/common_tables.py
	$(PY) $<
core-status-state-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-status-state/oracle/fsp00.bin
	$(PY) check_status_state.py

x/core-status-rules/oracle/source.h: ../tools/status_rules_oracle.py
	$(PY) $<
core-status-rules-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-status-rules/oracle/source.h
	$(PY) check_status_rules.py

core-actions-check: $(CORE_BANKS) data/ffgd.89y
	$(PY) check_actions.py

core-compact-check: $(CORE_BANKS) data/ffgd.89y
	$(PY) check_tactical_grid.py --out x/core-compact/kernel
	$(PY) check_compact_graph.py
	$(PY) check_full_grid.py

.PHONY: core-status-lifetime-check
.PHONY: core-sleep-check
.PHONY: core-context-check
.PHONY: core-reactions-check
.PHONY: core-strikes-check
.PHONY: core-hands-check
.PHONY: core-charge-hands-check
.PHONY: core-deferred-check
.PHONY: core-casting-check
.PHONY: core-incantation-check
.PHONY: core-affinity-check
.PHONY: core-elements-check
x/core-elements/oracle/source.h: ../tools/elements_oracle.py ../tools/status_state_oracle.py
	$(PY) $<
core-elements-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-elements/oracle/source.h
	$(PY) check_elements.py
x/core-affinity/oracle/source.h: ../tools/affinity_oracle.py ../tools/status_state_oracle.py
	$(PY) $<
core-affinity-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-affinity/oracle/source.h
	$(PY) check_affinity.py
.PHONY: core-magic-check
x/core-magic/oracle/source.h: ../tools/magic_oracle.py ../tools/status_state_oracle.py
	$(PY) $<
core-magic-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-magic/oracle/source.h
	$(PY) check_magic.py
x/core-incantation/oracle/source.h: ../tools/incantation_oracle.py ../tools/status_state_oracle.py
	$(PY) $<
core-incantation-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-incantation/oracle/source.h
	$(PY) check_incantation.py
x/core-casting/oracle/source.h: ../tools/casting_oracle.py ../tools/status_state_oracle.py
	$(PY) $<
core-casting-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-casting/oracle/source.h
	$(PY) check_casting.py
x/core-deferred/oracle/source.h: ../tools/deferred_oracle.py ../tools/status_state_oracle.py
	$(PY) $<
core-deferred-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-deferred/oracle/source.h
	$(PY) check_deferred.py

x/core-scheduler/oracle/source.h: ../tools/scheduler_oracle.py
	$(PY) ../tools/scheduler_oracle.py
.PHONY: core-scheduler-check
core-scheduler-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-scheduler/oracle/source.h
	$(PY) check_scheduler.py

x/core-haste-slow/oracle/source.h: ../tools/haste_slow_oracle.py
	$(PY) ../tools/haste_slow_oracle.py
.PHONY: core-haste-slow-check
core-haste-slow-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-haste-slow/oracle/source.h
	$(PY) check_haste_slow.py

x/core-incapacity/oracle/source.h: ../tools/incapacity_oracle.py
	$(PY) ../tools/incapacity_oracle.py
.PHONY: core-incapacity-check
core-incapacity-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-incapacity/oracle/source.h
	$(PY) check_incapacity.py
.PHONY: core-offensive-magic-check
core-offensive-magic-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y
	$(PY) check_offensive_magic.py
.PHONY: core-reflect-check
x/core-reflect/oracle/source.h: ../tools/reflect_oracle.py
	$(PY) ../tools/reflect_oracle.py
core-reflect-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-reflect/oracle/source.h
	$(PY) check_reflect.py
.PHONY: core-percent-check
.PHONY: core-cleanse-check
.PHONY: core-terminal-check
x/core-terminal/oracle/source.h: ../tools/terminal_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/terminal_oracle.py
core-terminal-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-terminal/oracle/source.h
	$(PY) check_terminal.py
.PHONY: core-talk-skill-check
x/core-talk-skill/oracle/source.h: ../tools/talk_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/talk_oracle.py
core-talk-skill-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-talk-skill/oracle/source.h
	$(PY) check_talk.py
.PHONY: core-status-strike-check
x/core-status-strike/oracle/source.h: ../tools/status_strike_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/status_strike_oracle.py
core-status-strike-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-status-strike/oracle/source.h
	$(PY) check_status_strike.py
.PHONY: core-ai-techniques-check
core-ai-techniques-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-area-ai/oracle/source.h
	$(PY) check_ai_techniques.py
.PHONY: core-ruin-check
x/core-ruin/oracle/source.h: ../tools/ruin_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/ruin_oracle.py
core-ruin-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-ruin/oracle/source.h
	$(PY) check_ruin.py
.PHONY: core-holy-sword-check
x/core-holy-sword/oracle/source.h: ../tools/holy_sword_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/holy_sword_oracle.py
core-holy-sword-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-holy-sword/oracle/source.h
	$(PY) check_holy_sword.py
.PHONY: core-punch-strikes-check
x/core-punch-strikes/oracle/source.h: ../tools/punch_strike_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/punch_strike_oracle.py
core-punch-strikes-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-punch-strikes/oracle/source.h
	$(PY) check_punch_strikes.py
.PHONY: core-punch-art-check
x/core-punch-art/oracle/source.h: ../tools/punch_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/punch_oracle.py
core-punch-art-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-punch-art/oracle/source.h
	$(PY) check_punch.py
.PHONY: core-protect-check
x/core-protect/oracle/source.h: ../tools/protect_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/protect_oracle.py
core-protect-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-protect/oracle/source.h
	$(PY) check_protect.py
.PHONY: core-control-status-check
x/core-control-status/oracle/source.h: ../tools/control_status_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/control_status_oracle.py
core-control-status-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-control-status/oracle/source.h
	$(PY) check_control_status.py
.PHONY: core-restoration-check
x/core-restoration/oracle/source.h: ../tools/restoration_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/restoration_oracle.py
core-restoration-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-restoration/oracle/source.h
	$(PY) check_restoration.py
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../item_restore.h ../menu_input.inc
x/core-cleanse/oracle/source.h: ../tools/cleanse_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/cleanse_oracle.py
core-cleanse-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-cleanse/oracle/source.h
	$(PY) check_cleanse.py
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../cleanse_rules.h ../facing_arrows.inc
x/core-percent/oracle/source.h: ../tools/percent_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/percent_oracle.py
core-percent-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-percent/oracle/source.h
	$(PY) check_percent.py

.PHONY: core-buffs-check
x/core-buffs/oracle/source.h: ../tools/buffs_oracle.py
	$(PY) ../tools/buffs_oracle.py
core-buffs-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-buffs/oracle/source.h window_reference.inc
	$(PY) check_buffs.py

.PHONY: core-healing-check
x/core-healing/oracle/source.h: ../tools/healing_oracle.py
	$(PY) ../tools/healing_oracle.py
core-healing-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-healing/oracle/source.h banner_reference.inc
	$(PY) check_healing.py
x/core-charge-hands/oracle/source.h: ../tools/charge_hands_oracle.py ../tools/status_state_oracle.py
	$(PY) $<
core-charge-hands-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-charge-hands/oracle/source.h
	$(PY) check_charge_hands.py
x/core-hands/oracle/source.h: ../tools/hands_oracle.py ../tools/status_state_oracle.py
	$(PY) $<
core-hands-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-hands/oracle/source.h
	$(PY) check_hands.py
	$(PY) check_hands_manage.py
x/core-strikes/oracle/source.h: ../tools/strike_oracle.py ../tools/status_state_oracle.py
	$(PY) $<
core-strikes-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-strikes/oracle/source.h
	$(PY) check_strikes.py
x/core-reactions/oracle/source.h: ../tools/reaction_oracle.py ../tools/status_state_oracle.py
	$(PY) $<
core-reactions-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-reactions/oracle/source.h
	$(PY) check_reactions.py
x/core-context/oracle/source.h: ../tools/context_oracle.py ../tools/status_state_oracle.py
	$(PY) $<
core-context-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-context/oracle/source.h
	$(PY) check_context.py

data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../action_context.h ../action_start.inc
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../reaction_policy.h ../reaction_runtime.inc ../action_module.inc
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../rewards.inc
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../strike_runtime.inc
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../hands.inc ../command.inc ../ability_access.inc ../reaction_policy_runtime.inc
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../charge_math.inc ../loot.inc
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../cast_rules.h ../skill_range.inc
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../cast_target.h ../incantation.inc
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../magic_math.inc
x/core-sleep/oracle/source.h: ../tools/sleep_oracle.py ../tools/status_state_oracle.py
	$(PY) $<
core-sleep-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-sleep/oracle/source.h
	$(PY) check_sleep.py

x/core-status-lifetime/oracle/fsl00.bin: ../tools/status_lifetime_oracle.py ../tools/status_state_oracle.py
	$(PY) $<
core-status-lifetime-check: $(CORE_BANKS) data/ffcj.89y x/core-status-lifetime/oracle/fsl00.bin
	$(PY) check_status_lifetime.py

.PHONY: core-control-check
x/core-control/oracle/source.h: ../tools/control_oracle.py ../tools/status_state_oracle.py
	$(PY) $<
core-control-check: $(CORE_BANKS) data/ffcj.89y x/core-control/oracle/source.h
	$(PY) check_control.py

.PHONY: core-magic-evasion-check
core-magic-evasion-check: $(CORE_BANKS) data/ffcj.89y
	$(PY) check_magic_evasion.py
../contour_art.inc: ../window_label.inc

data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../weather_rules.h ../forecast_panel.inc
.PHONY: core-weather-check
core-weather-check: data/ffbm.89y data/ffbn.89y
	$(PY) check_weather.py

.PHONY: core-targets-check
core-targets-check: $(CORE_BANKS) data/ffcj.89y x/core-targets/oracle/source.json
	$(PY) check_targets.py
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../area_targets.inc ../area_geometry.h

x/core-targets/oracle/source.json: ../tools/area_oracle.py
	$(PY) ../tools/area_oracle.py

.PHONY: core-batch-check
core-batch-check: $(CORE_BANKS) data/ffcj.89y x/core-batch/oracle/source.json
	$(PY) check_batch.py
x/core-batch/oracle/source.json: ../tools/batch_oracle.py
	$(PY) ../tools/batch_oracle.py
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../cast_batch.h ../batch_prepare.inc ../batch_commit.inc ../magic_prepare.inc ../magic_commit.inc

.PHONY: core-banks-check
core-banks-check: $(TI_FILES)
	$(PY) ../tools/test_module.py
	$(PY) check_banks.py

.PHONY: core-area-ct-check
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../chapter_validate.h
.PHONY: core-headroom-check
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../magic_quantity.inc ../batch_forecast.inc
data/ffbm.bin fftgar_pc fftintro_pc fftbatflow_pc: ../area_ai.h ../area_ui.h ../area_ai.inc ../area_ai_reduce.inc ../ai_evaluation.inc ../ai_profile.inc ../ai_peril.inc ../ai_usable.inc ../ai_worth.h ../area_ai_prepare.inc ../status_ai.h ../incantation.inc ../magic_forecast.inc
.PHONY: core-area-ai-check
core-area-ai-check: $(TI_FILES) x/core-area-ai/oracle/fai00.bin
	$(PY) check_area_ai.py

x/core-area-ai/oracle/source.json x/core-area-ai/oracle/source.h x/core-area-ai/oracle/fai00.bin &: ../tools/area_ai_oracle.py
	$(PY) ../tools/area_ai_oracle.py

.PHONY: core-area-forecast-check
core-area-forecast-check: $(TI_FILES) x/core-area-forecast/oracle/fbf00.bin
	$(PY) check_area_forecast.py

x/core-area-forecast/oracle/source.json x/core-area-forecast/oracle/fbf00.bin &: ../tools/area_forecast_oracle.py x/core-batch/oracle/source.json
	$(PY) ../tools/area_forecast_oracle.py

core-headroom-check: $(TI_FILES) $(OPENING_BANKS)
	$(PY) check_banks.py --out x/core-headroom/banks
	$(PY) check_core_boundaries.py --out x/core-headroom/boundaries

core-area-ct-check: $(TI_FILES) $(OPENING_BANKS)
	$(PY) check_area_ct.py
.PHONY: core-guts-check
x/core-guts/oracle/source.h: ../tools/guts_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/guts_oracle.py
core-guts-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-guts/oracle/source.h
	$(PY) check_guts.py
.PHONY: core-equip-breaks-check
x/core-equip-breaks/oracle/source.h: ../tools/equip_break_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/equip_break_oracle.py
core-equip-breaks-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-equip-breaks/oracle/source.h
	$(PY) check_equip_breaks.py
.PHONY: core-breaks-check
x/core-breaks/oracle/source.h: ../tools/break_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/break_oracle.py
core-breaks-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-breaks/oracle/source.h
	$(PY) check_breaks.py
.PHONY: core-steal-equip-check
x/core-steal-equip/oracle/source.h: ../tools/steal_equip_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/steal_equip_oracle.py
core-steal-equip-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-steal-equip/oracle/source.h
	$(PY) check_steal_equip.py
.PHONY: core-gil-check
x/core-gil/oracle/source.h: ../tools/gil_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/gil_oracle.py
core-gil-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-gil/oracle/source.h
	$(PY) check_gil.py

.PHONY: core-geomancy-check
.PHONY: core-secret-fist-check
x/core-secret-fist/oracle/source.h: ../tools/secret_fist_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/secret_fist_oracle.py
core-secret-fist-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-secret-fist/oracle/source.h
	$(MAKE) -C ../opening data/ffcj.89y
	$(PY) check_secret_fist.py

x/core-geomancy/oracle/source.h: ../tools/geomancy_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/geomancy_oracle.py
core-geomancy-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-geomancy/oracle/source.h
	$(MAKE) -C ../opening data/ffcj.89y data/ffod.89y
	$(PY) check_geomancy.py
.PHONY: core-mp-break-check
x/core-mp-break/oracle/source.h: ../tools/mp_break_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/mp_break_oracle.py
core-mp-break-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-mp-break/oracle/source.h
	$(PY) check_mp_break.py
.PHONY: core-steal-exp-check
x/core-steal-exp/oracle/source.h: ../tools/steal_exp_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/steal_exp_oracle.py
core-steal-exp-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-steal-exp/oracle/source.h
	$(PY) check_steal_exp.py

.PHONY: core-line-check
x/core-line/oracle/source.h: ../tools/line_oracle.py ../tools/status_state_oracle.py ../tools/area_oracle.py
	$(PY) ../tools/line_oracle.py
core-line-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-line/oracle/source.h
	$(MAKE) -C ../opening data/ffcj.89y
	$(PY) check_line.py

.PHONY: core-draw-out-check
x/core-draw-out/oracle/source.h: ../tools/draw_out_oracle.py ../tools/status_state_oracle.py ../tools/area_oracle.py
	$(PY) ../tools/draw_out_oracle.py
core-draw-out-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-draw-out/oracle/source.h
	$(MAKE) -C ../opening data/ffcj.89y
	$(PY) check_draw_out.py

.PHONY: core-performance-check
x/core-performance/oracle/source.h: ../tools/performance_oracle.py ../tools/status_state_oracle.py ../tools/surface_data.py
	$(PY) ../tools/performance_oracle.py
core-performance-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-performance/oracle/source.h
	$(MAKE) -C ../opening data/ffcj.89y
	$(PY) check_performance.py

.PHONY: core-allegiance-check
x/core-allegiance/oracle/source.h: ../tools/allegiance_oracle.py ../tools/status_state_oracle.py ../tools/surface_data.py ../tools/common_tables.py
	$(PY) ../tools/allegiance_oracle.py
core-allegiance-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-allegiance/oracle/source.h
	$(MAKE) -C ../opening data/ffcj.89y
	$(PY) check_allegiance.py

.PHONY: core-float-check
x/core-float/oracle/source.h: ../tools/float_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/float_oracle.py
core-float-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-float/oracle/source.h
	$(MAKE) -C ../opening data/ffcj.89y
	$(PY) check_float.py

.PHONY: core-throw-check
x/core-throw/oracle/source.h: ../tools/throw_oracle.py
	$(PY) ../tools/throw_oracle.py
core-throw-check: $(TI_FILES) x/core-throw/oracle/source.h
	$(PY) check_throw.py

.PHONY: core-math-check
x/core-math/oracle/source.h x/core-math/oracle/spells.h &: ../tools/math_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/math_oracle.py
core-math-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y x/core-math/oracle/source.h x/core-math/oracle/spells.h
	$(PY) check_math.py

.PHONY: core-stat-save-check
x/core-stat-save/oracle/source.h: ../tools/stat_save_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/stat_save_oracle.py
core-stat-save-check: $(TI_FILES) x/core-stat-save/oracle/source.h
	$(PY) check_stat_save.py

.PHONY: core-critical-reactions-check
x/core-critical-reactions/oracle/source.h: ../tools/critical_reactions_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/critical_reactions_oracle.py
core-critical-reactions-check: $(TI_FILES) x/core-critical-reactions/oracle/source.h
	$(PY) check_critical_reactions.py

# Lancer Jump (distinct from ordinary movement jumps).
.PHONY: core-lancer-jump-check
core-lancer-jump-check: $(TI_FILES) x/core-lancer-jump/oracle/source.h
	$(MAKE) -C ../opening data/ffcj.89y
	$(PY) check_lancer_jump.py
x/core-lancer-jump/oracle/source.h: ../tools/lancer_jump_oracle.py
	$(PY) ../tools/lancer_jump_oracle.py

.PHONY: core-status-reactions-check
x/core-status-reactions/oracle/source.h: ../tools/status_reactions_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/status_reactions_oracle.py
core-status-reactions-check: $(TI_FILES) x/core-status-reactions/oracle/source.h
	$(PY) check_status_reactions.py

.PHONY: core-brave-faith-reactions-check
x/core-brave-faith-reactions/oracle/source.h: ../tools/brave_faith_reactions_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/brave_faith_reactions_oracle.py
core-brave-faith-reactions-check: $(TI_FILES) x/core-brave-faith-reactions/oracle/source.h
	$(PY) check_brave_faith_reactions.py

.PHONY: core-counter-reactions-check
x/core-counter-reactions/oracle/source.h: ../tools/counter_reactions_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/counter_reactions_oracle.py
core-counter-reactions-check: $(TI_FILES) x/core-counter-reactions/oracle/source.h
	$(PY) check_counter_reactions.py

.PHONY: core-movement-check
x/core-movement/oracle/source.h: ../tools/movement_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/movement_oracle.py
core-movement-check: $(TI_FILES) x/core-movement/oracle/source.h
	$(PY) check_movement.py

.PHONY: core-equipment-check
x/core-equipment/oracle/ffeq0.bin x/core-equipment/oracle/ffeq1.bin &: ../tools/equipment_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/equipment_oracle.py
core-equipment-check: $(CORE_BANKS) data/ffcj.89y x/core-equipment/oracle/ffeq0.bin x/core-equipment/oracle/ffeq1.bin
	$(PY) check_equipment.py
	$(PY) check_equipment_manage.py
	$(PY) check_equipment_ui.py
	$(PY) check_equipment_save.py

.PHONY: core-combat-check
x/core-combat/oracle/ffco0.bin x/core-combat/oracle/ffco1.bin x/core-combat/oracle/counts.h &: ../tools/combat_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/combat_oracle.py
core-combat-check: $(CORE_BANKS) data/ffcj.89y x/core-combat/oracle/ffco0.bin x/core-combat/oracle/ffco1.bin x/core-combat/oracle/counts.h
	$(PY) check_combat.py
	$(PY) check_combat_ui.py

.PHONY: core-discovery-check
x/core-discovery/oracle/ffdn0.bin: ../tools/discovery_oracle.py
	$(PY) $<
core-discovery-check: $(CORE_BANKS) data/ffcj.89y data/ffgd.89y data/ffmg.89y data/ffflow.89y x/core-discovery/oracle/ffdn0.bin
	$(PY) check_discovery.py
	$(PY) check_discovery_manage.py

.PHONY: core-mime-check core-mime-source-check
core-mime-source-check:
	$(PY) ../tools/mime_oracle.py
x/core-mime/oracle/rotations.h: ../tools/mime_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/mime_oracle.py
core-mime-check: x/core-mime/oracle/rotations.h $(CORE_BANKS) data/ffcj.89y
	$(PY) check_mime.py

.PHONY: core-hamedo-check core-hamedo-source-check
core-hamedo-source-check:
	$(PY) ../tools/hamedo_oracle.py
x/core-hamedo/oracle/source.h: ../tools/hamedo_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/hamedo_oracle.py
core-hamedo-check: x/core-hamedo/oracle/source.h $(CORE_BANKS) data/ffcj.89y
	$(PY) check_hamedo.py

.PHONY: core-weapon-reach-check core-weapon-reach-source-check
core-weapon-reach-source-check:
	$(PY) ../tools/weapon_reach_oracle.py
x/core-weapon-reach/oracle/source.h: ../tools/weapon_reach_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/weapon_reach_oracle.py
core-weapon-reach-check: x/core-weapon-reach/oracle/source.h $(CORE_BANKS) data/ffcj.89y
	$(PY) check_weapon_reach.py

.PHONY: core-common-check
core-common-check: common-check

.PHONY: core-weapon-formulas-source-check core-weapon-formulas-check
core-weapon-formulas-source-check:
	$(PY) ../tools/weapon_formula_oracle.py
x/core-weapon-formulas/oracle/source.h: ../tools/weapon_formula_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/weapon_formula_oracle.py
core-weapon-formulas-check: x/core-weapon-formulas/oracle/source.h $(CORE_BANKS) data/ffcj.89y
	$(PY) check_weapon_formulas.py

.PHONY: core-weapons-check core-weapons-source-check
core-weapons-source-check:
	$(PY) ../tools/weapon_oracle.py
x/core-weapons/oracle/source.h: ../tools/weapon_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/weapon_oracle.py
core-weapons-check: x/core-weapons/oracle/source.h $(CORE_BANKS) data/ffcj.89y
	$(PY) check_weapons.py

.PHONY: core-ai-interactions-check
core-ai-interactions-check: $(CORE_BANKS) data/ffcj.89y
	$(PY) check_ai_interactions.py

.PHONY: core-melee-collision-source-check core-melee-collision-check
core-melee-collision-source-check:
	$(PY) ../tools/melee_oracle.py
x/core-melee-collision/oracle/source.h: ../tools/melee_oracle.py
	$(PY) ../tools/melee_oracle.py
core-melee-collision-check: x/core-melee-collision/oracle/source.h $(CORE_BANKS) data/ffcj.89y
	$(PY) check_melee_collision.py

.PHONY: core-arcs-source-check core-arcs-check
core-arcs-source-check:
	$(PY) ../tools/arc_oracle.py
x/core-arcs/oracle/source.h: ../tools/arc_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/arc_oracle.py
core-arcs-check: x/core-arcs/oracle/source.h $(CORE_BANKS) data/ffcj.89y
	$(PY) check_arcs.py

.PHONY: core-panel-victims-source-check core-panel-victims-check
core-panel-victims-source-check:
	$(PY) ../tools/panel_victims_oracle.py
x/core-panel-victims/oracle/source.h: ../tools/panel_victims_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/panel_victims_oracle.py
core-panel-victims-check: x/core-panel-victims/oracle/source.h $(CORE_BANKS) data/ffcj.89y
	$(PY) check_panel_victims.py

.PHONY: core-direct-interception-source-check core-direct-interception-check
core-direct-interception-source-check:
	$(PY) ../tools/direct_interception_oracle.py
x/core-direct-interception/oracle/source.h: ../tools/direct_interception_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/direct_interception_oracle.py
core-direct-interception-check: x/core-direct-interception/oracle/source.h $(CORE_BANKS) data/ffcj.89y
	$(PY) check_direct_interception.py

.PHONY: core-final-combat-source-check core-final-combat-check
core-final-combat-source-check:
	$(PY) ../tools/height_donor_oracle.py
x/core-final-combat/oracle/source.h x/core-final-combat/oracle/source.json x/core-final-combat/oracle/fheight.bin &: ../tools/height_donor_oracle.py ../tools/status_state_oracle.py
	$(PY) ../tools/height_donor_oracle.py
core-final-combat-check: x/core-final-combat/oracle/source.h x/core-final-combat/oracle/fheight.bin $(CORE_BANKS) data/ffcj.89y
	$(PY) check_final_combat.py

.PHONY: core-identity-check
core-identity-check: data/ffcp.89y
	$(PY) check_identity.py

.PHONY: save-transfer-check
# Private artifacts only; set SAVE_TRANSFER_FLAGS=--native for one bounded68000 I/O check.
SAVE_TRANSFER_OUTPUT ?= x/save-transfer/latest
save-transfer-check:
	$(PY) -m unittest discover -s ../tools -p test_save_transfer.py
	$(PY) check_save_transfer.py --out $(SAVE_TRANSFER_OUTPUT) $(SAVE_TRANSFER_FLAGS)

.PHONY: service-assets
service-assets: data/service-assets.stamp
data/service-assets.stamp: ../tools/service_assets.py ../tools/proposition_rules.py packages/chapter-01.json data/ffmg.bin
	$(PY) ../tools/service_assets.py "$(DISC)" data --chapter-spec packages/chapter-01.json
	@touch $@
data/ffpr.bin data/ffpe.bin data/ffpt.bin data/ffsv.bin: | data/service-assets.stamp
	@test -f $@ || $(PY) ../tools/service_assets.py "$(DISC)" data --chapter-spec packages/chapter-01.json
