// ##### extgen :: Auto-generated file do not edit!! #####

// #####################################################################
// # Macros
// #####################################################################

// #####################################################################
// # Enums
// #####################################################################

enum GameplayClipError
{
    Ok = 0,
    NotSupported = -1,
    InvalidArgument = -2,
    NotRunning = -3,
    AlreadyRunning = -4,
    AlreadyRecording = -5,
    NotRecording = -6,
    NothingRecorded = -7,
    EncoderFailed = -8,
    FileFailed = -9,
    FileNotFound = -10,
    GraphicsFailed = -11,
    Cancelled = -12,
    Busy = -13
}

enum GameplayClipEventType
{
    Started = 1,
    Progress = 2,
    Saved = 3,
    Failed = 4,
    Stopped = 5,
    Shared = 6
}

enum GameplayClipSound
{
    None = 0,
    Game = 1
}

enum GameplayClipQuality
{
    Low = 0,
    Medium = 1,
    High = 2
}

enum GameplayClipEncoder
{
    Auto = 0,
    Hardware = 1,
    Software = 2
}

// #####################################################################
// # Constructors
// #####################################################################

/**
 * @returns {Struct.GameplayClipOptions}
 */
function GameplayClipOptions() constructor
{
    /**
     * Internally generated hash for quick validation
     * @ignore
     */
    static __uid = 3946940623;

    self.width = undefined;
    self.height = undefined;
    self.frame_rate = undefined;
    self.buffer_seconds = undefined;
    self.buffer_max_megabytes = undefined;
    self.quality = undefined;
    self.bitrate = undefined;
    self.sound = undefined;
    self.encoder = undefined;

}

/**
 * @returns {Struct.GameplayClipEvent}
 */
function GameplayClipEvent() constructor
{
    /**
     * Internally generated hash for quick validation
     * @ignore
     */
    static __uid = 3341311129;

    self.type = undefined;
    self.error = undefined;
    self.message = undefined;
    self.path = undefined;
    self.progress = undefined;
    self.seconds = undefined;
    self.bytes = undefined;
    self.frames = undefined;
    self.width = undefined;
    self.height = undefined;

}

/**
 * @returns {Struct.GameplayClipSupport}
 */
function GameplayClipSupport() constructor
{
    /**
     * Internally generated hash for quick validation
     * @ignore
     */
    static __uid = 957519062;

    self.supported = undefined;
    self.reason = undefined;
    self.video_codec = undefined;
    self.sound_codec = undefined;
    self.sound = undefined;
    self.sound_reason = undefined;
    self.share_menu = undefined;
    self.download = undefined;

}

/**
 * @returns {Struct.GameplayClipStats}
 */
function GameplayClipStats() constructor
{
    /**
     * Internally generated hash for quick validation
     * @ignore
     */
    static __uid = 3760352726;

    self.running = undefined;
    self.recording = undefined;
    self.paused = undefined;
    self.width = undefined;
    self.height = undefined;
    self.frame_rate = undefined;
    self.bitrate = undefined;
    self.encoder = undefined;
    self.hardware = undefined;
    self.video_codec = undefined;
    self.sound = undefined;
    self.sound_message = undefined;
    self.buffer_seconds = undefined;
    self.buffer_bytes = undefined;
    self.memory_bytes = undefined;
    self.frames_captured = undefined;
    self.frames_encoded = undefined;
    self.frames_dropped = undefined;
    self.capture_ms = undefined;
    self.encode_ms = undefined;
    self.recorded_seconds = undefined;
    self.recorded_bytes = undefined;

}

// #####################################################################
// # Codecs
// #####################################################################

/**
 * @func __GameplayClipOptions_encode(_inst, _buffer, _offset, _where)
 * @param {Struct.GameplayClipOptions} _inst
 * @param {Id.Buffer} _buffer
 * @param {Real} _offset
 * @param {String} _where
 * @ignore
 */
