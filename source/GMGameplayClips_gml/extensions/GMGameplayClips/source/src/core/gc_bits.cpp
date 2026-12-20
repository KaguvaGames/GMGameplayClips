#include "core/gc_bits.h"

namespace gmgc
{
    bool annexb_to_avc(const std::uint8_t* d, std::size_t n, std::vector<std::uint8_t>& out, std::vector<std::uint8_t>& sps, std::vector<std::uint8_t>& pps)
    {
        bool key = false;
        each_nal(d, n, [&](const std::uint8_t* p, std::size_t s) {
            const int kind = p[0] & 31;
            if (kind == 7) { if (sps.empty()) sps.assign(p, p + s); return; }
            if (kind == 8) { if (pps.empty()) pps.assign(p, p + s); return; }
            if (kind == 9 || kind == 12) return;    // delimiters and padding
            if (kind == 5) key = true;
            for (int k = 24; k >= 0; k -= 8) out.push_back(static_cast<std::uint8_t>(s >> k));
            out.insert(out.end(), p, p + s);
        });
        return key;
    }

    std::vector<std::uint8_t> make_avcc(const std::vector<std::uint8_t>& sps, const std::vector<std::uint8_t>& pps)
    {
        std::vector<std::uint8_t> o;
        if (sps.size() < 4 || pps.empty()) return o;
        o = {1, sps[1], sps[2], sps[3], 0xFF, 0xE1, static_cast<std::uint8_t>(sps.size() >> 8), static_cast<std::uint8_t>(sps.size())};
        o.insert(o.end(), sps.begin(), sps.end());
        o.push_back(1);
        o.push_back(static_cast<std::uint8_t>(pps.size() >> 8));
        o.push_back(static_cast<std::uint8_t>(pps.size()));
        o.insert(o.end(), pps.begin(), pps.end());
        if (sps[1] == 100 || sps[1] == 110 || sps[1] == 122 || sps[1] == 144) o.insert(o.end(), {0xFD, 0xF8, 0xF8, 0});    // 4:2:0, 8 bits
        return o;
    }

    std::vector<std::uint8_t> make_vpcc(int width, int height, int fps)
    {
        const double rate = static_cast<double>(width) * height * fps;
        const std::uint8_t level = rate <= 4608000 ? 21 : rate <= 9216000 ? 30 : rate <= 20736000 ? 31 : rate <= 36864000 ? 40 : rate <= 83558400 ? 41 : rate <= 160432128 ? 50 : 51;
        // version 1, profile 0, 8 bits, 4:2:0, video range, BT.709
        return {1, 0, 0, 0, 0, level, (8 << 4) | (1 << 1), 1, 1, 1, 0, 0};
    }
}
