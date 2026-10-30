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

/*
 * INCLUDES
 */

#ifdef _WIN32
#define  _WIN32_WINNT 0x0500
#include <windows.h>
#endif

#ifdef __SWITCH__
#include <switch.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __ANDROID__
#include "SDL.h"
#include "jni.h"
#include <android/log.h>
#define LOG_TAG "bgdi-native"
#undef main                       /* el SDL2 convierte main en SDL_main, que es el punto de entrada de la app */
#define main bgdi_main
#endif

#if defined(__PROSPERO__) && !defined(USE_REAL_PS5_OPENGL)
#include "ps5gl.h"
#endif

#include "bgdi.h"
#include "bgdrtm.h"
#include "xstrings.h"
#include "dirs.h"
#include "messages.h"

/* ---------------------------------------------------------------------- */

static char * dcb_exts[] = { ".dcb", ".dat", ".bin", NULL };

#if !defined( __SWITCH__ ) && !defined( PS3_PPU ) && !defined( __ANDROID__ ) && !defined( __PROSPERO__ )
static int standalone  = 0;  /* 1 only if this is an standalone interpreter   */
static int embedded    = 0;  /* 1 only if this is a stub with an embedded DCB */
#endif

/* ---------------------------------------------------------------------- */

// Function to check if a path is relative or absolute and convert it to absolute if necessary

char* get_executable_full_path(const char* path) {
    // Calculate the length of the full path
    int full_path_len = 0;
    int is_relative = path[0] != '/' && (path[1] != ':' || path[2] != '\\');

    // Check if the path is relative or absolute
    if ( is_relative ) { // Check if it's a relative path
        #ifdef _WIN32
            full_path_len = GetCurrentDirectory(0, NULL); // Get the required buffer size
            full_path_len += strlen(path) + 2 + 4; // Additional space for '\\' and null terminator and ".exe"
        #else
#ifdef PS3_PPU
            full_path_len = 2048;
#else
            full_path_len = pathconf(".", _PC_PATH_MAX);
            full_path_len += strlen(path) + 2; // Additional space for '/' and null terminator
#endif
        #endif
    } else { // It's an absolute path
        #ifdef _WIN32
            full_path_len = strlen(path) + 1 + 4; // Length of the path plus null terminator and ".exe"
        #else
            full_path_len = strlen(path) + 1; // Length of the path plus null terminator
        #endif
    }

    // Allocate memory for the full path
    char* full_path = (char*)malloc(full_path_len * sizeof(char));
    if (full_path == NULL) {
        perror("Error allocating memory");
        exit(EXIT_FAILURE);
    }

    // Construct the full path
    if ( is_relative ) { // Check if it's a relative path
        #ifdef _WIN32
            GetCurrentDirectory(full_path_len, full_path);
            strcat(full_path, "\\");
        #else
            if ( !getcwd(full_path, full_path_len) )
                ; // ignore return
            strcat(full_path, "/");
        #endif
        strcat(full_path, path);
    } else { // It's an absolute path
        strcpy(full_path, path);
    }

    // Convert path separators to Unix format
    char* p;
    for (p = full_path; *p != '\0'; p++) {
        if (*p == '\\') {
            *p = '/';
        }
    }

    // If we're on Windows and the path doesn't end with ".exe", append ".exe" to the end
    #ifdef _WIN32
        int len = strlen(full_path);
        if (len < 4 || strcmp(full_path + len - 4, ".exe") != 0) {
            strcat(full_path, ".exe");
        }
    #endif

    return full_path;
}

// non destructive basename
// fullpath already have a separator
char* get_executable_name(const char* full_path) {
    char * separator = (char *) strrchr(full_path, '/');
    if ( !separator ) return strdup( full_path );
    return strdup( separator + 1);
}

