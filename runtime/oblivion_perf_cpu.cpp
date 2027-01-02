#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_perf_internal.h"
extern "C" {
#include "rt.h"
#include "rt_table.h"
unsigned rt_module_count(unsigned);
unsigned duo_sample_pcs(uintptr_t *, unsigned, unsigned *);
}
#include <algorithm>
#include <cstring>
#include <link.h>
#include <vector>

namespace oblivion_perf {
namespace {
struct Function {
    uintptr_t pc;
    uint32_t guest;
};
struct Library {
    uintptr_t lo, hi, base;
    char name[96];
};
struct Index {
    std::vector<Function> fn;
    std::vector<Library> libs;
    Index() {
        for (unsigned m=0;m<g_nmodules;++m) {
            const auto &mod=g_modules[m];
            auto n=rt_module_count(m);
            for (unsigned i=0;i<n;++i)
                fn.push_back({uintptr_t(mod.table[i].fn),mod.table[i].addr});
        }
        std::sort(fn.begin(),fn.end(),[](auto a,auto b){return a.pc<b.pc;});
        dl_iterate_phdr([](dl_phdr_info *info,size_t,void *arg) {
            const char *path=info->dlpi_name;
            if (!path) return 0;
            const char *sep=strrchr(path,'/');
            for (unsigned i=0;i<info->dlpi_phnum;++i) {
                auto &p=info->dlpi_phdr[i];
                if (p.p_type!=PT_LOAD || !(p.p_flags & PF_X)) continue;
                uintptr_t a=info->dlpi_addr+p.p_vaddr;
                Library lib{a,a+p.p_memsz,info->dlpi_addr};
                snprintf(lib.name,sizeof lib.name,"%s",sep?sep+1:path);
                static_cast<Index *>(arg)->libs.push_back(lib);
            }
            return 0;
        },this);
    }
    void location(uintptr_t pc, char *out, size_t size) const {
        auto it=std::upper_bound(fn.begin(),fn.end(),pc,[](uintptr_t p,Function a){return p<a.pc;});
        if (it!=fn.begin() && it!=fn.end() && pc-(it-1)->pc<131072) {
            snprintf(out,size,"f_%X",(it-1)->guest);
            return;
        }
        for (auto &lib:libs) if (lib.lo<=pc && pc<lib.hi) {
            snprintf(out,size,"%s+%lx",lib.name,(unsigned long)((pc-lib.base)&~255UL));
            return;
        }
        snprintf(out,size,"other");
    }
};
}

void write_cpu_samples(FILE *f,uint64_t t,bool) {
    // Reuse SIGPROF. No dladdr calls or guest callbacks from the sampler.
    static uintptr_t pcs[4096];
    unsigned dropped=0, n=duo_sample_pcs(pcs,4096,&dropped);
    if (!n) return;
    static const Index index;
    unsigned cores[65]{};
    for (unsigned i=0;i<n;++i) {
        ++cores[std::min<unsigned>(64,pcs[i]>>56)];
        pcs[i]&=0x00ffffffffffffffull;
    }
    std::sort(pcs,pcs+n);
    fprintf(f,"{\"cpu_samples\":%llu,\"n\":%u,\"lost\":%u,\"sampled_core\":{",
            (unsigned long long)t,n,dropped);
    bool first=true;
    for (int i=0;i<65;++i) if (cores[i]) {
        fprintf(f,"%s\"%d\":%u", first?"":",",i-1,cores[i]);
        first=false;
    }
    fputs("},\"sites\":[",f);
    char prev[128]{},cur[128];
    unsigned count=0;
    for (unsigned i=0;i<=n;++i) {
        if (i<n) index.location(pcs[i],cur,sizeof cur);
        if (i && (i==n || strcmp(prev,cur))) {
            if (i!=count) fputc(',',f);
            fputc('[',f);
            write_text(f,prev);
            fprintf(f,",%u]",count);
            count=0;
        }
        if (!count && i<n) strcpy(prev,cur);
        ++count;
    }
    fputs("]}\n",f);
}
}
#endif
