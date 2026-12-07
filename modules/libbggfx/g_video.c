/*
 *  Copyright (C) SplinterGU (Fenix/BennuGD) (Since 2006)
 *  Copyright (C) 2002-2006 Fenix Team (Fenix)
 *  Copyright (C) 1999-2002 José Luis Cebrián Pagüe (Fenix)
 *
 *  This file is part of Bennu Game Development
 *
 *  This software is provided 'as-is', without any express or implied
 *  warranty. In no event will the authors be held liable for any damages
 *  arising from the use of this software.
 *
 *  Permission is granted to anyone to use this software for any purpose,
 *  including commercial applications, and to alter it and redistribute it
 *  freely, subject to the following restrictions:
 *
 *     1. The origin of this software must not be misrepresented; you must not
 *     claim that you wrote the original software. If you use this software
 *     in a product, an acknowledgment in the product documentation would be
 *     appreciated but is not required.
 *
 *     2. Altered source versions must be plainly marked as such, and must not be
 *     misrepresented as being the original software.
 *
 *     3. This notice may not be removed or altered from any source
 *     distribution.
 *
 */

/* --------------------------------------------------------------------------- */

#include <stdlib.h>
#include <string.h>

#include "bgdrtm.h"

#include "bgddl.h"
#include "dlvaracc.h"

#include "libbggfx.h"

#ifdef _WIN32
#include <initguid.h>
#include "ddraw.h"
#endif

#ifdef USE_SDL2_GPU
#ifdef __APPLE__
#include <OpenGL/gl.h>
#elif defined(__ANDROID__) || defined(__WEBOS__) || defined(__RPI__)
#include <GLES2/gl2.h>
#else
#include <GL/gl.h>
#endif
#endif

#ifdef __ANDROID__
#include "jni.h"
#include <android/log.h>
#define LOG_TAG "bgdi-native"
#endif

/* --------------------------------------------------------------------------- */

//GRAPH * icon = NULL ;

char * apptitle = NULL ;

int64_t scr_width = 320 ;
int64_t scr_height = 240 ;

int64_t scr_initialized = 0 ;

int64_t fullscreen = 0 ;
int64_t grab_input = 0 ;
int64_t frameless = 0 ;
int64_t resizable = 0 ;
int64_t waitvsync = 0 ;

int64_t scale_resolution = -1 ;
int64_t scale_resolution_aspectratio = 0;

int renderer_width = 0;
int renderer_height = 0;

//The window we'll be rendering to
SDL_Window * gWindow = NULL;

#ifdef USE_SDL2
// shaders -> SDL_GLContext glContext = NULL;
SDL_Renderer * gRenderer = NULL;
#else
GPU_Target * gRenderer = NULL;
#endif

SDL_RendererInfo gRendererInfo = { 0 };
SDL_PixelFormat * gPixelFormat = NULL;
SDL_Surface * gIcon = NULL;
int64_t gMaxTextureSize = 0;

double renderer_scale_factor_width = 1.0,
       renderer_scale_factor_height = 1.0,
       renderer_offset_x = 0.0,
       renderer_offset_y = 0.0,
       renderer_scaled_width = 0.0,
       renderer_scaled_height = 0.0;


static int fullscreen_last = 0;

/*
SDL_RendererInfo

Data Fields

const char* name; // the name of the renderer
Uint32 flags; // a mask of supported renderer flags; see Remarks for details
Uint32 num_texture_formats; // the number of available texture formats
Uint32[16] texture_formats; // the available texture formats; see Remarks for details
int max_texture_width; // the maximum texture width
int max_texture_height; // the maximum texture height

flags may be 0 or a mask of any of the following SDL_RendererFlags values OR'd together:

SDL_RENDERER_SOFTWARE             the renderer is a software fallback
SDL_RENDERER_ACCELERATED          the renderer uses hardware acceleration
SDL_RENDERER_PRESENTVSYNC         present is synchronized with the refresh rate
SDL_RENDERER_TARGETTEXTURE        the renderer supports rendering to texture

Note that providing no flags gives priority to available SDL_RENDERER_ACCELERATED renderers.

texture_formats is an array of SDL_PixelFormatEnum values representing the available texture formats for the renderer
*/

/* --------------------------------------------------------------------------- */

