// GMGameplayClips on Windows: the H.264 and AAC encoders of Media Foundation. Its libraries are opened while the game runs,
// so that the game also starts on the N editions of Windows, which don't have them.
#include "win/gc_win.h"
#include "core/gc_bits.h"

#include <algorithm>
#include <cstring>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mftransform.h>
#include <strmif.h>
#include <codecapi.h>

namespace gmgc
{
    using win::ComPtr;
    using win::failed;

    namespace
    {
        struct Mf
        {
            decltype(&::MFStartup) Startup = nullptr;
            decltype(&::MFTEnumEx) EnumEx = nullptr;
            decltype(&::MFCreateMediaType) CreateMediaType = nullptr;
            decltype(&::MFCreateSample) CreateSample = nullptr;
            decltype(&::MFCreateMemoryBuffer) CreateMemoryBuffer = nullptr;
            bool ok = false;
            Mf()
            {
                const HMODULE m = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
                if (!m) return;
                auto get = [m](auto& f, const char* n) { f = reinterpret_cast<std::decay_t<decltype(f)>>(reinterpret_cast<void*>(GetProcAddress(m, n))); return f != nullptr; };
                ok = get(Startup, "MFStartup") && get(EnumEx, "MFTEnumEx") && get(CreateMediaType, "MFCreateMediaType") && get(CreateSample, "MFCreateSample")
                     && get(CreateMemoryBuffer, "MFCreateMemoryBuffer") && SUCCEEDED(Startup(MF_VERSION, MFSTARTUP_LITE));
            }
        };
        const Mf& mf()
        {
            static const Mf m;
            return m;
        }
        constexpr const char* kNone = "this Windows has no Media Foundation (the N editions need Microsoft's Media Feature Pack)";

        std::vector<ComPtr<IMFActivate>> find(const GUID& category, const GUID& major, const GUID& sub, UINT32 flags)
        {
            std::vector<ComPtr<IMFActivate>> list;
            MFT_REGISTER_TYPE_INFO out{major, sub};
            IMFActivate** a = nullptr;
            UINT32 n = 0;
            if (!mf().ok || FAILED(mf().EnumEx(category, flags | MFT_ENUM_FLAG_SORTANDFILTER, nullptr, &out, &a, &n))) return list;
            for (UINT32 i = 0; i < n; ++i) { list.emplace_back(); list.back().Attach(a[i]); }
            CoTaskMemFree(a);
            return list;
        }

        // Takes what the encoder has: S_OK with a sample, or MF_E_TRANSFORM_NEED_MORE_INPUT
        HRESULT take(IMFTransform* t, ComPtr<IMFSample>& s)
        {
            MFT_OUTPUT_STREAM_INFO info{};
            HRESULT hr = t->GetOutputStreamInfo(0, &info);
            if (FAILED(hr)) return hr;
            MFT_OUTPUT_DATA_BUFFER b{};
            if (!(info.dwFlags & (MFT_OUTPUT_STREAM_PROVIDES_SAMPLES | MFT_OUTPUT_STREAM_CAN_PROVIDE_SAMPLES)))
            {
                ComPtr<IMFMediaBuffer> m;
                if (FAILED(hr = mf().CreateSample(&s)) || FAILED(hr = mf().CreateMemoryBuffer(std::max<DWORD>(info.cbSize, 4096), &m)) || FAILED(hr = s->AddBuffer(m.Get()))) return hr;
                b.pSample = s.Get();
            }
            DWORD status = 0;
            hr = t->ProcessOutput(0, 1, &b, &status);
            if (b.pEvents) b.pEvents->Release();
            if (b.pSample && b.pSample != s.Get()) s.Attach(b.pSample);
            return hr;
        }

        class MfVideo final : public VideoEncoder
        {
        public:
            ~MfVideo() override { close(); }

            bool open(const VideoSettings& s, std::string& why) override
            {
                if (!mf().ok) { why = kNone; return false; }
                why = "Windows has no such H.264 encoder";
                if (s.choice != Software && pick(s, MFT_ENUM_FLAG_HARDWARE, why)) return true;
                return s.choice != Hardware && pick(s, MFT_ENUM_FLAG_SYNCMFT, why);
            }

