// GMGameplayClips on Linux: the encoders of GStreamer, which nearly every desktop has. Its libraries are opened while the game runs; without
// them the extension says "not supported" and the game goes on. H.264 and AAC when the player's system has them, else VP9 and Opus.
// The few functions are declared here, so that building needs no GStreamer.
#include "core/gc_bits.h"
#include "core/gc_types.h"

#include <cstring>
#include <dlfcn.h>
#include <unistd.h>

namespace gmgc
{
    namespace
    {
        constexpr int kNull = 1, kPlaying = 4;    // GstState
        constexpr std::uint64_t kMs = 1000000;
        constexpr std::uint32_t kDelta = 1u << 13;    // GST_BUFFER_FLAG_DELTA_UNIT

        // The public part of GstBuffer (ABI of GStreamer 1.x, 64 bit): GstMiniObject is 64 bytes, then the pool, the time is at 72
        std::uint64_t& time_of(void* b) { return *reinterpret_cast<std::uint64_t*>(static_cast<char*>(b) + 72); }
        std::uint64_t& length_of(void* b) { return *reinterpret_cast<std::uint64_t*>(static_cast<char*>(b) + 88); }
        std::uint32_t flags_of(void* b) { return *reinterpret_cast<std::uint32_t*>(static_cast<char*>(b) + 16); }

        struct Error { std::uint32_t domain; int code; char* message; };

        struct Gst
        {
            int (*init_check)(int*, char***, Error**) = nullptr;
            void* (*parse_launch)(const char*, Error**) = nullptr;
            void* (*bin_get_by_name)(void*, const char*) = nullptr;
            int (*set_state)(void*, int) = nullptr;
            void (*unref)(void*) = nullptr;
            void* (*get_bus)(void*) = nullptr;
            void* (*bus_pop)(void*, std::uint64_t, int) = nullptr;
            void (*parse_error)(void*, Error**, char**) = nullptr;
            void (*mini_unref)(void*) = nullptr;
            void* (*buffer_new)(void*, std::size_t, void*) = nullptr;
            std::size_t (*buffer_fill)(void*, std::size_t, const void*, std::size_t) = nullptr;
            std::size_t (*buffer_size)(void*) = nullptr;
            std::size_t (*buffer_extract)(void*, std::size_t, void*, std::size_t) = nullptr;
            void* (*sample_buffer)(void*) = nullptr;
            void* (*sample_caps)(void*) = nullptr;
            void* (*caps_structure)(void*, unsigned) = nullptr;
            const void* (*structure_value)(void*, const char*) = nullptr;
            void* (*factory_find)(const char*) = nullptr;
            int (*send_event)(void*, void*) = nullptr;
            void* (*value_boxed)(const void*) = nullptr;
            int (*push)(void*, void*) = nullptr;
            int (*end)(void*) = nullptr;
            void* (*pull)(void*, std::uint64_t) = nullptr;
            int (*is_end)(void*) = nullptr;
            void* (*force_key)(std::uint64_t, int, unsigned) = nullptr;
            void (*error_free)(Error*) = nullptr;
            bool ok = false;
            std::string why;

            Gst()
            {
                void* core = dlopen("libgstreamer-1.0.so.0", RTLD_LAZY);
                void* app = dlopen("libgstapp-1.0.so.0", RTLD_LAZY);
                void* video = dlopen("libgstvideo-1.0.so.0", RTLD_LAZY);
                void* object = dlopen("libgobject-2.0.so.0", RTLD_LAZY);
                void* glib = dlopen("libglib-2.0.so.0", RTLD_LAZY);
                if (!core || !app || !video || !object || !glib) { why = "GStreamer is not installed on this system"; return; }
                bool all = true;
                auto get = [&all](void* lib, auto& f, const char* n) { f = reinterpret_cast<std::decay_t<decltype(f)>>(dlsym(lib, n)); all = all && f; };
                get(core, init_check, "gst_init_check");
                get(core, parse_launch, "gst_parse_launch");
                get(core, bin_get_by_name, "gst_bin_get_by_name");
                get(core, set_state, "gst_element_set_state");
                get(core, unref, "gst_object_unref");
                get(core, get_bus, "gst_element_get_bus");
                get(core, bus_pop, "gst_bus_timed_pop_filtered");
                get(core, parse_error, "gst_message_parse_error");
                get(core, mini_unref, "gst_mini_object_unref");
                get(core, buffer_new, "gst_buffer_new_allocate");
                get(core, buffer_fill, "gst_buffer_fill");
                get(core, buffer_size, "gst_buffer_get_size");
                get(core, buffer_extract, "gst_buffer_extract");
                get(core, sample_buffer, "gst_sample_get_buffer");
                get(core, sample_caps, "gst_sample_get_caps");
                get(core, caps_structure, "gst_caps_get_structure");
                get(core, structure_value, "gst_structure_get_value");
                get(core, factory_find, "gst_element_factory_find");
                get(core, send_event, "gst_element_send_event");
                get(object, value_boxed, "g_value_get_boxed");
                get(app, push, "gst_app_src_push_buffer");
                get(app, end, "gst_app_src_end_of_stream");
                get(app, pull, "gst_app_sink_try_pull_sample");
                get(app, is_end, "gst_app_sink_is_eos");
                get(video, force_key, "gst_video_event_new_upstream_force_key_unit");
                get(glib, error_free, "g_error_free");
                if (!all) { why = "this GStreamer is too old"; return; }
                Error* e = nullptr;
                if (!init_check(nullptr, nullptr, &e))
                {
                    why = std::string("GStreamer doesn't start: ") + (e && e->message ? e->message : "");
                    if (e) error_free(e);
                    return;
                }
                ok = true;
            }
            bool has(const char* element) const
            {
                void* f = ok ? factory_find(element) : nullptr;
                if (f) unref(f);
                return f != nullptr;
            }
        };
        const Gst& gst()
        {
            static const Gst* g = new Gst;    // GStreamer is never closed
            return *g;
        }

