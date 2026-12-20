// GMGameplayClips: the GML functions of spec.gmidl on top of core/gc_recorder. The same file on every native platform
#include "GMGameplayClips_native.h"

#include "core/gc_recorder.h"

#include <cmath>

using gm::wire::GMFunction;
using namespace gmgc;

namespace
{
    constexpr const char* kVersion = "1.0.0";

    // Only the game's thread calls the functions, so nothing here needs a lock
    struct State
    {
        std::string folder, error;
        std::unique_ptr<Grabber> grabber;
        std::unique_ptr<Session> now;
        std::vector<std::unique_ptr<Session>> closing;    // stopped, still completing their files
    };
    State& state()
    {
        static State* s = new State;    // never destroyed: GameMaker may call gameplay_clip_shutdown very late
        return *s;
    }
    std::int32_t fail(std::int32_t code, const std::string& why)
    {
        state().error = why;
        return code;
    }
    std::int32_t answer(std::int32_t code, const std::string& why) { return code == Ok ? Ok : fail(code, why); }

    Callback callback(const std::optional<GMFunction>& f)
    {
        if (!f || !*f) return nullptr;
        const GMFunction g = *f;
        return [g](const Event& e) {
            gm_structs::GameplayClipEvent o{};
            o.type = e.type;
            o.error = e.error;
            o.message = e.message.substr(0, 2000);
            o.path = e.path;
            o.progress = e.progress;
            o.seconds = e.seconds;
            o.bytes = e.bytes;
            o.frames = e.frames;
            o.width = e.width;
            o.height = e.height;
            g.call(o);
        };
    }

    void tidy()
    {
        auto& c = state().closing;
        for (std::size_t i = 0; i < c.size();)
            if (c[i]->done()) c.erase(c.begin() + static_cast<std::ptrdiff_t>(i)); else ++i;
    }
    const Support& support()
    {
        static const Support s = platform::support();
        return s;
    }
    std::string full(std::string_view p)
    {
        const std::string path(p);
        const bool whole = !path.empty() && (path[0] == '/' || path[0] == '\\' || (path.size() > 1 && path[1] == ':'));
        return whole ? path : state().folder + path;
    }
    // A file name that can be written to; fills `out`
    bool target(std::string_view p, std::string& out)
    {
        if (p.empty() || p.size() > 1000 || p.back() == '/' || p.back() == '\\' || p.find('\0') != std::string_view::npos)
        {
            (void)fail(InvalidArgument, "the path must be a file name, such as \"best.mp4\"");
            return false;
        }
        out = full(p);
        return true;
    }
    bool exists(const std::string& path)
    {
        std::FILE* f = open_file(path, "rb");
        if (f) std::fclose(f);
        return f != nullptr;
    }
    Session* running()
    {
        Session* s = state().now.get();
        if (s && s->running()) return s;
        (void)fail(NotRunning, "the recorder is off: call gameplay_clip_start");
        return nullptr;
    }
}

std::string gameplay_clip_get_version() { return kVersion; }
std::string gameplay_clip_last_error() { return state().error; }
bool gameplay_clip_is_supported() { return support().video; }

gm_structs::GameplayClipSupport gameplay_clip_get_support()
{
    const Support& s = support();
    gm_structs::GameplayClipSupport o{};
    o.supported = s.video;
    o.reason = s.reason;
    o.video_codec = s.video_codec == VideoCodec::H264 ? "h264" : s.video_codec == VideoCodec::Vp9 ? "vp9" : "";
    o.sound_codec = s.sound_codec == SoundCodec::Aac ? "aac" : s.sound_codec == SoundCodec::Opus ? "opus" : "";
    o.sound = s.sound;
    o.sound_reason = s.sound_reason;
    o.share_menu = s.share_menu;
    o.download = false;
    return o;
}

std::int32_t gameplay_clip_shutdown()
{
    State& s = state();
    if (s.now) s.now->stop();
    s.closing.clear();    // waits for the files
    s.now.reset();
    if (s.grabber) s.grabber->poll(true);
    s.grabber.reset();
    return Ok;
}

