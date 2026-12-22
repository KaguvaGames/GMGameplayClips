#include "core/gc_recorder.h"

#include <algorithm>
#include <cmath>

namespace gmgc
{
    namespace
    {
        constexpr std::int64_t kWait = 2000000;    // how long a save waits for an encoder that is behind
        std::int64_t to_samples(std::int64_t us) { return us * kSoundRate / 1000000; }
        std::int64_t to_us(std::int64_t samples) { return samples * 1000000 / kSoundRate; }
        double mean(double was, double now) { return was == 0 ? now : was + (now - was) * 0.05; }
    }

    // ---- Writer ---------------------------------------------------------------------------------------------------------

    Writer::Writer() : t_([this] {
        platform::name_thread("clips_writer");
        std::unique_lock<std::mutex> lock(m_);
        for (;;)
        {
            cv_.wait(lock, [this] { return end_ || !jobs_.empty(); });
            if (jobs_.empty()) return;
            auto job = std::move(jobs_.front());
            jobs_.pop_front();
            lock.unlock();
            job();
            job = nullptr;
            lock.lock();
        }
    }) {}
    Writer::~Writer()
    {
        { const std::lock_guard<std::mutex> lock(m_); end_ = true; }
        cv_.notify_all();
        t_.join();
    }
    void Writer::post(std::function<void()> job)
    {
        { const std::lock_guard<std::mutex> lock(m_); jobs_.push_back(std::move(job)); }
        cv_.notify_all();
    }

    // ---- game thread ------------------------------------------------------------------------------------------------------

    Session::Session(const Settings& s, Callback cb, Grabber& grabber) : set_(s), cb_(std::move(cb)), grabber_(grabber)
    {
        v_.width = s.width;
        v_.height = s.height;
        v_.fps = s.fps;
        v_.bitrate = s.bitrate;
        v_.choice = s.choice;
        step_ = 1e6 / s.fps;
        worker_ = std::thread([this] { platform::name_thread("clips_encoder"); work(); });
    }
    Session::~Session()
    {
        stop();
        worker_.join();
    }

    int Session::due(int sw, int sh)
    {
        const std::int64_t now = now_us();
        if (paused_ || sw < 16 || sh < 16) return 0;
        {
            const std::lock_guard<std::mutex> lock(m_);
            if (stop_ || dead_) return 0;
            if (v_.width == 0)
            {
                const double k = std::min(1.0, 720.0 / std::min(sw, sh));
                auto fit = [](double v) { return std::max(64, std::min(3840, static_cast<int>(v / 16 + 0.5) * 16)); };
                v_.width = fit(sw * k);
                v_.height = fit(sh * k);
            }
            if (v_.bitrate == 0)
            {
                static const double per_pixel[3] = {0.072, 0.145, 0.29};    // Medium: 4 megabits at 1280 x 720 and 30; more pictures cost less each
                const double rate = 30 * std::pow(v_.fps / 30.0, 0.6);
                v_.bitrate = static_cast<int>(std::max(300000.0, v_.width * static_cast<double>(v_.height) * rate * per_pixel[set_.quality]));
            }
        }
        const std::int64_t last = last_;
        if (host0_ < 0 || now - last_host_ > 1000000)    // the first picture, or the game stood still (minimised, loading)
        {
            clip0_ = last < 0 ? 0 : static_cast<std::int64_t>((static_cast<double>(last) + 1) * step_);
            host0_ = now;
            frame_ = 0;
            line_.anchor(now, to_samples(clip0_));
        }
        // Pictures lie on a fixed grid: steady steps also when the game's own frames come a little early or late. The game's frame that is nearest
        // to a place is taken. A game about as fast as the video gets more freedom: else a frame between two places would go to
        // none, and the next one again, so half of the pictures would be missing
        if (last_due_ > 0 && now - last_due_ < 500000) frame_ = mean(frame_, static_cast<double>(now - last_due_) / step_);
        last_due_ = now;
        const double off = static_cast<double>(clip0_ + now - host0_) / step_ - static_cast<double>(last + 1);
        if (last >= 0 && off < (frame_ > 0.75 ? -0.7 : -frame_ / 2)) return 0;
        last_ = last + 1 + (off > (frame_ > 0.75 ? 0.7 : 0.5) ? static_cast<std::int64_t>(std::floor(off + 0.5)) : 0);
        next_pts_ = last_pts();
        last_host_ = now;
        return grabber_.packed() ? 2 : 1;
    }