function __GameplayClipOptions_encode(_inst, _buffer, _offset, _where = _GMFUNCTION_)
{
    buffer_seek(_buffer, buffer_seek_start, _offset);
    with (_inst)
    {
        // field: width, type: optional<Int32>
        if (is_undefined(self.width))
        {
            buffer_write(_buffer, buffer_bool, false);
        }
        else
        {
            buffer_write(_buffer, buffer_bool, true);
            if (!is_numeric(self.width)) show_error($"{_where} :: self.width expected number", true);
            buffer_write(_buffer, buffer_s32, self.width);
        }

        // field: height, type: optional<Int32>
        if (is_undefined(self.height))
        {
            buffer_write(_buffer, buffer_bool, false);
        }
        else
        {
            buffer_write(_buffer, buffer_bool, true);
            if (!is_numeric(self.height)) show_error($"{_where} :: self.height expected number", true);
            buffer_write(_buffer, buffer_s32, self.height);
        }

        // field: frame_rate, type: optional<Int32>
        if (is_undefined(self.frame_rate))
        {
            buffer_write(_buffer, buffer_bool, false);
        }
        else
        {
            buffer_write(_buffer, buffer_bool, true);
            if (!is_numeric(self.frame_rate)) show_error($"{_where} :: self.frame_rate expected number", true);
            buffer_write(_buffer, buffer_s32, self.frame_rate);
        }

        // field: buffer_seconds, type: optional<Float64>
        if (is_undefined(self.buffer_seconds))
        {
            buffer_write(_buffer, buffer_bool, false);
        }
        else
        {
            buffer_write(_buffer, buffer_bool, true);
            if (!is_numeric(self.buffer_seconds)) show_error($"{_where} :: self.buffer_seconds expected number", true);
            buffer_write(_buffer, buffer_f64, self.buffer_seconds);
        }

        // field: buffer_max_megabytes, type: optional<Int32>
        if (is_undefined(self.buffer_max_megabytes))
        {
            buffer_write(_buffer, buffer_bool, false);
        }
        else
        {
            buffer_write(_buffer, buffer_bool, true);
            if (!is_numeric(self.buffer_max_megabytes)) show_error($"{_where} :: self.buffer_max_megabytes expected number", true);
            buffer_write(_buffer, buffer_s32, self.buffer_max_megabytes);
        }

        // field: quality, type: optional<Int32>
        if (is_undefined(self.quality))
        {
            buffer_write(_buffer, buffer_bool, false);
        }
        else
        {
            buffer_write(_buffer, buffer_bool, true);
            if (!is_numeric(self.quality)) show_error($"{_where} :: self.quality expected number", true);
            buffer_write(_buffer, buffer_s32, self.quality);
        }

        // field: bitrate, type: optional<Int32>
        if (is_undefined(self.bitrate))
        {
            buffer_write(_buffer, buffer_bool, false);
        }
        else
        {
            buffer_write(_buffer, buffer_bool, true);
            if (!is_numeric(self.bitrate)) show_error($"{_where} :: self.bitrate expected number", true);
            buffer_write(_buffer, buffer_s32, self.bitrate);
        }

        // field: sound, type: optional<Int32>
        if (is_undefined(self.sound))
        {
            buffer_write(_buffer, buffer_bool, false);
        }
        else
        {
            buffer_write(_buffer, buffer_bool, true);
            if (!is_numeric(self.sound)) show_error($"{_where} :: self.sound expected number", true);
            buffer_write(_buffer, buffer_s32, self.sound);
        }

        // field: encoder, type: optional<Int32>
        if (is_undefined(self.encoder))
        {
            buffer_write(_buffer, buffer_bool, false);
        }
        else
        {
            buffer_write(_buffer, buffer_bool, true);
            if (!is_numeric(self.encoder)) show_error($"{_where} :: self.encoder expected number", true);
            buffer_write(_buffer, buffer_s32, self.encoder);
        }

    }
}

/**
 * @func __GameplayClipOptions_decode(_buffer, _offset)
 * @param {Id.Buffer} _buffer
 * @param {Real} _offset
 * @returns {Struct.GameplayClipOptions}
 * @ignore
 */