std::int32_t gameplay_clip_start(const std::optional<gm_structs::GameplayClipOptions>& options, const std::optional<GMFunction>& cb)
{
    State& s = state();
    tidy();
    if (s.now && s.now->running()) return fail(AlreadyRunning, "the recorder is on already: call gameplay_clip_stop first");
    if (!support().video) return fail(NotSupported, support().reason);
    Settings o;
    if (options)
    {
        const auto& i = *options;
        o.width = i.width.value_or(0);
        o.height = i.height.value_or(0);
        o.fps = i.frame_rate.value_or(30);
        o.buffer = i.buffer_seconds.value_or(15);
        o.max_mb = i.buffer_max_megabytes.value_or(64);
        o.quality = i.quality.value_or(1);
        o.bitrate = i.bitrate.value_or(0);
        o.choice = i.encoder.value_or(Auto);
        const int sound = i.sound.value_or(1);
        if (sound < 0 || sound > 1) return fail(InvalidArgument, "sound must be a GameplayClipSound");
        o.sound = sound == 1;
    }
    if ((o.width == 0) != (o.height == 0)) return fail(InvalidArgument, "set width and height, or none of them");
    if (o.width != 0 && (o.width < 64 || o.width > 3840 || o.height < 64 || o.height > 3840)) return fail(InvalidArgument, "width and height must be 64 to 3840");
    if (o.fps < 5 || o.fps > 60) return fail(InvalidArgument, "frame_rate must be 5 to 60");
    if (!(o.buffer >= 0 && o.buffer <= 120)) return fail(InvalidArgument, "buffer_seconds must be 0 to 120");
    if (o.max_mb < 1 || o.max_mb > 1024) return fail(InvalidArgument, "buffer_max_megabytes must be 1 to 1024");
    if (o.quality < 0 || o.quality > 2) return fail(InvalidArgument, "quality must be a GameplayClipQuality");
    if (o.bitrate != 0 && (o.bitrate < 100000 || o.bitrate > 100000000)) return fail(InvalidArgument, "bitrate must be 100000 to 100000000");
    if (o.choice < 0 || o.choice > 2) return fail(InvalidArgument, "encoder must be a GameplayClipEncoder");
    if (o.width) { o.width = (o.width + 8) / 16 * 16; o.height = (o.height + 8) / 16 * 16; }
    if (!s.grabber)
    {
        s.grabber = platform::grabber();
        if (!s.grabber) return fail(GraphicsFailed, "the game's graphics can't be read here");
        s.grabber->sink = [](Frame&& f) { if (state().now) state().now->hand(std::move(f)); };
    }
    if (s.now) s.closing.push_back(std::move(s.now));
    s.now = std::make_unique<Session>(o, callback(cb), *s.grabber);
    return Ok;
}

std::int32_t gameplay_clip_stop()
{
    Session* r = running();
    if (!r) return NotRunning;
    r->stop();
    state().closing.push_back(std::move(state().now));
    tidy();
    return Ok;
}

std::int32_t gameplay_clip_save_last(std::string_view path, double seconds, const std::optional<GMFunction>& cb)
{
    std::string file, why;
    if (!target(path, file)) return InvalidArgument;
    if (!(seconds >= 0 && seconds <= 100000)) return fail(InvalidArgument, "seconds must be 0 or more");
    Session* r = running();
    if (!r) return NotRunning;
    return answer(r->save(file, seconds, callback(cb), why), why);
}

std::int32_t gameplay_clip_record_start(std::string_view path, const std::optional<GMFunction>& cb)
{
    std::string file, why;
    if (!target(path, file)) return InvalidArgument;
    Session* r = running();
    if (!r) return NotRunning;
    return answer(r->record(file, callback(cb), why), why);
}
static std::int32_t record_end(bool cancel)
{
    std::string why;
    Session* r = running();
    if (!r) return NotRunning;
    return answer(r->record_end(cancel, why), why);
}
std::int32_t gameplay_clip_record_stop() { return record_end(false); }
std::int32_t gameplay_clip_record_cancel() { return record_end(true); }