        // appsrc ! ... ! appsink
        class Line
        {
        public:
            ~Line() { close(); }
            bool open(const std::string& text, std::string& why)
            {
                Error* e = nullptr;
                pipe_ = gst().parse_launch(text.c_str(), &e);
                if (e)
                {
                    why = e->message ? e->message : "the pipeline is wrong";
                    gst().error_free(e);
                    close();
                    return false;
                }
                if (!pipe_) { why = "the pipeline is wrong"; return false; }
                in_ = gst().bin_get_by_name(pipe_, "in");
                out_ = gst().bin_get_by_name(pipe_, "out");
                bus_ = gst().get_bus(pipe_);
                if (!in_ || !out_ || gst().set_state(pipe_, kPlaying) == 0) { if (!error(why)) why = "the encoder doesn't start"; close(); return false; }
                return true;
            }
            void close()
            {
                if (pipe_) (void)gst().set_state(pipe_, kNull);
                for (void** p : {&in_, &out_, &bus_, &pipe_}) { if (*p) gst().unref(*p); *p = nullptr; }
            }
            // What went wrong, if anything did
            bool error(std::string& why)
            {
                void* m = bus_ ? gst().bus_pop(bus_, 0, 1 << 1) : nullptr;    // GST_MESSAGE_ERROR
                if (!m) return false;
                Error* e = nullptr;
                char* more = nullptr;
                gst().parse_error(m, &e, &more);
                why = e && e->message ? e->message : "the encoder failed";
                if (e) gst().error_free(e);
                gst().mini_unref(m);
                return true;
            }
            bool push(void* buffer, std::string& why)
            {
                if (gst().push(in_, buffer) == 0) return true;    // GST_FLOW_OK. The buffer is theirs now
                if (!error(why)) why = "the encoder takes nothing more";
                return false;
            }
            // The picture of that time becomes a key picture. Without a time it would be an earlier one that still waits for the encoder
            void key(std::uint64_t time) { if (void* e = gst().force_key(time, 1, 0)) (void)gst().send_event(out_, e); }
            void end() { (void)gst().end(in_); }
            bool ended() { return gst().is_end(out_) != 0; }
            // f(buffer, caps); true when there was one
            template <class F>
            bool pull(std::uint64_t wait, F f)
            {
                void* s = gst().pull(out_, wait);
                if (!s) return false;
                if (void* b = gst().sample_buffer(s)) f(b, gst().sample_caps(s));
                gst().mini_unref(s);
                return true;
            }

        private:
            void *pipe_ = nullptr, *in_ = nullptr, *out_ = nullptr, *bus_ = nullptr;
        };

        std::vector<std::uint8_t> bytes(void* buffer)
        {
            std::vector<std::uint8_t> v(gst().buffer_size(buffer));
            if (!v.empty()) v.resize(gst().buffer_extract(buffer, 0, v.data(), v.size()));
            return v;
        }
        std::vector<std::uint8_t> codec_data(void* caps)
        {
            void* s = caps ? gst().caps_structure(caps, 0) : nullptr;
            const void* v = s ? gst().structure_value(s, "codec_data") : nullptr;
            void* b = v ? gst().value_boxed(v) : nullptr;
            return b ? bytes(b) : std::vector<std::uint8_t>();
        }

