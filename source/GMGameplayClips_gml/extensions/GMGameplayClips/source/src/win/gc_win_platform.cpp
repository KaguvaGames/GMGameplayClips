// GMGameplayClips on Windows: what the system can do, showing a file, names of threads
#include "win/gc_win.h"

#include <cstdio>
#include <shellapi.h>
#include <shlobj.h>
#include <thread>

namespace gmgc
{
    namespace win
    {
        std::string failed(const char* what, HRESULT hr)
        {
            char s[200];
            std::snprintf(s, sizeof s, "%s failed (0x%08lX)", what, static_cast<unsigned long>(hr));
            return s;
        }
        std::wstring wide(const std::string& s)
        {
            const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
            std::wstring w(static_cast<std::size_t>(n), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
            return w;
        }
        std::string utf8(const wchar_t* w)
        {
            const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
            std::string s(static_cast<std::size_t>(n > 0 ? n : 1), '\0');
            WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
            s.pop_back();
            return s;
        }
    }

    Support platform::support()
    {
        Support s;
        // on a thread of its own: the game's thread keeps the COM mode it has
        std::thread([&s] {
            const win::Com com;
            bool video = false, sound = false;
            (void)win::has_encoders(video, sound, s.reason);
            s.video = video;
            s.sound_codec_ok = sound;
        }).join();
        if (s.video) { s.video_codec = VideoCodec::H264; s.reason.clear(); }
        if (s.sound_codec_ok) s.sound_codec = SoundCodec::Aac;
        s.sound = s.sound_codec_ok && win::can_hear(s.sound_reason);
        if (!s.sound_codec_ok) s.sound_reason = "this Windows has no AAC encoder (the N editions need Microsoft's Media Feature Pack)";
        return s;
    }

    void platform::share(const std::string& path, const std::string&, Callback done)
    {
        // Windows' share menu needs a packaged app or a window of its own: the file is shown in its folder, ready to drag into anything
        std::thread([path, done] {
            const win::Com com;
            std::wstring w = win::wide(path);
            for (wchar_t& c : w) if (c == L'/') c = L'\\';
            Event e;
            PIDLIST_ABSOLUTE id = nullptr;
            HRESULT hr = SHParseDisplayName(w.c_str(), nullptr, &id, 0, nullptr);
            if (SUCCEEDED(hr)) hr = SHOpenFolderAndSelectItems(id, 0, nullptr, 0);
            if (id) CoTaskMemFree(id);
            e.type = SUCCEEDED(hr) ? Shared : Failed;
            e.error = SUCCEEDED(hr) ? Ok : NotSupported;
            e.message = SUCCEEDED(hr) ? "folder" : win::failed("showing the file", hr);
            if (done) done(e);
        }).detach();
    }

    void platform::name_thread(const char* name)
    {
        using Set = HRESULT(WINAPI*)(HANDLE, PCWSTR);
        if (const auto set = reinterpret_cast<Set>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetThreadDescription")))) (void)set(GetCurrentThread(), win::wide(name).c_str());
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    }
}
