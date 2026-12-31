#pragma once
#include "oblivion_ui.h"
#include "oblivion_cheats.h"
#include <array>
#include <string>
#include <vector>

namespace oblivion_journal {
// Native menu data read on the guest thread; no retained UI state.
enum Section { Stats, Inventory, Magic, Map };
constexpr uint32_t menu_ids[] = {0x3EB, 0x3EA, 0x3FE, 0x3FF};
constexpr uint32_t show_section[] = {0x5A5E80, 0x5A5EF0, 0x5A5F60, 0x5A5FD0};
constexpr const char *tabs[] = {"stat_tabs_p", "inv_tabs_p", "magic_tabs_p", "map_tabs_p"};
constexpr uint32_t message_menu = 0x3E9;
constexpr uint32_t quantity_menu = 0x3F8;
constexpr uint32_t magic_popup = 0x400;
constexpr uint32_t menu_vtables[] = {0xA6D9DC, 0xA6C18C, 0xA6C974, 0xA6CC9C};

struct MenuState {
    uint32_t manager = 0, modal = 0, root = 0, menu = 0;
    int section = -1, page = 1;
    bool loot = false;
    explicit operator bool() const { return section >= 0; }
};

struct Row {
    uint32_t tile = 0;
    int action = 0;
    std::string name, detail, icon, count, condition, kind, status_icon;
    WeaponCharge charge;
    std::array<std::string, 4> columns;
    float x = 0, y = 0, angle = 0;
    std::array<int, 3> color{255, 255, 255};
    int crop_left = 0, crop_top = 0;
    bool marker = false, atlas = false, equipped = false, player = false, stolen = false;
    bool tracked = false, objective = false;
    std::string quest_date;
};

struct MapImage {
    std::string path, title;
    float width = 1, height = 1;
    uint32_t revision = 0, cell = 0;
};

MenuState current_menu(bool include_fade = false);
int tile_id(uint32_t tile);
void call_tile(CPU *cpu, uint32_t menu, uint32_t tile, unsigned slot, int explicit_id = -1);

inline void set_page(CPU *cpu, const MenuState &state, int page) {
    if (page < 1 || page > 5 || page == state.page) return;
    auto name = std::string(tabs[state.section]) + std::to_string(page);
    auto target = oblivion_ui::find_tile(state.root, name.c_str());
    if (target) call_tile(cpu, state.menu, target, 3, page);
}

std::string flatten_text(uint32_t tile);
std::string effect_card();
std::string item_kind(uint32_t form);
std::string inventory_description(CPU *cpu, uint32_t tile);
bool drop_inventory_row(CPU *cpu, const MenuState &state, uint32_t tile);
void stats_rows(uint32_t tile, std::vector<Row> &rows, int depth = 9);
void character_rows(CPU *cpu, const MenuState &state, std::vector<Row> &rows);
bool list_rows(CPU *cpu, const MenuState &state, std::vector<Row> &rows, uint32_t inspect_tile = 0);
MapImage map_rows(const MenuState &state, std::vector<Row> &rows);
bool custom_dialog(uint32_t id);
std::vector<uint32_t> dialog_buttons(const MenuState &state);
std::string dialog_prompt(const MenuState &state);
} // namespace oblivion_journal
