#!/bin/bash
# Opus para el chat de voz de la web -> vendor/opus/wasm. Uso: web/build_opus.sh <carpeta con el codigo de opus-1.5.2>
set -e
SRC=$(cd "$1" && pwd); ROOT=$(cd "$(dirname "$0")/.." && pwd)
source "${EMSDK_DIR:-$HOME/emsdk}/emsdk_env.sh" >/dev/null 2>&1
B="$ROOT/build/wasm-opus"
emcmake cmake -S "$SRC" -B "$B" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$ROOT/vendor/opus/wasm" -DOPUS_BUILD_PROGRAMS=OFF -DOPUS_BUILD_TESTING=OFF -DOPUS_STACK_PROTECTOR=OFF -DOPUS_FORTIFY_SOURCE=OFF -DOPUS_HARDENING=OFF >/dev/null
cmake --build "$B" -j8 >/dev/null
cmake --install "$B" >/dev/null
ls -l "$ROOT/vendor/opus/wasm/lib/libopus.a"
