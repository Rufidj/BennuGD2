/*
 * vita_main.c - arranque de bgdi en PS Vita.
 *   Prepara la consola (relojes, red, vitaGL) y llama al main() de core/bgdi/main.c (compilado como bgdi_main) con
 *   argumentos fijos: el juego es app0:/main.dcb. La salida y los errores van a ux0:data/bennugd2/log.txt.
 */
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/clib.h>
#include <psp2/sysmodule.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/power.h>
#include <psp2/io/stat.h>
#include <vitaGL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <psp2/kernel/sysmem.h>

static void memoria( const char * donde ) {
    SceKernelFreeMemorySizeInfo f; f.size = sizeof( f );
    sceKernelGetFreeMemorySize( &f );
    void * a = malloc( 1024 * 1024 ), * b = malloc( 64 * 1024 * 1024 );
    fprintf( stderr, "memoria (%s): libre user=%d MB cdram=%d MB phycont=%d MB | malloc 1MB=%s 64MB=%s\n", donde,
            f.size_user >> 20, f.size_cdram >> 20, f.size_phycont >> 20, a ? "si" : "NO", b ? "si" : "NO" );
    free( a ); free( b );
}

/* cada 3 s: lo usado del heap (malloc) y lo libre de vitaGL (texturas y buffers) */
#include <malloc.h>
#include <pthread.h>
static void * informe_memoria( void * x ) {
    ( void ) x;
    { FILE * f = fopen( "ux0:data/bennugd2/medir", "r" ); if ( !f ) return NULL; fclose( f ); }
    for ( ;; ) {
        sceKernelDelayThread( 3 * 1000 * 1000 );
        struct mallinfo mi = mallinfo();
        fprintf( stderr, "MEMORIA heap usado=%d MB (de %d) | vitaGL libre: total=%d MB ram=%d cdram=%d phycont=%d\n",
                 ( int ) ( mi.uordblks >> 20 ), ( int ) ( mi.arena >> 20 ), ( int ) ( vglMemFree( VGL_MEM_ALL ) >> 20 ),
                 ( int ) ( vglMemFree( VGL_MEM_RAM ) >> 20 ), ( int ) ( vglMemFree( VGL_MEM_VRAM ) >> 20 ),
                 ( int ) ( vglMemFree( VGL_MEM_SLOW ) >> 20 ) );
    }
    return NULL;
}

/* memoria: la del programa (malloc) y la pila del hilo principal; lo que sobra de la RAM se lo queda vitaGL */
int _newlib_heap_size_user = 250 * 1024 * 1024;     /* lo que sobra es de vitaGL: texturas y mallas */
unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024;

int bgdi_main( int argc, char * argv[] );

/* pruebas: con CAPTURA=n en args.txt, cada n segundos el juego vuelca su imagen a ux0:data/bennugd2/capNN.raw (RGBA al tamano de la pantalla,
   de abajo arriba). Asi no hay que capturar la pantalla del PC donde corre el emulador. */
#include <psp2/kernel/threadmgr.h>

static int pantalla_w = 960, pantalla_h = 544;
void __real_vglSwapBuffers( GLboolean sync );
double medir_antes_de_presentar( void );
void medir_tras_presentar( double gpu_ms, double swap_ms );

/* contadores de CPU por fotograma (cada 120, una linea "VITAPERF" en el log): presentar, fisica del personaje y rayos */
static uint64_t us[ 4 ]; static unsigned veces[ 4 ];
void __real_g3d_char_update( int id, float dt );
void __wrap_g3d_char_update( int id, float dt ) { uint64_t t = sceKernelGetProcessTimeWide(); __real_g3d_char_update( id, dt ); us[ 1 ] += sceKernelGetProcessTimeWide() - t; veces[ 1 ]++; }
static void cuenta_fotograma( uint64_t t_swap ) {
    static unsigned n = 0; static uint64_t t0 = 0;
    us[ 0 ] += t_swap;
    if ( !t0 ) { t0 = sceKernelGetProcessTimeWide(); return; }
    if ( ++n < 120 ) return;
    uint64_t t = sceKernelGetProcessTimeWide();
    printf( "VITAPERF por fotograma ms: total=%.2f presentar(swap)=%.2f fisica_personajes=%.2f (%u llamadas)\n",
            ( t - t0 ) / 120000.0, us[ 0 ] / 120000.0, us[ 1 ] / 120000.0, veces[ 1 ] / 120 );
    memset( us, 0, sizeof us ); memset( veces, 0, sizeof veces ); t0 = t; n = 0;
}
void __wrap_vglSwapBuffers( GLboolean sync ) {
    static int cada = -1, n = 0; static uint64_t prox = 0;
    if ( cada < 0 ) { const char * e = getenv( "CAPTURA" ); cada = e ? atoi( e ) : 0; prox = sceKernelGetProcessTimeWide() + cada * 1000000ULL; }
    if ( cada > 0 && n < 20 && sceKernelGetProcessTimeWide() >= prox ) {
        size_t tam = ( size_t ) pantalla_w * pantalla_h * 4;
        unsigned char * p = malloc( tam );
        if ( p ) {
            char nom[ 64 ]; snprintf( nom, sizeof nom, "ux0:data/bennugd2/cap%02d.raw", n++ );
            glReadPixels( 0, 0, pantalla_w, pantalla_h, GL_RGBA, GL_UNSIGNED_BYTE, p );
            FILE * f = fopen( nom, "wb" ); if ( f ) { fwrite( p, 1, tam, f ); fclose( f ); }
            free( p );
        }
        prox += cada * 1000000ULL;
    }
    double gpu = medir_antes_de_presentar();
    uint64_t t = sceKernelGetProcessTimeWide();
    __real_vglSwapBuffers( sync );
    t = sceKernelGetProcessTimeWide() - t;
    cuenta_fotograma( t );
    medir_tras_presentar( gpu, t / 1000.0 );
}

