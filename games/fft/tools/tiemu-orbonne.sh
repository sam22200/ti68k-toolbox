#!/bin/bash
# Install a core + chapter-01 pair in TiEmu (HW3Patch state), start the story, skip the
# opening's beats with ENTER and stop at the Orbonne battle -- by RAM, no screenshot.
#
#   tiemu-orbonne.sh CORE.89g CHAPTER.89g [CAM_REGEX]
#
# Without CAM_REGEX it returns as soon as the battle's State is in RAM (Gafgarion's first
# turn, under the BATTLE START banner). With one, it waits until fftmem.py's camera matches
# it, e.g. 'cam \(12[0-6],' for the frames where the camera settles on Gafgarion.
# Then: fftmem.py battle (units, modes), fftwork.py (Work: covers, blit cache, poses).
# Do not touch the emulator while it runs: keys typed meanwhile go into the same queue.
set -u
CORE=$(realpath "$1"); CHAPTER=$(realpath "$2"); CAM=${3:-}
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../.." && pwd)
# TiEmu's profiles live in the main checkout (not in git); a worktree uses them there.
MAIN=$(git -C "$ROOT" worktree list --porcelain | awk '/^worktree /{print $2; exit}')
export PATH="$MAIN/tools/bin:$PATH"
FM="$HERE/fftmem.py"
P="$MAIN/tools/tiemu/89t"
cp "$CORE" "$P/core.89g" && cp "$CHAPTER" "$P/ch01.89g" || exit 1
cd "$MAIN" || exit 1
TI_WINDOW_WAIT=200 TI_STATE=hw3 timeout 400 ti-emu restart "$P/core.89g" "$P/ch01.89g" | tail -1
ti-key 'fftstory()' ENTER
timeout 5 tail -f /dev/null
for i in $(seq 1 80); do
    ti-key --hold 0.2 ENTER >/dev/null 2>&1
    out=$(timeout 10 python3 "$FM" battle 2>&1 | head -1)
    if echo "$out" | grep -q 'OPENING stage 0'; then break; fi
done
echo "$out" | grep -q 'OPENING stage 0' || { echo "no battle reached: $out"; exit 1; }
if [ -n "$CAM" ]; then
    for i in $(seq 1 80); do
        out=$(timeout 10 python3 "$FM" battle 2>&1 | head -1)
        if echo "$out" | grep -q banner; then continue; fi
        if echo "$out" | grep -Eq "$CAM"; then break; fi
    done
fi
timeout 10 python3 "$FM" battle