            bool encode(const Frame& f, std::string& why) override
            {
                if (events_ && !wait_for_room(why)) return false;
                ComPtr<IMFSample> in;
                ComPtr<IMFMediaBuffer> m;
                const DWORD size = static_cast<DWORD>(format.width * format.height * 3 / 2);
                BYTE* p = nullptr;
                HRESULT hr = mf().CreateSample(&in);
                if (SUCCEEDED(hr)) hr = mf().CreateMemoryBuffer(size, &m);
                if (SUCCEEDED(hr)) hr = m->Lock(&p, nullptr, nullptr);
                if (FAILED(hr)) { why = failed("a picture buffer", hr); return false; }
                for (int y = 0; y < format.height * 3 / 2; ++y) std::memcpy(p + static_cast<std::ptrdiff_t>(y) * format.width, f.nv12 + static_cast<std::ptrdiff_t>(y) * f.stride, static_cast<std::size_t>(format.width));
                m->Unlock();
                m->SetCurrentLength(size);
                in->AddBuffer(m.Get());
                in->SetSampleTime(f.pts * 10);
                in->SetSampleDuration(10000000 / format.fps);
                if (f.key) set(CODECAPI_AVEncVideoForceKeyFrame, 1);
                hr = mft_->ProcessInput(0, in.Get(), 0);
                if (hr == MF_E_NOTACCEPTING && !events_)
                {
                    if (!drain(why)) return false;
                    hr = mft_->ProcessInput(0, in.Get(), 0);
                }
                if (FAILED(hr)) { why = failed("the encoder's ProcessInput", hr); return false; }
                if (events_) { --room_; return pump(why); }
                return drain(why);
            }

            void poll() override
            {
                std::string no;
                if (events_) (void)pump(no);
            }

            bool flush(std::string& why) override
            {
                (void)mft_->ProcessMessage(MFT_MESSAGE_NOTIFY_END_OF_STREAM, 0);
                const HRESULT hr = mft_->ProcessMessage(MFT_MESSAGE_COMMAND_DRAIN, 0);
                if (FAILED(hr)) { why = failed("the encoder's end", hr); return false; }
                if (!events_) return drain(why);
                for (const std::int64_t t = now_us(); !drained_ && now_us() - t < 3000000;)
                {
                    if (!pump(why)) return false;
                    if (!drained_) Sleep(1);
                }
                return true;
            }

        private:
            void close()
            {
                if (mft_) (void)mft_->ProcessMessage(MFT_MESSAGE_NOTIFY_END_STREAMING, 0);
                api_.Reset();
                events_.Reset();
                mft_.Reset();
                if (active_) (void)active_->ShutdownObject();
                active_.Reset();
            }

            bool pick(const VideoSettings& s, UINT32 flags, std::string& why)
            {
                for (const ComPtr<IMFActivate>& a : find(MFT_CATEGORY_VIDEO_ENCODER, MFMediaType_Video, MFVideoFormat_H264, flags))
                {
                    active_ = a;
                    const HRESULT hr = setup(s, flags == MFT_ENUM_FLAG_HARDWARE);
                    if (SUCCEEDED(hr)) return true;
                    why = name + ": " + failed("the setup", hr);
                    close();
                }
                return false;
            }

            void set(const GUID& key, ULONG value, bool yes_no = false)
            {
                if (!api_) return;
                VARIANT v{};
                v.vt = static_cast<VARTYPE>(yes_no ? VT_BOOL : VT_UI4);
                if (yes_no) v.boolVal = value ? VARIANT_TRUE : VARIANT_FALSE;
                else v.ulVal = value;
                (void)api_->SetValue(&key, &v);    // an encoder that doesn't know one uses its own choice
            }

