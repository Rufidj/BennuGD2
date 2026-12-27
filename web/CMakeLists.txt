# BennuGD2 para navegador (Emscripten). Proyecto aparte: no toca los CMake ni las salidas de las demas plataformas.
#   web/build.sh        -> build/wasm/bin/bgdi.{js,wasm,html}
cmake_minimum_required(VERSION 3.13)
project(bennugd2_web C CXX)

get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(M "${ROOT}/modules")
set(GPU "${ROOT}/vendor/sdl-gpu")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# Modulos que entran en la version web
set(WEB_MODULES libbggfx libbggpu libbginput libbgload libbgsound libsdlhandler
    libmod_debug libmod_gfx libmod_input libmod_misc libmod_sound libmod_3d libmod_net)

set(PORTS -sUSE_SDL=2 -sUSE_SDL_IMAGE=2 -sUSE_SDL_MIXER=2 -sUSE_ZLIB=1 -sUSE_FREETYPE=1
    "-sSDL2_IMAGE_FORMATS=[\"png\",\"jpg\"]" "-sSDL2_MIXER_FORMATS=[\"ogg\",\"wav\"]")
add_compile_options(${PORTS} -O2 -fno-strict-aliasing -Wno-incompatible-function-pointer-types -Wno-int-conversion)
add_compile_definitions(__STATIC__ USE_SDL2_GPU=1 VERSION="2.0.0")

include_directories(
    ${CMAKE_BINARY_DIR}/gen/core/include      # fake_dl.h propio de la web (tiene que ir antes que core/include)
    ${CMAKE_BINARY_DIR}/gen/modules/libmod_video
    ${ROOT}/core/include ${ROOT}/core/bgdrtm ${ROOT}/core/bgdi ${GPU}/include ${ROOT}/vendor/theoraplay)
foreach(mod ${WEB_MODULES})
    include_directories(${M}/${mod})
endforeach()

# ---- sdl-gpu sobre GLES 2/3 (WebGL 1/2) ----
add_library(sdlgpu STATIC
    ${GPU}/src/SDL_gpu.c ${GPU}/src/SDL_gpu_matrix.c ${GPU}/src/SDL_gpu_renderer.c ${GPU}/src/SDL_gpu_shapes.c
    ${GPU}/src/renderer_GLES_2.c ${GPU}/src/renderer_GLES_3.c
    ${GPU}/src/renderer_OpenGL_1_BASE.c ${GPU}/src/renderer_OpenGL_1.c ${GPU}/src/renderer_OpenGL_2.c
    ${GPU}/src/renderer_OpenGL_3.c ${GPU}/src/renderer_OpenGL_4.c ${GPU}/src/renderer_GLES_1.c
    ${GPU}/src/externals/stb_image/stb_image.c ${GPU}/src/externals/stb_image_write/stb_image_write.c)
target_compile_definitions(sdlgpu PRIVATE SDL_GPU_DISABLE_OPENGL SDL_GPU_DISABLE_GLES_1)
target_include_directories(sdlgpu PRIVATE ${GPU}/src/externals/stb_image ${GPU}/src/externals/stb_image_write)

