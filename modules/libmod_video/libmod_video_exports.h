#ifndef __LIBMOD_VIDEO_EXPORTS
#define __LIBMOD_VIDEO_EXPORTS

/* ----------------------------------------------------------------- */

#include "bgddl.h"
#include "libmod_video.h"

/* ----------------------------------------------------------------- */

DLSYSFUNCS __bgdexport( libmod_video, functions_exports )[] = {
    FUNC( "VIDEO_OPEN"        , "S"   , TYPE_INT, libmod_video_open        ),
    FUNC( "VIDEO_OPEN_H"      , "SS"  , TYPE_INT, libmod_video_open_h      ),
    FUNC( "VIDEO_GRAPH"       , "I"   , TYPE_INT, libmod_video_graph       ),
    FUNC( "VIDEO_PLAY"        , "II"  , TYPE_INT, libmod_video_play        ),
    FUNC( "VIDEO_PAUSE"       , "II"  , TYPE_INT, libmod_video_pause       ),
    FUNC( "VIDEO_STOP"        , "I"   , TYPE_INT, libmod_video_stop        ),
    FUNC( "VIDEO_SEEK"        , "II"  , TYPE_INT, libmod_video_seek        ),
    FUNC( "VIDEO_CLOSE"       , "I"   , TYPE_INT, libmod_video_close       ),
    FUNC( "VIDEO_WIDTH"       , "I"   , TYPE_INT, libmod_video_width       ),
    FUNC( "VIDEO_HEIGHT"      , "I"   , TYPE_INT, libmod_video_height      ),
    FUNC( "VIDEO_DURATION"    , "I"   , TYPE_INT, libmod_video_duration    ),
    FUNC( "VIDEO_POSITION"    , "I"   , TYPE_INT, libmod_video_position    ),
    FUNC( "VIDEO_IS_PLAYING"  , "I"   , TYPE_INT, libmod_video_is_playing  ),
    FUNC( "VIDEO_IS_FINISHED" , "I"   , TYPE_INT, libmod_video_is_finished ),
    FUNC( "VIDEO_VOLUME"      , "II"  , TYPE_INT, libmod_video_volume      ),

    FUNC( "VIDEO_USE_GPU"     , "I"   , TYPE_INT, libmod_video_use_gpu     ),
    FUNC( "VIDEO_USE_AUDIO"   , "I"   , TYPE_INT, libmod_video_use_audio   ),
    FUNC( "VIDEO_GPU"         , "I"   , TYPE_INT, libmod_video_gpu         ),
    FUNC( "VIDEO_FRAMES"      , "I"   , TYPE_INT, libmod_video_frames      ),
    FUNC( "VIDEO_USE_HW"      , "I"   , TYPE_INT, libmod_video_use_hw      ),
    FUNC( "VIDEO_USE_PLANE"   , "I"   , TYPE_INT, libmod_video_use_plane   ),
    FUNC( "VIDEO_HW"          , "I"   , TYPE_INT, libmod_video_hw          ),
    FUNC( "VIDEO_SUBTITLE_TRACKS", "I"  , TYPE_INT   , libmod_video_subtitle_tracks ),
    FUNC( "VIDEO_SUBTITLE_LANG"  , "II" , TYPE_STRING, libmod_video_subtitle_lang   ),
    FUNC( "VIDEO_SUBTITLE_SELECT", "II" , TYPE_INT   , libmod_video_subtitle_select ),
    FUNC( "VIDEO_SUBTITLE_LOAD"  , "IS" , TYPE_INT   , libmod_video_subtitle_load   ),
    FUNC( "VIDEO_SUBTITLE_TEXT"  , "I"  , TYPE_STRING, libmod_video_subtitle_text   ),

    FUNC( "VIDEO_AUDIO_TRACKS"   , "I"  , TYPE_INT   , libmod_video_audio_tracks    ),
    FUNC( "VIDEO_AUDIO_LANG"     , "II" , TYPE_STRING, libmod_video_audio_lang      ),
    FUNC( "VIDEO_AUDIO_SELECT"   , "II" , TYPE_INT   , libmod_video_audio_select    ),

    FUNC( "VIDEO_IS_AUDIO_ONLY"  , "I"  , TYPE_INT   , libmod_video_is_audio_only  ),
    FUNC( "VIDEO_SPECTRUM"       , "II" , TYPE_INT   , libmod_video_spectrum        ),
    FUNC( "VIDEO_WAVE"           , "II" , TYPE_INT   , libmod_video_wave            ),

    FUNC( "HTTP_FETCH"           , "SSSS", TYPE_INT   , libmod_video_http_fetch     ),
    FUNC( "HTTP_FETCH_BEGIN"     , "SSSS", TYPE_INT   , libmod_video_http_fetch_begin ),
    FUNC( "HTTP_FETCH_POLL"      , ""   , TYPE_INT   , libmod_video_http_fetch_poll  ),
    FUNC( "HTTP_PROGRESS"        , ""   , TYPE_INT   , libmod_video_http_progress    ),
    FUNC( "HTTP_TOTAL"           , ""   , TYPE_INT   , libmod_video_http_total       ),
    FUNC( "VIDEO_DOWNLOAD_BEGIN"   , "SSS", TYPE_INT    , libmod_video_download_begin   ),
    FUNC( "VIDEO_DOWNLOAD_CONVERT_BEGIN", "SSSS", TYPE_INT , libmod_video_download_convert_begin ),
    FUNC( "VIDEO_DOWNLOAD_AUDIO_BEGIN", "SSS", TYPE_INT  , libmod_video_download_audio_begin ),
    FUNC( "VIDEO_DOWNLOAD_PATH"    , ""   , TYPE_STRING , libmod_video_download_path    ),
    FUNC( "VIDEO_DOWNLOAD_POLL"    , ""   , TYPE_INT    , libmod_video_download_poll    ),
    FUNC( "VIDEO_DOWNLOAD_PERCENT" , ""   , TYPE_INT    , libmod_video_download_percent ),
    FUNC( "VIDEO_DOWNLOAD_CANCEL"  , ""   , TYPE_INT    , libmod_video_download_cancel  ),
    FUNC( "VIDEO_DOWNLOAD_ERROR"   , ""   , TYPE_STRING , libmod_video_download_error   ),
    FUNC( "HTTP_LENGTH"          , ""   , TYPE_INT   , libmod_video_http_length    ),
    FUNC( "HTTP_READ"            , "PI" , TYPE_INT   , libmod_video_http_read      ),
    FUNC( "HTTP_SAVE"            , "S"  , TYPE_INT   , libmod_video_http_save      ),
    FUNC( "HTTP_WRITE"           , "SS" , TYPE_INT   , libmod_video_http_write     ),
    FUNC( "HTTP_TRACE"           , "S"  , TYPE_INT   , libmod_video_http_trace     ),
    FUNC( "HTTP_ERROR"           , ""   , TYPE_STRING, libmod_video_http_error     ),

    FUNC( "TORRENT_CACHE"        , "S"  , TYPE_INT   , libmod_video_torrent_cache  ),
    FUNC( "TORRENT_ADD"          , "S"  , TYPE_INT   , libmod_video_torrent_add    ),
    FUNC( "TORRENT_REMOVE"       , "II" , TYPE_INT   , libmod_video_torrent_remove ),
    FUNC( "TORRENT_STATE"        , "I"  , TYPE_INT   , libmod_video_torrent_state  ),
    FUNC( "TORRENT_ERROR"        , "I"  , TYPE_STRING, libmod_video_torrent_error  ),
    FUNC( "TORRENT_NAME"         , "I"  , TYPE_STRING, libmod_video_torrent_name   ),
    FUNC( "TORRENT_FILES"        , "I"  , TYPE_INT   , libmod_video_torrent_files  ),
    FUNC( "TORRENT_FILE_NAME"    , "II" , TYPE_STRING, libmod_video_torrent_file_name ),
    FUNC( "TORRENT_FILE_SIZE"    , "II" , TYPE_INT   , libmod_video_torrent_file_size ),
    FUNC( "TORRENT_MAIN"         , "I"  , TYPE_INT   , libmod_video_torrent_main   ),
    FUNC( "TORRENT_SELECT"       , "II" , TYPE_INT   , libmod_video_torrent_select ),
    FUNC( "TORRENT_URL"          , "II" , TYPE_STRING, libmod_video_torrent_url    ),
    FUNC( "TORRENT_PEERS"        , "I"  , TYPE_INT   , libmod_video_torrent_peers  ),
    FUNC( "TORRENT_RATE"         , "I"  , TYPE_INT   , libmod_video_torrent_rate   ),
    FUNC( "TORRENT_PERCENT"      , "I"  , TYPE_INT   , libmod_video_torrent_percent ),
    FUNC( "TORRENT_BUFFERED"     , "I"  , TYPE_INT   , libmod_video_torrent_buffered ),
    FUNC( "TORRENT_READY"        , "I"  , TYPE_INT   , libmod_video_torrent_ready  ),
    FUNC( "TORRENT_DOWNLOADED"   , "I"  , TYPE_INT   , libmod_video_torrent_downloaded ),
    FUNC( "TORRENT_OPTIONS"      , "II" , TYPE_INT   , libmod_video_torrent_options ),
    FUNC( "TORRENT_AHEAD"        , "I"  , TYPE_INT   , libmod_video_torrent_ahead  ),
    FUNC( "TORRENT_UPLOAD_LIMIT" , "I"  , TYPE_INT   , libmod_video_torrent_upload_limit ),

    FUNC( "UPLOAD_START"         , "SIS", TYPE_INT   , libmod_video_upload_start   ),
    FUNC( "UPLOAD_STOP"          , ""   , TYPE_INT   , libmod_video_upload_stop    ),
    FUNC( "UPLOAD_FILES"         , ""   , TYPE_INT   , libmod_video_upload_files   ),
    FUNC( "UPLOAD_BYTES"         , ""   , TYPE_INT   , libmod_video_upload_bytes   ),
    FUNC( "UPLOAD_PERCENT"       , ""   , TYPE_INT   , libmod_video_upload_percent ),
    FUNC( "UPLOAD_CURRENT"       , ""   , TYPE_STRING, libmod_video_upload_current ),
    FUNC( "UPLOAD_URL"           , ""   , TYPE_STRING, libmod_video_upload_url     ),
    FUNC( "DLNA_SCAN"            , ""   , TYPE_INT   , libmod_video_dlna_scan      ),
    FUNC( "DLNA_ADD"             , "S"  , TYPE_INT   , libmod_video_dlna_add       ),
    FUNC( "DLNA_FIND"            , "S"  , TYPE_INT   , libmod_video_dlna_find      ),
    FUNC( "WEBDAV_PARSE"         , "S"  , TYPE_STRING, libmod_video_webdav_parse   ),
    FUNC( "FTP_LIST_BEGIN"       , "S"  , TYPE_INT   , libmod_video_ftp_list_begin ),
    FUNC( "FTP_LIST_POLL"        , ""   , TYPE_INT   , libmod_video_ftp_list_poll  ),
    FUNC( "FTP_LIST_RESULT"      , ""   , TYPE_STRING, libmod_video_ftp_list_result ),
    FUNC( "FTP_LIST_ERROR"       , ""   , TYPE_STRING, libmod_video_ftp_list_error ),
    FUNC( "DLNA_SCAN_STATE"      , ""   , TYPE_INT   , libmod_video_dlna_scan_state ),
    FUNC( "DLNA_COUNT"           , ""   , TYPE_INT   , libmod_video_dlna_count     ),
    FUNC( "DLNA_NAME"            , "I"  , TYPE_STRING, libmod_video_dlna_name      ),
    FUNC( "DLNA_BROWSE"          , "ISII", TYPE_INT  , libmod_video_dlna_browse    ),
    FUNC( "DLNA_BROWSE_STATE"    , ""   , TYPE_INT   , libmod_video_dlna_browse_state ),
    FUNC( "DLNA_RESULT"          , ""   , TYPE_STRING, libmod_video_dlna_result    ),
    FUNC( "DLNA_TOTAL"           , ""   , TYPE_INT   , libmod_video_dlna_total     ),
    FUNC( "DLNA_ERROR"           , ""   , TYPE_STRING, libmod_video_dlna_error     ),
    FUNC( "VIDEO_SPEED"          , "II" , TYPE_INT   , libmod_video_speed          ),
    FUNC( "VIDEO_CHAPTERS"       , "I"  , TYPE_INT   , libmod_video_chapters       ),
    FUNC( "VIDEO_CHAPTER_START"  , "II" , TYPE_INT   , libmod_video_chapter_start  ),
    FUNC( "VIDEO_CHAPTER_TITLE"  , "II" , TYPE_STRING, libmod_video_chapter_title  ),
    FUNC( "VIDEO_GET_SPEED"      , "I"  , TYPE_INT   , libmod_video_get_speed      ),
    FUNC( "VIDEO_SUB_DELAY"      , "II" , TYPE_INT   , libmod_video_sub_delay      ),
    FUNC( "VIDEO_AV_OFFSET"      , "II" , TYPE_INT   , libmod_video_av_offset      ),
    FUNC( "UPLOAD_IP"            , ""   , TYPE_STRING, libmod_video_upload_ip      ),
    FUNC( "UPLOAD_ERROR"         , ""   , TYPE_STRING, libmod_video_upload_error   ),

    FUNC( 0                   , 0     , 0       , 0                        )
};

/* ----------------------------------------------------------------- */

void __bgdexport( libmod_video, module_initialize )();
void __bgdexport( libmod_video, module_finalize )();

/* ----------------------------------------------------------------- */

#endif
