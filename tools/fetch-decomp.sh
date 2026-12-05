#!/bin/sh
# Fetches the byte-exact FFT decompilation (github.com/adamrt/fft_decomp) at a pinned
# commit into sources/fft_decomp. The FFT extractor reads its symbol tables
# (target/*.yaml) to run retail MIPS under Unicorn (monster animations, oracles);
# pinned so the addresses, and therefore the outputs, cannot drift. Never shipped.
# Usage: tools/fetch-decomp.sh
set -e
T=$(cd "$(dirname "$0")/.." && pwd)
DIR="$T/sources/fft_decomp"
REV=83c1e00d410277fb0a3f9acf10ca2da1e8dabe22
if [ ! -d "$DIR/.git" ]; then
    mkdir -p "$T/sources"
    git clone --quiet https://github.com/adamrt/fft_decomp.git "$DIR"
fi
if [ "$(git -C "$DIR" rev-parse HEAD)" != "$REV" ]; then
    git -C "$DIR" fetch --quiet origin "$REV"
    git -C "$DIR" checkout --quiet "$REV"
fi
git -C "$DIR" log --oneline -1
