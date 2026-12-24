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
# GitHub no admite ficheros de mas de 100 MB: los grandes se parten en trozos de 90 MB y el manifest lo indica
python3 - "$D/$J" <<'PY'
import json, os, sys
d = sys.argv[1]; m = json.load(open(d + '/manifest.json')); T = 90 * 1024 * 1024
for f in m['ficheros']:
    p = os.path.join(d, f[0])
    if os.path.getsize(p) <= T: continue
    datos = open(p, 'rb').read(); n = (len(datos) + T - 1) // T
    for k in range(n): open(p + '.parte%d' % k, 'wb').write(datos[k * T:(k + 1) * T])
    os.remove(p); f[2:] = [n]; print('partido en %d trozos: %s' % (n, f[0]))
json.dump(m, open(d + '/manifest.json', 'w'), ensure_ascii=False)
PY
touch "$D/.nojekyll"
du -sh "$D"; find "$D" -type l | wc -l; find "$D" -size +95M
