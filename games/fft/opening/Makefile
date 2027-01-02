NAME := fftopen
SRC := opening.c
TESTS := test_opening.c
include ../../../runtime/rt.mk
PY := ../../../tools/pyenv/bin/python
DISC := $(ROOT)/roms/ps1/Final Fantasy Tactics (USA)/Final Fantasy Tactics (USA).cue
BANKS := ffov0 ffov1 ffov2 ffov3 ffoa ffoi ffost ffod ffs0 ffsq ffcp ffcu ffcw ffca ffcb ffcc ffcd ffcj
TI_FLAGS := ../../../lib/unpack68k.s
TI_FILES := $(addprefix data/,$(BANKS:=.89y))

.PHONY: assets reference check review
reference:
	$(PY) ../tools/opening_oracle.py "$(DISC)" --story --frames 90000
# The original replayed from cold boot (pcsx_rearmed, tools/build-pcsx.sh; ~50 s each):
# the message order and battle states, then the scene actors and cameras. Replays of
# the pinned core are byte-identical (checked 2026-12-04). The roster's random rolls
# are frozen in the manifest instead (`make units-fixture` re-freezes them).
REF := ../x/opening/reference
CHOREO := ../x/opening/choreography
UNITS := ../manifest/opening-units.json
$(REF)/event-02.state $(REF)/event-05.state $(REF)/event-06.state $(REF)/story.json &: ../tools/opening_oracle.py
	$(PY) ../tools/opening_oracle.py "$(DISC)" --story --frames 90000
$(CHOREO)/scene-02.json $(CHOREO)/scene-06.json &: ../tools/opening_scene_oracle.py $(REF)/event-02.state $(REF)/event-06.state
	$(PY) ../tools/opening_scene_oracle.py "$(DISC)"
assets: data/ffcj.bin $(REF)/story.json $(CHOREO)/scene-02.json $(UNITS) ../campaign/data/ffac.bin \
        ../contour.h ../creature_art.h data/ffcp.bin
	$(PY) ../tools/opening_assets.py "$(DISC)" --units $(UNITS)
	touch data/assets.stamp
# What `assets` writes is rebuilt when its generator changes: a tree built 2026-12-03 kept
# Orbonne's water-fx/tiles after main changed opening_assets.py (2026-12-18), and the
# ship-gate's fx_worst key went STALE on unchanged code. Only the Python counts here: the
# data inputs above (ffac.bin...) are rewritten on every campaign build.
ASSETS_PY := $(addprefix ../tools/,opening_assets.py event_staging.py extract.py units.py weapons.py action_anims.py common_actors.py interface.py \
        battle.py management_research.py management_assets.py art.py isometric_style.py oracle.py \
        record_views.py contour_assets.py band_views.py scene_picture.py) \
        ../studio/scenecrop.py ../studio/scenepilot.py          # the chapel's people: the picture's own projection
