#!/bin/sh
# The committed HEAD rebuilt from the disc in an EMPTY worktree (`make from-iso`), then
# manifest/golden.json re-recorded there and copied into this tree. A dev tree cannot do
# either: its stale banks and lab outputs would enter the record, and an incremental build
# hides ordering bugs (2026-12-15: from-iso had been broken for days, the golden stale since
# 2026-12-11). Run by the merge gate (campaign `ship-gate`) on the merge result.
# - from-iso fails: exit 1, the worktree is kept for a look, the log in x/golden-refresh/.
# - golden moved: written here, its changes listed in x/golden-refresh/changes.txt; commit
#   it on top of the merge before the push and name the changes on the card.
# The empty worktree gets the main checkout's local, untracked tools and disc as links.
# usage: tools/golden_refresh.sh [--if-needed BASE]   (~11 min; uncommitted changes are not built)
# --if-needed BASE: only when HEAD changes, against BASE (the gate: origin/main), a file the
# extractor runs or reads -- its Python (not the check tools beside it), the manifests and
# the C it reads or compiles (contour.h takes fft.c's strings, water.bin runs the engine).
# Makefiles are left out (mostly check targets): GOLDEN_REFRESH=1 forces it for an asset
# rule change, GOLDEN_REFRESH=0 skips it.
set -e
FFT=$(cd "$(dirname "$0")/.." && pwd)
REPO=$(git -C "$FFT" rev-parse --show-toplevel)
if [ "$1" = --if-needed ]; then
    case "${GOLDEN_REFRESH:-}" in
    0) echo "golden-refresh: skipped (GOLDEN_REFRESH=0)"; exit 0 ;;
    1) ;;
    *) INPUTS='^games/fft/(tools/|studio/|manifest/|campaign/water_dump\.c$|fft\.[ch]$|config\.inc$|setup_glyphs\.inc$|window_label\.inc$|[a-z_]*_art\.(h|inc)$|art\.h$|core_limits\.h$|chapters?\.h$|ui_common\.h$|ct_recip\.h$|tables\.c$|surface[a-z_]*\.(h|inc)$)|^lib/.*\.py$|^runtime/(core|platform-sw|tools)/|^tools/(fetch-decomp|build-pcsx)\.sh$|^\.claude/skills/ti-port-ps1/scripts/'
       # the check and review tools living beside the generators
       # and the Studios' servers, 3DS bridges and common catalogue (no generator imports them)
       CHECKS='^games/fft/manifest/golden\.json$|^games/fft/studio/web/|^games/fft/studio/(hub|items|server|sprite_server|sceneserver|fxserver|tds|sprite_tds|scenetds|sync3ds|todo|reports|batch|batchserver|chantier|allocator|allocserver)\.py$|^games/fft/manifest/(batches|allocator)/|/(test_|check_|run_checks|probe_|ti3ds_|bench_|fftmem|fftwork|doc_index|golden)[a-z_0-9]*\.py$|_(review|demo|audit)\.py$'
       hits=$(git -C "$REPO" diff --name-only "$2" HEAD | grep -E "$INPUTS" | grep -Ev "$CHECKS" || true)
       if [ -z "$hits" ]; then echo "golden-refresh: no extractor input changed since $2, skipped"; exit 0; fi
       echo "golden-refresh: extractor inputs changed since $2:"; echo "$hits" | head -8 | sed 's/^/  /' ;;
    esac
fi
MAIN=$(dirname "$(git -C "$REPO" rev-parse --path-format=absolute --git-common-dir)")
OUT=$FFT/x/golden-refresh
GOLDEN=$FFT/manifest/golden.json
mkdir -p "$OUT"
D=$(mktemp -d "${TMPDIR:-/tmp}/fft-golden.XXXXXX")
T=$D/tree
git -C "$REPO" worktree add --detach --quiet "$T" HEAD
for p in roms sources tools/pyenv tools/gcc4ti tools/gcc4ti-bin tools/extgraph tools/rom \
         tools/sdl2 tools/musashi tools/patches tools/pcsx_rearmed \
         tools/bin/zx0 tools/bin/dzx0 tools/bin/lzsa tools/bin/ti-cycles; do
    if [ -e "$MAIN/$p" ]; then ln -s "$(readlink -f "$MAIN/$p")" "$T/$p"; fi
done
echo "golden-refresh: make from-iso in $T (log $OUT/from-iso.log)"
if ! make -C "$T/games/fft" from-iso GOLDEN=write >"$OUT/from-iso.log" 2>&1; then
    tail -25 "$OUT/from-iso.log"
    echo "golden-refresh: from-iso FAILED in an empty tree (kept: $T)"
    exit 1
fi
PY=$T/tools/pyenv/bin/python
"$PY" "$T/games/fft/tools/golden.py" check --tree "$T" --out "$GOLDEN" >"$OUT/changes.txt" || true
cp "$T/games/fft/manifest/golden.json" "$GOLDEN"
git -C "$REPO" worktree remove --force "$T"
rm -rf "$D"
if git -C "$REPO" diff --quiet -- "$GOLDEN"; then
    echo "golden-refresh: golden.json unchanged"
else
    grep -v '^golden:' "$OUT/changes.txt" || true
    echo "golden-refresh: golden.json re-recorded ($(tail -1 "$OUT/changes.txt")): commit it"
fi
