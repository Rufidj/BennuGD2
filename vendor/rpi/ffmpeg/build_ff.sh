#!/bin/bash
# FFmpeg 7.1 para Raspberry Pi (Linux ARM64) con TODOS sus decodificadores por software, https (OpenSSL estatico) y mp3 (LAME).
# Se ejecuta DENTRO del contenedor docker/raspberry (ver Dockerfile), desde la raiz del repositorio:
#   docker run --rm -u $(id -u):$(id -g) -v $PWD:/work -e HOME=/tmp bennugd2-rpi:bullseye vendor/rpi/ffmpeg/build_ff.sh
# El codigo fuente (ffmpeg-7.1/) se descomprime aqui desde https://ffmpeg.org/releases/ffmpeg-7.1.tar.xz y no se guarda en git.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$HERE/ffmpeg-7.1"; B="$HERE/build"; mkdir -p "$B"; cd "$B"
export PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig PKG_CONFIG_PATH=
"$SRC/configure" --prefix="$HERE/prefix" --cross-prefix=aarch64-linux-gnu- --enable-cross-compile --arch=aarch64 --target-os=linux --enable-pic \
  --pkg-config=pkg-config --pkg-config-flags=--static \
  --disable-shared --enable-static --disable-programs --disable-doc --disable-debug --disable-autodetect \
  --enable-version3 --enable-openssl --enable-zlib --enable-bzlib --enable-lzma --enable-libmp3lame \
  --disable-avdevice --enable-swscale --enable-swresample --enable-network --enable-neon \
  --extra-cflags="-march=armv8-a"
make -j"$(nproc)"
make install
echo FF_OK
