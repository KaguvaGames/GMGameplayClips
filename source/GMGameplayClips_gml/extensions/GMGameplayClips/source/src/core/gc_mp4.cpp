#include "core/gc_mp4.h"

#include <algorithm>
#include <cstring>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace gmgc
{
#ifdef _WIN32
    static std::wstring wide(const std::string& s)
    {
        std::wstring w(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0)), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), static_cast<int>(w.size()));
        w.pop_back();
        return w;
    }
    std::FILE* open_file(const std::string& path, const char* mode)
    {
        std::FILE* f = nullptr;
        return _wfopen_s(&f, wide(path).c_str(), wide(mode).c_str()) == 0 ? f : nullptr;
    }
    bool move_file(const std::string& a, const std::string& b) { return MoveFileExW(wide(a).c_str(), wide(b).c_str(), MOVEFILE_REPLACE_EXISTING) != 0; }
    void remove_file(const std::string& p) { DeleteFileW(wide(p).c_str()); }
#else
    std::FILE* open_file(const std::string& path, const char* mode) { return std::fopen(path.c_str(), mode); }
    bool move_file(const std::string& a, const std::string& b) { return std::rename(a.c_str(), b.c_str()) == 0; }
    void remove_file(const std::string& p) { std::remove(p.c_str()); }