static void red_init( void ) {
    static char mem[ 1024 * 1024 ];
    SceNetInitParam p;
    if ( sceSysmoduleLoadModule( SCE_SYSMODULE_NET ) < 0 ) return;
    p.memory = mem; p.size = sizeof( mem ); p.flags = 0;
    sceNetInit( &p );
    sceNetCtlInit();
}

int main( int argc, char * argv[] ) {
    ( void ) argc; ( void ) argv;
    scePowerSetArmClockFrequency( 444 );
    scePowerSetBusClockFrequency( 222 );
    scePowerSetGpuClockFrequency( 222 );
    scePowerSetGpuXbarClockFrequency( 166 );

    sceIoMkdir( "ux0:data/bennugd2", 0777 );
    /* printf no llega a un fichero abierto con freopen(stdout) (probado en Vita3K): todo (salida y errores) va a log.txt por stderr */
    freopen( "ux0:data/bennugd2/log.txt", "w", stderr );
    setvbuf( stderr, NULL, _IONBF, 0 );
    stdout = stderr;
    { void log_asincrono_iniciar( void ); log_asincrono_iniciar(); }
    printf( "bgdi vita: arranque\n" ); fprintf( stderr, "bgdi vita: arranque (stderr)\n" );

    memoria( "inicio" );
    printf( "RELOJES MHz: procesador=%d grafica=%d bus=%d xbar=%d\n", scePowerGetArmClockFrequency(), scePowerGetGpuClockFrequency(), scePowerGetBusClockFrequency(), scePowerGetGpuXbarClockFrequency() );
    sceIoMkdir( "ux0:data/shader_cache", 0777 );    /* vitaGL guarda aqui los shaders ya compilados (por TITLE_ID) */
    red_init();

    /* vitaGL: pantalla de 960x544 a 32 bits; deja 16 MB de RAM sin tocar para el sistema */
    /* sin antialias: con MSAA x4 la GPU no llega (medido en consola). ux0:data/bennugd2/conmsaa lo activa (para comparar) */
    FILE * sm = fopen( "ux0:data/bennugd2/conmsaa", "r" ); if ( sm ) fclose( sm );
    /* ux0:data/bennugd2/res720 (lo puede crear el juego): pantalla de 720x408, que la consola amplia. Casi la mitad de pixeles. */
    FILE * rl = fopen( "ux0:data/bennugd2/res720", "r" ); if ( rl ) { fclose( rl ); pantalla_w = 720; pantalla_h = 408; setenv( "VITA_PANTALLA", "7200408", 1 ); }
    printf( "PANTALLA %dx%d\n", pantalla_w, pantalla_h );
    vglInitExtended( 0, pantalla_w, pantalla_h, 16 * 1024 * 1024, sm ? SCE_GXM_MULTISAMPLE_4X : SCE_GXM_MULTISAMPLE_NONE );
    memoria( "tras vitaGL" );
    vglSetupRuntimeShaderCompiler( SHARK_OPT_UNSAFE, SHARK_ENABLE, SHARK_ENABLE, SHARK_ENABLE );

    { pthread_t h; pthread_create( &h, NULL, informe_memoria, NULL ); }
    chdir( "app0:" );
    /* argumentos: ux0:data/bennugd2/args.txt (pruebas) o app0:args.txt; palabras separadas por espacios.
       Las que van delante con forma NOMBRE=valor son variables de entorno. */
    static char * av[ 32 ] = { "/bgdi", "main.dcb", NULL };
    int ac = 2;
    {
        static char linea[ 1024 ];
        FILE * f = fopen( "ux0:data/bennugd2/args.txt", "r" );
        if ( !f ) f = fopen( "app0:args.txt", "r" );
        if ( f ) {
            size_t n = fread( linea, 1, sizeof linea - 1, f ); linea[ n ] = 0; fclose( f );
            char * tok = strtok( linea, " \t\r\n" ); int entorno = 1;
            while ( tok && ac < 31 ) {
                char * igual = strchr( tok, '=' );
                if ( entorno && igual ) { *igual = 0; setenv( tok, igual + 1, 1 ); printf( "bgdi vita: entorno %s=%s\n", tok, igual + 1 ); }
                else { entorno = 0; av[ ac++ ] = tok; printf( "bgdi vita: argumento %s\n", tok ); }
                tok = strtok( NULL, " \t\r\n" );
            }
            av[ ac ] = NULL;
        }
    }
    int r = bgdi_main( ac, av );
    printf( "bgdi vita: fin (%d)\n", r );
    sceKernelExitProcess( 0 );
    return r;
}
