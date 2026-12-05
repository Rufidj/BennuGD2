#!/bin/bash
# Monta el sitio estatico (GitHub Pages o cualquier hosting de ficheros) en build/pages/.
# Antes: web/build.sh y el empaquetado web del juego (build/wasm/bin/<carpeta> con manifest.json).
#   web/preparar_pages.sh [carpeta_del_juego=karts]
# Sin el puente (servidor.py) no hay online: GitHub Pages solo sirve ficheros.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; J="${1:-karts}"; B="$ROOT/build/wasm/bin"; D="$ROOT/build/pages"
[ -f "$B/$J/manifest.json" ] || { echo "falta $B/$J/manifest.json"; exit 1; }
rm -rf "$D"; mkdir -p "$D"
cp "$B/bgdi.js" "$B/bgdi.wasm" "$D/"
cp -rL "$B/$J" "$D/$J"                                   # -L: copias de verdad, no enlaces
sed "s|<body|<script>window.bgdJuego='$J'</script><body|" "$B/bgdi.html" > "$D/index.html"
grep -q "window.bgdJuego='$J'" "$D/index.html" || { echo "no se ha podido preparar index.html"; exit 1; }
touch "$D/.nojekyll"
du -sh "$D"; find "$D" -type l | wc -l; find "$D" -size +95M
