/* PS Vita: lo que Jolt espera de Linux (glibc) y newlib no da por defecto. Solo para Jolt y libmod_3d_jolt.cpp (-include). */
#ifndef VITA_JOLT_COMPAT_H
#define VITA_JOLT_COMPAT_H
#include <alloca.h>
#include <stdlib.h>
#include <malloc.h>
#ifdef __cplusplus
extern "C" {
#endif
int posix_memalign( void ** p, size_t align, size_t size );
#ifdef __cplusplus
}
#endif
#endif
