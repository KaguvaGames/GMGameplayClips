// GMGameplayClips on Windows: small helpers shared by the files of this folder
#pragma once

#include "core/gc_types.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <wrl/client.h>

namespace gmgc::win
{
    using Microsoft::WRL::ComPtr;
    std::string failed(const char* what, HRESULT hr);    // "CreateTexture2D failed (0x80070057)"
    std::wstring wide(const std::string& utf8);
    std::string utf8(const wchar_t* w);

    // COM on a thread for as long as the object lives
    struct Com
    {
        Com() : hr(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) {}
        ~Com() { if (SUCCEEDED(hr)) CoUninitialize(); }
        Com(const Com&) = delete;
        Com& operator=(const Com&) = delete;
        HRESULT hr;
    };

    bool has_encoders(bool& video, bool& sound, std::string& why);    // gc_win_encoders.cpp
    bool can_hear(std::string& why);    // gc_win_sound.cpp
}