static void show_renderer_info( SDL_RendererInfo * ri ) {
    Uint32 Rmask, Gmask, Bmask, Amask;
    int    bpp;

    printf( "Name                       : %s\n", ri->name );
    printf( "Software Render            : %s\n", ri->flags & SDL_RENDERER_SOFTWARE      ? "Yes" : "No" );
    printf( "Hardware Acceleration      : %s\n", ri->flags & SDL_RENDERER_ACCELERATED   ? "Yes" : "No" );
    printf( "Vsync Present              : %s\n", ri->flags & SDL_RENDERER_PRESENTVSYNC  ? "Yes" : "No" );
    printf( "Rendering to Texture       : %s\n", ri->flags & SDL_RENDERER_TARGETTEXTURE ? "Yes" : "No" );
    printf( "Max Texture Size           : %d x %d\n", ri->max_texture_width, ri->max_texture_height );
    printf( "Supported Texture Formats  :\n" );

    for ( int i = 0; i < ri->num_texture_formats; ++i ) {
        SDL_PixelFormatEnumToMasks( ri->texture_formats[i],
                                    &bpp,
                                    &Rmask,
                                    &Gmask,
                                    &Bmask,
                                    &Amask);
        printf( "%s Bpp: %d RGBA Mask: %08"PRIX32" %08"PRIX32" %08"PRIX32" %08"PRIX32"\n",
                SDL_GetPixelFormatName( ri->texture_formats[i] ),
                bpp,
                Rmask,
                Gmask,
                Bmask,
                Amask
                );

    }
    printf("\n");

}

/* --------------------------------------------------------------------------- */

SDL_PixelFormat * get_system_pixel_format( void ) {
#ifdef USE_SDL2
    #define PIXFMT  SDL_PIXELFORMAT_ARGB8888
#endif
#ifdef USE_SDL2_GPU
    #define PIXFMT  SDL_PIXELFORMAT_RGBA8888
#endif
    if ( !gPixelFormat ) gPixelFormat = SDL_AllocFormat( PIXFMT );
    return gPixelFormat;
}

/* --------------------------------------------------------------------------- */

int gr_set_icon( GRAPH * map ) {
    if ( gWindow ) {
#ifdef USE_SDL2
        gIcon = map->surface;
#endif
#ifdef USE_SDL2_GPU
        if ( gIcon ) SDL_FreeSurface( gIcon );
        gIcon = GPU_CopySurfaceFromImage( map->tex );
#endif
        SDL_SetWindowIcon( gWindow, gIcon );
    }

    return 1;
}

/* --------------------------------------------------------------------------- */

void gr_set_caption( char * title ) {
    SDL_SetWindowTitle( gWindow, title );
}

/* --------------------------------------------------------------------------- */

#ifdef __PROSPERO__
/* /data instead of /app0/data: the pkg's /app0/data is read-only (dr-xr-xr-x),
   so these marks never reached a file there; /data is writable from a
   sandboxed title and survives a crash. */
#define GVID_DBG(msg) do { FILE *_gvid_log = fopen("/data/bgdi_boot.log", "ab"); if (_gvid_log) { fprintf(_gvid_log, "GVID: " msg "\n"); fclose(_gvid_log); } } while(0)
#else
#define GVID_DBG(msg)
#endif

/* On a desktop the full screen is the desktop's own resolution (the program is scaled to it): the video mode of the screen is not changed,
   which would leave the other windows and the panel at another size. The consoles and the TV keep the plain full screen. */
#if !defined(__WEBOS__) && !defined(__PROSPERO__) && !defined(__ANDROID__) && !defined(PS3_PPU) && !defined(__SWITCH__)
#define BGD_FS_FLAG SDL_WINDOW_FULLSCREEN_DESKTOP
#define BGD_FS_DESKTOP GPU_TRUE
#else
#define BGD_FS_FLAG SDL_WINDOW_FULLSCREEN
#define BGD_FS_DESKTOP GPU_FALSE
#endif
extern int gfx_dev_cfg( const char *key, int def );
#ifdef G3D_HAVE_VULKAN
#include "g_rhi.h"
void g_gpu_rhi_register( void );
int g_gpu_rhi_active( void );

/* Con que se dibuja: BGD_BACKEND=vulkan | opengl (G3D_BACKEND es el nombre antiguo, el que usaba libmod_3d). Sin nada se usa
   BGD_BACKEND_DEFECTO_VULKAN (por ahora OpenGL en PC). El build de PS5 con Vulkan no tiene OpenGL: siempre Vulkan. */
