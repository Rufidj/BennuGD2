/*
 *  libmod_video_ndl - LG webOS TV hardware video decoder (NDL DirectMedia, libNDL_directmedia) for libmod_video.
 *  H.264, HEVC, VP9 and AV1. The decoded picture never comes back to the program: the TV shows it on its own video plane,
 *  BEHIND the program's window, so the program must keep its window transparent where the video goes.
 *  Only built for webOS (__WEBOS__); elsewhere every call reports "not available".
 *  There is one video plane, so only one picture stream can be open at a time.
 */
#ifndef __LIBMOD_VIDEO_NDL_H
#define __LIBMOD_VIDEO_NDL_H

#include <stddef.h>
#include <stdint.h>

#define NDL_CODEC_H264 1
#define NDL_CODEC_HEVC 2
#define NDL_CODEC_VP9  3
#define NDL_CODEC_AV1  4

int  ndl_available( void );
int  ndl_open( int codec, int w, int h, int64_t pts_ns );   /* 0 = ok; pts_ns = time stamp of the first unit that will be sent */
void ndl_pause( int paused );                            /* stops / resumes the TV's own clock */
void ndl_close( void );
int  ndl_submit( const uint8_t * au, size_t size, int64_t pts_us );   /* one access unit; 0 = ok */
void ndl_flush( void );                                  /* seek: drop what the TV still holds */

#endif
