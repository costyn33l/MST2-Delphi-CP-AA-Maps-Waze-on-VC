#!/bin/sh
# Builds the H.264 decoder of FFmpeg 6.1.5 for the unit, with NEON: unpacks third_party/ffmpeg-6.1.5.tar.xz, applies ffpatch/arm-aligned.patch.
# Configured with NEON switched on, then compiled for soft float: only the assembler files contain NEON, so that the plain C paths stay
# usable on their own. No Thumb, no unaligned access. No GPL parts are switched on (LGPL 2.1 or later).
set -e
HERE=$(cd "$(dirname "$0")" && pwd); mkdir -p "$HERE/inputs"; cd "$HERE/inputs"
if [ ! -d ffmpeg ]; then tar -xf ../third_party/ffmpeg-6.1.5.tar.xz; patch -s -p1 -d ffmpeg-6.1.5 < ../ffpatch/arm-aligned.patch; mv ffmpeg-6.1.5 ffmpeg; fi
rm -rf "$HERE/ffbuild"; mkdir "$HERE/ffbuild"; cd "$HERE/ffbuild"
"$HERE/inputs/ffmpeg/configure" --cross-prefix=arm-none-eabi- --arch=arm --cpu=armv7-a --target-os=none --enable-cross-compile \
 --disable-everything --disable-autodetect --disable-programs --disable-doc --disable-avdevice --disable-avformat --disable-avfilter \
 --disable-swresample --disable-swscale --disable-postproc --disable-network --disable-pthreads --disable-thumb --disable-fast-unaligned --disable-debug \
 --enable-runtime-cpudetect --enable-decoder=h264 --optflags=-O2 --extra-ldflags='--specs=nosys.specs' \
 --extra-cflags="-marm -mcpu=cortex-a8 -mfpu=neon -mfloat-abi=softfp -mno-unaligned-access -ffunction-sections -fdata-sections -fno-short-enums -include $HERE/ffshim.h"
sed -i 's/-mfpu=neon -mfloat-abi=softfp/-mfloat-abi=soft/g; s/-mfloat-abi=softfp/-mfloat-abi=soft/g' ffbuild/config.mak
make -j"$(nproc)" libavcodec/libavcodec.a libavutil/libavutil.a