            HRESULT setup(const VideoSettings& s, bool hard)
            {
                name = "Media Foundation H.264";
                WCHAR* w = nullptr;
                UINT32 n = 0;
                if (SUCCEEDED(active_->GetAllocatedString(MFT_FRIENDLY_NAME_Attribute, &w, &n))) { name = win::utf8(w); CoTaskMemFree(w); }
                hardware = hard;
                HRESULT hr = active_->ActivateObject(IID_PPV_ARGS(&mft_));
                if (FAILED(hr)) return hr;
                room_ = 0;
                drained_ = false;
                ComPtr<IMFAttributes> at;
                if (SUCCEEDED(mft_->GetAttributes(&at)) && at)
                {
                    UINT32 async = 0;
                    (void)at->GetUINT32(MF_TRANSFORM_ASYNC, &async);
                    if (async)
                    {
                        if (FAILED(hr = at->SetUINT32(MF_TRANSFORM_ASYNC_UNLOCK, TRUE)) || FAILED(hr = mft_.As(&events_))) return hr;
                    }
                }
                (void)mft_.As(&api_);
                const ULONG rate = static_cast<ULONG>(s.bitrate);
                set(CODECAPI_AVLowLatencyMode, 1, true);
                set(CODECAPI_AVEncCommonRateControlMode, eAVEncCommonRateControlMode_UnconstrainedVBR);
                set(CODECAPI_AVEncCommonMeanBitRate, rate);
                set(CODECAPI_AVEncMPVGOPSize, static_cast<ULONG>(s.fps));
                set(CODECAPI_AVEncMPVDefaultBPictureCount, 0);

                ComPtr<IMFMediaType> out, in;
                if (FAILED(hr = mf().CreateMediaType(&out)) || FAILED(hr = mf().CreateMediaType(&in))) return hr;
                out->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
                out->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264);
                out->SetUINT32(MF_MT_AVG_BITRATE, rate);
                out->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_Main);
                in->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
                in->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
                in->SetUINT32(MF_MT_DEFAULT_STRIDE, static_cast<UINT32>(s.width));
                for (IMFMediaType* t : {out.Get(), in.Get()})
                {
                    t->SetUINT64(MF_MT_FRAME_SIZE, static_cast<UINT64>(s.width) << 32 | static_cast<UINT32>(s.height));
                    t->SetUINT64(MF_MT_FRAME_RATE, static_cast<UINT64>(s.fps) << 32 | 1u);
                    t->SetUINT64(MF_MT_PIXEL_ASPECT_RATIO, static_cast<UINT64>(1) << 32 | 1u);
                    t->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
                    t->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
                    t->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709);
                    t->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709);
                    t->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
                }
                if (FAILED(hr = mft_->SetOutputType(0, out.Get(), 0))) return hr;
                if (FAILED(hr = mft_->SetInputType(0, in.Get(), 0))) return hr;
                set(CODECAPI_AVEncMPVGOPSize, static_cast<ULONG>(s.fps));    // some encoders take it only now
                format.codec = VideoCodec::H264;
                format.width = s.width;
                format.height = s.height;
                format.fps = s.fps;
                format.config.clear();
                if (FAILED(hr = mft_->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0))) return hr;
                return mft_->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0);
            }

            // An encoder in the graphics card says by itself when it wants a picture and when it has one
            bool pump(std::string& why)
            {
                for (;;)
                {
                    ComPtr<IMFMediaEvent> e;
                    const HRESULT hr = events_->GetEvent(MF_EVENT_FLAG_NO_WAIT, &e);
                    if (hr == MF_E_NO_EVENTS_AVAILABLE) return true;
                    MediaEventType type = MEUnknown;
                    HRESULT state = S_OK;
                    if (FAILED(hr) || FAILED(e->GetType(&type))) { why = failed("the encoder's events", hr); return false; }
                    if (type == METransformNeedInput) ++room_;
                    else if (type == METransformDrainComplete) drained_ = true;
                    else if (type == METransformHaveOutput)
                    {
                        if (!one(why) && !why.empty()) return false;
                    }
                    else if (type == MEError) { (void)e->GetStatus(&state); why = failed("the encoder", state); return false; }
                }
            }
            bool wait_for_room(std::string& why)
            {
                for (const std::int64_t t = now_us(); now_us() - t < 2000000; Sleep(1))
                {
                    if (!pump(why)) return false;
                    if (room_ > 0) return true;
                }
                why = "the encoder takes no more pictures";
                return false;
            }
            bool drain(std::string& why)
            {
                while (one(why)) {}
                return why.empty();
            }
            // One packet, if there is one. False with an empty `why`: none
            bool one(std::string& why)
            {
                why.clear();
                ComPtr<IMFSample> s;
                const HRESULT hr = take(mft_.Get(), s);
                if (hr == MF_E_TRANSFORM_NEED_MORE_INPUT) return false;
                if (hr == MF_E_TRANSFORM_STREAM_CHANGE)
                {
                    ComPtr<IMFMediaType> t;
                    if (SUCCEEDED(mft_->GetOutputAvailableType(0, 0, &t)) && SUCCEEDED(mft_->SetOutputType(0, t.Get(), 0))) return true;
                }
                if (FAILED(hr) || !s) { why = failed("the encoder's ProcessOutput", hr); return false; }
                LONGLONG when = 0;
                (void)s->GetSampleTime(&when);
                ComPtr<IMFMediaBuffer> m;
                BYTE* d = nullptr;
                DWORD size = 0;
                if (FAILED(s->ConvertToContiguousBuffer(&m)) || FAILED(m->Lock(&d, nullptr, &size))) { why = "the encoder's packet can't be read"; return false; }
                Packet p;
                std::vector<std::uint8_t> sps, pps;
                p.key = annexb_to_avc(d, size, p.data, sps, pps);
                m->Unlock();
                p.pts = (when + 5) / 10;
                if (format.config.empty())
                {
                    if (sps.empty()) header(sps, pps);
                    if (sps.empty()) return true;
                    format.config = make_avcc(sps, pps);
                }
                if (!p.data.empty()) sink(std::move(p));
                return true;
            }
            void header(std::vector<std::uint8_t>& sps, std::vector<std::uint8_t>& pps)
            {
                ComPtr<IMFMediaType> t;
                UINT8* b = nullptr;
                UINT32 n = 0;
                if (FAILED(mft_->GetOutputCurrentType(0, &t)) || FAILED(t->GetAllocatedBlob(MF_MT_MPEG_SEQUENCE_HEADER, &b, &n))) return;
                std::vector<std::uint8_t> none;
                (void)annexb_to_avc(b, n, none, sps, pps);
                CoTaskMemFree(b);
            }

            win::Com com_;
            ComPtr<IMFActivate> active_;
            ComPtr<IMFTransform> mft_;
            ComPtr<IMFMediaEventGenerator> events_;
            ComPtr<ICodecAPI> api_;
            int room_ = 0;
            bool drained_ = false;
        };

        class MfSound final : public SoundEncoder
        {
        public:
            bool open(std::string& why) override
            {
                if (!mf().ok) { why = kNone; return false; }
                const auto list = find(MFT_CATEGORY_AUDIO_ENCODER, MFMediaType_Audio, MFAudioFormat_AAC, MFT_ENUM_FLAG_SYNCMFT);
                if (list.empty()) { why = "Windows has no AAC encoder"; return false; }
                ComPtr<IMFMediaType> in, out;
                HRESULT hr = list[0]->ActivateObject(IID_PPV_ARGS(&mft_));
                if (SUCCEEDED(hr)) hr = mf().CreateMediaType(&in);
                if (SUCCEEDED(hr)) hr = mf().CreateMediaType(&out);
                if (FAILED(hr)) { why = failed("the AAC encoder", hr); return false; }
                for (IMFMediaType* t : {in.Get(), out.Get()})
                {
                    t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
                    t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
                    t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, kSoundRate);
                    t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
                }
                in->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
                in->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
                in->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, kSoundRate * 4);
                out->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_AAC);
                out->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 16000);    // 128 kilobits
                out->SetUINT32(MF_MT_AAC_PAYLOAD_TYPE, 0);
                hr = mft_->SetInputType(0, in.Get(), 0);
                if (SUCCEEDED(hr)) hr = mft_->SetOutputType(0, out.Get(), 0);
                if (FAILED(hr)) { why = failed("the AAC encoder's setup", hr); return false; }
                format.codec = SoundCodec::Aac;
                format.config = {0x11, 0x90};    // AAC-LC, 48000, stereo
                format.frame = 1024;
                format.priming = 1024;
                format.bitrate = 128000;
                (void)mft_->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0);
                (void)mft_->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0);
                return true;
            }

            bool encode(const float* stereo, std::int64_t pts, std::string& why) override
            {
                if (next_ < 0) next_ = pts;
                ComPtr<IMFSample> s;
                ComPtr<IMFMediaBuffer> m;
                BYTE* p = nullptr;
                HRESULT hr = mf().CreateSample(&s);
                if (SUCCEEDED(hr)) hr = mf().CreateMemoryBuffer(1024 * 4, &m);
                if (SUCCEEDED(hr)) hr = m->Lock(&p, nullptr, nullptr);
                if (FAILED(hr)) { why = failed("a sound buffer", hr); return false; }
                auto* to = reinterpret_cast<std::int16_t*>(p);
                for (int i = 0; i < 2048; ++i) to[i] = static_cast<std::int16_t>(stereo[i] * 32767.0f);
                m->Unlock();
                m->SetCurrentLength(1024 * 4);
                s->AddBuffer(m.Get());
                s->SetSampleTime(pts * 10000000 / kSoundRate);
                s->SetSampleDuration(1024 * 10000000LL / kSoundRate);
                hr = mft_->ProcessInput(0, s.Get(), 0);
                if (FAILED(hr)) { why = failed("the AAC encoder's ProcessInput", hr); return false; }
                return drain(why);
            }
            bool flush(std::string& why) override
            {
                (void)mft_->ProcessMessage(MFT_MESSAGE_NOTIFY_END_OF_STREAM, 0);
                (void)mft_->ProcessMessage(MFT_MESSAGE_COMMAND_DRAIN, 0);
                return drain(why);
            }

        private:
            bool drain(std::string& why)
            {
                for (;;)
                {
                    ComPtr<IMFSample> s;
                    const HRESULT hr = take(mft_.Get(), s);
                    if (hr == MF_E_TRANSFORM_NEED_MORE_INPUT) return true;
                    if (FAILED(hr)) { why = failed("the AAC encoder's ProcessOutput", hr); return false; }
                    ComPtr<IMFMediaBuffer> m;
                    BYTE* d = nullptr;
                    DWORD n = 0;
                    if (FAILED(s->ConvertToContiguousBuffer(&m)) || FAILED(m->Lock(&d, nullptr, &n))) { why = "the AAC encoder's packet can't be read"; return false; }
                    Packet p;
                    p.data.assign(d, d + n);
                    m->Unlock();
                    if (p.data.empty()) continue;
                    p.pts = next_;
                    next_ += 1024;
                    sink(std::move(p));
                }
            }
            win::Com com_;
            ComPtr<IMFTransform> mft_;
            std::int64_t next_ = -1;
        };
    }

    bool win::has_encoders(bool& video, bool& sound, std::string& why)
    {
        if (!mf().ok) { why = kNone; return false; }
        video = !find(MFT_CATEGORY_VIDEO_ENCODER, MFMediaType_Video, MFVideoFormat_H264, MFT_ENUM_FLAG_SYNCMFT).empty()
                || !find(MFT_CATEGORY_VIDEO_ENCODER, MFMediaType_Video, MFVideoFormat_H264, MFT_ENUM_FLAG_HARDWARE).empty();
        sound = !find(MFT_CATEGORY_AUDIO_ENCODER, MFMediaType_Audio, MFAudioFormat_AAC, MFT_ENUM_FLAG_SYNCMFT).empty();
        if (!video) why = "this Windows has no H.264 encoder (the N editions need Microsoft's Media Feature Pack)";
        return video;
    }

    std::unique_ptr<VideoEncoder> platform::video_encoder() { return std::make_unique<MfVideo>(); }
    std::unique_ptr<SoundEncoder> platform::sound_encoder() { return std::make_unique<MfSound>(); }
}