    std::int32_t Session::add(double before_us, std::string& why)
    {
        const std::int64_t t = now_us();
        {
            const std::lock_guard<std::mutex> lock(m_);
            if (rec_ && rec_->from < 0 && !rec_->ended) { rec_->from = next_pts_; key_next_ = true; }
            if (key_next_) key_at_ = next_pts_;
        }
        const bool ok = grabber_.submit(v_.width, v_.height, next_pts_, why);
        capture_us_ = mean(capture_us_, before_us + static_cast<double>(now_us() - t));
        const std::lock_guard<std::mutex> lock(m_);
        if (ok) { ++captured_; key_next_ = false; return Ok; }
        ++dropped_;
        if (rec_ && rec_->from == next_pts_) rec_->from = -1;    // that picture is lost: the recording starts with the next one
        return why.empty() ? Ok : GraphicsFailed;
    }

    void Session::hand(Frame&& f)
    {
        const std::lock_guard<std::mutex> lock(m_);
        if (dead_ || stop_) return;
        if (f.pts == key_at_) f.key = true;
        frames_.push_back(std::move(f));
        cv_.notify_all();
    }

    void Session::pause(bool on)
    {
        if (on == paused_) return;
        paused_ = on;
        if (on) line_.pause();
        else if (host0_ >= 0) last_host_ = now_us() - 2000000;    // the next picture sets a new start, right behind the last one
    }

    void Session::stop()
    {
        {
            const std::lock_guard<std::mutex> lock(m_);
            if (stop_) return;
        }
        grabber_.poll(true);    // the last pictures come through hand()
        const std::lock_guard<std::mutex> lock(m_);
        stop_ = true;
        cv_.notify_all();
    }

    std::int32_t Session::save(const std::string& path, double seconds, Callback cb, std::string& why)
    {
        const std::lock_guard<std::mutex> lock(m_);
        if (set_.buffer <= 0) { why = "buffer_seconds is 0: nothing is kept"; return NothingRecorded; }
        if (captured_ == 0) { why = "no picture was captured yet: call gameplay_clip_capture every frame"; return NothingRecorded; }
        saves_.push_back({path, seconds, last_pts(), now_us() + kWait, std::move(cb)});
        cv_.notify_all();
        return Ok;
    }

    std::int32_t Session::record(const std::string& path, Callback cb, std::string& why)
    {
        const std::lock_guard<std::mutex> lock(m_);
        if (rec_) { why = "a recording is open already"; return AlreadyRecording; }
        rec_ = std::make_shared<Recording>();
        rec_->path = path;
        rec_->cb = std::move(cb);
        return Ok;
    }

    std::int32_t Session::record_end(bool cancel, std::string& why)
    {
        const std::lock_guard<std::mutex> lock(m_);
        if (!rec_ || rec_->ended) { why = "no recording is open"; return NotRecording; }
        rec_->ended = true;
        rec_->cancel = cancel;
        rec_->to = last_pts();
        rec_->deadline = now_us() + kWait;
        cv_.notify_all();
        return Ok;
    }

    bool Session::recording()
    {
        const std::lock_guard<std::mutex> lock(m_);
        return rec_ && !rec_->ended;
    }
    bool Session::running()
    {
        const std::lock_guard<std::mutex> lock(m_);
        return !stop_ && !dead_;
    }

    void Session::clear()
    {
        const std::lock_guard<std::mutex> lock(m_);
        forget_ = last_pts();    // pictures on their way to the encoder are older too
        key_next_ = true;
        ring_.clear();
        ring_bytes_ = 0;
    }

