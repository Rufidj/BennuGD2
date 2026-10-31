# Compilacion cruzada de BennuGD2 para Raspberry Pi (Linux ARM64) desde un PC x86_64, SIN emulacion.
# Base Debian 11 "bullseye" (glibc 2.31): el binario resultante corre en Raspberry Pi OS Bullseye, Bookworm y posteriores.
#   docker build -t bennugd2-rpi:bullseye docker/raspberry
#   docker run --rm -u $(id -u):$(id -g) -v $PWD:/work bennugd2-rpi:bullseye ./build.sh rpi use_sdl2_gpu
FROM debian:bullseye-slim
ENV DEBIAN_FRONTEND=noninteractive
# Debian 11 ya no recibe soporte: sus paquetes estan en archive.debian.org (los indices estan caducados, de ahi Check-Valid-Until)
RUN printf 'deb http://archive.debian.org/debian bullseye main\ndeb http://archive.debian.org/debian-security bullseye-security main\n' > /etc/apt/sources.list \
 && echo 'Acquire::Check-Valid-Until "false"; Acquire::Retries "5";' > /etc/apt/apt.conf.d/99archive
RUN dpkg --add-architecture arm64 \
 && apt-get update \
 && apt-get install -y --no-install-recommends \
      build-essential cmake make pkg-config ca-certificates git python3 \
      gcc-aarch64-linux-gnu g++-aarch64-linux-gnu \
      qemu-user-static \
      libsdl2-dev:arm64 libsdl2-mixer-dev:arm64 libsdl2-image-dev:arm64 \
      libgles2-mesa-dev:arm64 libegl1-mesa-dev:arm64 zlib1g-dev:arm64 libfreetype6-dev:arm64 \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /work

# Para el reproductor: FFmpeg 7.1 propio (el de Debian 11 es el 4.3, demasiado viejo) con https (OpenSSL estatico), mp3 (LAME) y bz2/lzma
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      libssl-dev:arm64 libmp3lame-dev:arm64 libbz2-dev:arm64 liblzma-dev:arm64 xz-utils \
 && rm -rf /var/lib/apt/lists/*

# Raspberry Pi OS de 32 bits (armhf, ARMv7): compilador cruzado y las mismas librerias en armhf
RUN dpkg --add-architecture armhf \
 && apt-get update \
 && apt-get install -y --no-install-recommends \
      gcc-arm-linux-gnueabihf g++-arm-linux-gnueabihf \
      libsdl2-dev:armhf libsdl2-mixer-dev:armhf libsdl2-image-dev:armhf \
      libgles2-mesa-dev:armhf libegl1-mesa-dev:armhf zlib1g-dev:armhf libfreetype6-dev:armhf \
      libssl-dev:armhf libmp3lame-dev:armhf libbz2-dev:armhf liblzma-dev:armhf \
 && rm -rf /var/lib/apt/lists/*
