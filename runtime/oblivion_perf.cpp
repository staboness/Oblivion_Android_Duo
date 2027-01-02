#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_perf_internal.h"
#include "oblivion_frame_stats.h"
#include "oblivion_asset_dirs.h"
#include <android/log.h>
#include <atomic>
#include <jni.h>
#include <cstdlib>
#include <pthread.h>
#include <sys/resource.h>
#include <unistd.h>

extern "C" void duo_dxvk_sink(void (*)(DuoEvent, uint64_t));
int duo_collecting;

namespace {
using namespace oblivion_perf;
using namespace std;
using U = unsigned long long;
struct alignas(64) Metric {
    atomic<uint64_t> count{0}, sum{0}, peak{0};
};
static_assert(atomic<uint64_t>::is_always_lock_free);
Metric metrics[DUO_COUNT];
#define DUO_NAME(id) #id,
const char *const names[] = {DUO_EVENTS(DUO_NAME)};
#undef DUO_NAME

struct Frame {
    uint64_t end, cpu, present, hud, overlay, probe;
    bool sceneChanged;
    Scene scene;
};
// Exactly one writer (primary guest TEB), one low-priority reader.
// A stalled filesystem must never stall Present or grow an unbounded queue.
constexpr unsigned capacity = 1024;
Frame frames[capacity];
alignas(64) atomic<unsigned> head{0};
alignas(64) atomic<unsigned> tail{0};
atomic<unsigned> lost{0};
atomic<bool> stop{false};
pthread_t worker;
char path[1200];
uint64_t started;
int mainTid;
bool created;

void logLine(const char *text) {
    __android_log_write(ANDROID_LOG_INFO, "DuoPerf", text);
    fprintf(stderr, "DuoPerf: %s\n", text);
}

struct Consumer {
    Window window;
    uint64_t prevCPU = 0, cpuSum = 0;
    unsigned hits = 0;
    bool hasScene = false;

    void consume(FILE *f, const Frame &a) {
        if (a.sceneChanged) {
            write_scene(f, a.end, a.scene);
            hasScene = true;
        }
        auto dt = window.previous ? a.end - window.previous : 0;
        auto cpu = prevCPU && a.cpu >= prevCPU ? a.cpu - prevCPU : 0;
        prevCPU = a.cpu;
        if (!dt || dt > 3000000) {
            cpuSum = 0;
            hits = oblivion_asset_dirs_hits();
        } else cpuSum += cpu;
        fprintf(f, "{\"f\":[%llu,%llu,%llu,%llu,%llu,%llu,%llu]}\n", U(a.end),
                U(dt), U(cpu), U(a.present), U(a.hud), U(a.overlay), U(a.probe));
        Report r;
        if (!window.add(a.end, a.present, a.hud, r)) return;
        auto nowHits = oblivion_asset_dirs_hits();
        char line[480];
        snprintf(line, sizeof line, "frames=%u fps=%.2f mean_ms=%.2f max_ms=%.2f low1_fps=%.2f "
            "p50_ms=%.2f p95_ms=%.2f p99_ms=%.2f present_avg_ms=%.3f duo_avg_ms=%.3f "
            "main_cpu_avg_ms=%.2f dir_skips=%u dropped=%u", r.frames, r.fps, r.mean, r.peak,
            r.low1, r.median, r.p95, r.p99, r.present, r.duo, cpuSum/(1000.*r.frames),
            nowHits - hits, lost.load(memory_order_relaxed));
        fprintf(f, "{\"window\":%llu,\"summary\":\"%s\"}\n", U(a.end), line);
        logLine(line);
        hits = nowHits;
        cpuSum = 0;
    }
};

void snapshot(FILE *f, uint64_t t, uint64_t dt, uint64_t overhead, bool scene) {
    fprintf(f, "{\"events\":%llu,\"dt\":%llu,\"writer_cpu\":%llu,\"dropped\":%u",
            U(t), U(dt), U(overhead), lost.load(memory_order_relaxed));
    // Aggregates are approximate around the boundary for concurrent producers.
    for (unsigned i = 0; i < DUO_COUNT; ++i) {
        auto &m = metrics[i];
        auto n = m.count.exchange(0, memory_order_relaxed);
        if (!n) continue;
        auto total = m.sum.exchange(0, memory_order_relaxed);
        auto peak = m.peak.exchange(0, memory_order_relaxed);
        fprintf(f, ",\"%s\":[%llu,%llu,%llu]", names[i], U(n), U(total), U(peak));
    }
    fputs("}\n", f);
    write_system(f,t);
    write_cpu_samples(f,t,scene);
    fflush(f);
}

void *record(void *) {
    pthread_setname_np(pthread_self(), "DuoPerf");
    setpriority(PRIO_PROCESS, 0, 10);
    auto prev = started, lastCPU = duo_clock(CLOCK_THREAD_CPUTIME_ID);
    FILE *f = fopen(path, "w");
    if (!f) {
        logLine("cannot open session log");
        __atomic_store_n(&duo_collecting, 0, __ATOMIC_RELAXED);
        return nullptr;
    }
    setvbuf(f, nullptr, _IOFBF, 32768);
    const char* limit = getenv("DXVK_FRAME_RATE");
    fprintf(f, "{\"duoperf\":\"0.5.3\",\"start\":%llu,\"boot_us\":%llu,\"tid\":%d,\"frame_limit\":%d,"
        "\"clock\":\"monotonic_us\",\"f\":\"end,interval,main_cpu,present,duo,overlay,probe\","
        "\"events_format\":\"count,sum,max (us unless named)\",\"scene_text\":\"game bytes as U+00xx\","
        "\"combat\":\"-1 unknown,0 no,1 yes\",\"modes\":[\"off\",\"live\",\"live_no_native\",\"pause\"]}\n",
        U(started), U(duo_clock(CLOCK_BOOTTIME)), mainTid, limit ? atoi(limit) : 0);
    logLine("recording port/duoperf-*.jsonl");
    Consumer consumer;
    for (;;) {
        bool done = stop.load(memory_order_acquire);
        unsigned i = tail.load(memory_order_relaxed), limit = head.load(memory_order_acquire);
        for (; i != limit; ++i) consumer.consume(f, frames[i % capacity]);
        tail.store(i, memory_order_release);
        uint64_t now = duo_clock(CLOCK_MONOTONIC);
        if (now - prev >= 1000000 || done) {
            uint64_t cpu = duo_clock(CLOCK_THREAD_CPUTIME_ID);
            snapshot(f, now, now - prev, cpu - lastCPU, consumer.hasScene);
            lastCPU = cpu;
            prev = now;
            if (ferror(f) || ftello(f) >= 64 * 1024 * 1024) {
                logLine("recording stopped at size limit or write error");
                __atomic_store_n(&duo_collecting, 0, __ATOMIC_RELAXED);
                break;
            }
        }
        if (done) break;
        usleep(200000);
    }
    fclose(f);
    return nullptr;
}
}

