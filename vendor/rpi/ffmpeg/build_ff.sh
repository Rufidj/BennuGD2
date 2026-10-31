#!/bin/bash
# FFmpeg 7.1 para Raspberry Pi (Linux ARM64) con TODOS sus decodificadores por software, https (OpenSSL estatico) y mp3 (LAME).
# Se ejecuta DENTRO del contenedor docker/raspberry (ver Dockerfile), desde la raiz del repositorio:
#   docker run --rm -u $(id -u):$(id -g) -v $PWD:/work -e HOME=/tmp bennugd2-rpi:bullseye vendor/rpi/ffmpeg/build_ff.sh
# El codigo fuente (ffmpeg-7.1/) se descomprime aqui desde https://ffmpeg.org/releases/ffmpeg-7.1.tar.xz y no se guarda en git.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
# ARCH=armhf compila la version de 32 bits (Raspberry Pi OS de 32 bits, ARMv7); por defecto, ARM64
if [ "$ARCH" = armhf ]; then TRIPLE=arm-linux-gnueabihf; FFARCH=arm; CFL="-march=armv7-a -mfpu=neon-vfpv4 -mfloat-abi=hard"; PFX="$HERE/prefix-armhf"; B="$HERE/build-armhf"
else TRIPLE=aarch64-linux-gnu; FFARCH=aarch64; CFL="-march=armv8-a"; PFX="$HERE/prefix"; B="$HERE/build"; fi
SRC="$HERE/ffmpeg-7.1"; mkdir -p "$B"; cd "$B"
export PKG_CONFIG_LIBDIR=/usr/lib/$TRIPLE/pkgconfig:/usr/share/pkgconfig PKG_CONFIG_PATH=
"$SRC/configure" --prefix="$PFX" --cross-prefix=$TRIPLE- --enable-cross-compile --arch=$FFARCH --target-os=linux --enable-pic \
  --pkg-config=pkg-config --pkg-config-flags=--static \
  --disable-shared --enable-static --disable-programs --disable-doc --disable-debug --disable-autodetect \
  --enable-version3 --enable-openssl --enable-zlib --enable-bzlib --enable-lzma --enable-libmp3lame --enable-v4l2-m2m \
  --disable-avdevice --enable-swscale --enable-swresample --enable-network --enable-neon \
  --extra-cflags="$CFL"
make -j"$(nproc)"
make install
echo FF_OK
