// ##### extgen :: Auto-generated file do not edit!! #####

#pragma once
#include "core/GMExtUtils.h"

// Internal function used for fetching dispatched function calls to GML
GMEXPORT double __EXT_NATIVE__GMGameplayClips_invocation_handler(char* __ret_buffer, double __ret_buffer_length);

GMEXPORT char* __EXT_NATIVE__gameplay_clip_get_version();
GMEXPORT double __EXT_NATIVE__gameplay_clip_is_supported();
GMEXPORT double __EXT_NATIVE__gameplay_clip_get_support(char* __ret_buffer, double __ret_buffer_length);
GMEXPORT char* __EXT_NATIVE__gameplay_clip_last_error();
GMEXPORT double __EXT_NATIVE__gameplay_clip_shutdown();
GMEXPORT double __EXT_NATIVE__gameplay_clip_start(char* __arg_buffer, double __arg_buffer_length);
GMEXPORT double __EXT_NATIVE__gameplay_clip_stop();
GMEXPORT double __EXT_NATIVE__gameplay_clip_save_last(char* __arg_buffer, double __arg_buffer_length);
GMEXPORT double __EXT_NATIVE__gameplay_clip_record_start(char* __arg_buffer, double __arg_buffer_length);
GMEXPORT double __EXT_NATIVE__gameplay_clip_record_stop();
GMEXPORT double __EXT_NATIVE__gameplay_clip_record_cancel();
GMEXPORT double __EXT_NATIVE__gameplay_clip_set_paused(double paused);
GMEXPORT double __EXT_NATIVE__gameplay_clip_clear_buffer();
GMEXPORT double __EXT_NATIVE__gameplay_clip_is_running();
GMEXPORT double __EXT_NATIVE__gameplay_clip_is_recording();
GMEXPORT double __EXT_NATIVE__gameplay_clip_get_stats(char* __ret_buffer, double __ret_buffer_length);
GMEXPORT double __EXT_NATIVE__gameplay_clip_share(char* __arg_buffer, double __arg_buffer_length);
GMEXPORT double __EXT_NATIVE__gameplay_clip_download(char* path);
GMEXPORT char* __EXT_NATIVE__gameplay_clip_get_url(char* path);
GMEXPORT double __EXT_NATIVE__gameplay_clip_delete(char* path);
GMEXPORT double __EXT_NATIVE__gameplay_clip_core_set_folder(char* folder);
GMEXPORT double __EXT_NATIVE__gameplay_clip_core_set_graphics(double device, double context);
GMEXPORT double __EXT_NATIVE__gameplay_clip_core_frame_due(double source_width, double source_height, double screen);
GMEXPORT double __EXT_NATIVE__gameplay_clip_core_frame_size();
GMEXPORT double __EXT_NATIVE__gameplay_clip_core_copy_screen(double step, double width, double height);
GMEXPORT double __EXT_NATIVE__gameplay_clip_core_frame_swapped();
GMEXPORT double __EXT_NATIVE__gameplay_clip_core_frame_add(double microseconds);