# the chapel's view, trim and window: scene 001's Scene Studio record; its look: map 062's, once the user gives it one
# and the unit frames: the approved sprite looks, and fftu/fftw that common_actors pools into ffca/ffcb
data/assets.stamp: $(ASSETS_PY) ../manifest/scenes/001.json $(wildcard ../manifest/maps/062.json) $(wildcard ../manifest/sprites/*.json ../fftu.bin ../fftw.bin)
	$(MAKE) assets
# asked every time: after a change to units.py alone, the stamp was judged against the old fftu.bin,
# rebuilt later, and the assets ran again behind the campaign's ffca.89y (2026-12-23: "ffca:
# conflicting data directories"). Up to date, the sub-make is a no-op.
../fftu.bin ../fftw.bin: FORCE
	$(MAKE) -C .. $(notdir $@)
.PHONY: FORCE
FORCE:
data/ffoa.bin data/ffoi.bin data/ffost.bin data/ffoch.bin data/tiles.bin data/water-fx.bin: data/assets.stamp
data/battle.h data/units.h data/interface.h data/map.h data/story.h data/story.json: data/assets.stamp
# Every bank `assets` writes besides those above (opening_assets.py runs record_views, the
# contour --attach, band_views, common_ui, common_actors, chapter_desc and scenes.py) waits
# for it. Without it `banks` converted ffov0 first, then reached ffoa, whose assets rerun
# rewrote ffov0.bin behind it: the old ffov0.89y loaded no view (core-banks-check: W null,
# 2026-12-19). ffca/ffcb/ffcw are shared with the campaign (campaign/Makefile says why).
$(addprefix data/,$(addsuffix .89y,ffov0 ffov1 ffov2 ffov3 ffoa ffoi ffost ffod ffs0 ffsq ffcu ffcw ffca ffcb ffcc ffcd)): data/assets.stamp
../campaign/data/ffac.bin:
	$(MAKE) -C ../campaign data/ffac.bin
../creature_art.h:
	$(MAKE) -C ../campaign $@
.PHONY: units-fixture
units-fixture: data/ffcj.bin $(REF)/event-05.state $(CHOREO)/scene-02.json
	$(PY) ../tools/opening_assets.py "$(DISC)" --write-units $(UNITS)
data/%.89y: data/%.bin
	cd data && ../../../../tools/gcc4ti-bin/bin/ttbin2oth -89 dat $*.bin $*
	python3 -c "from pathlib import Path; p=Path('$@'); b=bytearray(p.read_bytes()); b[0x49]=3; p.write_bytes(b)"
# The battle program's module banks, all five (../campaign's CORE_BANKS): built once by
# ../campaign. Listing three left ffbp/ffbq from an older run beside fresh ffbm-ffbo.
MODULES := $(addprefix ../campaign/data/,ffbm.89y ffbn.89y ffbo.89y ffbp.89y ffbq.89y)
$(MODULES) &: ../fft.c ../fft.h ../module.h opening.inc $(wildcard ../*.inc)
	$(MAKE) -C ../campaign $(MODULES:../campaign/%=%)
ti cycles: $(TI_FILES) $(MODULES)
$(NAME)_pc $(NAME)_test $(NAME).89z $(NAME)c.89z: ../fft.c ../fft.h opening.inc $(wildcard data/*.h)
# every part fft.c includes: without them the gate replayed a stale fftopen_test after a change
# to mapbeats.inc alone (2026-12-26)
$(NAME)_pc $(NAME)_test $(NAME).89z $(NAME)c.89z fftopen_regression_test fftopen_visual_test fftopen_face_test: $(wildcard ../*.inc)
$(NAME)_pc $(NAME)_test $(NAME).89z $(NAME)c.89z fftopen_regression_test fftopen_visual_test: ../beats.inc ../dialogue_box.inc
$(NAME)_pc $(NAME)_test $(NAME).89z $(NAME)c.89z fftopen_regression_test fftopen_visual_test: ../unit_card.h ../unit_card.inc ../portrait32.inc ../choice_menu.h ../choice_menu.inc
$(MODULES): ../unit_card.h ../choice_menu.h ../campaign/save.h ../campaign/save_slots.h
$(MODULES): ../scene_skip.h ../archive_art.h ../view_format.h ../core_limits.h ../chapter.h
$(MODULES): ../low_poly.h ../tactical_grid.h
$(MODULES) $(NAME)_pc $(NAME)_test $(NAME).89z $(NAME)c.89z fftopen_regression_test fftopen_visual_test: ../raw_stats.h ../trap_rules.h ../traps.inc
$(NAME)_pc $(NAME)_test $(NAME).89z $(NAME)c.89z fftopen_regression_test fftopen_visual_test: ../low_poly.h ../tactical_grid.h ../tactical_search.inc
$(NAME)_pc $(NAME)_test $(NAME).89z $(NAME)c.89z fftopen_regression_test fftopen_visual_test: ../scene_skip.h ../archive_art.h ../view_format.h ../core_limits.h ../chapter.h ../chapters.h ../module.h
$(NAME)_pc $(NAME)_test $(NAME).89z $(NAME)c.89z fftopen_regression_test fftopen_visual_test: ../campaign/save.h ../campaign/save_slots.h
$(NAME)_pc $(NAME)_test $(NAME).89z $(NAME)c.89z fftopen_regression_test fftopen_visual_test $(MODULES): ../campaign/save_types.h
check: test pc cycles $(MODULES)
	$(PY) check.py
$(NAME)_pc $(NAME)_test $(NAME).89z $(NAME)c.89z fftopen_regression_test fftopen_visual_test: ../stats.inc ../unit_setup.inc ../formula.inc
$(MODULES) $(NAME)_pc $(NAME)_test $(NAME).89z $(NAME)c.89z fftopen_regression_test fftopen_visual_test: ../action_effect.h ../action_resolve.inc
$(MODULES) $(NAME)_pc $(NAME)_test $(NAME).89z $(NAME)c.89z fftopen_regression_test fftopen_visual_test: ../status_rules.h ../common.h
$(MODULES) $(NAME)_pc $(NAME)_test $(NAME).89z $(NAME)c.89z fftopen_regression_test fftopen_visual_test: ../status_policy.h ../status_unit.h ../status_policy.inc ../status_lifetime.h ../status_control.h ../status_runtime.inc ../turn_order.inc ../setup_glyphs.inc
check: visual-check
check: regression-check
.PHONY: regression-check
regression-check: fftopen_regression_test
	./fftopen_regression_test
fftopen_regression_test: regressions.c opening.c ../fft.c ../fft.h opening.inc $(RT_CORE) $(RT_SW) $(wildcard data/*.h)
	$(CC) $(PC_CFLAGS) -o $@ regressions.c $(RT_CORE) $(RT_SW)
.PHONY: visual-check
visual-check: fftopen_visual_test
	./fftopen_visual_test
fftopen_visual_test: visual_checks.c opening.c ../fft.c ../fft.h opening.inc $(RT_CORE) $(RT_SW) $(RT_HDR) $(wildcard data/*.h)
	$(CC) $(PC_CFLAGS) -o $@ visual_checks.c $(RT_CORE) $(RT_SW)
# Face to face (campaign/FACE_TO_FACE.md) forced on the gate: halves, line, framing, box top
.PHONY: face-check
face-check: fftopen_face_test
	./fftopen_face_test
fftopen_face_test: face_checks.c opening.c ../fft.c ../fft.h opening.inc ../beats.inc ../mapbeats.inc $(RT_CORE) $(RT_SW) $(RT_HDR) $(wildcard data/*.h)
	$(CC) $(PC_CFLAGS) -o $@ face_checks.c $(RT_CORE) $(RT_SW)
review: pc
	$(PY) review.py

# The battle program and the campaign bundle are ../campaign's (make packed, make bundle).
.PHONY: banks
banks:                         # the shared contour tail first: ffov0 must match ffcu's
	$(PY) ../tools/lzsa1_data.py "$(DISC)"
	$(PY) ../tools/view_split.py opening
	$(PY) ../tools/contour_assets.py --attach data/ffov0.bin
	$(MAKE) $(TI_FILES)

.PHONY: contour-assets
contour-assets:
	$(PY) ../tools/view_split.py opening
	$(PY) ../tools/contour_assets.py --attach data/ffov0.bin
pc test cycles ti packed regression-check visual-check: | lzsa1-data contour-assets data/ffcj.bin data/ffod.bin
.PHONY: lzsa1-data
lzsa1-data:                    # ZX0 actor/blade banks of an older tree to LZSA1 (a no-op after)
	$(PY) ../tools/lzsa1_data.py "$(DISC)"
$(NAME)_pc $(NAME)_test $(NAME).89z $(NAME)c.89z: ../config.inc ../contour.h ../contour_art.inc

../contour.h ../contour_art.inc: ../tools/contour_assets.py ../art.h ../setup_glyphs.inc ../fft.c ../fft.h ../config.inc ../creature_art.h
	$(PY) ../tools/contour_assets.py

$(NAME)_pc $(NAME)_test $(NAME).89z $(NAME)c.89z fftopen_regression_test fftopen_visual_test: | contour-assets

data/ffod.bin: ../tools/chapter_desc.py ../tools/scene_staging.py ../tools/sky_openings.py $(wildcard ../manifest/scenes/*.json) ../tools/surface_data.py ../tools/surface_fx.py ../studio/effects.py ../studio/fxpick.py ../core_limits.h data/battle.h data/interface.h data/map.h data/units.h data/ffcj.bin data/ffcp.bin
	$(PY) ../tools/chapter_desc.py opening
data/ffcp.bin: ../tools/common_portraits.py ../tools/identity_assets.py ../tools/management_data.py $(wildcard ../manifest/sprites/*.json)
	$(MAKE) -C ../campaign ../opening/data/ffcp.bin

# the title and the chapel, the chapel's own poses beside it: its stage record, the looks of its
# people and of its map (tools/scene_stage.py)
data/ffs0.bin data/ffsq.bin &: ../tools/scenes.py ../tools/scene_pack.py ../tools/scene_stage.py ../tools/scene_picture.py ../studio/look.py ../manifest/scenes/stages/001.json $(wildcard ../manifest/sprites/*.json ../manifest/maps/062.json) data/ffost.bin data/story.h $(patsubst %,data/%.bin,ffca ffcb ffcc ffcd)
	$(PY) ../tools/scenes.py

data/ffcj.bin: ../tools/common_tables.py ../tools/battle.py ../tools/management_data.py
	$(MAKE) -C ../campaign ../opening/data/ffcj.bin

data/ffod.bin: ../tools/surface_data.py ../surface_geometry.h
# Orbonne's views are its Studio record's approved look (tools/record_views.py, user 2026-12-18);
# its descriptor reads them (SC_H, the surface pool)
data/ffov0.bin data/ffov1.bin data/ffov2.bin data/ffov3.bin &: ../manifest/maps/056.json ../tools/record_views.py ../studio/build.py ../studio/look.py ../studio/mapstudio.py ../tools/extract.py ../tools/band_views.py
	$(PY) ../tools/record_views.py 56 data/ffov
	$(PY) ../tools/contour_assets.py --attach data/ffov0.bin
	for v in 0 1 2 3; do $(PY) ../tools/band_views.py lzsa1 data/ffov$$v.bin data/ffov$$v.bin; done
	touch data/ffov0.bin data/ffov1.bin data/ffov2.bin data/ffov3.bin
# ...and its tower above the opening view's window, seen in the fall from the sky; in the descriptor
data/sky_art.bin: ../manifest/maps/056.json ../tools/sky_art.py ../studio/build.py ../studio/look.py ../studio/mapstudio.py ../tools/extract.py
	$(PY) ../tools/sky_art.py 56 2 $@
data/ffod.bin: data/sky_art.bin
# ...and its turn frames' shades (record_views.py --tiles); `assets` makes the bank itself
data/ffoi.bin: ../manifest/maps/056.json ../tools/record_views.py ../studio/trial.py ../studio/look.py
	$(PY) ../tools/record_views.py 56 --tiles $@
	touch $@
data/ffod.bin: data/ffov0.bin data/ffov1.bin data/ffov2.bin data/ffov3.bin
# ...and its MOVE_SEEN table, which the engine computes on those views by the rings' rule
# (../campaign/water_dump.c 101, seen.bin; mapcold.inc map_view)
data/ffod.bin: ../campaign/water_dump.c ../ring_scene.inc data/ffoi.bin $(RT)platform-sw/amsfont.h
# ...compiled with the campaign's generated headers, which `assets` cannot wait for (the
# campaign's own assets come after it): `assets` writes the descriptor without the table
# (chapter_desc.py --no-move-seen) and this rule, newer than its stamp, writes it whole
data/ffod.bin: ../campaign/data/slot_icons.h data/assets.stamp
../campaign/data/slot_icons.h:
	$(MAKE) -C ../campaign data/slot_icons.h
# the map's surface effects and the draw's pool (tools/surface_fx.py block): a Studio choice or a
# pool change reaches Orbonne's descriptor (2026-12-14: it shipped a day-old pool)
data/ffod.bin: ../tools/surface_fx.py ../studio/effects.py ../studio/fxpick.py ../manifest/maps/056.json
$(MODULES) $(NAME)_pc $(NAME)_test fftopen_regression_test fftopen_visual_test: ../surface_geometry.h
$(MODULES) $(NAME)_pc $(NAME)_test fftopen_regression_test fftopen_visual_test: ../knockback_geometry.h
$(MODULES) $(NAME)_pc $(NAME)_test fftopen_regression_test fftopen_visual_test: ../step_geometry.h
$(MODULES) $(NAME)_pc $(NAME)_test fftopen_regression_test fftopen_visual_test: ../action_context.h ../action_start.inc
$(MODULES) $(NAME)_pc $(NAME)_test fftopen_regression_test fftopen_visual_test: ../reaction_policy.h ../reaction_runtime.inc ../action_module.inc ../rewards.inc
