// GMGameplayClips on Android and Linux: the game's picture, from OpenGL. The packed picture is read into buffers of the graphics card
// (pixel pack buffers) and fetched some frames later, when it is there: the game never waits for it.
// The functions are looked up while the game runs, so nothing has to be linked.
#include "core/gc_types.h"

#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>

namespace gmgc
{
    namespace
    {
        using Enum = unsigned int;
        using Int = int;
        using Uint = unsigned int;
        using Sync = void*;
        constexpr Enum kReadFbo = 0x8CA8, kDrawFbo = 0x8CA9, kReadFboBound = 0x8CAA, kDrawFboBound = 0x8CA6, kViewport = 0x0BA2, kSamples = 0x80A9, kScissor = 0x0C11,
                       kPack = 0x88EB, kPackBound = 0x88ED, kPackAlign = 0x0D05, kPackRow = 0x0D02, kRgba = 0x1908, kByte = 0x1401, kStreamRead = 0x88E1, kMapRead = 1, kColour = 0x4000,
                       kNearest = 0x2600, kLinear = 0x2601, kGpuDone = 0x9117, kTimeout = 0x911B, kVersion = 0x1F02, kFlushBit = 1;

        struct Gl
        {
            void (*GetIntegerv)(Enum, Int*) = nullptr;
            const unsigned char* (*GetString)(Enum) = nullptr;
            void (*ReadPixels)(Int, Int, Int, Int, Enum, Enum, void*) = nullptr;
            void (*PixelStorei)(Enum, Int) = nullptr;
            unsigned char (*IsEnabled)(Enum) = nullptr;
            void (*Enable)(Enum) = nullptr;
            void (*Disable)(Enum) = nullptr;
            void (*GenBuffers)(Int, Uint*) = nullptr;
            void (*DeleteBuffers)(Int, const Uint*) = nullptr;
            void (*BindBuffer)(Enum, Uint) = nullptr;
            void (*BufferData)(Enum, std::ptrdiff_t, const void*, Enum) = nullptr;
            void* (*MapBufferRange)(Enum, std::ptrdiff_t, std::ptrdiff_t, Uint) = nullptr;
            unsigned char (*UnmapBuffer)(Enum) = nullptr;
            void (*BindFramebuffer)(Enum, Uint) = nullptr;
            void (*BlitFramebuffer)(Int, Int, Int, Int, Int, Int, Int, Int, Uint, Enum) = nullptr;
            Sync (*FenceSync)(Enum, Uint) = nullptr;
            Enum (*ClientWaitSync)(Sync, Uint, std::uint64_t) = nullptr;
            void (*DeleteSync)(Sync) = nullptr;
            bool ok = false, buffers = false;

            void load()
            {
                if (GetString) return;
#ifdef __ANDROID__
                void* lib = dlopen("libGLESv3.so", RTLD_NOW);
                auto find = [lib](const char* n) { return lib ? dlsym(lib, n) : nullptr; };
#else
                void* lib = dlopen("libGL.so.1", RTLD_NOW);
                using Get = void* (*)(const unsigned char*);
                const auto get = lib ? reinterpret_cast<Get>(dlsym(lib, "glXGetProcAddressARB")) : nullptr;
                auto find = [lib, get](const char* n) -> void* {
                    void* p = lib ? dlsym(lib, n) : nullptr;
                    return p || !get ? p : get(reinterpret_cast<const unsigned char*>(n));
                };
#endif
                bool all = true;
                auto want = [&](auto& f, const char* n) { f = reinterpret_cast<std::decay_t<decltype(f)>>(find(n)); all = all && f; };
                want(GetIntegerv, "glGetIntegerv");
                want(GetString, "glGetString");
                want(ReadPixels, "glReadPixels");
                want(PixelStorei, "glPixelStorei");
                want(IsEnabled, "glIsEnabled");
                want(Enable, "glEnable");
                want(Disable, "glDisable");
                want(BindFramebuffer, "glBindFramebuffer");
                want(BlitFramebuffer, "glBlitFramebuffer");
                ok = all;
                want(GenBuffers, "glGenBuffers");
                want(DeleteBuffers, "glDeleteBuffers");
                want(BindBuffer, "glBindBuffer");
                want(BufferData, "glBufferData");
                want(MapBufferRange, "glMapBufferRange");
                want(UnmapBuffer, "glUnmapBuffer");
                want(FenceSync, "glFenceSync");
                want(ClientWaitSync, "glClientWaitSync");
                want(DeleteSync, "glDeleteSync");
                buffers = all;
            }
        };
        Gl gl;

