/*
 *  Chat de voz: captura del microfono (SDL2) -> Opus -> paquetes de 40 bytes; y la inversa con una cola de
 *  reproduccion por hablante (colchon de 60 ms) que se mezcla en un unico dispositivo de salida.
 *  Si se compila sin Opus (HAVE_OPUS_VOICE no definido) todas las funciones existen pero no hacen nada.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "bgddl.h"
#include "libmod_net.h"

#ifdef HAVE_OPUS_VOICE
#include <opus.h>

#define VOZ_HZ      16000
#define VOZ_FRAME   320                 /* 20 ms */
#define VOZ_SLOTS   8
#define VOZ_COLA    (VOZ_FRAME * 12)    /* 240 ms por hablante */
#define VOZ_COLCHON (VOZ_FRAME * 3)     /* se empieza a sonar con 60 ms acumulados */

typedef struct {
    short buf[VOZ_COLA]; int rd, n, sonando; Uint32 ultimo;
    OpusDecoder *dec;
} Hablante;

static SDL_AudioDeviceID cap = 0, out = 0;
static OpusEncoder *enc = NULL;
static Hablante hab[VOZ_SLOTS];
static int volumen = 100, nivel = 0, hang = 0;
static int puerta = 12;                 /* umbral de la puerta de ruido (0..100) */
static SDL_mutex *mtx = NULL;

static void salida_cb( void *ud, Uint8 *stream, int len ) {
    short *o = ( short * ) stream; int n = len / 2, i, s;
    memset( stream, 0, len );
    SDL_LockMutex( mtx );
    for ( s = 0; s < VOZ_SLOTS; s++ ) {
        Hablante *h = &hab[s];
        if ( !h->sonando ) { if ( h->n >= VOZ_COLCHON ) h->sonando = 1; else continue; }
        for ( i = 0; i < n; i++ ) {
            int v;
            if ( h->n <= 0 ) { h->sonando = 0; break; }
            v = o[i] + ( h->buf[h->rd] * volumen ) / 100;
            if ( v > 32767 ) v = 32767; if ( v < -32768 ) v = -32768;
            o[i] = ( short ) v; h->rd = ( h->rd + 1 ) % VOZ_COLA; h->n--;
        }
    }
    SDL_UnlockMutex( mtx );
}

int64_t libmod_net_voice_start( INSTANCE *my, int64_t *params ) {
    SDL_AudioSpec w, g; int err, s;
    if ( enc ) return 1;
    if ( !SDL_WasInit( SDL_INIT_AUDIO ) ) SDL_InitSubSystem( SDL_INIT_AUDIO );
    mtx = SDL_CreateMutex();
    SDL_zero( w ); w.freq = VOZ_HZ; w.format = AUDIO_S16SYS; w.channels = 1; w.samples = 512; w.callback = NULL;
    cap = SDL_OpenAudioDevice( NULL, 1, &w, &g, 0 );
    if ( !cap ) { SDL_Log( "voz: sin microfono (%s)", SDL_GetError() ); }
    w.callback = salida_cb;
    out = SDL_OpenAudioDevice( NULL, 0, &w, &g, 0 );
    if ( !out ) { SDL_Log( "voz: sin salida (%s)", SDL_GetError() ); }
    enc = opus_encoder_create( VOZ_HZ, 1, OPUS_APPLICATION_VOIP, &err );
    if ( !enc ) return 0;
    opus_encoder_ctl( enc, OPUS_SET_BITRATE( 16000 ) );
    opus_encoder_ctl( enc, OPUS_SET_VBR( 0 ) );            /* 40 bytes exactos por trama */
    opus_encoder_ctl( enc, OPUS_SET_COMPLEXITY( 5 ) );
    opus_encoder_ctl( enc, OPUS_SET_SIGNAL( OPUS_SIGNAL_VOICE ) );
    opus_encoder_ctl( enc, OPUS_SET_INBAND_FEC( 0 ) );
    for ( s = 0; s < VOZ_SLOTS; s++ ) { memset( &hab[s], 0, sizeof( Hablante ) ); hab[s].dec = opus_decoder_create( VOZ_HZ, 1, &err ); }
    if ( cap ) SDL_PauseAudioDevice( cap, 0 );
    if ( out ) SDL_PauseAudioDevice( out, 0 );
    return ( cap ? 1 : 0 ) + ( out ? 2 : 0 );              /* bit 0: microfono, bit 1: altavoz */
}

