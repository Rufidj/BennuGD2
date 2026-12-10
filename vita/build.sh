#!/bin/bash
# Compila bgdi para PS Vita (VitaSDK + vitaGL). Uso: vita/build.sh   -> build/vita/bin/bgdi.self
# Proyecto CMake aparte (como web/): no usa ni toca los CMake de las demas plataformas.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
B="$ROOT/build/vita"
export VITASDK="${VITASDK:-/usr/local/vitasdk}"
export PATH="$VITASDK/bin:$PATH"
# vitaGL propio con el traductor de GLSL (el de la VitaSDK no lo trae): una vez, en build/vita/deps
if [ ! -f "$B/deps/lib/libvitaGL.a" ]; then
    rm -rf "$B/deps/vitaGL"; mkdir -p "$B/deps/lib"; cp -r "$ROOT/vitaGL" "$B/deps/vitaGL"
    patch -d "$B/deps/vitaGL" -p1 -N -r - < "$ROOT/vita/patches/vitagl-vglmul.patch" >/dev/null || true   # orden de multiplicar matrices (ya aplicado si no cambia nada)
    make -C "$B/deps/vitaGL" -j"$(nproc)" HAVE_GLSL_SUPPORT=1 HAVE_SHADER_CACHE=1 NO_DEBUG=1 >/dev/null
    cp "$B/deps/vitaGL/libvitaGL.a" "$B/deps/lib/"
fi
# fake_dl.h (tabla de modulos estaticos) generado aparte, sin tocar el de core/include
mkdir -p "$B/gen/core/include" "$B/gen/modules"
cp "$ROOT/core/make-fakedl.sh" "$B/gen/core/"
for m in libbggfx libbggpu libbginput libbgload libbgsound libsdlhandler libmod_debug libmod_gfx libmod_input libmod_misc libmod_sound libmod_3d libmod_net; do
    ln -sfn "$ROOT/modules/$m" "$B/gen/modules/$m"
done
[ -L "$B/gen/modules/libmod_video" ] && rm "$B/gen/modules/libmod_video"
"$ROOT/web/gen_video_stub.sh" "$ROOT" "$B/gen/modules/libmod_video"
(cd "$B/gen/core" && bash make-fakedl.sh >/dev/null)
cmake -S "$ROOT/vita" -B "$B" -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$B" -j"$(nproc)" "$@"
# un salto "ldr pc, [pc, #-4]" lleva una direccion fija que no se reubica: en Vita3K funciona y en la consola revienta
if arm-vita-eabi-objdump -d --no-show-raw-insn "$B/bin/bgdi" | grep -B4 "ldr[[:space:]]*pc, \[pc, #-4\]" | grep "^[0-9a-f]* <"; then
    echo "ERROR: saltos absolutos sin reubicar (llamada de cola a una funcion del sistema): el juego reventaria en la consola"; exit 1
fi
echo "### $B/bin/bgdi.self"
