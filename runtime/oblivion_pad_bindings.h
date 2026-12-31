#pragma once
#include "oblivion_pad.h"
#include <algorithm>
#include <array>
#include <string>

namespace oblivion_pad {
// The first six button indices match the existing Android prompt glyphs.
// Profile values are physical pad slots after the launcher's layout swap.
enum Button : uint8_t {
    A, B, X, LB, RB, Y, LT, RT, LS, RS, Select, Start, Up, Down, Left, Right, ButtonCount
};
enum Action : uint8_t {
    Activate, Journal, ReadyWeapon, Jump, Grab, Cast, Block, Attack, Sneak, Camera,
    Wait, Pause, Hotkey1, Hotkey2, Hotkey3, Hotkey4, ActionCount
};
static_assert(int(ButtonCount) == int(ActionCount));
constexpr std::array<uint16_t, ButtonCount> bits{
    0x1000, 0x2000, 0x4000, 0x100, 0x200, 0x8000, 0x400, 0x800,
    0x40, 0x80, 0x20, 0x10, 1, 2, 4, 8
};
constexpr std::array<unsigned, ActionCount> game_actions{
    5, 15, 8, 13, 28, 7, 6, 4, 9, 14, 16, 29, 18, 19, 20, 21
};

inline uint16_t pressed(const OblivionPad &pad) {
    // The two unused XInput bits represent trigger edges in the editor.
    return pad.buttons | (pad.lt > 100 ? bits[LT] : 0) | (pad.rt > 100 ? bits[RT] : 0);
}

struct Bindings {
    std::array<uint8_t, ActionCount> buttons{
        A, B, X, Y, LB, RB, LT, RT, LS, RS, Select, Start, Up, Down, Left, Right
    };

    void assign(unsigned action, unsigned button) {
        if (action >= ActionCount || button >= ButtonCount) return;
        auto other = std::find(buttons.begin(), buttons.end(), button);
        if (other != buttons.end()) std::swap(*other, buttons[action]);
    }

    uint32_t actions(const OblivionPad &pad) const {
        uint16_t held = pressed(pad);
        uint32_t mask = 0;
        for (unsigned i = 0; i < ActionCount; ++i)
            if (held & bits[buttons[i]]) mask |= uint32_t(1) << game_actions[i];
        return mask;
    }

    // Stable identifiers for OBUI authors, independent of game language.
    std::string json() const {
        static constexpr const char *names[] = {
            "activate", "journal", "readyWeapon", "jump", "grab", "cast", "block", "attack",
            "sneak", "camera", "wait", "pause", "hotkey1", "hotkey2", "hotkey3", "hotkey4"
        };
        static_assert(sizeof(names)/sizeof(*names) == ActionCount);
        std::string out;
        out.reserve(200);
        for (unsigned i = 0; i < ActionCount; ++i) {
            out += i ? ",\"" : "{\"";
            out += names[i];
            out += "\":";
            out += std::to_string(buttons[i]);
        }
        return out + '}';
    }
};
}