#ifndef BGD_BACKEND_DEFECTO_VULKAN
#define BGD_BACKEND_DEFECTO_VULKAN 0
#endif
int gr_backend_vulkan_wanted( void ) {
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

int gr_set_mode( int width, int height, int flags ) {
    char * e;
    SDL_DisplayMode current;

    GVID_DBG("gr_set_mode enter");
    SDL_GetCurrentDisplayMode( 0, &current );
    GVID_DBG("after SDL_GetCurrentDisplayMode");

    if ( !width ) width = current.w;
    if ( !height ) height = current.h;

    renderer_width = width;
    renderer_height = height;

#ifdef PS3_PPU
    fullscreen = 0;
    grab_input = 0;
    frameless = 0;
    waitvsync = 0;
    fullscreen = 0;
#else
#ifdef __EMSCRIPTEN__
    flags &= ~MODE_FULLSCREEN;      /* en el navegador la pantalla completa la pone la pagina (necesita un gesto del usuario) */
#endif
    fullscreen = ( flags & MODE_FULLSCREEN ) ? 1 : 0 ;
    grab_input = ( flags & MODE_GRAB_INPUT ) ? 1 : 0 ;
    frameless = ( flags & MODE_FRAMELESS ) ? 1 : 0 ;
    resizable = ( flags & MODE_RESIZABLE ) ? 1 : 0 ;
    waitvsync = ( flags & MODE_WAITVSYNC ) ? 1 : 0 ;
    GVID_DBG("before GLOQWORD fullscreen");
    fullscreen |= GLOQWORD( libbggfx, fullscreen );
    GVID_DBG("after GLOQWORD fullscreen");
#endif

    int64_t current_scale_resolution_aspectratio = scale_resolution_aspectratio;

    scale_resolution = GLOQWORD( libbggfx, SCALE_RESOLUTION );
    GVID_DBG("after GLOQWORD SCALE_RESOLUTION");
    scale_resolution_aspectratio = GLOQWORD( libbggfx, SCALE_RESOLUTION_ASPECTRATIO );
    GVID_DBG("after GLOQWORD SCALE_RESOLUTION_ASPECTRATIO");

    /* Overwrite all params */

    if ( ( e = getenv( "SCALE_RESOLUTION"             ) ) ) scale_resolution = atol( e );
    if ( ( e = getenv( "SCALE_RESOLUTION_ASPECTRATIO" ) ) ) scale_resolution_aspectratio = atol( e );

    if ( !scale_resolution ) scale_resolution = ( int ) current.w * 10000L + ( int ) current.h ;

#if defined(__PROSPERO__) && defined(USE_REAL_PS5_OPENGL)
    /* ps5-g19 only creates one fixed-size window per build (1920x1080 here);
     * the game's own resolution is scaled into it below. */
    scale_resolution = 1920L * 10000L + 1080L;
    /* backend Vulkan: la salida la elige G3D_PS5_RES (p. ej. 3840x2160) y el juego se escala a ella */
    if ( ( e = getenv( "G3D_PS5_RES" ) ) ) {
        unsigned rw = 0, rh = 0;
        if ( sscanf( e, "%ux%u", &rw, &rh ) == 2 && rw && rh ) scale_resolution = ( long ) rw * 10000L + ( long ) rh;
    }
#endif
#ifdef __vita__
    /* PS Vita: la pantalla es de 960x544 (o la menor que haya abierto el arranque, en VITA_PANTALLA como ancho*10000+alto);
       el juego dibuja a su resolucion y se escala dentro */
    scale_resolution = ( e = getenv( "VITA_PANTALLA" ) ) ? atol( e ) : 960L * 10000L + 544L;
#endif

    if ( scale_resolution != -1 ) {
        renderer_width  = ( int ) scale_resolution / 10000L ;
        renderer_height = ( int ) scale_resolution % 10000L ;
    }

#if !defined(__WEBOS__) && !defined(__PROSPERO__) && !defined(__ANDROID__) && !defined(PS3_PPU) && !defined(__SWITCH__) && !defined(__vita__)
    /* A window bigger than the desktop (a 1920x1080 program on a 1366x768 screen) would come out cropped on every side and
       with the panel on top of it: it is shrunk to fit the usable area, keeping its proportions. The program keeps drawing at
       its own resolution (it is scaled to the window, like when the user resizes it). */
    if ( !fullscreen && !getenv( "BGD_NOFIT" ) ) {
        SDL_Rect usable;
        if ( SDL_GetDisplayUsableBounds( 0, &usable ) == 0 && usable.w > 0 && usable.h > 0 ) {
            int max_w = usable.w - 16, max_h = usable.h - 64;                 /* margin for the borders and the title bar */
            if ( max_w > 0 && max_h > 0 && ( renderer_width > max_w || renderer_height > max_h ) ) {
                double k = ( double ) max_w / renderer_width;
                if ( ( double ) max_h / renderer_height < k ) k = ( double ) max_h / renderer_height;
                renderer_width  = ( int ) ( renderer_width  * k );
                renderer_height = ( int ) ( renderer_height * k );
                scale_resolution = ( int64_t ) renderer_width * 10000L + renderer_height;
            }
        }
    }
#endif

    SDL_SetHint( SDL_HINT_GRAB_KEYBOARD, "1" );

#ifdef USE_SDL2
    GVID_DBG("before SDL_SetHint RENDER_VSYNC");
    SDL_SetHint( SDL_HINT_RENDER_VSYNC, waitvsync ? "1" : "0" );
    if ( !gWindow ) {
        //Create window
        int sdl_flags = SDL_WINDOW_SHOWN;
        if ( frameless ) sdl_flags |= SDL_WINDOW_BORDERLESS;
        if ( resizable ) sdl_flags |= SDL_WINDOW_RESIZABLE;
        if ( fullscreen ) sdl_flags |= BGD_FS_FLAG;
        if ( grab_input ) sdl_flags |= SDL_WINDOW_INPUT_GRABBED;
  #ifdef PS3_PPU
        gWindow = SDL_CreateWindow( apptitle, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, renderer_width, renderer_height, sdl_flags );
  #else
        GVID_DBG("before SDL_CreateWindow");
        gWindow = SDL_CreateWindow( apptitle, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, renderer_width, renderer_height, sdl_flags | SDL_WINDOW_OPENGL );
        GVID_DBG("after SDL_CreateWindow");
  #endif

        if( gWindow == NULL ) return -1;
    } else {
        SDL_SetWindowFullscreen( gWindow, fullscreen  ? BGD_FS_FLAG : 0 );
        SDL_SetWindowBordered( gWindow, frameless ? SDL_FALSE : SDL_TRUE );
        SDL_SetWindowResizable( gWindow, resizable ? SDL_TRUE : SDL_FALSE );
        SDL_SetWindowGrab( gWindow, grab_input ? SDL_TRUE : SDL_FALSE );
        SDL_SetWindowSize( gWindow, renderer_width, renderer_height );
        SDL_SetWindowPosition( gWindow, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED );
    }

  #ifndef PS3_PPU
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengl");
  #endif

    SDL_SetHint(SDL_HINT_RENDER_BATCHING, "1");

    if ( !gRenderer ) {
        //Create renderer for window
  #ifdef PS3_PPU
        gRenderer = SDL_CreateRenderer( gWindow, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE );
  #else
        GVID_DBG("before SDL_CreateRenderer");
        gRenderer = SDL_CreateRenderer( gWindow, -1, SDL_RENDERER_ACCELERATED );
        GVID_DBG("after SDL_CreateRenderer");
  #endif
        if( gRenderer == NULL ) {
            printf( "Renderer could not be created! SDL Error: %s\n", SDL_GetError() );
            return -1;
        }
        GVID_DBG("before SDL_GetRendererInfo");
        SDL_GetRendererInfo( gRenderer, &gRendererInfo );
        GVID_DBG("after SDL_GetRendererInfo");

        gMaxTextureSize = gRendererInfo.max_texture_width;

        GVID_DBG("before show_renderer_info");
        show_renderer_info( &gRendererInfo );
        GVID_DBG("after show_renderer_info");
//        printf( "max texture size: %d x %d\n", gRendererInfo.max_texture_width, gRendererInfo.max_texture_height );
    }
#endif
#ifdef USE_SDL2_GPU
    GVID_DBG("USE_SDL2_GPU branch, gRenderer null?");
    if ( !gRenderer ) {


#ifdef __ANDROID__
        __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "CreateRenderer render %dx%d", renderer_width, renderer_height );
#endif
        // Create Renderer
        int sdl_flags = SDL_WINDOW_SHOWN;
        if ( frameless ) sdl_flags |= SDL_WINDOW_BORDERLESS;
        if ( resizable ) sdl_flags |= SDL_WINDOW_RESIZABLE;
        if ( fullscreen ) sdl_flags |= BGD_FS_FLAG;
        if ( grab_input ) sdl_flags |= SDL_WINDOW_INPUT_GRABBED;
/*
        GPU_InitFlagEnum GPU_flags = GPU_GetPreInitFlags() & ~( GPU_INIT_ENABLE_VSYNC | GPU_INIT_DISABLE_VSYNC );
        if ( !waitvsync ) GPU_flags |= GPU_INIT_DISABLE_VSYNC;
        GPU_SetPreInitFlags( GPU_flags );
*/
        if ( getenv( "BGD_GPULOG" ) ) GPU_SetDebugLevel( GPU_DEBUG_LEVEL_MAX );   /* errores de sdl-gpu (framebuffers, shaders...) por stderr */
#ifdef __WEBOS__
        SDL_GL_SetAttribute( SDL_GL_ALPHA_SIZE, 8 );   /* the TV shows its hardware video plane through the window where it is transparent */
#endif
        GVID_DBG("before GPU_Init");
#ifdef G3D_HAVE_VULKAN
        /* Vulkan: el renderer de sdl-gpu sobre el RHI (vulkan/g_gpu_vk.c) va el primero y crea su ventana sin contexto GL; si
           Vulkan no arranca, sdl-gpu sigue con los renderers OpenGL de siempre (que ponen ellos SDL_WINDOW_OPENGL). */
        if ( gr_backend_vulkan_wanted() ) { g_gpu_rhi_register(); sdl_flags &= ~SDL_WINDOW_OPENGL; }
        else sdl_flags |= SDL_WINDOW_OPENGL;
#else
        sdl_flags |= SDL_WINDOW_OPENGL;
#endif
        gRenderer = GPU_Init( renderer_width, renderer_height, sdl_flags );
        GVID_DBG("after GPU_Init");
        if( gRenderer == NULL ) return -1;
        GVID_DBG("before SDL_GetWindowFromID");
        gWindow = SDL_GetWindowFromID( gRenderer->context->windowID );
        GVID_DBG("before gr_set_caption");
        gr_set_caption( apptitle );
        GVID_DBG("after gr_set_caption");

#ifdef G3D_HAVE_VULKAN
        if ( g_gpu_rhi_active() ) {
            gMaxTextureSize = ( int64_t ) rhi_vk_max_texture_size();      /* sin contexto GL: glGetIntegerv daria 0 */
            printf( "Video: Vulkan (%s)\n", rhi_vk_device_name() );
        } else
#endif
        {
        GLint params = 0;
        GVID_DBG("before glGetIntegerv");
        glGetIntegerv( GL_MAX_TEXTURE_SIZE, &params );
        GVID_DBG("after glGetIntegerv");
        gMaxTextureSize = ( int64_t ) params;
        }

    } else {
#ifdef __ANDROID__
        __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "ResizeWindowResolution render %dx%d fs %ld %d", renderer_width, renderer_height, fullscreen, fullscreen_last );
#endif
        if ( /* !fullscreen && GPU_GetFullscreen() */ fullscreen_last != fullscreen ) GPU_SetWindowResolution( 1, 1 ); // Force Update when go to window mode (dirty fix)

        GPU_SetFullscreen( fullscreen ? GPU_TRUE : GPU_FALSE, BGD_FS_DESKTOP );
        GPU_SetWindowResolution( renderer_width, renderer_height );

        GPU_SetViewport( gRenderer, GPU_MakeRect(0, 0, renderer_width, renderer_height) );
        GPU_SetVirtualResolution( gRenderer, renderer_width, renderer_height );

        GPU_Clear( gRenderer );

        gWindow = SDL_GetWindowFromID( gRenderer->context->windowID );

        SDL_SetWindowBordered( gWindow, frameless ? SDL_FALSE : SDL_TRUE );
        SDL_SetWindowResizable( gWindow, resizable ? SDL_TRUE : SDL_FALSE );
        SDL_SetWindowGrab( gWindow, grab_input ? SDL_TRUE : SDL_FALSE );
    }

