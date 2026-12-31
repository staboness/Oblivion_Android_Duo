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
        if (number(icon, user + 11) != 2 || number(icon, user + 2) == 2 ||
                number(icon, user + 12) == 2) return false;
        float bearing = number(icon, user, -1);
        if (!std::isfinite(bearing) || bearing < 0 || bearing > 360) return false;
        result += result.empty() ? "[" : ",";
        result += std::to_string(int(std::round(bearing)) % 360);
        return result.size() >= 256;
    }, 512);
    if (!result.empty()) result += ']';
    return result;
}
}
