// GMGameplayClips on Linux: the game's own sound, what the system can do, showing a file, names of threads.
// GameMaker's games play through PulseAudio (or PipeWire in its place) with pa_stream_write: the extension puts itself in between and
// copies what the game writes. No other program's sound, no microphone.
#include "core/gc_tap.h"
#include "gl/gc_elf.h"

#include <cstring>
#include <dlfcn.h>
#include <pthread.h>
#include <spawn.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

extern char** environ;

namespace gmgc
{
    bool linux_encoders(Support& s);    // gc_linux_encoders.cpp

    namespace
    {
        struct Spec { int format; std::uint32_t rate; std::uint8_t channels; };    // pa_sample_spec
        using Write = int (*)(void*, const void*, std::size_t, void (*)(void*), std::int64_t, int);
        using GetSpec = const Spec* (*)(void*);
        Write g_write = nullptr;
        GetSpec g_spec = nullptr;

        int write(void* stream, const void* data, std::size_t size, void (*free_it)(void*), std::int64_t offset, int seek)
        {
            if (tap::is_on() && data)
                if (const Spec* s = g_spec(stream))
                {
                    const std::int64_t now = now_us();
                    if (s->format == 3) tap::push(data, static_cast<int>(size / 2 / s->channels), s->channels, static_cast<int>(s->rate), tap::Kind::S16, now);    // PA_SAMPLE_S16LE
                    else if (s->format == 5) tap::push(data, static_cast<int>(size / 4 / s->channels), s->channels, static_cast<int>(s->rate), tap::Kind::F32, now);    // PA_SAMPLE_FLOAT32LE
                }
            return g_write(stream, data, size, free_it, offset, seek);
        }

        __attribute__((constructor)) void hook()
        {
            void* lib = dlopen("libpulse.so.0", RTLD_LAZY);
            if (!lib) return;
            g_write = reinterpret_cast<Write>(dlsym(lib, "pa_stream_write"));
            g_spec = reinterpret_cast<GetSpec>(dlsym(lib, "pa_stream_get_sample_spec"));
            if (g_write && g_spec && replace_function(nullptr, "pa_stream_write", reinterpret_cast<void*>(&write), nullptr)) tap::ready();
        }
    }

    std::unique_ptr<SoundSource> platform::sound_source() { return tap::source(); }

    Support platform::support()
    {
        Support s;
        (void)linux_encoders(s);
        s.sound = s.sound_codec_ok && tap::is_ready();
        if (!s.sound) s.sound_reason = s.sound_codec_ok ? "the game doesn't play its sound through PulseAudio" : "GStreamer has no AAC or Opus encoder here";
        return s;
    }

    void platform::share(const std::string& path, const std::string&, Callback done)
    {
        // Linux desktops have no share menu: the folder is opened
        std::thread([path, done] {
            const std::size_t at = path.find_last_of('/');
            std::string folder = at == std::string::npos ? "." : path.substr(0, at + 1), tool = "xdg-open";
            char* args[] = {tool.data(), folder.data(), nullptr};
            pid_t pid = 0;
            int status = 1;
            const bool ok = posix_spawnp(&pid, "xdg-open", nullptr, nullptr, args, environ) == 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
            Event e;
            e.type = ok ? Shared : Failed;
            e.error = ok ? Ok : NotSupported;
            e.message = ok ? "folder" : "the folder can't be opened (xdg-open)";
            if (done) done(e);
        }).detach();
    }

    void platform::name_thread(const char* name)
    {
        pthread_setname_np(pthread_self(), name);
        (void)setpriority(PRIO_PROCESS, static_cast<id_t>(syscall(SYS_gettid)), 5);    // only this thread: below the game's
    }
}
