#!/bin/ksh
# AANAV: writes down what is running on the unit, three times in four minutes. Only reads; the answers go to DIAG on the card.
SD=${1:-/sdc1}
SD=${SD%/}
PATH=/proc/boot:/bin:/usr/bin:/sbin:/usr/sbin:/ffs/sbin:/extbin/apps/bin:/extbin/apps/usr/bin:$PATH
export PATH
A=/extbin/apps
mkdir "$SD/DIAG" 2>/dev/null
N=1
while [ -d "$SD/DIAG/$N" ]; do N=$((N + 1)); done
D=$SD/DIAG/$N
mkdir "$D" || exit 1

part() { echo; echo "=== $*"; }
# one command with a time limit, so that nothing can hang here
limited() {
    LIMIT=$1; shift
    "$@" 2>&1 &
    P=$!
    ( sleep $LIMIT; kill -9 $P ) >/dev/null 2>&1 &
    W=$!
    wait $P 2>/dev/null
    kill $W >/dev/null 2>&1
}
# the memory cards, and what makes one of them a map card for the unit
cards() {
    part mounts; mount; df -k
    part "scan rules"; grep MEDIA_SCAN_SD $A/cfg/MHConfig.cfg
    for C in /sdc1 /sdc2; do
        part "card $C"; ls -la $C
        part "maps $C"; ls -la $C/maps $C/maps/*
        for X in $C/maps/*/nds/dbinfo.txt; do [ -f "$X" ] && { part "$X"; ls -la "${X%/*}"; cat "$X"; }; done
    done
}
snap() {
    part date; date
    limited 30 cards
    part processes; limited 15 pidin ar
    for X in NavigationServer MediaHandler NavServices SensorHandler TTIHandler CarPlay AndroidAuto ClusterServices Most aanav-bridge j9; do
        part "threads $X"; limited 10 pidin -p $X
    done
    part "environment NavigationServer"; limited 10 pidin -p NavigationServer env
    part "files NavigationServer"; limited 10 pidin -p NavigationServer fds
    part memory; limited 10 pidin info
    part "ram files"; ls -la /dev/shmem
    part tmp; ls -la /tmp
    for X in /dev/shmem/aanav.log /dev/shmem/aanav.booted /dev/shmem/aanav.nav.starts /dev/shmem/aanav.cp.starts /dev/shmem/aanav.aa.starts /dev/shmem/aanav.status /dev/shmem/aanav.cp.status /persistence/aanav.cnt; do
        [ -f "$X" ] && { part "$X"; cat "$X"; }
    done
}
once() {
    part versions; uname -a; cat $A/cfg/version.txt; cat $A/cfg/image.id
    part mounts; mount; df -k
    part programs; ls -la $A/bin/NavigationServer $A/bin/CarPlay $A/bin/AndroidAuto $A/aanav $A/aanav/orig $A/aanav/lib
    part hmi; ls -la $A/hmi/HMI $A/hmi/HMI/jar $A/hmi/HMI/errlog; cksum $A/hmi/HMI/runHMI.sh
    part "green menu"; ls -la $A/GEM $A/GEM_PROD
    part crashes; ls -la /var/dumps /ramdisk /ramdisk/var $A/errlog /persistence
    part "start list"; cat /ffs/etc/procman_core.cfg
}
once > "$D/unit.txt" 2>&1
snap > "$D/minute-1.txt" 2>&1
limited 10 cat /dev/slog > "$D/slog.bin"
sleep 90
snap > "$D/minute-3.txt" 2>&1
sleep 90
snap > "$D/minute-5.txt" 2>&1
limited 10 cat /dev/slog > "$D/slog-5.bin"
for X in /dev/shmem/aanav*.txt /dev/shmem/cp111*.status /dev/shmem/aanav*.log; do [ -f "$X" ] && cp "$X" "$D/"; done
echo "done" > "$D/DONE.txt"
sync
