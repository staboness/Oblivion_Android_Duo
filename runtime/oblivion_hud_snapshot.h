#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

namespace oblivion_hud {
struct Snapshot {
    // Three current/max vitals, bearing, charge pair, layout, Activate button.
    std::array<float, 11> values{};
    std::array<float, 2> reticle{};
    // Weapon and spell name/icon pairs, timed effects JSON, interaction verb, quest bearings.
    std::array<std::string, 7> fields;
};

// Keep individual timestamps so a slower UI thread can skip multiple samples
// without losing a change that only occurred in the first of them.
struct Changes {
    std::array<int64_t, 7> fields{};
    int64_t web = 0;

    void record(int64_t version, const Snapshot &before, const Snapshot &next, bool reset) {
        if (reset || !std::equal(before.values.begin(), before.values.begin()+9, next.values.begin()))
            web = version;
        for (size_t i = 0; i < fields.size(); ++i) {
            if (!reset && before.fields[i] == next.fields[i]) continue;
            fields[i] = version;
            if (i != 5) web = version;
        }
    }

    unsigned copy_since(int64_t previous, const Snapshot &src, Snapshot &out) const {
        unsigned changed = 0;
        for (size_t i = 0; i < fields.size(); ++i) {
            if (previous > 0 && fields[i] <= previous) continue;
            out.fields[i] = src.fields[i];
            changed |= 1u << i;
        }
        return changed;
    }
};
}
