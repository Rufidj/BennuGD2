#!/usr/bin/env python3
"""Convierte las capturas capNN.raw que deja el juego (CAPTURA=n) en un PNG en rejilla.  capturas.py salida.png"""
import glob, os, sys
from PIL import Image
d = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../build/vita/vita3k/pref/ux0/data/bennugd2")
fs = sorted(glob.glob(d + "/cap*.raw"))
TAM = {960 * 544 * 4: (960, 544), 720 * 408 * 4: (720, 408)}
ims = [Image.frombytes("RGBA", TAM[os.path.getsize(f)], open(f, "rb").read()).convert("RGB").transpose(Image.FLIP_TOP_BOTTOM).resize((480, 272)) for f in fs if any(open(f, "rb").read()[0::4097])]
if not ims: sys.exit("no hay capturas")
g = Image.new("RGB", (960, 272 * ((len(ims) + 1) // 2)))
for i, im in enumerate(ims): g.paste(im, (i % 2 * 480, i // 2 * 272))
g.save(sys.argv[1]); print(len(ims), "capturas ->", sys.argv[1])
