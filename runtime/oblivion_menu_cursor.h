#pragma once
#include "oblivion_prompt_layout.h"

namespace oblivion_menu {
// Both native mini-games hit-test in centered, Y-up menu coordinates.
struct MenuCursor {
    uint32_t owner = 0;
    float saved_x = 0, saved_y = 0;

    void release(bool pointer = false) {
        // Never overwrite a real pointer movement or a replacement manager.
        if (owner && !pointer && owner == M32(oblivion_ui::interface_manager)) {
            MF32(owner + 0x20) = saved_x;
            MF32(owner + 0x28) = saved_y;
        }
        *this = {};
    }

    void aim(float x, float y) {
        auto manager = M32(oblivion_ui::interface_manager);
        if (!oblivion_ui::guest_range(manager, 0x134)) return;
        if (manager != owner) {
            owner = manager;
            saved_x = MF32(manager + 0x20);
            saved_y = MF32(manager + 0x28);
        }
        auto [w, h] = oblivion_prompt::Canvas::current();
        if (!(x > 0 && x < w && y > 0 && y < h)) return;
        MF32(manager + 0x20) = x - w * .5f;
        MF32(manager + 0x28) = h * .5f - y;
    }
};
}
