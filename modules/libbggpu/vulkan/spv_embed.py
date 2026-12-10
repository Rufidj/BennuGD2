#!/usr/bin/env python3
"""Mete en el binario el SPIR-V de los shaders propios de libbggfx (el 2D sobre Vulkan), para que un juego 2D no necesite
la carpeta de shaders precompilados (G3D_SPV_DIR).

Lee los GLSL de un .c (variables `static const char *NOMBRE = "..." "...";`), calcula la clave del RHI (FNV-1a 64 de cada
etapa, como rhi_shader_hash en g_rhi.c) y busca en la carpeta de SPIR-V los <clave>.<etapa>.spv y <clave>.meta que genera
libmod_3d/tools/rhi_vk/glsl2spv.py. Escribe una cabecera C con todo.

Uso: spv_embed.py <fuente.c> <carpeta_spv> <salida.h> VS:FS|@CLAVE [...]
  VS:FS  = variables con el GLSL dentro de <fuente.c> (se calcula la clave)
  @CLAVE = un programa ya volcado de otro modulo, por su clave (p. ej. el YUV de libmod_video, que arma su GLSL con macros)
Ej.:  spv_embed.py g_gpu_vk.c /tmp/spv g_spv_builtin.h VS:FS @0de76093405c6294_0000000000000000_0000000000000000_16a267b38bb29d54_0000000000000000
Si se cambia el texto de un shader, hay que volver a generar su SPIR-V (G3D_DUMP_SHADERS + glsl2spv.py) y esta cabecera.
"""
import sys, re, os

def fnv64(s):
    h = 1469598103934665603
    for b in s.encode('utf-8'):
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h ^ 0xff

def c_unescape(lit):
    out, i = [], 0
    esc = {'n': '\n', 't': '\t', '"': '"', '\\': '\\', 'r': '\r', '0': '\0'}
    while i < len(lit):
        c = lit[i]
        if c == '\\' and i + 1 < len(lit):
            out.append(esc.get(lit[i + 1], lit[i + 1])); i += 2
        else:
            out.append(c); i += 1
    return ''.join(out)

def read_var(src, name):
    m = re.search(r'static\s+const\s+char\s*\*\s*' + name + r'\s*=\s*((?:\s*"(?:[^"\\]|\\.)*")+)\s*;', src)
    if not m:
        sys.exit('no encuentro la variable %s' % name)
    return ''.join(c_unescape(x) for x in re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(1)))

def main():
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    src = open(sys.argv[1], encoding='utf-8').read()
    spv_dir, out = sys.argv[2], sys.argv[3]
    lines = ['/* Generado por spv_embed.py: SPIR-V de los shaders de libbggfx (no editar a mano) */',
             '#include <stddef.h>', '#include <stdint.h>',
             'typedef struct { const char *key; const unsigned char *vert; size_t vert_n; const unsigned char *frag; size_t frag_n; const char *meta; } g_spv_builtin;']
    entries = []
    for n, pair in enumerate(sys.argv[4:]):
        if pair.startswith('@'):
            key = pair[1:]; vs_name, fs_name = 'clave', key[:16]
        else:
            vs_name, fs_name = pair.split(':')
            vs, fs = read_var(src, vs_name), read_var(src, fs_name)
            key = '%016x_0000000000000000_0000000000000000_%016x_0000000000000000' % (fnv64(vs), fnv64(fs))
        data = {}
        for ext in ('vert', 'frag'):
            p = os.path.join(spv_dir, '%s.%s.spv' % (key, ext))
            if not os.path.exists(p):
                sys.exit('falta %s: genera el SPIR-V con G3D_DUMP_SHADERS + glsl2spv.py' % p)
            data[ext] = open(p, 'rb').read()
        meta_p = os.path.join(spv_dir, key + '.meta')
        meta = open(meta_p, encoding='utf-8').read() if os.path.exists(meta_p) else ''
        for ext in ('vert', 'frag'):
            b = data[ext]
            lines.append('static const unsigned char g_spv_%d_%s[%d] = {' % (n, ext, len(b)))
            for i in range(0, len(b), 24):
                lines.append('    ' + ','.join('0x%02x' % x for x in b[i:i + 24]) + ',')
            lines.append('};')
        meta_c = meta.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n')
        lines.append('static const char g_spv_%d_meta[] = "%s";' % (n, meta_c))
        entries.append('    { "%s", g_spv_%d_vert, sizeof(g_spv_%d_vert), g_spv_%d_frag, sizeof(g_spv_%d_frag), g_spv_%d_meta },' % (key, n, n, n, n, n))
        print('%s:%s -> %s (%d + %d bytes)' % (vs_name, fs_name, key, len(data['vert']), len(data['frag'])))
    lines.append('static const g_spv_builtin g_spv_builtins[] = {')
    lines += entries
    lines.append('};')
    open(out, 'w', encoding='utf-8').write('\n'.join(lines) + '\n')

main()
