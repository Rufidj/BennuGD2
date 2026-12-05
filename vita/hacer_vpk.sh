#!/bin/bash
# Empaqueta un juego de BennuGD2 para PS Vita.
#   vita/hacer_vpk.sh <carpeta del juego> <salida.vpk> [titulo] [TITLE_ID] [icono.png]
# La carpeta del juego tiene main.dcb y sus datos (se copian tal cual a app0:). TITLE_ID: 4 letras + 5 cifras (BNGD00001).
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
export VITASDK="${VITASDK:-/usr/local/vitasdk}"; export PATH="$VITASDK/bin:$PATH"
JUEGO="$(cd "$1" && pwd)"; OUT="$(realpath -m "$2")"; TITULO="${3:-BennuGD2}"; TID="${4:-BNGD00001}"; ICONO="$5"
ELF="$ROOT/build/vita/bin/bgdi"
[ -f "$JUEGO/main.dcb" ] || { echo "falta $JUEGO/main.dcb"; exit 1; }
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
arm-vita-eabi-strip -g "$ELF" -o "$T/bgdi.elf"
vita-elf-create "$T/bgdi.elf" "$T/bgdi.velf" >/dev/null
vita-make-fself -c "$T/bgdi.velf" "$T/eboot.bin" >/dev/null
mkdir -p "$T/vpk/sce_sys"
vita-mksfoex -s TITLE_ID="$TID" -d ATTRIBUTE2=12 "$TITULO" "$T/vpk/sce_sys/param.sfo"      # ATTRIBUTE2=12: memoria extendida
python3 - "$T/vpk/sce_sys/icon0.png" "$ICONO" "$TITULO" <<'PY'
import sys
from PIL import Image, ImageDraw
out, src, tit = sys.argv[1], sys.argv[2], sys.argv[3]
if src:
    im = Image.open(src).convert('RGB').resize((128, 128), Image.LANCZOS)
else:
    im = Image.new('RGB', (128, 128), (40, 90, 170)); d = ImageDraw.Draw(im); d.text((10, 56), tit[:16], fill=(255, 255, 255))
im.convert('P', palette=Image.ADAPTIVE, colors=256).save(out)
PY
cp "$T/eboot.bin" "$T/vpk/"
( cd "$JUEGO" && cp -r . "$T/vpk/" )
rm -f "$OUT"; ( cd "$T/vpk" && zip -qr -0 "$OUT" . )        # sin comprimir: el VPK se instala mas rapido
echo "### $OUT ($(du -h "$OUT" | cut -f1))"
