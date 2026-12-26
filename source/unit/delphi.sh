#!/bin/sh
# AANAV: CarPlay / Android Auto map in the 12.3" cluster, NavIgnore, green menu. For Delphi MST2 STD2Nav, see README.txt.
# What to do stands in ACTION.txt, the answer is written to RESULT.txt.
# The unit shows a green screen when this script ends with 0 and a red one otherwise, on top of everything else.
SD=${1:-/sdc1}
SD=${SD%/}
[ -f "$SD/aanav/aanav-tool" ] || SD=/sdc0
[ -f "$SD/aanav/aanav-tool" ] || exit 1
T=$SD/aanav/aanav-tool
mount -uw "$SD"
# crash reports the unit keeps (written before this start): the only trace of what stopped when the unit restarted
mkdir "$SD/CRASHES" 2>/dev/null
ls -la /persistence/coredumps > "$SD/CRASHES/list.txt" 2>&1
for X in /persistence/coredumps/*.core*; do [ -f "$X" ] && cp "$X" "$SD/CRASHES/"; done
# the report of this mod's own decoder goes once it is on the card, so that a later one is a new one
[ -f "$SD/CRASHES/aa-live-codec.core" ] && rm -f /persistence/coredumps/aa-live-codec.core
mount -uw /extbin >/dev/null 2>&1
mount -uw /extbin/apps >/dev/null 2>&1
"$T" "$SD"
CODE=$?
MountPathSync /extbin/apps >/dev/null 2>&1
if [ "$CODE" = 10 ]; then
    # normal use with the card in: write LOG and DIAG and take the green screen away again
    "$T" "$SD" log </dev/null >/dev/null 2>&1 &
    /bin/ksh "$SD/aanav/diag.sh" "$SD" </dev/null >/dev/null 2>&1 &
    ( sleep 6; slay -f iv ) </dev/null >/dev/null 2>&1 &
    CODE=0
fi
exit $CODE
