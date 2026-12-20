// GMGameplayClips on Mac and iPhone: H.264 from VideoToolbox, AAC from AudioToolbox
#include "core/gc_types.h"
#include "core/gc_bits.h"

#import <AudioToolbox/AudioToolbox.h>
#import <CoreMedia/CoreMedia.h>
#import <Foundation/Foundation.h>
#import <TargetConditionals.h>
#import <VideoToolbox/VideoToolbox.h>

#include <atomic>
#include <mutex>

namespace gmgc
{
    namespace
    {
        std::string failed(const char* what, OSStatus s) { return std::string(what) + " failed (" + std::to_string(static_cast<int>(s)) + ")"; }

        class VtVideo final : public VideoEncoder
        {
        public:
            ~VtVideo() override { close(); }

            bool open(const VideoSettings& s, std::string& why) override
            {
                NSMutableDictionary* want = [NSMutableDictionary dictionary];
#if !TARGET_OS_IPHONE
                want[(__bridge NSString*)kVTVideoEncoderSpecification_EnableHardwareAcceleratedVideoEncoder] = @(s.choice != Software);
                if (s.choice == Hardware) want[(__bridge NSString*)kVTVideoEncoderSpecification_RequireHardwareAcceleratedVideoEncoder] = @YES;
#else
                if (s.choice == Software) { why = "iPhones have no software encoder"; return false; }
#endif
                NSDictionary* pictures = @{(__bridge NSString*)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA), (__bridge NSString*)kCVPixelBufferWidthKey: @(s.width), (__bridge NSString*)kCVPixelBufferHeightKey: @(s.height)};
                OSStatus st = VTCompressionSessionCreate(nullptr, s.width, s.height, kCMVideoCodecType_H264, (__bridge CFDictionaryRef)want, (__bridge CFDictionaryRef)pictures, nullptr, &VtVideo::packet, this, &session_);
                if (st != noErr) { session_ = nullptr; why = failed("making the encoder", st); return false; }
                set(kVTCompressionPropertyKey_RealTime, kCFBooleanTrue);
                set(kVTCompressionPropertyKey_AllowFrameReordering, kCFBooleanFalse);
                set(kVTCompressionPropertyKey_ProfileLevel, kVTProfileLevel_H264_Main_AutoLevel);
                set(kVTCompressionPropertyKey_AverageBitRate, (__bridge CFNumberRef)@(s.bitrate));
                set(kVTCompressionPropertyKey_ExpectedFrameRate, (__bridge CFNumberRef)@(s.fps));
                set(kVTCompressionPropertyKey_MaxKeyFrameInterval, (__bridge CFNumberRef)@(s.fps));
                set(kVTCompressionPropertyKey_MaxKeyFrameIntervalDuration, (__bridge CFNumberRef)@1.0);
                set(kVTCompressionPropertyKey_ColorPrimaries, kCVImageBufferColorPrimaries_ITU_R_709_2);
                set(kVTCompressionPropertyKey_TransferFunction, kCVImageBufferTransferFunction_ITU_R_709_2);
                set(kVTCompressionPropertyKey_YCbCrMatrix, kCVImageBufferYCbCrMatrix_ITU_R_709_2);
                st = VTCompressionSessionPrepareToEncodeFrames(session_);
                if (st != noErr) { why = failed("starting the encoder", st); close(); return false; }
                format.codec = VideoCodec::H264;
                format.width = s.width;
                format.height = s.height;
                format.fps = s.fps;
                format.config.clear();
                hardware = true;
#if TARGET_OS_SIMULATOR
                hardware = false;
#elif !TARGET_OS_IPHONE
                CFTypeRef is = nullptr;
                if (VTSessionCopyProperty(session_, kVTCompressionPropertyKey_UsingHardwareAcceleratedVideoEncoder, nullptr, &is) == noErr && is)
                {
                    hardware = CFEqual(is, kCFBooleanTrue);
                    CFRelease(is);
                }
                if (s.choice == Software && hardware) { why = "this Mac has no software encoder"; close(); return false; }
#endif
                name = hardware ? "VideoToolbox H.264 (hardware)" : "VideoToolbox H.264 (software)";
                return true;
            }

