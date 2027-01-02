#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace oblivion_perf {
// Intervals between completed presents, not GPU timestamps. No allocation
// per frame. A long interruption starts a fresh measurement window.
struct Report {
    unsigned frames = 0;
    double fps = 0, median = 0, p95 = 0, p99 = 0, present = 0, duo = 0;
    double mean = 0, peak = 0, low1 = 0;
};

struct Window {
    static constexpr uint64_t duration = 10000000;
    std::array<uint32_t, 2048> samples{};
    uint64_t previous = 0, total = 0, present = 0, duo = 0;
    unsigned count = 0;

    bool add(uint64_t endUs, uint64_t presentUs, uint64_t duoUs, Report &out) {
        uint64_t dt = endUs - previous;
        if (!previous || dt > 3000000) {
            total = present = duo = count = 0;
            previous = endUs;
            return false;
        }
        if (!dt) return false;
        previous = endUs;
        samples[count++] = uint32_t(dt);
        total += dt;
        present += presentUs;
        duo += duoUs;
        if (count < samples.size() && total < duration) return false;
        std::sort(samples.begin(), samples.begin() + count);
        auto percentile = [this](unsigned p) { return samples[(count*p+99)/100-1] / 1000.; };
        out = {count, count*1000000. / total, percentile(50), percentile(95), percentile(99),
                present / (1000.*count), duo / (1000.*count)};
        out.mean = total / (1000. * count);
        out.peak = samples[count - 1] / 1000.;
        const unsigned slow = (count + 99) / 100;
        uint64_t tail = 0;
        for (unsigned i = count - slow; i < count; ++i) tail += samples[i];
        out.low1 = 1000000. * slow / tail;
        total = present = duo = count = 0;
        return true;
    }
};
}
