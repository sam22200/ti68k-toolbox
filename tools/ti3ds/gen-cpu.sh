#!/bin/sh
# gen-cpu.sh UAE_DIR OUT: runs UAE's generators on the host (cpudefs.c, cpuemu.c, cpustbl.c, cputbl.h).
set -e
U=$1; O=$2; mkdir -p "$O"; cd "$O"
for f in build68k.c gencpu.c readcpu.c missing.c xmalloc.c table68k; do cp "$OLDPWD/$U/$f" .; done
cc -w -I"$OLDPWD/$U" -o build68k build68k.c && ./build68k < table68k > cpudefs.c
cc -w -I"$OLDPWD/$U" -o gencpu gencpu.c readcpu.c cpudefs.c missing.c xmalloc.c && ./gencpu
