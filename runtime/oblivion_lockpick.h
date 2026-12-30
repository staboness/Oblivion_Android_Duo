#pragma once
#include "oblivion_menu_cursor.h"
#include "oblivion_menu_choices.h"

extern "C" void input_mouse_add(float dx, float dy);

namespace oblivion_menu {
// TES4 checks five equal horizontal input bands, while the actual pin
// centres are much closer together. Never change any pin or success state.
struct Lockpick {
    static constexpr int count = 5;
    uint32_t panel = 0;
    int pin = -1;
    float pin_x = 0, pin_y = 0;
    oblivion_prompt::Box box{};

    static bool supported(uint32_t root) {
        auto menu = oblivion_ui::menu_object(root);
        return oblivion_ui::guest_range(menu, 0x180) && M32(menu) == 0xA6C73C &&
               M32(0xA6C73C + 2 * 4) == 0x5B0A00;
    }

    static Lockpick read(uint32_t root, uint32_t background) {
        using namespace oblivion_ui;
        if (!background || !supported(root)) return {};
        auto box = oblivion_prompt::bounds(background, root);
        if (!(box.w > 0 && box.h > 0)) return {};
        auto menu = menu_object(root);
        auto pin = M32(menu + 0x160);
        if (pin >= count) return {background, -1, 0, 0, box};
        float center = M32(menu + 0x98 + 0x28 * pin);
        if (!(center > 0 && center < box.w)) return {background, -1, 0, 0, box};
        return {background, int(pin), box.left + center, box.top + box.h * .18f, box};
    }
};

struct PickInput {
    MenuCursor cursor;
    uint32_t panel = 0;
    int wanted = -1;

    void release(bool pointer = false) {
        cursor.release(pointer);
        wanted = -1;
        panel = 0;
    }

    void update(const Lockpick &lock, unsigned direction = 0) {
        if (panel != lock.panel) {
            release();
            panel = lock.panel;
            wanted = lock.pin >= 0 ? lock.pin : Lockpick::count / 2;
        }
        if (!panel) return;
        if (direction == 3 || direction == 4) {
            int step = direction == 3 ? 1 : -1;
            wanted = std::clamp(wanted + step, 0, Lockpick::count - 1);
        }
        auto [left, top, width, height] = lock.box;
        cursor.aim(left + (wanted + .5f) * width / Lockpick::count, top + height * .5f);
        // A single upward flick is the native game's lift gesture. The
        // engine still controls alignment, timing, breakage and skill checks.
        if (direction == 1 && wanted == lock.pin) input_mouse_add(0, -12);
    }
};
}