function __GameplayClipOptions_decode(_buffer, _offset)
{
    buffer_seek(_buffer, buffer_seek_start, _offset);

    var _inst = new GameplayClipOptions();
    with (_inst)
    {
        // field: width, type: optional<Int32>
        if (buffer_read(_buffer, buffer_bool))
        {
            self.width = buffer_read(_buffer, buffer_s32);
        }
        else
        {
            self.width = undefined;
        }

        // field: height, type: optional<Int32>
        if (buffer_read(_buffer, buffer_bool))
        {
            self.height = buffer_read(_buffer, buffer_s32);
        }
        else
        {
            self.height = undefined;
        }

        // field: frame_rate, type: optional<Int32>
        if (buffer_read(_buffer, buffer_bool))
        {
            self.frame_rate = buffer_read(_buffer, buffer_s32);
        }
        else
        {
            self.frame_rate = undefined;
        }

        // field: buffer_seconds, type: optional<Float64>
        if (buffer_read(_buffer, buffer_bool))
        {
            self.buffer_seconds = buffer_read(_buffer, buffer_f64);
        }
        else
        {
            self.buffer_seconds = undefined;
        }

        // field: buffer_max_megabytes, type: optional<Int32>
        if (buffer_read(_buffer, buffer_bool))
        {
            self.buffer_max_megabytes = buffer_read(_buffer, buffer_s32);
        }
        else
        {
            self.buffer_max_megabytes = undefined;
        }

        // field: quality, type: optional<Int32>
        if (buffer_read(_buffer, buffer_bool))
        {
            self.quality = buffer_read(_buffer, buffer_s32);
        }
        else
        {
            self.quality = undefined;
        }

        // field: bitrate, type: optional<Int32>
        if (buffer_read(_buffer, buffer_bool))
        {
            self.bitrate = buffer_read(_buffer, buffer_s32);
        }
        else
        {
            self.bitrate = undefined;
        }

        // field: sound, type: optional<Int32>
        if (buffer_read(_buffer, buffer_bool))
        {
            self.sound = buffer_read(_buffer, buffer_s32);
        }
        else
        {
            self.sound = undefined;
        }

        // field: encoder, type: optional<Int32>
        if (buffer_read(_buffer, buffer_bool))
        {
            self.encoder = buffer_read(_buffer, buffer_s32);
        }
        else
        {
            self.encoder = undefined;
        }

    }

    return _inst;
}

/**
 * @func __GameplayClipEvent_encode(_inst, _buffer, _offset, _where)
 * @param {Struct.GameplayClipEvent} _inst
 * @param {Id.Buffer} _buffer
 * @param {Real} _offset
 * @param {String} _where
 * @ignore
 */
function __GameplayClipEvent_encode(_inst, _buffer, _offset, _where = _GMFUNCTION_)
{
    buffer_seek(_buffer, buffer_seek_start, _offset);
    with (_inst)
    {
        // field: type, type: Int32
        if (!is_numeric(self.type)) show_error($"{_where} :: self.type expected number", true);
        buffer_write(_buffer, buffer_s32, self.type);

        // field: error, type: Int32
        if (!is_numeric(self.error)) show_error($"{_where} :: self.error expected number", true);
        buffer_write(_buffer, buffer_s32, self.error);

        // field: message, type: String
        if (!is_string(self.message)) show_error($"{_where} :: self.message expected string", true);
        __gameplay_clip_put_text(_buffer, self.message);

        // field: path, type: String
        if (!is_string(self.path)) show_error($"{_where} :: self.path expected string", true);
        __gameplay_clip_put_text(_buffer, self.path);

        // field: progress, type: Float64
        if (!is_numeric(self.progress)) show_error($"{_where} :: self.progress expected number", true);
        buffer_write(_buffer, buffer_f64, self.progress);

        // field: seconds, type: Float64
        if (!is_numeric(self.seconds)) show_error($"{_where} :: self.seconds expected number", true);
        buffer_write(_buffer, buffer_f64, self.seconds);

        // field: bytes, type: Float64
        if (!is_numeric(self.bytes)) show_error($"{_where} :: self.bytes expected number", true);
        buffer_write(_buffer, buffer_f64, self.bytes);

        // field: frames, type: Int32
        if (!is_numeric(self.frames)) show_error($"{_where} :: self.frames expected number", true);
        buffer_write(_buffer, buffer_s32, self.frames);

        // field: width, type: Int32
        if (!is_numeric(self.width)) show_error($"{_where} :: self.width expected number", true);
        buffer_write(_buffer, buffer_s32, self.width);

        // field: height, type: Int32
        if (!is_numeric(self.height)) show_error($"{_where} :: self.height expected number", true);
        buffer_write(_buffer, buffer_s32, self.height);

    }
}

/**
 * @func __GameplayClipEvent_decode(_buffer, _offset)
 * @param {Id.Buffer} _buffer
 * @param {Real} _offset
 * @returns {Struct.GameplayClipEvent}
 * @ignore
 */
function __GameplayClipEvent_decode(_buffer, _offset)
{
    buffer_seek(_buffer, buffer_seek_start, _offset);

    var _inst = new GameplayClipEvent();
    with (_inst)
    {
        // field: type, type: Int32
        self.type = buffer_read(_buffer, buffer_s32);

        // field: error, type: Int32
        self.error = buffer_read(_buffer, buffer_s32);

        // field: message, type: String
        buffer_read(_buffer, buffer_u32);
        self.message = buffer_read(_buffer, buffer_string);

        // field: path, type: String
        buffer_read(_buffer, buffer_u32);
        self.path = buffer_read(_buffer, buffer_string);

        // field: progress, type: Float64
        self.progress = buffer_read(_buffer, buffer_f64);

        // field: seconds, type: Float64
        self.seconds = buffer_read(_buffer, buffer_f64);

        // field: bytes, type: Float64
        self.bytes = buffer_read(_buffer, buffer_f64);

        // field: frames, type: Int32
        self.frames = buffer_read(_buffer, buffer_s32);

        // field: width, type: Int32
        self.width = buffer_read(_buffer, buffer_s32);

        // field: height, type: Int32
        self.height = buffer_read(_buffer, buffer_s32);

    }

    return _inst;
}

