#define _GNU_SOURCE   /* RTLD_NEXT (dlfcn.h) */
/*
 * LG webOS: la tele trae SDL2 2.0.10 y SDL2_mixer 2.0.0, mas viejas que las del SDK con el que se compila
 * (2.30 / 2.8). Las funciones nuevas que el motor referencia y la tele no tiene se definen aqui, dentro de
 * bgdi, sobre las antiguas (o como no-op), y asi el enlazador dinamico no las busca en las librerias de la tele.
 */
#ifdef __WEBOS__

#include <string.h>
#include <strings.h>
#include <SDL.h>
#include <SDL_mixer.h>

int Mix_PlayChannel(int channel, Mix_Chunk *chunk, int loops) { return Mix_PlayChannelTimed(channel, chunk, loops, -1); }
int Mix_FadeInChannel(int channel, Mix_Chunk *chunk, int loops, int ms) { return Mix_FadeInChannelTimed(channel, chunk, loops, ms, -1); }
int Mix_GetMusicVolume(Mix_Music *music) { (void)music; return Mix_VolumeMusic(-1); }
int Mix_MasterVolume(int volume) { (void)volume; return MIX_MAX_VOLUME; }

SDL_bool Mix_HasMusicDecoder(const char *name) {
    int i, n = Mix_GetNumMusicDecoders();
    for (i = 0; i < n; i++) if (!strcasecmp(name, Mix_GetMusicDecoder(i))) return SDL_TRUE;
    return SDL_FALSE;
}

const char *Mix_GetMusicTitle(const Mix_Music *music) { (void)music; return ""; }
const char *Mix_GetMusicTitleTag(const Mix_Music *music) { (void)music; return ""; }
const char *Mix_GetMusicArtistTag(const Mix_Music *music) { (void)music; return ""; }
const char *Mix_GetMusicAlbumTag(const Mix_Music *music) { (void)music; return ""; }
const char *Mix_GetMusicCopyrightTag(const Mix_Music *music) { (void)music; return ""; }
double Mix_GetMusicPosition(Mix_Music *music) { (void)music; return -1.0; }
double Mix_MusicDuration(Mix_Music *music) { (void)music; return -1.0; }
double Mix_GetMusicLoopStartTime(Mix_Music *music) { (void)music; return -1.0; }
double Mix_GetMusicLoopEndTime(Mix_Music *music) { (void)music; return -1.0; }
double Mix_GetMusicLoopLengthTime(Mix_Music *music) { (void)music; return -1.0; }

SDL_Locale *SDL_GetPreferredLocales(void) { return NULL; }

SDL_bool SDL_JoystickHasLED(SDL_Joystick *joystick) { (void)joystick; return SDL_FALSE; }
SDL_bool SDL_JoystickHasRumble(SDL_Joystick *joystick) { (void)joystick; return SDL_FALSE; }
SDL_bool SDL_JoystickHasRumbleTriggers(SDL_Joystick *joystick) { (void)joystick; return SDL_FALSE; }
int SDL_JoystickRumbleTriggers(SDL_Joystick *joystick, Uint16 left_rumble, Uint16 right_rumble, Uint32 duration_ms) { (void)joystick; (void)left_rumble; (void)right_rumble; (void)duration_ms; return -1; }
int SDL_JoystickSetLED(SDL_Joystick *joystick, Uint8 red, Uint8 green, Uint8 blue) { (void)joystick; (void)red; (void)green; (void)blue; return -1; }

#endif

#ifdef __WEBOS__
/* Diagnostico de cuelgues en la tele (no hay depurador): con BGD_CRASHLOG=1 un SIGBUS/SIGSEGV imprime PC, LR y la direccion del fallo */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <ucontext.h>
#include <unistd.h>
#include <execinfo.h>

static void webos_crash(int sig, siginfo_t *si, void *ctx) {
    ucontext_t *uc = (ucontext_t *)ctx;
    fprintf(stderr, "CRASH sig=%d addr=%p pc=0x%lx lr=0x%lx sp=0x%lx r0=0x%lx r1=0x%lx r2=0x%lx\n", sig, si->si_addr,
            (unsigned long)uc->uc_mcontext.arm_pc, (unsigned long)uc->uc_mcontext.arm_lr, (unsigned long)uc->uc_mcontext.arm_sp,
            (unsigned long)uc->uc_mcontext.arm_r0, (unsigned long)uc->uc_mcontext.arm_r1, (unsigned long)uc->uc_mcontext.arm_r2);
    fflush(stderr);
    _exit(128 + sig);
}

static void webos_term(int sig) { fprintf(stderr, "KEYLOG senal %d recibida (el sistema cierra la app)\n", sig); fflush(stderr); _exit(0); }