// non destructive dirname
// fullpath already have a separator
char* get_base_directory(const char* full_path) {
    // Find the last occurrence of path separator
    const char* last_separator = strrchr(full_path, '/');

    if ( !last_separator ) return strdup( "" );

    // Calculate the length of the base directory
    size_t base_dir_len = last_separator - full_path + 1;

    // Allocate memory for the base directory
    char* base_directory = (char*)malloc((base_dir_len + 1) * sizeof(char));
    if (base_directory == NULL) {
        perror("Error allocating memory");
        exit(EXIT_FAILURE);
    }

    // Copy the base directory into the newly allocated memory
    strncpy(base_directory, full_path, base_dir_len);
    base_directory[base_dir_len] = '\0'; // Null terminate the string

    return base_directory;
}


char* remove_extension(const char* path) {
    char *result = strdup( path );
    char *last_dot = strrchr(result, '.');
    char *last_slash = strrchr(result, '/');

    if ( last_dot && ( !last_slash || last_dot > last_slash ) ) {
        *last_dot = '\0';
    }

    return result;
}

char* remove_app_extension(const char* path) {
    char *result = strdup( path );
    char *last_dot = strrchr(result, '.');
    char *last_slash = strrchr(result, '/');

    if ( last_dot && ( !last_slash || last_dot > last_slash ) ) {
        const char *ext = last_dot + 1;

        // Check if extension is .exe
        if ( strcasecmp(ext, "exe") == 0 ) {
            *last_dot = '\0';
            return result;
        }

        // Check if extension matches any dcb_exts
        char **dcbext = dcb_exts;
        while ( dcbext && *dcbext ) {
            // Skip the leading dot in dcb_exts for comparison
            if ( strcasecmp(ext, (*dcbext) + 1) == 0 ) {
                *last_dot = '\0';
                return result;
            }
            dcbext++;
        }
    }

    return result;
}


int file_has_extension(const char *path) {
    const char *last_dot = strrchr(path, '.');
    const char *last_slash = strrchr(path, '/');

    if ( !last_dot ) return 0;
    if ( last_slash && last_dot < last_slash ) return 0;

    int len = strlen(last_dot + 1);
    if ( len >= 1 && len <= 4 ) return 1;
    return 0;
}

/*
 *  FUNCTION : main
 *
 *  Main function
 *
 *  PARAMS:
 *      INT n: ERROR LEVEL to return to OS
 *
 *  RETURN VALUE:
 *      No value
 *
 */

#if defined(__PROSPERO__) && !defined(USE_REAL_PS5_OPENGL)
extern void ps5_init_stdio_globals(void);
#endif

