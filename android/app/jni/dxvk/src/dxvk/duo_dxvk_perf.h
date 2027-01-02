#pragma once
#include "oblivion_perf.h"
#include <atomic>
#include <chrono>

// libmain installs the sink once before the Vulkan device is created.
using DuoSink = void (*)(DuoEvent, uint64_t);
extern "C" __attribute__((visibility("default"))) void duo_dxvk_sink(DuoSink sink);

namespace dxvk::perf {
inline std::atomic<DuoSink> sink{nullptr};
inline DuoSink active() { return sink.load(std::memory_order_relaxed); }
struct Timer {
  using Clock = std::chrono::steady_clock;
  const DuoEvent id;
  DuoSink const emit = active();
  Clock::time_point const start = emit ? Clock::now() : Clock::time_point{};
  ~Timer() {
    if (emit) emit(id, std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count());
  }
};
}
