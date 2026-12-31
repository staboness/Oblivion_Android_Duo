#pragma once
#include "oblivion_ui.h"
#include "oblivion_pad_bindings.h"
#include <array>

namespace oblivion_menu {
// Pairs of viewport-relative centres for confirm, back and secondary.
// A missing button is (0,0). Never export guest tile pointers to Android.
// While editing a pad profile slots 6..12 are the 1-based row,
// horizontal/vertical speed, dead zone, invert flag, run threshold and error.
// After LB/RB/Y come the editor page and the gameplay button assignments.
enum Slot : unsigned { Accept, Cancel, Extra, LeftShoulder, RightShoulder, Other, SlotCount };
constexpr unsigned hint_index(unsigned slot) { return 2 * slot + (slot >= LeftShoulder ? 7 : 0); }
constexpr unsigned editor_page = hint_index(SlotCount);
using Hints = std::array<float, editor_page + 1 + oblivion_pad::ActionCount>;
Hints frame(CPU *cpu);
bool hide_cursor();
void install_lockpick_input();
}