/**
 * @func __GameplayClipSupport_encode(_inst, _buffer, _offset, _where)
 * @param {Struct.GameplayClipSupport} _inst
 * @param {Id.Buffer} _buffer
 * @param {Real} _offset
 * @param {String} _where
 * @ignore
 */
function __GameplayClipSupport_encode(_inst, _buffer, _offset, _where = _GMFUNCTION_)
{
    buffer_seek(_buffer, buffer_seek_start, _offset);
    with (_inst)
    {
        // field: supported, type: Bool
        if (!is_bool(self.supported)) show_error($"{_where} :: self.supported expected bool", true);
        buffer_write(_buffer, buffer_bool, self.supported);

        // field: reason, type: String
        if (!is_string(self.reason)) show_error($"{_where} :: self.reason expected string", true);
        __gameplay_clip_put_text(_buffer, self.reason);

        // field: video_codec, type: String
        if (!is_string(self.video_codec)) show_error($"{_where} :: self.video_codec expected string", true);
        __gameplay_clip_put_text(_buffer, self.video_codec);

        // field: sound_codec, type: String
        if (!is_string(self.sound_codec)) show_error($"{_where} :: self.sound_codec expected string", true);
        __gameplay_clip_put_text(_buffer, self.sound_codec);

        // field: sound, type: Bool
        if (!is_bool(self.sound)) show_error($"{_where} :: self.sound expected bool", true);
        buffer_write(_buffer, buffer_bool, self.sound);

        // field: sound_reason, type: String
        if (!is_string(self.sound_reason)) show_error($"{_where} :: self.sound_reason expected string", true);
        __gameplay_clip_put_text(_buffer, self.sound_reason);

        // field: share_menu, type: Bool
        if (!is_bool(self.share_menu)) show_error($"{_where} :: self.share_menu expected bool", true);
        buffer_write(_buffer, buffer_bool, self.share_menu);

        // field: download, type: Bool
        if (!is_bool(self.download)) show_error($"{_where} :: self.download expected bool", true);
        buffer_write(_buffer, buffer_bool, self.download);

    }
}

/**
 * @func __GameplayClipSupport_decode(_buffer, _offset)
 * @param {Id.Buffer} _buffer
 * @param {Real} _offset
 * @returns {Struct.GameplayClipSupport}
 * @ignore
 */
function __GameplayClipSupport_decode(_buffer, _offset)
{
    buffer_seek(_buffer, buffer_seek_start, _offset);

    var _inst = new GameplayClipSupport();
    with (_inst)
    {
        // field: supported, type: Bool
        self.supported = bool(buffer_read(_buffer, buffer_bool));

        // field: reason, type: String
        buffer_read(_buffer, buffer_u32);
        self.reason = buffer_read(_buffer, buffer_string);

        // field: video_codec, type: String
        buffer_read(_buffer, buffer_u32);
        self.video_codec = buffer_read(_buffer, buffer_string);

        // field: sound_codec, type: String
        buffer_read(_buffer, buffer_u32);
        self.sound_codec = buffer_read(_buffer, buffer_string);

        // field: sound, type: Bool
        self.sound = bool(buffer_read(_buffer, buffer_bool));

        // field: sound_reason, type: String
        buffer_read(_buffer, buffer_u32);
        self.sound_reason = buffer_read(_buffer, buffer_string);

        // field: share_menu, type: Bool
        self.share_menu = bool(buffer_read(_buffer, buffer_bool));

        // field: download, type: Bool
        self.download = bool(buffer_read(_buffer, buffer_bool));

    }

    return _inst;
}

/**
 * @func __GameplayClipStats_encode(_inst, _buffer, _offset, _where)
 * @param {Struct.GameplayClipStats} _inst
 * @param {Id.Buffer} _buffer
 * @param {Real} _offset
 * @param {String} _where
 * @ignore
 */
