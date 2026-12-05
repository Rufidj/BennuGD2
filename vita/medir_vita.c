/* Medicion en la consola (solo actua si existe ux0:data/bennugd2/medir): cada 10 s escribe en el log, por fotograma,
   cuanto tiempo ha ejecutado el hilo principal, cuanto han dormido, y las llamadas a la grafica con su tiempo.
   En los turnos pares ademas espera a la grafica (glFinish) antes de presentar, para ver lo que le queda por dibujar. */
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/gxm.h>
#include <vitaGL.h>
#include <stdio.h>
#include <string.h>

enum { M_DRAWA, M_DRAWE, M_CLEAR, M_FBO, M_FINISH, M_READ, M_TEXIMG, M_TEXSUB, M_BUFDATA, M_BUFSUB, M_ESCENA, M_FINFIN, M_ESPERA, M_COLA,
       M_DORMIR, M_ANIM, M_POSE, M_BLEND, M_CLIMA, M_SOMBRA, M_NUM };
static const char * nom[ M_NUM ] = { "drawArrays", "drawElements", "clear", "bindFbo", "glFinish", "readPixels", "texImage", "texSub", "bufData", "bufSub",
    "escenas", "gxmFinish", "esperaNotif", "colaPantalla", "SDL_Delay", "animar", "poseApply", "animarMezcla", "clima", "pasadaSombra" };
static uint64_t us[ M_NUM ]; static unsigned long long veces[ M_NUM ], elementos;
static int activo = -1, espera = 0, con_gpu = 0;
extern SceGxmContext * gxm_context;      /* el de vitaGL */
#define AHORA sceKernelGetProcessTimeWide()
#define MIDE( id, llamada ) do { uint64_t t_ = AHORA; llamada; us[ id ] += AHORA - t_; veces[ id ]++; } while ( 0 )
#define W( id, ret, f, params, args ) ret __real_##f params; ret __wrap_##f params { uint64_t t_ = AHORA; ret r_ = __real_##f args; us[ id ] += AHORA - t_; veces[ id ]++; return r_; }
#define V( id, f, params, args ) void __real_##f params; void __wrap_##f params { MIDE( id, __real_##f args ); }

void __real_glDrawArrays( GLenum m, GLint a, GLsizei n );
void __wrap_glDrawArrays( GLenum m, GLint a, GLsizei n ) { elementos += n; MIDE( M_DRAWA, __real_glDrawArrays( m, a, n ) ); }
void __real_glDrawElements( GLenum m, GLsizei n, GLenum t, const void * p );
void __wrap_glDrawElements( GLenum m, GLsizei n, GLenum t, const void * p ) { elementos += n; MIDE( M_DRAWE, __real_glDrawElements( m, n, t, p ) ); }
V( M_CLEAR, glClear, ( GLbitfield a ), ( a ) )
V( M_FBO, glBindFramebuffer, ( GLenum a, GLuint b ), ( a, b ) )
V( M_FINISH, glFinish, ( void ), () )
V( M_READ, glReadPixels, ( GLint a, GLint b, GLsizei c, GLsizei d, GLenum e, GLenum f, void * g ), ( a, b, c, d, e, f, g ) )
V( M_TEXIMG, glTexImage2D, ( GLenum a, GLint b, GLint c, GLsizei d, GLsizei e, GLint f, GLenum g, GLenum h, const void * i ), ( a, b, c, d, e, f, g, h, i ) )
V( M_TEXSUB, glTexSubImage2D, ( GLenum a, GLint b, GLint c, GLint d, GLsizei e, GLsizei f, GLenum g, GLenum h, const void * i ), ( a, b, c, d, e, f, g, h, i ) )
V( M_BUFDATA, glBufferData, ( GLenum a, GLsizei b, const void * c, GLenum d ), ( a, b, c, d ) )
V( M_BUFSUB, glBufferSubData, ( GLenum a, GLintptr b, GLsizeiptr c, const void * d ), ( a, b, c, d ) )
W( M_ESCENA, int, sceGxmBeginScene, ( SceGxmContext * a, unsigned int b, const SceGxmRenderTarget * c, const SceGxmValidRegion * d, SceGxmSyncObject * e, SceGxmSyncObject * f,
    const SceGxmColorSurface * g, const SceGxmDepthStencilSurface * h ), ( a, b, c, d, e, f, g, h ) )
V( M_FINFIN, sceGxmFinish, ( SceGxmContext * a ), ( a ) )
W( M_ESPERA, int, sceGxmNotificationWait, ( const SceGxmNotification * a ), ( a ) )
W( M_COLA, int, sceGxmDisplayQueueAddEntry, ( SceGxmSyncObject * a, SceGxmSyncObject * b, const void * c ), ( a, b, c ) )
V( M_DORMIR, SDL_Delay, ( unsigned int a ), ( a ) )
V( M_ANIM, g3d_model_animate, ( void * a, int b, float c, int d ), ( a, b, c, d ) )
V( M_POSE, g3d_model_pose_apply, ( void * a ), ( a ) )
V( M_BLEND, g3d_model_animate_blend, ( void * a, int b, float c, int d, float e, float f, int g ), ( a, b, c, d, e, f, g ) )
V( M_CLIMA, g3d_weather_frame, ( void * a ), ( a ) )
V( M_SOMBRA, g3d_renderer_shadow_pass, ( void ), () )

