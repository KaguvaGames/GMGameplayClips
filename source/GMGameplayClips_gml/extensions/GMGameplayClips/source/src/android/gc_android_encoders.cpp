// GMGameplayClips on Android: the phone's own H.264 and AAC encoders (MediaCodec, from the NDK)
#include "core/gc_bits.h"
#include "core/gc_types.h"

#include <algorithm>
#include <cstring>
#include <dlfcn.h>
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaFormat.h>

namespace gmgc
{
    namespace
    {
        constexpr int kNv12 = 21, kPlanar = 19;    // COLOR_FormatYUV420SemiPlanar, COLOR_FormatYUV420Planar

        // Functions that older phones don't have (the extension works from Android 5 on)
        struct Newer
        {
            media_status_t (*set)(AMediaCodec*, const AMediaFormat*) = nullptr;    // Android 8
            media_status_t (*name)(AMediaCodec*, char**) = nullptr;    // Android 9
            void (*release_name)(AMediaCodec*, char*) = nullptr;
            AMediaFormat* (*input)(AMediaCodec*) = nullptr;
            Newer()
            {
                void* lib = dlopen("libmediandk.so", RTLD_NOW);
                if (!lib) return;
                set = reinterpret_cast<decltype(set)>(dlsym(lib, "AMediaCodec_setParameters"));
                name = reinterpret_cast<decltype(name)>(dlsym(lib, "AMediaCodec_getName"));
                release_name = reinterpret_cast<decltype(release_name)>(dlsym(lib, "AMediaCodec_releaseName"));
                input = reinterpret_cast<decltype(input)>(dlsym(lib, "AMediaCodec_getInputFormat"));
            }
        };
        const Newer& newer() { static const Newer n; return n; }

        std::string name_of(AMediaCodec* c)
        {
            char* s = nullptr;
            if (!newer().name || !newer().release_name || newer().name(c, &s) != AMEDIA_OK || !s) return {};
            std::string r = s;
            newer().release_name(c, s);
            return r;
        }
        bool is_software(const std::string& n) { return n.rfind("c2.android.", 0) == 0 || n.rfind("OMX.google.", 0) == 0 || n.find("goldfish") != std::string::npos; }
        std::string failed(const char* what, long code) { return std::string(what) + " failed (" + std::to_string(code) + ")"; }

        // What both encoders do
        class Codec
        {
        public:
            ~Codec() { close(); }
            void close()
            {
                if (!codec) return;
                if (running_) AMediaCodec_stop(codec);
                AMediaCodec_delete(codec);
                codec = nullptr;
                running_ = false;
            }
            bool begin(AMediaFormat* f, std::string& why)
            {
                media_status_t s = AMediaCodec_configure(codec, f, nullptr, nullptr, AMEDIACODEC_CONFIGURE_FLAG_ENCODE);
                if (s == AMEDIA_OK) s = AMediaCodec_start(codec);
                running_ = s == AMEDIA_OK;
                if (!running_) { why = failed("starting the encoder", s); close(); }
                return running_;
            }
            // A place for what goes in; what is finished comes out meanwhile
            template <class F>
            std::uint8_t* room(std::size_t need, ssize_t& index, F out, std::string& why)
            {
                for (const std::int64_t t = now_us(); now_us() - t < 2000000;)
                {
                    if (!drain(0, out, why)) return nullptr;
                    index = AMediaCodec_dequeueInputBuffer(codec, 10000);
                    if (index >= 0)
                    {
                        std::size_t size = 0;
                        std::uint8_t* p = AMediaCodec_getInputBuffer(codec, static_cast<std::size_t>(index), &size);
                        if (p && size >= need) return p;
                        why = "the encoder's memory is too small (" + std::to_string(size) + " bytes for " + std::to_string(need) + ")";
                        return nullptr;
                    }
                    if (index != AMEDIACODEC_INFO_TRY_AGAIN_LATER) { why = failed("the encoder", index); return nullptr; }
                }
                why = "the encoder doesn't answer";
                return nullptr;
            }
            // out(data, size, time, flags). False: an error
            template <class F>
            bool drain(std::int64_t wait, F out, std::string& why)
            {
                for (;;)
                {
                    AMediaCodecBufferInfo i{};
                    const ssize_t n = AMediaCodec_dequeueOutputBuffer(codec, &i, wait);
                    if (n == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED || n == AMEDIACODEC_INFO_OUTPUT_BUFFERS_CHANGED) continue;
                    if (n == AMEDIACODEC_INFO_TRY_AGAIN_LATER) return true;
                    if (n < 0) { why = failed("the encoder", n); return false; }
                    std::size_t size = 0;
                    const std::uint8_t* p = AMediaCodec_getOutputBuffer(codec, static_cast<std::size_t>(n), &size);
                    if (p && i.size > 0) out(p + i.offset, static_cast<std::size_t>(i.size), i.presentationTimeUs, i.flags);
                    (void)AMediaCodec_releaseOutputBuffer(codec, static_cast<std::size_t>(n), false);
                    if (i.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) { ended = true; return true; }
                }
            }
            template <class F>
            bool finish(F out, std::string& why)
            {
                ssize_t index = -1;
                if (!room(0, index, out, why)) return false;
                (void)AMediaCodec_queueInputBuffer(codec, static_cast<std::size_t>(index), 0, 0, 0, AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
                for (const std::int64_t t = now_us(); !ended && now_us() - t < 3000000;)
                    if (!drain(20000, out, why)) return false;
                return true;
            }
            AMediaCodec* codec = nullptr;
            bool ended = false;

        private:
            bool running_ = false;
        };

