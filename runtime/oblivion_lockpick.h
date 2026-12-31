#pragma once
#include "oblivion_menu_cursor.h"
#include "oblivion_menu_choices.h"

extern "C" void input_mouse_add(float dx, float dy);

namespace oblivion_menu {
// TES4 checks five equal horizontal input bands, while the actual pin
// centres are much closer together. Never change any pin or success state.
struct Lockpick {
    static constexpr int count = 5;
    static constexpr uint32_t vtable = 0xA6C73C;
    static constexpr uint32_t update_slot = vtable + 11 * 4;
    static constexpr uint32_t native_update = 0x5B11A0;
    uint32_t panel = 0;
    int pin = -1;
    float pin_x = 0, pin_y = 0;

    static bool supported(uint32_t root) {
        auto menu = oblivion_ui::menu_object(root);
        return oblivion_ui::guest_range(menu, 0x180) && M32(menu) == vtable &&
               M32(vtable + 2 * 4) == 0x5B0A00;
    }

    static Lockpick read(uint32_t root, uint32_t background) {
        using namespace oblivion_ui;
        if (!background || !supported(root)) return {};
        auto box = oblivion_prompt::bounds(background, root);
        if (!(box.w > 0 && box.h > 0)) return {};
        auto menu = menu_object(root);
        auto pin = M32(menu + 0x160);
        if (pin >= count) return {};
        float center = M32(menu + 0x98 + 0x28 * pin);
        if (!(center > 0 && center < box.w)) return {};
        return {background, int(pin), box.left + center, box.top + box.h * .18f};
    }
};

struct PickInput {
    uint32_t panel = 0;
    int wanted = -1;

    void update(const Lockpick &lock, unsigned direction = 0) {
        if (panel != lock.panel) {
            panel = lock.panel;
            wanted = lock.pin;
        }
        if (!panel) return;
        if (direction == 3 || direction == 4) {
            int step = direction == 3 ? 1 : -1;
            wanted = std::clamp(wanted + step, 0, Lockpick::count - 1);
        }
        // A single upward flick is the native game's lift gesture. The
        // engine still controls alignment, timing, breakage and skill checks.
        if (direction == 1 && wanted == lock.pin) input_mouse_add(0, -12);
    }

    // The PC UI refreshes its cursor between Present and LockPickMenu::Update.
    // Supply the band's centre only while the native menu samples it. Its
    // update controls movement, including the delay while a pin is raised.
    void aim(MenuCursor &cursor, uint32_t menu) const {
        using namespace oblivion_ui;
        if (!panel || wanted < 0 || wanted >= Lockpick::count || M32(menu + 0x28) != panel) return;
        float w = number(panel, width), h = number(panel, height);
        if (!(w > 0 && h > 0)) return;
        cursor.aim(number(panel, x) + (wanted + .5f) * w / Lockpick::count,
                   number(panel, y) + h * .5f);
    }
};
}