            bool encode(const Frame& f, std::string& why) override
            {
                const OSStatus e = error_.exchange(noErr);
                if (e != noErr) { why = failed("the encoder", e); return false; }
                CFDictionaryRef extra = nullptr;
                if (f.key) extra = (__bridge CFDictionaryRef)@{(__bridge NSString*)kVTEncodeFrameOptionKey_ForceKeyFrame: @YES};
                const OSStatus st = VTCompressionSessionEncodeFrame(session_, static_cast<CVPixelBufferRef>(f.system), CMTimeMake(f.pts, 1000000), CMTimeMake(1000000 / format.fps, 1000000), extra, nullptr, nullptr);
                if (st != noErr) { why = failed("encoding a picture", st); return false; }
                return true;
            }
            bool flush(std::string& why) override
            {
                const OSStatus st = VTCompressionSessionCompleteFrames(session_, kCMTimeInvalid);
                if (st != noErr) { why = failed("ending the encoder", st); return false; }
                return true;
            }

        private:
            void set(CFStringRef key, CFTypeRef value) { (void)VTSessionSetProperty(session_, key, value); }
            void close()
            {
                if (!session_) return;
                VTCompressionSessionInvalidate(session_);
                CFRelease(session_);
                session_ = nullptr;
            }

            static void packet(void* me, void*, OSStatus status, VTEncodeInfoFlags flags, CMSampleBufferRef s)
            {
                VtVideo& v = *static_cast<VtVideo*>(me);
                if (status != noErr) { v.error_ = status; return; }
                if (!s || (flags & kVTEncodeInfo_FrameDropped) || !CMSampleBufferDataIsReady(s)) return;
                Packet p;
                p.key = true;
                if (CFArrayRef a = CMSampleBufferGetSampleAttachmentsArray(s, false))
                    if (CFArrayGetCount(a) > 0)
                    {
                        const auto d = static_cast<CFDictionaryRef>(CFArrayGetValueAtIndex(a, 0));
                        CFBooleanRef no = nullptr;
                        if (CFDictionaryGetValueIfPresent(d, kCMSampleAttachmentKey_NotSync, reinterpret_cast<const void**>(&no))) p.key = !CFBooleanGetValue(no);
                    }
                if (v.format.config.empty())
                {
                    const CMFormatDescriptionRef f = CMSampleBufferGetFormatDescription(s);
                    std::vector<std::uint8_t> set[2];
                    for (int i = 0; i < 2; ++i)
                    {
                        const std::uint8_t* b = nullptr;
                        size_t n = 0;
                        if (f && CMVideoFormatDescriptionGetH264ParameterSetAtIndex(f, static_cast<size_t>(i), &b, &n, nullptr, nullptr) == noErr) set[i].assign(b, b + n);
                    }
                    if (set[0].empty()) return;
                    v.format.config = make_avcc(set[0], set[1]);
                }
                const CMBlockBufferRef b = CMSampleBufferGetDataBuffer(s);
                if (!b) return;
                p.data.resize(CMBlockBufferGetDataLength(b));
                if (CMBlockBufferCopyDataBytes(b, 0, p.data.size(), p.data.data()) != noErr) return;
                const CMTime t = CMSampleBufferGetPresentationTimeStamp(s);
                p.pts = t.timescale == 1000000 ? t.value : static_cast<std::int64_t>(CMTimeGetSeconds(t) * 1e6 + 0.5);
                v.sink(std::move(p));
            }

            VTCompressionSessionRef session_ = nullptr;
            std::atomic<OSStatus> error_{noErr};
        };

