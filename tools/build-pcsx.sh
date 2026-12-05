#!/bin/sh
# Builds the PS1 core the FFT extractor replays the original with (psxrun.py):
# pcsx_rearmed's libretro core at a pinned commit, plus the VRAM accessor patch.
# Pinned because the replays are compared byte for byte (games/fft/manifest/golden.json):
# another revision may time the CD or the GPU differently. HLE BIOS: no Sony BIOS needed.
# Usage: tools/build-pcsx.sh   -> tools/pcsx_rearmed/pcsx_rearmed_libretro.so
set -e
T=$(cd "$(dirname "$0")/.." && pwd)
DIR="$T/tools/pcsx_rearmed"
REV=c8816799b50388e61cfe237fe2cdbb7d8175f20a
PATCH="$T/.claude/skills/ti-port-ps1/scripts/pcsx_vram.patch"
if [ ! -d "$DIR/.git" ]; then
    git clone --quiet https://github.com/libretro/pcsx_rearmed.git "$DIR"
fi
if [ "$(git -C "$DIR" rev-parse HEAD)" != "$REV" ]; then
    git -C "$DIR" fetch --quiet origin "$REV"
    git -C "$DIR" checkout --quiet "$REV"
fi
git -C "$DIR" submodule update --init --quiet
# the patch, once: a tree that already carries it reverse-applies cleanly
if ! git -C "$DIR" apply --check -R "$PATCH" 2>/dev/null; then
    git -C "$DIR" apply "$PATCH"
fi
make -C "$DIR" -f Makefile.libretro -j"$(nproc)" >/dev/null
ls -l "$DIR/pcsx_rearmed_libretro.so"