static void webos_atexit(void) {
    void * bt[24];
    int n = backtrace( bt, 24 );
    fprintf( stderr, "EXIT llamado; pila:\n" );
    backtrace_symbols_fd( bt, n, 2 );
    fflush( stderr );
}

__attribute__((constructor)) static void webos_crash_init(void) {
    struct sigaction sa;
    if (!getenv("BGD_CRASHLOG")) return;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = webos_crash;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGSEGV, &sa, NULL);
    { struct sigaction st; memset(&st, 0, sizeof(st)); st.sa_handler = webos_term; sigaction(SIGTERM, &st, NULL); sigaction(SIGHUP, &st, NULL); }
    atexit(webos_atexit);
}
#endif

#ifdef __WEBOS__
/*
 * LG webOS: the TV's DirectMedia ES player asks its media pipeline for "lowDelayMode": the video decoder then sends the pictures out in the order it
 * decodes them, so a stream with B pictures (almost every real video) is shown in the wrong order (small jumps). The request travels as a JSON text
 * through StarfishMediaAPIs::Load, which libNDL_directmedia_impl imports from the system: this executable defines the same symbol (it is exported
 * with a dynamic list, see webos_dynlist.txt, and so found first), turns the low-delay flags off in the text and calls the real function.
 * BGD_NDL_LOWDELAY=1 leaves the request as it is.
 */
#include <dlfcn.h>

long webos_starfish_load( void * self, const char * payload, void ( * cb )( int, long long, const char * ) )
    __asm__( "_ZN17StarfishMediaAPIs4LoadEPKcPFvixS1_E" );

/* the pipeline object of the running NDL player (the 'this' of the Load call) and the picture time it starts at, in ns */
static void * g_starfish_self = NULL;
static long long g_pts_to_decode_ns = 0;
void webos_starfish_set_pts( long long ns ) { g_pts_to_decode_ns = ns; }

typedef long ( * starfish_load_fn )( void *, const char *, void ( * )( int, long long, const char * ) );

/* copy of the request with "<key>": true turned into "<key>": false (any spacing) for the low-delay flags; NULL if it did not change or is too big */
static char * webos_unlowdelay( const char * payload ) {
    static const char * keys[] = { "lowDelayMode", "isGameMode" };
    char * t = ( char * ) malloc( strlen( payload ) + 16 );
    int changed = 0;
    if ( !t ) return NULL;
    strcpy( t, payload );
    for ( int k = 0; k < 2; k++ ) {
        char pat[ 64 ]; char * p = t;
        snprintf( pat, sizeof( pat ), "\"%s\"", keys[ k ] );
        while ( ( p = strstr( p, pat ) ) != NULL ) {
            char * q = p + strlen( pat );
            while ( *q == ' ' || *q == ':' ) q++;
            if ( !strncmp( q, "true", 4 ) ) { memmove( q + 5, q + 4, strlen( q + 4 ) + 1 ); memcpy( q, "false", 5 ); changed++; q += 5; }
            p = q;
        }
    }
    if ( !changed ) { free( t ); return NULL; }
    return t;
}

