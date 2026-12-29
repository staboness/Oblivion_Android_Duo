#pragma once
#include "oblivion_ui.h"
#include <array>

namespace oblivion_menu {
// Pairs of viewport-relative centres for confirm, back and secondary.
// A missing button is (0,0). Never export guest tile pointers to Android.
using Hints = std::array<float, 6>;
Hints frame(CPU *cpu);
bool hide_cursor();
}