    Stats Session::stats()
    {
        const std::lock_guard<std::mutex> lock(m_);
        Stats s;
        s.running = !stop_ && !dead_;
        s.recording = rec_ && !rec_->ended;
        s.paused = paused_;
        s.width = v_.width; s.height = v_.height; s.fps = v_.fps; s.bitrate = v_.bitrate;
        s.captured = captured_; s.encoded = encoded_; s.dropped = dropped_;
        s.encoder = encoder_; s.codec = codec_; s.hardware = hardware_;
        s.sound = sound_on_; s.sound_message = sound_message_;
        for (const PacketPtr& p : ring_)
            if (p->video && p->key) { s.buffer_seconds = (static_cast<double>(got_video_ - p->pts) + step_) / 1e6; break; }
        s.buffer_bytes = ring_bytes_;
        s.memory = ring_bytes_ + grabber_.memory() + (sound_on_ ? line_.memory() : 0);
        s.capture_ms = capture_us_ / 1000;
        s.encode_ms = encode_us_ / 1000;
        if (rec_) { s.rec_seconds = rec_->seconds; s.rec_bytes = rec_->bytes; }
        return s;
    }

    // ---- worker thread ------------------------------------------------------------------------------------------------------

    void Session::tell(const Callback& cb, const Event& e)
    {
        if (cb) writer_.post([cb, e] { cb(e); });    // in order with the files
    }

    bool Session::open(int choice, std::string& why)
    {
        video_ = platform::video_encoder();
        if (!video_) { why = "this system has no video encoder"; return false; }
        video_->sink = [this](Packet&& p) { packet(std::move(p)); };
        VideoSettings v = v_;
        v.choice = choice;
        if (!video_->open(v, why)) { video_.reset(); return false; }
        const std::lock_guard<std::mutex> lock(m_);
        encoder_ = video_->name;
        hardware_ = video_->hardware;
        codec_ = video_->format.codec == VideoCodec::H264 ? "h264" : "vp9";
        in_ = 0;
        return true;
    }

    void Session::start_sound(std::int64_t pts)
    {
        std::string no;
        bool ok = false;
        if (set_.sound)
        {
            sound_ = platform::sound_encoder();
            source_ = platform::sound_source();
            if (!sound_ || !source_) no = "this system has no way to record the game's sound";
            else
            {
                sound_->sink = [this](Packet&& p) { p.video = false; packet(std::move(p)); };
                ok = sound_->open(no);
                if (ok)
                {
                    sound_format_ = sound_->format;
                    sound_at_ = to_samples(pts) / sound_format_.frame * sound_format_.frame;
                    ok = source_->start([this](const float* s, int n, int c, int r, std::int64_t t) { line_.write(s, n, c, r, t); }, no);
                }
            }
            if (!ok) { source_.reset(); sound_.reset(); sound_format_ = SoundFormat(); }
        }
        else no = "off";
        const std::lock_guard<std::mutex> lock(m_);
        sound_on_ = ok;
        sound_message_ = no;
    }

