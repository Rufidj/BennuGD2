# BennuGD2 para PS Vita (VitaSDK + vitaGL). Proyecto aparte: no toca los CMake ni las salidas de las demas plataformas.
#   vita/build.sh        -> build/vita/bin/bgdi.self (y el .elf)
cmake_minimum_required(VERSION 3.13)
project(bennugd2_vita C CXX)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

get_filename_component(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(M "${ROOT}/modules")
set(GPU "${ROOT}/vendor/sdl-gpu")
set(DEPS "${CMAKE_BINARY_DIR}/deps")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

option(VITA_JOLT "fisica Jolt" ON)

# Modulos que entran en la version Vita
set(VITA_MODULES libbggfx libbggpu libbginput libbgload libbgsound libsdlhandler
    libmod_debug libmod_gfx libmod_input libmod_misc libmod_sound libmod_3d libmod_net)

# -fno-short-enums: en ARM EABI un enum ocupa lo justo (1 byte); el .dcb (y bgdc) los espera de 4 bytes
# -O3: el juego va limitado por CPU. -fno-optimize-sibling-calls en TODO: ver la comprobacion de vita/build.sh
add_compile_options(-O3 -fno-optimize-sibling-calls -fno-strict-aliasing -mcpu=cortex-a9 -mfpu=neon -fno-short-enums
    "$<$<COMPILE_LANGUAGE:C>:-Wno-incompatible-pointer-types;-Wno-int-conversion;-Wno-implicit-function-declaration;-include;${CMAKE_CURRENT_SOURCE_DIR}/include/vita_compat.h>")
add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:-include;${CMAKE_CURRENT_SOURCE_DIR}/include/vita_jolt_compat.h>")
add_compile_definitions(__STATIC__ USE_SDL2_GPU=1 VERSION="2.0.0" __vita__ BGD_VITA)

include_directories(
    ${CMAKE_BINARY_DIR}/gen/core/include      # fake_dl.h propio (tiene que ir antes que core/include)
    ${CMAKE_BINARY_DIR}/gen/modules/libmod_video
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${ROOT}/core/include ${ROOT}/core/bgdrtm ${ROOT}/core/bgdi ${GPU}/include ${ROOT}/vendor/theoraplay
    $ENV{VITASDK}/arm-vita-eabi/include/SDL2 $ENV{VITASDK}/arm-vita-eabi/include/freetype2)
foreach(mod ${VITA_MODULES})
    include_directories(${M}/${mod})
endforeach()

# ---- sdl-gpu sobre vitaGL (GLES 2) ----
add_library(sdlgpu STATIC
    ${GPU}/src/SDL_gpu.c ${GPU}/src/SDL_gpu_matrix.c ${GPU}/src/SDL_gpu_renderer.c ${GPU}/src/SDL_gpu_shapes.c
    ${GPU}/src/renderer_GLES_2.c
    ${GPU}/src/externals/stb_image/stb_image.c ${GPU}/src/externals/stb_image_write/stb_image_write.c)
target_compile_definitions(sdlgpu PRIVATE VITA SDL_GPU_DISABLE_OPENGL SDL_GPU_DISABLE_GLES_1 SDL_GPU_DISABLE_GLES_3)
target_include_directories(sdlgpu PRIVATE ${GPU}/src/externals/stb_image ${GPU}/src/externals/stb_image_write)

# ---- nucleo ----
file(GLOB CORE_SRC ${ROOT}/core/bgdrtm/*.c ${ROOT}/core/common/*.c)
add_library(bgdrtm STATIC ${CORE_SRC})
target_compile_definitions(bgdrtm PRIVATE __BGDRTM__)

# ---- modulos ----
set(MODLIBS)
foreach(mod ${VITA_MODULES})
    if(mod STREQUAL "libmod_3d")
        continue()                                                          # aparte, abajo
    endif()
    string(REGEX REPLACE "^lib" "" name ${mod})
    file(GLOB SRC ${M}/${mod}/*.c)
    if(mod STREQUAL "libbggfx")
        list(FILTER SRC EXCLUDE REGEX "(g_font_ttf_stub|g_media_theora)\\.c$")     # TTF real, Theora de pega
    endif()
    add_library(${name} STATIC ${SRC})
    string(TOUPPER ${mod} upper)
    target_compile_definitions(${name} PRIVATE __${upper})
    list(APPEND MODLIBS ${name})
endforeach()
target_compile_definitions(bggfx PRIVATE __LIBBGFGX)

# ---- libmod_3d (+ Jolt) ----
file(READ ${M}/libmod_3d/CMakeLists.txt T)
string(REGEX MATCH "set\\(SOURCES_LIBMOD_3D[^)]*\\)" T "${T}")
string(REGEX MATCHALL "[A-Za-z0-9_]+\\.c" NAMES "${T}")
set(SRC3D ${CMAKE_CURRENT_SOURCE_DIR}/gl_vita.c)
foreach(f ${NAMES})
    list(APPEND SRC3D ${M}/libmod_3d/${f})
endforeach()
set_source_files_properties(${M}/libmod_3d/libmod_3d_shader.c ${M}/libmod_3d/libmod_3d_fsr.c
    ${M}/libmod_3d/libmod_3d_smaa.c ${M}/libmod_3d/third_party/ufbx.c PROPERTIES LANGUAGE CXX)
if(VITA_JOLT)
    list(APPEND SRC3D ${M}/libmod_3d/libmod_3d_jolt.cpp)
    foreach(o TARGET_UNIT_TESTS TARGET_HELLO_WORLD TARGET_PERFORMANCE_TEST TARGET_SAMPLES TARGET_VIEWER JPH_USE_VK JPH_USE_DX12 INTERPROCEDURAL_OPTIMIZATION)
        set(${o} OFF CACHE BOOL "" FORCE)
    endforeach()
    add_subdirectory(${M}/libmod_3d/third_party/jolt/Build ${CMAKE_BINARY_DIR}/jolt EXCLUDE_FROM_ALL)
endif()
add_library(mod_3d STATIC ${SRC3D})
target_include_directories(mod_3d BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_definitions(mod_3d PRIVATE __LIBMOD_3D)
set_target_properties(mod_3d PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
if(VITA_JOLT)
    target_compile_definitions(mod_3d PRIVATE USE_JOLT)
    target_link_libraries(mod_3d Jolt)
endif()
list(APPEND MODLIBS mod_3d)

# ---- libmod_video de pega (generado por build.sh) ----
add_library(mod_video STATIC ${CMAKE_BINARY_DIR}/gen/modules/libmod_video/video_stub.c)
list(APPEND MODLIBS mod_video)

# ---- bgdi: su main() pasa a llamarse bgdi_main; el de verdad esta en vita_main.c ----
file(GLOB BGDI_SRC ${ROOT}/core/bgdi/main.c)
# sin llamadas de cola: un "b.w" de Thumb a una funcion del sistema hace que ld meta un salto ABSOLUTO que no se reubica
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/medir_vita.c ${CMAKE_CURRENT_SOURCE_DIR}/vita_main.c ${CMAKE_CURRENT_SOURCE_DIR}/log_vita.c PROPERTIES COMPILE_OPTIONS -fno-optimize-sibling-calls)
add_executable(bgdi ${BGDI_SRC} ${CMAKE_CURRENT_SOURCE_DIR}/vita_main.c ${CMAKE_CURRENT_SOURCE_DIR}/medir_vita.c ${CMAKE_CURRENT_SOURCE_DIR}/log_vita.c ${CMAKE_CURRENT_SOURCE_DIR}/vita_stubs.c)
set_source_files_properties(${ROOT}/core/bgdi/main.c PROPERTIES COMPILE_DEFINITIONS "main=bgdi_main")
target_compile_definitions(bgdi PRIVATE __BGDI__)
target_link_libraries(bgdi -Wl,--start-group ${MODLIBS} bgdrtm sdlgpu -Wl,--end-group
    SDL2_mixer SDL2_image SDL2
    ${DEPS}/lib/libvitaGL.a vitashark SceShaccCgExt SceShaccCg_stub mathneon taihen_stub SceKernelDmacMgr_stub
    freetype harfbuzz freetype png16 jpeg webpdemux webp sharpyuv
    xmp-lite modplug mpg123 opusfile opus FLAC vorbisfile vorbis ogg z bz2
    SceGxm_stub SceDisplay_stub SceCtrl_stub SceAppMgr_stub SceAppUtil_stub SceAudio_stub SceAudioIn_stub SceSysmodule_stub
    SceIofilemgr_stub SceCommonDialog_stub SceTouch_stub SceHid_stub SceMotion_stub ScePower_stub SceProcessmgr_stub
    SceNet_stub SceNetCtl_stub SceLibKernel_stub SceRtc_stub SceIme_stub SceVshBridge_stub
    stdc++ m)
# --pic-veneer: cuando un salto no llega (ejecutable > 4 MB) ld mete un trampolin; que sea relativo y no una direccion fija
target_link_options(bgdi PRIVATE -Wl,--pic-veneer -Wl,--wrap=calloc -Wl,--wrap=printf -Wl,--wrap=vprintf -Wl,--wrap=puts -Wl,--wrap=putchar -Wl,--wrap=glShaderSource -Wl,--wrap=glCompileShader -Wl,--wrap=glAttachShader -Wl,--wrap=glLinkProgram -Wl,--wrap=vglSwapBuffers -Wl,--wrap=g3d_char_update -Wl,--wrap=_write_r -Wl,--wrap=glDrawArrays -Wl,--wrap=glDrawElements -Wl,--wrap=glClear -Wl,--wrap=glBindFramebuffer -Wl,--wrap=glFinish -Wl,--wrap=glReadPixels -Wl,--wrap=glTexImage2D -Wl,--wrap=glTexSubImage2D -Wl,--wrap=glBufferData -Wl,--wrap=glBufferSubData -Wl,--wrap=sceGxmBeginScene -Wl,--wrap=sceGxmFinish -Wl,--wrap=sceGxmNotificationWait -Wl,--wrap=sceGxmDisplayQueueAddEntry -Wl,--wrap=SDL_Delay -Wl,--wrap=g3d_model_animate -Wl,--wrap=g3d_model_pose_apply -Wl,--wrap=g3d_model_animate_blend -Wl,--wrap=g3d_weather_frame -Wl,--wrap=g3d_renderer_shadow_pass -Wl,--wrap=sceKernelWaitSema -Wl,--wrap=sceKernelWaitEventFlag -Wl,--wrap=sceKernelDelayThread -Wl,--wrap=sceKernelLockLwMutex -Wl,--wrap=sceKernelLockMutex -Wl,--wrap=sceKernelWaitLwCond -Wl,--wrap=sceKernelWaitCond -Wl,--wrap=sceDisplayWaitVblankStartMulti -Wl,--wrap=sceGxmEndScene -Wl,--wrap=sceGxmDraw -Wl,--wrap=sceGxmReserveVertexDefaultUniformBuffer -Wl,--wrap=sceGxmReserveFragmentDefaultUniformBuffer)
