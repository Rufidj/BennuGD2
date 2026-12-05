/*
 * vita_stubs.c - funciones de la libc POSIX que el motor usa y la VitaSDK no tiene.
 */
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <errno.h>
#include <dirent.h>
#include <glob.h>
#include <sys/types.h>
#ifndef GLOB_NOMATCH
#define GLOB_NOMATCH (-3)
#endif

int posix_memalign( void ** p, size_t align, size_t size ) {
    void * m = memalign( align < sizeof( void * ) ? sizeof( void * ) : align, size );
    if ( !m ) return ENOMEM;
    *p = m;
    return 0;
}

/* sin procesos: EXEC() no puede lanzar programas */
int execvp( const char * file, char * const argv[] ) { ( void ) file; ( void ) argv; errno = ENOSYS; return -1; }
pid_t waitpid( pid_t pid, int * status, int options ) { ( void ) pid; ( void ) status; ( void ) options; errno = ECHILD; return -1; }

/* '*' y '?' (sin corchetes); los nombres que empiezan por '.' solo con un patron que tambien empiece por '.' */
static int comodin( const char * p, const char * n ) {
    if ( *p == 0 ) return *n == 0;
    if ( *p == '*' ) { for ( ;; n++ ) { if ( comodin( p + 1, n ) ) return 1; if ( !*n ) return 0; } }
    if ( !*n ) return 0;
    if ( *p == '?' || *p == *n ) return comodin( p + 1, n + 1 );
    return 0;
}

/* glob() sencillo para DIROPEN: solo comodines en el ultimo trozo de la ruta ("carpeta/ *.png") */
static int cmp( const void * a, const void * b ) { return strcmp( *( char * const * ) a, *( char * const * ) b ); }
int glob( const char * pattern, int flags, int ( *errfunc )( const char *, int ), glob_t * g ) {
    ( void ) errfunc;
    const char * sl = strrchr( pattern, '/' );
    char dir[ 1024 ]; const char * pat;
    size_t cap = 16;
    if ( sl ) { size_t n = ( size_t ) ( sl - pattern ); if ( n >= sizeof( dir ) ) n = sizeof( dir ) - 1; memcpy( dir, pattern, n ); dir[ n ] = 0; if ( !n ) strcpy( dir, "/" ); pat = sl + 1; }
    else { strcpy( dir, "." ); pat = pattern; }
    g->gl_pathc = 0; g->gl_pathv = malloc( cap * sizeof( char * ) ); g->gl_offs = 0;
    if ( !g->gl_pathv ) return GLOB_NOSPACE;
    g->gl_pathv[ 0 ] = NULL;
    DIR * d = opendir( dir );
    if ( !d ) return GLOB_NOMATCH;
    struct dirent * e;
    while ( ( e = readdir( d ) ) ) {
        if ( !strcmp( e->d_name, "." ) || !strcmp( e->d_name, ".." ) ) continue;
        if ( e->d_name[ 0 ] == '.' && pat[ 0 ] != '.' ) continue;
        if ( !comodin( pat, e->d_name ) ) continue;
        if ( g->gl_pathc + 2 > cap ) { cap *= 2; char ** nv = realloc( g->gl_pathv, cap * sizeof( char * ) ); if ( !nv ) break; g->gl_pathv = nv; }
        size_t l = strlen( sl ? pattern : "" );
        char * full = malloc( ( sl ? ( size_t ) ( sl - pattern ) + 1 : 0 ) + strlen( e->d_name ) + 1 );
        if ( !full ) break;
        if ( sl ) { memcpy( full, pattern, ( size_t ) ( sl - pattern ) + 1 ); strcpy( full + ( sl - pattern ) + 1, e->d_name ); }
        else strcpy( full, e->d_name );
        ( void ) l;
        g->gl_pathv[ g->gl_pathc++ ] = full; g->gl_pathv[ g->gl_pathc ] = NULL;
    }
    closedir( d );
    if ( !( flags & GLOB_NOSORT ) ) qsort( g->gl_pathv, g->gl_pathc, sizeof( char * ), cmp );
    return g->gl_pathc ? 0 : GLOB_NOMATCH;
}
void globfree( glob_t * g ) {
    for ( size_t i = 0; i < g->gl_pathc; i++ ) free( g->gl_pathv[ i ] );
    free( g->gl_pathv ); g->gl_pathv = NULL; g->gl_pathc = 0;
}

/* diagnostico: calloc que falla (se enlaza con -Wl,--wrap=calloc) */
#include <stdio.h>
void * __real_calloc( size_t n, size_t s );
void * __wrap_calloc( size_t n, size_t s ) {
    void * p = __real_calloc( n, s );
    if ( !p ) fprintf( stderr, "calloc(%u, %u) = NULL (desde %p)\n", ( unsigned ) n, ( unsigned ) s, __builtin_return_address( 0 ) );
    return p;
}

/* printf/puts no llegan al log (stdout redirigido no escribe en Vita3K): todo a stderr (-Wl,--wrap=printf,...) */
#include <stdarg.h>
int __wrap_printf( const char * f, ... ) { va_list a; va_start( a, f ); int r = vfprintf( stderr, f, a ); va_end( a ); return r; }
int __wrap_vprintf( const char * f, va_list a ) { return vfprintf( stderr, f, a ); }
int __wrap_puts( const char * s ) { return fprintf( stderr, "%s\n", s ); }
int __wrap_putchar( int c ) { return fputc( c, stderr ); }
