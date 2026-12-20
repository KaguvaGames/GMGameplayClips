// Tests the GMGameplayClips library without GameMaker, on Windows and Linux: draws the self-test's picture, plays its beeps and calls
// the functions as the GML wrappers do. The videos go to the folder in the first argument; tools/check_clips.py looks into them.
//   Linux:   c++ -std=c++20 -O2 library_test.cpp -o library_test -lX11 -lGL -lpulse -ldl -lpthread      library_test <folder> <library>
//   iPhone simulator: run_ios_sim.sh compiles it as Objective-C++ together with the static library
//   Windows: cl /std:c++20 /O2 /EHsc library_test.cpp                                                  library_test.exe <folder> <library>
// The picture's way to the encoder's format (the shader of gameplay_clip_capture) is done here by the processor: this program tests, it measures nothing.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <audioclient.h>
#include <d3d11.h>
#include <dbghelp.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>
#pragma comment(lib, "d3d11")
#pragma comment(lib, "dbghelp")
#pragma comment(lib, "dxgi")
#pragma comment(lib, "ole32")
#pragma comment(lib, "user32")
using Microsoft::WRL::ComPtr;
#elif defined(__APPLE__)
#define GLES_SILENCE_DEPRECATION
#import <AVFoundation/AVFoundation.h>
#import <AudioToolbox/AudioToolbox.h>
#import <OpenGLES/EAGL.h>
#import <OpenGLES/ES2/gl.h>
#import <UIKit/UIKit.h>
#include <dlfcn.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
#include <GL/glx.h>
#include <dlfcn.h>
#include <pulse/pulseaudio.h>
#endif

using Bytes = std::vector<std::uint8_t>;
static FILE* logFile = nullptr;
static int good = 0, bad = 0;
template <class... A> static void say(const char* f, A... a)
{
    for (FILE* o : {stdout, logFile}) { std::fprintf(o, "GMGameplayClips "); if constexpr (sizeof...(a)) std::fprintf(o, f, a...); else std::fputs(f, o); std::fprintf(o, "\n"); std::fflush(o); }
}
static bool check(const std::string& name, bool ok, const std::string& detail = "")
{
    ok ? good++ : bad++;
    say("%s %s%s%s", ok ? "PASS" : "FAIL", name.c_str(), ok || detail.empty() ? "" : ": ", ok ? "" : detail.c_str());
    return ok;
}
static double ms()
{
    static const auto t0 = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

// ---- the library's functions
static void* lib;
static void* sym(const char* n)
{
    const std::string s = std::string("__EXT_NATIVE__") + n;
#ifdef _WIN32
    void* p = reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(lib), s.c_str()));
#else
    void* p = dlsym(lib, s.c_str());
#endif
    if (!p) { say("no function %s", n); std::exit(3); }
    return p;
}
static double call(const char* n) { return reinterpret_cast<double (*)()>(sym(n))(); }
static double call(const char* n, double a) { return reinterpret_cast<double (*)(double)>(sym(n))(a); }
static double call(const char* n, double a, double b) { return reinterpret_cast<double (*)(double, double)>(sym(n))(a, b); }
static double call(const char* n, double a, double b, double c) { return reinterpret_cast<double (*)(double, double, double)>(sym(n))(a, b, c); }
static double call(const char* n, char* a, double b) { return reinterpret_cast<double (*)(char*, double)>(sym(n))(a, b); }
static double call(const char* n, const std::string& a) { return reinterpret_cast<double (*)(const char*)>(sym(n))(a.c_str()); }
static std::string text(const char* n) { return reinterpret_cast<const char* (*)()>(sym(n))(); }

