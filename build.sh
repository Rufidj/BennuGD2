#!/bin/bash

show_help() {
    echo "usage:"
    echo "    $0 [windows|windows32|linux|linux32|switch|webos|rpi|rpi32|macosx|ps3|ps5] [debug] [clean] [packages] [use_sdl2|use_sdl2_gpu] [verbose] [static] [one-job]"
    echo "    ps5: set PS5_TITLE_ID, PS5_TITLE_NAME, PS5_SCE_SYS (+ PS5_DCB, PS5_ASSETS, PS5_OUT) to also build the eboot and the title folder"
    exit 1
}

fix_install_name() {
    directory=$1
    find "$directory" -type f -print0 | while IFS= read -r -d '' file; do
        if [[ $(file "$file") == *"Mach-O"* ]]; then
            paths=$(x86_64-apple-darwin14-otool -l "$file" | grep -E '(/opt/local/lib|@rpath)' | awk '{print $2}')
            while IFS= read -r path; do
                if [[ "$path" == *"@rpath/SDL2_gpu.framework/Versions/A/SDL2_gpu"* ]]; then
                    x86_64-apple-darwin14-install_name_tool -change "$path" "@executable_path/../Frameworks/SDL2_gpu" "$file"
                elif [[ "$path" == *"/opt/local/lib"* ]]; then
                    x86_64-apple-darwin14-install_name_tool -change "$path" "@executable_path/../Libraries$(echo "$path" | sed 's,/opt/local/lib,,')" "$file"
                elif [[ "$path" == *@rpath* ]]; then
                    x86_64-apple-darwin14-install_name_tool -change "$path" "@executable_path/$(basename "$path")" "$file"
                fi
            done <<< "$paths"
        fi
    done
}