int main( int argc, char *argv[] ) {

#if defined(__PROSPERO__) && !defined(USE_REAL_PS5_OPENGL)
    /* Must run before anything can call fprintf(stderr,...)/fflush(stdout)/
     * etc. This custom crt1_ps5.o does not run .init_array, so this can't be
     * a __attribute__((constructor)) - see stub_libc_gaps.c's own comment
     * for the hang this fixes. Not needed with USE_REAL_PS5_OPENGL: that
     * build's native-app-boilerplate CRT (app_crt.cpp) already brings up a
     * normal, working stdout/stderr - BennuGD2's own fopen-based debug
     * logging this session confirmed no special stdio setup is needed
     * there. */
    ps5_init_stdio_globals();
#endif

#ifdef __SWITCH__
//    consoleInit(NULL);
    romfsInit();
    fsdevMountSdmc();
    chdir("romfs:/");
#endif

#ifdef __WEBOS__
    /* LG webOS: the TV's media library (NDL) kills any process whose executable is not the main declared in the app's appinfo.json,
       so bgdi itself is the app's main: it works in its own folder, drops the launch parameters the TV puts in argv (a JSON text)
       and runs app.dcb. bgd.env (optional, KEY=VALUE lines) sets diagnostic variables; BGD_LOG=<file> sends stdout/stderr there. */
    {
        char exe[ 4096 ];
        ssize_t n = readlink( "/proc/self/exe", exe, sizeof( exe ) - 1 );
        if ( n > 0 ) { char * sl; exe[ n ] = 0; sl = strrchr( exe, '/' ); if ( sl ) { *sl = 0; chdir( exe ); } }
        FILE * ef = fopen( "bgd.env", "r" );
        if ( ef ) {
            char ln[ 512 ];
            while ( fgets( ln, sizeof( ln ), ef ) ) {
                char * eq = strchr( ln, '=' ), * nl = strpbrk( ln, "\r\n" );
                if ( nl ) *nl = 0;
                if ( !eq ) continue;
                *eq = 0;
                if ( !strcmp( ln, "BGD_LOG" ) ) {
                    /* every start runs as a different user, so a fixed name left by the last run cannot be written: "%p" in the name becomes the process id */
                    char path[ 512 ], pid[ 16 ]; char * pc = strstr( eq + 1, "%p" );
                    snprintf( pid, sizeof( pid ), "%d", ( int ) getpid() );
                    if ( pc ) { size_t h = ( size_t ) ( pc - ( eq + 1 ) ); snprintf( path, sizeof( path ), "%.*s%s%s", ( int ) h, eq + 1, pid, pc + 2 ); }
                    else snprintf( path, sizeof( path ), "%s", eq + 1 );
                    freopen( path, "w", stdout ); freopen( path, "a", stderr );
                }
                else setenv( ln, eq + 1, 1 );
            }
            fclose( ef );
        }
        /* the remote's Back button: let it reach the program as a key (the system would send the app to the background first) */
        setenv( "SDL_WEBOS_ACCESS_POLICY_KEYS_BACK", "true", 0 );
        if ( argc < 2 || argv[ 1 ][ 0 ] == '{' ) {
            static char * wargv[ 3 ];
            wargv[ 0 ] = argv[ 0 ]; wargv[ 1 ] = ( char * ) "app.dcb"; wargv[ 2 ] = NULL;
            argv = wargv; argc = 2;
        }
    }
#endif

    char * filename = NULL, dcbname[ __MAX_PATH ];
    int i, j, ret = -1;
    file * fp = NULL;
    dcb_signature dcb_signature = { 0 };

    /* disable stdout buffering */
#ifndef __PROSPERO__
    /* stdout/stdin/stderr are DATA symbols exported by libc.prx, not
     * functions - ps5link's NID catalog and dynwriter only resolve function
     * imports, so a reference to the `stdout` global here loads a
     * still-zero GOT slot and setvbuf() dereferences a NULL FILE* (SIGSEGV,
     * fault address 0, confirmed on hardware in bgdi's first PS5 boot
     * attempt). No TTY exists on PS5 anyway, so there is nothing to
     * unbuffer. */
    setvbuf( stdout, NULL, _IONBF, BUFSIZ );
#endif

    /* get executable full pathname  */
#if defined ( __SWITCH__ ) || defined ( PS3_PPU ) || defined ( __ANDROID__ ) || defined ( __PROSPERO__ )
    appexefullpath = strdup( argv[0] );
#else
    appexefullpath = get_executable_full_path( argv[ 0 ] );
#endif

    appexename = get_executable_name( appexefullpath );

#if !defined ( __SWITCH__ ) && !defined ( PS3_PPU ) && !defined( __ANDROID__ ) && !defined( __PROSPERO__ )
    if ( ( !strchr( appexefullpath, '\\' ) && !strchr( appexefullpath, '/' ) ) ) {
        struct stat st;
        if ( stat( appexefullpath, &st ) || !S_ISREG( st.st_mode ) ) {
            char *p = whereis( appexename );
            if ( p ) {
                char * tmp = calloc( 1, strlen( p ) + strlen( appexename ) + 2 );
                free( appexefullpath );
                sprintf( tmp, "%s/%s", p, appexename );
                free( p );
                appexefullpath = getfullpath( tmp );
                free( tmp );
            }
        }
    }
#endif

    /* get pathname of executable */
    appexepath = get_base_directory( appexefullpath );

    /* add binary path */
    file_addp( appexepath );

#ifdef PS3_PPU
    bgd_working_directory = strdup(appexepath); // alloc as big as necessary
#elif !defined( __PROSPERO__ )
    /* getcwd() is refused by the PS5 sandbox (SIGSYS); bgd_working_directory stays NULL there,
     * which is fine: it's only read from PS3-specific code in core/common/files.c. */
    char * path = malloc(__MAX_PATH+1);
    path[0] = '\0';
    getcwd( path, __MAX_PATH );
    bgd_working_directory = strdup(path); // alloc as big as necessary
    free(path);
#endif

#if !defined( __SWITCH__ ) && !defined( PS3_PPU ) && !defined( __ANDROID__ ) && !defined( __PROSPERO__ )
    standalone = strncmpi( appexename, "bgdi", 4 );
    if ( standalone ) {
        /* Hand-made interpreter: search for DCB at EOF */
        fp = file_open( appexefullpath, "rb0" );
        if ( fp ) {
            file_seek( fp, -( int )sizeof( dcb_signature ), SEEK_END );
            file_read( fp, &dcb_signature, sizeof( dcb_signature ) );

            if ( strcmp( dcb_signature.magic, DCB_STUB_MAGIC ) == 0 ) {
                ARRANGE_QWORD( &dcb_signature.dcb_offset );
                embedded = 1;
            }
        }

        filename = appexefullpath;
    }

    if ( !standalone ) {
        /* Calling BGDI.EXE so we must get all command line params */

        for ( i = 1 ; i < argc ; i++ ) {
            if ( argv[i][0] == '-' ) {
                j = 1 ;
                while ( argv[i][j] ) {
                    if ( argv[i][j] == 'd' ) debug++;
                    if ( argv[i][j] == 'i' ) {
                        if ( argv[i][j+1] == 0 ) {
                            if ( i == argc - 1 ) {
                                fprintf( stderr, MSG_DIRECTORY_MISSING "\n" ) ;
                                exit( 0 );
                            }
                            file_addp( argv[i+1] );
                            i++ ;
                            break ;
                        }
                        file_addp( &argv[i][j + 1] ) ;
                        break ;
                    }
                    j++ ;
                }
            } else {
                if ( !filename ) {
                    filename = argv[i] ;
                    if ( i < argc - 1 ) memmove( &argv[i], &argv[i+1], sizeof( char * ) * ( argc - i - 1 ) ) ;
                    argc-- ;
                    i-- ;
                }
            }
        }

        if ( !filename ) {
            printf( BGDI_VERSION "\n"
                    "Bennu Game Development Interpreter\n\n"
                    MSG_COPYRIGHT "\n" );

            printf( MSG_USAGE
                    MSG_OPTIONS
                    MSG_LICENSE, appexename ) ;
            return -1 ;
        }
    }
#endif

    /* Initialization (modules needed before dcb_load) */

    string_init() ;
    init_c_type() ;

    /* Init application title for windowed modes */

#if defined( __PROSPERO__ )
    /* ps5link titles run with data/ packaged next to the eboot under
     * /app0 - see this project's other PS5 test titles (e.g. the libc
     * catalog test's /app0/data/libc_catalog.txt log path). */
    filename = "/app0/data/game.dcb";
#elif defined ( __SWITCH__ ) || defined ( PS3_PPU ) || defined( __ANDROID__ )
    filename = "game.dcb";
#endif

    strcpy( dcbname, filename );

    char * en = get_executable_name( filename );
    appname = remove_app_extension( en );
    free( en );

#if !defined ( __SWITCH__ ) && !defined ( PS3_PPU ) && !defined( __ANDROID__ ) && !defined( __PROSPERO__ )
    if ( !embedded ) {
#endif
        /* First try to load directly (we expect myfile.dcb) */
        if ( !dcb_load( dcbname ) ) {
            int dcbloaded = 0;

            /* Check if we should try to add an extension */
#if !defined( __SWITCH__ ) && !defined( PS3_PPU ) && !defined( __ANDROID__ ) && !defined( __PROSPERO__ )

#ifdef __WIN32
            // Check if extension is .exe
            if ( !strcasecmp(filename + strlen(filename) - 4, ".exe") ) {
                filename[strlen(filename) - 4] = '\0';
            }
#endif

            if ( standalone || !file_has_extension( filename ) || filename[strlen(filename)-1] == '.' ) {
#else
            if ( !file_has_extension( filename ) || filename[strlen(filename)-1] == '.' ) {
#endif
                char ** dcbext = dcb_exts;
                char * base = strdup( filename );
                if ( base[strlen(base)-1] == '.' ) base[strlen(base)-1] = '\0';

                while ( dcbext && *dcbext ) {
                    strcpy( dcbname, base ) ;
                    strcat( dcbname, *dcbext ) ;
                    if (( dcbloaded = dcb_load( dcbname ) ) ) break;
                    dcbext++;
                }
                free( base );
            }

            if ( !dcbloaded ) {
                fprintf( stderr, MSG_DCB_ERROR "\n", filename, DCB_VERSION >> 8, DCB_VERSION & 0xff ) ;
#ifdef __ANDROID__
                __android_log_print(ANDROID_LOG_INFO, LOG_TAG, MSG_DCB_ERROR, filename, DCB_VERSION >> 8);
#endif
                return -1 ;
            }
        }
#if !defined ( __SWITCH__ ) && !defined ( PS3_PPU ) && !defined( __ANDROID__ ) && !defined( __PROSPERO__ )
    } else {
        dcb_load_from( fp, ( const char * ) dcbname, dcb_signature.dcb_offset );
    }
#endif
    /* If the dcb is not in debug mode */

    if ( dcb.data.NSourceFiles == 0 ) debug = 0;

#if defined(__PROSPERO__) && !defined(USE_REAL_PS5_OPENGL)
    /* Real AGC/GPU bring-up for PS5GL (this project's own hand-rolled
     * GL-shaped shim backed directly by AGC, superseded for new work by
     * blackbearreloaded/ps5-opengl - see memory's
     * project_ps5_pivot_to_real_opengl.md). Every other PS5 test in this
     * project's history that touches the GPU calls this explicitly in its
     * own main() before any GL call - libbggfx's gr_set_mode()/sdl-gpu's
     * GPU_Init() have no way to trigger it themselves (SDL_Init() is a
     * no-op here, see ps5gl_sdl_compat.c), so the first SET_MODE() from
     * script would hang making GL calls against an AGC context that was
     * never initialized. Not needed with USE_REAL_PS5_OPENGL: that driver's
     * real SDL2 video backend (ps5-g19) brings up EGL/GL itself inside
     * SDL_Init()/SDL_CreateWindow(SDL_WINDOW_OPENGL), the same way any
     * desktop SDL2 GL app works - nothing extra to call here. */
    ps5gl_init();
    /* Opens the very first frame. Every later one is opened by
     * SDL_GL_SwapWindow's end_frame()+begin_frame() pair (see
     * ps5gl_sdl_compat.c) - without this one, nothing between here and the
     * first GPU_Flip() would run inside a valid open frame either. */
    ps5gl_begin_frame();
#endif

    /* Initialization (modules needed after dcb_load) */

    sysproc_init() ;

#ifdef _WIN32
    HWND hWnd = GetConsoleWindow();
    DWORD dwProcessId;
    GetWindowThreadProcessId( hWnd, &dwProcessId );
    if ( dwProcessId == GetCurrentProcessId() ) ShowWindow( hWnd, SW_HIDE );
#endif

//#ifdef __SWITCH__
//    consoleExit(NULL);
//#endif

    argv[0] = filename;

#ifdef __PROSPERO__
    /* First-boot proof on real hardware: no module calls the trivial test
     * DCB can make (it has zero imports) can show anything on screen, so
     * this is the only way to tell "the interpreter loop ran a real
     * instance to completion" from "the title never got that far". */
    FILE *bootlog = fopen( "/app0/data/bgdi_boot.log", "ab" );
    if ( bootlog ) { fprintf( bootlog, "dcb loaded, NImports=%lld, mainproc=%p\n", (long long) dcb.data.NImports, (void *) mainproc ); fflush( bootlog ); }
#endif

    bgdrtm_entry( argc, argv );

    if ( mainproc ) {
        ( void ) instance_new( mainproc, NULL ) ;
        ret = instance_go_all() ;
    }

#ifdef __PROSPERO__
    if ( bootlog ) { fprintf( bootlog, "instance_go_all() returned %d\n", ret ); fclose( bootlog ); }
#endif

    bgdrtm_exit();

    free( bgd_working_directory );
    free( appexename            );
    free( appexepath            );
    free( appexefullpath        );
    free( appname               );

#ifdef __SWITCH__
    romfsExit();
#endif

    return ret;
}