long webos_starfish_load( void * self, const char * payload, void ( * cb )( int, long long, const char * ) ) {
    static starfish_load_fn real = NULL;
    char * mod = NULL;
    long r;
    if ( !real ) real = ( starfish_load_fn ) dlsym( RTLD_NEXT, "_ZN17StarfishMediaAPIs4LoadEPKcPFvixS1_E" );
    if ( !real ) { fprintf( stderr, "NDL: StarfishMediaAPIs::Load real no encontrada\n" ); return -1; }
    if ( getenv( "BGD_NDLLOG" ) ) { fprintf( stderr, "NDL: Load payload: %s\n", payload ? payload : "(null)" ); fflush( stderr ); }
    if ( payload && !getenv( "BGD_NDL_LOWDELAY" ) ) {
        mod = webos_unlowdelay( payload );
        if ( mod ) {
            if ( getenv( "BGD_NDLLOG" ) ) { fprintf( stderr, "NDL: Load payload cambiado: %s\n", mod ); fflush( stderr ); }
            payload = mod;
        }
    }
    /* experiment: BGD_NDL_KODI=1 asks the pipeline the way Kodi does (transport BUFFERSTREAM, no low-delay, no audio: our own mixer plays it), keeping
       the window, the codec and the size of the original request, and starts it with Play() as Kodi does */
    int kodi = 0;
    if ( payload && !getenv( "BGD_NDL_LOWDELAY" ) && !getenv( "BGD_NDL_NOKODI" ) ) {
        char app[ 128 ] = "", win[ 128 ] = "", codec[ 16 ] = "H264";
        int w = 0, h = 0;
        const char * q;
        if ( ( q = strstr( payload, "\"appId\":\"" ) ) ) sscanf( q + 9, "%127[^\"]", app );
        if ( ( q = strstr( payload, "\"windowId\":\"" ) ) ) sscanf( q + 12, "%127[^\"]", win );
        if ( ( q = strstr( payload, "\"video\":\"" ) ) ) sscanf( q + 9, "%15[^\"]", codec );
        if ( ( q = strstr( payload, "\"videoWidth\":" ) ) ) sscanf( q + 13, "%d", &w );
        if ( ( q = strstr( payload, "\"videoHeight\":" ) ) ) sscanf( q + 14, "%d", &h );
        char * t = ( char * ) malloc( 4096 );
        if ( t ) {
            snprintf( t, 4096,
                "{\"args\":[{\"mediaTransportType\":\"BUFFERSTREAM\",\"option\":{\"appId\":\"%s\",\"windowId\":\"%s\",\"needAudio\":false,"
                "\"transmission\":{\"contentsType\":\"LIVE\",\"trickType\":\"client-side\"},\"seekMode\":\"keep-rate\",\"useDroppedFrameEvent\":true,"
                "\"externalStreamingInfo\":{\"contents\":{\"codec\":{\"video\":\"%s\"},\"format\":\"RAW\",\"provider\":\"%s\","
                "\"esInfo\":{\"pauseAtDecodeTime\":true,\"seperatedPTS\":true,\"ptsToDecode\":%lld,\"videoWidth\":%d,\"videoHeight\":%d}},"
                "\"streamQualityInfo\":true,\"streamQualityInfoNonFlushable\":true,\"streamQualityInfoCorruptedFrame\":true,"
                "\"bufferingCtrInfo\":{\"preBufferByte\":0,\"bufferMinLevel\":0,\"bufferMaxLevel\":0,\"qBufferLevelVideo\":0,"
                "\"srcBufferLevelVideo\":{\"minimum\":0,\"maximum\":8388608},\"qBufferLevelAudio\":0,\"srcBufferLevelAudio\":{\"minimum\":0,\"maximum\":2097152}}},"
                "\"adaptiveStreaming\":{\"adaptiveResolution\":true,\"maxWidth\":1920,\"maxHeight\":1080,\"maxFrameRate\":60}}}]}",
                app, win, codec, app, g_pts_to_decode_ns, w, h );
            free( mod ); mod = t; payload = mod; kodi = 1;
            if ( getenv( "BGD_NDLLOG" ) ) { fprintf( stderr, "NDL: Load estilo Kodi: %s\n", mod ); fflush( stderr ); }
        }
    }
    /* experiment: BGD_NDL_TRANSPORT=<type> replaces the transport type of the request (DIRECTMEDIA-ES-PLAYER is the low-delay one) */
    if ( payload && getenv( "BGD_NDL_TRANSPORT" ) ) {
        const char * from = "DIRECTMEDIA-ES-PLAYER", * to = getenv( "BGD_NDL_TRANSPORT" );
        const char * at = strstr( payload, from );
        if ( at ) {
            char * t = ( char * ) malloc( strlen( payload ) + strlen( to ) + 1 );
            if ( t ) {
                size_t head = ( size_t ) ( at - payload );
                memcpy( t, payload, head ); strcpy( t + head, to ); strcat( t, at + strlen( from ) );
                free( mod ); mod = t; payload = mod;
                if ( getenv( "BGD_NDLLOG" ) ) { fprintf( stderr, "NDL: Load transporte cambiado: %s\n", mod ); fflush( stderr ); }
            }
        }
    }
    r = real( self, payload, cb );
    g_starfish_self = self;
    if ( kodi ) {
        typedef long ( * play_fn )( void * );
        play_fn play = ( play_fn ) dlsym( RTLD_NEXT, "_ZN17StarfishMediaAPIs4PlayEv" );
        long pr = play ? play( self ) : -99;
        if ( getenv( "BGD_NDLLOG" ) ) { fprintf( stderr, "NDL: Load -> %ld, Play -> %ld\n", r, pr ); fflush( stderr ); }
    }
    free( mod );
    return r;
}

/* pause / resume the TV's own clock (it runs the pictures by their time stamps, so it must stop while the program is paused) */
long webos_starfish_pause( int pause ) {
    typedef long ( * fn )( void * );
    fn f = ( fn ) dlsym( RTLD_NEXT, pause ? "_ZN17StarfishMediaAPIs5PauseEv" : "_ZN17StarfishMediaAPIs4PlayEv" );
    return ( f && g_starfish_self ) ? f( g_starfish_self ) : -1;
}
#endif
