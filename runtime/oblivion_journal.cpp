#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_ui.h"
#include "oblivion_journal_policy.h"
#include "oblivion_cheats.h"
#include <SDL2/SDL.h>
#include <jni.h>
#include <array>
#include <atomic>
#include <cstdio>
#include <deque>
#include <mutex>
#include <string_view>
#include <unordered_map>
#include <vector>

using namespace oblivion_ui;

extern "C" void platform_queue_key(int);
extern "C" int input_nintendo_layout(void);
uint32_t oblivion_journal_local_map(uint32_t tile, uint32_t cell = 0);
uint32_t oblivion_journal_cached_map(uint32_t cell);
void oblivion_journal_release_render_target();

namespace {
enum Section { Stats, Inventory, Magic, Map };
enum Action { SectionAction = 1, PageAction, SelectRow, Close = 5, Rotate, Answer, Quantity = 9 };
enum Layout { Keyboard, Xbox, Switch, PlayStation, Touch };
constexpr uint32_t menu_ids[] = {0x3EB, 0x3EA, 0x3FE, 0x3FF};
constexpr uint32_t show_section[] = {0x5A5E80, 0x5A5EF0, 0x5A5F60, 0x5A5FD0};
constexpr const char *tabs[] = {"stat_tabs_p", "inv_tabs_p", "magic_tabs_p", "map_tabs_p"};
constexpr uint32_t message_menu = 0x3E9;
constexpr uint32_t quantity_menu = 0x3F8;
constexpr uint32_t magic_popup = 0x400;
constexpr uint32_t magic_scroll_list = 0xB1435C; // NiTListBase<MagicItemAndIndex>
constexpr uint32_t menu_vtables[] = {0xA6D9DC, 0xA6C18C, 0xA6C974, 0xA6CC9C};
constexpr std::array<const char *, 4> inventory_fields{"armor", "damage", "weight", "value"};
constexpr std::array<const char *, 4> magic_fields{"power", "duration", "magicka", nullptr};
constexpr uint16_t target = 0xFC9;
constexpr uint16_t red = 0xFCC;
constexpr uint16_t crop_y = 0xFD9, crop_x = 0xFDA;

struct MenuState {
    uint32_t manager = 0, modal = 0, root = 0, menu = 0;
    int section = -1, page = 1;
    explicit operator bool() const { return section >= 0; }
};

struct Row {
    uint32_t tile = 0;
    int action = 0;
    std::string name, detail, icon, count, condition;
    WeaponCharge charge;
    std::array<std::string, 4> columns;
    float x = 0, y = 0, angle = 0;
    std::array<int, 3> color{255, 255, 255};
    int crop_left = 0, crop_top = 0;
    bool marker = false, atlas = false, equipped = false, player = false;
};

struct Command {
    int op, arg, generation;
    bool touch = false;
};

std::atomic<bool> open{false}, owns_controls{false};
std::mutex shared;
std::deque<Command> commands;
std::string published;
jlong published_revision = 0;

// The guest thread alone accesses tiles, row handles and preview transforms.
std::vector<Row> targets;
int target_generation = 0;
int selected = -1;
std::string selected_tooltip;
int last_section = -1, last_page = -1;
uint32_t last_modal = 0;
uint32_t sampled_at = 0;
int layout = Keyboard, focus_row = -1;
float preview_angle = 0;
bool was_open = false;

MenuState current_menu(bool include_fade = false) {
    MenuState state;
    state.manager = M32(interface_manager);
    if (!guest_range(state.manager, 0x134)) return state;
    int top = 0;
    bool journal = false;
    for (unsigned i = 0; i < 10; ++i) {
        uint32_t entry = M32(state.manager + 0xE0 + i * 4);
        if (!entry) break;
        top = static_cast<int>(entry);
        journal |= entry == 1;
    }
    // The engine pops the journal before fading its tiles out. Only the 2D
    // cull pass follows that transition. Input and the lower HUD close now.
    constexpr uint8_t fading_to_game = 4;
    if (!journal && !(include_fade && !top && M8(state.manager + 8) == fading_to_game)) return state;
    if (top != 1) state.modal = top;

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

void call_tile(CPU *cpu, uint32_t menu, uint32_t tile, unsigned slot, int explicit_id = -1) {
    if (!guest_range(menu, 0x28) || !guest_range(tile, 0x40)) return;
    uint32_t vtable = M32(menu);
    if (!guest_range(vtable, 0x30)) return;
    uint32_t callee = M32(vtable + slot * 4);
    int tag = explicit_id >= 0 ? explicit_id : tile_id(tile);
    if (tag < 0 || callee < 0x401000 || callee >= 0xA00000) return;
    const uint32_t args[] = {static_cast<uint32_t>(tag), tile};
    call(cpu, callee, menu, 2, args);
}

void append_text(std::string &out, const std::string &line) {
    if (line.empty() || line == " " || line == "xxx" || line == "Item Name") return;
    if (!out.empty()) out += '\n';
    out += line;
}

std::string display_value(uint32_t tile, uint16_t trait) {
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
void collect_button_text(uint32_t tile, int depth, std::vector<std::string> &captions) {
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

void stats_rows(uint32_t tile, std::vector<Row> &rows, int depth = 9) {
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

void summarize_effect_value(std::string &summary, std::string value) {
    if (summary.empty()) summary = std::move(value);
    else if (summary != value) summary = "Varies";
}

void spell_columns(Row &row, uint32_t form) {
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

void list_rows(CPU *cpu, const MenuState &state, std::vector<Row> &rows) {
    bool quests = state.section == Map;
    std::vector<uint32_t> spells;
    std::unordered_map<unsigned, uint32_t> scrolls;
    if (state.section == Magic && state.page != 5) {
        for (uint32_t node = state.menu + 0x38; spells.size() < 2048 && guest_range(node, 8); node = M32(node + 4)) {
            spells.push_back(M32(node));
        }
        uint32_t node = M32(magic_scroll_list + 4);
        for (unsigned i = 0; i < 2048 && guest_range(node, 12); ++i, node = M32(node)) {
            uint32_t entry = M32(node + 8);
            if (!guest_range(entry, 8)) continue;
            uint32_t data = M32(entry);
            uint32_t book = guest_range(data, 12) ? M32(data + 8) : 0;
            if (guest_range(book, 0x68) && M8(book + 4) == 0x15) scrolls.emplace(M32(entry + 4), M32(book + 0x64));
        }
    }
    auto list = M32(state.menu + (quests ? 0x48 : 0x2C));
    children(list, [&](uint32_t entry) {
        Row row;
        row.name = string(entry, user + 1, 230);
        if (row.name.empty() || row.name == "Item Name" || row.name == "xxx") return false;
        if (quests) {
            row.detail = string(entry, user + 2, 180);
            append_text(row.detail, string(entry, user + 3));
            row.icon = string(entry, user + 4, 320);
            row.action = tile_id(entry) == 51 ? 1 : 0;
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
                // user11 is the inventory index, independent of the UI's sort order.
                float index = number(entry, user + 11, -1);
                uint32_t player = M32(0xB333C4);
                if (type == 1 && index >= 0 && index < 65536 && guest_range(player, 0x628)
                        && M32(player) == 0xA73A0C) {
                    uint32_t args[] = {static_cast<uint32_t>(index), 0};
                    uint32_t item = call(cpu, 0x4D88F0, player, 2, args);
                    row.charge = oblivion_weapon_charge(item, row.equipped);
                }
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
        row.tile = entry;
        rows.push_back(std::move(row));
        return rows.size() >= 300;
    });
}

struct MapImage {
    std::string path, title;
    float width = 1, height = 1;
    uint32_t revision = 0, cell = 0;
};

MapImage map_rows(const MenuState &state, std::vector<Row> &rows) {
    bool world = state.page == 2;
    uint32_t image = M32(state.menu + (world ? 0x58 : 0x64));
    uint32_t icons = world ? image : M32(state.menu + 0x68);
    MapImage map;
    if (world) {
        map.path = string(image, filename, 320);
        // The default world map is inherited from XML; its texture trait can
        // be empty before a native journal has ever been drawn.
        if (map.path.empty()) {
            uint32_t worldspace = M32(state.menu + 0xD0);
            if (guest_range(worldspace, 0x80)) {
                uint32_t parent = M32(worldspace + 0x7C);
                map.path = read_bs_string((guest_range(parent, 0x30) ? parent : worldspace) + 0x28, 320);
            }
            if (map.path.empty()) map.path = "Menus\\Map\\World\\cyrodiil_resized.dds";
        }
    }
    else {
        uint32_t player = M32(0xB333C4);
        uint32_t cell = guest_range(player, 0x44) ? M32(player + 0x40) : 0;
        map.cell = guest_range(cell, 0x10) ? M32(cell + 0x0C) : 0;
        map.revision = journal_policy::mode() == journal_policy::Mode::Paused
            ? oblivion_journal_local_map(image, cell) : oblivion_journal_cached_map(cell);
    }
    map.title = string(state.root, user + 1, 200);
    map.width = std::clamp(number(image, world ? width : user, 1024), 1.f, 16384.f);
    map.height = std::clamp(number(image, world ? height : user + 1, 1024), 1.f, 16384.f);
    children(icons, [&](uint32_t entry) {
        int tag = tile_id(entry);
        if (tag != (world ? 43 : 49)) return false;
        Row row;
        float kind = number(entry, user + 5);
        row.player = kind == 98;
        row.name = row.player ? "You are here" : string(entry, user + 4, 180);
        if (row.name.empty() || number(entry, user, 2) == 1) return false;
        row.icon = string(entry, filename, 320);
        row.atlas = kind < 90;
        // The stock XML computes the filename from numeric traits on marker tiles.
        if (row.icon.empty()) {
            if (row.atlas) row.icon = "Menus\\Icons\\Map\\map_icons_all.dds";
            else if (row.player) row.icon = "Menus\\Map\\world_map_arrow_icon.dds";
            else row.icon = "Menus\\HUD\\hud_compass_goal.dds";
        }
        row.crop_left = static_cast<int>(std::clamp(number(entry, crop_x), 0.f, 2048.f));
        row.crop_top = static_cast<int>(std::clamp(number(entry, crop_y), 0.f, 2048.f));
        for (size_t i = 0; i < row.color.size(); ++i) {
            row.color[i] = static_cast<int>(std::clamp(number(entry, red + i, 255), 0.f, 255.f));
        }
        uint32_t node = M32(entry + scene_node);
        if (row.player && guest_range(node, 0x4C)) {
            // The 2D UI uses X to the right and Z upwards.
            float angle = std::atan2(-MF32(node + 0x48), MF32(node + 0x30));
            if (std::isfinite(angle)) row.angle = angle;
        }
        row.x = std::clamp(number(entry, user + 1, number(entry, x)) / map.width, 0.0f, 1.0f);
        row.y = std::clamp(number(entry, user + 2, number(entry, y)) / map.height, 0.0f, 1.0f);
        row.tile = entry;
        row.action = world && !row.player && number(entry, target) == 2 && number(entry, user + 6) == 2;
        row.marker = true;
        rows.push_back(std::move(row));
        return rows.size() >= 256;
    });
    return map;
}

void quote(std::string &json, std::string_view value) {
    json += '"';
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') { json += '\\'; json += c; }
        else if (c == '\n') json += "\\n";
        else if (c == '\r') json += "\\n";
        else if (c == '\t') json += ' ';
        else if (c >= 32) json += c;
    }
    json += '"';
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

void prepare_selection(const MenuState &state) {
    if (state.section != last_section || state.page != last_page) {
        targets.clear();
        selected = focus_row = -1;
        selected_tooltip.clear();
        ++target_generation;
        last_section = state.section;
        last_page = state.page;
    }
    if (state.modal != last_modal) {
        ++target_generation;
        last_modal = state.modal;
    }
}

void publish(CPU *cpu, const MenuState &state) {
    if (!state) {
        std::lock_guard<std::mutex> lock(shared);
        if (!published.empty() && published != "{}") { published = "{}"; ++published_revision; }
        return;
    }
    prepare_selection(state);
    std::vector<Row> rows;
    MapImage map;
    if (state.section == Stats) {
        std::string page = "stat_p" + std::to_string(state.page);
        stats_rows(find_tile(state.root, page.c_str()), rows);
    } else if (state.section == Map && state.page <= 2) {
        map = map_rows(state, rows);
    } else {
        list_rows(cpu, state, rows);
    }
    bool replaced = rows.size() != targets.size();
    if (!replaced) for (size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].tile != targets[i].tile || rows[i].name != targets[i].name) { replaced = true; break; }
    }
    if (replaced) { ++target_generation; selected = -1; focus_row = -1; selected_tooltip.clear(); }
    targets = std::move(rows);
    std::string json = "{\"section\":" + std::to_string(state.section) + ",\"page\":" + std::to_string(state.page)
            + ",\"layout\":" + std::to_string(layout) + ",\"modal\":" + std::to_string(state.modal)
            + ",\"generation\":" + std::to_string(target_generation) + ",\"selected\":" + std::to_string(selected)
            + ",\"focus\":" + std::to_string(focus_row) + ",\"rows\":[";
    bool first = true;
    for (const Row &row : targets) {
        if (!first) json += ',';
        first = false;
        json += "{\"name\":"; quote(json, row.name);
        json += ",\"detail\":"; quote(json, row.detail);
        json += ",\"icon\":"; quote(json, row.icon);
        if (!row.count.empty()) { json += ",\"count\":"; quote(json, row.count); }
        if (!row.condition.empty()) { json += ",\"condition\":"; quote(json, row.condition); }
        if (state.section == Inventory || state.section == Magic) {
            const auto &fields = state.section == Inventory ? inventory_fields : magic_fields;
            for (size_t i = 0; i < fields.size(); ++i) {
                if (!fields[i] || row.columns[i].empty()) continue;
                json += ",\""; json += fields[i]; json += "\":";
                quote(json, row.columns[i]);
            }
        }
        if (row.action) json += ",\"action\":true";
        if (row.equipped) json += ",\"equipped\":true";
        if (row.charge.maximum > 0) {
            json += ",\"charge\":{\"current\":" + std::to_string(row.charge.current)
                    + ",\"max\":" + std::to_string(static_cast<int>(row.charge.maximum)) + '}';
        }
        if (row.player) json += ",\"player\":true";
        if (row.marker) {
            json += ",\"x\":" + std::to_string(row.x) + ",\"y\":" + std::to_string(row.y);
            if (row.atlas) json += ",\"crop\":[" + std::to_string(row.crop_left) + ',' + std::to_string(row.crop_top) + ']';
            if (row.color != std::array<int, 3>{255, 255, 255}) {
                json += ",\"tint\":[" + std::to_string(row.color[0]) + ',' + std::to_string(row.color[1]) + ',' + std::to_string(row.color[2]) + ']';
            }
            if (row.angle != 0) json += ",\"angle\":" + std::to_string(row.angle);
        }
        json += '}';
    }
    json += "],\"map\":"; quote(json, map.path);
    json += ",\"mapRevision\":" + std::to_string(map.revision);
    json += ",\"mapCell\":" + std::to_string(map.cell);
    uint32_t player = M32(0xB333C4);
    uint32_t cell = guest_range(player, 0x44) ? M32(player + 0x40) : 0;
    json += ",\"localMapPreload\":" + std::to_string(oblivion_journal_cached_map(cell));
    if (state.section == Map && state.page <= 2) {
        json += ",\"mapAspect\":" + std::to_string(std::clamp(map.width / map.height, .5f, 2.f));
    }
    json += ",\"location\":"; quote(json, map.title);
    json += ",\"prompt\":"; quote(json, dialog_prompt(state));
    if (state.modal == quantity_menu) {
        uint32_t menu = menu_object(menu_tile(state.modal));
        if (guest_range(menu, 0x44)) {
            int amount = static_cast<int>(std::clamp(number(M32(menu + 0x30), user + 7, 1), 1.f, 1000000.f));
            json += ",\"amount\":" + std::to_string(amount);
        }
    }
    json += ",\"detail\":";
    quote(json, selected_tooltip);
    json += ",\"answers\":[";
    first = true;
    for (auto button : dialog_buttons(state)) {
        if (!first) json += ',';
        first = false;
        quote(json, flatten_text(button));
    }
    json += "]}";
    std::lock_guard<std::mutex> lock(shared);
    if (journal_policy::active() && json != published) {
        published = std::move(json);
        ++published_revision;
    }
}

void set_page(CPU *cpu, const MenuState &state, int page) {
    if (page < 1 || page > 5 || page == state.page) return;
    auto name = std::string(tabs[state.section]) + std::to_string(page);
    auto target = find_tile(state.root, name.c_str());
    call_tile(cpu, state.menu, target, 3, page);
}

void select_row(CPU *cpu, const MenuState &state, int row, int generation, bool activate) {
    if (generation != target_generation || row < 0 || row >= static_cast<int>(targets.size())) return;
    const auto &target = targets[row];
    if (!target.tile || !guest_range(state.menu, 0x28)) return;
    // The target must still belong to the same menu after a list refresh.
    uint32_t parent = target.tile;
    for (int i = 0; i < 16 && guest_range(parent, 0x40); ++i, parent = M32(parent + 0x10)) {
        if (parent != state.root) continue;
        selected = focus_row = row;
        if (state.section == Inventory || state.section == Magic) {
            // Ask the game to populate its item/effect card before an action changes the list.
            call(cpu, 0x57BD80, 0); // Hide the previous MagicPopupMenu.
            call_tile(cpu, state.menu, target.tile, 4);
            selected_tooltip = effect_card();
            if (activate && target.action) call_tile(cpu, state.menu, target.tile, 3);
        } else if (state.section == Map && state.page >= 2) {
            call_tile(cpu, state.menu, target.tile, activate && target.action ? 3 : 4);
        }
        return;
    }
}

void answer(CPU *cpu, const MenuState &state, int button) {
    auto options = dialog_buttons(state);
    if (button < 0 || button >= static_cast<int>(options.size())) return;
    call_tile(cpu, menu_object(menu_tile(state.modal)), options[button], 3);
}

void execute(CPU *cpu, const MenuState &state, const Command &command) {
    if (command.op == Answer && command.generation == target_generation) {
        answer(cpu, state, command.arg);
        return;
    }
    if (command.op == Quantity && command.generation == target_generation && state.modal == quantity_menu) {
        platform_queue_key(command.arg < 0 ? SDL_SCANCODE_LEFT : SDL_SCANCODE_RIGHT);
        return;
    }
    if (state.modal) return;
    switch (command.op) {
    case SectionAction:
        if (command.arg >= 0 && command.arg < 4 && command.arg != state.section) {
            call(cpu, show_section[command.arg], 0);
        }
        break;
    case PageAction: set_page(cpu, state, command.arg); break;
    case SelectRow: select_row(cpu, state, command.arg, command.generation, true); break;
    case Close: platform_queue_key(SDL_SCANCODE_TAB); break;
    case Rotate: preview_angle = std::remainder(preview_angle + command.arg * .001f, 6.2831853f); break;
    }
}

int controller_layout(SDL_JoystickID device) {
    SDL_GameController *pad = SDL_GameControllerFromInstanceID(device);
    if (!pad) return input_nintendo_layout() ? Switch : Xbox;
    switch (SDL_GameControllerGetType(pad)) {
    case SDL_CONTROLLER_TYPE_PS3: case SDL_CONTROLLER_TYPE_PS4: case SDL_CONTROLLER_TYPE_PS5: return PlayStation;
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return Switch;
    default:
        if (SDL_GameControllerGetVendor(pad) == 0x054C) return PlayStation;
        return input_nintendo_layout() || SDL_GameControllerGetVendor(pad) == 0x057E ? Switch : Xbox;
    }
}

void enqueue(Command command) {
    std::lock_guard<std::mutex> lock(shared);
    if (journal_policy::active() && open.load() && commands.size() < 24) commands.push_back(command);
}

enum Navigation {
    PreviousSection = -1, NextSection = -2, PreviousPage = -3, NextPage = -4,
    PreviousRow = -5, NextRow = -6, Confirm = -7, Back = -8, Details = -9
};

void queue_pad(unsigned button) {
    switch (button) {
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: enqueue({PreviousSection, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: enqueue({NextSection, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: enqueue({PreviousPage, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: case SDL_CONTROLLER_BUTTON_Y: enqueue({NextPage, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_DPAD_UP: enqueue({PreviousRow, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: enqueue({NextRow, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_A: enqueue({Confirm, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_B: case SDL_CONTROLLER_BUTTON_START: enqueue({Back, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_X: enqueue({Details, 0, 0}); break;
    }
}

void execute_navigation(CPU *cpu, const MenuState &state, int command) {
    if (state.modal) {
        if (command == Confirm) answer(cpu, state, 0);
        else if (command == Back) answer(cpu, state, static_cast<int>(dialog_buttons(state).size()) - 1);
        else if (state.modal == quantity_menu && (command == PreviousPage || command == NextPage)) {
            execute(cpu, state, {Quantity, command == PreviousPage ? -1 : 1, target_generation});
        }
        return;
    }
    switch (command) {
    case PreviousSection: case NextSection:
        execute(cpu, state, {SectionAction, (state.section + (command == PreviousSection ? 3 : 1)) % 4, 0});
        break;
    case PreviousPage: case NextPage:
        set_page(cpu, state, (state.page + (command == PreviousPage ? 3 : 0)) % 5 + 1);
        break;
    case PreviousRow: case NextRow:
        if (!targets.empty()) {
            focus_row = std::clamp(focus_row + (command == PreviousRow ? -1 : 1), 0, static_cast<int>(targets.size()) - 1);
        }
        break;
    case Confirm:
        select_row(cpu, state, focus_row, target_generation, true);
        break;
    case Back: execute(cpu, state, {Close, 0, 0}); break;
    case Details: select_row(cpu, state, focus_row, target_generation, false); break;
    }
}

int navigation_key(int scancode) {
    switch (scancode) {
    case SDL_SCANCODE_UP: return PreviousSection;
    case SDL_SCANCODE_DOWN: return NextSection;
    case SDL_SCANCODE_LEFT: return PreviousPage;
    case SDL_SCANCODE_RIGHT: return NextPage;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return Confirm;
    case SDL_SCANCODE_ESCAPE: return Back;
    default: return 0;
    }
}
} // namespace

bool oblivion_journal_open() { return journal_policy::active() && open.load(); }
bool oblivion_journal_paused() { return journal_policy::paused(); }
bool oblivion_journal_rendering() { return oblivion_journal_paused() && static_cast<bool>(current_menu()); }
bool oblivion_journal_hides_ui() { return oblivion_journal_paused() && static_cast<bool>(current_menu(true)); }
float oblivion_journal_preview_angle() { return preview_angle; }

bool oblivion_journal_hide(uint32_t menu) {
    for (auto id : menu_ids) if (menu == id) return true;
    return custom_dialog(menu) || menu == magic_popup || menu == 0x3F3 || menu == 0x416;
}

extern "C" int oblivion_journal_input(const SDL_Event *event) {
    if (!journal_policy::active()) return 0;
    bool journal = owns_controls.load();
    if (event->type == SDL_CONTROLLERBUTTONDOWN) {
        layout = controller_layout(event->cbutton.which);
        if (journal) queue_pad(event->cbutton.button);
    } else if (event->type == SDL_CONTROLLERAXISMOTION && std::abs(event->caxis.value) > 16000) {
        layout = controller_layout(event->caxis.which);
        if (journal && event->caxis.axis == SDL_CONTROLLER_AXIS_RIGHTX) {
            enqueue({Rotate, event->caxis.value / 140, 0});
        }
    } else if (event->type == SDL_KEYDOWN || event->type == SDL_MOUSEBUTTONDOWN) {
        layout = Keyboard;
        if (journal && event->type == SDL_KEYDOWN) {
            int command = navigation_key(event->key.keysym.scancode);
            if (command) {
                if (!event->key.repeat) enqueue({command, 0, 0});
                return 1;
            }
        }
    } else if (journal && (event->type == SDL_FINGERDOWN || event->type == SDL_FINGERMOTION || event->type == SDL_FINGERUP)) {
        layout = Touch;
        if (event->type == SDL_FINGERMOTION) enqueue({Rotate, static_cast<int>(event->tfinger.dx * 6500), 0});
        return 1;
    }
    return 0;
}

extern "C" int oblivion_journal_owns_pad(void) { return journal_policy::active() && owns_controls.load(); }
extern "C" int oblivion_journal_is_open(void) { return oblivion_journal_paused() && oblivion_journal_open(); }

extern "C" void oblivion_journal_filter_keys(uint8_t *keys) {
    for (auto key : {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
                    SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER, SDL_SCANCODE_ESCAPE}) keys[key] = 0;
}

namespace {
// Use the original menu data providers, not the journal-opening functions.
// These four initializers create the XML data model without the character
// preview. All work happens on the guest render thread between game frames.
constexpr uint32_t create_menu[] = {0x5DCB70, 0x5AB5A0, 0x5B3760, 0x5BB6C0};
constexpr uint32_t refresh_menu[] = {0x5DCEF0, 0x5AADC0, 0x5B2B70, 0x5BB1B0};
int live_section = Stats;
int live_pages[4] = {1, 1, 1, 1};
uint32_t live_root = 0, live_player = 0, live_cell = 0;
bool suspended = false;

void set_visibility(CPU *cpu, uint32_t root, bool show) {
    if (!root) return;
    uint32_t args[] = {visible, show ? 0x40000000u : 0x3f800000u};
    call(cpu, 0x58CEB0, root, 2, args);
}

MenuState live_menu(uint32_t manager, int section) {
    MenuState state;
    state.manager = manager;
    state.root = menu_tile(menu_ids[section]);
    state.menu = menu_object(state.root);
    if (!guest_range(state.menu, 0x2C) || M32(state.menu) != menu_vtables[section]) return {};
    state.section = section;
    uint32_t page_tile = section == Map ? M32(state.menu + 0x28) : state.root;
    state.page = static_cast<int>(std::clamp(number(page_tile, user, 1), 1.f, 5.f));
    return state;
}

// A menu initializer may temporarily register a stack entry. Restore the
// gameplay interface state before returning to the engine. A real dialog
// caused by a user action (e.g. fast travel) keeps its own native stack entry.
struct LiveMenuScope {
    uint32_t manager, mode;
    uint8_t transition;
    uint32_t focus, active_tile, active_menu;
    LiveMenuScope(uint32_t m) : manager(m), mode(M32(m+8)),
        transition(M8(0xB42D54)), focus(M32(m+0x88)), active_tile(M32(m+0x98)), active_menu(M32(m+0x9C)) {}
    ~LiveMenuScope() {
        if (M32(interface_manager) != manager) return;
        uint32_t stack[10]{};
        int count = 0;
        for (int i = 0; i < 10; ++i) {
            uint32_t entry = M32(manager + 0xE0 + 4*i);
            if (!entry) break;
            bool auxiliary = entry == 1 || entry == magic_popup;
            for (auto menu : menu_ids) auxiliary |= entry == menu;
            if (!auxiliary) stack[count++] = entry;
        }
        for (int i = 0; i < 10; ++i) M32(manager + 0xE0 + 4*i) = stack[i];
        if (!count) {
            M32(manager+8) = mode;
            M8(0xB42D54) = transition;
            M32(manager+0x88) = focus;
            M32(manager+0x98) = active_tile;
            M32(manager+0x9C) = active_menu;
        }
    }
};

void suspend_journal() {
    if (suspended) return;
    suspended = true;
    std::lock_guard<std::mutex> lock(shared);
    commands.clear();
    auto pos = published.find("\"modal\":0");
    if (pos != std::string::npos) {
        published.replace(pos, 9, "\"modal\":1");
        ++published_revision;
    }
}
} // namespace

// Warm and update local-map render targets in the engine's gameplay input
// phase. Present is too late to generate their artwork: on that path DXVK
// can return successful readbacks of empty render targets.
void oblivion_journal_warm_map(CPU *cpu) {
    using journal_policy::Mode;
    if (journal_policy::mode() != Mode::Live && journal_policy::mode() != Mode::LiveNoNative) return;
    if (!was_open || suspended || !live_cell) return;
    uint32_t manager = M32(interface_manager), player = M32(0xB333C4);
    if (!guest_range(manager, 0x134) || !guest_range(player, 0x628) || player != live_player
            || M32(player + 0x40) != live_cell || M32(manager+0xE0)
            || M8(manager+8) == 4 || M8(0xB33415) || number(menu_tile(0x3EC), visible) != 2) return;
    const bool local_selected = live_section == Map && live_pages[Map] == 1;
    const bool cached = oblivion_journal_cached_map(live_cell) != 0;
    if (!local_selected && (cached || live_section == Map)) return;
    static uint32_t attempted_cell = 0, attempted_at = 0;
    uint32_t now = SDL_GetTicks();
    if (attempted_cell == live_cell && now - attempted_at < (local_selected ? 650u : 1500u)) return;
    attempted_cell = live_cell;
    attempted_at = now;

    LiveMenuScope scope(manager);
    MenuState state = live_menu(manager, Map);
    if (!state) {
        call(cpu, create_menu[Map], 0);
        state = live_menu(manager, Map);
    }
    if (!state) return;
    // Never switch another visible Map & Quests page behind the user's back.
    if (live_section == Map && state.page != 1) return;
    const uint32_t old_flags = M32(state.menu+0x24);
    M32(state.menu+0x24) = 8;
    set_visibility(cpu, state.root, true);
    if (state.page != 1) set_page(cpu, state, 1);
    state = live_menu(manager, Map);
    if (state) {
        const uint32_t update = 1, force = 0;
        call(cpu, 0x58FBA0, state.root, 1, &update);
        call(cpu, 0x5BA4D0, 0, 1, &force);
        oblivion_journal_local_map(M32(state.menu+0x64), live_cell);
        set_visibility(cpu, state.root, false);
        M32(state.menu+0x24) = old_flags;
    }
}

static void paused_journal_frame(CPU *cpu) {
    MenuState state = journal_policy::active() ? current_menu() : MenuState{};
    open.store(static_cast<bool>(state));
    owns_controls.store(state && (!state.modal || custom_dialog(state.modal)) && !M8(0xB33415)); // Console open.
    if (!state) {
        if (was_open) {
            publish(cpu, state);
            oblivion_journal_release_render_target();
            std::lock_guard<std::mutex> lock(shared);
            commands.clear();
        }
        was_open = false;
        last_section = -1;
        preview_angle = 0;
        return;
    }
    was_open = true;
    std::deque<Command> pending;
    {
        std::lock_guard<std::mutex> lock(shared);
        commands.swap(pending);
    }
    prepare_selection(state);
    for (const auto &command : pending) {
        if (command.touch) layout = Touch;
        if (command.op < 0) execute_navigation(cpu, state, command.op);
        else execute(cpu, state, command);
        MenuState after = current_menu();
        if (!after || after.section != state.section || after.page != state.page || after.modal != state.modal) break;
    }
    uint32_t now = SDL_GetTicks();
    if (!pending.empty() || now - sampled_at >= 90) {
        sampled_at = now;
        publish(cpu, current_menu());
    }
}

void oblivion_journal_frame(CPU *cpu) {
    // Mode changes are applied on the guest thread. Discard handles belonging
    // to the previous native menu before starting the other provider.
    using journal_policy::Mode;
    static Mode previous_mode = Mode::Off;
    const Mode mode = journal_policy::mode();
    if (mode != previous_mode) {
        previous_mode = mode;
        was_open = false;
        last_section = -1;
        preview_angle = 0;
        live_root = live_player = live_cell = 0;
        suspended = false;
        oblivion_journal_local_map(0);
        oblivion_journal_release_render_target();
    }
    if (mode == Mode::Paused) { paused_journal_frame(cpu); return; }
    owns_controls.store(false);
    uint32_t manager = M32(interface_manager);
    uint32_t player = M32(0xB333C4);
    bool in_world = journal_policy::active() && guest_range(manager, 0x134)
        && guest_range(player, 0x628) && M32(player) == 0xA73A0C && M32(player+0x40)
        && number(menu_tile(0x414), visible) != 2;
    if (!in_world) {
        open.store(false);
        if (was_open) {
            publish(cpu, {});
            oblivion_journal_local_map(0);
            std::lock_guard<std::mutex> lock(shared);
            commands.clear();
        }
        was_open = false;
        last_section = -1;
        live_root = live_player = live_cell = 0;
        return;
    }
    // Ordinary pause, loading, dialogue, console and native Tab are owned by
    // the game. Keep the last lower-screen page but don't accept actions.
    if (M32(manager+0xE0) || M8(manager+8) == 4 || M8(0xB33415)
            || number(menu_tile(0x3EC), visible) != 2) {
        open.store(false);
        live_root = 0;
        suspend_journal();
        return;
    }
    if (!was_open || live_player != player) {
        live_section = Stats;
        std::fill(std::begin(live_pages), std::end(live_pages), 1);
        live_root = 0;
        last_section = -1;
        live_player = player;
    }
    uint32_t cell = M32(player+0x40);
    if (cell != live_cell) {
        live_cell = cell;
        if (live_section == Map) live_root = 0;
        oblivion_journal_local_map(0);
    }
    was_open = true;
    open.store(true);
    std::deque<Command> pending;
    {
        std::lock_guard<std::mutex> lock(shared);
        commands.swap(pending);
    }
    uint32_t now = SDL_GetTicks();
    if (pending.empty() && !suspended && live_root && now - sampled_at < 650) return;
    suspended = false;
    LiveMenuScope scope(manager);
    MenuState state = live_menu(manager, live_section);
    // Initializers replace native roots. Never keep a row handle across a
    // replacement or native menu session.
    bool created = !state || state.root != live_root;
    if (created) {
        if (live_section != Map || !state || !oblivion_journal_cached_map(cell)) {
            call(cpu, create_menu[live_section], 0);
            state = live_menu(manager, live_section);
        }
        if (!state) { open.store(false); return; }
        live_root = state.root;
        last_section = -1;
    }
    const uint32_t old_flags = M32(state.menu+0x24);
    M32(state.menu+0x24) = 8;
    set_visibility(cpu, state.root, true);
    if (created) {
        set_page(cpu, state, live_pages[live_section]);
        state = live_menu(manager, live_section);
        if (!state) { open.store(false); live_root = 0; return; }
    }
    // Revalidate currently displayed row handles before performing an action.
    // Periodic updates also reflect loot, skill changes and equipped items.
    if (!created && pending.empty() && !(state.section == Map && state.page == 1)) call(cpu, refresh_menu[live_section], state.section == Stats ? state.menu : 0);
    state = live_menu(manager, live_section);
    publish(cpu, state);
    for (const auto &command : pending) {
        if (command.touch) layout = Touch;
        if (command.op == SectionAction && command.arg >= 0 && command.arg < 4) {
            if (live_section != command.arg) {
                live_section = command.arg;
                live_root = 0;
                break;
            }
        } else if (command.op == PageAction) {
            set_page(cpu, state, command.arg);
            state = live_menu(manager, live_section);
            live_pages[live_section] = state.page;
            publish(cpu, state);
            break;
        } else if (command.op == SelectRow) {
            select_row(cpu, state, command.arg, command.generation, true);
            // The engine may recreate the root as part of a native action.
            state = live_menu(manager, live_section);
            if (state) publish(cpu, state);
            break;
        }
    }
    sampled_at = now;
    if (state) {
        set_visibility(cpu, state.root, false);
        M32(state.menu+0x24) = old_flags;
    }
    // Hover populates the original effect card. Don't leave that popup visible
    // on the main screen once the text has been copied.
    call(cpu, 0x57BD80, 0);
}

extern "C" JNIEXPORT void JNICALL
Java_com_tj_oblivion_DuoJournal_enable(JNIEnv *, jclass, jboolean active, jboolean paused, jboolean disabled) {
    oblivion_cheats_reset();
    std::lock_guard<std::mutex> lock(shared);
    journal_policy::configure(active, paused, disabled);
    open.store(false);
    owns_controls.store(false);
    commands.clear();
    published.clear();
    ++published_revision;
}

extern "C" JNIEXPORT void JNICALL
Java_com_tj_oblivion_DuoJournal_request(JNIEnv *, jclass, jint op, jint arg, jint generation, jboolean touch) {
    if (op < SectionAction || op > Quantity) return;
    enqueue({op, arg, generation, touch == JNI_TRUE});
}

extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_tj_oblivion_DuoJournal_read(JNIEnv *env, jclass, jlongArray version, jlong previous) {
    std::lock_guard<std::mutex> lock(shared);
    if (previous == published_revision || published.empty()) return nullptr;
    auto bytes = env->NewByteArray(published.size());
    if (!bytes) return nullptr;
    env->SetByteArrayRegion(bytes, 0, published.size(), reinterpret_cast<const jbyte *>(published.data()));
    env->SetLongArrayRegion(version, 0, 1, &published_revision);
    return bytes;
}
#endif
