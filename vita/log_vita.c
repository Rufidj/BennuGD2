/* El log (stderr) se escribe en la tarjeta desde otro hilo. Escribirlo desde el hilo del juego, linea a linea, paraba la
   imagen: cada escritura en la tarjeta son varios ms y un informe son decenas. Aqui el hilo del juego solo copia a un
   buffer; cada 250 ms otro hilo lo vuelca. Si el juego revienta se pierde como mucho lo del ultimo cuarto de segundo
   (con ux0:data/bennugd2/logdirecto se escribe al momento, como antes). */
#include <psp2/kernel/threadmgr.h>
#include <sys/reent.h>
#include <sys/types.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_ssize_t __real__write_r( struct _reent * r, int fd, const void * b, size_t n );

#define TAM ( 64 * 1024 )
static char bufs[ 2 ][ TAM ]; static int cual = 0; static size_t usado = 0; static unsigned perdidos = 0;
static int fd_log = -1;
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER, escribiendo = PTHREAD_MUTEX_INITIALIZER;

_ssize_t __wrap__write_r( struct _reent * r, int fd, const void * b, size_t n ) {
    if ( fd != fd_log || fd_log < 0 ) { _ssize_t x = __real__write_r( r, fd, b, n ); return x; }
    pthread_mutex_lock( &m );
    if ( usado + n <= TAM ) { memcpy( bufs[ cual ] + usado, b, n ); usado += n; }
    else perdidos += n;
    pthread_mutex_unlock( &m );
    return ( _ssize_t ) n;
}

static void volcar( void ) {
    pthread_mutex_lock( &escribiendo );
    pthread_mutex_lock( &m );
    char * b = bufs[ cual ]; size_t n = usado; cual ^= 1; usado = 0;
    pthread_mutex_unlock( &m );
    if ( n ) __real__write_r( _REENT, fd_log, b, n );
    pthread_mutex_unlock( &escribiendo );
}

static void * hilo( void * x ) {
    ( void ) x;
    for ( ;; ) { sceKernelDelayThread( 250 * 1000 ); volcar(); }
    return NULL;
}

void log_asincrono_iniciar( void ) {
    FILE * f = fopen( "ux0:data/bennugd2/logdirecto", "r" );
    if ( f ) { fclose( f ); return; }
    pthread_t h;
    if ( pthread_create( &h, NULL, hilo, NULL ) ) return;
    fd_log = fileno( stderr );
    atexit( volcar );
}
