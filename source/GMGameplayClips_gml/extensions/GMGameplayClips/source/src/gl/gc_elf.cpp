#include "gl/gc_elf.h"

#include <cstdint>
#include <cstring>
#include <elf.h>
#include <link.h>
#include <sys/mman.h>
#include <unistd.h>

namespace gmgc
{
    namespace
    {
        struct Job { const char* library; const char* name; void* mine; void** old; bool done; };

        int visit(dl_phdr_info* info, size_t, void* data)
        {
            Job& job = *static_cast<Job*>(data);
            const char* file = info->dlpi_name ? info->dlpi_name : "";
            if (job.library ? !std::strstr(file, job.library) : *file != 0) return 0;    // the program itself has no name
            const ElfW(Addr) base = info->dlpi_addr;
            const ElfW(Dyn)* d = nullptr;
            for (int i = 0; i < info->dlpi_phnum; ++i)
                if (info->dlpi_phdr[i].p_type == PT_DYNAMIC) d = reinterpret_cast<const ElfW(Dyn)*>(base + info->dlpi_phdr[i].p_vaddr);
            if (!d) return 0;
            const ElfW(Sym)* symbols = nullptr;
            const char* names = nullptr;
            struct Table { ElfW(Addr) at = 0; std::size_t size = 0; } tables[3];    // PLT, RELA, REL
            bool addend = false;
            for (; d->d_tag != DT_NULL; ++d)
            {
                // glibc changes these addresses to real ones, Android's linker leaves them as offsets
                ElfW(Addr) p = d->d_un.d_ptr;
                if (p < base) p += base;
                switch (d->d_tag)
                {
                    case DT_SYMTAB: symbols = reinterpret_cast<const ElfW(Sym)*>(p); break;
                    case DT_STRTAB: names = reinterpret_cast<const char*>(p); break;
                    case DT_JMPREL: tables[0].at = p; break;
                    case DT_PLTRELSZ: tables[0].size = d->d_un.d_val; break;
                    case DT_PLTREL: addend = d->d_un.d_val == DT_RELA; break;
                    case DT_RELA: tables[1].at = p; break;
                    case DT_RELASZ: tables[1].size = d->d_un.d_val; break;
                    case DT_REL: tables[2].at = p; break;
                    case DT_RELSZ: tables[2].size = d->d_un.d_val; break;
                    default: break;
                }
            }
            if (!symbols || !names) return 0;
            for (int t = 0; t < 3; ++t)
            {
                const bool rela = t == 0 ? addend : t == 1;
                const std::size_t step = rela ? sizeof(ElfW(Rela)) : sizeof(ElfW(Rel));
                for (std::size_t i = 0; tables[t].at && i + step <= tables[t].size; i += step)
                {
                    const auto* r = reinterpret_cast<const ElfW(Rel)*>(tables[t].at + i);    // both begin the same way
#if __SIZEOF_POINTER__ == 8
                    const std::size_t s = ELF64_R_SYM(r->r_info);
#else
                    const std::size_t s = ELF32_R_SYM(r->r_info);
#endif
                    if (s == 0 || std::strcmp(names + symbols[s].st_name, job.name) != 0) continue;
                    void** slot = reinterpret_cast<void**>(base + r->r_offset);
                    const std::uintptr_t size = static_cast<std::uintptr_t>(sysconf(_SC_PAGESIZE)), page = reinterpret_cast<std::uintptr_t>(slot) & ~(size - 1);
                    if (mprotect(reinterpret_cast<void*>(page), size, PROT_READ | PROT_WRITE) != 0) continue;
                    if (job.old && !*job.old) *job.old = *slot;
                    __atomic_store_n(slot, job.mine, __ATOMIC_RELEASE);
                    job.done = true;
                }
            }
            return job.done ? 1 : 0;
        }
    }

    bool replace_function(const char* library, const char* name, void* mine, void** old)
    {
        Job job{library, name, mine, old, false};
        (void)dl_iterate_phdr(&visit, &job);
        return job.done;
    }
}
