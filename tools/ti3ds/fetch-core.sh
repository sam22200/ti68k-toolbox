#!/bin/sh
# Fetches the TiEmu 3.04 source (GPL-2) that the PC's Docker TiEmu is built from: Ubuntu 22.04's
# tiemu 3.04~git20110801-nogdb+dfsg1-2build1, Debian patches applied. ti3ds compiles its core
# (src/core) with the patches in patches/ (performance only); it stays local (tools/ti3ds/upstream/, not in git).
set -e
D=$(cd "$(dirname "$0")" && pwd)/upstream
# a core already fetched gets the patches added since: only one that applies cleanly as a
# whole (one already in, or overlapped by a later one, does not)
if [ -d "$D/tiemu/src/core" ]; then
  for p in "$D/../patches"/*.patch; do
    (cd "$D/tiemu" && patch -p1 -s -N -f --dry-run < "$p" >/dev/null 2>&1) || continue
    (cd "$D/tiemu" && patch -p1 -s -N < "$p") && echo "applied $(basename "$p")"
  done
  echo "core already in $D/tiemu"; exit 0
fi
mkdir -p "$D"
docker run --rm -u 0 -v "$D:/out" ubuntu:22.04 sh -c '
  sed -i "/^deb /{p;s/^deb /deb-src /}" /etc/apt/sources.list
  apt-get update -qq >/dev/null 2>&1 && apt-get install -y -qq dpkg-dev >/dev/null 2>&1
  cd /out && apt-get source -qq tiemu=3.04~git20110801-nogdb+dfsg1-2build1 >/dev/null 2>&1
  mv tiemu-3.04*/ tiemu && rm -f tiemu_* && chown -R '"$(id -u):$(id -g)"' /out'
for p in "$D/../patches"/*.patch; do (cd "$D/tiemu" && patch -p1 -s < "$p") && echo "applied $(basename "$p")"; done
echo "core in $D/tiemu/src/core"
