// GMGameplayClips: writes MP4 files. One picture track and one sound track, no codec inside: it only packs what the system's encoders made
#pragma once

#include "core/gc_types.h"

#include <cstdio>

namespace gmgc
{
    std::FILE* open_file(const std::string& path, const char* mode);    // UTF-8 names on every system
    bool move_file(const std::string& from, const std::string& to);
    void remove_file(const std::string& path);

    class Mp4
    {
    public:
        Mp4(const VideoFormat& v, const SoundFormat& s) : video_(v), sound_(s) {}
        ~Mp4();
        Mp4(const Mp4&) = delete;
        Mp4& operator=(const Mp4&) = delete;

        // A file that grows while the game is recorded; the table is written at its end
        bool begin(const std::string& path, std::string& why);
        bool add(const Packet& p, std::string& why);
        bool finish(std::string& why);

        // A whole clip at once, with the table in front so that it can be played while it downloads
        static bool write(const std::string& path, const VideoFormat& v, const SoundFormat& s, const std::vector<PacketPtr>& packets,
                          const std::function<void(double)>& progress, Event& facts, std::string& why);

        double seconds() const;
        double bytes() const { return static_cast<double>(at_); }
        int frames() const { return static_cast<int>(v_.size()); }
        int width() const { return video_.width; }
        int height() const { return video_.height; }

    private:
        struct Sample { std::int64_t pts; std::uint64_t at; std::uint32_t size; bool key; };
        void note(const Packet& p, std::uint64_t at);
        std::vector<std::uint8_t> table() const;
        VideoFormat video_;
        SoundFormat sound_;
        std::vector<Sample> v_, s_;
        std::uint64_t at_ = 0, mdat_ = 0;
        std::FILE* file_ = nullptr;
    };
}