        class McVideo final : public VideoEncoder
        {
        public:
            bool open(const VideoSettings& s, std::string& why) override
            {
                format.codec = VideoCodec::H264;
                format.width = s.width;
                format.height = s.height;
                format.fps = s.fps;
                for (const int colour : {kNv12, kPlanar})
                {
                    std::string n;
                    if (s.choice == Software)
                        for (const char* i : {"c2.android.avc.encoder", "OMX.google.h264.encoder"})
                        {
                            c_.codec = AMediaCodec_createCodecByName(i);
                            n = i;
                            if (c_.codec) break;
                        }
                    else
                    {
                        c_.codec = AMediaCodec_createEncoderByType("video/avc");
                        if (c_.codec) n = name_of(c_.codec);
                    }
                    if (!c_.codec) { why = s.choice == Software ? "this phone has no software encoder" : "this phone has no H.264 encoder"; return false; }
                    hardware = !is_software(n);
                    if (s.choice == Hardware && !hardware) { why = "this phone has no hardware encoder"; c_.close(); return false; }
                    AMediaFormat* f = AMediaFormat_new();
                    AMediaFormat_setString(f, "mime", "video/avc");
                    AMediaFormat_setInt32(f, "width", s.width);
                    AMediaFormat_setInt32(f, "height", s.height);
                    AMediaFormat_setInt32(f, "color-format", colour);
                    AMediaFormat_setInt32(f, "bitrate", s.bitrate);
                    AMediaFormat_setInt32(f, "frame-rate", s.fps);
                    AMediaFormat_setInt32(f, "i-frame-interval", 1);
                    AMediaFormat_setInt32(f, "stride", s.width);
                    AMediaFormat_setInt32(f, "slice-height", s.height);
                    AMediaFormat_setInt32(f, "color-standard", 1);    // BT.709
                    AMediaFormat_setInt32(f, "color-range", 2);    // video range
                    AMediaFormat_setInt32(f, "color-transfer", 3);
                    AMediaFormat_setInt32(f, "priority", 0);    // real time
                    AMediaFormat_setInt32(f, "max-bframes", 0);
                    const bool ok = c_.begin(f, why);
                    AMediaFormat_delete(f);
                    if (!ok) continue;
                    name = "MediaCodec " + (n.empty() ? std::string("H.264") : n);
                    planar_ = colour == kPlanar;
                    stride_ = s.width;
                    rows_ = s.height;
                    if (AMediaFormat* in = newer().input ? newer().input(c_.codec) : nullptr)    // some encoders want their rows wider apart
                    {
                        std::int32_t v = 0;
                        if (AMediaFormat_getInt32(in, "stride", &v) && v >= s.width) stride_ = v;
                        if (AMediaFormat_getInt32(in, "slice-height", &v) && v >= s.height) rows_ = v;
                        AMediaFormat_delete(in);
                    }
                    return true;
                }
                return false;
            }

            bool encode(const Frame& f, std::string& why) override
            {
                if (f.key && newer().set)
                {
                    AMediaFormat* p = AMediaFormat_new();
                    AMediaFormat_setInt32(p, "request-sync", 0);
                    (void)newer().set(c_.codec, p);
                    AMediaFormat_delete(p);
                }
                ssize_t index = -1;
                const std::size_t w = static_cast<std::size_t>(format.width), h = static_cast<std::size_t>(format.height), from = static_cast<std::size_t>(f.stride), st = static_cast<std::size_t>(stride_);
                // up to the last byte the picture uses: Codec2 makes its buffers that long, not stride x rows x 1.5, when the rows are
                // wider than the picture (a Pixel 9: 1664 for 1616)
                const std::size_t luma = st * static_cast<std::size_t>(rows_);
                const std::size_t size = planar_ ? luma + st / 2 * (static_cast<std::size_t>(rows_) / 2) + st / 2 * (h / 2 - 1) + w / 2 : luma + st * (h / 2 - 1) + w;
                std::uint8_t* to = c_.room(size, index, out(), why);
                if (!to) return false;
                for (std::size_t y = 0; y < h; ++y) std::memcpy(to + y * st, f.nv12 + y * from, w);
                std::uint8_t* c = to + st * static_cast<std::size_t>(rows_);
                const std::uint8_t* uv = f.nv12 + h * from;
                if (!planar_) for (std::size_t y = 0; y < h / 2; ++y) std::memcpy(c + y * st, uv + y * from, w);
                else
                {
                    std::uint8_t* v = c + st / 2 * (static_cast<std::size_t>(rows_) / 2);
                    for (std::size_t y = 0; y < h / 2; ++y)
                        for (std::size_t x = 0; x < w / 2; ++x)
                        {
                            c[y * st / 2 + x] = uv[y * from + x * 2];
                            v[y * st / 2 + x] = uv[y * from + x * 2 + 1];
                        }
                }
                const media_status_t s = AMediaCodec_queueInputBuffer(c_.codec, static_cast<std::size_t>(index), 0, size, static_cast<std::uint64_t>(f.pts), 0);
                if (s != AMEDIA_OK) { why = failed("encoding a picture", s); return false; }
                return c_.drain(0, out(), why);
            }
            void poll() override { std::string no; if (c_.codec && !c_.ended) (void)c_.drain(0, out(), no); }
            bool flush(std::string& why) override { return c_.finish(out(), why); }

