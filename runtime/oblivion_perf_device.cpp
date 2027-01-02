#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_perf_internal.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/resource.h>
#include <unistd.h>

namespace oblivion_perf {
namespace {
using U = unsigned long long;
// SELinux varies by firmware. An inaccessible counter is never reported as 0.
bool read_line(const char *path, char *out, size_t size) {
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    auto n = read(fd, out, size - 1);
    close(fd);
    if (n <= 0) return false;
    out[n] = 0;
    out[strcspn(out, "\r\n")] = 0;
    return true;
}
long number(const char *path) {
    char buf[64], *end;
    if (!read_line(path, buf, sizeof buf)) return -1;
    auto value = strtol(buf,&end,10);
    return end == buf ? -1 : value;
}

struct Task {
    int tid;
    U start, ticks, run, wait, slices;
};
void tasks(FILE *f, uint64_t now) {
    static std::array<Task,256> prior{}, next{};
    static size_t nprev;
    static uint64_t last;
    static const long hz = sysconf(_SC_CLK_TCK);
    DIR *d = opendir("/proc/self/task");
    if (!d) return;
    size_t n = 0;
    char path[96], line[1024], sched[192];
    fprintf(f, "{\"threads\":%llu,\"dt\":%llu,\"format\":\"tid,name,state,last_cpu,cpu_pct,run_us,runnable_wait_us,slices\",\"tasks\":[",
            U(now), U(last ? now - last : 0));
    while (auto entry = readdir(d)) {
        int tid = atoi(entry->d_name);
        if (!tid || n >= next.size()) continue;
        snprintf(path,sizeof path,"/proc/self/task/%d/stat",tid);
        if (!read_line(path,line,sizeof line)) continue;
        char *name = strchr(line,'('), *end = strrchr(line,')');
        if (!name || !end || end <= name || !end[1]) continue;
        *end = 0;
        int core = -1;
        char *p = end+2;
        Task cur{tid};
        for (int i = 3; p && *p && i <= 39; ++i) {
            if (i == 14 || i == 15) cur.ticks += strtoull(p,nullptr,10);
            if (i == 22) cur.start = strtoull(p,nullptr,10);
            if (i == 39) core = atoi(p);
            p = strchr(p,' ');
            if (p) ++p;
        }
        snprintf(path,sizeof path,"/proc/self/task/%d/schedstat",tid);
        bool hasSched = read_line(path,sched,sizeof sched) &&
                sscanf(sched,"%llu %llu %llu",&cur.run,&cur.wait,&cur.slices) == 3;
        const Task *old = nullptr;
        for (size_t j=0; j<nprev; ++j)
            if (prior[j].tid == tid && prior[j].start == cur.start) { old = &prior[j]; break; }
        if (n) fputc(',',f);
        next[n++] = cur;
        fprintf(f,"[%d,",tid);
        write_text(f,name+1);
        fprintf(f,",\"%c\",%d,",end[2],core);
        if (!old || last >= now || cur.ticks < old->ticks) fputs("null,null,null,null]",f);
        else if (hasSched && old->run && cur.run >= old->run && cur.wait >= old->wait && cur.slices >= old->slices) {
            U ns = cur.run - old->run;
            fprintf(f,"%.2f,%llu,%llu,%llu]",ns / (10.*(now-last)), ns/1000,
                    (cur.wait-old->wait)/1000, cur.slices-old->slices);
        } else fprintf(f,"%.2f,null,null,null]",(cur.ticks-old->ticks)*1e8/hz/(now-last));
    }
    closedir(d);
    fputs("]}\n",f);
    nprev = n;
    std::copy_n(next.begin(),n,prior.begin());
    last = now;
}

void cores(FILE *f) {
    struct Ticks { U total, idle; };
    static Ticks prev[64]{};
    Ticks cur[64]{};
    static const int n = std::clamp<int>(sysconf(_SC_NPROCESSORS_CONF),1,64);
    if (FILE *stats = fopen("/proc/stat","r")) {
        char line[512];
        while (fgets(line,sizeof line,stats) && !strncmp(line,"cpu",3)) {
            if (line[3] < '0' || line[3] > '9') continue;
            unsigned id;
            U a,b,c,d,e,g,h,i;
            if (sscanf(line,"cpu%u %llu %llu %llu %llu %llu %llu %llu %llu",
                    &id,&a,&b,&c,&d,&e,&g,&h,&i) == 9 && id < 64)
                cur[id] = {a+b+c+d+e+g+h+i,d+e};
        }
        fclose(stats);
    }
    fputs(",\"cores_format\":\"id,kHz,max_kHz,busy_pct\",\"cores\":[",f);
    for (int id=0; id<n; ++id) {
        char path[128];
        snprintf(path,sizeof path,"/sys/devices/system/cpu/cpu%d/cpufreq/scaling_cur_freq",id);
        auto khz = number(path);
        snprintf(path,sizeof path,"/sys/devices/system/cpu/cpu%d/cpufreq/scaling_max_freq",id);
        fprintf(f,"%s[%d,%ld,%ld,",id?",":"",id,khz,number(path));
        auto a=prev[id], b=cur[id];
        if (a.total && b.total>a.total && b.idle>=a.idle && b.idle-a.idle<=b.total-a.total)
            fprintf(f,"%.1f]",100. - 100.*(b.idle-a.idle)/(b.total-a.total));
        else fputs("null]",f);
        prev[id] = b;
    }
    fputc(']',f);
}

struct Thermal {
    void *lib = dlopen("libandroid.so",RTLD_NOW | RTLD_LOCAL);
    using Acquire = void *(*)();
    using Get = int (*)(void *);
    using Release = void (*)(void *);
    Acquire acquire = lib ? reinterpret_cast<Acquire>(dlsym(lib,"AThermal_acquireManager")) : nullptr;
    Get status = lib ? reinterpret_cast<Get>(dlsym(lib,"AThermal_getCurrentThermalStatus")) : nullptr;
    Release release = lib ? reinterpret_cast<Release>(dlsym(lib,"AThermal_releaseManager")) : nullptr;
    void *manager = acquire && status && release ? acquire() : nullptr;
    struct Zone { char path[112], name[64]; } zones[20];
    int count = 0;
    Thermal() {
        DIR *d = opendir("/sys/class/thermal");
        if (!d) return;
        while (auto e = readdir(d)) {
            int id;
            if (sscanf(e->d_name,"thermal_zone%d",&id)!=1) continue;
            auto &z=zones[count];
            snprintf(z.path,sizeof z.path,"/sys/class/thermal/thermal_zone%d/type",id);
            if (!read_line(z.path,z.name,sizeof z.name) ||
                !(strcasestr(z.name,"cpu") || strcasestr(z.name,"gpu") ||
                  strcasestr(z.name,"skin") || strcasestr(z.name,"soc"))) continue;
            snprintf(z.path,sizeof z.path,"/sys/class/thermal/thermal_zone%d/temp",id);
            if (number(z.path)>=0 && ++count==20) break;
        }
        closedir(d);
    }
    ~Thermal() {
        if (manager) release(manager);
        if (lib) dlclose(lib);
    }
};
}

void write_system(FILE *f, uint64_t now) {
    static Thermal thermal;
    static uint64_t lastTemp;
    tasks(f,now);
    struct rusage u{};
    getrusage(RUSAGE_SELF,&u);
    char mem[160];
    long resident=-1;
    if (read_line("/proc/self/statm",mem,sizeof mem) && sscanf(mem,"%*d %ld",&resident)==1)
        resident *= sysconf(_SC_PAGESIZE)/1024;
    long gpu = number("/sys/class/kgsl/kgsl-3d0/gpuclk");
    if (gpu<0) gpu = number("/sys/class/kgsl/kgsl-3d0/devfreq/cur_freq");
    fprintf(f,"{\"system\":%llu,\"rss_kib\":%ld,\"maxrss_kib\":%ld,\"faults\":[%ld,%ld],"
            "\"switches\":[%ld,%ld],\"gpu_hz\":%ld,\"gpu_busy_pct\":%ld",
            U(now),resident,u.ru_maxrss,u.ru_minflt,u.ru_majflt,u.ru_nvcsw,u.ru_nivcsw,
            gpu,number("/sys/class/kgsl/kgsl-3d0/gpu_busy_percentage"));
    cores(f);
    if (!lastTemp || now-lastTemp>=3000000) {
        lastTemp=now;
        fprintf(f,",\"thermal_status\":%d,\"battery_deci_c\":%ld,\"thermal_raw\":[",
                thermal.manager ? thermal.status(thermal.manager) : -1,
                number("/sys/class/power_supply/battery/temp"));
        for (int i=0; i<thermal.count; ++i) {
            if (i) fputc(',',f);
            fputc('[',f);
            write_text(f,thermal.zones[i].name);
            fprintf(f,",%ld]",number(thermal.zones[i].path));
        }
        fputc(']',f);
    }
    fputs("}\n",f);
}
}
#endif
