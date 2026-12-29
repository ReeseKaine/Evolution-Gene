#!/bin/bash
# build_ffmpeg.sh linux|win : the decode-only FFmpeg the port links (LGPL 2.1, shared libraries:
# avformat, avcodec, avutil, swresample) into port/third_party/ffmpeg-<target>. Source: FFmpeg 7.1.1
# (ffmpeg.org) unpacked in ~/tools/xma/ffmpeg-7.1.1. Decoders: the game's own audio (WMA v2 music,
# XMA in the XACT wave bank) and the formats players import (MP3, FLAC, Ogg Vorbis / Opus, AAC, WMA).
set -e
T=$1
SRC=$HOME/tools/xma/ffmpeg-7.1.1
OUT=$(cd "$(dirname "$0")/.." && pwd)/port/third_party/ffmpeg-$T
W=$HOME/tools/si-ff-$T
mkdir -p "$W" && cd "$W"
COMMON="--prefix=$OUT --enable-shared --disable-static --disable-programs --disable-doc --disable-network
 --disable-autodetect --disable-debug --disable-x86asm --disable-everything --disable-avdevice --disable-swscale
 --disable-avfilter --disable-postproc --enable-swresample
 --enable-decoder=wmav1,wmav2,wmapro,xma1,xma2,mp3,mp3float,flac,vorbis,opus,aac,pcm_s16le,pcm_s16be,pcm_s24le,pcm_f32le,alac
 --enable-demuxer=asf,xwma,wav,mp3,flac,ogg,mov,aac
 --enable-parser=mpegaudio,flac,vorbis,opus,aac
 --enable-protocol=file"
if [ "$T" = win ]; then
  "$SRC/configure" $COMMON --target-os=mingw32 --arch=x86_64 --cross-prefix=x86_64-w64-mingw32- \
    --extra-ldflags="-static-libgcc" > configure.log
else
  "$SRC/configure" $COMMON > configure.log
fi
make -j16 > make.log 2>&1
make install > install.log 2>&1
cp "$SRC/COPYING.LGPLv2.1" "$OUT/"
echo "built $T -> $OUT (add FFMPEG-NOTICE.txt there)"
