#!/bin/bash
# Paquete de BennuGD2 para Raspberry Pi (Linux ARM64): bgdi + el juego de ejemplo Galaxian + lanzadores + LEEME.
#   Necesita:  docker run ... ./build.sh rpi use_sdl2_gpu   (bgdi de ARM64)   y   build/linux-gnu/bin/bgdc  (compilador del PC)
#   OUT=<carpeta>  ./tools/package_rpi.sh      ->   <OUT>/$NAME.tar.gz
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${OUT:-$HERE/build/rpi-package}"
# ARCH=armhf empaqueta la version de 32 bits (./build.sh rpi32); por defecto, ARM64
if [ "$ARCH" = armhf ]; then TRIPLE=arm-linux-gnueabihf; NAME=bennugd2-rpi-armhf; else TRIPLE=aarch64-linux-gnu; NAME=bennugd2-rpi-aarch64; fi
BGDI="$HERE/build/$TRIPLE/bin/bgdi"; BGDC="$HERE/build/linux-gnu/bin/bgdc"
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
BennuGD2 para Raspberry Pi (Linux @LBL@) - VERSION DE PRUEBA
============================================================
@VALE@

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
if [ "$ARCH" = armhf ]; then
  sed -i 's/@LBL@/ARM de 32 bits/; s/@VALE@/Vale para: Raspberry Pi 2, 3, 4 y Zero 2 W con Raspberry Pi OS de 32 bits (Bullseye, Bookworm o posterior).\nNO vale para Pi 1 ni Pi Zero (ARMv6). Con el sistema de 64 bits usa el paquete aarch64./' "$P/LEEME.txt"
else
  sed -i 's/@LBL@/ARM64/; s/@VALE@/Vale para: Raspberry Pi 3, 4, 5 y Zero 2 W con Raspberry Pi OS de 64 bits (Bullseye, Bookworm o posterior).\nNO vale para el sistema de 32 bits (usa el paquete armhf) ni para Pi 1 \/ Pi Zero./' "$P/LEEME.txt"
fi
( cd "$OUT" && tar czf $NAME.tar.gz bennugd2-rpi )
echo "paquete: $OUT/$NAME.tar.gz ($(du -h "$OUT/$NAME.tar.gz" | cut -f1))"