#endif

    namespace
    {
        constexpr std::uint32_t kScale = 90000;    // the picture track counts in 1 / 90000 s

        // Boxes: a size, a name, contents
        struct Out
        {
            std::vector<std::uint8_t> b;
            void u8(unsigned v) { b.push_back(static_cast<std::uint8_t>(v)); }
            void u16(unsigned v) { u8(v >> 8); u8(v); }
            void u32(std::uint32_t v) { u16(v >> 16); u16(v & 0xFFFF); }
            void u64(std::uint64_t v) { u32(static_cast<std::uint32_t>(v >> 32)); u32(static_cast<std::uint32_t>(v)); }
            void zero(int n) { b.insert(b.end(), static_cast<std::size_t>(n), 0); }
            void text(const char* s) { b.insert(b.end(), s, s + 4); }
            void raw(const std::vector<std::uint8_t>& v) { b.insert(b.end(), v.begin(), v.end()); }
            void matrix() { for (std::uint32_t v : {0x10000u, 0u, 0u, 0u, 0x10000u, 0u, 0u, 0u, 0x40000000u}) u32(v); }
        };
        struct Box
        {
            Out& o;
            std::size_t at;
            Box(Out& out, const char* name) : o(out), at(out.b.size()) { o.u32(0); o.text(name); }
            Box(Out& out, const char* name, std::uint32_t version_flags) : Box(out, name) { o.u32(version_flags); }
            ~Box()
            {
                const std::size_t n = o.b.size() - at;
                for (std::size_t i = 0; i < 4; ++i) o.b[at + i] = static_cast<std::uint8_t>(n >> (24 - 8 * i));
            }
            Box(const Box&) = delete;
            Box& operator=(const Box&) = delete;
        };

        std::int64_t ticks(std::int64_t us) { return (us * 9 + 50) / 100; }

        void head(Out& o)
        {
            Box f(o, "ftyp");
            o.text("isom"); o.u32(512); o.text("isom"); o.text("iso2"); o.text("avc1"); o.text("mp41");
        }
        void descriptor(Out& o, int tag, std::size_t n)
        {
            o.u8(static_cast<unsigned>(tag)); o.u8(0x80); o.u8(0x80); o.u8(0x80); o.u8(static_cast<unsigned>(n));
        }
        // Sample, time: runs of the same step
        void stts(Out& o, const std::vector<std::uint32_t>& steps)
        {
            Box x(o, "stts", 0);
            std::vector<std::pair<std::uint32_t, std::uint32_t>> runs;
            for (std::uint32_t s : steps)
            {
                if (!runs.empty() && runs.back().second == s) ++runs.back().first;
                else runs.emplace_back(1u, s);
            }
            o.u32(static_cast<std::uint32_t>(runs.size()));
            for (const auto& r : runs) { o.u32(r.first); o.u32(r.second); }
        }
    }

    Mp4::~Mp4() { if (file_) std::fclose(file_); }

    void Mp4::note(const Packet& p, std::uint64_t at)
    {
        (p.video ? v_ : s_).push_back({p.pts, at, static_cast<std::uint32_t>(p.data.size()), p.key});
    }

    double Mp4::seconds() const
    {
        return v_.empty() ? 0 : static_cast<double>(v_.back().pts - v_.front().pts) / 1e6 + 1.0 / video_.fps;
    }

    std::vector<std::uint8_t> Mp4::table() const
    {
        Out o;
        const std::int64_t v0 = ticks(v_.front().pts), last = ticks(1000000 / video_.fps);
        const std::uint64_t v_len = static_cast<std::uint64_t>(ticks(v_.back().pts) - v0 + last);
        const std::uint32_t movie_ms = static_cast<std::uint32_t>(v_len / 90);

        auto track = [&](bool video) {
            const std::vector<Sample>& list = video ? v_ : s_;
            std::vector<std::uint32_t> steps;
            std::uint64_t media = 0;
            std::uint32_t play_ms = movie_ms;
            std::int64_t skip = 0;
            std::uint32_t empty_ms = 0;
            if (video)
            {
                for (std::size_t i = 0; i < list.size(); ++i)
                    steps.push_back(static_cast<std::uint32_t>(i + 1 < list.size() ? std::max<std::int64_t>(1, ticks(list[i + 1].pts) - ticks(list[i].pts)) : last));
                media = v_len;
            }
            else
            {
                for (std::size_t i = 0; i < list.size(); ++i)
                    steps.push_back(static_cast<std::uint32_t>(i + 1 < list.size() ? std::max<std::int64_t>(1, list[i + 1].pts - list[i].pts) : sound_.frame));
                for (std::uint32_t s : steps) media += s;
                // where in the sound the first picture is. The encoder's own silence at its start counts as sound
                skip = v_.front().pts * kSoundRate / 1000000 + sound_.priming - list.front().pts;
                if (skip < 0) { empty_ms = static_cast<std::uint32_t>(-skip * 1000 / kSoundRate); skip = 0; }
                const std::int64_t left = static_cast<std::int64_t>(media) - skip;
                const std::int64_t left_ms = std::max<std::int64_t>(0, left * 1000 / kSoundRate);
                play_ms = static_cast<std::uint32_t>(std::min<std::int64_t>(left_ms, static_cast<std::int64_t>(movie_ms) - empty_ms));
            }
            Box trak(o, "trak");
            {
                Box x(o, "tkhd", 3);
                o.u32(0); o.u32(0); o.u32(video ? 1 : 2); o.u32(0); o.u32(video ? movie_ms : empty_ms + play_ms);
                o.zero(8); o.u16(0); o.u16(video ? 0 : 1); o.u16(video ? 0 : 0x0100); o.u16(0);
                o.matrix();
                o.u32(video ? static_cast<std::uint32_t>(video_.width) << 16 : 0); o.u32(video ? static_cast<std::uint32_t>(video_.height) << 16 : 0);
            }
            {
                Box e(o, "edts");
                Box x(o, "elst", 0);
                o.u32(empty_ms ? 2 : 1);
                if (empty_ms) { o.u32(empty_ms); o.u32(0xFFFFFFFFu); o.u32(0x10000); }
                o.u32(play_ms); o.u32(static_cast<std::uint32_t>(skip)); o.u32(0x10000);
            }
            Box mdia(o, "mdia");
            {
                Box x(o, "mdhd", 0x01000000);    // 64-bit length: long recordings
                o.u64(0); o.u64(0); o.u32(video ? kScale : kSoundRate); o.u64(media); o.u16(0x55C4); o.u16(0);
            }
            {
                Box x(o, "hdlr", 0);
                o.u32(0); o.text(video ? "vide" : "soun"); o.zero(12); o.text(video ? "Vide" : "Soun"); o.u8(0);
            }
            Box minf(o, "minf");
            if (video) { Box x(o, "vmhd", 1); o.zero(8); }
            else { Box x(o, "smhd", 0); o.zero(4); }
            {
                Box d(o, "dinf");
                Box r(o, "dref", 0);
                o.u32(1);
                Box u(o, "url ", 1);
            }
            Box stbl(o, "stbl");
            {
                Box d(o, "stsd", 0);
                o.u32(1);
                if (video)
                {
                    Box e(o, video_.codec == VideoCodec::H264 ? "avc1" : "vp09");
                    o.zero(6); o.u16(1); o.zero(16); o.u16(static_cast<unsigned>(video_.width)); o.u16(static_cast<unsigned>(video_.height));
                    o.u32(0x480000); o.u32(0x480000); o.u32(0); o.u16(1); o.zero(32); o.u16(24); o.u16(0xFFFF);
                    { Box c(o, video_.codec == VideoCodec::H264 ? "avcC" : "vpcC"); o.raw(video_.config); }
                    { Box c(o, "colr"); o.text("nclx"); o.u16(1); o.u16(1); o.u16(1); o.u8(0); }
                    { Box c(o, "pasp"); o.u32(1); o.u32(1); }
                }
                else
                {
                    const bool aac = sound_.codec == SoundCodec::Aac;
                    Box e(o, aac ? "mp4a" : "Opus");
                    o.zero(6); o.u16(1); o.zero(8); o.u16(2); o.u16(16); o.zero(4); o.u32(static_cast<std::uint32_t>(kSoundRate) << 16);
                    if (aac)
                    {
                        Box c(o, "esds", 0);
                        const std::size_t n = sound_.config.size();
                        descriptor(o, 3, 3 + 5 + 13 + 5 + n + 5 + 1); o.u16(2); o.u8(0);
                        descriptor(o, 4, 13 + 5 + n); o.u8(0x40); o.u8(0x15); o.zero(3);
                        o.u32(static_cast<std::uint32_t>(sound_.bitrate)); o.u32(static_cast<std::uint32_t>(sound_.bitrate));
                        descriptor(o, 5, n); o.raw(sound_.config);
                        descriptor(o, 6, 1); o.u8(2);
                    }
                    else { Box c(o, "dOps"); o.u8(0); o.u8(2); o.u16(static_cast<unsigned>(sound_.priming)); o.u32(kSoundRate); o.u16(0); o.u8(0); }
                }
            }
            stts(o, steps);
            if (video)
            {
                Box x(o, "stss", 0);
                const std::size_t count = o.b.size();
                o.u32(0);
                std::uint32_t n = 0;
                for (std::size_t i = 0; i < list.size(); ++i)
                    if (list[i].key) { o.u32(static_cast<std::uint32_t>(i + 1)); ++n; }
                for (std::size_t i = 0; i < 4; ++i) o.b[count + i] = static_cast<std::uint8_t>(n >> (24 - 8 * i));
            }
            // samples of one track that lie side by side are a chunk
            std::vector<std::pair<std::uint64_t, std::uint32_t>> chunks;
            std::uint64_t end = 0;
            for (const Sample& s : list)
            {
                if (chunks.empty() || s.at != end) chunks.emplace_back(s.at, 0u);
                ++chunks.back().second;
                end = s.at + s.size;
            }
            {
                Box x(o, "stsc", 0);
                const std::size_t count = o.b.size();
                o.u32(0);
                std::uint32_t n = 0, was = 0;
                for (std::size_t i = 0; i < chunks.size(); ++i)
                    if (chunks[i].second != was) { was = chunks[i].second; o.u32(static_cast<std::uint32_t>(i + 1)); o.u32(was); o.u32(1); ++n; }
                for (std::size_t i = 0; i < 4; ++i) o.b[count + i] = static_cast<std::uint8_t>(n >> (24 - 8 * i));
            }
            {
                Box x(o, "stsz", 0);
                o.u32(0); o.u32(static_cast<std::uint32_t>(list.size()));
                for (const Sample& s : list) o.u32(s.size);
            }
            {
                Box x(o, "co64", 0);
                o.u32(static_cast<std::uint32_t>(chunks.size()));
                for (const auto& c : chunks) o.u64(c.first);
            }
        };

        {
            Box moov(o, "moov");
            {
                Box x(o, "mvhd", 0);
                o.u32(0); o.u32(0); o.u32(1000); o.u32(movie_ms); o.u32(0x10000); o.u16(0x0100); o.zero(10); o.matrix(); o.zero(24); o.u32(3);
            }
            track(true);
            if (!s_.empty()) track(false);
        }
        return std::move(o.b);
    }

    bool Mp4::begin(const std::string& path, std::string& why)
    {
        file_ = open_file(path, "wb");
        if (!file_) { why = "can't write " + path; return false; }
        Out o;
        head(o);
        mdat_ = o.b.size();
        o.u32(1); o.text("mdat"); o.u64(0);    // its real size comes in finish()
        at_ = o.b.size();
        if (std::fwrite(o.b.data(), 1, o.b.size(), file_) == o.b.size()) return true;
        why = "the disk is full";
        return false;
    }

    bool Mp4::add(const Packet& p, std::string& why)
    {
        if (std::fwrite(p.data.data(), 1, p.data.size(), file_) != p.data.size()) { why = "the disk is full"; return false; }
        note(p, at_);
        at_ += p.data.size();
        return true;
    }

    bool Mp4::finish(std::string& why)
    {
        if (v_.empty()) { why = "no picture was recorded"; return false; }
        const std::vector<std::uint8_t> t = table();
        Out size;
        size.u64(at_ - mdat_);
        bool ok = std::fwrite(t.data(), 1, t.size(), file_) == t.size();
        ok = std::fseek(file_, static_cast<long>(mdat_ + 8), SEEK_SET) == 0 && std::fwrite(size.b.data(), 1, 8, file_) == 8 && ok;
        ok = std::fclose(file_) == 0 && ok;
        file_ = nullptr;
        at_ += t.size();
        if (!ok) why = "the disk is full";
        return ok;
    }

    bool Mp4::write(const std::string& path, const VideoFormat& v, const SoundFormat& s, const std::vector<PacketPtr>& packets,
                    const std::function<void(double)>& progress, Event& facts, std::string& why)
    {
        Mp4 m(v, s);
        for (const PacketPtr& p : packets) m.note(*p, 0);
        if (m.v_.empty()) { why = "no picture was recorded"; return false; }
        // the table's size depends only on how the samples lie, not on where: place them once, measure, place them again
        Out o;
        head(o);
        std::uint64_t total = 0;
        auto place = [&](std::uint64_t at) {
            std::size_t iv = 0, is = 0;
            for (const PacketPtr& p : packets) { (p->video ? m.v_[iv++] : m.s_[is++]).at = at; at += p->data.size(); }
            return at;
        };
        total = place(0);
        const std::size_t table_size = m.table().size();
        place(o.b.size() + table_size + 8);
        o.raw(m.table());
        if (total + 8 > 0xFFFFFFFFull) { why = "the clip is over 4 GB"; return false; }
        o.u32(static_cast<std::uint32_t>(total + 8));
        o.text("mdat");
        m.file_ = open_file(path, "wb");
        if (!m.file_) { why = "can't write " + path; return false; }
        bool ok = std::fwrite(o.b.data(), 1, o.b.size(), m.file_) == o.b.size();
        std::uint64_t done = 0;
        for (const PacketPtr& p : packets)
        {
            if (!ok) break;
            ok = std::fwrite(p->data.data(), 1, p->data.size(), m.file_) == p->data.size();
            done += p->data.size();
            if (progress) progress(static_cast<double>(done) / static_cast<double>(std::max<std::uint64_t>(1, total)));
        }
        ok = std::fclose(m.file_) == 0 && ok;
        m.file_ = nullptr;
        if (!ok) { why = "the disk is full"; return false; }
        facts.seconds = m.seconds();
        facts.bytes = static_cast<double>(o.b.size() + total);
        facts.frames = m.frames();
        facts.width = v.width;
        facts.height = v.height;
        return true;
    }
}