/* funciones del sistema llamadas desde el script (core/bgdrtm/interpreter.c, solo mientras se mide) */
#define NSYS 512
static struct { const char * n; uint64_t us; unsigned veces; } sys_[ NSYS ];
static uint64_t foto_us = 0, foto_max = 0; static const char * foto_peor = "";
uint64_t medir_sys_antes( void ) { return activo > 0 ? AHORA : 0; }
void medir_sys_despues( const char * n, uint64_t t ) {
    { uint64_t d_ = AHORA - t; foto_us += d_; if ( d_ > foto_max ) { foto_max = d_; foto_peor = n; } }
    unsigned h = ( ( unsigned ) n >> 2 ) & ( NSYS - 1 );
    for ( int k = 0; k < NSYS; k++, h = ( h + 1 ) & ( NSYS - 1 ) )
        if ( !sys_[ h ].n || sys_[ h ].n == n ) { sys_[ h ].n = n; sys_[ h ].us += AHORA - t; sys_[ h ].veces++; return; }
}
static void sys_informe( unsigned fotos ) {
    uint64_t total = 0; for ( int i = 0; i < NSYS; i++ ) total += sys_[ i ].us;
    printf( "SCRIPT funciones=%.1fms/fotograma:", total / 1000.0 / fotos );
    for ( int k = 0; k < 14; k++ ) {
        int m = -1; for ( int i = 0; i < NSYS; i++ ) if ( sys_[ i ].us && ( m < 0 || sys_[ i ].us > sys_[ m ].us ) ) m = i;
        if ( m < 0 ) break;
        printf( " %s=%.1f/%.0f", sys_[ m ].n, sys_[ m ].us / 1000.0 / fotos, ( double ) sys_[ m ].veces / fotos ); sys_[ m ].us = 0;
    }
    printf( "\n" ); memset( sys_, 0, sizeof sys_ );
}

/* se llama al presentar: antes (para esperar a la grafica) y despues (para contar) */
double medir_antes_de_presentar( void ) {
    if ( activo < 0 ) {
        FILE * f = fopen( "ux0:data/bennugd2/medir", "r" ); activo = f != NULL; if ( f ) fclose( f );
        f = fopen( "ux0:data/bennugd2/medirgpu", "r" ); con_gpu = f != NULL; if ( f ) fclose( f );     /* esperar a la grafica frena */
    }
    if ( !activo || !espera ) return 0;
    uint64_t t = AHORA; __real_sceGxmFinish( gxm_context ); return ( AHORA - t ) / 1000.0;
}
void medir_tras_presentar( double gpu_ms, double swap_ms ) {
    static uint64_t t0 = 0, cpu0 = 0; static unsigned n = 0; static double gpu = 0, swp = 0;
    if ( activo <= 0 ) return;
    SceKernelThreadInfo ti; memset( &ti, 0, sizeof ti ); ti.size = sizeof ti; sceKernelGetThreadInfo( sceKernelGetThreadId(), &ti );
    if ( !t0 ) { t0 = AHORA; cpu0 = ti.runClocks; return; }
    n++; gpu += gpu_ms; swp += swap_ms;
    {   static uint64_t ant = 0; static double peor = 0; static unsigned largos = 0; static double media = 100.0;
        uint64_t ya = AHORA; if ( ant ) { double d = ( ya - ant ) / 1000.0; if ( d > peor ) peor = d; if ( d > media * 1.35 ) { largos++; if ( n > 3 ) printf( "LARGO ms=%.0f (normal %.0f) funciones=%.0f la_mas_lenta=%s %.0f\n", d, media, foto_us / 1000.0, foto_peor, foto_max / 1000.0 ); } media += ( d - media ) * 0.05; } ant = ya; foto_us = foto_max = 0; foto_peor = "";
        if ( ya - t0 >= 10000000ULL && n >= 3 ) { printf( "TIRONES peor=%.0fms fotogramas_largos=%u de %u\n", peor, largos, n ); sys_informe( n ); peor = 0; largos = 0; }
    }
    if ( AHORA - t0 < 10000000ULL || n < 3 ) return;
    printf( "MEDIR esperando_gpu=%d fotogramas=%u total=%.1f cpu_hilo_principal=%.1f presentar=%.1f resto_gpu=%.1f vertices=%llu |", espera, n,
            ( AHORA - t0 ) / 1000.0 / n, ( ti.runClocks - cpu0 ) / 1000.0 / n, swp / n, gpu / n, elementos / n );
    for ( int i = 0; i < M_NUM; i++ ) if ( veces[ i ] ) printf( " %s=%.1fms/%.1f", nom[ i ], us[ i ] / 1000.0 / n, ( double ) veces[ i ] / n );
    printf( "\n" );
    memset( us, 0, sizeof us ); memset( veces, 0, sizeof veces ); elementos = 0; n = 0; gpu = swp = 0; espera = con_gpu && !espera; t0 = AHORA;
    sceKernelGetThreadInfo( sceKernelGetThreadId(), &ti ); cpu0 = ti.runClocks;
}