#ifdef G3D_HAVE_VULKAN
    if ( g_gpu_rhi_active() ) ; else                    /* Vulkan: la sincronia la lleva la swapchain (FIFO) */
#endif
    if ( gfx_dev_cfg( "swap", -9 ) != -9 ) {
        SDL_GL_SetSwapInterval( gfx_dev_cfg( "swap", 0 ) );   /* test override */
    } else if ( waitvsync ) {
        if ( SDL_GL_SetSwapInterval( -1 ) == -1 ) {
            SDL_GL_SetSwapInterval( 1 );
        }
    } else {
        SDL_GL_SetSwapInterval( 0 );
    }

#endif

    if ( fullscreen ) {
        SDL_GetCurrentDisplayMode( 0, &current );
        if ( current.w != renderer_width || current.h != renderer_height ) {
            renderer_width = current.w;
            renderer_height = current.h;
            if ( scale_resolution == -1 ) {
                scale_resolution = renderer_width * 10000L + renderer_height;
                //scale_resolution_aspectratio = SRA_PRESERVE;
            }
        }
    }

#ifdef USE_SDL2
    //Initialize renderer color
    SDL_SetRenderDrawColor( gRenderer, 0x00, 0x00, 0x00, 0xFF );
#endif

#ifdef __WEBOS__
    SDL_ShowCursor( 1 ) ;     /* the TV draws the Magic Remote pointer itself and only sends its events while the cursor is shown */