        class AtSound final : public SoundEncoder
        {
        public:
            ~AtSound() override { if (converter_) AudioConverterDispose(converter_); }
            bool open(std::string& why) override
            {
                AudioStreamBasicDescription in{}, out{};
                in.mSampleRate = out.mSampleRate = kSoundRate;
                in.mFormatID = kAudioFormatLinearPCM;
                in.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
                in.mBytesPerPacket = in.mBytesPerFrame = 8;
                in.mFramesPerPacket = 1;
                in.mChannelsPerFrame = out.mChannelsPerFrame = 2;
                in.mBitsPerChannel = 32;
                out.mFormatID = kAudioFormatMPEG4AAC;
                out.mFramesPerPacket = 1024;
                const OSStatus st = AudioConverterNew(&in, &out, &converter_);
                if (st != noErr) { converter_ = nullptr; why = failed("making the AAC encoder", st); return false; }
                UInt32 rate = 128000, size = sizeof rate;
                (void)AudioConverterSetProperty(converter_, kAudioConverterEncodeBitRate, size, &rate);
                AudioConverterPrimeInfo prime{};
                size = sizeof prime;
                format.priming = 2112;
                if (AudioConverterGetProperty(converter_, kAudioConverterPrimeInfo, &size, &prime) == noErr && prime.leadingFrames > 0) format.priming = static_cast<int>(prime.leadingFrames);
                UInt32 most = 0;
                size = sizeof most;
                if (AudioConverterGetProperty(converter_, kAudioConverterPropertyMaximumOutputPacketSize, &size, &most) != noErr || most == 0) most = 2048;
                buffer_.resize(most);
                format.codec = SoundCodec::Aac;
                format.config = {0x11, 0x90};    // AAC-LC, 48000, stereo
                format.frame = 1024;
                format.bitrate = 128000;
                return true;
            }
            bool encode(const float* stereo, std::int64_t pts, std::string& why) override
            {
                if (next_ < 0) next_ = pts;
                data_ = stereo;
                return run(why);
            }
            bool flush(std::string& why) override
            {
                end_ = true;
                return run(why);
            }

        private:
            static constexpr OSStatus kLater = 'late';
            static OSStatus feed(AudioConverterRef, UInt32* packets, AudioBufferList* list, AudioStreamPacketDescription**, void* me)
            {
                AtSound& s = *static_cast<AtSound*>(me);
                if (!s.data_)
                {
                    *packets = 0;
                    return s.end_ ? noErr : kLater;
                }
                list->mNumberBuffers = 1;
                list->mBuffers[0].mNumberChannels = 2;
                list->mBuffers[0].mDataByteSize = 1024 * 8;
                list->mBuffers[0].mData = const_cast<float*>(s.data_);
                *packets = 1024;
                s.data_ = nullptr;
                return noErr;
            }
            bool run(std::string& why)
            {
                for (;;)
                {
                    AudioBufferList out{};
                    out.mNumberBuffers = 1;
                    out.mBuffers[0].mNumberChannels = 2;
                    out.mBuffers[0].mDataByteSize = static_cast<UInt32>(buffer_.size());
                    out.mBuffers[0].mData = buffer_.data();
                    AudioStreamPacketDescription d{};
                    UInt32 n = 1;
                    const OSStatus st = AudioConverterFillComplexBuffer(converter_, &AtSound::feed, this, &n, &out, &d);
                    if (st != noErr && st != kLater) { why = failed("the AAC encoder", st); return false; }
                    if (n == 0) return true;
                    Packet p;
                    p.data.assign(buffer_.data() + d.mStartOffset, buffer_.data() + d.mStartOffset + d.mDataByteSize);
                    p.pts = next_;
                    next_ += 1024;
                    sink(std::move(p));
                    if (st == kLater) return true;
                }
            }
            AudioConverterRef converter_ = nullptr;
            std::vector<std::uint8_t> buffer_;
            const float* data_ = nullptr;
            bool end_ = false;
            std::int64_t next_ = -1;
        };
    }

    std::unique_ptr<VideoEncoder> platform::video_encoder() { return std::make_unique<VtVideo>(); }
    std::unique_ptr<SoundEncoder> platform::sound_encoder() { return std::make_unique<AtSound>(); }
}
