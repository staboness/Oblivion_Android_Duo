#pragma once
#include "oblivion_ui.h"
#include <array>

namespace oblivion_menu {
// Pairs of viewport-relative centres for confirm, back and secondary.
// A missing button is (0,0). Never export guest tile pointers to Android.
// While editing a pad profile the last seven values are the 1-based row,
// horizontal/vertical speed, dead zone, invert flag, run threshold and error.
using Hints = std::array<float, 13>;
Hints frame(CPU *cpu);
bool hide_cursor();
}
