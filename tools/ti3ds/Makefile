# ti3ds: TiEmu's core (unmodified, ./fetch-core.sh) + our host layer, built for the PC
# (headless host, tests, state preparation) and for the 3DS (devkitARM in Docker).
#   make            PC host: build/ti3ds-pc
#   make test       PC checks (core boots, link, state round trip, API, FFT's sound events)
#   make 3ds        build/3ds/ti3ds.3dsx (Docker devkitpro/devkitarm)
UP   := upstream/tiemu/src/core
GEN  := build/gen
CORE := uae/newcpu.c uae/readcpu.c uae/fpp.c uae/missing.c uae/xmalloc.c \
        ti_hw/flash.c ti_hw/gscales.c ti_hw/hw.c ti_hw/hwprot.c ti_hw/kbd.c ti_hw/m68k.c \
        ti_hw/mem.c ti_hw/mem89.c ti_hw/mem89tm.c ti_hw/mem92.c ti_hw/mem92p.c ti_hw/memv2.c \
        ti_hw/ports.c ti_hw/rtc_hw3.c ti_sw/handles.c ti_sw/timem.c ti_sw/romcalls.c \
        ti_sw/er_codes.c dbg/bkpts.c dbg/fpudasm.c \
        ti_hw/tichars.c hwpm.c images.c interface.c type2str.c
PC_ONLY := state.c
GENSRC := $(GEN)/cpudefs.c $(GEN)/cpustbl.c $(GEN)/cpuemu.c
OURS := src/cycles.c src/profile.c src/monitor.c src/emu.c src/glib.c src/glue.c src/link.c src/state.c src/session.c src/http.c src/api.c src/png.c src/bug.c src/verify.c src/fxfilm.c src/audio.c src/audio_screens.c src/journal.c
INC  := -Ishim -Isrc -I$(GEN) -I$(UP) -I$(UP)/uae -I$(UP)/ti_hw -I$(UP)/ti_sw -I$(UP)/dbg
DEFS := -DNO_SOUND -DNO_GDB -D__inline__=inline
CFLAGS ?= -O2 -g
WARN := -w

PC_OBJ := $(patsubst %.c,build/pc/core/%.o,$(CORE) $(PC_ONLY)) \
          $(patsubst $(GEN)/%.c,build/pc/gen/%.o,$(GENSRC)) \
          $(patsubst src/%.c,build/pc/src/%.o,$(OURS) src/host_pc.c)

all: build/ti3ds-pc

$(GEN)/cpuemu.c:
	./gen-cpu.sh $(UP)/uae $(GEN)

build/pc/core/%.o: $(UP)/%.c $(GEN)/cpuemu.c $(wildcard shim/*.h)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(WARN) $(DEFS) $(INC) -c $< -o $@
build/pc/gen/%.o: $(GEN)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(WARN) $(DEFS) $(INC) -c $< -o $@
build/pc/src/%.o: src/%.c $(wildcard src/*.h) $(GEN)/cpuemu.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -Wall -Wno-unused-function $(DEFS) -DTI3DS_TIEMU_SAV $(INC) -c $< -o $@

build/ti3ds-pc: $(PC_OBJ)
	$(CC) $(LDFLAGS) -o $@ $^ -lm

test: build/ti3ds-pc
	$(CC) -O1 -w -o build/check_cycles test/check_cycles.c src/cycles.c && build/check_cycles
	python3 test/check_pc.py && python3 test/check_gateway.py && python3 test/check_audio.py

3ds:
	./build-3ds.sh

.PHONY: all test 3ds
