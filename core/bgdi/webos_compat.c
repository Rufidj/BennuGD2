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
    atexit(webos_atexit);
}
#endif
