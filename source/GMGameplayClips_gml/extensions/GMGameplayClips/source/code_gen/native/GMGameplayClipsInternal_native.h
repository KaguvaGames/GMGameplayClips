// ##### extgen :: Auto-generated file do not edit!! #####

#pragma once
#include <cstdint>
#include <string_view>
#include <vector>
#include <array>
#include <optional>
#include "core/GMExtWire.h"

namespace gm_consts
{
}


namespace gm_enums
{
    enum class GameplayClipError : std::int32_t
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
    };

    enum class GameplayClipEventType : std::int32_t
    {
        Started = 1,
        Progress = 2,
        Saved = 3,
        Failed = 4,
        Stopped = 5,
        Shared = 6
    };

    enum class GameplayClipSound : std::int32_t
    {
        None = 0,
        Game = 1
    };

    enum class GameplayClipQuality : std::int32_t
    {
        Low = 0,
        Medium = 1,
        High = 2
    };

    enum class GameplayClipEncoder : std::int32_t
    {
        Auto = 0,
        Hardware = 1,
        Software = 2
    };

}


namespace gm_structs
{
    struct GameplayClipOptions;
    struct GameplayClipEvent;
    struct GameplayClipSupport;
    struct GameplayClipStats;

    struct GameplayClipOptions
    {
        std::optional<std::int32_t> width;
        std::optional<std::int32_t> height;
        std::optional<std::int32_t> frame_rate;
        std::optional<double> buffer_seconds;
        std::optional<std::int32_t> buffer_max_megabytes;
        std::optional<std::int32_t> quality;
        std::optional<std::int32_t> bitrate;
        std::optional<std::int32_t> sound;
        std::optional<std::int32_t> encoder;
    };

    struct GameplayClipEvent
    {
        std::int32_t type;
        std::int32_t error;
        std::string message;
        std::string path;
        double progress;
        double seconds;
        double bytes;
        std::int32_t frames;
        std::int32_t width;
        std::int32_t height;
    };

    struct GameplayClipSupport
    {
        bool supported;
        std::string reason;
        std::string video_codec;
        std::string sound_codec;
        bool sound;
        std::string sound_reason;
        bool share_menu;
        bool download;
    };

    struct GameplayClipStats
    {
        bool running;
        bool recording;
        bool paused;
        std::int32_t width;
        std::int32_t height;
        std::int32_t frame_rate;
        std::int32_t bitrate;
        std::string encoder;
        bool hardware;
        std::string video_codec;
        bool sound;
        std::string sound_message;
        double buffer_seconds;
        double buffer_bytes;
        double memory_bytes;
        std::int32_t frames_captured;
        std::int32_t frames_encoded;
        std::int32_t frames_dropped;
        double capture_ms;
        double encode_ms;
        double recorded_seconds;
        double recorded_bytes;
    };

}

namespace gm::wire::codec
{
    template<>
    inline void writeValue<gm_structs::GameplayClipOptions>(gm::byteio::IByteWriter& _buf, const gm_structs::GameplayClipOptions& obj)
    {
        gm::wire::codec::writeValue(_buf, obj.width);
        gm::wire::codec::writeValue(_buf, obj.height);
        gm::wire::codec::writeValue(_buf, obj.frame_rate);
        gm::wire::codec::writeValue(_buf, obj.buffer_seconds);
        gm::wire::codec::writeValue(_buf, obj.buffer_max_megabytes);
        gm::wire::codec::writeValue(_buf, obj.quality);
        gm::wire::codec::writeValue(_buf, obj.bitrate);
        gm::wire::codec::writeValue(_buf, obj.sound);
        gm::wire::codec::writeValue(_buf, obj.encoder);
    }

    template<>
    inline gm_structs::GameplayClipOptions readValue<gm_structs::GameplayClipOptions>(gm::byteio::BufferReader& _buf)
    {
        gm_structs::GameplayClipOptions obj;
        obj.width = gm::wire::codec::readOptional<std::int32_t>(_buf);
        obj.height = gm::wire::codec::readOptional<std::int32_t>(_buf);
        obj.frame_rate = gm::wire::codec::readOptional<std::int32_t>(_buf);
        obj.buffer_seconds = gm::wire::codec::readOptional<double>(_buf);
        obj.buffer_max_megabytes = gm::wire::codec::readOptional<std::int32_t>(_buf);
        obj.quality = gm::wire::codec::readOptional<std::int32_t>(_buf);
        obj.bitrate = gm::wire::codec::readOptional<std::int32_t>(_buf);
        obj.sound = gm::wire::codec::readOptional<std::int32_t>(_buf);
        obj.encoder = gm::wire::codec::readOptional<std::int32_t>(_buf);
        return obj;
    }

