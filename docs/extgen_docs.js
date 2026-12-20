/**
 * @function_partial gameplay_clip_get_version
 * @returns {String}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_is_supported
 * @returns {Bool}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_get_support
 * @returns {Struct.GameplayClipSupport}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_last_error
 * @returns {String}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_shutdown
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_start
 * @param {Struct.GameplayClipOptions} [options]
 * @param {Function} [callback]
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_stop
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_save_last
 * @param {String} path
 * @param {Real} seconds
 * @param {Function} [callback]
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_record_start
 * @param {String} path
 * @param {Function} [callback]
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_record_stop
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_record_cancel
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_set_paused
 * @param {Bool} paused
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_clear_buffer
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_is_running
 * @returns {Bool}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_is_recording
 * @returns {Bool}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_get_stats
 * @returns {Struct.GameplayClipStats}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_share
 * @param {String} path
 * @param {String} text
 * @param {Function} [callback]
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_download
 * @param {String} path
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_get_url
 * @param {String} path
 * @returns {String}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_delete
 * @param {String} path
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_core_set_folder
 * @param {String} folder
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_core_set_graphics
 * @param {Real} device
 * @param {Real} context
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_core_frame_due
 * @param {Real} source_width
 * @param {Real} source_height
 * @param {Real} screen
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_core_frame_size
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_core_copy_screen
 * @param {Real} step
 * @param {Real} width
 * @param {Real} height
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_core_frame_swapped
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial gameplay_clip_core_frame_add
 * @param {Real} microseconds
 * @returns {Real}
 * @function_end
 */

/**
 * @struct_partial GameplayClipOptions
 * @member {Real} [width]
 * @member {Real} [height]
 * @member {Real} [frame_rate]
 * @member {Real} [buffer_seconds]
 * @member {Real} [buffer_max_megabytes]
 * @member {Real} [quality]
 * @member {Real} [bitrate]
 * @member {Real} [sound]
 * @member {Real} [encoder]
 * @struct_end
 */

/**
 * @struct_partial GameplayClipEvent
 * @member {Real} type
 * @member {Real} error
 * @member {String} message
 * @member {String} path
 * @member {Real} progress
 * @member {Real} seconds
 * @member {Real} bytes
 * @member {Real} frames
 * @member {Real} width
 * @member {Real} height
 * @struct_end
 */

/**
 * @struct_partial GameplayClipSupport
 * @member {Bool} supported
 * @member {String} reason
 * @member {String} video_codec
 * @member {String} sound_codec
 * @member {Bool} sound
 * @member {String} sound_reason
 * @member {Bool} share_menu
 * @member {Bool} download
 * @struct_end
 */

/**
 * @struct_partial GameplayClipStats
 * @member {Bool} running
 * @member {Bool} recording
 * @member {Bool} paused
 * @member {Real} width
 * @member {Real} height
 * @member {Real} frame_rate
 * @member {Real} bitrate
 * @member {String} encoder
 * @member {Bool} hardware
 * @member {String} video_codec
 * @member {Bool} sound
 * @member {String} sound_message
 * @member {Real} buffer_seconds
 * @member {Real} buffer_bytes
 * @member {Real} memory_bytes
 * @member {Real} frames_captured
 * @member {Real} frames_encoded
 * @member {Real} frames_dropped
 * @member {Real} capture_ms
 * @member {Real} encode_ms
 * @member {Real} recorded_seconds
 * @member {Real} recorded_bytes
 * @struct_end
 */

/**
 * @enum_partial GameplayClipError
 * @member Ok
 * @member NotSupported
 * @member InvalidArgument
 * @member NotRunning
 * @member AlreadyRunning
 * @member AlreadyRecording
 * @member NotRecording
 * @member NothingRecorded
 * @member EncoderFailed
 * @member FileFailed
 * @member FileNotFound
 * @member GraphicsFailed
 * @member Cancelled
 * @member Busy
 * @enum_end
 */

/**
 * @enum_partial GameplayClipEventType
 * @member Started
 * @member Progress
 * @member Saved
 * @member Failed
 * @member Stopped
 * @member Shared
 * @enum_end
 */

/**
 * @enum_partial GameplayClipSound
 * @member None
 * @member Game
 * @enum_end
 */

/**
 * @enum_partial GameplayClipQuality
 * @member Low
 * @member Medium
 * @member High
 * @enum_end
 */

/**
 * @enum_partial GameplayClipEncoder
 * @member Auto
 * @member Hardware
 * @member Software
 * @enum_end
 */