function __GameplayClipStats_encode(_inst, _buffer, _offset, _where = _GMFUNCTION_)
{
    buffer_seek(_buffer, buffer_seek_start, _offset);
    with (_inst)
    {
        // field: running, type: Bool
        if (!is_bool(self.running)) show_error($"{_where} :: self.running expected bool", true);
        buffer_write(_buffer, buffer_bool, self.running);

        // field: recording, type: Bool
        if (!is_bool(self.recording)) show_error($"{_where} :: self.recording expected bool", true);
        buffer_write(_buffer, buffer_bool, self.recording);

        // field: paused, type: Bool
        if (!is_bool(self.paused)) show_error($"{_where} :: self.paused expected bool", true);
        buffer_write(_buffer, buffer_bool, self.paused);

        // field: width, type: Int32
        if (!is_numeric(self.width)) show_error($"{_where} :: self.width expected number", true);
        buffer_write(_buffer, buffer_s32, self.width);

        // field: height, type: Int32
        if (!is_numeric(self.height)) show_error($"{_where} :: self.height expected number", true);
        buffer_write(_buffer, buffer_s32, self.height);

        // field: frame_rate, type: Int32
        if (!is_numeric(self.frame_rate)) show_error($"{_where} :: self.frame_rate expected number", true);
        buffer_write(_buffer, buffer_s32, self.frame_rate);

        // field: bitrate, type: Int32
        if (!is_numeric(self.bitrate)) show_error($"{_where} :: self.bitrate expected number", true);
        buffer_write(_buffer, buffer_s32, self.bitrate);

        // field: encoder, type: String
        if (!is_string(self.encoder)) show_error($"{_where} :: self.encoder expected string", true);
        __gameplay_clip_put_text(_buffer, self.encoder);

        // field: hardware, type: Bool
        if (!is_bool(self.hardware)) show_error($"{_where} :: self.hardware expected bool", true);
        buffer_write(_buffer, buffer_bool, self.hardware);

        // field: video_codec, type: String
        if (!is_string(self.video_codec)) show_error($"{_where} :: self.video_codec expected string", true);
        __gameplay_clip_put_text(_buffer, self.video_codec);

        // field: sound, type: Bool
        if (!is_bool(self.sound)) show_error($"{_where} :: self.sound expected bool", true);
        buffer_write(_buffer, buffer_bool, self.sound);

        // field: sound_message, type: String
        if (!is_string(self.sound_message)) show_error($"{_where} :: self.sound_message expected string", true);
        __gameplay_clip_put_text(_buffer, self.sound_message);

        // field: buffer_seconds, type: Float64
        if (!is_numeric(self.buffer_seconds)) show_error($"{_where} :: self.buffer_seconds expected number", true);
        buffer_write(_buffer, buffer_f64, self.buffer_seconds);

        // field: buffer_bytes, type: Float64
        if (!is_numeric(self.buffer_bytes)) show_error($"{_where} :: self.buffer_bytes expected number", true);
        buffer_write(_buffer, buffer_f64, self.buffer_bytes);

        // field: memory_bytes, type: Float64
        if (!is_numeric(self.memory_bytes)) show_error($"{_where} :: self.memory_bytes expected number", true);
        buffer_write(_buffer, buffer_f64, self.memory_bytes);

        // field: frames_captured, type: Int32
        if (!is_numeric(self.frames_captured)) show_error($"{_where} :: self.frames_captured expected number", true);
        buffer_write(_buffer, buffer_s32, self.frames_captured);

        // field: frames_encoded, type: Int32
        if (!is_numeric(self.frames_encoded)) show_error($"{_where} :: self.frames_encoded expected number", true);
        buffer_write(_buffer, buffer_s32, self.frames_encoded);

        // field: frames_dropped, type: Int32
        if (!is_numeric(self.frames_dropped)) show_error($"{_where} :: self.frames_dropped expected number", true);
        buffer_write(_buffer, buffer_s32, self.frames_dropped);

        // field: capture_ms, type: Float64
        if (!is_numeric(self.capture_ms)) show_error($"{_where} :: self.capture_ms expected number", true);
        buffer_write(_buffer, buffer_f64, self.capture_ms);

        // field: encode_ms, type: Float64
        if (!is_numeric(self.encode_ms)) show_error($"{_where} :: self.encode_ms expected number", true);
        buffer_write(_buffer, buffer_f64, self.encode_ms);

        // field: recorded_seconds, type: Float64
        if (!is_numeric(self.recorded_seconds)) show_error($"{_where} :: self.recorded_seconds expected number", true);
        buffer_write(_buffer, buffer_f64, self.recorded_seconds);

        // field: recorded_bytes, type: Float64
        if (!is_numeric(self.recorded_bytes)) show_error($"{_where} :: self.recorded_bytes expected number", true);
        buffer_write(_buffer, buffer_f64, self.recorded_bytes);

    }
}

