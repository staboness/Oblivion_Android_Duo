#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_pad.h"
#include "oblivion_ui.h"
#include "oblivion_pad_profile.h"
#include <SDL2/SDL.h>
#include <cmath>
#include <cstdio>

namespace {
using namespace oblivion_ui;
constexpr uint16_t up=0x1, down=0x2, left=0x4, right=0x8, start=0x10, back=0x20;
constexpr uint16_t l3=0x40, r3=0x80, lb=0x100, rb=0x200, a=0x1000, b=0x2000, xbutton=0x4000, ybutton=0x8000;
uint32_t held, previous;
oblivion_pad::Look look;
Uint32 last_poll;
bool running;
int enabled = -1;

uint32_t action_mask(const OblivionPad &p) {
    uint32_t result = 0;
    auto set = [&](unsigned action, bool on) { if (on) result |= uint32_t(1) << action; };
    constexpr int move = 12000;
    set(0, p.ly < -move); set(1, p.ly > move); set(2, p.lx < -move); set(3, p.lx > move);
    set(4, p.rt > 100); set(5, p.buttons & a); set(6, p.lt > 100);
    set(7, p.buttons & rb); set(8, p.buttons & xbutton); set(9, p.buttons & l3);
    float magnitude = std::hypot(float(p.lx), float(p.ly)) / 32767.f;
    // Hysteresis prevents run/walk flicker around the transition.
    float threshold = oblivion_pad::profile().values[oblivion_pad::Run] * .01f;
    running = magnitude >= threshold - (running ? .05f : 0.f);
    set(10, running); set(13, p.buttons & ybutton); set(14, p.buttons & r3);
    set(15, p.buttons & b); set(16, p.buttons & back);
    set(18, p.buttons & up); set(19, p.buttons & down); set(20, p.buttons & left); set(21, p.buttons & right);
    set(28, p.buttons & lb); set(29, p.buttons & start);
    return result;
}
}
extern "C" int oblivion_journal_owns_pad(void);

extern "C" int oblivion_pad_native_enabled(void) {
    if (enabled < 0) {
        enabled = 1;
        char path[1100];
        std::snprintf(path, sizeof path, "%s/controller.cfg", g_save_dir);
        if (FILE *f = std::fopen(path, "r")) {
            int value; if (std::fscanf(f, "%d", &value) == 1) enabled = value != 0;
            std::fclose(f);
        }
        LOG("controller: %s", enabled ? "native engine actions" : "legacy compatibility");
    }
    return enabled;
}

extern "C" int oblivion_pad_native_menu(void) {
    uint32_t manager = M32(interface_manager);
    return guest_range(manager, 0x134) && (M32(manager + 0xE0) || M8(0xB33415)
            || number(menu_tile(0x414), visible) == 2);
}

extern "C" int oblivion_pad_menu_keyboard_focus(void) {
    uint32_t manager = M32(interface_manager);
    return guest_range(manager, 0x134) && M32(manager + 0x88) && !M32(manager + 0x98);
}

// Snapshot once per engine input poll. The player action query can be invoked
// many times per tick; edge queries must not consume or change that snapshot.
extern "C" void __real_f_4046A0(CPU *);
extern "C" void __wrap_f_4046A0(CPU *cpu) {
    __real_f_4046A0(cpu);
    previous = held;
    held = 0;
    Uint32 now = SDL_GetTicks();
    float dt = last_poll ? std::min(.1f, (now - last_poll) / 1000.f) : 0.f;
    last_poll = now;
    OblivionPad pad{};
    if (!oblivion_pad_native_enabled() || oblivion_pad_native_menu() || oblivion_journal_owns_pad()
            || !input_read_oblivion_pad(&pad)) {
        previous = 0; running = false; look = {};
        return;
    }
    held = action_mask(pad);
    // Both camera paths apply these live INI settings after reading axes.
    constexpr uint32_t mouse_gain = 0xB14EE8, mouse_invert = 0xB14F38;
    look.update(oblivion_pad::profile(), pad.rx / 32767.f, pad.ry / 32767.f,
                dt, MF32(mouse_gain), M8(mouse_invert) != 0);
}

extern "C" int oblivion_pad_action(unsigned action, unsigned query) {
    if (action >= 32 || !oblivion_pad_native_enabled() || oblivion_pad_native_menu() || oblivion_journal_owns_pad()) return 0;
    bool now = held & (uint32_t(1) << action), before = previous & (uint32_t(1) << action);
    switch (query) {
        case 0: return now;
        case 1: return now && !before;
        case 2: return !now && before;
        case 3: return now != before;
        default: return 0;
    }
}

// The engine's camera consumes relative look movement directly. The native
// PC menus keep their own cursor compatibility path rather than double input.
extern "C" void __real_f_403190(CPU *);
extern "C" void __wrap_f_403190(CPU *cpu) {
    unsigned axis = M32(cpu->r[4]+4);
    __real_f_403190(cpu);
    if (oblivion_pad_native_enabled() && !oblivion_pad_native_menu() && !oblivion_journal_owns_pad()) {
        if (axis == 1 || axis == 2) cpu->r[0] += uint32_t(look.delta[axis - 1]);
    }
}
#endif
