#!/bin/sh
# Runs the 3DS build in Azahar on an Xvfb display (default :97, never the user's desktop), with a
# private home (tools/azahar/home: config, SD card in home/data/azahar-emu/sdmc) and the CPU clock
# at 300 % (Azahar ignores the New 3DS 804 MHz boost, ConfigureNew3DSCPU is unimplemented).
#   ./azahar.sh install | start | stop | restart | shot FILE.png | sd
T=$(cd "$(dirname "$0")" && pwd)
A="$T/../azahar"                                # local, not in git; a worktree uses the main checkout's
[ -d "$A/squashfs-root" ] || [ "$1" = install ] || \
  A="$(cd "$T" && cd "$(dirname "$(git rev-parse --path-format=absolute --git-common-dir)")" && pwd)/tools/azahar"
D=${DISPLAY_3DS:-:97}
VER=2127.1
CFG="$A/home/config/azahar-emu/qt-config.ini"
case "$1" in
  install)
    mkdir -p "$A" && cd "$A" || exit 1
    [ -f azahar.AppImage ] || curl -sSL -o azahar.AppImage \
      "https://github.com/azahar-emu/azahar/releases/download/$VER/azahar.AppImage" || exit 1
    chmod +x azahar.AppImage && [ -d squashfs-root ] || ./azahar.AppImage --appimage-extract >/dev/null
    mkdir -p "$A/home/data/azahar-emu/sdmc/ti89" "$(dirname "$CFG")"
    [ -f "$CFG" ] || printf '[Core]\ncpu_clock_percentage=@Variant(\\0\\0\\0\\x81\\0\\0\\0\\0\\0\\0\\x1\\x2c)\ncpu_clock_percentage\\default=false\n[System]\nis_new_3ds=true\nis_new_3ds\\default=false\n' > "$CFG"
    echo "Azahar $VER in $A; SD card: $A/home/data/azahar-emu/sdmc (put the image in ti89/)" ;;
  start)
    xdpyinfo -display "$D" >/dev/null 2>&1 || { setsid Xvfb "$D" -screen 0 1280x1024x24 -listen tcp -ac >/dev/null 2>&1 &
      for i in $(seq 1 50); do xdpyinfo -display "$D" >/dev/null 2>&1 && break; sleep 0.1; done; sleep 1; }
    # TI3DS_MIC_SOURCE: a PulseAudio source for the 3DS microphone (e.g. ti3ds_mic.monitor)
    [ -n "$TI3DS_MIC_SOURCE" ] && export PULSE_SOURCE="$TI3DS_MIC_SOURCE"
    XDG_DATA_HOME="$A/home/data" XDG_CONFIG_HOME="$A/home/config" DISPLAY=$D \
      setsid "$A/squashfs-root/AppRun" "$T/build/3ds/ti3ds.3dsx" >"$A/home/azahar.out" 2>&1 < /dev/null &
    for i in $(seq 1 60); do
      curl -s -m 2 "http://127.0.0.1:${TI3DS_PORT:-8089}/status" >/dev/null && { echo "Azahar ready"; exit 0; }
      # Azahar sometimes quits right after starting on a fresh Xvfb: start it once more
      [ "$i" = 15 ] && ! pgrep -x AppRun.wrapped >/dev/null && [ -z "$TI3DS_RETRIED" ] && TI3DS_RETRIED=1 exec "$0" start
      sleep 1
    done
    echo "azahar: no API after 60 s ($A/home/azahar.out)" >&2; exit 1 ;;
  stop) for p in $(pgrep -x AppRun.wrapped); do kill -9 "$p"; done
    for i in $(seq 1 50); do pgrep -x AppRun.wrapped >/dev/null || break; sleep 0.1; done
    echo "Azahar stopped" ;;
  restart) "$0" stop; sleep 3; "$0" start ;;   # a start right after a kill quits at once
  shot) DISPLAY=$D import -window root -crop 860x540+210+228 "${2:-azahar.png}" ;;
  sd) echo "$A/home/data/azahar-emu/sdmc/ti89" ;;
  *) sed -n '2,5p' "$0"; exit 2 ;;
esac