struct Event { int type, error; std::string message, path; double progress, seconds, bytes; int frames, width, height; };
using Callback = std::function<void(const Event&)>;
static std::map<std::uint64_t, Callback> callbacks;
struct Out
{
    Bytes b;
    template <class T> Out& put(T v) { const auto* p = reinterpret_cast<const std::uint8_t*>(&v); b.insert(b.end(), p, p + sizeof v); return *this; }
    Out& str(const std::string& s) { put<std::uint32_t>(static_cast<std::uint32_t>(s.size())); b.insert(b.end(), s.begin(), s.end()); return put<std::uint8_t>(0); }
    Out& fn(Callback c) { static std::uint64_t next = 1; callbacks[next] = std::move(c); put<std::uint8_t>(1); return put(next++); }
    double send(const char* n) { return call(n, reinterpret_cast<char*>(b.data()), static_cast<double>(b.size())); }
};
struct In
{
    const std::uint8_t* p;
    template <class T> T get() { T v; std::memcpy(&v, p, sizeof v); p += sizeof v; return v; }
    std::string str() { const auto n = get<std::uint32_t>(); std::string s(reinterpret_cast<const char*>(p), n); p += n + 1; return s; }
};
static void events()
{
    static std::vector<char> b(65536);
    while (call("GMGameplayClips_invocation_handler", b.data(), static_cast<double>(b.size())) > 0) {
        In r{reinterpret_cast<std::uint8_t*>(b.data())};
        r.p++;    // an array of packets
        for (int n = r.get<std::uint16_t>(); n > 0; n--) {
        const auto h = r.get<std::uint64_t>();
        if (r.get<std::uint8_t>() == 2) { callbacks.erase(h); continue; }
        r.p += 1 + 2 + 1 + 4;    // array, one entry, a struct, which one
        Event e;
        e.type = r.get<std::int32_t>(); e.error = r.get<std::int32_t>(); e.message = r.str(); e.path = r.str();
        e.progress = r.get<double>(); e.seconds = r.get<double>(); e.bytes = r.get<double>(); e.frames = r.get<std::int32_t>(); e.width = r.get<std::int32_t>(); e.height = r.get<std::int32_t>();
        if (const auto c = callbacks.find(h); c != callbacks.end()) { const Callback f = c->second; f(e); }
        }
    }
}
struct Options { int width = 0, height = 0, fps = 30; double buffer = 15; int megabytes = 64, quality = 1, sound = 1, encoder = 0; };
static double start(const Options& o, Callback cb)
{
    Out b;
    b.put<std::uint8_t>(1);
    const auto i = [&](int v) { b.put<std::uint8_t>(1).put<std::int32_t>(v); };
    i(o.width); i(o.height); i(o.fps); b.put<std::uint8_t>(1).put(o.buffer); i(o.megabytes); i(o.quality); b.put<std::uint8_t>(0); i(o.sound); i(o.encoder);
    return b.fn(std::move(cb)).send("gameplay_clip_start");
}

// ---- the picture
struct Picture { int w = 0, h = 0; Bytes px; };
static void scene(Picture& p, int w, int h, int t, bool flash)
{
    p.w = w; p.h = h; p.px.resize(static_cast<std::size_t>(w) * h * 4);
    const auto fill = [&](double x1, double y1, double x2, double y2, int r, int g, int b) {
        const std::uint8_t c[4] = {static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g), static_cast<std::uint8_t>(b), 255};
        for (int y = static_cast<int>(std::lround(y1)); y < std::lround(y2); y++)
            for (int x = static_cast<int>(std::lround(x1)); x < std::lround(x2); x++) std::memcpy(&p.px[(static_cast<std::size_t>(y) * w + x) * 4], c, 4);
    };
    fill(0, 0, w / 2., h / 2., 200, 40, 40); fill(w / 2., 0, w, h / 2., 40, 180, 60); fill(0, h / 2., w / 2., h, 40, 70, 200); fill(w / 2., h / 2., w, h, 220, 210, 60);
    for (int i = 0; i < 26; i++) { const int v = i == 0 || (i > 1 && (t >> (25 - i) & 1)) ? 255 : 0; fill(i * w / 26., h * .44, (i + 1) * w / 26., h * .56, v, v, v); }
    fill(w * .42, h * .08, w * .58, h * .3, flash * 255, flash * 255, flash * 255);
}
// What the shader shd_clips_pack does
static Picture pack(const Picture& s, int w, int h, bool upside_down, bool blue_first)
{
    Picture o;
    o.w = w / 4; o.h = h * 3 / 2; o.px.resize(static_cast<std::size_t>(w) * o.h);
    const double shape = double(s.w) * h / (double(s.h) * w), fx = shape < .98 ? 1 / shape : 1, fy = shape > 1.02 ? shape : 1;
    const auto at = [&](double x, double y, double* c) {
        const double u = (x / w - .5) * fx + .5, v0 = (y / h - .5) * fy + .5, v = upside_down ? 1 - v0 : v0;
        c[0] = c[1] = c[2] = 0;
        if (u < 0 || v < 0 || u >= 1 || v >= 1) return;
        const std::uint8_t* p = &s.px[(static_cast<std::size_t>(v * s.h) * s.w + static_cast<std::size_t>(u * s.w)) * 4];
        c[0] = p[0]; c[1] = p[1]; c[2] = p[2];
    };
    double c[3];
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) { at(x + .5, y + .5, c); o.px[static_cast<std::size_t>(y) * w + x] = static_cast<std::uint8_t>(16.5 + (c[0] * .2126 + c[1] * .7152 + c[2] * .0722) * 219 / 255); }
    for (int y = 0; y < h / 2; y++)
        for (int x = 0; x < w / 2; x++) {
            at(x * 2 + 1, y * 2 + 1, c);
            const double l = c[0] * .2126 + c[1] * .7152 + c[2] * .0722;
            std::uint8_t* d = &o.px[static_cast<std::size_t>(h + y) * w + x * 2];
            d[0] = static_cast<std::uint8_t>(128.5 + (c[2] - l) / 1.8556 * 224 / 255); d[1] = static_cast<std::uint8_t>(128.5 + (c[0] - l) / 1.5748 * 224 / 255);
        }
    if (blue_first) for (std::size_t i = 0; i < o.px.size(); i += 4) std::swap(o.px[i], o.px[i + 2]);
    return o;
}

