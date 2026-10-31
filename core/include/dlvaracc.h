/*
 *  Copyright (C) SplinterGU (Fenix/BennuGD) (Since 2006)
 *
 *  This file is part of Bennu Game Development
 *
 *  This software is provided 'as-is', without any express or implied
 *  warranty. In no event will the authors be held liable for any damages
 *  arising from the use of this software.
 *
 *  Permission is granted to anyone to use this software for any purpose,
 *  including commercial applications, and to alter it and redistribute it
 *  freely, subject to the following restrictions:
 *
 *     1. The origin of this software must not be misrepresented; you must not
 *     claim that you wrote the original software. If you use this software
 *     in a product, an acknowledgment in the product documentation would be
 *     appreciated but is not required.
 *
 *     2. Altered source versions must be plainly marked as such, and must not be
 *     misrepresented as being the original software.
 *
 *     3. This notice may not be removed or altered from any source
 *     distribution.
 *
 */

/* --------------------------------------------------------------------------- */

#ifndef _DLVARACC_H
#define _DLVARACC_H

/* --------------------------------------------------------------------------- */

/* Los datos de las variables (globales, locales, publicas) de los procesos y modulos no estan alineados a su tamano:
   en LG webOS (ARM de 32 bits, "Bus error" en un double/int64 suelto) se acceden con tipos de alineacion 1; en el
   resto de plataformas son los tipos normales (codigo identico al de siempre) */
#ifndef BGD_UNALIGNED_TYPES
#define BGD_UNALIGNED_TYPES
#include <stdint.h>
#if defined(__WEBOS__) || defined(__arm__)
#define BGD_UA __attribute__((aligned(1)))
#else
#define BGD_UA
#endif
typedef uint64_t BGD_UA bgd_u64;
typedef int64_t  BGD_UA bgd_i64;
typedef uint32_t BGD_UA bgd_u32;
typedef int32_t  BGD_UA bgd_i32;
typedef uint16_t BGD_UA bgd_u16;
typedef int16_t  BGD_UA bgd_i16;
typedef float    BGD_UA bgd_f32;
typedef double   BGD_UA bgd_f64;
#endif

#include <stdint.h>

/* --------------------------------------------------------------------------- */

#undef LOCQWORD
#undef LOCDWORD
#undef LOCWORD
#undef LOCBYTE

#undef LOCINT64
#undef LOCINT32
#undef LOCINT16
#undef LOCINT8

#undef LOCUINT64
#undef LOCUINT32
#undef LOCUINT16
#undef LOCUINT8

#undef LOCFLOAT
#undef LOCDOUBLE

#undef GLOQWORD
#undef GLODWORD
#undef GLOWORD
#undef GLOBYTE

#undef GLOINT64
#undef GLOINT32
#undef GLOINT16
#undef GLOINT8

#undef GLOUINT64
#undef GLOUINT32
#undef GLOUINT16
#undef GLOUINT8

#undef GLOFLOAT
#undef GLODOUBLE

/* --------------------------------------------------------------------------- */
/* Macros for accessing local data of an instance                              */
/* --------------------------------------------------------------------------- */

#define LOCEXISTS(m,a)    (m##_locals_fixup[a].size != -1)
#define GLOEXISTS(m,a)    (m##_globals_fixup[a].data_offset)

#define LOCADDR(m,a,b)    ((uint8_t *)(intptr_t)((a)->locdata) + (uint64_t)(intptr_t)m##_locals_fixup[b].data_offset)
#define GLOADDR(m,a)      (m##_globals_fixup[a].data_offset)

#define LOCQWORD(m,a,b)   (*(bgd_u64 *)LOCADDR(m,a,b))
#define LOCDWORD(m,a,b)   (*(bgd_u32 *)LOCADDR(m,a,b))
#define LOCWORD(m,a,b)    (*(bgd_u16 *)LOCADDR(m,a,b))
#define LOCBYTE(m,a,b)    (*(uint8_t  *)LOCADDR(m,a,b))

#define LOCINT64(m,a,b)   (*(bgd_i64 *)LOCADDR(m,a,b))
#define LOCINT32(m,a,b)   (*(bgd_i32 *)LOCADDR(m,a,b))
#define LOCINT16(m,a,b)   (*(bgd_i16 *)LOCADDR(m,a,b))
#define LOCINT8(m,a,b)    (*(int8_t   *)LOCADDR(m,a,b))

#define LOCUINT64(m,a,b)  LOCQWORD(m,a,b)
#define LOCUINT32(m,a,b)  LOCDWORD(m,a,b)
#define LOCUINT16(m,a,b)  LOCWORD(m,a,b)
#define LOCUINT8(m,a,b)   LOCBYTE(m,a,b)

#define LOCFLOAT(m,a,b)   (*(bgd_f32 *)LOCADDR(m,a,b))
#define LOCDOUBLE(m,a,b)  (*(bgd_f64 *)LOCADDR(m,a,b))


#define GLOQWORD(m,a)     (*(bgd_u64 *)GLOADDR(m,a))
#define GLODWORD(m,a)     (*(bgd_u32 *)GLOADDR(m,a))
#define GLOWORD(m,a)      (*(bgd_u16 *)GLOADDR(m,a))
#define GLOBYTE(m,a)      (*(uint8_t  *)GLOADDR(m,a))

#define GLOINT64(m,a)     (*(bgd_i64 *)GLOADDR(m,a))
#define GLOINT32(m,a)     (*(bgd_i32 *)GLOADDR(m,a))
#define GLOINT16(m,a)     (*(bgd_i16 *)GLOADDR(m,a))
#define GLOINT8(m,a)      (*(int8_t   *)GLOADDR(m,a))

#define GLOUINT64(m,a)    GLOQWORD(m,a)
#define GLOUINT32(m,a)    GLODWORD(m,a)
#define GLOUINT16(m,a)    GLOWORD(m,a)
#define GLOUINT8(m,a)     GLOBYTE(m,a)

#define GLOFLOAT(m,a)     (*(bgd_f32 *)GLOADDR(m,a))
#define GLODOUBLE(m,a)    (*(bgd_f64 *)GLOADDR(m,a))


/* --------------------------------------------------------------------------- */

#endif
