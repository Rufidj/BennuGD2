project(bggpu)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/build/${TARGET}/bin/")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/build/${TARGET}/bin/")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/build/${TARGET}/bin/")

set(CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/cmake/Modules)

# Capa grafica de BennuGD2 (no es un modulo del lenguaje): todo lo que depende de la API grafica. libbggfx solo habla con
# SDL_gpu y con bggpu.h; aqui viven el RHI (g_rhi.c, que usa tambien libmod_3d), el backend Vulkan del RHI y el renderer de
# SDL_gpu sobre el (vulkan/).
# Vulkan en PC: -DG3D_VULKAN=ON (build.sh lo pone en Linux y Windows). Se carga en ejecucion con volk, asi que no hace falta
# tenerlo instalado para compilar ni para arrancar (sin el, se usa OpenGL). PS5: -DG3D_VK_PS5=ON (RADV va enlazado en el titulo).

find_package(SDL2 REQUIRED)
find_package(SDL_GPU REQUIRED)

add_definitions(${EXTRA_CFLAGS})

option(G3D_VULKAN "Backend Vulkan (RHI) en PC" OFF)
set(BGGPU_VK FALSE)
if(G3D_VK_PS5 AND PROSPERO)
    add_definitions(-DG3D_HAVE_VULKAN -DG3D_VK_PS5)
    set(BGGPU_VK TRUE)
elseif(G3D_VULKAN AND NOT PROSPERO AND NOT EMSCRIPTEN AND NOT ANDROID AND NOT APPLE AND NOT VITA)
    add_definitions(-DG3D_HAVE_VULKAN)
    set(BGGPU_VK TRUE)
endif()

include_directories(${SDL2_INCLUDE_DIR} ${SDL2_INCLUDE_DIRS} ${SDL_GPU_INCLUDE_DIR} ${INCLUDE_DIRECTORIES} ${CMAKE_SOURCE_DIR}/modules/libbggpu)
if(PROSPERO)
    include_directories(${PS5_OPENGL_SDK_ROOT}/include)
endif()
if(BGGPU_VK)
    include_directories(${CMAKE_SOURCE_DIR}/vendor/vulkan)
endif()

set(SOURCES_LIBBGGPU
    "${CMAKE_SOURCE_DIR}/modules/libbggpu/bggpu.c"
    "${CMAKE_SOURCE_DIR}/modules/libbggpu/g_rhi.c")
if(BGGPU_VK)
    list(APPEND SOURCES_LIBBGGPU
         "${CMAKE_SOURCE_DIR}/modules/libbggpu/vulkan/g_rhi_vk.c"
         "${CMAKE_SOURCE_DIR}/modules/libbggpu/vulkan/g_gpu_vk.c"
         "${CMAKE_SOURCE_DIR}/vendor/vulkan/volk.c")
endif()

if(MINGW)
    set(OGL_LIB -lopengl32)
elseif(APPLE)
    set(OGL_LIB -L$ENV{SDKROOT}/System/Library/Frameworks/OpenGL.framework/Libraries/ -lGL)
elseif(ANDROID)
    add_definitions(-D__ANDROID__ -DUSE_GLES2)
    set(OGL_LIB GLESv2)
elseif(NOT PROSPERO)
    find_package(OpenGL)
    if(OPENGL_gl_LIBRARY)
        set(OGL_LIB ${OPENGL_gl_LIBRARY})
    endif()
endif()

add_library(bggpu ${LIBRARY_BUILD_TYPE} ${SOURCES_LIBBGGPU})

if(PROSPERO)
    target_link_libraries(bggpu ${SDL2_LIBRARY} ${SDL_GPU_LIBRARY})
else()
    target_link_libraries(bggpu ${SDL2_LIBRARY} ${SDL2_LIBRARIES} ${SDL_GPU_LIBRARY} ${OGL_LIB})
endif()
if(BGGPU_VK AND NOT PROSPERO)
    target_link_libraries(bggpu ${CMAKE_DL_LIBS})   # volk.c (dlopen en Linux)
endif()
if(BGGPU_VK AND NOT PROSPERO)
    # en PC, un shader sin su SPIR-V se convierte en el momento con este script (si existe y hay python3 + glslangValidator)
    target_compile_definitions(bggpu PRIVATE BGD_GLSL2SPV="${CMAKE_SOURCE_DIR}/modules/libmod_3d/tools/rhi_vk/glsl2spv.py")
endif()
