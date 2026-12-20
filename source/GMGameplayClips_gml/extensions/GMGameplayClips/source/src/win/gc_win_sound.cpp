// GMGameplayClips on Windows: the sound of this program, and of no other. Windows calls it process loopback
// (documented from build 20348, works from 19041). No permission, no microphone.
#include "win/gc_win.h"

#include <audioclient.h>
#include <mmdeviceapi.h>
#include <propidl.h>
#include <thread>
#include <wrl/ftm.h>
#include <wrl/implements.h>

namespace gmgc
{
    using win::ComPtr;
    using win::failed;

    namespace
    {
        // from audioclientactivationparams.h, which older Windows SDKs don't have
        struct LoopbackParams { DWORD target; int mode; };    // mode 0: this process and its children
        struct ActivationParams { int type; LoopbackParams loopback; };    // type 1: process loopback
        constexpr const wchar_t* kDevice = L"VAD\\Process_Loopback";

        DWORD build()
        {
            using Get = LONG(WINAPI*)(OSVERSIONINFOW*);
            OSVERSIONINFOW v{};
            v.dwOSVersionInfoSize = sizeof v;
            const auto get = reinterpret_cast<Get>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")));
            return get && get(&v) == 0 && v.dwMajorVersion >= 10 ? v.dwBuildNumber : 0;
        }

        class Waiter final : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, Microsoft::WRL::FtmBase, IActivateAudioInterfaceCompletionHandler>
        {
        public:
            Waiter() : done(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {}
            ~Waiter() { CloseHandle(done); }
            STDMETHOD(ActivateCompleted)(IActivateAudioInterfaceAsyncOperation*) override { SetEvent(done); return S_OK; }
            HANDLE done;
        };

        constexpr const char* kOld = "recording the game's own sound needs Windows 10 version 2004 with its later updates, or newer";

        // An audio client that hears this process. Needs a thread with COM
        HRESULT activate(ComPtr<IAudioClient>& client, std::string& why)
        {
            using Activate = HRESULT(WINAPI*)(LPCWSTR, REFIID, PROPVARIANT*, IActivateAudioInterfaceCompletionHandler*, IActivateAudioInterfaceAsyncOperation**);
            const HMODULE m = LoadLibraryExW(L"mmdevapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            const auto f = m ? reinterpret_cast<Activate>(reinterpret_cast<void*>(GetProcAddress(m, "ActivateAudioInterfaceAsync"))) : nullptr;
            if (!f) { why = kOld; return E_NOTIMPL; }
            ActivationParams a{1, {GetCurrentProcessId(), 0}};
            PROPVARIANT v{};
            v.vt = VT_BLOB;
            v.blob.cbSize = sizeof a;
            v.blob.pBlobData = reinterpret_cast<BYTE*>(&a);
            const auto waiter = Microsoft::WRL::Make<Waiter>();
            ComPtr<IActivateAudioInterfaceAsyncOperation> op;
            HRESULT hr = f(kDevice, __uuidof(IAudioClient), &v, waiter.Get(), &op);
            if (FAILED(hr)) { why = failed("recording the game's sound", hr); return hr; }
            if (WaitForSingleObject(waiter->done, 4000) != WAIT_OBJECT_0) { why = "Windows doesn't answer about the game's sound"; return E_FAIL; }
            ComPtr<IUnknown> u;
            HRESULT got = E_FAIL;
            hr = op->GetActivateResult(&got, &u);
            if (SUCCEEDED(hr)) hr = got;
            if (SUCCEEDED(hr)) hr = u.As(&client);
            if (hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) why = kOld;    // the first builds of 2004 don't have it
            else if (FAILED(hr)) why = failed("recording the game's sound", hr);
            return hr;
        }

        class Loopback final : public SoundSource
        {
        public:
            ~Loopback() override { stop(); }
            bool start(Sink sink, std::string& why) override
            {
                if (!win::can_hear(why)) return false;
                sink_ = std::move(sink);
                end_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
                const HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
                thread_ = std::thread([this, ready] { run(ready); });
                WaitForSingleObject(ready, INFINITE);
                CloseHandle(ready);
                if (ok_) return true;
                stop();
                why = error_;
                return false;
            }
            void stop() override
            {
                if (end_) SetEvent(end_);
                if (thread_.joinable()) thread_.join();
                if (end_) { CloseHandle(end_); end_ = nullptr; }
            }

        private:
            bool setup(ComPtr<IAudioClient>& client, ComPtr<IAudioCaptureClient>& capture, HANDLE event)
            {
                HRESULT hr = activate(client, error_);
                if (FAILED(hr)) return false;
                WAVEFORMATEX f{};
                f.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
                f.nChannels = 2;
                f.nSamplesPerSec = kSoundRate;
                f.wBitsPerSample = 32;
                f.nBlockAlign = 8;
                f.nAvgBytesPerSec = kSoundRate * 8;
                if (SUCCEEDED(hr)) hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 2000000, 0, &f, nullptr);
                if (SUCCEEDED(hr)) hr = client->SetEventHandle(event);
                if (SUCCEEDED(hr)) hr = client->GetService(IID_PPV_ARGS(&capture));
                if (SUCCEEDED(hr)) hr = client->Start();
                if (FAILED(hr)) error_ = failed("recording the game's sound", hr);
                return SUCCEEDED(hr);
            }

            void run(HANDLE ready)
            {
                platform::name_thread("clips_sound");
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
                const win::Com com;
                const HANDLE event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
                {
                    ComPtr<IAudioClient> client;
                    ComPtr<IAudioCaptureClient> capture;
                    const bool ok = setup(client, capture, event);
                    ok_ = ok;
                    SetEvent(ready);
                    const HANDLE both[2] = {end_, event};
                    while (ok && WaitForMultipleObjects(2, both, FALSE, 1000) != WAIT_OBJECT_0)
                    {
                        UINT32 next = 0;
                        while (SUCCEEDED(capture->GetNextPacketSize(&next)) && next > 0)
                        {
                            BYTE* d = nullptr;
                            UINT32 n = 0;
                            DWORD flags = 0;
                            UINT64 at = 0, when = 0;
                            if (FAILED(capture->GetBuffer(&d, &n, &flags, &at, &when))) break;
                            if (n > 0 && !(flags & AUDCLNT_BUFFERFLAGS_SILENT))
                            {
                                const bool odd = when == 0 || (flags & AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR) != 0;
                                sink_(reinterpret_cast<const float*>(d), static_cast<int>(n), 2, kSoundRate, odd ? now_us() - static_cast<std::int64_t>(n) * 1000000 / kSoundRate : static_cast<std::int64_t>(when / 10));
                            }
                            (void)capture->ReleaseBuffer(n);
                        }
                    }
                    if (client) (void)client->Stop();
                }
                CloseHandle(event);
            }

            Sink sink_;
            HANDLE end_ = nullptr;
            std::thread thread_;
            std::string error_;
            bool ok_ = false;
        };
    }

    bool win::can_hear(std::string& why)
    {
        // The number alone doesn't tell: so Windows is asked, once
        static const std::string no = [] {
            if (build() < 19041) return std::string(kOld);
            std::string e;
            std::thread([&e] {
                const win::Com com;
                ComPtr<IAudioClient> client;
                if (SUCCEEDED(activate(client, e))) e.clear();
            }).join();
            return e;
        }();
        why = no;
        return no.empty();
    }

    std::unique_ptr<SoundSource> platform::sound_source() { return std::make_unique<Loopback>(); }
}
