#!/bin/sh
# Draws a test map as an iPhone would send it (values 0 to 255), runs it through view.c and writes before.png / after.png. Needs gcc, cairo, ffmpeg.
# run.sh [width height], for example 1840 1104 (139 dpi) or 980 588 (260 dpi)
set -e
cd "$(dirname "$0")"; W=${1:-1840}; H=${2:-1104}; S=../../src
gcc -O2 -w -o mk_full mk_full.c -lcairo -lm
gcc -O2 -w -I$S -o vt vt.c $S/view.c $S/view_rows.c $S/dcc_nv12.c -Wl,--defsym=view_rows_neon=view_rows_c
./mk_full $W $H 2.0 1 25 > map.yuv
for n in 0 1; do ./vt map.yuv $W $H $n 0 out$n.nv12 full; done
ffmpeg -v error -f rawvideo -pix_fmt nv12 -s 800x480 -i out0.nv12 -y before.png
ffmpeg -v error -f rawvideo -pix_fmt nv12 -s 800x480 -i out1.nv12 -y after.png