        // 3.0 of either kind has everything that is used here
        bool ready(std::string& why)
        {
            gl.load();
            const char* v = gl.ok ? reinterpret_cast<const char*>(gl.GetString(kVersion)) : nullptr;
            if (!v) { why = "there is no OpenGL context: call gameplay_clip_capture in a Draw event"; return false; }
            while (*v && (*v < '0' || *v > '9')) ++v;    // "OpenGL ES 3.2 ..."
            if (*v < '3') { why = std::string("recording needs OpenGL (ES) 3, this is ") + v; return false; }
            return true;
        }

        class GlGrabber final : public Grabber
        {
        public:
            ~GlGrabber() override
            {
                std::string no;
                if (!ready(no)) return;
                for (Slot& s : slots_)
                {
                    if (s.state == Waiting) gl.DeleteSync(s.fence);
                    if (s.buffer) gl.DeleteBuffers(1, &s.buffer);    // also unmaps it
                }
            }
            bool packed() const override { return true; }
            double memory() const override
            {
                double n = 0;
                for (const Slot& s : slots_) n += static_cast<double>(s.size);
                return n;
            }

            bool submit(int width, int height, std::int64_t pts, std::string& why) override
            {
                if (!ready(why)) return false;
                poll(false);
                Slot* s = nullptr;
                for (Slot& i : slots_)
                    if (i.state == Free) { s = &i; break; }
                if (!s) return false;    // the encoder is behind
                Int bound = 0, align = 4, row = 0;
                gl.GetIntegerv(kPackBound, &bound);
                gl.GetIntegerv(kPackAlign, &align);
                gl.GetIntegerv(kPackRow, &row);
                const std::ptrdiff_t size = static_cast<std::ptrdiff_t>(width) * height * 3 / 2;
                if (!s->buffer) gl.GenBuffers(1, &s->buffer);
                gl.BindBuffer(kPack, s->buffer);
                if (s->size != size) { gl.BufferData(kPack, size, nullptr, kStreamRead); s->size = size; }
                gl.PixelStorei(kPackAlign, 4);
                gl.PixelStorei(kPackRow, 0);
                gl.ReadPixels(0, 0, width / 4, height * 3 / 2, kRgba, kByte, nullptr);    // row 0 of a surface is its top
                s->fence = gl.FenceSync(kGpuDone, 0);
                gl.PixelStorei(kPackAlign, align);
                gl.PixelStorei(kPackRow, row);
                gl.BindBuffer(kPack, static_cast<Uint>(bound));
                s->state = Waiting;
                s->pts = pts;
                s->stride = width;
                s->order = ++order_;
                return true;
            }

            void poll(bool all) override
            {
                bool any = false;
                for (const Slot& s : slots_) any = any || s.state != Free;
                std::string no;
                if (!any || !ready(no)) return;
                Int bound = 0;
                gl.GetIntegerv(kPackBound, &bound);
                for (Slot& s : slots_)
                    if (s.state == Mapped && s.back->load())
                    {
                        gl.BindBuffer(kPack, s.buffer);
                        (void)gl.UnmapBuffer(kPack);
                        s.state = Free;
                    }
                for (;;)
                {
                    Slot* s = nullptr;    // the oldest: pictures go out in order
                    for (Slot& i : slots_)
                        if (i.state == Waiting && (!s || i.order < s->order)) s = &i;
                    if (!s || (gl.ClientWaitSync(s->fence, all ? kFlushBit : 0, all ? 1000000000ull : 0) == kTimeout && !all)) break;
                    gl.DeleteSync(s->fence);
                    gl.BindBuffer(kPack, s->buffer);
                    const void* p = gl.MapBufferRange(kPack, 0, s->size, kMapRead);
                    if (!p) { s->state = Free; continue; }
                    s->state = Mapped;
                    s->back = std::make_shared<std::atomic<bool>>(false);
                    Frame f;
                    f.pts = s->pts;
                    f.nv12 = static_cast<const std::uint8_t*>(p);
                    f.stride = s->stride;
                    const auto back = s->back;
                    f.hold = std::shared_ptr<void>(const_cast<void*>(p), [back](void*) { back->store(true); });
                    sink(std::move(f));
                }
                gl.BindBuffer(kPack, static_cast<Uint>(bound));
            }