std::int32_t gameplay_clip_set_paused(bool paused)
{
    Session* r = running();
    if (!r) return NotRunning;
    r->pause(paused);
    return Ok;
}
std::int32_t gameplay_clip_clear_buffer()
{
    Session* r = running();
    if (!r) return NotRunning;
    r->clear();
    return Ok;
}
bool gameplay_clip_is_running() { return state().now && state().now->running(); }
bool gameplay_clip_is_recording() { return state().now && state().now->running() && state().now->recording(); }

gm_structs::GameplayClipStats gameplay_clip_get_stats()
{
    const Stats i = state().now ? state().now->stats() : Stats();
    gm_structs::GameplayClipStats o{};
    o.running = i.running;
    o.recording = i.recording;
    o.paused = i.paused;
    o.width = i.width;
    o.height = i.height;
    o.frame_rate = i.fps;
    o.bitrate = i.bitrate;
    o.encoder = i.encoder;
    o.hardware = i.hardware;
    o.video_codec = i.codec;
    o.sound = i.sound;
    o.sound_message = i.sound_message;
    o.buffer_seconds = i.buffer_seconds;
    o.buffer_bytes = i.buffer_bytes;
    o.memory_bytes = i.memory;
    o.frames_captured = i.captured;
    o.frames_encoded = i.encoded;
    o.frames_dropped = i.dropped;
    o.capture_ms = i.capture_ms;
    o.encode_ms = i.encode_ms;
    o.recorded_seconds = i.rec_seconds;
    o.recorded_bytes = i.rec_bytes;
    return o;
}

std::int32_t gameplay_clip_share(std::string_view path, std::string_view text, const std::optional<GMFunction>& cb)
{
    std::string file;
    if (!target(path, file)) return InvalidArgument;
    if (!exists(file)) return fail(FileNotFound, "there is no file " + file);
    const Callback c = callback(cb);
    platform::share(file, std::string(text), [c, file](const Event& e) {
        if (!c) return;
        Event o = e;
        o.path = file;
        c(o);
    });
    return Ok;
}
std::int32_t gameplay_clip_download(std::string_view) { return fail(NotSupported, "downloads are for browsers: the file is in the save folder"); }
std::string gameplay_clip_get_url(std::string_view path) { return full(path); }
std::int32_t gameplay_clip_delete(std::string_view path)
{
    std::string file;
    if (!target(path, file)) return InvalidArgument;
    if (!exists(file)) return fail(FileNotFound, "there is no file " + file);
    remove_file(file);
    return Ok;
}

// ---- used by gameplay_clip_capture --------------------------------------------------------------------------------------------

std::int32_t gameplay_clip_core_set_folder(std::string_view folder)
{
    state().folder = std::string(folder);
    return Ok;
}
std::int32_t gameplay_clip_core_set_graphics(double device, double context)
{
    return platform::set_graphics(reinterpret_cast<void*>(static_cast<std::uintptr_t>(device)), reinterpret_cast<void*>(static_cast<std::uintptr_t>(context)));
}
std::int32_t gameplay_clip_core_frame_due(double w, double h, double screen)
{
    State& s = state();
    if (s.grabber) { s.grabber->poll(false); s.grabber->screen = screen > 0.5; }
    return s.now ? s.now->due(static_cast<int>(w), static_cast<int>(h)) : 0;
}
std::int32_t gameplay_clip_core_frame_size() { return state().now ? state().now->width() * 65536 + state().now->height() : 0; }
std::int32_t gameplay_clip_core_copy_screen(double step, double w, double h)
{
    std::string why;
    const std::int32_t r = platform::copy_screen(static_cast<int>(step), static_cast<int>(w), static_cast<int>(h), why);    // 2: upside down
    return r > 0 ? r : fail(GraphicsFailed, why);
}
std::int32_t gameplay_clip_core_frame_swapped() { return platform::target_swapped() ? 1 : 0; }
std::int32_t gameplay_clip_core_frame_add(double us)
{
    std::string why;
    return state().now ? answer(state().now->add(us, why), why) : static_cast<std::int32_t>(NotRunning);
}
