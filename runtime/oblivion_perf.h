#pragma once
#include <stdint.h>

// Event values are wall microseconds unless the unit is part of the name.
// Kept in one table for the runtime, DXVK callback and file schema.
#define DUO_EVENTS(X) \
    X(guest_alloc_bytes) X(guest_free_bytes) X(guest_alloc_fail_bytes) \
    X(open) X(open_failed) X(read) X(read_bytes) X(read_failed) X(bsa_read_bytes) \
    X(cs_sample_128) X(heap_lock_sample_128) X(wait) X(wait_main) X(wait_timeout) \
    X(mix) X(mix_lock) X(mix_voices) X(mix_over_budget) \
    X(hud_capture) X(hud_bytes) X(hud_copy) X(hud_post) X(journal_post) \
    X(journal_bytes) X(journal_copy) X(map_bytes) X(map_copy) X(journal_frame) \
    X(vk_submit) X(vk_present) X(vk_fence) X(dxvk_wait) X(dxvk_sync) X(dxvk_idle_wait) \
    X(draw_calls) X(dispatches) X(render_passes) X(cmd_lists) \
    X(spirv_compile) X(graphics_pipeline) X(compute_pipeline) \
    X(gpu_exec_sample) X(gpu_query_missed) X(gpu_query_unsupported)

#define DUO_ID(name) DUO_##name,
enum DuoEvent { DUO_EVENTS(DUO_ID) DUO_COUNT };
#undef DUO_ID

#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include <time.h>
#ifdef __cplusplus
extern "C" {
#endif
extern int duo_collecting;
static inline int duo_enabled(void) {
    return __atomic_load_n(&duo_collecting, __ATOMIC_RELAXED);
}
static inline uint64_t duo_clock(clockid_t id) {
    struct timespec ts;
    return clock_gettime(id, &ts) ? 0 : (uint64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}
static inline uint64_t duo_start(void) {
    return duo_enabled() ? duo_clock(CLOCK_MONOTONIC) : 0;
}
void duo_event(enum DuoEvent id, uint64_t value);
static inline void duo_elapsed(enum DuoEvent id, uint64_t start) {
    if (start) duo_event(id, duo_clock(CLOCK_MONOTONIC) - start);
}
static inline void duo_value(enum DuoEvent id, uint64_t value) {
    if (duo_enabled()) duo_event(id, value);
}
static inline uint64_t duo_lock_start(unsigned *sequence) {
    return duo_enabled() && !(++*sequence & 127) ? duo_start() : 0;
}
void duo_io(uint64_t start, int64_t bytes, int bsa);
void duo_perf_start(const char *directory);
void duo_perf_stop(void);
void duo_frame(uint64_t end, uint64_t present, uint64_t hud, uint64_t overlay);
#ifdef __cplusplus
}
#endif
#else
#define duo_enabled() 0
#define duo_start() 0
#define duo_elapsed(...) ((void)0)
#define duo_value(...) ((void)0)
#define duo_lock_start(...) 0
#define duo_io(...) ((void)0)
#define duo_perf_stop() ((void)0)
#endif
