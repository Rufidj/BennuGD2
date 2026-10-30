#!/bin/bash
# Paquete de BennuGD2 para Raspberry Pi (Linux ARM64): bgdi + el juego de ejemplo Galaxian + lanzadores + LEEME.
#   Necesita:  docker run ... ./build.sh rpi use_sdl2_gpu   (bgdi de ARM64)   y   build/linux-gnu/bin/bgdc  (compilador del PC)
#   OUT=<carpeta>  ./tools/package_rpi.sh      ->   <OUT>/bennugd2-rpi-aarch64.tar.gz
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${OUT:-$HERE/build/rpi-package}"
BGDI="$HERE/build/aarch64-linux-gnu/bin/bgdi"; BGDC="$HERE/build/linux-gnu/bin/bgdc"
[ -x "$BGDI" ] || { echo "falta $BGDI (compila con ./build.sh rpi)"; exit 1; }
[ -x "$BGDC" ] || { echo "falta $BGDC"; exit 1; }
P="$OUT/bennugd2-rpi"; rm -rf "$OUT"; mkdir -p "$P/games/galaxian"
cp "$BGDI" "$P/bgdi"; chmod +x "$P/bgdi"

# juego de ejemplo: se compila en una copia, para no dejar el .dcb en games/
SRC="$OUT/galaxian-src"; mkdir -p "$SRC"; cp -r "$HERE/games/bgd-galaxian/." "$SRC/"; rm -f "$SRC"/*.dcb
( cd "$SRC" && "$BGDC" bgd-galaxian.prg > /dev/null )
cp "$SRC/bgd-galaxian.dcb" "$SRC/jkeys.lib" "$P/games/galaxian/" ; cp -r "$SRC/gfx" "$SRC/fnt" "$P/games/galaxian/"; rm -rf "$SRC"

cat > "$P/run.sh" <<'RUN'
#!/bin/sh
# Uso:  ./run.sh juego.dcb      (ejecuta cualquier programa de BennuGD2 compilado)
cd "$(dirname "$0")"
# Sin escritorio (Raspberry Pi OS Lite) SDL usa la pantalla directamente (KMSDRM); con escritorio usa X11 o Wayland solo
if [ -z "$DISPLAY" ] && [ -z "$WAYLAND_DISPLAY" ]; then export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-kmsdrm}"; fi
exec ./bgdi "$@"
RUN
cat > "$P/galaxian.sh" <<'RUN'
#!/bin/sh
cd "$(dirname "$0")/games/galaxian" || exit 1
if [ -z "$DISPLAY" ] && [ -z "$WAYLAND_DISPLAY" ]; then export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-kmsdrm}"; fi
exec ../../bgdi bgd-galaxian.dcb
RUN
chmod +x "$P/run.sh" "$P/galaxian.sh"

cat > "$P/LEEME.txt" <<'TXT'
BennuGD2 para Raspberry Pi (Linux ARM64) - VERSION DE PRUEBA
============================================================
Vale para: Raspberry Pi 3, 4, 5 y Zero 2 W con Raspberry Pi OS de 64 bits (Bullseye, Bookworm o posterior).
NO vale (todavia) para el sistema de 32 bits ni para Pi 1 / Pi 2 / Zero.

1) Instalar las librerias (solo la primera vez):
     sudo apt install libsdl2-2.0-0 libsdl2-image-2.0-0 libsdl2-mixer-2.0-0 libfreetype6
2) Descomprimir, entrar en la carpeta y probar el juego de ejemplo:
     ./galaxian.sh
   Para otros programas:   ./run.sh ruta/al/juego.dcb   (los .dcb se compilan en un PC con bgdc; son los mismos para todas las plataformas)

Teclas del Galaxian: cursores = mover, A = disparar, Intro = empezar, Esc = salir (o mando).

AYUDA A PROBAR - por favor cuenta:
  - modelo de Raspberry, version de Raspberry Pi OS (cat /etc/os-release) y si usas escritorio o consola (Lite);
  - si se ve la imagen, si va fluido (fotogramas) y si suena;
  - si falla: el mensaje de error que sale en la terminal.
Si no arranca la imagen con el escritorio puedes probar:  SDL_VIDEODRIVER=x11 ./galaxian.sh   o   SDL_VIDEODRIVER=wayland ./galaxian.sh
Esta version solo se ha probado emulada en un PC: puede haber fallos graficos o de rendimiento en la placa real.
TXT
( cd "$OUT" && tar czf bennugd2-rpi-aarch64.tar.gz bennugd2-rpi )
echo "paquete: $OUT/bennugd2-rpi-aarch64.tar.gz ($(du -h "$OUT/bennugd2-rpi-aarch64.tar.gz" | cut -f1))"