    template<>
    inline void writeValue<gm_structs::GameplayClipEvent>(gm::byteio::IByteWriter& _buf, const gm_structs::GameplayClipEvent& obj)
    {
        gm::wire::codec::writeValue(_buf, obj.type);
        gm::wire::codec::writeValue(_buf, obj.error);
        gm::wire::codec::writeValue(_buf, obj.message);
        gm::wire::codec::writeValue(_buf, obj.path);
        gm::wire::codec::writeValue(_buf, obj.progress);
        gm::wire::codec::writeValue(_buf, obj.seconds);
        gm::wire::codec::writeValue(_buf, obj.bytes);
        gm::wire::codec::writeValue(_buf, obj.frames);
        gm::wire::codec::writeValue(_buf, obj.width);
        gm::wire::codec::writeValue(_buf, obj.height);
    }

    template<>
    inline gm_structs::GameplayClipEvent readValue<gm_structs::GameplayClipEvent>(gm::byteio::BufferReader& _buf)
    {
        gm_structs::GameplayClipEvent obj;
        obj.type = gm::wire::codec::readValue<std::int32_t>(_buf);
        obj.error = gm::wire::codec::readValue<std::int32_t>(_buf);
        obj.message = gm::wire::codec::readValue<std::string>(_buf);
        obj.path = gm::wire::codec::readValue<std::string>(_buf);
        obj.progress = gm::wire::codec::readValue<double>(_buf);
        obj.seconds = gm::wire::codec::readValue<double>(_buf);
        obj.bytes = gm::wire::codec::readValue<double>(_buf);
        obj.frames = gm::wire::codec::readValue<std::int32_t>(_buf);
        obj.width = gm::wire::codec::readValue<std::int32_t>(_buf);
        obj.height = gm::wire::codec::readValue<std::int32_t>(_buf);
        return obj;
    }

    template<>
    inline void writeValue<gm_structs::GameplayClipSupport>(gm::byteio::IByteWriter& _buf, const gm_structs::GameplayClipSupport& obj)
    {
        gm::wire::codec::writeValue(_buf, obj.supported);
        gm::wire::codec::writeValue(_buf, obj.reason);
        gm::wire::codec::writeValue(_buf, obj.video_codec);
        gm::wire::codec::writeValue(_buf, obj.sound_codec);
        gm::wire::codec::writeValue(_buf, obj.sound);
        gm::wire::codec::writeValue(_buf, obj.sound_reason);
        gm::wire::codec::writeValue(_buf, obj.share_menu);
        gm::wire::codec::writeValue(_buf, obj.download);
    }

    template<>
    inline gm_structs::GameplayClipSupport readValue<gm_structs::GameplayClipSupport>(gm::byteio::BufferReader& _buf)
    {
        gm_structs::GameplayClipSupport obj;
        obj.supported = gm::wire::codec::readValue<bool>(_buf);
        obj.reason = gm::wire::codec::readValue<std::string>(_buf);
        obj.video_codec = gm::wire::codec::readValue<std::string>(_buf);
        obj.sound_codec = gm::wire::codec::readValue<std::string>(_buf);
        obj.sound = gm::wire::codec::readValue<bool>(_buf);
        obj.sound_reason = gm::wire::codec::readValue<std::string>(_buf);
        obj.share_menu = gm::wire::codec::readValue<bool>(_buf);
        obj.download = gm::wire::codec::readValue<bool>(_buf);
        return obj;
    }

    template<>
    inline void writeValue<gm_structs::GameplayClipStats>(gm::byteio::IByteWriter& _buf, const gm_structs::GameplayClipStats& obj)
    {
        gm::wire::codec::writeValue(_buf, obj.running);
        gm::wire::codec::writeValue(_buf, obj.recording);
        gm::wire::codec::writeValue(_buf, obj.paused);
        gm::wire::codec::writeValue(_buf, obj.width);
        gm::wire::codec::writeValue(_buf, obj.height);
        gm::wire::codec::writeValue(_buf, obj.frame_rate);
        gm::wire::codec::writeValue(_buf, obj.bitrate);
        gm::wire::codec::writeValue(_buf, obj.encoder);
        gm::wire::codec::writeValue(_buf, obj.hardware);
        gm::wire::codec::writeValue(_buf, obj.video_codec);
        gm::wire::codec::writeValue(_buf, obj.sound);
        gm::wire::codec::writeValue(_buf, obj.sound_message);
        gm::wire::codec::writeValue(_buf, obj.buffer_seconds);
        gm::wire::codec::writeValue(_buf, obj.buffer_bytes);
        gm::wire::codec::writeValue(_buf, obj.memory_bytes);
        gm::wire::codec::writeValue(_buf, obj.frames_captured);
        gm::wire::codec::writeValue(_buf, obj.frames_encoded);
        gm::wire::codec::writeValue(_buf, obj.frames_dropped);
        gm::wire::codec::writeValue(_buf, obj.capture_ms);
        gm::wire::codec::writeValue(_buf, obj.encode_ms);
        gm::wire::codec::writeValue(_buf, obj.recorded_seconds);
        gm::wire::codec::writeValue(_buf, obj.recorded_bytes);
    }