void oblivion_perf::write_text(FILE *f, const char *s) {
    fputc('"', f);
    for (; *s; ++s) {
        unsigned char c = *s;
        if (c < 32 || c >= 127 || c == '"' || c == '\\') fprintf(f, "\\u%04x", c);
        else fputc(c, f);
    }
    fputc('"', f);
}

void duo_event(DuoEvent id, uint64_t value) {
    auto &m = metrics[id];
    m.sum.fetch_add(value, memory_order_relaxed);
    auto max = m.peak.load(memory_order_relaxed);
    while (value > max && !m.peak.compare_exchange_weak(max, value, memory_order_relaxed)) {}
    m.count.fetch_add(1, memory_order_relaxed);
}
void duo_io(uint64_t start, int64_t bytes, int bsa) {
    if (!start) return;
    duo_elapsed(bytes < 0 ? DUO_read_failed : DUO_read, start);
    if (bytes >= 0) duo_event(bsa ? DUO_bsa_read_bytes : DUO_read_bytes, bytes);
}

void duo_frame(uint64_t end, uint64_t present, uint64_t hud, uint64_t overlay) {
    static uint64_t nextScene;
    unsigned h = head.load(memory_order_relaxed);
    if (h - tail.load(memory_order_acquire) >= capacity) {
        lost.fetch_add(1, memory_order_relaxed);
        return;
    }
    auto &a = frames[h % capacity];
    a.end = end;
    a.cpu = duo_clock(CLOCK_THREAD_CPUTIME_ID);
    a.present = present;
    a.hud = hud;
    a.overlay = overlay;
    a.sceneChanged = end >= nextScene;
    if (a.sceneChanged) {
        a.scene = capture_scene(end);
        nextScene = end + 250000;
    }
    a.probe = duo_clock(CLOCK_MONOTONIC) - end;
    head.store(h+1, memory_order_release);
}

extern "C" JNIEXPORT void JNICALL
Java_com_tj_oblivion_OblivionHud_postTime(JNIEnv *, jclass, jboolean journal, jlong ns) {
    if (ns >= 0) duo_value(journal ? DUO_journal_post : DUO_hud_post, ns / 1000);
}
void duo_perf_start(const char *dir) {
    if (created) return;
    started = duo_clock(CLOCK_MONOTONIC);
    mainTid = gettid();
    snprintf(path, sizeof path, "%s/duoperf-%lld-%d.jsonl", dir, (long long)time(nullptr), getpid());
    __atomic_store_n(&duo_collecting, 1, __ATOMIC_RELAXED);
    if (pthread_create(&worker, nullptr, record, nullptr)) {
        __atomic_store_n(&duo_collecting, 0, __ATOMIC_RELAXED);
        logLine("cannot start writer");
        return;
    }
    created = true;
    duo_dxvk_sink(duo_event);
    atexit(duo_perf_stop);
}
void duo_perf_stop() {
    if (!created || stop.exchange(true)) return;
    duo_dxvk_sink(nullptr);
    __atomic_store_n(&duo_collecting, 0, __ATOMIC_RELAXED);
    pthread_join(worker, nullptr);
}
#endif
