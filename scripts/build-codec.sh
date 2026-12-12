#!/usr/bin/env bash
set -euo pipefail
# Native Linux, or MinGW-w64 cross build / MSYS2 UCRT64: build-codec.sh windows
root=$(cd "$(dirname "$0")/.." && pwd)
target=${1:-native}
build="$root/build-codec-$target"
mkdir -p "$build/source" "$build/ffmpeg" "$build/out"
if [ ! -f "$build/source/ffmpeg-8.0.1/configure" ]; then
  tar -xf "$root/third_party/ffmpeg-8.0.1.tar.xz" -C "$build/source"
fi
source_dir="$build/source/ffmpeg-8.0.1"
opts=(--disable-everything --disable-autodetect --disable-programs --disable-doc --disable-network --disable-avdevice --disable-avfilter --disable-swscale --disable-swresample --disable-x86asm --disable-debug --disable-shared --enable-static --enable-pic --enable-small --enable-demuxer=mov --enable-decoder=alac,aac --disable-gpl --disable-nonfree)
cxx=${CXX:-g++}
extra=(-pthread -ldl -lm)
output="$build/out/libtermwave_ffmpeg.so"
if [ "$target" = windows ]; then
  prefix=${CROSS_PREFIX:-x86_64-w64-mingw32-}
  opts+=(--target-os=mingw32 --arch=x86_64 --enable-cross-compile --cross-prefix="$prefix")
  cxx="${prefix}g++"
  cc="${prefix}gcc"
  if ! command -v "$cc" >/dev/null; then cc="${prefix}gcc-posix"; cxx="${prefix}g++-posix"; fi
  opts+=(--cc="$cc" --cxx="$cxx")
  extra=(-static-libgcc -static-libstdc++ -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic -lbcrypt -lole32 -luuid)
  output="$build/out/termwave_ffmpeg.dll"
fi
cd "$build/ffmpeg"
if [ ! -f ffbuild/config.mak ]; then "$source_dir/configure" "${opts[@]}"; fi
make -j "${JOBS:-6}" libavformat/libavformat.a libavcodec/libavcodec.a libavutil/libavutil.a
"$cxx" -DTW_CODEC_BUILD -std=c++23 -O2 -shared -fPIC -fvisibility=hidden -I"$source_dir" -I"$build/ffmpeg" \
  "$root/codec/m4a_decoder.cpp" -Wl,--exclude-libs,ALL -Wl,--start-group \
  libavformat/libavformat.a libavcodec/libavcodec.a libavutil/libavutil.a -Wl,--end-group \
  "${extra[@]}" -o "$output"
cp "$source_dir/COPYING.LGPLv2.1" "$build/out/FFmpeg-LGPL-2.1.txt"
echo "Built: $output"