# Function to copy dependencies recursively
copy_dependencies() {
    # Get the dependencies of the target file using otool -L
    for dylib in $(x86_64-apple-darwin14-otool -L $* | grep -v : | sort -u | awk '{print $1}')
    do
        # Only process if the dependency starts with /opt/local/lib/
        if [[ "$dylib" == /opt/local/lib/* ]]; then
            # Search for the file in the macports pkg directory
            found_dylib=$(find $SDKROOT/../../macports/pkgs/ -name $(basename "$dylib") 2>/dev/null | head -n 1)

            # If the file is found, copy it and process its dependencies recursively
            if [ -n "$found_dylib" ]; then
                target_lib_path="packages/$app.app/Contents/Libraries/$(basename "$found_dylib")"

                if [ ! -f "$target_lib_path" ]; then
                    echo "Copying $found_dylib to $target_lib_path"
                    cp -f "$found_dylib" "$target_lib_path"

                    # Recursively check and copy dependencies for the copied dylib
                    copy_dependencies "$target_lib_path"
                fi
            else
                echo "Warning: Could not find $dylib in $SDKROOT/../../macports/pkgs/"
            fi
        fi
    done
}

build_app() {
    app=$1
    mkdir -p packages/$app.app/Contents/Frameworks
    mkdir -p packages/$app.app/Contents/Libraries
    mkdir -p packages/$app.app/Contents/MacOS

    cp -f dependencies/x86_64-apple-darwin14/SDL2_gpu.framework/Versions/Current/SDL2_gpu packages/$app.app/Contents/Frameworks
    cp -f build/x86_64-apple-darwin14/bin/*.dylib build/x86_64-apple-darwin14/bin/$app packages/$app.app/Contents/MacOS

    # Recursively copy dependencies for the main ELF executable
    copy_dependencies "build/x86_64-apple-darwin14/bin/$app" "build/x86_64-apple-darwin14/bin/*.dylib"

    echo "<?xml version=\"1.0\" encoding=\"UTF-8\"?>
<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">
<plist version=\"1.0\">
<dict>
    <key>CFBundleDevelopmentRegion</key>
    <string>en</string>
    <key>CFBundleExecutable</key>
    <string>$app</string>
    <key>CFBundleIdentifier</key>
    <string>com.bgd2.$app</string>
    <key>CFBundleInfoDictionaryVersion</key>
    <string>6.0</string>
    <key>CFBundleName</key>
    <string>$app</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleShortVersionString</key>
    <string>1.0</string>
    <key>CFBundleSignature</key>
    <string>????</string>
    <key>CFBundleVersion</key>
    <string>1</string>
</dict>
</plist>
" > packages/$app.app/Contents/Info.plist

    cd packages

    fix_install_name "$app.app/Contents/Frameworks"
    fix_install_name "$app.app/Contents/Libraries"
    fix_install_name "$app.app/Contents/MacOS"

    tar -zcvf x86_64-apple-darwin14-$app-$(date +"%Y-%m-%d").app.tgz $app.app/*

    rm -Rf $app.app

    cd -
}

# Function to search for the library in the given paths
search_lib() {
    local -n result=$1
    local paths=("${!2}")

    # Initialize the result
    result=""

    # Iterate through the list of paths and search for the library
    for path in "${paths[@]}"; do
        # Search for the corresponding library in the path
        result=$(find "${path}" -name "$4" 2>/dev/null)

        # If the library is found, assign the result and exit the loop
        if [[ -n "${result}" ]]; then
            break
        fi
    done
}


build_target() {
    local BUILD_TYPE=Release
    local STATIC_ENABLED=0
    local LIBRARY_BUILD_TYPE=SHARED
    local USE_SDL2=0
    local USE_SDL2_GPU=1
    local EXTRA_CFLAGS=
    local MISC_FLAGS=
    local ONE_JOB=0

    args=$@

    for i in $args
    do
        case $i in
            use_sdl2)
                USE_SDL2=1
                USE_SDL2_GPU=0
                ;;

            use_sdl2_gpu)
                USE_SDL2=0
                USE_SDL2_GPU=1
                ;;

            windows|win)
                TARGET=x86_64-w64-mingw32
                COMPILER="-MINGW"
                SDL2GPUDIR="../../vendor/sdl-gpu/build/$ENV{TARGET}"
                if [ "$MSYSTEM" = "" ]; then
                    # linux
                    CMAKE_EXTRA="-DCMAKE_TOOLCHAIN_FILE=cmake/Toolchains/Toolchain-cross-mingw32-linux.cmake -DSDL2_INCLUDE_DIR=/usr/${TARGET}/include/SDL2"
                fi
                ;;

            ps5|prospero)
                # PS5 (Prospero): cross-compiled with the prospero-clang18 wrapper and
                # sysroot from ../ps5-opengl/native-app-boilerplate (the same toolchain
                # that builds the known-good triangle/BennuGD2 test titles there). Only
                # produces .a archives + the bgdi executable object for now - packaging
                # into a signed eboot is still native-app-boilerplate's `make app`, same
                # as every hand-built PS5 test so far.
                TARGET=x86_64-sie-ps5
                [ -n "$PS5_VK" ] && TARGET=x86_64-sie-ps5-vk   # PS5_VK=1: variante con el backend Vulkan del RHI (otro directorio de build)
                COMPILER=""
                STATIC_ENABLED=1 # force STATIC, same as switch/ps3
                USE_SDL2=0
                USE_SDL2_GPU=1 # vendor/sdl-gpu/build/x86_64-sie-ps5 (built once, see its own
                                # README note below) - the real 2D renderer, matching what
                                # already runs on-console today.
                PS5_OPENGL_ROOT="${PS5_OPENGL_ROOT:-/home/ruben/Escritorio/ps5-opengl}"
                # PacBrew sysroot prefix: FFmpeg (libmod_video) and libogg/libvorbis/libtheoradec (Theora in libbggfx)
                PS5_PACBREW_PREFIX="${PS5_PACBREW_PREFIX:-/home/ruben/ps5-payload-sdk-pacbrew/target/user/homebrew}"
                CMAKE_EXTRA="-DCMAKE_TOOLCHAIN_FILE=cmake/Toolchains/ps5.cmake -DBUILD_TARGET=interpreter -DPROSPERO=ON ${PS5_VK:+-DG3D_VK_PS5=ON} \
                    -DZLIB_INCLUDE_DIR=${PWD}/vendor/ps5/include -DZLIB_LIBRARY=${PWD}/vendor/ps5/lib/libz.a \
                    -DSDL2_INCLUDE_DIR=${PS5_OPENGL_ROOT}/native-app-boilerplate/vendor/sdl2-real/include/SDL2 \
                    -DSDL2_LIBRARY=${PS5_OPENGL_ROOT}/ps5-opengl/build/native-sdl2-audio/sdk/lib/libSDL2.a \
                    -DSDL2_IMAGE_INCLUDE_DIR=${PWD}/vendor/ps5/include -DSDL2_IMAGE_LIBRARY=${PWD}/vendor/ps5/lib/libSDL2_image.a \
                    -DSDLMIXER_INCLUDE_DIR=${PS5_OPENGL_ROOT}/integration/sdl2_mixer/include -DSDLMIXER_LIBRARY=${PS5_OPENGL_ROOT}/integration/sdl2_mixer/libSDL2_mixer.a \
                    -DSDL2_mixer_INCLUDE_DIRS=${PS5_OPENGL_ROOT}/integration/sdl2_mixer/include -DSDL2_mixer_LIBRARIES=${PS5_OPENGL_ROOT}/integration/sdl2_mixer/libSDL2_mixer.a \
                    -DPS5_PACBREW_PREFIX=${PS5_PACBREW_PREFIX} \
                    -DFFMPEG_INCLUDE_DIRS=${PS5_PACBREW_PREFIX}/include \
                    -DFFMPEG_LIBRARIES=${PS5_PACBREW_PREFIX}/lib/libavformat.a;${PS5_PACBREW_PREFIX}/lib/libavcodec.a;${PS5_PACBREW_PREFIX}/lib/libswscale.a;${PS5_PACBREW_PREFIX}/lib/libswresample.a;${PS5_PACBREW_PREFIX}/lib/libavutil.a \
                    -DPS5_OPENGL_SDK_ROOT=${PS5_OPENGL_ROOT}/native-app-boilerplate/vendor/ps5-opengl-sdk \
                    -DSDL_GPU_INCLUDE_DIR=${PWD}/vendor/sdl-gpu/include -DSDL_GPU_LIBRARY=${PWD}/vendor/sdl-gpu/build/x86_64-sie-ps5/SDL_gpu/lib/libSDL2_gpu.a"
                # zlib.h (and anything else under vendor/ps5/include) isn't found via any
                # default system path on this cross sysroot - every module needs it, same
                # mechanism the "switch" case above uses for $DEVKITPRO's headers. Some
                # modules #include <SDL.h>, others #include <SDL2/SDL.h> - add the parent
                # of the SDL2 include dir too so both spellings resolve.
                INCLUDE_DIRECTORIES="${PWD}/vendor/ps5/include;${PS5_OPENGL_ROOT}/native-app-boilerplate/vendor/sdl2-real/include"
                export INCLUDE_DIRECTORIES
                # bgdrtm's own target_link_libraries(bgdrtm -lz ...) only names "-lz" -
                # give the linker somewhere to actually find it.
                CMAKE_EXTRA="$CMAKE_EXTRA -DCMAKE_EXE_LINKER_FLAGS=-L${PWD}/vendor/ps5/lib"
                ;;

            switch)
                TARGET=aarch64-none-elf
                COMPILER=""
                SDL2GPUDIR="../../vendor/sdl-gpu/build/$ENV{TARGET}"
                STATIC_ENABLED=1 # force STATIC
                EXCLUDE_FAKEDL_MODULES="libmod_3d"   # no 3D on the Switch build (Jolt has no aarch64-none-elf platform)
                if [ "$MSYSTEM" = "" ]; then
                    # linux
                    SW_LIBS="$DEVKITPRO/portlibs/switch/lib"
                    # devkitPro's FFmpeg is built without the https/crypto/data protocols: vendor/switch/ffmpeg holds one rebuilt with them
                    # (same 7.1 + devkitPro patches and options, see vendor/switch/ffmpeg/build_ff.sh)
                    FF_INC="$DEVKITPRO/portlibs/switch/include"; FF_LIBS="$SW_LIBS"
                    if [ -f "${PWD}/vendor/switch/ffmpeg/lib/libavformat.a" ]; then FF_INC="${PWD}/vendor/switch/ffmpeg/include"; FF_LIBS="${PWD}/vendor/switch/ffmpeg/lib"; fi
                    CMAKE_EXTRA="-DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/Switch.cmake -DBUILD_TARGET=interpreter -DSKIP_MODULES=libmod_3d \
                        -DSDL2_INCLUDE_DIR=$DEVKITPRO/portlibs/switch/include/SDL2 -DSDL2_LIBRARY=$SW_LIBS/libSDL2.a \
                        -DSDL2_IMAGE_INCLUDE_DIR=$DEVKITPRO/portlibs/switch/include/SDL2 -DSDL2_IMAGE_LIBRARY=$SW_LIBS/libSDL2_image.a \
                        -DSDLMIXER_INCLUDE_DIR=$DEVKITPRO/portlibs/switch/include/SDL2 -DSDLMIXER_LIBRARY=$SW_LIBS/libSDL2_mixer.a \
                        -DSDL_GPU_INCLUDE_DIR=${PWD}/vendor/sdl-gpu/include -DSDL_GPU_LIBRARY=${PWD}/vendor/sdl-gpu/build/aarch64-none-elf/SDL_gpu/lib/libSDL2_gpu.a \
                        -DFFMPEG_INCLUDE_DIRS=$FF_INC \
                        -DFFMPEG_LIBRARIES=$FF_LIBS/libavformat.a;$FF_LIBS/libavcodec.a;$FF_LIBS/libswscale.a;$FF_LIBS/libswresample.a;$FF_LIBS/libavutil.a;$SW_LIBS/libdav1d.a;$SW_LIBS/libbz2.a;$SW_LIBS/libz.a;$SW_LIBS/libmbedtls.a;$SW_LIBS/libmbedx509.a;$SW_LIBS/libmbedcrypto.a"
                fi
                INCLUDE_DIRECTORIES="$FF_INC;$DEVKITPRO/portlibs/switch/include/freetype2;$DEVKITPRO/portlibs/switch/include/SDL2;$DEVKITPRO/portlibs/switch/include;$DEVKITPRO/libnx/include;$DEVKITPRO/devkitA64/include"
                export INCLUDE_DIRECTORIES
                ;;

            webos)
                # LG webOS TV (ARM 32 bit, no root): openlgtv/buildroot-nc4 SDK, point WEBOS_SDK at the extracted (relocated) folder
                TARGET=arm-webos-linux-gnueabi
                COMPILER=""
                SDL2GPUDIR="../../vendor/sdl-gpu/build/$ENV{TARGET}"
                STATIC_ENABLED=1 # modules linked into bgdi, SDL2 etc. stay dynamic (the TV ships them)
                EXTRA_CFLAGS+=" -D__WEBOS__"
                EXCLUDE_FAKEDL_MODULES="libmod_3d"   # no 3D on the TV build
                WEBOS_SDK="${WEBOS_SDK:?set WEBOS_SDK to the arm-webos-linux-gnueabi_sdk-buildroot folder}"
                WEBOS_SR="$WEBOS_SDK/arm-webos-linux-gnueabi/sysroot/usr"
                # FFmpeg without video decoders (the TV decodes video in hardware): vendor/webos/ffmpeg/build_ff.sh
                FF_PRE="${PWD}/vendor/webos/ffmpeg/prefix"
                CMAKE_EXTRA="-DCMAKE_TOOLCHAIN_FILE=$WEBOS_SDK/share/buildroot/toolchainfile.cmake -DBUILD_TARGET=interpreter -DWEBOS=ON -DSKIP_MODULES=libmod_3d \
                    -DFFMPEG_INCLUDE_DIRS=$FF_PRE/include \
                    -DFFMPEG_LIBRARIES=$FF_PRE/lib/libavformat.a;$FF_PRE/lib/libavcodec.a;$FF_PRE/lib/libswscale.a;$FF_PRE/lib/libswresample.a;$FF_PRE/lib/libavutil.a;$WEBOS_SR/lib/libssl.a;$WEBOS_SR/lib/libcrypto.a;$WEBOS_SR/lib/libbz2.a;$WEBOS_SR/lib/libz.so \
                    -DSDL2_INCLUDE_DIR=$WEBOS_SR/include/SDL2 -DSDL2_LIBRARY=$WEBOS_SR/lib/libSDL2.so \
                    -DSDL2_IMAGE_INCLUDE_DIR=$WEBOS_SR/include/SDL2 -DSDL2_IMAGE_LIBRARY=$WEBOS_SR/lib/libSDL2_image.so \
                    -DSDLMIXER_INCLUDE_DIR=$WEBOS_SR/include/SDL2 -DSDLMIXER_LIBRARY=$WEBOS_SR/lib/libSDL2_mixer.so \
                    -DSDL_GPU_INCLUDE_DIR=${PWD}/vendor/sdl-gpu/include -DSDL_GPU_LIBRARY=${PWD}/vendor/sdl-gpu/build/arm-webos-linux-gnueabi/SDL_gpu/lib/libSDL2_gpu.a"
                INCLUDE_DIRECTORIES="$WEBOS_SR/include/libndl-media;$WEBOS_SR/include/SDL2;$WEBOS_SR/include/freetype2;$WEBOS_SR/include"
                export INCLUDE_DIRECTORIES
                ;;

            rpi|raspberry|rpi32|raspberry32)
                # rpi32: Raspberry Pi OS de 32 bits (armhf, ARMv7: Pi 2, 3, 4, Zero 2 W); contenedor con gcc-arm-linux-gnueabihf y librerias armhf
                if [[ "$i" == *32 ]]; then RPI_TRIPLE=arm-linux-gnueabihf; RPI_TC=rpi-armhf; else RPI_TRIPLE=aarch64-linux-gnu; RPI_TC=rpi-aarch64; fi
                # Raspberry Pi (Linux ARM64: Pi 3, 4, 5, Zero 2 W con el sistema de 64 bits). Se compila desde un PC x86_64 dentro del contenedor
                # docker/raspberry (Debian 11, compilador cruzado + librerias arm64), sin emulacion:
                #   docker run --rm -u $(id -u):$(id -g) -v $PWD:/work bennugd2-rpi:bullseye ./build.sh rpi use_sdl2_gpu
                TARGET=$RPI_TRIPLE
                COMPILER=""
                SDL2GPUDIR="../../vendor/sdl-gpu/build/$ENV{TARGET}"
                STATIC_ENABLED=1                                   # modulos dentro de bgdi (un solo ejecutable que copiar)
                # video: con el FFmpeg 7.1 propio (vendor/rpi/ffmpeg/build_ff.sh); si no esta compilado, sin libmod_video. El 3D no va en ARM por ahora.
                RPI_FF="${PWD}/vendor/rpi/ffmpeg/prefix"; [ "$RPI_TRIPLE" = arm-linux-gnueabihf ] && RPI_FF="${PWD}/vendor/rpi/ffmpeg/prefix-armhf"
                if [ -f "$RPI_FF/lib/libavformat.a" ]; then
                    EXCLUDE_FAKEDL_MODULES="libmod_3d"; RPI_SKIP="libmod_3d"
                    RPI_FFCMAKE="-DFFMPEG_INCLUDE_DIRS=$RPI_FF/include -DFFMPEG_LIBRARIES=$RPI_FF/lib/libavformat.a;$RPI_FF/lib/libavcodec.a;$RPI_FF/lib/libswscale.a;$RPI_FF/lib/libswresample.a;$RPI_FF/lib/libavutil.a;-l:libssl.a;-l:libcrypto.a;-l:libmp3lame.a;-l:libbz2.a;-l:liblzma.a;-lz;-lm;-ldl;-lpthread"
                else
                    EXCLUDE_FAKEDL_MODULES="libmod_3d libmod_video"; RPI_SKIP="libmod_3d;libmod_video"; RPI_FFCMAKE=""
                fi
                EXTRA_CFLAGS+=" -D__RPI__"
                RPI_LIB=/usr/lib/$RPI_TRIPLE
                RPI_GPU_DIR="${PWD}/vendor/sdl-gpu/build/$RPI_TRIPLE"
                if [ ! -f "$RPI_GPU_DIR/SDL_gpu/lib/libSDL2_gpu.a" ]; then          # sdl-gpu para ARM64 con GLES2/3 (una sola vez)
                    echo "### Building SDL_gpu for Raspberry Pi (GLES) ###"
                    mkdir -p "$RPI_GPU_DIR" && ( cd "$RPI_GPU_DIR" && cmake ../.. -DCMAKE_TOOLCHAIN_FILE=${PWD%/vendor*}/cmake/Toolchains/$RPI_TC.cmake \
                        -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DBUILD_DEMOS=NO -DBUILD_TESTS=NO -DDISABLE_OPENGL=ON -DDISABLE_GLES_1=ON \
                        -DSDL2_INCLUDE_DIR=/usr/include/SDL2 -DSDL2_LIBRARY=$RPI_LIB/libSDL2.so -DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
                        && make -j"$(nproc)" ) || exit 1
                fi
                CMAKE_EXTRA="-DCMAKE_TOOLCHAIN_FILE=cmake/Toolchains/$RPI_TC.cmake -DBUILD_TARGET=interpreter -DRPI=ON -DSKIP_MODULES=$RPI_SKIP $RPI_FFCMAKE \
                    -DSDL2_INCLUDE_DIR=/usr/include/SDL2 -DSDL2_LIBRARY=$RPI_LIB/libSDL2.so \
                    -DSDL2_IMAGE_INCLUDE_DIR=/usr/include/SDL2 -DSDL2_IMAGE_LIBRARY=$RPI_LIB/libSDL2_image.so \
                    -DSDLMIXER_INCLUDE_DIR=/usr/include/SDL2 -DSDLMIXER_LIBRARY=$RPI_LIB/libSDL2_mixer.so \
                    -DSDL_GPU_INCLUDE_DIR=${PWD}/vendor/sdl-gpu/include -DSDL_GPU_LIBRARY=$RPI_GPU_DIR/SDL_gpu/lib/libSDL2_gpu.a"
                INCLUDE_DIRECTORIES="$RPI_FF/include;/usr/include/SDL2;/usr/include/freetype2;/usr/include/$RPI_TRIPLE;/usr/include"
                export INCLUDE_DIRECTORIES
                ;;

            linux)
                TARGET=linux-gnu
                ;;

            ps3)
                TARGET=powerpc64-ps3-elf
                STATIC_ENABLED=1
                USE_SDL2=1
                USE_SDL2_GPU=0
                COMPILER="-mcpu=cell"
                CMAKE_EXTRA="-DPS3_PPU=1 -DSDL2_INCLUDE_DIR=${PS3DEV}/portlibs/ppu/include/SDL2 -DSDL2_LIBRARY=${PS3DEV}/portlibs/ppu/lib/libSDL2.a -DSDL2_IMAGE_INCLUDE_DIR=${PS3DEV}/portlibs/ppu/include/SDL2 -DSDL2_IMAGE_LIBRARY=${PS3DEV}/portlibs/ppu/lib/libSDL2_image.a -DSDL2_MIXER_INCLUDE_DIR=${PS3DEV}/portlibs/ppu/include/SDL2 -DSDLMIXER_LIBRARY=${PS3DEV}/portlibs/ppu/lib/libSDL2_mixer.a -DZLIB_LIBRARY=-lz -DZLIB_INCLUDE_DIR=${PS3DEV}/portlibs/ppu/include -DCMAKE_INCLUDE_PATH=${PS3DEV}/portlibs/ppu/include
                    -DBUILD_TARGET=interpreter"
                export AS=ppu-as
                export CC=ppu-gcc
                export CXX=ppu-g++
                export AR=ppu-ar
                export LD=ppu-gcc
                export STRIP=ppu-strip
                export OBJCOPY=ppu-objcopy
                export PATH=$PS3DEV/bin:$PS3DEV/ppu/bin:$PATH
                export PORTLIBS=$PS3DEV/portlibs/ppu
                CFLAGS_INIT=""
                CXXFLAGS_INIT="-D_GLIBCX11_USE_C99_STDIO"
                CMAKE_INCLUDE_DIRECTORIES=$PS3DEV/ppu/include:$PS3DEV/ppu/include/simdmath
                CMAKE_LIBRARY_DIRECTORIES=$PS3DEV/ppu/lib
                CMAKE_PREFIX_PATH=$PS3DEV/ppu
                ;;

            windows32|win32)
                TARGET=i686-w64-mingw32
                COMPILER="-MINGW"
                if [ "$MSYSTEM" = "" ]; then
                    # linux
                    CMAKE_EXTRA="-DBUILD_WIN32=ON -DCMAKE_TOOLCHAIN_FILE=cmake/Toolchains/Toolchain-cross-mingw32-linux.cmake -DSDL2_INCLUDE_DIR=/usr/${TARGET}/include/SDL2 -DSDL2_LIBRARY=/usr/${TARGET}/bin/SDL2.dll -DSDL2_IMAGE_LIBRARY=/usr/${TARGET}/bin/SDL2_image.dll -DSDLMIXER_LIBRARY=/usr/${TARGET}/bin/SDL2_mixer.dll -DSDL2_IMAGE_INCLUDE_DIR=/usr/${TARGET}/include/"
                fi
                ;;

            linux32)
                TARGET=i386-linux-gnu

                if [ "$MSYSTEM" = "" ]; then
                    paths=(
                        "/usr/lib/${TARGET}"
                        "/usr/lib32"
                        # Add more paths if necessary
                    )

                    # Call the function to search for each library
                    search_lib SDL2_LIBRARY paths[@] x86_64 "libSDL2.so"
                    search_lib SDL2_IMAGE_LIBRARY paths[@] x86_64 "libSDL2_image.so"
                    search_lib SDLMIXER_LIBRARY paths[@] x86_64 "libSDL2_mixer.so"

                    # linux
                    CMAKE_EXTRA="-DCMAKE_TOOLCHAIN_FILE=cmake/Toolchains/linux_i686.toolchain.cmake -DSDL2_INCLUDE_DIR=/usr/include/SDL2 -DSDL2_LIBRARY=${SDL2_LIBRARY} -DSDL2_IMAGE_LIBRARY=${SDL2_IMAGE_LIBRARY} -DSDLMIXER_LIBRARY=${SDLMIXER_LIBRARY}"
                fi
                ;;

            macosx)
                TARGET=x86_64-apple-darwin14
                CMAKE_EXTRA="-DCMAKE_OSX_DEPLOYMENT_TARGET=10.10 \
                    -DSDL2_INCLUDE_DIR=${SDKROOT}/../../macports/pkgs/opt/local/include/SDL2 \
                    -DSDL2_LIBRARY=${SDKROOT}/../../macports/pkgs/opt/local/lib/libSDL2.dylib \
                    -DSDL2_LIBRARIES=${SDKROOT}/../../macports/pkgs/opt/local/lib/libSDL2.dylib \
                    -DSDL2_IMAGE_INCLUDE_DIR=${SDKROOT}/../../macports/pkgs/opt/local/include/SDL2 \
                    -DSDL2_IMAGE_LIBRARY=${SDKROOT}/../../macports/pkgs/opt/local/lib/libSDL2_image.dylib \
                    -DSDL2_Mixer_INCLUDE_DIRS=${SDKROOT}/../../macports/pkgs/opt/local/include/SDL2 \
                    -DSDLMIXER_LIBRARY=${SDKROOT}/../../macports/pkgs/opt/local/lib/libSDL2_mixer.dylib \
                    -DCMAKE_C_COMPILER=${SDKROOT}/../../bin/o64-clang \
                    -DCMAKE_CXX_COMPILER=${SDKROOT}/../../bin/o64-clang++ \
                    -DCMAKE_SYSTEM_NAME=Darwin \
                    -DCMAKE_OSX_ARCHITECTURES=x86_64 \
                    -DCMAKE_OSX_SYSROOT=${SDKROOT}/../../SDK/MacOSX10.10.sdk"
                CMAKE_EXTRA+=" -DCMAKE_C_FLAGS=-Wno-pointer-sign"
                EXTRA_CFLAGS+="-I${SDKROOT}/../../macports/pkgs/opt/local/include"
                STDLIBSFLAGS="-L${SDKROOT}/../../macports/pkgs/opt/local/lib"
                ;;

            android)
                filtered_args=()
                for arg in "$@"; do
                    [[ "$arg" != "android" ]] && filtered_args+=("$arg")
                done

                build_target armv7a-linux-androideabi "${filtered_args[@]}"
                build_target aarch64-linux-android "${filtered_args[@]}"
                build_target i686-linux-android "${filtered_args[@]}"
                build_target x86_64-linux-android "${filtered_args[@]}"

                exit 0
                ;;

            armv7a-linux-androideabi)
                TARGET=armv7a-linux-androideabi
                ABI=armeabi-v7a
                API=21
                PREFIX_JNI=$PWD/vendor/android/$TARGET/$ABI
                CMAKE_EXTRA="-DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
                    -DANDROID_ABI=$ABI \
                    -DANDROID_PLATFORM=android-$API \
                    -DPREFIX_JNI=$PREFIX_JNI \
                    -DSDL2_INCLUDE_DIR=$PREFIX_JNI/include/SDL2 \
                    -DSDL2_IMAGE_INCLUDE_DIR=$PREFIX_JNI/include \
                    -DSDL2_LIBRARY=$PREFIX_JNI/lib/libSDL2.so \
                    -DSDL2_IMAGE_LIBRARY=$PREFIX_JNI/lib/libSDL2_image.so \
                    -DSDL2_MIXER_INCLUDE_DIR=$PREFIX_JNI/include/SDL2 \
                    -DSDLMIXER_LIBRARY=$PREFIX_JNI/lib/libSDL2_mixer.so \
                    -DFREETYPE_INCLUDE_DIRS=$PREFIX_JNI/include/freetype2 \
                    -DFREETYPE_LIBRARY=$PREFIX_JNI/lib/libfreetype.so \
                    -DFFMPEG_INCLUDE_DIRS=$PREFIX_JNI/include \
                    -DFFMPEG_LIBRARIES=$PREFIX_JNI/lib/libavformat.so;$PREFIX_JNI/lib/libavcodec.so;$PREFIX_JNI/lib/libavutil.so;$PREFIX_JNI/lib/libswscale.so;$PREFIX_JNI/lib/libswresample.so \
                    -DSKIP_MODULES=libmod_3d \
                    -DBUILD_TARGET=interpreter"
                ;;

            aarch64-linux-android)
                TARGET=aarch64-linux-android
                ABI=arm64-v8a
                API=21
                PREFIX_JNI=$PWD/vendor/android/$TARGET/$ABI
                CMAKE_EXTRA="-DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
                    -DANDROID_ABI=$ABI \
                    -DANDROID_PLATFORM=android-$API \
                    -DPREFIX_JNI=$PREFIX_JNI \
                    -DSDL2_INCLUDE_DIR=$PREFIX_JNI/include/SDL2 \
                    -DSDL2_IMAGE_INCLUDE_DIR=$PREFIX_JNI/include \
                    -DSDL2_LIBRARY=$PREFIX_JNI/lib/libSDL2.so \
                    -DSDL2_IMAGE_LIBRARY=$PREFIX_JNI/lib/libSDL2_image.so \
                    -DSDL2_MIXER_INCLUDE_DIR=$PREFIX_JNI/include/SDL2 \
                    -DSDLMIXER_LIBRARY=$PREFIX_JNI/lib/libSDL2_mixer.so \
                    -DFREETYPE_INCLUDE_DIRS=$PREFIX_JNI/include/freetype2 \
                    -DFREETYPE_LIBRARY=$PREFIX_JNI/lib/libfreetype.so \
                    -DFFMPEG_INCLUDE_DIRS=$PREFIX_JNI/include \
                    -DFFMPEG_LIBRARIES=$PREFIX_JNI/lib/libavformat.so;$PREFIX_JNI/lib/libavcodec.so;$PREFIX_JNI/lib/libavutil.so;$PREFIX_JNI/lib/libswscale.so;$PREFIX_JNI/lib/libswresample.so \
                    -DSKIP_MODULES=libmod_3d \
                    -DBUILD_TARGET=interpreter"
                ;;

            i686-linux-android)
                TARGET=i686-linux-android
                ABI=x86
                API=21
                PREFIX_JNI=$PWD/vendor/android/$TARGET/$ABI
                CMAKE_EXTRA="-DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
                    -DANDROID_ABI=$ABI \
                    -DANDROID_PLATFORM=android-$API \
                    -DPREFIX_JNI=$PREFIX_JNI \
                    -DSDL2_INCLUDE_DIR=$PREFIX_JNI/include/SDL2 \
                    -DSDL2_IMAGE_INCLUDE_DIR=$PREFIX_JNI/include \
                    -DSDL2_LIBRARY=$PREFIX_JNI/lib/libSDL2.so \
                    -DSDL2_IMAGE_LIBRARY=$PREFIX_JNI/lib/libSDL2_image.so \
                    -DSDL2_MIXER_INCLUDE_DIR=$PREFIX_JNI/include/SDL2 \
                    -DSDLMIXER_LIBRARY=$PREFIX_JNI/lib/libSDL2_mixer.so \
                    -DFREETYPE_INCLUDE_DIRS=$PREFIX_JNI/include/freetype2 \
                    -DFREETYPE_LIBRARY=$PREFIX_JNI/lib/libfreetype.so \
                    -DFFMPEG_INCLUDE_DIRS=$PREFIX_JNI/include \
                    -DFFMPEG_LIBRARIES=$PREFIX_JNI/lib/libavformat.so;$PREFIX_JNI/lib/libavcodec.so;$PREFIX_JNI/lib/libavutil.so;$PREFIX_JNI/lib/libswscale.so;$PREFIX_JNI/lib/libswresample.so \
                    -DSKIP_MODULES=libmod_3d \
                    -DBUILD_TARGET=interpreter"
                ;;

            x86_64-linux-android)
                TARGET=x86_64-linux-android
                ABI=x86_64
                API=21
                PREFIX_JNI=$PWD/vendor/android/$TARGET/$ABI
                CMAKE_EXTRA="-DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
                    -DANDROID_ABI=$ABI \
                    -DANDROID_PLATFORM=android-$API \
                    -DPREFIX_JNI=$PREFIX_JNI \
                    -DSDL2_INCLUDE_DIR=$PREFIX_JNI/include/SDL2 \
                    -DSDL2_IMAGE_INCLUDE_DIR=$PREFIX_JNI/include \
                    -DSDL2_LIBRARY=$PREFIX_JNI/lib/libSDL2.so \
                    -DSDL2_IMAGE_LIBRARY=$PREFIX_JNI/lib/libSDL2_image.so \
                    -DSDL2_MIXER_INCLUDE_DIR=$PREFIX_JNI/include/SDL2 \
                    -DSDLMIXER_LIBRARY=$PREFIX_JNI/lib/libSDL2_mixer.so \
                    -DFREETYPE_INCLUDE_DIRS=$PREFIX_JNI/include/freetype2 \
                    -DFREETYPE_LIBRARY=$PREFIX_JNI/lib/libfreetype.so \
                    -DFFMPEG_INCLUDE_DIRS=$PREFIX_JNI/include \
                    -DFFMPEG_LIBRARIES=$PREFIX_JNI/lib/libavformat.so;$PREFIX_JNI/lib/libavcodec.so;$PREFIX_JNI/lib/libavutil.so;$PREFIX_JNI/lib/libswscale.so;$PREFIX_JNI/lib/libswresample.so \
                    -DSKIP_MODULES=libmod_3d \
                    -DBUILD_TARGET=interpreter"
                ;;

            static)
                STATIC_ENABLED=1
                ;;

            debug)
                BUILD_TYPE=RelWithDebInfo
                ;;

            clean)
                CLEAN=1
                ;;

            verbose)
                VERBOSE="-DCMAKE_VERBOSE_MAKEFILE=ON"
                ;;

            packages)
                echo "#### Building packages ####"
                mkdir -p packages 2>/dev/null
                rm -f packages/*
                if [[ -d build/linux-gnu/bin  ]]; then
                    tar -zcvf packages/bgd2-linux-gnu-$(date +"%Y-%m-%d").tgz build/linux-gnu/bin/* dependencies/linux-gnu/* WhatsNew.txt --transform='s,[^/]*/,,g';
                fi
                if [[ -d build/i386-linux-gnu/bin ]]; then
                    tar -zcvf packages/bgd2-i386-linux-gnu-$(date +"%Y-%m-%d").tgz build/i386-linux-gnu/bin/* dependencies/i386-linux-gnu/* WhatsNew.txt --transform='s,[^/]*/,,g';
                fi
                if [[ -d build/i686-w64-mingw32/bin ]]; then
                    rar a -ep1 packages/bgd2-i686-w64-mingw32-$(date +"%Y-%m-%d").rar build/i686-w64-mingw32/bin/*.exe build/i686-w64-mingw32/bin/*.dll dependencies/i686-w64-mingw32/* WhatsNew.txt;
                fi
                if [[ -d build/x86_64-w64-mingw32/bin ]]; then
                    rar a -ep1 packages/bgd2-x86_64-w64-mingw32-$(date +"%Y-%m-%d").rar build/x86_64-w64-mingw32/bin/*.exe build/x86_64-w64-mingw32/bin/*.dll dependencies/x86_64-w64-mingw32/* WhatsNew.txt;
                fi
                if [[ -d build/aarch64-none-elf/bin ]]; then
                    tar -zcvf packages/bgd2-aarch64-none-elf-$(date +"%Y-%m-%d").tgz build/aarch64-none-elf/bin/bgdi.elf WhatsNew.txt  --transform='s,[^/]*/,,g';
                fi
                if [[ -d build/x86_64-apple-darwin14/bin ]]; then
                    build_app bgdc
                    build_app bgdi
                    build_app moddesc
                fi
                exit 0
                ;;

            one-job)
                ONE_JOB=1
                ;;

            *)
                # unknown option
                show_help
                ;;
        esac
    done

    if [ "$TARGET" == "" ]
    then
        case $(uname -s|tr '[:upper:]' '[:lower:]') in
            mingw64*)
                TARGET=x86_64-w64-mingw32
                COMPILER="-MINGW"
                SDL2GPUDIR="../../vendor/sdl-gpu/build/$ENV{TARGET}"
                if [ "$MSYSTEM" = "" ]; then
                    # linux
                    CMAKE_EXTRA="-DCMAKE_TOOLCHAIN_FILE=cmake/Toolchains/Toolchain-cross-mingw32-linux.cmake -DSDL2_INCLUDE_DIR=/usr/x86_64-w64-mingw32/include/SDL2"
                fi
                ;;

            linux)
                TARGET=linux-gnu
                ;;
        esac

        if [ "$TARGET" == "" ]
        then
            show_help
        fi
    fi

    if [ "$USE_SDL2" == "1" ]
    then
        EXTRA_CFLAGS+=" -DUSE_SDL2=1"
    else
        EXTRA_CFLAGS+=" -DUSE_SDL2_GPU=1"
        MISC_FLAGS+=" -DUSE_SDL2_GPU=1"
        export USE_SDL2_GPU
    fi

    if [ "$STATIC_ENABLED" == "1" ]
    then
        EXTRA_CFLAGS+=" -D__STATIC__"
        LIBRARY_BUILD_TYPE=STATIC
        cd core
        EXCLUDE_FAKEDL_MODULES="$EXCLUDE_FAKEDL_MODULES" ./make-fakedl.sh
        cd -
    fi

    export PKG_CONFIG_PATH
    export TARGET
    export SDL2GPUDIR
    export SDL2GPULIBDIR
    export COMPILER
    export LIBRARY_BUILD_TYPE

    if [ "$CLEAN" == "1" ]
    then
        echo "### Cleaning previous build ($TARGET) ###"
        rm -rf build/$TARGET
    fi

    echo "### Building BennuGD ($TARGET) ###"
    mkdir -p build/$TARGET 2>/dev/null
    cd build/$TARGET
    # Backend Vulkan (RHI de libbggfx) en PC: se carga en ejecucion y sin el se usa OpenGL. BGD_VULKAN=0 lo quita del build.
    case "$TARGET" in
        linux-gnu|x86_64-w64-mingw32|i686-w64-mingw32) [ "$BGD_VULKAN" != "0" ] && MISC_FLAGS+=" -DG3D_VULKAN=ON" ;;
    esac
    cmake ../.. $DEBUG ${CMAKE_CXX_COMPILER} -DTARGET=${TARGET} -DINCLUDE_DIRECTORIES="${INCLUDE_DIRECTORIES}" -DCMAKE_BUILD_TYPE=$BUILD_TYPE $CMAKE_EXTRA $VERBOSE -DEXTRA_CFLAGS="$EXTRA_CFLAGS" $MISC_FLAGS -DLIBRARY_BUILD_TYPE=$LIBRARY_BUILD_TYPE -DSTDLIBSFLAGS="${STDLIBSFLAGS}"
    if grep -q "CMAKE_GENERATOR:INTERNAL=Ninja" CMakeCache.txt; then
        ninja
    elif grep -q "CMAKE_GENERATOR:INTERNAL=Unix Makefiles" CMakeCache.txt; then
        MAKE_TARGETS=""
        if [ "$TARGET" = "x86_64-sie-ps5" ] || [ "$TARGET" = "x86_64-sie-ps5-vk" ]; then
            # PS5: the engine is a set of static archives that native-app-boilerplate links into the eboot;
            # the stand-alone bgdi executable cannot link here (no libc of its own), so only the archives are built
            AVAILABLE_TARGETS="$(make help)"
            for t in bgdrtm bggfx bginput bgload bgsound mod_3d mod_ads mod_debug mod_gfx mod_iap mod_input mod_misc mod_net mod_sound mod_video sdlhandler; do
                echo "$AVAILABLE_TARGETS" | grep -q "^\.\.\. $t\$" && MAKE_TARGETS="$MAKE_TARGETS $t"
            done
        fi
        if [ $ONE_JOB -eq 0 ]; then
            make -j $MAKE_TARGETS
        else
            make $MAKE_TARGETS
        fi
        MAKE_RC=$?
    fi
    cd -

    # PS5: with PS5_TITLE_ID set, also build the eboot and assemble the title folder (see ps5/tools/package-title.sh)
    if [ "$TARGET" = "x86_64-sie-ps5" ] && [ -n "$PS5_TITLE_ID" ] && [ "${MAKE_RC:-0}" -eq 0 ]; then
        ps5/tools/package-title.sh || exit 1
    fi

}

build_target "$@"

echo "### Build done! ###"

exit 0
