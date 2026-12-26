#!/bin/sh
# fills ../sdcard from out/ (run build.sh first)
set -e
cd "$(dirname "$0")"; C=../sdcard; mkdir -p "$C/aanav"
for f in aanav-tool aanav-bridge launch-nav launch-aa launch-cp libaanav_feed.so probe.so probe-0883.so libcp111-hooks.so menu.sh AANAV.esd; do cp "out/$f" "$C/aanav/"; done
cp unit/diag.sh "$C/aanav/"; cp unit/delphi.sh "$C/"
printf 'INSTALL\r\n' > "$C/ACTION.txt"
