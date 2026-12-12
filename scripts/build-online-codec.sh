#!/usr/bin/env bash
set -euo pipefail
# Small LGPL MP3 converter, for the bundled yt-dlp. No network or video output.
root=$(cd "$(dirname "$0")/.." && pwd)
target=${1:-windows}
build="$root/build-online-codec"
prefix=${CROSS_PREFIX:-x86_64-w64-mingw32-}
cc="${prefix}gcc-posix"
host=(--host=x86_64-w64-mingw32)
cross=(--target-os=mingw32 --arch=x86_64 --enable-cross-compile --cross-prefix="$prefix" --cc="$cc" --cxx="${prefix}g++-posix")
programs=(ffmpeg.exe ffprobe.exe)
output="$root/bin/online"
if [ "$target" = native ]; then
  build="$root/build-online-codec-native"; prefix=""; cc=cc; host=(); cross=(); programs=(ffmpeg ffprobe); output="$build/out"
fi
mkdir -p "$build/source" "$build/lame" "$build/ffmpeg" "$build/prefix" "$root/bin/online"
if [ ! -f "$build/source/lame-3.100/configure" ]; then tar -xf "$root/third_party/lame-3.100.tar.gz" -C "$build/source"; fi
if [ ! -f "$build/source/ffmpeg-8.0.1/configure" ]; then tar -xf "$root/third_party/ffmpeg-8.0.1.tar.xz" -C "$build/source"; fi
cd "$build/lame"
if [ ! -f Makefile ]; then
  CC="$cc" AR="${prefix}ar" RANLIB="${prefix}ranlib" "$build/source/lame-3.100/configure" "${host[@]}" --prefix="$build/prefix" --disable-shared --enable-static --disable-frontend --disable-decoder --disable-nasm
fi
make -j6
make install
cd "$build/ffmpeg"
if [ ! -f ffbuild/config.mak ]; then
  "$build/source/ffmpeg-8.0.1/configure" "${cross[@]}" \
    --disable-everything --disable-autodetect --disable-doc --disable-network --disable-avdevice --disable-swscale --disable-x86asm --disable-debug --disable-shared --enable-static --enable-small --disable-gpl --disable-nonfree \
    --enable-ffmpeg --enable-ffprobe --enable-protocol=file,pipe --enable-demuxer=mov,matroska,ogg,mp3,wav,flac --enable-decoder=aac,alac,opus,vorbis,mp3,mp3float,flac,pcm_s16le,pcm_s24le,pcm_s32le,pcm_f32le --enable-parser=aac,mpegaudio,opus,vorbis,flac \
    --enable-libmp3lame --enable-encoder=libmp3lame --enable-muxer=mp3,mov --enable-filter=aresample,aformat,anull --extra-cflags="-I$build/prefix/include" --extra-ldflags="-L$build/prefix/lib -static"
fi
make -j6 "${programs[@]}"
mkdir -p "$output"
cp "${programs[@]}" "$output/"
for program in "${programs[@]}"; do "${prefix}strip" "$output/$program"; done
cp "$build/source/lame-3.100/COPYING" "$output/LAME-LICENSE.txt"
cp "$build/source/ffmpeg-8.0.1/COPYING.LGPLv2.1" "$output/FFmpeg-LICENSE.txt"
