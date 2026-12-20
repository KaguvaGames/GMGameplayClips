// GMGameplayClips: what the parts give each other. No platform code and no GameMaker here
#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace gmgc
{
    enum Err : std::int32_t
    {
        Ok = 0, NotSupported = -1, InvalidArgument = -2, NotRunning = -3, AlreadyRunning = -4, AlreadyRecording = -5, NotRecording = -6,
        NothingRecorded = -7, EncoderFailed = -8, FileFailed = -9, FileNotFound = -10, GraphicsFailed = -11, Cancelled = -12, Busy = -13
    };
    enum EventType : std::int32_t { Started = 1, Progress = 2, Saved = 3, Failed = 4, Stopped = 5, Shared = 6 };
    enum EncoderChoice : std::int32_t { Auto = 0, Hardware = 1, Software = 2 };

    struct Event
    {
        std::int32_t type = 0, error = Ok;
        std::string message, path;
        double progress = 0, seconds = 0, bytes = 0;
        std::int32_t frames = 0, width = 0, height = 0;
    };
    using Callback = std::function<void(const Event&)>;

    enum class VideoCodec { None, H264, Vp9 };
    enum class SoundCodec { None, Aac, Opus };

    constexpr int kSoundRate = 48000;    // every sound in a clip: stereo, 48000

    inline std::int64_t now_us()
    {
        return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    // One picture on its way from the graphics card to the encoder: NV12 rows (video range, BT.709), or a system picture (Apple's CVPixelBuffer)
    struct Frame
    {
        std::int64_t pts = 0;    // microseconds of clip time
        bool key = false;
        const std::uint8_t* nv12 = nullptr;    // `height` rows of light, then height / 2 rows of colour
        int stride = 0;
        void* system = nullptr;
        std::shared_ptr<void> hold;    // gives the memory back when the last copy of the frame is gone
    };

    struct Packet
    {
        bool video = true, key = false;
        std::int64_t pts = 0;    // video: microseconds; sound: samples
        std::vector<std::uint8_t> data;
    };
    using PacketPtr = std::shared_ptr<const Packet>;

    // What a player must know before the first picture
    struct VideoFormat
    {
        VideoCodec codec = VideoCodec::None;
        int width = 0, height = 0, fps = 30;
        std::vector<std::uint8_t> config;    // the contents of avcC or vpcC
    };
    struct SoundFormat
    {
        SoundCodec codec = SoundCodec::None;
        std::vector<std::uint8_t> config;    // AAC: AudioSpecificConfig. Opus: nothing
        int priming = 0;    // samples at the start that are the encoder's own silence
        int frame = 1024;    // samples in a packet
        int bitrate = 128000;
    };

    struct VideoSettings
    {
        int width = 0, height = 0, fps = 30, bitrate = 0, choice = Auto;
    };

    // The system's encoders. They are used by one thread, but may answer from another
    struct VideoEncoder
    {
        std::function<void(Packet&&)> sink;
        VideoFormat format;    // config is complete before the first packet arrives
        std::string name;
        bool hardware = false;
        virtual ~VideoEncoder() = default;
        virtual bool open(const VideoSettings& s, std::string& why) = 0;
        virtual bool encode(const Frame& f, std::string& why) = 0;
        virtual void poll() {}    // hands over what is finished, without waiting
        virtual bool flush(std::string& why) = 0;    // everything that went in has come out
    };
    struct SoundEncoder
    {
        std::function<void(Packet&&)> sink;
        SoundFormat format;
        virtual ~SoundEncoder() = default;
        virtual bool open(std::string& why) = 0;
        virtual bool encode(const float* stereo, std::int64_t pts, std::string& why) = 0;    // format.frame samples
        virtual bool flush(std::string& why) = 0;
        virtual void poll() {}    // hands over what is finished, without waiting
    };

    // Takes the picture of the surface that is the target now. Game thread only
    struct Grabber
    {
        std::function<void(Frame&&)> sink;
        bool screen = false;    // the picture is the window, not a surface
        virtual ~Grabber() = default;
        virtual bool packed() const = 0;    // wants NV12 packed four bytes to a pixel: (width / 4) x (height * 3 / 2)
        virtual bool submit(int width, int height, std::int64_t pts, std::string& why) = 0;    // false with an empty `why`: no room, left out
        virtual void poll(bool all) = 0;    // hands over what the graphics card has finished; all: waits for it
        virtual double memory() const = 0;
    };

    // Where the game's sound comes from. It calls the sink from a thread of its own
    struct SoundSource
    {
        // stereo or not, any rate; `when` is the time (now_us) at which the first sample was mixed
        using Sink = std::function<void(const float* samples, int frames, int channels, int rate, std::int64_t when)>;
        virtual ~SoundSource() = default;
        virtual bool start(Sink sink, std::string& why) = 0;
        virtual void stop() = 0;    // after it, the sink is never called again
    };

    struct Support
    {
        bool video = false, sound = false, sound_codec_ok = false;
        std::string reason, sound_reason;
        VideoCodec video_codec = VideoCodec::None;
        SoundCodec sound_codec = SoundCodec::None;
        bool share_menu = false;
    };

    // One file for each system has these
    namespace platform
    {
        Support support();
        std::unique_ptr<VideoEncoder> video_encoder();
        std::unique_ptr<SoundEncoder> sound_encoder();
        std::unique_ptr<SoundSource> sound_source();
        std::unique_ptr<Grabber> grabber();
        std::int32_t set_graphics(void* device, void* context);
        std::int32_t copy_screen(int step, int width, int height, std::string& why);
        bool target_swapped();
        void share(const std::string& path, const std::string& text, Callback done);
        void name_thread(const char* name);    // also: slightly below the game's priority
    }
}