// ---- graphics: draw a picture in the window, use a picture as the target, read the target
#ifdef _WIN32
static ComPtr<ID3D11Device> dev;
static ComPtr<ID3D11DeviceContext> ctx;
static ComPtr<IDXGISwapChain> chain;
static std::string graphics_open(int w, int h)
{
    WNDCLASSA c{};
    c.lpfnWndProc = DefWindowProcA; c.hInstance = GetModuleHandle(nullptr); c.lpszClassName = "gmgameplayclips";
    RegisterClassA(&c);
    HWND win = CreateWindowA(c.lpszClassName, "GMGameplayClips library test", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, w, h, nullptr, nullptr, c.hInstance, nullptr);
    DXGI_SWAP_CHAIN_DESC d{};
    d.BufferCount = 2; d.BufferDesc.Width = w; d.BufferDesc.Height = h; d.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.OutputWindow = win; d.SampleDesc.Count = 1; d.Windowed = TRUE; d.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &d, &chain, &dev, nullptr, &ctx))) return "";
    ComPtr<IDXGIDevice> x; ComPtr<IDXGIAdapter> a; DXGI_ADAPTER_DESC ad{};
    dev.As(&x); x->GetAdapter(&a); a->GetDesc(&ad);
    call("gameplay_clip_core_set_graphics", static_cast<double>(reinterpret_cast<std::uintptr_t>(dev.Get())), static_cast<double>(reinterpret_cast<std::uintptr_t>(ctx.Get())));
    std::string n;
    for (const wchar_t* p = ad.Description; *p; p++) n += static_cast<char>(*p);
    return n;
}
static void as_target(const Picture& p)
{
    static ComPtr<ID3D11RenderTargetView> v;
    ComPtr<ID3D11Texture2D> t;
    D3D11_TEXTURE2D_DESC d{};
    d.Width = p.w; d.Height = p.h; d.MipLevels = d.ArraySize = d.SampleDesc.Count = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA s{p.px.data(), static_cast<UINT>(p.w * 4), 0};
    dev->CreateTexture2D(&d, &s, &t);
    dev->CreateRenderTargetView(t.Get(), nullptr, &v);
    ctx->OMSetRenderTargets(1, v.GetAddressOf(), nullptr);
}
static void draw_window(const Picture& p)
{
    static ComPtr<ID3D11RenderTargetView> v;
    ComPtr<ID3D11Texture2D> t;
    chain->GetBuffer(0, IID_PPV_ARGS(&t));
    ctx->UpdateSubresource(t.Get(), 0, nullptr, p.px.data(), p.w * 4, 0);
    dev->CreateRenderTargetView(t.Get(), nullptr, &v);
    ctx->OMSetRenderTargets(1, v.GetAddressOf(), nullptr);
}
static Picture read_target(int w, int h)
{
    ComPtr<ID3D11RenderTargetView> v; ComPtr<ID3D11Resource> r; ComPtr<ID3D11Texture2D> s;
    ctx->OMGetRenderTargets(1, &v, nullptr);
    v->GetResource(&r);
    D3D11_TEXTURE2D_DESC d{};
    d.Width = w; d.Height = h; d.MipLevels = d.ArraySize = d.SampleDesc.Count = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.Usage = D3D11_USAGE_STAGING; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    dev->CreateTexture2D(&d, nullptr, &s);
    ctx->CopyResource(s.Get(), r.Get());
    D3D11_MAPPED_SUBRESOURCE m{};
    ctx->Map(s.Get(), 0, D3D11_MAP_READ, 0, &m);
    Picture p{w, h, Bytes(static_cast<std::size_t>(w) * h * 4)};
    for (int y = 0; y < h; y++) std::memcpy(&p.px[static_cast<std::size_t>(y) * w * 4], static_cast<std::uint8_t*>(m.pData) + static_cast<std::size_t>(y) * m.RowPitch, static_cast<std::size_t>(w) * 4);
    ctx->Unmap(s.Get(), 0);
    return p;
}
static void present()
{
    MSG m;
    while (PeekMessage(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessage(&m);
    ID3D11RenderTargetView* none = nullptr;
    ctx->OMSetRenderTargets(1, &none, nullptr);
    chain->Present(1, 0);
}
#elif defined(__APPLE__)
static GLuint texture, frame_buffer;
static std::string graphics_open(int, int)
{
    EAGLContext* c = [[EAGLContext alloc] initWithAPI:kEAGLRenderingAPIOpenGLES2];
    if (!c || ![EAGLContext setCurrentContext:c]) return "";
    static EAGLContext* keep = c;
    (void)keep;
    glGenTextures(1, &texture);
    glGenFramebuffers(1, &frame_buffer);
    return reinterpret_cast<const char*>(glGetString(GL_RENDERER));
}
static void as_target(const Picture& p)
{
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, p.w, p.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, p.px.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, frame_buffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    glViewport(0, 0, p.w, p.h);
}
static void draw_window(const Picture& p)    // the first row of a window's picture is its bottom
{
    static Picture d;
    d = p;
    for (int y = 0; y < p.h; y++) std::memcpy(&d.px[static_cast<std::size_t>(p.h - 1 - y) * p.w * 4], &p.px[static_cast<std::size_t>(y) * p.w * 4], static_cast<std::size_t>(p.w) * 4);
    as_target(d);
}
static Picture read_target(int w, int h)
{
    Picture p{w, h, Bytes(static_cast<std::size_t>(w) * h * 4)};
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, p.px.data());
    return p;
}
static void present() { glBindFramebuffer(GL_FRAMEBUFFER, 0); }
#else
static Display* display;
static Window window;
static GLuint texture, frame_buffer;
static std::string graphics_open(int w, int h)
{
    display = XOpenDisplay(nullptr);
    if (!display) return "";
    int a[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_RED_SIZE, 8, GLX_GREEN_SIZE, 8, GLX_BLUE_SIZE, 8, None};
    XVisualInfo* v = glXChooseVisual(display, DefaultScreen(display), a);
    XSetWindowAttributes s{};
    s.colormap = XCreateColormap(display, DefaultRootWindow(display), v->visual, AllocNone);
    s.override_redirect = True;    // no window manager: the size stays
    window = XCreateWindow(display, DefaultRootWindow(display), 0, 0, w, h, 0, v->depth, InputOutput, v->visual, CWColormap | CWOverrideRedirect, &s);
    XMapRaised(display, window);
    XSync(display, False);
    glXMakeCurrent(display, window, glXCreateContext(display, v, nullptr, True));
    glGenTextures(1, &texture);
    glGenFramebuffers(1, &frame_buffer);
    call("gameplay_clip_core_set_graphics", 0., 0.);
    return reinterpret_cast<const char*>(glGetString(GL_RENDERER));
}
static void as_target(const Picture& p)
{
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, p.w, p.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, p.px.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, frame_buffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
}
static void draw_window(const Picture& p)
{
    as_target(p);    // a surface's first row is its top; the window's is its bottom
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBlitFramebuffer(0, 0, p.w, p.h, 0, p.h, p.w, 0, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
static Picture read_target(int w, int h)
{
    Picture p{w, h, Bytes(static_cast<std::size_t>(w) * h * 4)};
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, p.px.data());
    return p;
}
static void present()
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glXSwapBuffers(display, window);
    while (XPending(display)) { XEvent e; XNextEvent(display, &e); }
}
#endif

// ---- the sound: a beep of 1000 Hz for 0.1 s when beep is set
static std::atomic<bool> beep{false};
static int beep_left = 0;
static double beep_phase = 0;
static float beep_sample()
{
    if (!beep_left) return 0;
    beep_left--;
    beep_phase += 2 * 3.14159265358979 * 1000 / 48000;
    static const double loud = std::getenv("BEEP_VOLUME") ? std::atof(std::getenv("BEEP_VOLUME")) : .6;    // 0.15: quiet
    return static_cast<float>(std::sin(beep_phase) * loud);
}
static void beep_look() { if (beep.exchange(false)) { beep_left = 4800; beep_phase = 0; } }
#ifdef _WIN32
static void sound_open()
{
    std::thread([] {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        ComPtr<IMMDeviceEnumerator> en; ComPtr<IMMDevice> d; ComPtr<IAudioClient> c; ComPtr<IAudioRenderClient> r;
        CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&en));
        if (!en || FAILED(en->GetDefaultAudioEndpoint(eRender, eConsole, &d)) || FAILED(d->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &c))) { say("no loudspeaker: the videos stay silent"); return; }
        WAVEFORMATEX f{WAVE_FORMAT_IEEE_FLOAT, 2, 48000, 48000 * 8, 8, 32, 0};
        c->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM, 300000, 0, &f, nullptr);
        UINT32 size = 0, used = 0;
        if (FAILED(c->GetBufferSize(&size)) || FAILED(c->GetService(IID_PPV_ARGS(&r)))) { say("the loudspeaker does not open"); return; }
        c->Start();
        for (;; Sleep(3)) {
            if (FAILED(c->GetCurrentPadding(&used)) || used >= 1440) continue;
            const UINT32 n = std::min(size, 1440u) - used;
            BYTE* b = nullptr;
            if (FAILED(r->GetBuffer(n, &b))) continue;
            beep_look();
            auto* o = reinterpret_cast<float*>(b);
            for (UINT32 i = 0; i < n; i++) o[i * 2] = o[i * 2 + 1] = beep_sample();
            r->ReleaseBuffer(n, 0);
        }
    }).detach();
}
#elif defined(__APPLE__)
static OSStatus beeps(void*, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 frames, AudioBufferList* io)
{
    beep_look();
    auto* o = static_cast<std::int16_t*>(io->mBuffers[0].mData);
    for (UInt32 i = 0; i < frames; i++) o[i * 2] = o[i * 2 + 1] = static_cast<std::int16_t>(beep_sample() * 32767);
    return noErr;
}
static void sound_open()
{
    [[AVAudioSession sharedInstance] setCategory:AVAudioSessionCategoryAmbient error:nil];
    [[AVAudioSession sharedInstance] setActive:YES error:nil];
    const AudioComponentDescription d{kAudioUnitType_Output, kAudioUnitSubType_RemoteIO, kAudioUnitManufacturer_Apple, 0, 0};
    AudioUnit u = nullptr;
    const AudioStreamBasicDescription f{48000, kAudioFormatLinearPCM, kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked, 4, 1, 4, 2, 16, 0};
    const AURenderCallbackStruct c{beeps, nullptr};
    OSStatus r = AudioComponentInstanceNew(AudioComponentFindNext(nullptr, &d), &u);
    if (!r) r = AudioUnitSetProperty(u, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &f, sizeof f);
    if (!r) r = AudioUnitSetProperty(u, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &c, sizeof c);
    if (!r) r = AudioUnitInitialize(u);
    if (!r) r = AudioOutputUnitStart(u);
    if (r) say("the loudspeaker does not open: %d", static_cast<int>(r));
}
#else
static void sound_open()
{
    pa_threaded_mainloop* m = pa_threaded_mainloop_new();
    static pa_context* c = pa_context_new(pa_threaded_mainloop_get_api(m), "library_test");
    pa_context_set_state_callback(c, [](pa_context* x, void*) {
        if (pa_context_get_state(x) == PA_CONTEXT_FAILED) say("no sound server: the videos stay silent");
        if (pa_context_get_state(x) != PA_CONTEXT_READY) return;
        const pa_sample_spec f{PA_SAMPLE_S16LE, 48000, 2};
        pa_stream* s = pa_stream_new(x, "beeps", &f, nullptr);
        pa_stream_set_write_callback(s, [](pa_stream* t, std::size_t bytes, void*) {
            std::vector<std::int16_t> b(bytes / 2);
            beep_look();
            for (std::size_t i = 0; i + 1 < b.size(); i += 2) b[i] = b[i + 1] = static_cast<std::int16_t>(beep_sample() * 32767);
            pa_stream_write(t, b.data(), b.size() * 2, nullptr, 0, PA_SEEK_RELATIVE);
        }, nullptr);
        const pa_buffer_attr a{static_cast<std::uint32_t>(-1), 5760, static_cast<std::uint32_t>(-1), 1920, static_cast<std::uint32_t>(-1)};    // 30 ms
        pa_stream_connect_playback(s, nullptr, &a, PA_STREAM_ADJUST_LATENCY, nullptr, nullptr);
    }, nullptr);
    pa_context_connect(c, nullptr, PA_CONTEXT_NOFLAGS, nullptr);
    pa_threaded_mainloop_start(m);
}
#endif