/**
 * @func __GameplayClipStats_decode(_buffer, _offset)
 * @param {Id.Buffer} _buffer
 * @param {Real} _offset
 * @returns {Struct.GameplayClipStats}
 * @ignore
 */
function __GameplayClipStats_decode(_buffer, _offset)
{
    buffer_seek(_buffer, buffer_seek_start, _offset);

    var _inst = new GameplayClipStats();
    with (_inst)
    {
        // field: running, type: Bool
        self.running = bool(buffer_read(_buffer, buffer_bool));

        // field: recording, type: Bool
        self.recording = bool(buffer_read(_buffer, buffer_bool));

        // field: paused, type: Bool
        self.paused = bool(buffer_read(_buffer, buffer_bool));

        // field: width, type: Int32
        self.width = buffer_read(_buffer, buffer_s32);

        // field: height, type: Int32
        self.height = buffer_read(_buffer, buffer_s32);

        // field: frame_rate, type: Int32
        self.frame_rate = buffer_read(_buffer, buffer_s32);

        // field: bitrate, type: Int32
        self.bitrate = buffer_read(_buffer, buffer_s32);

        // field: encoder, type: String
        buffer_read(_buffer, buffer_u32);
        self.encoder = buffer_read(_buffer, buffer_string);

        // field: hardware, type: Bool
        self.hardware = bool(buffer_read(_buffer, buffer_bool));

        // field: video_codec, type: String
        buffer_read(_buffer, buffer_u32);
        self.video_codec = buffer_read(_buffer, buffer_string);

        // field: sound, type: Bool
        self.sound = bool(buffer_read(_buffer, buffer_bool));

        // field: sound_message, type: String
        buffer_read(_buffer, buffer_u32);
        self.sound_message = buffer_read(_buffer, buffer_string);

        // field: buffer_seconds, type: Float64
        self.buffer_seconds = buffer_read(_buffer, buffer_f64);

        // field: buffer_bytes, type: Float64
        self.buffer_bytes = buffer_read(_buffer, buffer_f64);

        // field: memory_bytes, type: Float64
        self.memory_bytes = buffer_read(_buffer, buffer_f64);

        // field: frames_captured, type: Int32
        self.frames_captured = buffer_read(_buffer, buffer_s32);

        // field: frames_encoded, type: Int32
        self.frames_encoded = buffer_read(_buffer, buffer_s32);

        // field: frames_dropped, type: Int32
        self.frames_dropped = buffer_read(_buffer, buffer_s32);

        // field: capture_ms, type: Float64
        self.capture_ms = buffer_read(_buffer, buffer_f64);

        // field: encode_ms, type: Float64
        self.encode_ms = buffer_read(_buffer, buffer_f64);

        // field: recorded_seconds, type: Float64
        self.recorded_seconds = buffer_read(_buffer, buffer_f64);

        // field: recorded_bytes, type: Float64
        self.recorded_bytes = buffer_read(_buffer, buffer_f64);

    }

    return _inst;
}

// #####################################################################
// # Functions
// #####################################################################

// Skipping function gameplay_clip_get_version (no wrapper is required)


// Skipping function gameplay_clip_is_supported (no wrapper is required)


/**
 * @returns {Struct.GameplayClipSupport}
 */
function gameplay_clip_get_support()
{
    var __available__ = __GMGameplayClips_is_available();
    if (!__available__) return;

    var __ret_buffer__ = __ext_core_get_ret_buffer();

    var __return_value__ = __gameplay_clip_get_support(buffer_get_address(__ret_buffer__), buffer_get_size(__ret_buffer__));
    if (os_browser != browser_not_a_browser) buffer_set_used_size(__ret_buffer__, buffer_get_size(__ret_buffer__));   // patch_callbacks_web.py

    var __result__ = undefined;
    __result__ = __GameplayClipSupport_decode(__ret_buffer__, buffer_tell(__ret_buffer__));
    return __result__;
}

// Skipping function gameplay_clip_last_error (no wrapper is required)


// Skipping function gameplay_clip_shutdown (no wrapper is required)


/**
 * @param {Struct.GameplayClipOptions} _options
 * @param {Function} _callback
 * @returns {Real}
 */
