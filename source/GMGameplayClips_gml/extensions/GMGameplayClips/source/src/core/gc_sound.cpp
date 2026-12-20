#include "core/gc_sound.h"

#include <algorithm>
#include <cmath>

namespace gmgc
{
    // A window of 16 samples for each of 256 places between two samples
    void Resampler::make(double cutoff)
    {
        if (std::fabs(cutoff - cutoff_) < 0.02) return;
        cutoff_ = cutoff;
        table_.assign(static_cast<std::size_t>((kPhases + 1) * kTaps), 0);
        constexpr double pi = 3.14159265358979323846;
        for (int p = 0; p <= kPhases; ++p)
        {
            double sum = 0;
            float* row = &table_[static_cast<std::size_t>(p * kTaps)];
            for (int t = 0; t < kTaps; ++t)
            {
                const double x = t - (kTaps / 2 - 1) - static_cast<double>(p) / kPhases;
                const double s = std::fabs(x) < 1e-9 ? 1 : std::sin(pi * x * cutoff) / (pi * x * cutoff);
                const double w = 0.42 + 0.5 * std::cos(pi * x / (kTaps / 2)) + 0.08 * std::cos(2 * pi * x / (kTaps / 2));
                const double v = std::fabs(x) >= kTaps / 2 ? 0 : s * w;
                row[t] = static_cast<float>(v);
                sum += v;
            }
            for (int t = 0; t < kTaps; ++t) row[t] /= static_cast<float>(sum);
        }
    }

    void Resampler::run(const float* in, int frames, int channels, int rate, double speed, std::vector<float>& out)
    {
        out.clear();
        if (history_.empty()) { history_.assign(static_cast<std::size_t>(kTaps / 2 - 1) * 2, 0); at_ = 0; }
        const std::size_t had = history_.size();
        history_.resize(had + static_cast<std::size_t>(frames) * 2);
        for (int i = 0; i < frames; ++i)
        {
            const float* s = in + static_cast<std::ptrdiff_t>(i) * channels;
            float l = s[0], r = channels > 1 ? s[1] : s[0];
            if (channels >= 6) { l = 0.6f * (s[0] + 0.7f * s[2] + 0.7f * s[4]); r = 0.6f * (s[1] + 0.7f * s[2] + 0.7f * s[5]); }    // 5.1 to stereo
            history_[had + static_cast<std::size_t>(i) * 2] = l;
            history_[had + static_cast<std::size_t>(i) * 2 + 1] = r;
        }
        const double ratio = static_cast<double>(rate) / kSoundRate, step = ratio * speed;
        make(std::min(1.0, 1.0 / ratio));
        const double end = static_cast<double>(history_.size() / 2) - kTaps;
        while (at_ <= end)
        {
            const std::size_t i = static_cast<std::size_t>(at_);
            const int p = static_cast<int>((at_ - static_cast<double>(i)) * kPhases + 0.5);
            const float* t = &table_[static_cast<std::size_t>(p * kTaps)];
            const float* h = &history_[i * 2];
            float l = 0, r = 0;
            for (int k = 0; k < kTaps; ++k) { l += t[k] * h[k * 2]; r += t[k] * h[k * 2 + 1]; }
            out.push_back(l);
            out.push_back(r);
            at_ += step;
        }
        const std::size_t used = std::min(static_cast<std::size_t>(at_), history_.size() / 2);
        history_.erase(history_.begin(), history_.begin() + static_cast<std::ptrdiff_t>(used * 2));
        at_ -= static_cast<double>(used);
    }

    void SoundLine::anchor(std::int64_t host, std::int64_t clip)
    {
        const std::lock_guard<std::mutex> lock(m_);
        host0_ = host;
        clip0_ = clip;
        live_ = true;
        const std::int64_t a = std::max(clip, read_), b = std::min(at_, read_ + kRing);
        for (std::int64_t i = a; i < b; ++i)
        {
            const std::size_t k = static_cast<std::size_t>(i % kRing) * 2;
            ring_[k] = ring_[k + 1] = 0;
        }
        at_ = -1;
    }

    void SoundLine::pause()
    {
        const std::lock_guard<std::mutex> lock(m_);
        live_ = false;
    }

    void SoundLine::write(const float* samples, int frames, int channels, int rate, std::int64_t when)
    {
        if (frames <= 0 || channels <= 0 || rate < 4000) return;
        const std::lock_guard<std::mutex> lock(m_);
        if (!live_) return;
        const double want = static_cast<double>(clip0_) + static_cast<double>(when - host0_) * kSoundRate / 1e6;
        if (at_ >= 0)
        {
            const double off = want - static_cast<double>(at_);
            if (std::fabs(off) > kSoundRate / 4) at_ = -1;    // a hole, or a source that stood still: start again at the right place
            else
            {
                // pieces come in bursts, so one alone says little: the mean of the first ones, then a slow smoothing
                heard_ += frames;
                wrong_ += (off - wrong_) * std::max(static_cast<double>(frames) / heard_, std::min(0.2, static_cast<double>(frames) / rate));
                // the first piece came at an odd moment, or the sound server had nothing to play for a while: one step to the right place
                if (heard_ > rate * 0.4 && std::fabs(wrong_) > kSoundRate * (settled_ ? 0.04 : 0.015))
                {
                    at_ = std::max<std::int64_t>(0, at_ + static_cast<std::int64_t>(wrong_));
                    wrong_ = 0;
                    heard_ = 0;
                }
                else if (heard_ > rate * 0.4) settled_ = true;
            }
        }
        if (at_ < 0)
        {
            at_ = std::max<std::int64_t>(0, static_cast<std::int64_t>(want));
            wrong_ = 0;
            heard_ = 0;
            settled_ = false;
            resampler_.reset();
        }
        // up to half a percent faster or slower, which nobody hears
        const double speed = std::fabs(wrong_) < 240 ? 1 : 1 - std::max(-0.005, std::min(0.005, wrong_ / (kSoundRate * 2.0)));
        resampler_.run(samples, frames, channels, rate, speed, piece_);
        for (std::size_t i = 0; i + 1 < piece_.size(); i += 2, ++at_)
        {
            if (at_ < read_ || at_ < clip0_ || at_ >= read_ + kRing) continue;
            const std::size_t k = static_cast<std::size_t>(at_ % kRing) * 2;
            ring_[k] = piece_[i];
            ring_[k + 1] = piece_[i + 1];
        }
    }

    void SoundLine::read(std::int64_t at, float* stereo, int frames)
    {
        const std::lock_guard<std::mutex> lock(m_);
        for (int i = 0; i < frames; ++i)
        {
            float* s = &ring_[static_cast<std::size_t>((at + i) % kRing) * 2];
            stereo[i * 2] = std::max(-1.0f, std::min(1.0f, s[0]));
            stereo[i * 2 + 1] = std::max(-1.0f, std::min(1.0f, s[1]));
            s[0] = s[1] = 0;
        }
        read_ = at + frames;
    }
}
