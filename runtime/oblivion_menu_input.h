#pragma once
#include "oblivion_ui.h"
#include <array>

namespace oblivion_menu {
// Pairs of viewport-relative centres for confirm, back and secondary.
// A missing button is (0,0). Never export guest tile pointers to Android.
// While editing a pad profile slots 6..12 are the 1-based row,
// horizontal/vertical speed, dead zone, invert flag, run threshold and error.
// The remaining three pairs are left shoulder, right shoulder and tertiary.
enum Slot : unsigned { Accept, Cancel, Extra, LeftShoulder, RightShoulder, Other, SlotCount };
constexpr unsigned hint_index(unsigned slot) { return 2 * slot + (slot >= LeftShoulder ? 7 : 0); }
using Hints = std::array<float, hint_index(SlotCount)>;
Hints frame(CPU *cpu);
bool hide_cursor();
}
