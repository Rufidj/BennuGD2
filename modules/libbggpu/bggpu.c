/*
 * bggpu.c - capa grafica de BennuGD2: lo que depende de la API grafica (OpenGL / Vulkan) y que SDL_gpu no expone.
 * Ver bggpu.h.
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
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

/* BGD_BACKEND_DEFECTO_VULKAN: backend sin variable de entorno (por ahora OpenGL en PC). El build de PS5 con Vulkan no tiene
   OpenGL: siempre Vulkan. */
#ifndef BGD_BACKEND_DEFECTO_VULKAN
#define BGD_BACKEND_DEFECTO_VULKAN 0
#endif
static int vulkan_wanted( void ) {
#ifdef G3D_VK_PS5
    return 1;
#else
    const char * be = getenv( "BGD_BACKEND" );
    if ( !be || !*be ) be = getenv( "G3D_BACKEND" );
    if ( be && ( !strcmp( be, "vulkan" ) || !strcmp( be, "vk" ) ) ) return 1;
    if ( be && ( !strcmp( be, "opengl" ) || !strcmp( be, "gl" ) ) ) return 0;
    return BGD_BACKEND_DEFECTO_VULKAN;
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