        struct Choice { const char* element; VideoCodec codec; bool hardware; const char* options; };
        // %R bits a second, %K thousands of them, %G pictures between key pictures
        const Choice kVideo[] = {
            {"vah264enc", VideoCodec::H264, true, "rate-control=vbr bitrate=%K key-int-max=%G b-frames=0"},
            {"vah264lpenc", VideoCodec::H264, true, "rate-control=vbr bitrate=%K key-int-max=%G"},
            {"nvh264enc", VideoCodec::H264, true, "bitrate=%K gop-size=%G zerolatency=true"},
            {"vaapih264enc", VideoCodec::H264, true, "rate-control=vbr bitrate=%K keyframe-period=%G max-bframes=0"},
            {"x264enc", VideoCodec::H264, false, "tune=zerolatency speed-preset=veryfast bitrate=%K key-int-max=%G threads=4"},
            {"openh264enc", VideoCodec::H264, false, "bitrate=%R gop-size=%G complexity=low multi-thread=4"},
            {"avenc_h264_vaapi", VideoCodec::H264, true, ""},
            {"vp9enc", VideoCodec::Vp9, false, "deadline=1 cpu-used=8 row-mt=true threads=4 lag-in-frames=0 end-usage=vbr target-bitrate=%R keyframe-max-dist=%G"},
        };
        const char* const kAac[] = {"fdkaacenc", "avenc_aac", "voaacenc"};

        const Choice* pick(int choice)
        {
            for (const Choice& c : kVideo)
            {
                if ((choice == Hardware && !c.hardware) || (choice == Software && c.hardware)) continue;
                if (c.codec == VideoCodec::H264 && !gst().has("h264parse")) continue;
                if (gst().has(c.element)) return &c;
            }
            return nullptr;
        }
        const char* pick_aac()
        {
            for (const char* e : kAac) if (gst().has(e) && gst().has("aacparse")) return e;
            return nullptr;
        }
        std::string fill(std::string s, const VideoSettings& v)
        {
            auto put = [&s](const char* what, int n) { const auto at = s.find(what); if (at != std::string::npos) s.replace(at, 2, std::to_string(n)); };
            put("%R", v.bitrate);
            put("%K", v.bitrate / 1000);
            put("%G", v.fps);
            return s;
        }

        class GstVideo final : public VideoEncoder
        {
        public:
            bool open(const VideoSettings& s, std::string& why) override
            {
                if (!gst().ok) { why = gst().why; return false; }
                why = s.choice == Hardware ? "GStreamer has no hardware encoder here" : "GStreamer has no H.264 or VP9 encoder here";
                for (const Choice& c : kVideo)    // one that is installed may still not work with this graphics card
                {
                    if ((s.choice == Hardware && !c.hardware) || (s.choice == Software && c.hardware) || !gst().has(c.element)) continue;
                    const bool h264 = c.codec == VideoCodec::H264;
                    if (h264 && !gst().has("h264parse")) continue;
                    const std::string text = "appsrc name=in format=time block=false max-bytes=0 caps=video/x-raw,format=NV12,width=" + std::to_string(s.width) + ",height=" + std::to_string(s.height)
                        + ",framerate=" + std::to_string(s.fps) + "/1,colorimetry=bt709,interlace-mode=progressive,pixel-aspect-ratio=1/1 ! videoconvert ! " + c.element + " " + fill(c.options, s)
                        + (h264 ? " ! h264parse ! video/x-h264,stream-format=avc,alignment=au" : "") + " ! appsink name=out sync=false max-buffers=0";
                    if (!line_.open(text, why)) continue;
                    name = std::string("GStreamer ") + c.element;
                    hardware = c.hardware;
                    format.codec = c.codec;
                    format.width = s.width;
                    format.height = s.height;
                    format.fps = s.fps;
                    format.config.clear();
                    if (!h264) format.config = make_vpcc(s.width, s.height, s.fps);
                    return true;
                }
                return false;
            }
            bool encode(const Frame& f, std::string& why) override
            {
                const std::size_t w = static_cast<std::size_t>(format.width), rows = static_cast<std::size_t>(format.height) * 3 / 2;
                void* b = gst().buffer_new(nullptr, w * rows, nullptr);
                if (!b) { why = "no memory for a picture"; return false; }
                if (f.stride == format.width) (void)gst().buffer_fill(b, 0, f.nv12, w * rows);
                else for (std::size_t y = 0; y < rows; ++y) (void)gst().buffer_fill(b, y * w, f.nv12 + y * static_cast<std::size_t>(f.stride), w);
                time_of(b) = static_cast<std::uint64_t>(f.pts) * 1000;
                length_of(b) = 1000000000ull / static_cast<unsigned>(format.fps);
                if (f.key) line_.key(static_cast<std::uint64_t>(f.pts) * 1000);
                if (!line_.push(b, why)) return false;
                poll();
                return !line_.error(why);
            }
            void poll() override { while (one(0)) {} }
            bool flush(std::string&) override
            {
                line_.end();
                for (const std::int64_t t = now_us(); !line_.ended() && now_us() - t < 5000000;) (void)one(50 * kMs);
                poll();
                return true;
            }