#else
    SDL_ShowCursor( 0 ) ;
#endif

#if defined(__vita__) && defined(USE_SDL2_GPU)
    /* sdl-gpu da por hecho que la pantalla de la Vita mide 960x544: con una menor hay que decirle la real, o el 2D (textos,
       marcador, minimapa) sale desplazado hacia arriba y cortado */
    gRenderer->base_w = gRenderer->w = gRenderer->context->drawable_w = ( Uint16 ) renderer_width;
    gRenderer->base_h = gRenderer->h = gRenderer->context->drawable_h = ( Uint16 ) renderer_height;
    GPU_UnsetClip( gRenderer );
    GPU_SetViewport( gRenderer, GPU_MakeRect( 0, 0, renderer_width, renderer_height ) );
    GPU_SetVirtualResolution( gRenderer, renderer_width, renderer_height );
#endif

    scr_initialized = 1 ;

    renderer_scale_factor_width = ( double ) renderer_width / ( double ) width;
    renderer_scale_factor_height = ( double ) renderer_height / ( double ) height;
    renderer_offset_x = 0.0;
    renderer_offset_y = 0.0;
    renderer_scaled_width = renderer_width;
    renderer_scaled_height = renderer_height;

    if ( scale_resolution != -1 && ( renderer_width != width || renderer_height != height || scale_resolution_aspectratio != current_scale_resolution_aspectratio ) ) {

#ifdef USE_SDL2
        // Issues with rotated textures (FIX ONLY ON SRA_FIT ?)
        SDL_SetHint( SDL_HINT_RENDER_LOGICAL_SIZE_MODE, scale_resolution_aspectratio == SRA_PRESERVE ? "letterbox" : "overscan");
        SDL_RenderSetLogicalSize( gRenderer, width, height );
        if ( scale_resolution_aspectratio == SRA_FIT ) {
            SDL_RenderSetScale( gRenderer, renderer_scale_factor_width, renderer_scale_factor_height );
            SDL_RenderSetViewport(gRenderer, NULL); // Fix SDL_RenderSetScale issue
        }
#endif
#ifdef USE_SDL2_GPU
        int adjust_on_x = 0, adjust_on_y = 0;
        switch ( scale_resolution_aspectratio ) {
            case SRA_PRESERVE:
                if ( renderer_scale_factor_width > renderer_scale_factor_height ) adjust_on_x = 1;
                else if ( renderer_scale_factor_width < renderer_scale_factor_height ) adjust_on_y = 1;
                break;

            case SRA_OVERSCAN:
                if ( renderer_scale_factor_width < renderer_scale_factor_height ) adjust_on_x = 1;
                else if ( renderer_scale_factor_width > renderer_scale_factor_height ) adjust_on_y = 1;
                break;

            case SRA_FIT:
                break;
        }

        if ( adjust_on_x ) {
            renderer_scaled_width = width * renderer_scale_factor_height;
            renderer_offset_x = ( renderer_width - renderer_scaled_width ) / 2.0;
        } else if ( adjust_on_y ) {
            renderer_scaled_height = height * renderer_scale_factor_width;
            renderer_offset_y = ( renderer_height - renderer_scaled_height ) / 2.0;
        }

        if ( gfx_dev_cfg( "intscale", 0 ) ) {
            double k = renderer_width / ( double ) width;
            if ( renderer_height / ( double ) height < k ) k = renderer_height / ( double ) height;
            if ( k >= 1.0 ) {
                k = ( double ) ( int ) k;
                renderer_scaled_width = width * k;
                renderer_scaled_height = height * k;
                renderer_offset_x = ( renderer_width - renderer_scaled_width ) / 2.0;
                renderer_offset_y = ( renderer_height - renderer_scaled_height ) / 2.0;
            }
        }
        if ( gfx_dev_cfg( "linear", 0 ) ) gr_filter_mode = GPU_FILTER_LINEAR;

        // Update factos
        renderer_scale_factor_width = ( double ) renderer_scaled_width / ( double ) width;
        renderer_scale_factor_height = ( double ) renderer_scaled_height / ( double ) height;

        GPU_SetViewport( gRenderer, GPU_MakeRect( renderer_offset_x, renderer_offset_y, renderer_scaled_width, renderer_scaled_height ) );
        GPU_SetVirtualResolution( gRenderer, width, height );
#endif
    }

