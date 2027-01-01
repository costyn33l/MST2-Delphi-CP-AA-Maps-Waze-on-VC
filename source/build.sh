#!/bin/sh
# Builds everything for the unit with arm-none-eabi-gcc; no QNX SDK: the libc stub below is for linking only and is never shipped.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd); S=$HERE/src; O=${OUT:-$HERE/out}; FF=${FF:-$HERE/ffbuild}; FFS=${FFS:-$HERE/inputs/ffmpeg}
# Inputs (not part of this project, see docs/BUILDING.md): the libraries of tetesh/mst2-delphi-mod 1.0.3 for P0879D and P0883D with the 12.3" cluster
# (fix.py checks their SHA-256), and FFmpeg 6.1.5 with ffpatch/arm-aligned.patch, built with ffbuild.sh.
TETESH=${TETESH:-$HERE/inputs/tetesh}; PROBE=${PROBE:-$TETESH/probe.so}; PROBE3=${PROBE3:-$TETESH/probe-0883.so}; CPLIB=${CPLIB:-$TETESH/libcp111-hooks.so}; STUBSYMS="$HERE/libc.syms"
P=arm-none-eabi-; mkdir -p "$O"
# QNX 6.5 has no support for Thumb code (seen in the car: SIGILL inside a Thumb __udivsi3). With -mcpu=cortex-a8 gcc would pick the
# Thumb builds of libgcc and libm, so the ARM ones are named here, and nothing with a Thumb mapping symbol gets through.
GCCLIB=$(${P}gcc -marm -print-libgcc-file-name); MLIB=$(${P}gcc -marm -print-file-name=libm.a)
arm_only() { if ${P}readelf -sW "$1" | grep -q ' \$t'; then echo "THUMB CODE in $1"; exit 1; fi; }
F="-marm -mcpu=cortex-a8 -mfloat-abi=soft -mno-unaligned-access -O2 -ffreestanding -fno-builtin -fno-short-enums -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections -Wall -Wextra -Werror -std=gnu11 -I$S"
while read s; do echo ".global $s"; echo ".type $s,%function"; echo "$s: bx lr"; done < "$STUBSYMS" > "$O/stub.S"
${P}gcc -marm -mcpu=cortex-a8 -mfloat-abi=soft -nostdlib -shared -Wl,-soname,libc.so.3 -Wl,--hash-style=sysv -o "$O/libc.so.3" "$O/stub.S"
cc() { ${P}gcc $F $3 -c "$S/$1" -o "$O/$2"; }
exe() { n=$1; shift; ${P}gcc -marm -mfloat-abi=soft -mcpu=cortex-a8 -nostdlib -Wl,--gc-sections -Wl,-dynamic-linker,/usr/lib/ldqnx.so.2 -Wl,--hash-style=sysv -Wl,-Ttext-segment=0x100000 -Wl,-z,max-page-size=0x1000 -Wl,-z,norelro -Wl,--no-warn-rwx-segments -e _start -o "$O/$n" "$O/start.o" "$@" "$O/libc.so.3" "$GCCLIB"; arm_only "$O/$n"; if ${P}nm -D "$O/$n" | grep -q " memalign$"; then echo "memalign in $n"; exit 1; fi; ${P}strip "$O/$n"; python3 "$HERE/add_qnx_note.py" "$O/$n" >/dev/null; }
cc start.S start.o ""
cc launch.c launch-nav.o -DPROGRAM=1; cc launch.c launch-aa.o -DPROGRAM=2; cc launch.c launch-cp.o -DPROGRAM=3
exe launch-nav "$O/launch-nav.o"; exe launch-aa "$O/launch-aa.o"; exe launch-cp "$O/launch-cp.o"
ZOOM_FLAGS=""
if [ "${AANAV_WHEEL_ZOOM:-0}" = 1 ]; then ZOOM_FLAGS="-DAANAV_WHEEL_ZOOM"; fi
cc bridge.c bridge.o "$ZOOM_FLAGS"; cc cp.c cp.o "$ZOOM_FLAGS"; cc guard.c guard.o ""; cc box.c box.o ""; cc set.c set.o ""; cc bounded_ring.c ring.o ""; cc dcc_nv12.c nv12.o ""; cc view.c view.o ""; cc view_rows.c rows.o ""
${P}gcc -marm -mcpu=cortex-a8 -mfpu=neon -mfloat-abi=softfp -mno-unaligned-access -O2 -ffreestanding -fno-builtin -fno-short-enums -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections -Wall -Wextra -Werror -std=gnu11 -DVIEW_NEON -I$S -c "$S/view_rows.c" -o "$O/rows-neon.o"
${P}gcc -marm -mcpu=cortex-a8 -mfloat-abi=soft -mno-unaligned-access -O2 -fno-short-enums -ffunction-sections -fdata-sections -fno-unwind-tables -fno-asynchronous-unwind-tables -include $HERE/ffshim.h -I$FF -I$FFS -I$S -c "$S/dec.c" -o "$O/dec.o"
${P}gcc -marm -mcpu=cortex-a8 -mfloat-abi=soft -mno-unaligned-access -O2 -fno-short-enums -ffunction-sections -c "$S/shim.c" -o "$O/shim.o"
exe aanav-bridge -Wl,--wrap=memalign,--wrap=free,--wrap=realloc "$O/guard.o" "$O/box.o" "$O/bridge.o" "$O/cp.o" "$O/set.o" "$O/ring.o" "$O/nv12.o" "$O/view.o" "$O/rows.o" "$O/rows-neon.o" "$O/dec.o" "$O/shim.o" -Wl,--start-group "$FF/libavcodec/libavcodec.a" "$FF/libavutil/libavutil.a" -Wl,--end-group "$MLIB"
G="$F -fPIC -fvisibility=hidden -std=gnu99"
for f in feed runtime_hook dcc_arm32_hook; do ${P}gcc $G -c "$S/$f.c" -o "$O/$f.pic.o"; done
${P}gcc -marm -mfloat-abi=soft -mcpu=cortex-a8 -nostdlib -shared -Wl,-z,defs -Wl,--gc-sections -Wl,--hash-style=sysv -Wl,-z,max-page-size=0x1000 -Wl,-z,norelro -Wl,-soname,libaanav_feed.so -Wl,-init,aanav_feed_init -o "$O/libaanav_feed.so" "$O/feed.pic.o" "$O/runtime_hook.pic.o" "$O/dcc_arm32_hook.pic.o" "$O/libc.so.3" "$GCCLIB"
arm_only "$O/libaanav_feed.so"; ${P}strip "$O/libaanav_feed.so"
python3 "$HERE/probefix/fix.py" "$PROBE" "$O/probe.so"; python3 "$HERE/probefix/fix.py" "$PROBE3" "$O/probe-0883.so"; python3 "$HERE/nightfix/fix.py" "$CPLIB" "$O/libcp111-hooks.so"; cp "$HERE/unit/menu.sh" "$O/"; python3 "$HERE/gem/gen.py" "$O/AANAV.esd"
pin() { printf 'static const struct pinned %s = {%su, "%s"};\n' "$1" "$(stat -c%s "$2")" "$(sha256sum "$2" | cut -c1-64)"; }
{ echo '/* generated */'; echo 'struct pinned { uint32_t size; const char *sha; };'
  pin launch_nav "$O/launch-nav"; pin launch_aa "$O/launch-aa"; pin launch_cp "$O/launch-cp"; pin cplib "$O/libcp111-hooks.so"; pin menu "$O/menu.sh"; pin esd "$O/AANAV.esd"; pin feed "$O/libaanav_feed.so"; pin probe "$O/probe.so"; pin probe_0883 "$O/probe-0883.so"; pin bridge "$O/aanav-bridge"; } > "$O/payload.h"
${P}gcc $F -I"$O" -c "$S/tool.c" -o "$O/tool.o"; cc sha.c sha.o ""
exe aanav-tool "$O/tool.o" "$O/sha.o" "$O/set.o"
ls -l "$O/launch-cp" "$O/libcp111-hooks.so" "$O/launch-nav" "$O/launch-aa" "$O/aanav-bridge" "$O/libaanav_feed.so" "$O/probe.so" "$O/aanav-tool"
