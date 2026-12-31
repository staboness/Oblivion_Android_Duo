#pragma once
#include <cstdint>
#include <string>

namespace oblivion_journal {
// Byte offsets into the canonical snapshot, never guest addresses. A client
// that missed a static change or lacks the delta API always gets the full map.
struct MapMotion {
    size_t start = 0, end = 0, index = 0;
    int64_t base = 0;
    std::string delta;

    void compare(const MapMotion &old, const std::string &before,
                 const std::string &next, int64_t revision) {
        base = revision;
        delta.clear();
        if (!start || start != old.start || index != old.index || end <= start ||
                old.end > before.size() || end > next.size() ||
                next.compare(0, start, before, 0, start) ||
                next.compare(end, std::string::npos, before, old.end, std::string::npos)) return;
        base = old.base;
        delta = "{\"movePlayer\":" + std::to_string(index) + "," +
                next.substr(start, end - start) + "}";
    }

    bool usable(int64_t previous) const {
        return previous >= base && !delta.empty();
    }
};

// Do not rebuild either native map for a pure camera turn. The HUD heading
// drives rotation independently. Periodic sampling still picks up moving goals.
struct MapSampler {
    uint32_t last = 0;
    float x = 0, y = 0;
    bool due(uint32_t now, float px, float py, bool force) {
        if (!force && now - last < 3000 && px == x && py == y) return false;
        last = now;
        x = px;
        y = py;
        return true;
    }
};
}
