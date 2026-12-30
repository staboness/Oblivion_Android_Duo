#pragma once
#include "oblivion_ui.h"

namespace oblivion_hud {
constexpr uint32_t hud_info = 0x3ED;
constexpr uint32_t hud_reticle = 0x3EE;

inline bool world_input() {
    using namespace oblivion_ui;
    uint32_t manager = M32(interface_manager);
    return guest_range(manager, 0x134) && !M32(manager + 0xE0) && M8(manager + 8) != 4 && !M8(0xB33415);
}

// The PC build sets the reticle icon but usually omits the Xbox verb.
// Use the very same icon to look up this installation's sTargetType GMST.
inline std::string reticle_verb(unsigned icon) {
    using namespace oblivion_ui;
    if (!icon || icon > 19) return {};
    uint32_t setting = M32(0xB39A64 + 4 * (icon - 1));
    uint32_t label = guest_range(setting, 8) ? M32(setting) : 0;
    return guest_range(label, 96) ? std::string(GSTR(label), strnlen(GSTR(label), 96)) : std::string{};
}

inline bool pickup(uint8_t type) {
    switch (type) {
    case 0x13: case 0x14: case 0x16: case 0x19: case 0x1A: case 0x1B:
    case 0x21: case 0x22: case 0x26: case 0x27: case 0x28: case 0x2A:
        return true;
    default: return false;
    }
}

inline std::string action_text() {
    using namespace oblivion_ui;
    if (!world_input()) return {};
    uint32_t root = menu_tile(hud_info);
    uint32_t info = menu_object(root);
    if (!guest_range(info, 0x5C) || M32(info) != 0xA6BDF4 || number(root, visible) != 2) return {};
    uint32_t ref = M32(info + 0x54);
    if (!guest_range(ref, 0x20)) return {};
    uint32_t form = M32(ref + 0x1C);
    if (!guest_range(form, 0x18)) return {};
    // The info menu also names enemies during combat. HUDReticle user5
    // switches from the plain crosshair (0) to an interaction icon (>0).
    uint32_t reticle = M32(0xB3B350);
    float index = number(reticle, user + 5);
    if (index < 1 || index > 255) return {};
    unsigned icon = static_cast<unsigned>(index);
    const uint8_t type = M8(form + 4);
    const uint8_t reference = M8(ref + 4);
    if (reference == 0x32 || reference == 0x33) {
        // The engine assigns the container icon (2) to lootable actors.
        // IsDead checks both dying (1) and dead (2), unlike IsDying.
        if (!guest_range(ref, 0xB4)) return {};
        uint32_t state = M32(ref + 0xB0);
        if (icon == 2 || state == 1 || state == 2) return "Loot";
        // A live creature may be a mount or have dialogue, or just be
        // targeted for combat. Never offer a generic Activate on an enemy.
        if (icon == 4 || (reference == 0x33 && icon != 7 && icon != 9 && icon != 10 && icon != 11)) return {};
    }
    // Both picking a pocket and taking an object use sTargetTypeTake.
    // Read the same crime flag that tints the hand. A red door, horse or
    // conversation icon keeps its own action, and dead actors were handled above.
    constexpr unsigned take = 1;
    if (icon == take && number(reticle, user + 1) == 2) return "Steal";
    auto action = string(root, user, 96);
    if (action.find_first_not_of(" \r\n\t") != std::string::npos) return action;
    if (type == 0x17) return "Search";
    if (type == 0x1F) return "Harvest";
    action = reticle_verb(icon);
    if (!action.empty()) return action;
    switch (type) {
    case 0x12: return "Activate";
    case 0x15: return "Read";
    case 0x18: return "Open";
    case 0x20: return "Use";
    case 0x23: return "Talk";
    default: return pickup(type) ? "Take" : "";
    }
}
}