int64_t libmod_net_voice_stop( INSTANCE *my, int64_t *params ) {
    int s;
    if ( cap ) { SDL_CloseAudioDevice( cap ); cap = 0; }
    if ( out ) { SDL_CloseAudioDevice( out ); out = 0; }
    if ( enc ) { opus_encoder_destroy( enc ); enc = NULL; }
    for ( s = 0; s < VOZ_SLOTS; s++ ) if ( hab[s].dec ) { opus_decoder_destroy( hab[s].dec ); hab[s].dec = NULL; }
    if ( mtx ) { SDL_DestroyMutex( mtx ); mtx = NULL; }
    return 0;
}

/* params: destino (puntero a bytes), tamano maximo, modo (0 callado, 1 siempre, 2 puerta de ruido).
   Devuelve los bytes del paquete o 0 si no hay trama lista / no se transmite. Llamar en bucle hasta que devuelva 0. */
int64_t libmod_net_voice_encode( INSTANCE *my, int64_t *params ) {
    short pcm[VOZ_FRAME]; int i, pico = 0, modo = ( int ) params[2], r, enviar;
    unsigned char *dst = ( unsigned char * )( intptr_t ) params[0];
    if ( !enc || !cap ) return 0;
    if ( SDL_GetQueuedAudioSize( cap ) > VOZ_FRAME * 2 * 12 ) {       /* se acumulo demasiado: tirar lo viejo */
        SDL_ClearQueuedAudio( cap ); return 0;
    }
    if ( SDL_GetQueuedAudioSize( cap ) < VOZ_FRAME * 2 ) return 0;
    SDL_DequeueAudio( cap, pcm, VOZ_FRAME * 2 );
    for ( i = 0; i < VOZ_FRAME; i++ ) { int a = pcm[i] < 0 ? -pcm[i] : pcm[i]; if ( a > pico ) pico = a; }
    nivel = pico * 100 / 12000; if ( nivel > 100 ) nivel = 100;
    enviar = ( modo == 1 );
    if ( modo == 2 ) { if ( nivel >= puerta ) hang = 15; if ( hang > 0 ) { enviar = 1; hang--; } }
    if ( !enviar ) return -1;
    r = opus_encode( enc, pcm, VOZ_FRAME, dst, ( int ) params[1] );
    return r > 0 ? r : -1;
}

/* params: hablante, bytes del paquete, longitud (0 = tramo perdido) */
int64_t libmod_net_voice_decode( INSTANCE *my, int64_t *params ) {
    int s = ( int ) params[0], len = ( int ) params[2], n, i; short pcm[VOZ_FRAME]; Hablante *h;
    if ( !enc || s < 0 || s >= VOZ_SLOTS || !hab[s].dec ) return 0;
    h = &hab[s];
    n = opus_decode( h->dec, len > 0 ? ( const unsigned char * )( intptr_t ) params[1] : NULL, len, pcm, VOZ_FRAME, 0 );
    if ( n <= 0 ) return 0;
    SDL_LockMutex( mtx );
    if ( h->n + n > VOZ_COLA ) { h->n = 0; h->rd = 0; h->sonando = 0; }      /* se desbordo: empezar de nuevo */
    for ( i = 0; i < n; i++ ) h->buf[( h->rd + h->n + i ) % VOZ_COLA] = pcm[i];
    h->n += n; h->ultimo = SDL_GetTicks();
    SDL_UnlockMutex( mtx );
    return n;
}

int64_t libmod_net_voice_speaking( INSTANCE *my, int64_t *params ) {
    int s = ( int ) params[0];
    if ( s < 0 || s >= VOZ_SLOTS || !hab[s].ultimo ) return 0;
    return ( SDL_GetTicks() - hab[s].ultimo ) < 350 ? 1 : 0;
}
int64_t libmod_net_voice_level( INSTANCE *my, int64_t *params ) { return nivel; }
int64_t libmod_net_voice_volume( INSTANCE *my, int64_t *params ) { volumen = ( int ) params[0]; if ( volumen < 0 ) volumen = 0; if ( volumen > 200 ) volumen = 200; return 0; }
int64_t libmod_net_voice_gate( INSTANCE *my, int64_t *params ) { puerta = ( int ) params[0]; return 0; }

#else
int64_t libmod_net_voice_start( INSTANCE *my, int64_t *params ) { return 0; }
int64_t libmod_net_voice_stop( INSTANCE *my, int64_t *params ) { return 0; }
int64_t libmod_net_voice_encode( INSTANCE *my, int64_t *params ) { return 0; }
int64_t libmod_net_voice_decode( INSTANCE *my, int64_t *params ) { return 0; }
int64_t libmod_net_voice_speaking( INSTANCE *my, int64_t *params ) { return 0; }
int64_t libmod_net_voice_level( INSTANCE *my, int64_t *params ) { return 0; }
int64_t libmod_net_voice_volume( INSTANCE *my, int64_t *params ) { return 0; }
int64_t libmod_net_voice_gate( INSTANCE *my, int64_t *params ) { return 0; }
#endif
