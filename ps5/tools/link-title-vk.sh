#!/usr/bin/env bash
# Enlaza el runtime de BennuGD2 con Vulkan (RADV) para PS5, con la receta de PS5_Vulkan (no la del native-app-boilerplate/OpenGL).
#   PS5_VK=1 ./build.sh ps5 static one-job      (genera build/x86_64-sie-ps5-vk/bin/*.a)
#   ps5/tools/link-title-vk.sh PPSAxxxxx "Nombre" /ruta/sce_sys [/ruta/game.dcb]
# Salida: build/ps5-vk-title/<ID>/ (eboot.bin, sce_sys, sce_module/libc.prx, spv/, data/game.dcb)
set -euo pipefail
ID=$1 NAME=$2 SCE=$3 DCB=${4:-}
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
V=${PS5_VULKAN_DIR:-$HOME/Escritorio/ps5-vulkan/PS5_Vulkan}
SDK=${PS5_PAYLOAD_SDK:-$V/.deps/native/ps5-payload-sdk}
BP=${PS5_BOILERPLATE:-$HOME/Escritorio/ps5-opengl/native-app-boilerplate}
PAC=${PS5_PACBREW_PREFIX:-$HOME/ps5-payload-sdk-pacbrew/target/user/homebrew}
LIBS=$ROOT/build/x86_64-sie-ps5-vk/bin
W=$ROOT/build/ps5-vk-link; OUT=$ROOT/build/ps5-vk-title/$ID
ARCHIVE=${RADV_ARCHIVE:-$V/.deps/native/radv-release/lib/libvulkan_radeon.ps5.a}
TOOL=$V/build/host/ps5-native-tool; NATIVE=$V/tooling/native
export PS5_PAYLOAD_SDK=$SDK PS5_CLANG=${PS5_CLANG:-$(command -v clang)}
cc() { sh "$V/tooling/prospero-clang18" "$@"; }
mkdir -p "$W/obj" "$W/stubs"
INC="-I$BP/vendor/zlib-shim -I$BP/vendor/bennugd2-core-include -I$BP/vendor/bennugd2-bgdrtm -I$BP/vendor/bennugd2-bgdi -I$BP/vendor/sdl2-real/include/SDL2"
for f in main ps5_paths; do
  cc -std=gnu11 -O2 -D__PROSPERO__ -D__STATIC__ -DUSE_REAL_PS5_OPENGL -DG3D_VK_PS5 -DUSE_SDL2_GPU $INC -c "$ROOT/ps5/native-app/src/$f.c" -o "$W/obj/$f.o"
done
cc -std=c++20 -O2 -fno-exceptions -fno-rtti -c "$NATIVE/app_crt.cpp" -o "$W/obj/app_crt.o"
stub() { cc -std=c11 -O2 -fPIC -c "$V/$2" -o "$W/obj/${1}_stub.o"; "$SDK/bin/prospero-lld" --shared -soname "$1.prx" -o "$W/stubs/$1.so" "$W/obj/${1}_stub.o"; }
stub libSceAgc vendor/ps5/sdk/stubs/agc_canary_link_stub.c
stub libSceAgcDriver vendor/ps5/sdk/stubs/agc_driver_canary_link_stub.c
# modulos del sistema que el SDK de Vulkan no trae como stub (decodificador de video por hardware, dialogo comun): se toman del SDK del boilerplate
for l in libSceVideodec2 libSceCommonDialog; do cp "$BP/.deps/native/ps5-payload-sdk/target/lib/$l.so" "$W/stubs/$l.so"; done
printf '{\n    global:\n        _start;\n    local:\n        *;\n};\n' > "$W/app-symbols.map"   # nada se exporta (los archivos del motor no son hidden)
source "$V/tools/radv-link.sh"
radv_link_recipe "$V" "$SDK" "$ARCHIVE" || exit 2
# las mismas envolturas que usa el boilerplate (rutas del sandbox: ps5_paths.c / libps5_runtime_gaps)
for n in fopen opendir gzopen open stat lstat getcwd realpath; do radv_link_flags+=("--wrap=$n"); done
JOLT=${PS5_JOLT:-$ROOT/build/x86_64-sie-ps5/bin/libJolt.a}; G=$LIBS; F=$BP/apps/bennugd2/libs/ffmpeg; B=$BP/apps/bennugd2/libs
ENGINE=("$G/libbgdrtm.a" "$G/libbggfx.a" "$G/libbggpu.a" "$G/libbginput.a" "$G/libbgload.a" "$G/libbgsound.a" "$G/libmod_3d.a" "$JOLT" "$G/libmod_ads.a" "$G/libmod_debug.a" "$G/libmod_gfx.a" "$G/libmod_iap.a" "$G/libmod_input.a" "$G/libmod_misc.a" "$G/libmod_net.a" "$G/libmod_sound.a" "$G/libmod_video.a" "$G/libsdlhandler.a")
DEPS=("$F/libtheoradec.a" "$F/libvorbis.a" "$F/libogg.a" "$B/libps5_runtime_gaps.a" "$B/libSDL2.a" "$B/libSDL2_gpu.a" "$B/libSDL2_image_shim.a" "$B/libSDL2_mixer.a"
  "$F/libavformat.a" "$F/libavcodec.a" "$F/libswscale.a" "$F/libswresample.a" "$F/libmp3lame.a" "$F/libavutil.a" "$F/libssl.a" "$F/libcrypto.a" "$F/libiconv.a" "$F/liblzma.a" "$B/libfreetype.a" "$B/libpng16.a" "$F/libbz2.a" "$B/libsamplerate.a" "$BP/vendor/extras/libextras.a")
