// GMGameplayClips on Mac and iPhone: the game's own sound, and no other program's. GameMaker gives the system a function that fills
// its sound buffers (AudioUnitSetProperty, kAudioUnitProperty_SetRenderCallback). The extension puts itself in between: it calls the
// function and copies what it made. No permission, no microphone, no private functions of the system.
//   iPhone: the extension is linked into the game, so its AudioUnitSetProperty is the one the game calls.
//   Mac: the game's table of functions from other libraries is changed when the extension is loaded, before the sound starts.
#include "core/gc_tap.h"

#import <AudioToolbox/AudioToolbox.h>
#import <TargetConditionals.h>

#include <atomic>
#include <cstring>
#include <dlfcn.h>
#if !TARGET_OS_IPHONE
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <mach/mach.h>
#endif

namespace gmgc
{
    namespace
    {
        using SetProperty = OSStatus (*)(AudioUnit, AudioUnitPropertyID, AudioUnitScope, AudioUnitElement, const void*, UInt32);
        SetProperty real()
        {
            static const SetProperty f = [] {
                void* lib = dlopen("/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox", RTLD_LAZY | RTLD_LOCAL);
                return lib ? reinterpret_cast<SetProperty>(dlsym(lib, "AudioUnitSetProperty")) : nullptr;
            }();
            return f;
        }

        struct Wrapped
        {
            std::atomic<AudioUnit> unit{nullptr};
            AURenderCallbackStruct own{};
            std::atomic<int> rate{0}, channels{0};
            std::atomic<bool> planar{false}, whole{false}, known{false};
        };
        Wrapped g_units[8];

        void look(Wrapped& w)
        {
            AudioStreamBasicDescription d{};
            UInt32 size = sizeof d;
            if (AudioUnitGetProperty(w.unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &d, &size) != noErr) return;
            w.rate = static_cast<int>(d.mSampleRate);
            w.channels = static_cast<int>(d.mChannelsPerFrame);
            w.planar = (d.mFormatFlags & kAudioFormatFlagIsNonInterleaved) != 0;
            w.whole = !(d.mFormatFlags & kAudioFormatFlagIsFloat) && d.mBitsPerChannel == 16;
            w.known = (d.mFormatFlags & kAudioFormatFlagIsFloat && d.mBitsPerChannel == 32) || w.whole;
        }

        OSStatus render(void* me, AudioUnitRenderActionFlags* flags, const AudioTimeStamp* time, UInt32 bus, UInt32 frames, AudioBufferList* io)
        {
            Wrapped& w = *static_cast<Wrapped*>(me);
            const std::int64_t now = now_us();
            const OSStatus r = w.own.inputProc(w.own.inputProcRefCon, flags, time, bus, frames, io);
            if (r != noErr || !io || io->mNumberBuffers == 0 || !tap::is_on()) return r;
            if (!w.known) look(w);
            if (!w.known) return r;
            if (w.planar && !w.whole && io->mNumberBuffers > 1)
            {
                const float* two[2] = {static_cast<const float*>(io->mBuffers[0].mData), static_cast<const float*>(io->mBuffers[1].mData)};
                tap::push(two, static_cast<int>(frames), 2, w.rate, tap::Kind::F32Planar, now);
            }
            else tap::push(io->mBuffers[0].mData, static_cast<int>(frames), w.planar ? 1 : w.channels.load(), w.rate, w.whole ? tap::Kind::S16 : tap::Kind::F32, now);
            return r;
        }

        OSStatus set_property(AudioUnit unit, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement element, const void* data, UInt32 size)
        {
            const SetProperty f = real();
            if (!f) return kAudioUnitErr_FailedInitialization;
            const auto* cb = static_cast<const AURenderCallbackStruct*>(data);
            if (id == kAudioUnitProperty_SetRenderCallback && data && size == sizeof(AURenderCallbackStruct) && cb->inputProc)
            {
                Wrapped* w = nullptr;
                for (Wrapped& i : g_units) if (i.unit == unit) w = &i;
                if (!w) for (Wrapped& i : g_units) if (!i.unit) { w = &i; break; }
                if (w && cb->inputProc != static_cast<AURenderCallback>(&render))
                {
                    w->own = *cb;
                    w->unit = unit;
                    w->known = false;
                    const AURenderCallbackStruct mine{&render, w};
                    const OSStatus r = f(unit, id, scope, element, &mine, sizeof mine);
                    if (r == noErr) { tap::ready(); return r; }
                    w->unit = nullptr;
                }
            }
            if (id == kAudioUnitProperty_StreamFormat) for (Wrapped& i : g_units) if (i.unit == unit) i.known = false;
            return f(unit, id, scope, element, data, size);
        }
    }
}