function gameplay_clip_start(_options, _callback)
{
    var __available__ = __GMGameplayClips_is_available();
    if (!__available__) return;

    var __dispatcher__ = __GMGameplayClips_get_dispatcher();

    var __args_buffer__ = __ext_core_get_args_buffer();

    // param: _options, type: optional<struct GameplayClipOptions>
    if (is_undefined(_options))
    {
        buffer_write(__args_buffer__, buffer_bool, false);
    }
    else
    {
        buffer_write(__args_buffer__, buffer_bool, true);
        if (_options.__uid != 3946940623) show_error($"{_GMFUNCTION_} :: _options expected GameplayClipOptions", true);
        __GameplayClipOptions_encode(_options, __args_buffer__, buffer_tell(__args_buffer__), _GMFUNCTION_);
    }

    // param: _callback, type: optional<Function>
    if (is_undefined(_callback))
    {
        buffer_write(__args_buffer__, buffer_bool, false);
    }
    else
    {
        buffer_write(__args_buffer__, buffer_bool, true);
        if (!is_callable(_callback)) show_error($"{_GMFUNCTION_} :: _callback expected callable type", true);
        var _callback_handle = __ext_core_function_register(_callback, __dispatcher__);
        buffer_write(__args_buffer__, buffer_u64, _callback_handle);
    }

    var __return_value__ = __gameplay_clip_start(buffer_get_address(__args_buffer__), buffer_tell(__args_buffer__));

    return __return_value__;
}

// Skipping function gameplay_clip_stop (no wrapper is required)


/**
 * @param {String} _path
 * @param {Real} _seconds
 * @param {Function} _callback
 * @returns {Real}
 */
function gameplay_clip_save_last(_path, _seconds, _callback)
{
    var __available__ = __GMGameplayClips_is_available();
    if (!__available__) return;

    var __dispatcher__ = __GMGameplayClips_get_dispatcher();

    var __args_buffer__ = __ext_core_get_args_buffer();

    // param: _path, type: String
    if (!is_string(_path)) show_error($"{_GMFUNCTION_} :: _path expected string", true);
    __gameplay_clip_put_text(__args_buffer__, _path);

    // param: _seconds, type: Float64
    if (!is_numeric(_seconds)) show_error($"{_GMFUNCTION_} :: _seconds expected number", true);
    buffer_write(__args_buffer__, buffer_f64, _seconds);

    // param: _callback, type: optional<Function>
    if (is_undefined(_callback))
    {
        buffer_write(__args_buffer__, buffer_bool, false);
    }
    else
    {
        buffer_write(__args_buffer__, buffer_bool, true);
        if (!is_callable(_callback)) show_error($"{_GMFUNCTION_} :: _callback expected callable type", true);
        var _callback_handle = __ext_core_function_register(_callback, __dispatcher__);
        buffer_write(__args_buffer__, buffer_u64, _callback_handle);
    }

    var __return_value__ = __gameplay_clip_save_last(buffer_get_address(__args_buffer__), buffer_tell(__args_buffer__));

    return __return_value__;
}

/**
 * @param {String} _path
 * @param {Function} _callback
 * @returns {Real}
 */
function gameplay_clip_record_start(_path, _callback)
{
    var __available__ = __GMGameplayClips_is_available();
    if (!__available__) return;

    var __dispatcher__ = __GMGameplayClips_get_dispatcher();

    var __args_buffer__ = __ext_core_get_args_buffer();

    // param: _path, type: String
    if (!is_string(_path)) show_error($"{_GMFUNCTION_} :: _path expected string", true);
    __gameplay_clip_put_text(__args_buffer__, _path);

    // param: _callback, type: optional<Function>
    if (is_undefined(_callback))
    {
        buffer_write(__args_buffer__, buffer_bool, false);
    }
    else
    {
        buffer_write(__args_buffer__, buffer_bool, true);
        if (!is_callable(_callback)) show_error($"{_GMFUNCTION_} :: _callback expected callable type", true);
        var _callback_handle = __ext_core_function_register(_callback, __dispatcher__);
        buffer_write(__args_buffer__, buffer_u64, _callback_handle);
    }

    var __return_value__ = __gameplay_clip_record_start(buffer_get_address(__args_buffer__), buffer_tell(__args_buffer__));

    return __return_value__;
}

// Skipping function gameplay_clip_record_stop (no wrapper is required)


// Skipping function gameplay_clip_record_cancel (no wrapper is required)


// Skipping function gameplay_clip_set_paused (no wrapper is required)


// Skipping function gameplay_clip_clear_buffer (no wrapper is required)


// Skipping function gameplay_clip_is_running (no wrapper is required)


// Skipping function gameplay_clip_is_recording (no wrapper is required)