        private:
            std::function<void(const std::uint8_t*, std::size_t, std::int64_t, std::uint32_t)> out()
            {
                return [this](const std::uint8_t* d, std::size_t n, std::int64_t time, std::uint32_t) {
                    Packet p;
                    p.key = annexb_to_avc(d, n, p.data, sps_, pps_);
                    p.pts = time;
                    if (format.config.empty() && !sps_.empty() && !pps_.empty()) format.config = make_avcc(sps_, pps_);
                    if (!p.data.empty() && !format.config.empty()) sink(std::move(p));
                };
            }
            Codec c_;
            std::vector<std::uint8_t> sps_, pps_;
            bool planar_ = false;
            int stride_ = 0, rows_ = 0;
        };

        class McSound final : public SoundEncoder
        {
        public:
            bool open(std::string& why) override
            {
                c_.codec = AMediaCodec_createEncoderByType("audio/mp4a-latm");
                if (!c_.codec) { why = "this phone has no AAC encoder"; return false; }
                AMediaFormat* f = AMediaFormat_new();
                AMediaFormat_setString(f, "mime", "audio/mp4a-latm");
                AMediaFormat_setInt32(f, "sample-rate", kSoundRate);
                AMediaFormat_setInt32(f, "channel-count", 2);
                AMediaFormat_setInt32(f, "bitrate", 128000);
                AMediaFormat_setInt32(f, "aac-profile", 2);    // LC
                AMediaFormat_setInt32(f, "max-input-size", 16384);
                const bool ok = c_.begin(f, why);
                AMediaFormat_delete(f);
                format.codec = SoundCodec::Aac;
                format.config = {0x11, 0x90};    // AAC-LC, 48000, stereo
                format.frame = 1024;
                format.priming = 2048;
                format.bitrate = 128000;
                return ok;
            }
            bool encode(const float* stereo, std::int64_t pts, std::string& why) override
            {
                if (next_ < 0) next_ = first_ = pts;
                ssize_t index = -1;
                constexpr std::size_t size = 1024 * 4;
                std::uint8_t* to = c_.room(size, index, out(), why);
                if (!to) return false;
                auto* s = reinterpret_cast<std::int16_t*>(to);
                for (int i = 0; i < 2048; ++i) s[i] = static_cast<std::int16_t>(std::max(-1.0f, std::min(1.0f, stereo[i])) * 32767.0f);
                const media_status_t r = AMediaCodec_queueInputBuffer(c_.codec, static_cast<std::size_t>(index), 0, size, static_cast<std::uint64_t>((pts - first_) * 1000000 / kSoundRate), 0);
                if (r != AMEDIA_OK) { why = failed("encoding sound", r); return false; }
                return c_.drain(0, out(), why);
            }
            bool flush(std::string& why) override { return c_.finish(out(), why); }
            void poll() override { std::string no; if (c_.codec && !c_.ended) (void)c_.drain(0, out(), no); }

        private:
            std::function<void(const std::uint8_t*, std::size_t, std::int64_t, std::uint32_t)> out()
            {
                return [this](const std::uint8_t* d, std::size_t n, std::int64_t, std::uint32_t flags) {
                    if (flags & AMEDIACODEC_BUFFER_FLAG_CODEC_CONFIG) { format.config.assign(d, d + n); return; }
                    Packet p;
                    p.data.assign(d, d + n);
                    p.pts = next_;
                    next_ += 1024;
                    sink(std::move(p));
                };
            }
            Codec c_;
            std::int64_t next_ = -1, first_ = 0;
        };
    }

    std::unique_ptr<VideoEncoder> platform::video_encoder() { return std::make_unique<McVideo>(); }
    std::unique_ptr<SoundEncoder> platform::sound_encoder() { return std::make_unique<McSound>(); }
}
