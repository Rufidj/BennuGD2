#!/bin/bash
# Compila bgdi para navegador. Uso: web/build.sh
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
B="$ROOT/build/wasm"
source "${EMSDK_DIR:-$HOME/emsdk}/emsdk_env.sh" >/dev/null 2>&1
# fake_dl.h (tabla de modulos estaticos) generado aparte, sin tocar el de core/include
mkdir -p "$B/gen/core/include" "$B/gen/modules"
cp "$ROOT/core/make-fakedl.sh" "$B/gen/core/"
for m in libbggfx libbggpu libbginput libbgload libbgsound libsdlhandler libmod_debug libmod_gfx libmod_input libmod_misc libmod_sound libmod_3d libmod_net; do
    ln -sfn "$ROOT/modules/$m" "$B/gen/modules/$m"
done
[ -L "$B/gen/modules/libmod_video" ] && rm "$B/gen/modules/libmod_video"
"$ROOT/web/gen_video_stub.sh" "$ROOT" "$B/gen/modules/libmod_video"
(cd "$B/gen/core" && bash make-fakedl.sh >/dev/null)
emcmake cmake -S "$ROOT/web" -B "$B" -DCMAKE_BUILD_TYPE=Release -DBGD_GLDEBUG=${BGD_GLDEBUG:-OFF} -DBGD_NOMBRES=${BGD_NOMBRES:-OFF} >/dev/null
cmake --build "$B" -j"$(nproc)" "$@"
echo "### $B/bin/bgdi.html"
