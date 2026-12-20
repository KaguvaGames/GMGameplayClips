// GMGameplayClips: for systems where the game's sound is taken inside the game, right where GameMaker gives it to the system
// (Mac, iPhone, Android, Linux). A hook calls push() on the sound thread, which never waits; a thread of its own hands the sound on.
#pragma once

#include "core/gc_types.h"

namespace gmgc::tap
{
    enum class Kind { F32, F32Planar, S16 };

    void ready();    // a hook is in place and the game's sound goes through it
    bool is_ready();
    bool is_on();
    // `data`: the samples, or with F32Planar an array of pointers, one for each channel
    void push(const void* data, int frames, int channels, int rate, Kind kind, std::int64_t when);
    std::unique_ptr<SoundSource> source();
}
