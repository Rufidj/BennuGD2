#!/usr/bin/env python3
"""Actualiza el juego ya instalado en la Vita por FTP (VitaShell): modelos que cambian, main.dcb y eboot.bin.
uso: python3 -I vita/tools/subir_ftp.py <carpeta_datos> <juego.vpk> <ip> [--subir]"""
import ftplib, os, sys, io, zipfile
datos, vpk, ip = sys.argv[1:4]
base = 'ux0:/app/BNGD00010'
f = ftplib.FTP(); f.connect(ip, 1337, timeout=60); f.login()
def tam(rel):
    d, n = os.path.split(rel); L = []
    f.cwd('/' + base + ('/' + d if d else ''))
    f.retrlines('LIST', L.append)
    for l in L:
        p = l.split(None, 8)
        if len(p) == 9 and p[8] == n: return int(p[4])
    return None
cambian = []
for r, _, fs in os.walk(os.path.join(datos, 'Assets', 'Models')):
    for n in fs:
        rel = os.path.relpath(os.path.join(r, n), datos)
        if tam(rel) != os.path.getsize(os.path.join(datos, rel)): cambian.append(rel)
print(len(cambian), 'modelos distintos')
if '--subir' in sys.argv:
    z = zipfile.ZipFile(vpk)
    todo = [(r, open(os.path.join(datos, r), 'rb').read()) for r in cambian]
    todo += [('main.dcb', open(os.path.join(datos, 'main.dcb'), 'rb').read()), ('eboot.bin', z.read('eboot.bin'))]
    for rel, d in todo:
        d_, n = os.path.split(rel)
        f.cwd('/' + base + ('/' + d_ if d_ else ''))
        f.storbinary('STOR ' + n, io.BytesIO(d), 65536)
        assert tam(rel) == len(d), 'tamano distinto: ' + rel
        print('subido', rel, flush=True)
    f.cwd('/' + base); o = io.BytesIO(); f.retrbinary('RETR eboot.bin', o.write)
    print('eboot verificado' if o.getvalue() == z.read('eboot.bin') else 'EBOOT DISTINTO')
f.quit()