        private:
            enum State { Free, Waiting, Mapped };
            struct Slot
            {
                Uint buffer = 0;
                std::ptrdiff_t size = 0;
                Sync fence = nullptr;
                State state = Free;
                std::int64_t pts = 0, order = 0;
                int stride = 0;
                std::shared_ptr<std::atomic<bool>> back;
            };
            std::array<Slot, 6> slots_;
            std::int64_t order_ = 0;
        };

        Uint g_screen = 0;
        Int g_view[4] = {};

        // Not glGetIntegerv(GL_VIEWPORT): GameMaker sets the viewport with its next draw, so until then it is an older one
        void screen_size(int width, int height)
        {
            g_view[0] = g_view[1] = 0;
            g_view[2] = width;
            g_view[3] = height;
#ifdef __ANDROID__
            // the window's own buffer can have another size than the window
            using Current = void* (*)();
            using Surface = void* (*)(Int);
            using Query = unsigned (*)(void*, void*, Int, Int*);
            static void* const lib = dlopen("libEGL.so", RTLD_NOW);
            static const auto display = lib ? reinterpret_cast<Current>(dlsym(lib, "eglGetCurrentDisplay")) : nullptr;
            static const auto surface = lib ? reinterpret_cast<Surface>(dlsym(lib, "eglGetCurrentSurface")) : nullptr;
            static const auto query = lib ? reinterpret_cast<Query>(dlsym(lib, "eglQuerySurface")) : nullptr;
            void* const d = g_screen == 0 && display ? display() : nullptr;
            void* const s = d && surface ? surface(0x3059) : nullptr;    // EGL_DRAW
            Int w = 0, h = 0;
            if (s && query && query(d, s, 0x3057, &w) && query(d, s, 0x3056, &h) && w > 0 && h > 0) { g_view[2] = w; g_view[3] = h; }
#endif
        }
    }

    std::int32_t platform::set_graphics(void*, void*) { return Ok; }
    bool platform::target_swapped() { return false; }

    std::int32_t platform::copy_screen(int step, int width, int height, std::string& why)
    {
        if (!ready(why)) return GraphicsFailed;
        Int into = 0, from = 0, samples = 0;
        gl.GetIntegerv(kDrawFboBound, &into);
        if (step == 0)    // the window is the target now: which one it is, and where the picture lies in it
        {
            g_screen = static_cast<Uint>(into);
            screen_size(width, height);
            return 1;
        }
        gl.GetIntegerv(kReadFboBound, &from);
        const bool cut = gl.IsEnabled(kScissor) != 0;
        if (cut) gl.Disable(kScissor);
        gl.BindFramebuffer(kReadFbo, g_screen);
        gl.BindFramebuffer(kDrawFbo, static_cast<Uint>(into));
        gl.GetIntegerv(kSamples, &samples);
        const Int x = g_view[0], y = g_view[1], w = g_view[2], h = g_view[3];
        // row 0 of the window is its bottom, row 0 of a surface its top. An antialiased window can only be copied as it is: the shader turns it
        Int sharp = 0;
        gl.BindFramebuffer(kDrawFbo, g_screen);
        gl.GetIntegerv(kSamples, &sharp);
        gl.BindFramebuffer(kDrawFbo, static_cast<Uint>(into));
        const bool plain = sharp <= 1;
        if (plain) gl.BlitFramebuffer(x, y + h, x + w, y, 0, 0, width, height, kColour, w == width && h == height ? kNearest : kLinear);
        else gl.BlitFramebuffer(x, y, x + w, y + h, x, y, x + w, y + h, kColour, kNearest);
        gl.BindFramebuffer(kReadFbo, static_cast<Uint>(from));
        if (cut) gl.Enable(kScissor);
        (void)samples;
        return plain ? 1 : 2;
    }

    std::unique_ptr<Grabber> platform::grabber()
    {
        std::string no;
        (void)ready(no);
        return std::make_unique<GlGrabber>();
    }
}
