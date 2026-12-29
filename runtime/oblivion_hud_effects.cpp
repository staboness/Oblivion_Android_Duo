#include "oblivion_hud_effects.h"
#include "oblivion_ui.h"

namespace oblivion_hud {
namespace {
using namespace oblivion_ui;

// Steam 1.2.0.416 PlayerCharacter::MagicTarget. Its GetEffectList method
// returns the head at +0x17C. Verify the class and method before using it.
constexpr uint32_t target_offset = 0x68;
constexpr uint32_t target_vtable = 0xA73988;
constexpr uint32_t list_getter = 0x66B0B0;
constexpr uint32_t head_offset = 0x17C;
constexpr uint32_t hostile = 1, detrimental = 4, no_magnitude = 1 << 8;
constexpr uint32_t uses_skill = 1 << 19, uses_attribute = 1 << 20;
constexpr uint32_t actor_value_names = 0xB12758;
constexpr uint32_t script_effect = 0x46464553; // SEFF
constexpr unsigned max_nodes = 256;

void append_effect(std::string &json, uint32_t active, uint32_t target) {
    // Applied to this player, neither terminated nor pending removal.
    if (!guest_range(active, 0x2C) || M32(active + 0x20) != target ||
        !M8(active + 0x10) || M8(active + 0x11) || M8(active + 0x12)) return;
    // Passive abilities, birthsigns, equipment and instant effects do not
    // have a countdown. Do not infer a time limit from the spell template.
    float elapsed = MF32(active + 4), duration = MF32(active + 0x1C);
    if (!std::isfinite(elapsed) || !std::isfinite(duration) || elapsed < 0 || duration <= elapsed) return;
    uint32_t item = M32(active + 0x0C);
    if (!guest_range(item, 0x20)) return;
    uint32_t setting = M32(item + 0x1C);
    if (!guest_range(setting, 0x5C)) return;
    uint32_t flags = M32(setting + 0x58);
    if (flags & detrimental) return;

    std::string name;
    if (M32(item) == script_effect) {
        uint32_t script = M32(item + 0x18);
        if (!guest_range(script, 0x18) || M8(script + 0x14)) return;
        name = read_bs_string(script + 8, 240);
    } else {
        if (flags & hostile) return;
        name = read_bs_string(setting + 0x3C, 240);
        // Resolve generic "Fortify Attribute"/"Fortify Skill" to the name
        // used by this installation of the game (e.g. Strength).
        uint32_t av = M32(item + 0x14);
        if (((flags & uses_attribute) && av <= 7) || ((flags & uses_skill) && av >= 12 && av <= 32)) {
            uint32_t slot = M32(actor_value_names + av * 4);
            uint32_t label = guest_range(slot, 4) ? M32(slot) : 0;
            if (guest_range(label, 96) && M8(label)) name.assign(GSTR(label), strnlen(GSTR(label), 96));
        }
    }
    if (name.empty()) return;

    if (json.size() > 1) json += ',';
    json += "{\"name\":";
    quote(json, name);
    json += ",\"icon\":";
    quote(json, read_bs_string(setting + 0x48, 320));
    auto seconds = static_cast<uint32_t>(std::min(2147483647.0, std::ceil(double(duration) - elapsed)));
    json += ",\"remaining\":" + std::to_string(seconds);
    float magnitude = MF32(active + 0x18);
    if (!(flags & no_magnitude) && std::isfinite(magnitude) && magnitude >= 1 && magnitude < 1e7f)
        json += ",\"magnitude\":" + std::to_string(static_cast<unsigned>(std::round(magnitude)));
    json += '}';
}
}

std::string positive_effects(uint32_t player) {
    if (!guest_range(player, target_offset + head_offset + 4)) return "[]";
    uint32_t target = player + target_offset;
    if (M32(target) != target_vtable || M32(target_vtable + 8) != list_getter) return "[]";
    std::string json = "[";
    uint32_t node = M32(target + head_offset);
    for (unsigned i = 0; i < max_nodes && guest_range(node, 8); ++i) {
        append_effect(json, M32(node), target);
        uint32_t next = M32(node + 4);
        if (next == node) break;
        node = next;
    }
    json += ']';
    return json;
}
}
