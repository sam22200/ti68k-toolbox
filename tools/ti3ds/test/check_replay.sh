#!/bin/sh
# Record a timeline and a snapshot pre-roll on the PC host served in real time, then replay both
# from their start states: the RAM must end on the recorded hash (exact replays, bug reports).
T=$(cd "$(dirname "$0")/.." && pwd)
IMG=${1:?image}; ST=${2:?start state .t3s}; PORT=${3:-8099}
R=$(mktemp -d); H=http://127.0.0.1:$PORT
TI3DS_ROOT=$R TI3DS_CLOCK=1800000000 "$T/build/ti3ds-pc" "$IMG" --load "$ST" --serve "$PORT" --realtime >/dev/null 2>&1 &
PID=$!
for i in $(seq 1 50); do curl -s -m 1 $H/status >/dev/null && break; sleep 0.1; done
sleep 11                                    # past the first pre-roll checkpoint (10 s)
curl -s -X POST "$H/bug/timeline?action=start" >/dev/null
curl -s -X POST --data "UP UP 2ND" $H/keys >/dev/null; sleep 2
curl -s -X POST "$H/hold?key=DOWN&down=1" >/dev/null; sleep 0.3; curl -s -X POST "$H/hold?key=DOWN&down=0" >/dev/null
curl -s -X POST --data "SHIFT" $H/keys >/dev/null; sleep 2
curl -s -X POST "$H/bug/timeline?action=stop&title=t" >/dev/null; sleep 4
curl -s -X POST --data "DOWN 2ND" $H/keys >/dev/null; sleep 2
curl -s -X POST "$H/bug?title=s" >/dev/null
kill $PID
ok=0; n=0
for d in "$R"/bug-reports/*/; do
  for pair in "start.t3s inputs.log" "pre.t3s pre-inputs.log"; do
    set -- $pair
    [ -f "$d/$2" ] || continue
    n=$((n + 1))
    out=$("$T/build/ti3ds-pc" "$IMG" --load "$d/$1" --replay "$d/$2" 2>/dev/null | grep replay)
    echo "$2: $out"
    case "$out" in *MATCH) case "$out" in *MISMATCH) ;; *) ok=$((ok + 1)) ;; esac ;; esac
  done
done
rm -rf "$R"
[ $n = 2 ] && [ $ok = 2 ] && echo "replays exact" || { echo "replay FAILED ($ok/$n)"; exit 1; }