    void Session::work()
    {
        std::string why;
        bool opened = false;
        std::int64_t first_in = 0, last_in = now_us(), last_key = INT64_MIN / 2;
        for (;;)
        {
            Frame f;
            bool have = false, stopping = false;
            {
                std::unique_lock<std::mutex> lock(m_);
                auto busy = [this] { return !saves_.empty() || (rec_ && rec_->ended); };
                auto wake = [this] { return !frames_.empty() || stop_; };
                if (busy()) cv_.wait_for(lock, std::chrono::milliseconds(20), wake);
                else cv_.wait(lock, [&] { return wake() || busy(); });
                if (!frames_.empty()) { f = std::move(frames_.front()); frames_.pop_front(); have = true; }
                else stopping = stop_;
            }
            if (have && !opened)
            {
                if (!open(v_.choice, why)) { f = Frame(); fail(EncoderFailed, why); break; }
                opened = true;
                start_sound(f.pts);
                Event e;
                e.type = Started;
                e.width = v_.width;
                e.height = v_.height;
                e.message = video_->name;
                tell(cb_, e);
            }
            if (have)
            {
                const std::int64_t t = now_us();
                last_in = t;
                // a key picture every second of time: encoders count pictures, and a slow game makes fewer of them
                if (f.pts - last_key >= 1000000 - static_cast<std::int64_t>(step_ / 2)) f.key = true;
                if (f.key) last_key = f.pts;
                bool ok = video_->encode(f, why), nothing = false;
                {
                    const std::lock_guard<std::mutex> lock(m_);
                    if (++in_ == 1) first_in = t;
                    nothing = encoded_ == 0;
                    if (ok && nothing && in_ > v_.fps && t - first_in > 3000000) { ok = false; why = "the encoder gives no pictures"; }
                }
                if (!ok && nothing && video_->hardware && v_.choice == Auto)
                {
                    // a graphics driver that promises an encoder it doesn't have: the system's own one takes over
                    f.key = true;
                    ok = open(Software, why) && video_->encode(f, why);
                }
                const std::int64_t pts = f.pts;
                f = Frame();    // its memory goes back to the graphics card
                if (!ok) { fail(EncoderFailed, why); break; }
                if (sound_) sound_until(to_samples(pts) - kSoundRate / 8);    // sound arrives a little later than the picture it belongs to
                const std::lock_guard<std::mutex> lock(m_);
                encode_us_ = mean(encode_us_, static_cast<double>(now_us() - t));
            }
            if (stopping)
            {
                if (source_) source_->stop();
                if (opened)
                {
                    if (sound_)
                    {
                        sound_until(to_samples(last_pts() + static_cast<std::int64_t>(step_)) + sound_format_.priming + sound_format_.frame);
                        std::string no;
                        if (!sound_->flush(no)) { const std::lock_guard<std::mutex> lock(m_); sound_message_ = no; }
                    }
                    if (!video_->flush(why)) { fail(EncoderFailed, why); break; }
                }
                finish_saves(true);
                finish_recording(true);
                Event e;
                e.type = Stopped;
                tell(cb_, e);
                break;
            }
            if (!have && opened)    // a save waits, and no picture came for a moment
            {
                video_->poll();
                if (sound_) sound_->poll();
                if (sound_ && now_us() - last_in > 200000)    // paused: the sound that belongs to the last picture comes out now
                    sound_until(to_samples(last_pts() + static_cast<std::int64_t>(step_)) + sound_format_.priming + sound_format_.frame);
            }
            finish_saves(false);
            finish_recording(false);
        }
        if (source_) source_->stop();
        source_.reset();
        sound_.reset();
        video_.reset();
        {
            const std::lock_guard<std::mutex> lock(m_);
            dead_ = true;
            frames_.clear();
            ring_.clear();
            ring_bytes_ = 0;
        }
        writer_.post([this] { done_ = true; });
    }

    void Session::sound_until(std::int64_t sample)
    {
        std::vector<float> piece(static_cast<std::size_t>(sound_format_.frame) * 2);
        std::string why;
        while (sound_at_ + sound_format_.frame <= sample)
        {
            line_.read(sound_at_, piece.data(), sound_format_.frame);
            if (!sound_->encode(piece.data(), sound_at_, why))
            {
                const std::lock_guard<std::mutex> lock(m_);    // the pictures go on without sound
                sound_message_ = why;
                sound_on_ = false;
                sound_at_ = INT64_MAX / 4;
                return;
            }
            sound_at_ += sound_format_.frame;
        }
    }

