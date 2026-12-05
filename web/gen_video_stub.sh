#!/bin/sh
# libmod_video vacio para la web (sin FFmpeg): mismas funciones, todas devuelven 0. Uso: gen_video_stub.sh <raiz> <destino>
set -e
mkdir -p "$2"
cp "$1/modules/libmod_video/libmod_video_exports.h" "$1/modules/libmod_video/libmod_video.h" "$2/"
{
    echo '#include <stdint.h>'
    echo '#include "bgddl.h"'
    echo '#include "libmod_video.h"'
    sed -n 's/.*FUNC( *"[A-Z0-9_]*" *,.*, *\(libmod_video_[a-z0-9_]*\) *).*/\1/p' "$2/libmod_video_exports.h" | sort -u |
        while read -r f; do echo "int64_t $f( INSTANCE *my, int64_t *params ) { (void)my; (void)params; return 0; }"; done
    echo '#include "libmod_video_exports.h"'
    echo 'void __bgdexport( libmod_video, module_initialize )() {}'
    echo 'void __bgdexport( libmod_video, module_finalize )() {}'
} > "$2/video_stub.c.tmp"
cmp -s "$2/video_stub.c.tmp" "$2/video_stub.c" 2>/dev/null && rm "$2/video_stub.c.tmp" || mv "$2/video_stub.c.tmp" "$2/video_stub.c"
