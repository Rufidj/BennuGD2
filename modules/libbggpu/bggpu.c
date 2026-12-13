/*
 * bggpu.c - capa grafica de BennuGD2: lo que depende de la API grafica (OpenGL / Vulkan) y que SDL_gpu no expone.
 * Ver bggpu.h.
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#ifdef _WIN32
#include <io.h>
#define PATH_SEP ';'
#ifndef F_OK
#define F_OK 0
#endif
#else
#include <unistd.h>
#define PATH_SEP ':'
#endif
#include <SDL.h>
#include "SDL_gpu.h"
#include "bggpu.h"

#ifdef __APPLE__
#include <OpenGL/gl.h>
#elif defined(__ANDROID__) || defined(__WEBOS__) || defined(__RPI__)
#include <GLES2/gl2.h>
#else
#include <GL/gl.h>
#endif

#ifdef G3D_HAVE_VULKAN
#include "g_rhi.h"
void g_gpu_rhi_register( void );
int g_gpu_rhi_active( void );

/* BGD_BACKEND_DEFECTO_VULKAN: backend sin variable de entorno. En PC es Vulkan (rinde igual o mas que OpenGL) cuando los shaders
   del juego tienen SPIR-V: la carpeta spv/ empaquetada (o G3D_SPV_DIR), o el conversor al vuelo (python3 + glslangValidator,
   equipos de desarrollo). Sin nada de eso, OpenGL: un juego 3D saldria sin sus shaders. Si no hay driver Vulkan, OpenGL igual.
   El build de PS5 con Vulkan no tiene OpenGL: siempre Vulkan. */
#ifndef BGD_BACKEND_DEFECTO_VULKAN
#define BGD_BACKEND_DEFECTO_VULKAN 1
#endif
#ifndef G3D_VK_PS5
static int en_path( const char * prog ) {
    const char * p = getenv( "PATH" ); char dir[1024], f[1100];
    while ( p && *p ) {
        const char * e = strchr( p, PATH_SEP ); size_t n = e ? ( size_t )( e - p ) : strlen( p );
        if ( n && n < sizeof( dir ) ) {
            memcpy( dir, p, n ); dir[n] = 0;
#ifdef _WIN32
            snprintf( f, sizeof( f ), "%s\\%s.exe", dir, prog );
#else
            snprintf( f, sizeof( f ), "%s/%s", dir, prog );
#endif
            if ( access( f, F_OK ) == 0 ) return 1;
        }
        p = e ? e + 1 : NULL;
    }
    return 0;
}
static int spirv_disponible( void ) {
    const char * d = getenv( "G3D_SPV_DIR" );
    if ( d && *d && access( d, F_OK ) == 0 ) return 1;
    if ( access( "spv", F_OK ) == 0 ) return 1;
    if ( getenv( "G3D_SPV_AUTO" ) && !strcmp( getenv( "G3D_SPV_AUTO" ), "0" ) ) return 0;
#ifdef _WIN32
    return en_path( "glslangValidator" ) && en_path( "python" );
#else
    return en_path( "glslangValidator" ) && en_path( "python3" );
#endif
}
#endif
static int vulkan_wanted( void ) {
#ifdef G3D_VK_PS5
    return 1;
#else
    const char * be = getenv( "BGD_BACKEND" );
    if ( !be || !*be ) be = getenv( "G3D_BACKEND" );
    if ( be && ( !strcmp( be, "vulkan" ) || !strcmp( be, "vk" ) ) ) return 1;
    if ( be && ( !strcmp( be, "opengl" ) || !strcmp( be, "gl" ) ) ) return 0;
    if ( !BGD_BACKEND_DEFECTO_VULKAN ) return 0;
    if ( !spirv_disponible() ) { fprintf( stderr, "Video: sin SPIR-V para los shaders del juego (carpeta spv/): se usa OpenGL\n" ); return 0; }
    return 1;
#endif
}
#endif

void bggpu_register_renderers( void ) {
#ifdef G3D_HAVE_VULKAN
    /* el renderer Vulkan va el primero; si no arranca, SDL_gpu sigue con los de OpenGL (que crean su ventana con contexto GL) */
    if ( vulkan_wanted() ) g_gpu_rhi_register();
#endif
}

int bggpu_max_texture_size( void ) {
#ifdef G3D_HAVE_VULKAN
    if ( g_gpu_rhi_active() ) return rhi_vk_max_texture_size();
#endif
    GLint v = 0;
    glGetIntegerv( GL_MAX_TEXTURE_SIZE, &v );
    return ( int ) v;
}

void bggpu_set_vsync( int mode ) {
#ifdef G3D_HAVE_VULKAN
    if ( g_gpu_rhi_active() ) { rhi_vk_set_vsync( mode ); return; }   /* Vulkan: modo de presentacion de la swapchain */
#endif
    if ( mode < 0 ) { if ( SDL_GL_SetSwapInterval( -1 ) == -1 ) SDL_GL_SetSwapInterval( 1 ); }
    else SDL_GL_SetSwapInterval( mode ? 1 : 0 );
}