    void Session::packet(Packet&& p)
    {
        const PacketPtr k = std::make_shared<const Packet>(std::move(p));
        const std::lock_guard<std::mutex> lock(m_);
        if (k->video) { ++encoded_; got_video_ = std::max(got_video_, k->pts); video_format_ = video_->format; }
        else got_sound_ = std::max(got_sound_, to_us(k->pts + sound_format_.frame - sound_format_.priming));
        if (rec_ && rec_->from >= 0 && !rec_->keyed && k->video && k->pts >= rec_->from)
        {
            // a video can only begin with a key picture, and some encoders make it a little later than they were asked to
            if (k->key) { rec_->from = k->pts; rec_->keyed = true; }
            else if (!rec_->asked) rec_->asked = key_next_ = true;
        }
        if (rec_ && rec_->from >= 0 && !rec_->failed)
        {
            const std::int64_t heard = k->pts - sound_format_.priming;    // where this sound packet starts to be heard
            const bool in = k->video ? rec_->keyed && k->pts >= rec_->from && (!rec_->ended || k->pts <= rec_->to)
                                     : heard + 2 * sound_format_.frame > to_samples(rec_->from) && (!rec_->ended || heard < to_samples(rec_->to + static_cast<std::int64_t>(step_)));
            if (in) to_file(rec_, k);
        }
        if (set_.buffer > 0 && (k->video ? k->pts : to_us(k->pts)) > forget_)
        {
            ring_.push_back(k);
            ring_bytes_ += static_cast<double>(k->data.size());
            if (k->video) trim();
        }
        cv_.notify_all();
    }

    // A clip starts with a key picture: everything goes that isn't needed to reach back buffer_seconds, or that is over the
    // memory limit. The last whole second always stays, so a low limit never leaves an empty buffer
    void Session::trim()
    {
        if (!saves_.empty()) return;    // a save still waits for its last sound: what it needs must stay
        const std::int64_t wish = got_video_ + static_cast<std::int64_t>(step_) - static_cast<std::int64_t>(set_.buffer * 1e6);
        for (;;)
        {
            std::int64_t second = -1;
            int keys = 0;
            for (auto it = ring_.begin(); it != ring_.end() && keys < 3; ++it)
                if ((*it)->video && (*it)->key && ++keys == 2) second = (*it)->pts;
            const bool old = keys >= 2 && second <= wish, full = keys >= 3 && ring_bytes_ > set_.max_mb * 1048576.0;
            if (!old && !full) return;
            // the packets before the second key picture; sound that belongs to what stays is kept
            const std::int64_t keep = to_samples(second) + sound_format_.priming - 2 * sound_format_.frame;
            std::deque<PacketPtr> rest;
            for (PacketPtr& p : ring_)
            {
                if (p->video ? p->pts >= second : p->pts >= keep) rest.push_back(std::move(p));
                else ring_bytes_ -= static_cast<double>(p->data.size());
            }
            ring_.swap(rest);
        }
    }

    void Session::finish_saves(bool all)
    {
        const std::lock_guard<std::mutex> lock(m_);
        for (auto it = saves_.begin(); it != saves_.end();)
        {
            const bool ready = got_video_ >= it->end && (!sound_on_ || got_sound_ >= it->end);
            if (!ready && !all && now_us() < it->deadline) { ++it; continue; }
            const Save s = *it;
            it = saves_.erase(it);
            const std::int64_t one = static_cast<std::int64_t>(step_), end = std::min(s.end, got_video_);
            // 0 = the whole buffer: buffer_seconds back. What is older is still here when the encoder ran behind (trim waits for saves)
            const double reach = s.seconds <= 0 ? set_.buffer : s.seconds;
            const std::int64_t wish = end + one - static_cast<std::int64_t>(reach * 1e6 + 0.5);
            std::int64_t from = -1;
            for (const PacketPtr& p : ring_)
                if (p->video && p->key && p->pts <= end && (from < 0 || p->pts <= wish)) from = p->pts;
            auto list = std::make_shared<std::vector<PacketPtr>>();
            if (from >= 0)
                for (const PacketPtr& p : ring_)
                {
                    const std::int64_t heard = p->pts - sound_format_.priming;
                    if (p->video ? p->pts >= from && p->pts <= end : heard + 2 * sound_format_.frame > to_samples(from) && heard < to_samples(end + one)) list->push_back(p);
                }
            const VideoFormat v = video_format_;
            const SoundFormat a = sound_format_;
            writer_.post([s, list, v, a] {
                Event e;
                e.path = s.path;
                std::string why;
                std::int64_t told = now_us();
                const std::string part = s.path + ".part";
                bool ok = !list->empty();
                if (!ok) { why = "the buffer is empty"; e.error = NothingRecorded; }
                else
                {
                    ok = Mp4::write(part, v, a, *list, [&](double p) {
                        if (!s.cb || now_us() - told < 50000) return;
                        told = now_us();
                        Event q;
                        q.type = Progress;
                        q.path = s.path;
                        q.progress = p;
                        s.cb(q);
                    }, e, why);
                    if (ok && !move_file(part, s.path)) { ok = false; why = "can't write " + s.path; }
                    if (!ok) { remove_file(part); e.error = FileFailed; }
                }
                e.type = ok ? Saved : Failed;
                e.progress = ok ? 1 : 0;
                e.message = why;
                if (s.cb) s.cb(e);
            });
        }
    }

