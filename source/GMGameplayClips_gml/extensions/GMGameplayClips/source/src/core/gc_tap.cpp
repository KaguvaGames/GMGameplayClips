#include "core/gc_tap.h"

#include <algorithm>
#include <atomic>
#include <thread>

namespace gmgc::tap
{
    namespace
    {
        constexpr int kFrames = 1024, kPieces = 96;    // two seconds at 48000
        struct Piece
        {
            int frames = 0, rate = 0;
            std::int64_t when = 0;
            float samples[kFrames * 2];
        };
        // One writer (the game's sound thread), one reader. The memory stays once it was needed: a hook may be in the middle of push()
        struct Line
        {
            std::vector<Piece> pieces = std::vector<Piece>(kPieces);
            std::atomic<unsigned> in{0}, out{0};
        };
        std::atomic<Line*> g_line{nullptr};
        std::atomic<bool> g_on{false}, g_ready{false};
        std::atomic_flag g_writing = ATOMIC_FLAG_INIT;

        class Source final : public SoundSource
        {
        public:
            ~Source() override { stop(); }
            bool start(Sink sink, std::string& why) override
            {
                if (!is_ready()) { why = "the game's sound can't be reached here"; return false; }
                if (g_on) { why = "the game's sound is being recorded already"; return false; }
                if (!g_line) g_line = new Line;
                Line& l = *g_line;
                l.out = l.in.load();
                sink_ = std::move(sink);
                end_ = false;
                thread_ = std::thread([this] { run(); });
                g_on = true;
                return true;
            }
            void stop() override
            {
                if (!thread_.joinable()) return;
                g_on = false;
                end_ = true;
                thread_.join();
            }

        private:
            void run()
            {
                platform::name_thread("clips_sound");
                Line& l = *g_line;
                while (!end_)
                {
                    while (l.out != l.in)
                    {
                        const Piece& p = l.pieces[l.out % kPieces];
                        sink_(p.samples, p.frames, 2, p.rate, p.when);
                        ++l.out;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                }
            }
            Sink sink_;
            std::thread thread_;
            std::atomic<bool> end_{false};
        };
    }

    void ready() { g_ready = true; }
    bool is_ready() { return g_ready; }
    bool is_on() { return g_on; }

    void push(const void* data, int frames, int channels, int rate, Kind kind, std::int64_t when)
    {
        Line* l = g_line;
        if (!g_on || !l || !data || frames <= 0 || channels <= 0 || rate <= 0 || g_writing.test_and_set(std::memory_order_acquire)) return;
        const int right = channels > 1 ? 1 : 0;
        for (int at = 0; at < frames;)
        {
            if (l->in - l->out >= kPieces) break;    // nobody reads: lost
            Piece& p = l->pieces[l->in % kPieces];
            p.frames = std::min(kFrames, frames - at);
            p.rate = rate;
            p.when = when + static_cast<std::int64_t>(at) * 1000000 / rate;
            for (int i = 0; i < p.frames; ++i)
            {
                float a, b;
                if (kind == Kind::S16)
                {
                    const auto* s = static_cast<const std::int16_t*>(data) + static_cast<std::ptrdiff_t>(at + i) * channels;
                    a = static_cast<float>(s[0]) / 32768.0f;
                    b = static_cast<float>(s[right]) / 32768.0f;
                }
                else if (kind == Kind::F32)
                {
                    const auto* s = static_cast<const float*>(data) + static_cast<std::ptrdiff_t>(at + i) * channels;
                    a = s[0];
                    b = s[right];
                }
                else
                {
                    const auto* s = static_cast<const float* const*>(data);
                    a = s[0][at + i];
                    b = s[right][at + i];
                }
                p.samples[i * 2] = a;
                p.samples[i * 2 + 1] = b;
            }
            at += p.frames;
            ++l->in;
        }
        g_writing.clear(std::memory_order_release);
    }

    std::unique_ptr<SoundSource> source() { return std::make_unique<Source>(); }
}