        private:
            bool one(std::uint64_t wait)
            {
                return line_.pull(wait, [this](void* b, void* caps) {
                    if (format.config.empty()) format.config = codec_data(caps);
                    if (format.config.empty()) return;
                    Packet p;
                    p.key = !(flags_of(b) & kDelta);
                    p.pts = static_cast<std::int64_t>((time_of(b) + 500) / 1000);
                    p.data = bytes(b);
                    if (!p.data.empty()) sink(std::move(p));
                });
            }
            Line line_;
        };

        class GstSound final : public SoundEncoder
        {
        public:
            bool open(std::string& why) override
            {
                if (!gst().ok) { why = gst().why; return false; }
                // AAC beside H.264, Opus beside VP9
                const Choice* v = pick(Auto);
                const char* aac = v && v->codec == VideoCodec::H264 ? pick_aac() : nullptr;
                if (!aac && !gst().has("opusenc")) { why = "GStreamer has no AAC or Opus encoder here"; return false; }
                std::string text = "appsrc name=in format=time block=false max-bytes=0 caps=audio/x-raw,format=F32LE,rate=48000,channels=2,layout=interleaved ! audioconvert ! ";
                if (aac) text += std::string(aac) + " bitrate=128000 ! aacparse ! audio/mpeg,mpegversion=4,stream-format=raw";
                else text += "opusenc bitrate=128000 frame-size=20";
                if (!line_.open(text + " ! appsink name=out sync=false max-buffers=0", why)) return false;
                format.codec = aac ? SoundCodec::Aac : SoundCodec::Opus;
                format.frame = aac ? 1024 : 960;
                format.priming = aac ? 1024 : 312;
                if (aac) format.config = {0x11, 0x90};    // AAC-LC, 48000, stereo
                format.bitrate = 128000;
                return true;
            }
            bool encode(const float* stereo, std::int64_t pts, std::string& why) override
            {
                if (next_ < 0) next_ = first_ = pts;
                const std::size_t size = static_cast<std::size_t>(format.frame) * 8;
                void* b = gst().buffer_new(nullptr, size, nullptr);
                if (!b) { why = "no memory for sound"; return false; }
                (void)gst().buffer_fill(b, 0, stereo, size);
                time_of(b) = static_cast<std::uint64_t>(pts - first_) * 1000000000ull / kSoundRate;
                length_of(b) = static_cast<std::uint64_t>(format.frame) * 1000000000ull / kSoundRate;
                if (!line_.push(b, why)) return false;
                poll();
                return !line_.error(why);
            }
            void poll() override { while (one(0)) {} }
            bool flush(std::string&) override
            {
                line_.end();
                for (const std::int64_t t = now_us(); !line_.ended() && now_us() - t < 3000000;) (void)one(50 * kMs);
                poll();
                return true;
            }

        private:
            bool one(std::uint64_t wait)
            {
                return line_.pull(wait, [this](void* b, void*) {
                    Packet p;
                    p.data = bytes(b);
                    p.pts = next_;
                    if (p.data.empty()) return;
                    next_ += format.frame;
                    sink(std::move(p));
                });
            }
            Line line_;
            std::int64_t next_ = -1, first_ = 0;
        };
    }

    bool linux_encoders(Support& s)
    {
        if (!gst().ok) { s.reason = gst().why; return false; }
        const Choice* v = pick(Auto);
        if (!v) { s.reason = "GStreamer has no H.264 or VP9 encoder on this system (packages gstreamer1.0-plugins-good or -ugly)"; return false; }
        s.video = true;
        s.video_codec = v->codec;
        const bool aac = v->codec == VideoCodec::H264 && pick_aac();
        s.sound_codec_ok = aac || gst().has("opusenc");
        if (s.sound_codec_ok) s.sound_codec = aac ? SoundCodec::Aac : SoundCodec::Opus;
        return true;
    }

    std::unique_ptr<VideoEncoder> platform::video_encoder() { return std::make_unique<GstVideo>(); }
    std::unique_ptr<SoundEncoder> platform::sound_encoder() { return std::make_unique<GstSound>(); }
}
