#pragma once
#include "oblivion_prompt_layout.h"

namespace oblivion_menu {
// The native wheel does its own polar hit test, both on hover and on click.
// Use its actual annulus in XML coordinates, without touching rewards, NPC
// disposition, timers or the engine's turn/rotation state.
struct Wheel {
    uint32_t tile = 0;
    float x = 0, y = 0;
    bool available = false;

    static bool active(uint32_t root) {
        using namespace oblivion_ui;
        auto menu = menu_object(root);
        return guest_range(menu, 0xEC) && M32(menu) == 0xA6D0CC && M32(menu + 0x28) == 2;
    }

    static Wheel at(uint32_t root, uint32_t tile, unsigned direction) {
        using namespace oblivion_ui;
        if (!tile || !active(root) || direction < 1 || direction > 4) return {};
        auto menu = menu_object(root);
        auto [w, h] = oblivion_prompt::Canvas::current();
        float outer = M32(menu + 0xDC), inner = M32(menu + 0xE8);
        if (!(inner < outer && outer < h)) return {};
        float radius = (outer + inner) * .5f;
        float cx = M32(menu + 0xE0), cy = M32(menu + 0xE4);
        if (direction == 1) cy -= radius;
        if (direction == 2) cy += radius;
        if (direction == 3) cx += radius;
        if (direction == 4) cx -= radius;
        if (!(cx > 0 && cy > 0 && cx < w && cy < h)) return {};
        // Game stores sectors clockwise, beginning with the upper wedge.
        constexpr unsigned sector[] = {0, 0, 2, 1, 3};
        return {tile, cx, cy, !M8(menu + 0x38 + 0x14 * sector[direction])};
    }
};
}
