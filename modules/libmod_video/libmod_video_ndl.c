#include "libmod_video_ndl.h"

#ifdef __WEBOS__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>

#define NDL_DIRECTMEDIA_API_VERSION 2
#include <NDL_directmedia.h>
#include <SDL.h>
#include <GLES2/gl2.h>

static int g_avail = -1, g_open = 0, g_hooked = 0;
#define NLOG(...) do { if ( getenv( "BGD_NDLLOG" ) ) { fprintf( stderr, "NDL[%u ms]: ", SDL_GetTicks() ); fprintf( stderr, __VA_ARGS__ ); fputc( '\n', stderr ); fflush( stderr ); } } while ( 0 )

static void ndl_released( const char * type ) { ( void ) type; }
static void ndl_loaded( int a, long long b, const char * c ) { ( void ) a; ( void ) b; ( void ) c; }

void ndl_close( void );
static void ndl_on_signal( int sig ) { ( void ) sig; ndl_close(); _exit( 0 ); }

int ndl_available( void ) {
    if ( g_avail < 0 ) { NLOG( "DL_Initialize..." ); g_avail = NDL_DirectMedia_DL_Initialize() ? 1 : 0; NLOG( "DL_Initialize -> %d", g_avail ); }
    return g_avail;
}

extern void webos_starfish_set_pts( long long ns );
extern long webos_starfish_pause( int pause );

int ndl_open( int codec, int w, int h, int64_t pts_ns ) {
    if ( g_open || !ndl_available() ) return -1;
    /* the id of the running app (BGD_WEBOS_APPID in bgd.env overrides it) */
    char cwd[ 512 ], * id = getenv( "BGD_WEBOS_APPID" );
    if ( !id || !*id ) {                                /* bgdi runs in the app's folder, named after the app id */
        id = "com.rufidj.bgd2";
        if ( getcwd( cwd, sizeof( cwd ) ) && strrchr( cwd, '/' ) && strchr( strrchr( cwd, '/' ), '.' ) ) id = strrchr( cwd, '/' ) + 1;
    }
    { GLint ab = -1, rb = -1; int sa = -1; glGetIntegerv( GL_ALPHA_BITS, &ab ); glGetIntegerv( GL_RED_BITS, &rb ); SDL_GL_GetAttribute( SDL_GL_ALPHA_SIZE, &sa );
      NLOG( "framebuffer: alpha bits %d (SDL attr %d), red bits %d", ab, sa, rb ); }
    webos_starfish_set_pts( ( long long ) pts_ns );
    NLOG( "Init(%s)...", id );
    if ( NDL_DirectMediaInit( id, ndl_released ) != 0 ) { fprintf( stderr, "libmod_video: NDL init: %s\n", NDL_DirectMediaGetError() ); return -2; }
    NDL_DIRECTMEDIA_DATA_INFO_T info;
    memset( &info, 0, sizeof( info ) );
    info.video.width = w; info.video.height = h;
    info.video.type = codec == NDL_CODEC_HEVC ? NDL_VIDEO_TYPE_H265 : codec == NDL_CODEC_VP9 ? NDL_VIDEO_TYPE_VP9
                    : codec == NDL_CODEC_AV1 ? NDL_VIDEO_TYPE_AV1 : NDL_VIDEO_TYPE_H264;
    NLOG( "Load %dx%d type %d...", w, h, ( int ) info.video.type );
    if ( NDL_DirectMediaLoad( &info, ndl_loaded ) != 0 ) {
        fprintf( stderr, "libmod_video: NDL load: %s\n", NDL_DirectMediaGetError() );
        NDL_DirectMediaQuit();
        return -3;
    }
    NLOG( "SetAppState..." );
    NDL_DirectMediaSetAppState( NDL_DIRECTMEDIA_APP_STATE_FOREGROUND );   /* without it the TV takes the pictures and shows nothing */
    {   /* the TV stretches the picture to the area: fit it keeping the proportion, centred on the 1920x1080 screen */
        int aw = 1920, ah = 1080;
        if ( w > 0 && h > 0 ) { if ( ( long ) 1920 * h > ( long ) 1080 * w ) aw = ( int ) ( ( long ) 1080 * w / h ); else ah = ( int ) ( ( long ) 1920 * h / w ); }
        NDL_DirectVideoSetArea( ( 1920 - aw ) / 2, ( 1080 - ah ) / 2, aw, ah );
    }
    g_open = 1;
    if ( !g_hooked ) {
        /* the TV keeps the decoder reserved for a process that dies without releasing it (the next Load then waits ~20 s for it): release it
           when the app is closed (SIGTERM from the system / Back) and when the program ends */
        struct sigaction sa;
        memset( &sa, 0, sizeof( sa ) );
        sa.sa_handler = ndl_on_signal;
        sigaction( SIGTERM, &sa, NULL ); sigaction( SIGHUP, &sa, NULL ); sigaction( SIGINT, &sa, NULL );
        atexit( ndl_close );
        g_hooked = 1;
    }
    NLOG( "open ok" );
    return 0;
}

void ndl_close( void ) {
    if ( !g_open ) return;
    NDL_DirectVideoFlushRenderBuffer();
    NDL_DirectMediaUnload();
    NDL_DirectMediaQuit();
    g_open = 0;
}

int ndl_submit( const uint8_t * au, size_t size, int64_t pts_us ) {
    if ( !g_open ) return -1;
    int r = NDL_DirectVideoPlay( ( void * ) au, ( unsigned int ) size, pts_us );
    { static int n = 0; if ( ++n <= 3 || r != 0 ) NLOG( "Play #%d size %u pts %lld -> %d", n, ( unsigned ) size, ( long long ) pts_us, r ); }
    if ( getenv( "BGD_NDLLOG" ) ) {                     /* how evenly the units are handed over: gap between consecutive submissions (ms) */
        static Uint32 last = 0; static int cnt = 0, big = 0; static double sum = 0; static Uint32 mx = 0;
        Uint32 now = SDL_GetTicks();
        if ( last ) { Uint32 d = now - last; sum += d; cnt++; if ( d > mx ) mx = d; if ( d > 60 ) big++; }
        last = now;
        if ( cnt >= 120 ) { NLOG( "entrega: %d unidades, media %.1f ms, maximo %u ms, %d huecos >60 ms", cnt, sum / cnt, ( unsigned ) mx, big ); cnt = big = 0; sum = 0; mx = 0; }
    }
    return r;
}

void ndl_flush( void ) { if ( g_open ) NDL_DirectVideoFlushRenderBuffer(); }

void ndl_pause( int paused ) { if ( g_open ) { long r = webos_starfish_pause( paused ); NLOG( "%s -> %ld", paused ? "Pause" : "Play", r ); } }

#else

int  ndl_available( void ) { return 0; }
int  ndl_open( int codec, int w, int h, int64_t pts_ns ) { ( void ) codec; ( void ) w; ( void ) h; ( void ) pts_ns; return -1; }
void ndl_pause( int paused ) { ( void ) paused; }
void ndl_close( void ) {}
int  ndl_submit( const uint8_t * au, size_t size, int64_t pts_us ) { ( void ) au; ( void ) size; ( void ) pts_us; return -1; }
void ndl_flush( void ) {}

#endif