#ifdef __ANDROID__
        __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "video %ldx%ld render %dx%d offset %f,%f scaled %fx%f", scr_width, scr_height, renderer_width, renderer_height, renderer_offset_x, renderer_offset_y, renderer_scaled_width, renderer_scaled_height );
#endif

    scr_width = width;
    scr_height = height;

    regions[0].x  = 0 ;
    regions[0].y  = 0 ;
    regions[0].x2 = scr_width - 1 ;
    regions[0].y2 = scr_height - 1 ;

    fullscreen_last = fullscreen;

    GVID_DBG("gr_set_mode returning 0");
    return 0;
}

/* --------------------------------------------------------------------------- */

void gr_video_init() {
/*
    char * e;
    int flags = 0;
*/
    if ( !SDL_WasInit( SDL_INIT_VIDEO ) ) SDL_InitSubSystem( SDL_INIT_VIDEO );

    SDL_DisableScreenSaver();

    ( void ) get_system_pixel_format();

    apptitle = appname;

/*
    if ( ( e = getenv( "VIDEO_WIDTH"  ) ) ) scr_width = atoi(e);
    if ( ( e = getenv( "VIDEO_HEIGHT" ) ) ) scr_height = atoi(e);
    if ( ( e = getenv( "VIDEO_FULLSCREEN" ) ) ) flags = atoi(e) ? MODE_FULLSCREEN : 0;

    gr_set_mode( scr_width, scr_height, flags );
*/
}

