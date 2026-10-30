/*
 * Raspberry Pi: se compila con las librerias de Debian 11 (SDL2 2.0.14, SDL2_mixer 2.0.4) para que el binario valga en Raspberry Pi OS Bullseye,
 * pero el motor usa unas pocas funciones mas nuevas (SDL 2.0.18+, SDL_mixer 2.6+). Aqui se definen dentro de bgdi: si el SDL del sistema donde corre
 * SI las tiene (Raspberry Pi OS Bookworm lleva SDL 2.26), se llama a la de verdad (dlsym RTLD_NEXT); si no, se usa un valor neutro.
 */
#ifdef __RPI__
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <SDL.h>
#include <SDL_mixer.h>

#define FORWARD(ret, name, args, call, fallback) \
    ret name args { \
        typedef ret ( * fn_t ) args; \
        static fn_t real; static int tried; \
        if ( !tried ) { real = ( fn_t ) dlsym( RTLD_NEXT, #name ); tried = 1; } \
        return real ? real call : ( fallback ); \
    }

FORWARD( SDL_bool, SDL_JoystickHasRumble, ( SDL_Joystick * joystick ), ( joystick ), SDL_FALSE )
FORWARD( SDL_bool, SDL_JoystickHasRumbleTriggers, ( SDL_Joystick * joystick ), ( joystick ), SDL_FALSE )
FORWARD( int, Mix_MasterVolume, ( int volume ), ( volume ), MIX_MAX_VOLUME )

#endif
