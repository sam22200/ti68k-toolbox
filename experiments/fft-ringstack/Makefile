# The ring stack prototype (P5): one TI routine for FFT's 29 ring-stack effects.
# x/ holds what pack.py reads from the disc: never committed (Square data).
T := ../../tools/bin
PY := ../../tools/pyenv/bin/python
CUE := $(shell cd ../../games/fft/tools && ../../../tools/pyenv/bin/python -c 'import core_audit;print(core_audit.DEFAULT_DISC)')
EFFECTS ?= E167 E041 E005 E248 E229 E257

x/rs_data.h: pack.py
	mkdir -p x && $(PY) pack.py "$(CUE)" $@ $(EFFECTS)

test: x/rs_data.h
	gcc -O2 -Wall -o x/test test.c ringstack.c && ./x/test

x/rsbench.89z: bench.c ringstack.c ringstack.h x/rs_data.h
	$(T)/ti-cc -o x/rsbench bench.c ringstack.c

bench: x/rsbench.89z
	$(T)/ti-cycles --png x/shot%d.png x/rsbench.89z

x/frames.bin: frames.c ringstack.c ringstack.h x/rs_data.h
	gcc -O2 -Wall -o x/frames frames.c ringstack.c && ./x/frames $@

sheet: x/frames.bin
	$(PY) sheet.py x/frames.bin x/ringstack-sheet.png

sizes:
	$(PY) pack.py "$(CUE)" --sizes

.PHONY: test bench sheet sizes
