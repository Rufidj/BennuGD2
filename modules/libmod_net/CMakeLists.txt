project(mod_net)


set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/build/${TARGET}/bin/")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/build/${TARGET}/bin/")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/build/${TARGET}/bin/")

set(CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/cmake/Modules)

find_package(SDL2 REQUIRED)

add_definitions(${EXTRA_CFLAGS})

include_directories(${SDL2_INCLUDE_DIR} ${SDL2_INCLUDE_DIRS} ${CMAKE_SOURCE_DIR}/core/include ${CMAKE_SOURCE_DIR}/core/bgdrtm ${CMAKE_SOURCE_DIR}/modules/libmod_net ${INCLUDE_DIRECTORIES})

file(GLOB SOURCES_LIBMOD_net
     "${CMAKE_SOURCE_DIR}/modules/libmod_net/*.c"
     )

# chat de voz: Opus estatico (vendor/opus/<plataforma>) solo en PC; en el resto las funciones NET_VOICE_* quedan vacias
set(OPUS_DIR "")
if(WIN32)
    set(OPUS_DIR "${CMAKE_SOURCE_DIR}/vendor/opus/win")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64" AND NOT PS3_PPU AND NOT SWITCH AND NOT ANDROID)
    set(OPUS_DIR "${CMAKE_SOURCE_DIR}/vendor/opus/linux")
endif()
if(OPUS_DIR AND EXISTS "${OPUS_DIR}/lib/libopus.a")
    add_definitions(-DHAVE_OPUS_VOICE)
    include_directories(${OPUS_DIR}/include/opus ${OPUS_DIR}/include)
endif()

add_library(mod_net ${LIBRARY_BUILD_TYPE} ${SOURCES_LIBMOD_net})

# PSL1GHT: network header for PS3
if(PS3_PPU)
    target_include_directories(mod_net PRIVATE
        "$ENV{PSL1GHT}/ppu/include"
    )
endif()

target_link_libraries(mod_net ${SDL2_LIBRARY} ${SDL2_LIBRARIES} -L${CMAKE_SOURCE_DIR}/bin bgdrtm)
if (WIN32)
    add_definitions(-D_WIN32_WINNT=0x0600)
    target_link_libraries(mod_net ws2_32)
endif()
if (SWITCH)
    target_link_libraries(mod_net nx)
endif()

if(OPUS_DIR AND EXISTS "${OPUS_DIR}/lib/libopus.a")
    target_link_libraries(mod_net ${OPUS_DIR}/lib/libopus.a m)
endif()
