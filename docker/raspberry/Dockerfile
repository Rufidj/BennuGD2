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