/**
 * @returns {Struct.GameplayClipStats}
 */
function gameplay_clip_get_stats()
{
    var __available__ = __GMGameplayClips_is_available();
    if (!__available__) return;

    var __ret_buffer__ = __ext_core_get_ret_buffer();

    var __return_value__ = __gameplay_clip_get_stats(buffer_get_address(__ret_buffer__), buffer_get_size(__ret_buffer__));
    if (os_browser != browser_not_a_browser) buffer_set_used_size(__ret_buffer__, buffer_get_size(__ret_buffer__));   // patch_callbacks_web.py

    var __result__ = undefined;
    __result__ = __GameplayClipStats_decode(__ret_buffer__, buffer_tell(__ret_buffer__));
    return __result__;
}

/**
 * @param {String} _path
 * @param {String} _text
 * @param {Function} _callback
 * @returns {Real}
 */
function gameplay_clip_share(_path, _text, _callback)
{
    var __available__ = __GMGameplayClips_is_available();
    if (!__available__) return;

    var __dispatcher__ = __GMGameplayClips_get_dispatcher();

    var __args_buffer__ = __ext_core_get_args_buffer();

    // param: _path, type: String
    if (!is_string(_path)) show_error($"{_GMFUNCTION_} :: _path expected string", true);
    __gameplay_clip_put_text(__args_buffer__, _path);

    // param: _text, type: String
    if (!is_string(_text)) show_error($"{_GMFUNCTION_} :: _text expected string", true);
    __gameplay_clip_put_text(__args_buffer__, _text);

    // param: _callback, type: optional<Function>
    if (is_undefined(_callback))
    {
        buffer_write(__args_buffer__, buffer_bool, false);
    }
    else
    {
        buffer_write(__args_buffer__, buffer_bool, true);
        if (!is_callable(_callback)) show_error($"{_GMFUNCTION_} :: _callback expected callable type", true);
        var _callback_handle = __ext_core_function_register(_callback, __dispatcher__);
        buffer_write(__args_buffer__, buffer_u64, _callback_handle);
    }

    var __return_value__ = __gameplay_clip_share(buffer_get_address(__args_buffer__), buffer_tell(__args_buffer__));

    return __return_value__;
}

// Skipping function gameplay_clip_download (no wrapper is required)


// Skipping function gameplay_clip_get_url (no wrapper is required)


// Skipping function gameplay_clip_delete (no wrapper is required)


// Skipping function gameplay_clip_core_set_folder (no wrapper is required)


// Skipping function gameplay_clip_core_set_graphics (no wrapper is required)


// Skipping function gameplay_clip_core_frame_due (no wrapper is required)


// Skipping function gameplay_clip_core_frame_size (no wrapper is required)


// Skipping function gameplay_clip_core_copy_screen (no wrapper is required)


// Skipping function gameplay_clip_core_frame_swapped (no wrapper is required)


// Skipping function gameplay_clip_core_frame_add (no wrapper is required)


/// @ignore
function __GMGameplayClips_get_decoders()
{
    static __decoders__ = [
        __GameplayClipOptions_decode,
        __GameplayClipEvent_decode,
        __GameplayClipSupport_decode,
        __GameplayClipStats_decode
    ];
    return __decoders__;
}
/// @ignore
function __GMGameplayClips_get_dispatcher()
{
    static __dispatcher__ = new __GMNativeFunctionDispatcher(function(_buffer, _size) {
        // tools/patch_callbacks_web.py
        var _n = __GMGameplayClips_invocation_handler(_buffer, _size);
        if (_n > 0 && os_browser != browser_not_a_browser)
        {
            var _b = __ext_core_get_async_buffer(); // writes "undefined" over the first byte
            buffer_set_used_size(_b, _n);
            buffer_poke(_b, 0, buffer_u8, EXT_CORE_GM_TYPE_ARRAY);
        }
        return _n;
    }, __GMGameplayClips_get_decoders());
    return __dispatcher__;
}
/// @ignore
function __GMGameplayClips_is_available()
{
    static __available__ = extension_exists("GMGameplayClips");
    return __available__;
}
// #####################################################################
// # Exports
// #####################################################################

#export GameplayClipError, GameplayClipEventType, GameplayClipSound, GameplayClipQuality, GameplayClipEncoder, GameplayClipOptions, GameplayClipEvent, GameplayClipSupport, GameplayClipStats, gameplay_clip_get_support, gameplay_clip_start, gameplay_clip_save_last, gameplay_clip_record_start, gameplay_clip_get_stats, gameplay_clip_share
