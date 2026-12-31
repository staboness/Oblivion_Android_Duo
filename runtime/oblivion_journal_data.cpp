#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_journal_data.h"
#include "oblivion_menu_stack.h"
#include <cstdio>
#include <unordered_map>

using namespace oblivion_ui;
namespace oblivion_journal {
namespace {
constexpr unsigned list_limit = 4096;
constexpr unsigned list_visit_limit = 8192;
constexpr uint32_t magic_scroll_list = 0xB1435C; // NiTListBase<MagicItemAndIndex>
}

MenuState current_menu(bool include_fade) {
    MenuState state;
    state.manager = M32(interface_manager);
    if (!guest_range(state.manager, 0x134)) return state;
    auto stack = oblivion_menu::Stack::read(state.manager);
    // The engine pops the journal before fading its tiles out. Only the 2D
    // cull pass follows that transition. Input and the lower HUD close now.
    constexpr uint8_t fading_to_game = 4;
    if (!stack.journal && !(include_fade && !stack.top && M8(state.manager + 8) == fading_to_game)) return state;
    state.modal = stack.journal_modal();

    float tab = number(menu_tile(0x3EC), user + 4, 1);
    int preferred = static_cast<int>(std::clamp(tab, 1.f, 4.f)) - 1;
    for (int n = 0; n < 4; ++n) {
        int i = (preferred + n) % 4;
        uint32_t root = menu_tile(menu_ids[i]);
        uint32_t menu = menu_object(root);
        if (!guest_range(menu, 0x2C) || M32(menu) != menu_vtables[i] || number(root, visible, 2) != 2) continue;
        state.section = i;
        state.root = root;
        state.menu = menu;
        uint32_t page_tile = i == Map ? M32(menu + 0x28) : root;
        state.page = static_cast<int>(std::clamp(number(page_tile, user, 1), 1.f, 5.f));
        break;
    }
    return state;
}

int tile_id(uint32_t tile) {
    return static_cast<int>(std::clamp(number(tile, id, -1), -1.0f, 65535.0f));
}

void call_tile(CPU *cpu, uint32_t menu, uint32_t tile, unsigned slot, int explicit_id) {
    if (!guest_range(menu, 0x28) || !guest_range(tile, 0x40)) return;
    uint32_t vtable = M32(menu);
    if (!guest_range(vtable, 0x30)) return;
    uint32_t callee = M32(vtable + slot * 4);
    int tag = explicit_id >= 0 ? explicit_id : tile_id(tile);
    if (tag < 0 || callee < 0x401000 || callee >= 0xA00000) return;
    const uint32_t args[] = {static_cast<uint32_t>(tag), tile};
    call(cpu, callee, menu, 2, args);
}

static void append_text(std::string &out, const std::string &line) {
    if (line.empty() || line == " " || line == "xxx" || line == "Item Name") return;
    if (!out.empty()) out += '\n';
    out += line;
}

static std::string display_value(uint32_t tile, uint16_t trait) {
    auto label = string(tile, trait, 160);
    if (label == "First Value" || label == "Second Value" || label == "Third Value" || label == "Fourth Value") return {};
    if (label.find_first_not_of(" \t\r\n") != std::string::npos) return label;
    float numeric = number(tile, trait, NAN);
    if (!std::isfinite(numeric)) return {};
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.7g", numeric);
    return buffer;
}

// A message button can contain several text tiles with the same caption
// (including its decorative layers). Keep each distinct caption once.
static void collect_button_text(uint32_t tile, int depth, std::vector<std::string> &captions) {
    if (!depth || !guest_range(tile, 0x40) || number(tile, visible, 2) == 1) return;
    std::string label = string(tile, text);
    auto first = label.find_first_not_of(" \t\r\n");
    if (first != std::string::npos) {
        label = label.substr(first, label.find_last_not_of(" \t\r\n") - first + 1);
        if (std::find(captions.begin(), captions.end(), label) == captions.end())
            captions.push_back(std::move(label));
    }
    children(tile, [&](uint32_t child) {
        collect_button_text(child, depth - 1, captions);
        return captions.size() >= 32;
    });
}

std::string flatten_text(uint32_t tile) {
    std::vector<std::string> captions;
    collect_button_text(tile, 11, captions);
    std::string result;
    for (const auto &label : captions) {
        append_text(result, label);
        if (result.size() >= 2400) break;
    }
    return result;
}

std::string effect_card() {
    uint32_t menu = menu_object(menu_tile(magic_popup));
    if (!guest_range(menu, 0x59) || M8(menu + 0x58) > 1) return {};
    std::string description;
    // MagicPopupMenu writes the eight effect descriptions before evaluating the text tiles.
    for (unsigned i = 0; i < 8; ++i) {
        uint32_t effect = M32(menu + 0x2C + i * 4);
        if (number(effect, visible, 1) == 2) append_text(description, string(effect, user, 750));
    }
    return description;
}

// Inventory rows point to the exact native entry, including per-stack extra data.
static uint32_t inventory_entry(CPU *cpu, uint32_t tile) {
    float index = number(tile, user + 11, -1);
    uint32_t player = M32(0xB333C4);
    if (index < 0 || index >= 65536 || !guest_range(player, 0x628) || M32(player) != 0xA73A0C) return 0;
    uint32_t args[] = {static_cast<uint32_t>(index), 0};
    return call(cpu, 0x4D88F0, player, 2, args);
}

static uint32_t entry_form(uint32_t entry) {
    return guest_range(entry, 12) ? M32(entry + 8) : 0;
}

std::string item_kind(uint32_t form) {
    if (!guest_range(form, 0x24)) return {};
    switch (M8(form + 4)) {
    case 0x21: {
        constexpr const char *kinds[] = {"Blade - One Hand", "Blade - Two Hand", "Blunt - One Hand",
            "Blunt - Two Hand", "Staff", "Bow"};
        if (guest_range(form, 0xA0) && M32(form + 0x90) < 6) return kinds[M32(form + 0x90)];
        return "Weapon";
    }
    case 0x14: return guest_range(form, 0xE8) && (M16(form + 0x6A) & 0x80) ? "Heavy armor" : "Light armor";
    case 0x15: return guest_range(form, 0x8C) && (M8(form + 0x88) & 1) ? "Scroll" : "Book";
    case 0x16: return "Clothing";
    case 0x13: return "Alchemy apparatus";
    case 0x19: return "Ingredient";
    case 0x1A: return "Light";
    case 0x1B: return "Miscellaneous";
    case 0x22: return "Ammunition";
    case 0x26: return "Soul gem";
    case 0x27: return "Key";
    case 0x28: return "Potion";
    case 0x2A: return "Sigil stone";
    default: return {};
    }
}

std::string inventory_description(CPU *cpu, uint32_t tile) {
    std::string result;
    uint32_t form = entry_form(inventory_entry(cpu, tile));
    if (!guest_range(form, 0x24)) return result;
    // Classic weapons and armor have no free-form flavor-text field.
    // Present meaningful properties from the real form, not invented lore.
    const uint8_t type = M8(form + 4);
    if (type == 0x21 && guest_range(form, 0xA0)) {
        char stats[100];
        float speed = MF32(form + 0x94), reach = MF32(form + 0x98);
        if (std::isfinite(speed) && std::isfinite(reach)) {
            std::snprintf(stats, sizeof(stats), "Attack speed: %.3g; Reach: %.3g", speed, reach);
            append_text(result, stats);
        }
        if (M32(form + 0x9C)) append_text(result, "Ignores normal weapon resistance");
    } else if ((type == 0x14 || type == 0x16) && guest_range(form, 0x70)) {
        uint16_t mask = M16(form + (type == 0x14 ? 0x68 : 0x60));
        constexpr const char *slots[] = {"Head", nullptr, "Upper body", "Lower body", "Hands",
            "Feet", "Ring", "Ring", "Amulet", nullptr, nullptr, nullptr, nullptr, "Shield"};
        std::string parts;
        for (unsigned i = 0; i < std::size(slots); ++i) {
            if (!(mask & (1u << i)) || !slots[i] || (i == 7 && (mask & (1u << 6)))) continue;
            if (!parts.empty()) parts += ", ";
            parts += slots[i];
        }
        if (!parts.empty()) append_text(result, "Equipment slot: " + parts);
    } else if (type == 0x26 && guest_range(form, 0x74)) {
        constexpr const char *souls[] = {"Empty", "Petty", "Lesser", "Common", "Greater", "Grand"};
        unsigned capacity = M8(form + 0x71);
        if (capacity < std::size(souls)) append_text(result, std::string("Soul capacity: ") + souls[capacity]);
    }
    if (M8(form + 4) == 0x15 && guest_range(form, 0x8C) && !(M8(form + 0x88) & 1)
            && M32(form + 0x80) == 0xA3B938) {
        const uint32_t args[] = {0, 0x43534544}; // TESDescription::GetText(nullptr, DESC)
        uint32_t description = call(cpu, 0x46A710, form + 0x80, 2, args);
        if (guest_range(description, 1)) {
            size_t length = strnlen(GSTR(description), 768);
            if (length) append_text(result, std::string(GSTR(description), length) + (length == 768 ? "..." : ""));
        }
    }
    return result;
}

bool drop_inventory_row(CPU *cpu, const MenuState &state, uint32_t tile) {
    if (state.section != Inventory || state.modal || !guest_range(state.manager, 0x11C)
            || !inventory_entry(cpu, tile)) return false;
    // InventoryMenu::HandleClick checks the interface manager's Shift bit.
    // Calling that path preserves native quest-item checks, quantities and
    // per-instance ownership instead of using a form-ID console command.
    const uint32_t flags = M32(state.manager + 0x118);
    M32(state.manager + 0x118) = flags | 4u;
    call_tile(cpu, state.menu, tile, 3);
    if (M32(interface_manager) == state.manager) {
        M32(state.manager + 0x118) = (M32(state.manager + 0x118) & ~4u) | (flags & 4u);
    }
    return true;
}

void stats_rows(uint32_t tile, std::vector<Row> &rows, int depth) {
    if (!depth || rows.size() >= 192 || number(tile, visible, 2) == 1) return;
    std::string group = read_bs_string(tile + 8, 120);
    // The resource strip already shows the three actor values on every page.
    if (group == "stat_p1_health_layout" || group == "stat_p1_magica_layout" || group == "stat_p1_fatigue_layout") return;
    if (group == "stat_misc_item") {
        Row row;
        row.tile = tile;
        row.name = string(tile, user + 1, 200);
        row.detail = display_value(tile, user + 2);
        if (!row.name.empty() && row.name != "Label") rows.push_back(std::move(row));
        return;
    }
    std::string label, block;
    bool has_groups = false;
    children(tile, [&](uint32_t child) {
        if (number(child, visible, 2) == 1) return false;
        if (M32(child + 0x3C)) has_groups = true;
        else {
            std::string name = read_bs_string(child + 8, 120);
            if (name.size() >= 6 && name.compare(name.size() - 6, 6, "_label") == 0) {
                append_text(label, string(child, text));
            } else {
                append_text(block, display_value(child, text));
            }
        }
        return false;
    });
    if (!block.empty() || !label.empty()) {
        auto sep = block.find('\n');
        Row row;
        row.tile = tile;
        row.name = label.empty() ? block.substr(0, sep) : label;
        row.detail = !label.empty() ? block : sep != std::string::npos ? block.substr(sep + 1) : "";
        rows.push_back(std::move(row));
    }
    if (has_groups) children(tile, [&](uint32_t child) {
        if (M32(child + 0x3C)) stats_rows(child, rows, depth - 1);
        return rows.size() >= 192;
    });
}

void character_rows(CPU *cpu, const MenuState &state, std::vector<Row> &rows) {
    std::string page_name = "stat_p" + std::to_string(state.page);
    uint32_t page = find_tile(state.root, page_name.c_str());
    if (state.page != 2) {
        stats_rows(page, rows);
        return;
    }
    // Read the actor values, not the lazily evaluated text tiles. Use the
    // localized label where available. The vtable slot and address are from
    // the same 1.2.0.416 player class used by the HUD.
    constexpr uint32_t get_actor_value = 0x65E030;
    constexpr uint32_t player_vtable = 0xA73A0C;
    constexpr const char *names[] = {
        "Strength", "Intelligence", "Willpower", "Agility",
        "Speed", "Endurance", "Personality", "Luck"
    };
    constexpr const char *keys[] = {
        "strength", "intelligence", "willpower", "agility",
        "speed", "endurance", "personality", "luck"
    };
    uint32_t player = M32(0xB333C4);
    bool native = guest_range(player, 0x628) && M32(player) == player_vtable
        && M32(player_vtable + 0xA1 * 4) == get_actor_value;
    for (uint32_t av = 0; av < std::size(names); ++av) {
        std::string prefix = std::string("stat_p2_") + keys[av];
        Row row;
        row.tile = find_tile(page, (prefix + "_layout").c_str());
        row.name = string(find_tile(page, (prefix + "_label").c_str()), text);
        if (row.name.empty()) row.name = names[av];
        if (native) {
            row.detail = std::to_string(static_cast<int32_t>(call(cpu, get_actor_value, player, 1, &av)));
        }
        rows.push_back(std::move(row));
    }
}

static void summarize_effect_value(std::string &summary, std::string value) {
    if (summary.empty()) summary = std::move(value);
    else if (summary != value) summary = "Varies";
}

static void spell_columns(Row &row, uint32_t form) {
    if (!guest_range(form, 0x2C) || (M8(form + 4) != 0x10 && M8(form + 4) != 0x0F)) return; // SpellItem or EnchantmentItem.
    // MagicItemForm::magicItem.list begins with an embedded EffectItemList node.
    uint32_t node = form + 0x28;
    for (unsigned i = 0; i < 128 && guest_range(node, 8); ++i, node = M32(node + 4)) {
        uint32_t effect = M32(node);
        if (!guest_range(effect, 0x20)) continue;
        uint32_t setting = M32(effect + 0x1C);
        if (!guest_range(setting, 0x5C)) continue;
        uint32_t flags = M32(setting + 0x58);
        if ((flags & 0x100) == 0) {
            summarize_effect_value(row.columns[0], std::to_string(M32(effect + 4)) + ((flags & 8) ? "%" : ""));
        }
        if ((flags & 0x80) == 0 && M32(effect + 0xC)) {
            summarize_effect_value(row.columns[1], std::to_string(M32(effect + 0xC)) + " s");
        }
    }
}

bool list_rows(CPU *cpu, const MenuState &state, std::vector<Row> &rows, uint32_t inspect_tile) {
    bool quests = state.section == Map;
    std::vector<uint32_t> spells;
    std::unordered_map<unsigned, uint32_t> scrolls;
    if (state.section == Magic && state.page != 5) {
        for (uint32_t node = state.menu + 0x38; spells.size() < list_visit_limit && guest_range(node, 8); node = M32(node + 4)) {
            spells.push_back(M32(node));
        }
        uint32_t node = M32(magic_scroll_list + 4);
        for (unsigned i = 0; i < list_visit_limit && guest_range(node, 12); ++i, node = M32(node)) {
            uint32_t entry = M32(node + 8);
            if (!guest_range(entry, 8)) continue;
            uint32_t data = M32(entry);
            uint32_t book = guest_range(data, 12) ? M32(data + 8) : 0;
            if (guest_range(book, 0x68) && M8(book + 4) == 0x15) scrolls.emplace(M32(entry + 4), M32(book + 0x64));
        }
    }
    auto list = M32(state.menu + (quests ? 0x48 : 0x2C));
    bool truncated = false;
    unsigned visited = 0;
    children(list, [&](uint32_t entry) {
        ++visited;
        Row row;
        row.name = string(entry, user + 1, 230);
        if (row.name.empty() || row.name == "Item Name" || row.name == "xxx") return false;
        if (quests) {
            append_text(row.quest_date, string(entry, user + 2, 180));
            row.detail = row.quest_date;
            append_text(row.detail, string(entry, user + 3, 4096));
            row.icon = string(entry, user + 4, 320);
            row.tracked = state.page == 4 && number(entry, user + 6) == 2;
            row.action = state.page == 3 || (state.page == 4 && tile_id(entry) == 51);
        } else {
            if (number(entry, user + 8, 2) == 1) return false;
            row.icon = string(entry, user + 6, 320);
            row.equipped = number(entry, user + 10) == 2;
            row.action = tile_id(entry) >= 0x3E9 && !(state.section == Magic && state.page == 5);
            // Older OBUI packages render the original summary as a single string.
            for (uint16_t trait = user + 2; trait <= user + 5; ++trait) {
                append_text(row.detail, display_value(entry, trait));
            }
            if (state.section == Inventory) {
                float type = number(entry, user + 9);
                if (type == 1 || entry == inspect_tile) {
                    uint32_t item = inventory_entry(cpu, entry);
                    row.kind = item_kind(entry_form(item));
                    if (type == 1) row.charge = oblivion_weapon_charge(item, row.equipped);
                }
                // Bit 0 is the stolen hand in the stock InventoryMenu status mask.
                row.stolen = (static_cast<unsigned>(std::clamp(number(entry, user + 12), 0.f, 255.f)) & 1u) != 0;
                if (row.stolen) row.status_icon = string(entry, user + 13, 320);
                if (type == 1) row.columns[1] = display_value(entry, user + 4);
                if (type == 2) row.columns[0] = display_value(entry, user + 4);
                row.columns[2] = display_value(entry, user + 3);
                row.columns[3] = display_value(entry, user + 2);
                row.count = display_value(entry, user + 7);
                row.condition = display_value(entry, user + 5);
            } else {
                float category = number(entry, user + 7);
                float index = number(entry, user + 13, -1);
                if (index >= 1 && index <= 65535) {
                    unsigned id = static_cast<unsigned>(index);
                    if (category == 8) {
                        auto scroll = scrolls.find(id);
                        if (scroll != scrolls.end()) spell_columns(row, scroll->second);
                    } else if (category != 16 && id <= spells.size()) {
                        spell_columns(row, spells[id - 1]);
                    }
                }
                if (row.columns[0].empty()) row.columns[0] = display_value(entry, user + 3);
                if (row.columns[1].empty()) row.columns[1] = display_value(entry, user + 4);
                row.columns[2] = display_value(entry, user + 5);
            }
        }
        if (rows.size() >= list_limit) { truncated = true; return true; }
        row.tile = entry;
        rows.push_back(std::move(row));
        return false;
    }, list_visit_limit);
    return truncated || visited >= list_visit_limit;
}

bool custom_dialog(uint32_t id) {
    return id == message_menu || id == quantity_menu;
}

std::vector<uint32_t> dialog_buttons(const MenuState &state) {
    uint32_t menu = menu_object(menu_tile(state.modal));
    std::vector<uint32_t> buttons;
    if (state.modal == message_menu && guest_range(menu, 0x64)) {
        for (int i = 0; i < 10; ++i) {
            uint32_t button = M32(menu + 0x34 + i * 4);
            if (guest_range(button, 0x40) && number(button, visible, 2) != 1 && !flatten_text(button).empty()) {
                buttons.push_back(button);
            }
        }
    } else if (state.modal == quantity_menu && guest_range(menu, 0x58)) {
        buttons = {M32(menu + 0x38), M32(menu + 0x3C)};
    }
    return buttons;
}

std::string dialog_prompt(const MenuState &state) {
    uint32_t menu = menu_object(menu_tile(state.modal));
    if (!custom_dialog(state.modal) || !guest_range(menu, 0x38)) return {};
    return string(M32(menu + 0x2C), text);
}

} // namespace oblivion_journal
#endif
