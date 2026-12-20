// GMGameplayClips on Android: the game's own sound, the share menu, names of threads.
// GameMaker mixes its sound in libyoyo.so (aluMixData) and gives it to the phone. The extension puts itself in between in the library's table
// of functions and copies what was mixed. No permission, no microphone, no other app's sound.
#include "core/gc_tap.h"
#include "gl/gc_elf.h"

#include <jni.h>
#include <mutex>
#include <dlfcn.h>
#include <pthread.h>
#include <sys/resource.h>
#include <unistd.h>

namespace
{
    JavaVM* g_vm = nullptr;
    jclass g_class = nullptr;
    std::mutex g_lock;
    gmgc::Callback g_done;

    using Mix = void (*)(void* device, void* buffer, int frames, bool more);
    using Of = int (*)(int);
    Mix g_mix = nullptr;
    Of g_channels = nullptr, g_bytes = nullptr;

    void mix(void* device, void* buffer, int frames, bool more)
    {
        const std::int64_t now = gmgc::now_us();
        g_mix(device, buffer, frames, more);
        if (!gmgc::tap::is_on() || !device || !buffer) return;
        // the device: a table of functions, two flags, the format, the rate
        const int* d = reinterpret_cast<const int*>(static_cast<const char*>(device) + sizeof(void*) + 4);
        const int channels = g_channels(d[0]), bytes = g_bytes(d[0]), rate = d[1];
        if (channels < 1 || channels > 8 || rate < 8000 || rate > 192000) return;
        if (bytes == 2) gmgc::tap::push(buffer, frames, channels, rate, gmgc::tap::Kind::S16, now);
        else if (bytes == 4) gmgc::tap::push(buffer, frames, channels, rate, gmgc::tap::Kind::F32, now);
    }

    void hook()
    {
        static std::once_flag once;
        std::call_once(once, [] {
            void* lib = dlopen("libyoyo.so", RTLD_NOW | RTLD_NOLOAD);
            if (!lib) return;
            g_channels = reinterpret_cast<Of>(dlsym(lib, "_Z18channelsFromFormati"));
            g_bytes = reinterpret_cast<Of>(dlsym(lib, "_Z15bytesFromFormati"));
            g_mix = reinterpret_cast<Mix>(dlsym(lib, "_Z10aluMixDataP16ALCdevice_structPvib"));
            if (g_channels && g_bytes && g_mix && gmgc::replace_function("libyoyo.so", "_Z10aluMixDataP16ALCdevice_structPvib", reinterpret_cast<void*>(&mix), nullptr)) gmgc::tap::ready();
        });
    }
}

extern "C" JNIEXPORT void JNICALL Java_com_gamemaker_gameplayclips_GMGameplayClipsShare_attach(JNIEnv* env, jclass me)
{
    if (g_class) return;
    (void)env->GetJavaVM(&g_vm);
    g_class = static_cast<jclass>(env->NewGlobalRef(me));
}

extern "C" JNIEXPORT void JNICALL Java_com_gamemaker_gameplayclips_GMGameplayClipsShare_done(JNIEnv* env, jclass, jint error, jstring message)
{
    gmgc::Callback done;
    {
        const std::lock_guard<std::mutex> l(g_lock);
        done = std::move(g_done);
        g_done = nullptr;
    }
    if (!done) return;
    gmgc::Event e;
    e.type = error == gmgc::Ok ? gmgc::Shared : gmgc::Failed;
    e.error = error;
    if (const char* s = message ? env->GetStringUTFChars(message, nullptr) : nullptr) { e.message = s; env->ReleaseStringUTFChars(message, s); }
    done(e);
}

namespace gmgc
{
    std::unique_ptr<SoundSource> platform::sound_source() { hook(); return tap::source(); }

    Support platform::support()
    {
        hook();
        Support s;
        s.video = s.sound_codec_ok = s.share_menu = true;
        s.video_codec = VideoCodec::H264;
        s.sound_codec = SoundCodec::Aac;
        s.sound = tap::is_ready();
        if (!s.sound) s.sound_reason = "the game's sound can't be reached in this version of GameMaker";
        return s;
    }

    void platform::share(const std::string& path, const std::string& text, Callback done)
    {
        auto fail = [&done](Err error, const char* why) { Event e; e.type = Failed; e.error = error; e.message = why; if (done) done(e); };
        JNIEnv* env = nullptr;
        if (!g_vm || !g_class || g_vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) { fail(NotSupported, "the share menu is not ready"); return; }
        {
            const std::lock_guard<std::mutex> l(g_lock);
            if (!g_done) { g_done = done; done = nullptr; }
        }
        if (done) { fail(Busy, "the share menu is already open"); return; }
        const jmethodID m = env->GetStaticMethodID(g_class, "share", "([B[B)V");
        auto bytes = [env](const std::string& s) {    // not a Java string: those can't hold every UTF-8 letter
            const jbyteArray a = env->NewByteArray(static_cast<jsize>(s.size()));
            if (a) env->SetByteArrayRegion(a, 0, static_cast<jsize>(s.size()), reinterpret_cast<const jbyte*>(s.data()));
            return a;
        };
        const jbyteArray p = bytes(path), t = bytes(text);
        if (m) env->CallStaticVoidMethod(g_class, m, p, t);
        if (env->ExceptionCheck()) env->ExceptionClear();
        env->DeleteLocalRef(p);
        env->DeleteLocalRef(t);
    }

    void platform::name_thread(const char* name)
    {
        pthread_setname_np(pthread_self(), name);
        (void)setpriority(PRIO_PROCESS, static_cast<id_t>(gettid()), 5);    // only this thread: below the game's
    }
}
