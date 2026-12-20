// GMGameplayClips: the recorder. The game's thread hands pictures in, a worker thread feeds the encoders and keeps the last seconds,
// a writer thread makes the files. Every save and recording gets its last event exactly once.
#pragma once

#include "core/gc_mp4.h"
#include "core/gc_sound.h"
#include "core/gc_types.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <list>
#include <mutex>
#include <thread>

namespace gmgc
{
    struct Settings
    {
        int width = 0, height = 0, fps = 30, bitrate = 0, quality = 1, choice = Auto, max_mb = 64;
        double buffer = 15;
        bool sound = true;
    };

    struct Stats
    {
        bool running = false, recording = false, paused = false, hardware = false, sound = false;
        int width = 0, height = 0, fps = 0, bitrate = 0, captured = 0, encoded = 0, dropped = 0;
        std::string encoder, codec, sound_message;
        double buffer_seconds = 0, buffer_bytes = 0, memory = 0, capture_ms = 0, encode_ms = 0, rec_seconds = 0, rec_bytes = 0;
    };

    // Does jobs one after the other on its own thread
    class Writer
    {
    public:
        Writer();
        ~Writer();    // finishes what was asked for
        void post(std::function<void()> job);

    private:
        std::mutex m_;
        std::condition_variable cv_;
        std::deque<std::function<void()>> jobs_;
        bool end_ = false;
        std::thread t_;
    };

    class Session
    {
    public:
        Session(const Settings& s, Callback cb, Grabber& grabber);
        ~Session();    // stops, completes the files, waits for the threads

        // ---- game thread
        int due(int source_w, int source_h);    // 0: no. The size is fixed at the first call
        std::int32_t add(double before_us, std::string& why);
        void hand(Frame&& f);    // from the grabber
        void pause(bool on);
        bool paused() const { return paused_; }
        void stop();    // returns at once
        bool done() const { return done_; }
        std::int32_t save(const std::string& path, double seconds, Callback cb, std::string& why);
        std::int32_t record(const std::string& path, Callback cb, std::string& why);
        std::int32_t record_end(bool cancel, std::string& why);
        bool recording();
        bool running();
        void clear();
        Stats stats();
        int width() const { return v_.width; }
        int height() const { return v_.height; }

    private:
        struct Save { std::string path; double seconds; std::int64_t end; std::int64_t deadline; Callback cb; };
        struct Recording
        {
            std::string path;
            Callback cb;
            std::unique_ptr<Mp4> file;    // writer thread
            std::int64_t told = 0;    // writer thread
            std::int64_t from = -1, to = -1, deadline = 0;    // microseconds of clip time
            bool ended = false, cancel = false;
            bool keyed = false, asked = false;    // its first key picture has come; it was asked for once more
            std::atomic<bool> failed{false};
            std::atomic<double> seconds{0}, bytes{0};
        };
        std::int64_t last_pts() const { return last_ < 0 ? -1 : static_cast<std::int64_t>(static_cast<double>(last_) * step_ + 0.5); }
        void work();
        void start_sound(std::int64_t pts);
        bool open(int choice, std::string& why);
        void sound_until(std::int64_t sample);
        void packet(Packet&& p);
        void trim();
        void finish_saves(bool all);
        void finish_recording(bool all);
        void to_file(const std::shared_ptr<Recording>& r, const PacketPtr& p);
        void fail(std::int32_t error, const std::string& why);
        void tell(const Callback& cb, const Event& e);

        Settings set_;
        VideoSettings v_;
        Callback cb_;
        Grabber& grabber_;
        double step_ = 33333;    // microseconds between two pictures

        // game thread
        std::int64_t host0_ = -1, clip0_ = 0, last_host_ = 0, next_pts_ = 0, last_due_ = 0;
        double frame_ = 0;    // the game's frame, in pictures
        bool paused_ = false, key_next_ = false;
        double capture_us_ = 0;

        std::mutex m_;
        std::condition_variable cv_;
        std::atomic<std::int64_t> last_{-1};    // number of the newest picture
        std::deque<Frame> frames_;
        std::deque<PacketPtr> ring_;
        double ring_bytes_ = 0;
        std::int64_t got_video_ = -1, got_sound_ = -1;    // newest packets, microseconds
        std::list<Save> saves_;
        std::shared_ptr<Recording> rec_;
        std::int64_t forget_ = -1, key_at_ = -1;
        bool stop_ = false, dead_ = false;
        std::atomic<bool> done_{false};
        int captured_ = 0, encoded_ = 0, dropped_ = 0, in_ = 0;
        double encode_us_ = 0;
        std::string sound_message_, codec_, encoder_;
        bool hardware_ = false, sound_on_ = false;

        // worker thread
        std::unique_ptr<VideoEncoder> video_;
        std::unique_ptr<SoundEncoder> sound_;
        std::unique_ptr<SoundSource> source_;
        SoundLine line_;
        VideoFormat video_format_;
        SoundFormat sound_format_;
        std::int64_t sound_at_ = 0;    // next sample to encode

        Writer writer_;    // after everything its jobs use
        std::thread worker_;
    };
}
