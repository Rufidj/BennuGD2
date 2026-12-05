/* PS Vita: lo que el motor espera de un sistema tipo Linux y la VitaSDK no trae. Se incluye en todos los .c (-include). */
#ifndef VITA_COMPAT_H
#define VITA_COMPAT_H
#ifndef __cplusplus
#include <psp2/kernel/sysmem.h>
/* sysinfo() para MEMORY_FREE / MEMORY_TOTAL (libmod_misc) */
struct sysinfo { unsigned long totalram, freeram, sharedram, bufferram, totalswap, freeswap; unsigned int mem_unit; };
static inline int sysinfo( struct sysinfo * i ) {
    SceKernelFreeMemorySizeInfo f; f.size = sizeof( f );
    sceKernelGetFreeMemorySize( &f );
    i->totalram = 512ul * 1024 * 1024; i->freeram = ( unsigned long ) f.size_user;
    i->sharedram = i->bufferram = i->totalswap = i->freeswap = 0; i->mem_unit = 1;
    return 0;
}
#endif
/* libmod_misc/m_mem.c: en Linux mira la version del kernel; aqui sysinfo() ya da bytes */
static inline int kernel_version_type( void ) { return 1; }
#ifndef SOMAXCONN
#define SOMAXCONN 128
#endif
#endif