// ---- the test
static int surface_w = 0, surface_h = 0;    // 0: the window
static std::string graphics_error, folder;
static std::map<std::string, int> finals;
static bool hears = true;
static void frame()
{
    static double next_beep = 0, flash_to = 0;
    static Picture p;
    const int t = static_cast<int>(ms());
    if (t >= next_beep) { beep = true; next_beep = t + 1000; flash_to = t + 100; }
    const bool window_too = !surface_w;
    const int w = window_too ? 1280 : surface_w, h = window_too ? 720 : surface_h;
    scene(p, w, h, t, t < flash_to);
    if (window_too) draw_window(p); else as_target(p);
    const int due = static_cast<int>(call("gameplay_clip_core_frame_due", w, h, window_too));
    double r = 0;
    if (due > 0) {
        bool down = false;
        if (window_too && due == 2) {
            r = call("gameplay_clip_core_copy_screen", 0, w, h);
            if (r > 0) { as_target(Picture{w, h, Bytes(static_cast<std::size_t>(w) * h * 4)}); r = call("gameplay_clip_core_copy_screen", 1, w, h); down = r == 2; }
        }
        if (r >= 0) {
            if (due == 2) {
                const int z = static_cast<int>(call("gameplay_clip_core_frame_size"));
                as_target(pack(window_too ? read_target(w, h) : p, z >> 16, z & 65535, down, call("gameplay_clip_core_frame_swapped") > 0));
            }
            r = call("gameplay_clip_core_frame_add", 0.);
        }
    }
    if (r < 0 && graphics_error.empty()) { graphics_error = text("gameplay_clip_last_error"); say("capture: %s", graphics_error.c_str()); }
    present();
    events();
}
static double frame_ms = 16, longest_ms = 16;    // on a busy or slow computer a video has no more pictures than were drawn
static void run(double seconds, const std::function<bool()>& until = [] { return false; })
{
    const double end = ms() + seconds * 1000;
    while (ms() < end && !until()) {
        const double t = ms();
        frame();
        const double rest = 1000. / 60 - (ms() - t);
        if (rest > 1) std::this_thread::sleep_for(std::chrono::duration<double, std::milli>(rest));
        frame_ms += (std::min(500., ms() - t) - frame_ms) * .1;
        longest_ms = std::max(std::min(500., ms() - t), longest_ms * .998);
    }
}
struct Fact { double least, most; int fps = 30; bool sound = true; int bars = 0, cut = 0; };
static Callback follow(const std::string& name, const Fact& f, bool& done, int error = 0)
{
    done = false;
    return [=, &done](const Event& e) {
        if (e.type == 2) return;
        finals[name]++;
        done = true;
        if (error) { check(name + " fails as it should", e.type == 4 && e.error == error, e.message); return; }
        if (!check(name + " is saved", e.type == 3, e.message)) return;
        check(name + " length", e.seconds >= f.least * (frame_ms > 40 ? .5 : 1) && e.seconds <= f.most, std::to_string(e.seconds));
        check(name + " pictures", e.frames >= e.seconds * (frame_ms > 1100. / f.fps ? 1000 / frame_ms : f.fps) * .6 && e.frames <= e.seconds * f.fps + 3, std::to_string(e.frames));
        std::error_code no;
        const std::string file = std::filesystem::path(e.path).filename().string();    // the event gives the full path
        check(name + " bytes", static_cast<double>(std::filesystem::file_size(std::filesystem::absolute(folder) / file, no)) == e.bytes, e.path);
        say("CLIP {\"file\":\"%s\",\"seconds\":%f,\"frames\":%d,\"width\":%d,\"height\":%d,\"fps\":%d,\"bytes\":%.0f,\"sound\":%s,\"bars\":%d,\"cut\":%d,\"game_ms\":%.1f,\"longest_ms\":%.1f}", file.c_str(), e.seconds, e.frames, e.width, e.height, f.fps, e.bytes,
            f.sound && hears ? "true" : "false", f.bars, f.cut, frame_ms, longest_ms);
    };
}
static std::string path(const std::string& n) { return "gmgameplayclips_autotest_" + n + ".mp4"; }
static void save(const std::string& n, double seconds, const Fact& f)
{
    static std::map<std::string, bool> done;
    Out b;
    b.str(path(n)).put(seconds).fn(follow(n, f, done[n]));
    if (check(n + " asked", b.send("gameplay_clip_save_last") == 0, text("gameplay_clip_last_error"))) run(8, [&] { return done[n]; });
    if (!done[n]) check(n + " comes back", false);
}
static void record(const std::string& n, const Fact& f, bool& done, int error = 0)
{
    Out b;
    b.str(path(n)).fn(follow(n, f, done, error));
    check(n + " started", b.send("gameplay_clip_record_start") == 0, text("gameplay_clip_last_error"));
}