#if TARGET_OS_IPHONE
// The linker takes this one for the whole game: it passes everything on
extern "C" __attribute__((visibility("default"))) OSStatus AudioUnitSetProperty(AudioUnit unit, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement element, const void* data, UInt32 size)
{
    return gmgc::set_property(unit, id, scope, element, data, size);
}
#else
namespace
{
    // Goes through the game program's table of functions that come from libraries
    __attribute__((constructor)) void hook()
    {
        const auto* h = reinterpret_cast<const mach_header_64*>(_dyld_get_image_header(0));
        const intptr_t slide = _dyld_get_image_vmaddr_slide(0);
        if (!h || h->magic != MH_MAGIC_64) return;
        const symtab_command* st = nullptr;
        const dysymtab_command* dt = nullptr;
        const segment_command_64* link = nullptr;
        const auto* first = reinterpret_cast<const load_command*>(h + 1);
        const load_command* c = first;
        for (uint32_t i = 0; i < h->ncmds; ++i, c = reinterpret_cast<const load_command*>(reinterpret_cast<const char*>(c) + c->cmdsize))
        {
            if (c->cmd == LC_SYMTAB) st = reinterpret_cast<const symtab_command*>(c);
            else if (c->cmd == LC_DYSYMTAB) dt = reinterpret_cast<const dysymtab_command*>(c);
            else if (c->cmd == LC_SEGMENT_64 && std::strcmp(reinterpret_cast<const segment_command_64*>(c)->segname, SEG_LINKEDIT) == 0) link = reinterpret_cast<const segment_command_64*>(c);
        }
        if (!st || !dt || !link || !dt->nindirectsyms) return;
        const char* base = reinterpret_cast<const char*>(slide + static_cast<intptr_t>(link->vmaddr - link->fileoff));
        const auto* symbols = reinterpret_cast<const nlist_64*>(base + st->symoff);
        const char* names = base + st->stroff;
        const auto* indirect = reinterpret_cast<const uint32_t*>(base + dt->indirectsymoff);
        c = first;
        for (uint32_t i = 0; i < h->ncmds; ++i, c = reinterpret_cast<const load_command*>(reinterpret_cast<const char*>(c) + c->cmdsize))
        {
            if (c->cmd != LC_SEGMENT_64) continue;
            const auto* seg = reinterpret_cast<const segment_command_64*>(c);
            const auto* sec = reinterpret_cast<const section_64*>(seg + 1);
            for (uint32_t k = 0; k < seg->nsects; ++k, ++sec)
            {
                const uint32_t type = sec->flags & SECTION_TYPE;
                if (type != S_LAZY_SYMBOL_POINTERS && type != S_NON_LAZY_SYMBOL_POINTERS) continue;
                void** slot = reinterpret_cast<void**>(slide + static_cast<intptr_t>(sec->addr));
                for (uint64_t n = 0; n < sec->size / sizeof(void*); ++n)
                {
                    const uint32_t s = indirect[sec->reserved1 + n];
                    if (s & (INDIRECT_SYMBOL_ABS | INDIRECT_SYMBOL_LOCAL) || s >= st->nsyms) continue;
                    if (std::strcmp(names + symbols[s].n_un.n_strx, "_AudioUnitSetProperty") != 0) continue;
                    const vm_address_t page = reinterpret_cast<vm_address_t>(slot + n) & ~(vm_page_size - 1);
                    if (vm_protect(mach_task_self(), page, vm_page_size, false, VM_PROT_READ | VM_PROT_WRITE | VM_PROT_COPY) != KERN_SUCCESS) continue;
                    slot[n] = reinterpret_cast<void*>(&gmgc::set_property);
                    if (std::strncmp(sec->segname, "__DATA_CONST", 16) == 0) (void)vm_protect(mach_task_self(), page, vm_page_size, false, VM_PROT_READ);
                }
            }
        }
    }
}
#endif

namespace gmgc
{
    std::unique_ptr<SoundSource> platform::sound_source() { return tap::source(); }
}
