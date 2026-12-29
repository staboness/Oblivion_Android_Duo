#pragma once
#include <cstdint>
#include <string>

namespace oblivion_hud {
// Guest thread only. No guest pointers leave this call.
std::string positive_effects(uint32_t player);
}
