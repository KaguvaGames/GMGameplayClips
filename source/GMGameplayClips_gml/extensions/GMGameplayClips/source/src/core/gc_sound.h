// GMGameplayClips: puts the sound that arrives in pieces, with the time of each, on the clip's own time line (stereo, 48000)
#pragma once

#include "core/gc_types.h"

#include <mutex>

namespace gmgc
{
    // Any rate to 48000, stereo. Goes on smoothly from piece to piece; `speed` corrects a clock that runs a little wrong
    class Resampler
    {
    public:
        Resampler() { make(1); }
        void reset() { history_.clear(); at_ = 0; }
        void run(const float* in, int frames, int channels, int rate, double speed, std::vector<float>& out);

    private:
        static constexpr int kTaps = 16, kPhases = 256;
        void make(double cutoff);
        std::vector<float> table_;
        double cutoff_ = 0;
        std::vector<float> history_;    // stereo, what the next piece still needs
        double at_ = 0;
    };

    class SoundLine
    {
    public:
        SoundLine() : ring_(static_cast<std::size_t>(kRing) * 2) {}
        // Clip time `clip` (samples) is `host` (now_us) from now on; what was written behind it is forgotten
        void anchor(std::int64_t host, std::int64_t clip);
        void pause();    // what arrives is thrown away until the next anchor
        void write(const float* samples, int frames, int channels, int rate, std::int64_t when);
        void read(std::int64_t at, float* stereo, int frames);    // and clears it
        double memory() const { return static_cast<double>(ring_.size() * sizeof(float)); }

    private:
        static constexpr std::int64_t kRing = kSoundRate * 4;
        std::mutex m_;
        std::vector<float> ring_, piece_;
        Resampler resampler_;
        bool live_ = false;
        std::int64_t host0_ = 0, clip0_ = 0, at_ = -1, read_ = 0;
        double wrong_ = 0;    // how far the source's clock is off, smoothed, in samples
    double heard_ = 0;    // source samples since the last step
    bool settled_ = false;
    };
}
