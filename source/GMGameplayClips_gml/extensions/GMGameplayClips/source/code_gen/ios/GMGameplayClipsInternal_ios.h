// ##### extgen :: Auto-generated file do not edit!! #####

#import <Foundation/Foundation.h>

@interface GMGameplayClipsInternal : NSObject
- (char*)__EXT_NATIVE__gameplay_clip_get_version;
- (double)__EXT_NATIVE__gameplay_clip_is_supported;
- (double)__EXT_NATIVE__gameplay_clip_get_support:(char*)__ret_buffer arg1:(double)__ret_buffer_length;
- (char*)__EXT_NATIVE__gameplay_clip_last_error;
- (double)__EXT_NATIVE__gameplay_clip_shutdown;
- (double)__EXT_NATIVE__gameplay_clip_start:(char*)__arg_buffer arg1:(double)__arg_buffer_length;
- (double)__EXT_NATIVE__gameplay_clip_stop;
- (double)__EXT_NATIVE__gameplay_clip_save_last:(char*)__arg_buffer arg1:(double)__arg_buffer_length;
- (double)__EXT_NATIVE__gameplay_clip_record_start:(char*)__arg_buffer arg1:(double)__arg_buffer_length;
- (double)__EXT_NATIVE__gameplay_clip_record_stop;
- (double)__EXT_NATIVE__gameplay_clip_record_cancel;
- (double)__EXT_NATIVE__gameplay_clip_set_paused:(double)paused;
- (double)__EXT_NATIVE__gameplay_clip_clear_buffer;
- (double)__EXT_NATIVE__gameplay_clip_is_running;
- (double)__EXT_NATIVE__gameplay_clip_is_recording;
- (double)__EXT_NATIVE__gameplay_clip_get_stats:(char*)__ret_buffer arg1:(double)__ret_buffer_length;
- (double)__EXT_NATIVE__gameplay_clip_share:(char*)__arg_buffer arg1:(double)__arg_buffer_length;
- (double)__EXT_NATIVE__gameplay_clip_download:(char*)path;
- (char*)__EXT_NATIVE__gameplay_clip_get_url:(char*)path;
- (double)__EXT_NATIVE__gameplay_clip_delete:(char*)path;
- (double)__EXT_NATIVE__gameplay_clip_core_set_folder:(char*)folder;
- (double)__EXT_NATIVE__gameplay_clip_core_set_graphics:(double)device arg1:(double)context;
- (double)__EXT_NATIVE__gameplay_clip_core_frame_due:(double)source_width arg1:(double)source_height arg2:(double)screen;
- (double)__EXT_NATIVE__gameplay_clip_core_frame_size;
- (double)__EXT_NATIVE__gameplay_clip_core_copy_screen:(double)step arg1:(double)width arg2:(double)height;
- (double)__EXT_NATIVE__gameplay_clip_core_frame_swapped;
- (double)__EXT_NATIVE__gameplay_clip_core_frame_add:(double)microseconds;
- (double)__EXT_NATIVE__GMGameplayClips_invocation_handler:(char*)__ret_buffer arg1:(double)__ret_buffer_length;
@end

