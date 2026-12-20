// GMGameplayClips: H.264 streams with start codes (00 00 01) to the form that MP4 files have (lengths)
#pragma once

#include "core/gc_types.h"

namespace gmgc
{
    // Goes through a stream with start codes, calls f(first byte, size) for each unit
    template <class F>
    void each_nal(const std::uint8_t* d, std::size_t n, F f)
    {
        std::size_t i = 0;
        auto code = [&](std::size_t p) { return p + 3 <= n && d[p] == 0 && d[p + 1] == 0 && d[p + 2] == 1; };
        while (i < n && !code(i)) ++i;
        while (i < n)
        {
            const std::size_t a = i + 3;
            std::size_t b = a;
            while (b < n && !code(b)) ++b;
            std::size_t e = b;
            while (e > a && d[e - 1] == 0) --e;    // zeros before the next start code
            if (e > a) f(d + a, e - a);
            i = b;
        }
    }

    // Appends the pictures of `d` with lengths to `out`, keeps parameter sets aside. True: it holds a key picture
    bool annexb_to_avc(const std::uint8_t* d, std::size_t n, std::vector<std::uint8_t>& out, std::vector<std::uint8_t>& sps, std::vector<std::uint8_t>& pps);
    std::vector<std::uint8_t> make_avcc(const std::vector<std::uint8_t>& sps, const std::vector<std::uint8_t>& pps);
    std::vector<std::uint8_t> make_vpcc(int width, int height, int fps);
}