# ---- nucleo ----
file(GLOB CORE_SRC ${ROOT}/core/bgdrtm/*.c ${ROOT}/core/common/*.c)
add_library(bgdrtm STATIC ${CORE_SRC})
target_compile_definitions(bgdrtm PRIVATE __BGDRTM__)

# ---- modulos ----
set(MODLIBS)
foreach(mod ${WEB_MODULES})
    if(mod STREQUAL "libmod_3d")
        continue()                                                          # aparte, abajo
    endif()
    string(REGEX REPLACE "^lib" "" name ${mod})
    file(GLOB SRC ${M}/${mod}/*.c)
    if(mod STREQUAL "libbggfx")
        list(FILTER SRC EXCLUDE REGEX "(g_font_ttf_stub|g_media_theora)\\.c$")     # TTF real, Theora de pega
    endif()
    if(mod STREQUAL "libbgsound")
        list(FILTER SRC EXCLUDE REGEX "/libbgsound\\.c$")                   # sonido: lo reproduce el navegador (WebAudio y <audio>),
        list(APPEND SRC ${CMAKE_CURRENT_SOURCE_DIR}/sound_web.c)            # no SDL_mixer en el hilo principal
    endif()
    if(mod STREQUAL "libmod_net")
        list(FILTER SRC EXCLUDE REGEX "/(net|voice)\\.c$")                  # red por WebSocket y voz por WebAudio
        list(APPEND SRC ${CMAKE_CURRENT_SOURCE_DIR}/net_web.c)
        if(EXISTS "${ROOT}/vendor/opus/wasm/lib/libopus.a")                 # web/build_opus.sh
            list(APPEND SRC ${CMAKE_CURRENT_SOURCE_DIR}/voice_web.c)
        else()
            message(WARNING "sin vendor/opus/wasm: la web va sin chat de voz (web/build_opus.sh)")
            list(APPEND SRC ${M}/libmod_net/voice.c)
        endif()
    endif()
    add_library(${name} STATIC ${SRC})
    string(TOUPPER ${mod} upper)
    target_compile_definitions(${name} PRIVATE __${upper})
    list(APPEND MODLIBS ${name})
endforeach()
target_compile_definitions(bggfx PRIVATE __LIBBGFGX)

if(EXISTS "${ROOT}/vendor/opus/wasm/lib/libopus.a")
    target_include_directories(mod_net PRIVATE ${ROOT}/vendor/opus/wasm/include/opus)
    target_link_libraries(mod_net PUBLIC ${ROOT}/vendor/opus/wasm/lib/libopus.a)
endif()

# ---- libmod_3d + Jolt ----
include(${M}/libmod_3d/libmod_3d_sources.cmake)                            # la misma lista que PC (BGD2 y BGD3)
set(SRC3D ${M}/libmod_3d/src/libmod_3d_jolt.cpp ${CMAKE_CURRENT_SOURCE_DIR}/gl_web.c)
foreach(f ${SOURCES_LIBMOD_3D})
    list(APPEND SRC3D ${M}/libmod_3d/${f})
endforeach()
set_source_files_properties(${M}/libmod_3d/src/libmod_3d_shader.c ${M}/libmod_3d/src/libmod_3d_fsr.c
    ${M}/libmod_3d/src/libmod_3d_smaa.c ${M}/libmod_3d/third_party/ufbx.c PROPERTIES LANGUAGE CXX)
foreach(o TARGET_UNIT_TESTS TARGET_HELLO_WORLD TARGET_PERFORMANCE_TEST TARGET_SAMPLES TARGET_VIEWER JPH_USE_VK JPH_USE_DX12 INTERPROCEDURAL_OPTIMIZATION)
    set(${o} OFF CACHE BOOL "" FORCE)
endforeach()
add_subdirectory(${M}/libmod_3d/third_party/jolt/Build ${CMAKE_BINARY_DIR}/jolt EXCLUDE_FROM_ALL)
add_library(mod_3d STATIC ${SRC3D})
target_include_directories(mod_3d BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_definitions(mod_3d PRIVATE __LIBMOD_3D USE_JOLT)
set_target_properties(mod_3d PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_link_libraries(mod_3d Jolt)
list(APPEND MODLIBS mod_3d)

# ---- libmod_video de pega (generado por build.sh) ----
add_library(mod_video STATIC ${CMAKE_BINARY_DIR}/gen/modules/libmod_video/video_stub.c)
list(APPEND MODLIBS mod_video)

file(GLOB BGDI_SRC ${ROOT}/core/bgdi/*.c)
add_executable(bgdi ${BGDI_SRC})
target_compile_definitions(bgdi PRIVATE __BGDI__)
# las librerias se necesitan unas a otras: se repiten para que el enlazador resuelva en cualquier orden
target_link_libraries(bgdi -Wl,--start-group ${MODLIBS} bgdrtm sdlgpu -Wl,--end-group)
target_link_options(bgdi PRIVATE ${PORTS} -Wl,--wrap=glShaderSource -Wl,--wrap=glTexImage2D -Wl,--wrap=glEnable -Wl,--wrap=glDisable
    -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sFULL_ES3=1
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=256MB -sMAXIMUM_MEMORY=4GB -sSTACK_SIZE=5MB
    -sASYNCIFY=1 -sASYNCIFY_STACK_SIZE=1048576
    -sFORCE_FILESYSTEM=1 -sEXIT_RUNTIME=0 -lidbfs.js
    "-sEXPORTED_RUNTIME_METHODS=[\"FS\",\"callMain\",\"ENV\"]"
    --shell-file ${CMAKE_CURRENT_SOURCE_DIR}/shell.html)
set_target_properties(bgdi PROPERTIES SUFFIX ".html" LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shell.html)

option(BGD_NOMBRES "nombres de funcion en el .wasm (perfiles)" OFF)
if(BGD_NOMBRES)
    target_link_options(bgdi PRIVATE --profiling-funcs)
endif()
option(BGD_GLDEBUG "avisar de framebuffers incompletos" OFF)
if(BGD_GLDEBUG)
    target_compile_definitions(mod_3d PRIVATE BGD_GLDEBUG)
    target_link_options(bgdi PRIVATE -Wl,--wrap=glClear --profiling-funcs)
endif()
