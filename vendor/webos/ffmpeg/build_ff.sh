#!/bin/bash
# FFmpeg 7.1 para LG webOS (ARM 32 bits, SDK openlgtv/buildroot-nc4) SIN decodificadores de video: el video lo decodifica la tele por
# hardware (NDL DirectMedia), FFmpeg solo hace red (http/https con OpenSSL), contenedores, parsers, bitstream filters, audio y subtitulos.
#   WEBOS_SDK=<carpeta arm-webos-linux-gnueabi_sdk-buildroot>  FFMPEG_SRC=<carpeta ffmpeg-7.1 sin parchear>  ./build_ff.sh
set -e
: "${WEBOS_SDK:?pon WEBOS_SDK}"; : "${FFMPEG_SRC:?pon FFMPEG_SRC}"
HERE="$(cd "$(dirname "$0")" && pwd)"
SR="$WEBOS_SDK/arm-webos-linux-gnueabi/sysroot"
export PATH="$WEBOS_SDK/bin:$PATH"
export PKG_CONFIG_SYSROOT_DIR="$SR" PKG_CONFIG_LIBDIR="$SR/usr/lib/pkgconfig:$SR/usr/share/pkgconfig"
AUDIO=aac,aac_latm,ac3,eac3,mp1,mp1float,mp2,mp2float,mp3,mp3float,opus,vorbis,flac,alac,dca,truehd,wmav1,wmav2,wmapro,amrnb,amrwb,pcm_s16le,pcm_s16be,pcm_s24le,pcm_s24be,pcm_s32le,pcm_u8,pcm_f32le,pcm_f64le,pcm_alaw,pcm_mulaw,adpcm_ima_wav,adpcm_ms
# solo para que avformat_find_stream_info saque tamano y formato de un flujo TS/HLS (el video lo decodifica la tele, estos no se usan al reproducir)
PROBE=h264,hevc,vp9
SUBS=subrip,srt,ass,ssa,mov_text,webvtt,text,movtext
cd "$FFMPEG_SRC"
./configure --prefix="$HERE/prefix" --cross-prefix=arm-linux- --enable-cross-compile --arch=arm --target-os=linux --enable-pic \
  --pkg-config=pkg-config --pkg-config-flags=--static \
  --disable-shared --enable-static --disable-programs --disable-doc --disable-debug --disable-autodetect \
  --disable-avdevice --disable-encoders --disable-muxers --disable-hwaccels --disable-decoders \
  --enable-decoder=$AUDIO,$SUBS,$PROBE \
  --enable-swscale --enable-swresample --enable-network --enable-version3 \
  --disable-protocols --enable-protocol=file,http,https,tcp,udp,tls,crypto,data,httpproxy,rtmp,hls,ftp \
  --enable-openssl --enable-zlib --enable-bzlib \
  --enable-asm --enable-neon
make -j"$(nproc)"
make install
echo FF_OK
