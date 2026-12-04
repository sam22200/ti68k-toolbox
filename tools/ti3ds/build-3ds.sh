#!/bin/sh
# Builds build/3ds/ti3ds.3dsx with devkitARM in Docker (devkitpro/devkitarm).
set -e
D=$(cd "$(dirname "$0")" && pwd)
[ -f "$D/build/gen/cpuemu.c" ] || make -C "$D" build/gen/cpuemu.c
docker run --rm -u "$(id -u):$(id -g)" -v "$D:$D" -w "$D" devkitpro/devkitarm:latest \
  sh -c 'export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH && make -f Makefile.3ds -j"$(nproc)" "$@"' sh "$@"
ls -la "$D/build/3ds/ti3ds.3dsx"
