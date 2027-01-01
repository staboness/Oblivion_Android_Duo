#pragma once
#include "oblivion_ui.h"
#include <cmath>

namespace oblivion_hud {
// The game has already chosen the next door or goal for this cell. Use
// absolute headings before the PC compass clamps distant icons to its edges.
inline std::string quest_bearings(uint32_t compass) {
    using namespace oblivion_ui;
    uint32_t heading = find_tile(compass, "hudmain_compass_heading", 2);
    std::string result;
    children(heading, [&](uint32_t icon) {
        // Quest tiles are pooled. The game sets visible on each use, but
        // user2 may still contain the template default on an active goal.
        if (number(icon, user + 11) != 2 || number(icon, user + 12) == 2) return false;
        const bool unused = number(icon, user + 2) == 2;
        if (number(icon, visible, unused ? 1.f : 2.f) != 2) return false;
        float bearing = number(icon, user, -1);
        if (!std::isfinite(bearing) || bearing < 0 || bearing > 360) return false;
        // The native compass uses user10 for a route through a load door.
        result += result.empty() ? "[[" : ",[";
        result += std::to_string(int(std::round(bearing)) % 360);
        result += number(icon, user + 10) == 2 ? ",true]" : ",false]";
        return result.size() >= 1024;
    }, 512);
    if (!result.empty()) result += ']';
    return result;
}
}