    void Session::to_file(const std::shared_ptr<Recording>& r, const PacketPtr& p)
    {
        const VideoFormat v = video_format_;
        const SoundFormat a = sound_format_;
        writer_.post([this, r, p, v, a] {
            if (r->failed) return;
            std::string why;
            bool ok = true;
            if (!r->file)
            {
                r->file = std::make_unique<Mp4>(v, a);
                ok = r->file->begin(r->path + ".part", why);
            }
            ok = ok && r->file->add(*p, why);
            r->seconds = r->file->seconds();
            r->bytes = r->file->bytes();
            Event e;
            e.path = r->path;
            e.seconds = r->seconds;
            e.bytes = r->bytes;
            e.frames = r->file->frames();
            if (ok)
            {
                if (!r->cb || now_us() - r->told < 1000000) return;
                r->told = now_us();
                e.type = Progress;
                r->cb(e);
                return;
            }
            r->file.reset();
            remove_file(r->path + ".part");
            {
                const std::lock_guard<std::mutex> lock(m_);
                r->failed = true;
                if (rec_ == r) rec_.reset();
            }
            e.type = Failed;
            e.error = FileFailed;
            e.message = why;
            if (r->cb) r->cb(e);
        });
    }

    void Session::finish_recording(bool all)
    {
        std::shared_ptr<Recording> r;
        {
            const std::lock_guard<std::mutex> lock(m_);
            if (!rec_ || (!rec_->ended && !all)) return;
            const bool ready = rec_->cancel || rec_->from < 0 || (got_video_ >= rec_->to && (!sound_on_ || got_sound_ >= rec_->to));
            if (!ready && !all && now_us() < rec_->deadline) return;
            r = std::move(rec_);
            rec_.reset();
        }
        writer_.post([r] {
            if (r->failed) return;
            Event e;
            e.path = r->path;
            std::string why;
            bool ok = false;
            const std::string part = r->path + ".part";
            if (r->cancel) { e.error = Cancelled; why = "cancelled"; }
            else if (!r->file) { e.error = NothingRecorded; why = "no picture was recorded"; }
            else
            {
                ok = r->file->finish(why) && move_file(part, r->path);
                if (!ok) { e.error = FileFailed; if (why.empty()) why = "can't write " + r->path; }
                e.width = r->file->width();
                e.height = r->file->height();
                e.seconds = r->file->seconds();
                e.bytes = r->file->bytes();
                e.frames = r->file->frames();
            }
            r->file.reset();
            if (!ok) remove_file(part);
            e.type = ok ? Saved : Failed;
            e.progress = ok ? 1 : 0;
            e.message = why;
            if (r->cb) r->cb(e);
        });
    }

    void Session::fail(std::int32_t error, const std::string& why)
    {
        const std::lock_guard<std::mutex> lock(m_);
        dead_ = true;
        Event e;
        e.type = Failed;
        e.error = error;
        e.message = why;
        for (const Save& s : saves_) { Event q = e; q.path = s.path; tell(s.cb, q); }
        saves_.clear();
        if (rec_)
        {
            const std::shared_ptr<Recording> r = std::move(rec_);
            rec_.reset();
            writer_.post([r, e]() mutable {
                if (r->failed) return;
                r->file.reset();
                remove_file(r->path + ".part");
                e.path = r->path;
                if (r->cb) r->cb(e);
            });
        }
        tell(cb_, e);
    }
}
