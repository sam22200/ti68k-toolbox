#!/bin/sh
# Builds build/3ds/ti3ds.3dsx with devkitARM in Docker (devkitpro/devkitarm).
set -e
D=$(cd "$(dirname "$0")" && pwd)
[ -f "$D/build/gen/cpuemu.c" ] || make -C "$D" build/gen/cpuemu.c
PY=$D/../pyenv/bin/python
[ -x "$PY" ] || PY="$(cd "$D" && dirname "$(git rev-parse --path-format=absolute --git-common-dir)")/tools/pyenv/bin/python"
"$PY" "$D/gen-font.py" --check          # every UI string has its glyphs (none: a blank button)
if [ ! -f "$D/build/gen/uifont.h" ] || [ "$D/gen-font.py" -nt "$D/build/gen/uifont.h" ]; then   # UI fonts (Pillow)
  "$PY" "$D/gen-font.py" "$D/build/gen/uifont.h" >/dev/null || exit 1
fi
"$PY" "$D/audio_layout.py" || echo "audio_layout.py failed: FFT's sounds keep the previous offsets"   # never blocks the app
docker run --rm -u "$(id -u):$(id -g)" -v "$D:$D" -w "$D" devkitpro/devkitarm:latest \
  sh -c 'export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH && make -f Makefile.3ds -j"$(nproc)" GIT="$0" "$@"' "$(git -C "$D" rev-parse --short HEAD)" "$@"
ls -la "$D/build/3ds/ti3ds.3dsx"