    template<>
    inline gm_structs::GameplayClipStats readValue<gm_structs::GameplayClipStats>(gm::byteio::BufferReader& _buf)
    {
        gm_structs::GameplayClipStats obj;
        obj.running = gm::wire::codec::readValue<bool>(_buf);
        obj.recording = gm::wire::codec::readValue<bool>(_buf);
        obj.paused = gm::wire::codec::readValue<bool>(_buf);
        obj.width = gm::wire::codec::readValue<std::int32_t>(_buf);
        obj.height = gm::wire::codec::readValue<std::int32_t>(_buf);
        obj.frame_rate = gm::wire::codec::readValue<std::int32_t>(_buf);
        obj.bitrate = gm::wire::codec::readValue<std::int32_t>(_buf);
        obj.encoder = gm::wire::codec::readValue<std::string>(_buf);
        obj.hardware = gm::wire::codec::readValue<bool>(_buf);
        obj.video_codec = gm::wire::codec::readValue<std::string>(_buf);
        obj.sound = gm::wire::codec::readValue<bool>(_buf);
        obj.sound_message = gm::wire::codec::readValue<std::string>(_buf);
        obj.buffer_seconds = gm::wire::codec::readValue<double>(_buf);
        obj.buffer_bytes = gm::wire::codec::readValue<double>(_buf);
        obj.memory_bytes = gm::wire::codec::readValue<double>(_buf);
        obj.frames_captured = gm::wire::codec::readValue<std::int32_t>(_buf);
        obj.frames_encoded = gm::wire::codec::readValue<std::int32_t>(_buf);
        obj.frames_dropped = gm::wire::codec::readValue<std::int32_t>(_buf);
        obj.capture_ms = gm::wire::codec::readValue<double>(_buf);
        obj.encode_ms = gm::wire::codec::readValue<double>(_buf);
        obj.recorded_seconds = gm::wire::codec::readValue<double>(_buf);
        obj.recorded_bytes = gm::wire::codec::readValue<double>(_buf);
        return obj;
    }

}

namespace gm::wire::details
{
    template<>
    struct gm_struct_traits<gm_structs::GameplayClipOptions>
    {
        static constexpr bool is_gm_struct = true;
        static constexpr std::uint32_t codec_id = 0;
    };

    template<>
    struct gm_struct_traits<gm_structs::GameplayClipEvent>
    {
        static constexpr bool is_gm_struct = true;
        static constexpr std::uint32_t codec_id = 1;
    };

    template<>
    struct gm_struct_traits<gm_structs::GameplayClipSupport>
    {
        static constexpr bool is_gm_struct = true;
        static constexpr std::uint32_t codec_id = 2;
    };

    template<>
    struct gm_struct_traits<gm_structs::GameplayClipStats>
    {
        static constexpr bool is_gm_struct = true;
        static constexpr std::uint32_t codec_id = 3;
    };

}

std::string gameplay_clip_get_version();
bool gameplay_clip_is_supported();
gm_structs::GameplayClipSupport gameplay_clip_get_support();
std::string gameplay_clip_last_error();
std::int32_t gameplay_clip_shutdown();
std::int32_t gameplay_clip_start(const std::optional<gm_structs::GameplayClipOptions>& options, const std::optional<gm::wire::GMFunction>& callback);
std::int32_t gameplay_clip_stop();
std::int32_t gameplay_clip_save_last(std::string_view path, double seconds, const std::optional<gm::wire::GMFunction>& callback);
std::int32_t gameplay_clip_record_start(std::string_view path, const std::optional<gm::wire::GMFunction>& callback);
std::int32_t gameplay_clip_record_stop();
std::int32_t gameplay_clip_record_cancel();
std::int32_t gameplay_clip_set_paused(bool paused);
std::int32_t gameplay_clip_clear_buffer();
bool gameplay_clip_is_running();
bool gameplay_clip_is_recording();
gm_structs::GameplayClipStats gameplay_clip_get_stats();
std::int32_t gameplay_clip_share(std::string_view path, std::string_view text, const std::optional<gm::wire::GMFunction>& callback);
std::int32_t gameplay_clip_download(std::string_view path);
std::string gameplay_clip_get_url(std::string_view path);
std::int32_t gameplay_clip_delete(std::string_view path);
std::int32_t gameplay_clip_core_set_folder(std::string_view folder);
std::int32_t gameplay_clip_core_set_graphics(double device, double context);
std::int32_t gameplay_clip_core_frame_due(double source_width, double source_height, double screen);
std::int32_t gameplay_clip_core_frame_size();
std::int32_t gameplay_clip_core_copy_screen(double step, double width, double height);
std::int32_t gameplay_clip_core_frame_swapped();
std::int32_t gameplay_clip_core_frame_add(double microseconds);