/* --------------------------------------------------------------------------- */

void gr_video_exit() {
    if ( gPixelFormat ) SDL_FreeFormat( gPixelFormat );
#ifdef USE_SDL2
    if ( gRenderer ) SDL_DestroyRenderer( gRenderer );
    if ( gWindow ) SDL_DestroyWindow( gWindow );
#endif
#ifdef USE_SDL2_GPU
    if ( gRenderer ) GPU_Quit();
#endif

    if ( SDL_WasInit( SDL_INIT_VIDEO ) ) SDL_QuitSubSystem( SDL_INIT_VIDEO );
}

/* --------------------------------------------------------------------------- */


/* --------------------------------------------------------------------------- */
/* The user resized the window: the picture keeps its aspect ratio (bars on the sides), the mouse follows the same mapping */
void gr_window_resized( int w, int h ) {
#ifdef USE_SDL2_GPU
    if ( !resizable || fullscreen || !scr_initialized || !gRenderer || scr_width <= 0 || scr_height <= 0 || w <= 0 || h <= 0 ) return;
    double sx = ( double ) w / ( double ) scr_width, sy = ( double ) h / ( double ) scr_height;
    double k = sx < sy ? sx : sy;
    renderer_width = w; renderer_height = h;
    renderer_scaled_width  = scr_width  * k;
    renderer_scaled_height = scr_height * k;
    renderer_offset_x = ( w - renderer_scaled_width  ) / 2.0;
    renderer_offset_y = ( h - renderer_scaled_height ) / 2.0;
    renderer_scale_factor_width = renderer_scale_factor_height = k;
    GPU_SetWindowResolution( w, h );
    GPU_SetViewport( gRenderer, GPU_MakeRect( renderer_offset_x, renderer_offset_y, renderer_scaled_width, renderer_scaled_height ) );
    GPU_SetVirtualResolution( gRenderer, scr_width, scr_height );
#else
    ( void ) w; ( void ) h;
#endif
}
