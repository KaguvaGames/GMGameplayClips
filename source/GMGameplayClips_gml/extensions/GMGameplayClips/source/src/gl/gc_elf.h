// GMGameplayClips on Android and Linux: puts a function of ours in a program's table of functions that come from elsewhere
#pragma once

namespace gmgc
{
    // In `library` (part of its file name; nullptr: the program itself), calls of `name` go to `mine` from now on.
    // `old` gets what was there; on Linux that may be the loader's own helper: look the function up with dlsym instead
    bool replace_function(const char* library, const char* name, void* mine, void** old);
}