link_once() {
  "$SDK/bin/prospero-lld" "${radv_linker_script[@]}" --eh-frame-hdr "${radv_link_flags[@]}" --version-script "$W/app-symbols.map" "$@" --exclude-libs=ALL --error-limit=0 \
    $( [ -f "$W/glstubs.o" ] && echo "$W/glstubs.o" ) \
    -e _start -o "$W/llvm-pie.elf" "$W/obj/app_crt.o" "$W"/obj/main.o "$W"/obj/ps5_paths.o \
    "$W/stubs/libSceAgc.so" "$W/stubs/libSceAgcDriver.so" "$W/stubs/libSceVideodec2.so" "$W/stubs/libSceCommonDialog.so" --start-group "${ENGINE[@]}" "${DEPS[@]}" --end-group "${radv_link_inputs[@]}" --as-needed "$SDK"/target/lib/*.so
}
# el codigo GL (libmod_3d_rhi_gl.c, renderer GL de sdl-gpu) sigue enlazado pero no se ejecuta en modo Vulkan: sus llamadas a gl* van a stubs que avisan
rm -f "$W/glstubs.o"
link_once 2>"$W/link0.log" || true
# todo gl*/egl* que el motor referencia (aunque lo satisfaga el stub libSceGLSlimVSH.so del SDK: seria una importacion de un modulo que no se carga = null)
{ for a in "${ENGINE[@]}" "${DEPS[@]}"; do "$SDK/bin/llvm-nm" -u "$a" 2>/dev/null; done | awk '$1=="U" && $2 ~ /^e?gl[A-Z]/ {print $2}'; grep -o "undefined symbol: e\?gl[A-Za-z0-9_]*" "$W/link0.log" | awk '{print $3}'; } | sort -u > "$W/glsyms.txt"
{ echo '#include <stdio.h>'; echo 'long readlink(void){ return -1; } long pathconf(void){ return -1; }'; echo 'static void nogl(const char *n){ static int c; if (c++ < 20) fprintf(stderr, "GL-STUB: llamada a %s en modo Vulkan\n", n); }'
  while read -r f; do echo "long $f(void){ nogl(\"$f\"); return 0; }"; done < "$W/glsyms.txt"; } > "$W/glstubs.c"
cc -std=gnu11 -O1 -c "$W/glstubs.c" -o "$W/glstubs.o"
echo "stubs GL: $(wc -l < "$W/glsyms.txt")"
link_once 2>"$W/link1.log" || { echo "enlace 1 fallo; simbolos sin definir:"; grep -o "undefined symbol: [^ ]*" "$W/link1.log" | sort | uniq -c | sort -rn | head -${SHOW:-60}; exit 1; }
echo "enlace 1 OK"
# segunda pasada: los simbolos debiles de Mesa sin proveedor valen 0 (como en la plantilla / Red2Vk)
"$SDK/bin/llvm-nm" -D "$W/llvm-pie.elf" | awk '$1 == "w" { printf "--defsym=%s=0\n", $2 }' > "$W/weak-null.rsp"
link_once "@$W/weak-null.rsp" 2>"$W/link2.log" || { echo "enlace 2 fallo"; grep error "$W/link2.log" | head; exit 1; }
# importaciones que ningun modulo cargado exporta (serian 0 en ejecucion)
STUBS=("$W/stubs/libSceAgc.so" "$W/stubs/libSceAgcDriver.so" "$W/stubs/libSceVideodec2.so" "$W/stubs/libSceCommonDialog.so")
null_imports=$(comm -23 <("$SDK/bin/llvm-nm" -D --undefined-only "$W/llvm-pie.elf" | awk '$1 == "U" { sub(/@.*/, "", $2); print $2 }' | sort -u) \
    <(for l in "$SDK"/target/lib/*.so "${STUBS[@]}"; do case ${l##*/} in libkernel_sys.so | libScePosixForWebKit.so) continue ;; esac; "$SDK/bin/llvm-nm" -D --defined-only "$l" 2>/dev/null | awk '{ print $NF }'; done | sort -u))
[ -z "$null_imports" ] || { echo "AVISO importaciones nulas: ${null_imports//$'\n'/ }"; }
"$TOOL" link --in "$W/llvm-pie.elf" --out "$W/eboot.elf" --stub-dir "$SDK/target/lib" $(for s in "${STUBS[@]}"; do echo --stub "$s"; done) --module-sdk 0x02000009 --companion-sdk 0x08050001 --file-name eboot.elf
rm -rf "$OUT"; mkdir -p "$OUT/sce_sys" "$OUT/sce_module" "$OUT/data" "$OUT/spv"
"$TOOL" self --sign --in "$W/eboot.elf" --out "$OUT/eboot.bin" --magic 0x1D3D154F
"$TOOL" self --inspect --file "$OUT/eboot.bin" > /dev/null
cp -r "$SCE"/. "$OUT/sce_sys"/
cp "$V/runtime/libc.prx" "$OUT/sce_module/libc.prx"
cp "$ROOT"/modules/libmod_3d/spv_cache/*.spv "$ROOT"/modules/libmod_3d/spv_cache/*.meta "$OUT/spv/"
[ -z "$DCB" ] || cp "$DCB" "$OUT/data/game.dcb"
echo "titulo listo: $OUT ($(du -sh "$OUT" | cut -f1))"