#ifdef _WIN32
// Where it crashed. Names and lines when the library was built with GC_DEBUG=1 (gc_native.ps1)
static LONG WINAPI crashed(EXCEPTION_POINTERS* e)
{
    const HANDLE me = GetCurrentProcess();
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
    SymInitialize(me, nullptr, TRUE);
    say("FAIL crashed, code %08lx", e->ExceptionRecord->ExceptionCode);
    CONTEXT c = *e->ContextRecord;
    STACKFRAME64 f{};
    f.AddrPC.Offset = c.Rip; f.AddrFrame.Offset = c.Rbp; f.AddrStack.Offset = c.Rsp;
    f.AddrPC.Mode = f.AddrFrame.Mode = f.AddrStack.Mode = AddrModeFlat;
    for (int i = 0; i < 24 && StackWalk64(IMAGE_FILE_MACHINE_AMD64, me, GetCurrentThread(), &f, &c, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr) && f.AddrPC.Offset; i++) {
        alignas(SYMBOL_INFO) char b[sizeof(SYMBOL_INFO) + 512]{};
        auto* s = reinterpret_cast<SYMBOL_INFO*>(b);
        s->SizeOfStruct = sizeof(SYMBOL_INFO); s->MaxNameLen = 500;
        IMAGEHLP_LINE64 l{sizeof(IMAGEHLP_LINE64)};
        DWORD64 d = 0; DWORD n = 0;
        IMAGEHLP_MODULE64 m{sizeof(IMAGEHLP_MODULE64)};
        SymGetModuleInfo64(me, f.AddrPC.Offset, &m);
        const bool named = SymFromAddr(me, f.AddrPC.Offset, &d, s), lined = SymGetLineFromAddr64(me, f.AddrPC.Offset, &n, &l);
        say("  %s+%llx %s:%lu", m.ModuleName, f.AddrPC.Offset - m.BaseOfImage, named ? s->Name : "?", lined ? l.LineNumber : 0);
    }
    std::_Exit(9);
}
#endif
#ifdef __APPLE__
extern "C" const char* extOptGetString(const char*, const char*) { return ""; }    // GameMaker has it: reads an extension's options
static int test(int argc, const char** argv);
@interface App : UIResponder <UIApplicationDelegate>
@end
@implementation App
- (BOOL)application:(UIApplication*)application didFinishLaunchingWithOptions:(NSDictionary*)options
{
    static const std::string out = std::string(NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES)[0].UTF8String) + "/out";
    std::thread([] { const char* a[3] = {"", out.c_str(), ""}; test(3, a); }).detach();
    return YES;
}
@end
int main(int argc, char** argv) { @autoreleasepool { return UIApplicationMain(argc, argv, nil, @"App"); } }
static int test(int argc, const char** argv)
#else
int main(int argc, char** argv)
#endif
{
    if (argc < 3) return 2;
    folder = argv[1];
    std::filesystem::create_directories(folder);
    logFile = std::fopen((folder + "/console.log").c_str(), "w");
#ifdef _WIN32
    SetUnhandledExceptionFilter(crashed);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    lib = LoadLibraryA(argv[2]);
#elif defined(__APPLE__)
    lib = RTLD_DEFAULT;
#else
    lib = dlopen(argv[2], RTLD_NOW);
    if (!lib) say("%s", dlerror());
#endif
#ifndef __APPLE__
    if (!lib) { say("the library does not load"); return 3; }
#endif
    const std::string card = graphics_open(1280, 720);
    if (card.empty()) { say("no graphics"); return 4; }
    sound_open();
    call("gameplay_clip_core_set_folder", folder + "/");
    say("version %s on %s, supported %d", text("gameplay_clip_get_version").c_str(), card.c_str(), static_cast<int>(call("gameplay_clip_is_supported")));
    int started = 0, stopped = 0;
    bool failed = false, done = false;
    const Callback main = [&](const Event& e) {
        if (e.type == 1) { started++; say("encoder: %s %d x %d", e.message.c_str(), e.width, e.height); }
        if (e.type == 5) stopped++;
        if (e.type == 4) { failed = true; say("recorder failed: %s", e.message.c_str()); }
    };
    run(.5);
    check("start", start({.buffer = 8}, main) == 0, text("gameplay_clip_last_error"));
    run(6.5);
    check("one Started", started == 1);
    {
        std::vector<char> b(4096);
        call("gameplay_clip_get_stats", b.data(), 4096);
        In r{reinterpret_cast<std::uint8_t*>(b.data()) + 3};
        const int w = r.get<int>(), h = r.get<int>(), fps = r.get<int>(), rate = r.get<int>();
        const std::string name = r.str();
        const bool hardware = r.get<std::uint8_t>();
        const std::string codec = r.str();
        const bool sound = r.get<std::uint8_t>();
        const std::string why = r.str();
        const double seconds = r.get<double>(), bytes = r.get<double>(), memory = r.get<double>();
        const int captured = r.get<int>(), encoded = r.get<int>(), dropped = r.get<int>();
        say("stats %dx%d %d/s %d bit/s, %s hardware %d %s, sound %d %s, buffer %.1f s %.0f KB, memory %.0f KB, pictures %d %d, dropped %d", w, h, fps, rate, name.c_str(), hardware, codec.c_str(), sound, why.c_str(), seconds, bytes / 1024,
            memory / 1024, captured, encoded, dropped);
        check("the game's sound, or a Windows that is too old", sound || why.find("later updates") != std::string::npos, why);
        hears = sound;
    }
    save("last3", 3, {2.9, 4.2});
    save("all", 0, {5, 9});
    record("record", {3.8, 4.4}, done); run(4); check("stop", call("gameplay_clip_record_stop") == 0); run(8, [&] { return done; });
    record("cancel", {}, done, -12); run(.5); call("gameplay_clip_record_cancel"); run(8, [&] { return done; });
    check("a cancelled file is gone", !std::filesystem::exists(folder + "/" + path("cancel")));
    record("pause", {2.6, 3.5, 30, true, 0, 2000}, done); run(1.5); call("gameplay_clip_set_paused", 1.); run(2); call("gameplay_clip_set_paused", 0.); run(1.5); call("gameplay_clip_record_stop"); run(8, [&] { return done; });
    record("open", {1.2, 1.9}, done); run(1.5); call("gameplay_clip_stop"); run(8, [&] { return done && stopped == 1; });
    check("one Stopped", stopped == 1);
    surface_w = 640; surface_h = 480;
    check("small", start({.width = 320, .height = 240, .fps = 15, .quality = 0, .sound = 0}, main) == 0); run(3); save("small", 2, {1.8, 3.3, 15, false}); call("gameplay_clip_stop"); run(.5);
    check("tall", start({.width = 368, .height = 640, .buffer = 3}, main) == 0); run(5); save("tall", 0, {2.8, 4.3, 30, true, 1}); call("gameplay_clip_stop"); run(.5);
    surface_w = 0;
    for (int e = 1; e <= 2; e++) {
        if (std::getenv("ONLY") && std::string(std::getenv("ONLY")) == "software") e = 2;
        const std::string n = e == 1 ? "hardware" : "software";
        failed = false;
        check(n, start({.width = 640, .height = 368, .fps = e == 1 ? 60 : 30, .encoder = e}, main) == 0); run(2.5);
        if (failed) say("no %s encoder here", n.c_str()); else { save(n, 2, {1.5, 3.2, e == 1 ? 60 : 30}); call("gameplay_clip_stop"); }
        run(.5);
    }
    check("no graphics error", graphics_error.empty(), graphics_error);
    for (const auto& [n, k] : finals) check(n + ": one last event", k == 1, std::to_string(k));
    call("gameplay_clip_shutdown");
    say("done RESULT=%s passed=%d failed=%d", bad ? "FAIL" : "PASS", good, bad);
    std::fclose(logFile);
    std::_Exit(bad ? 1 : 0);
}
