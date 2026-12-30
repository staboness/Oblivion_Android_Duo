#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_loot.h"
#include <cstdio>

namespace oblivion_journal {
using namespace oblivion_ui;
namespace {
constexpr uint32_t container_id = 0x3F0;
constexpr uint32_t container_vtable = 0xA6B574;
constexpr uint32_t player_vtable = 0xA73A0C;
constexpr uint32_t max_entries = 4096;

std::string copy_text(uint32_t address) {
    return guest_range(address, 320) ? std::string(GSTR(address), strnlen(GSTR(address), 320)) : std::string{};
}

// InventoryMenu formats values in one shared scratch string. Copy it
// before asking for the next field, including for different stacks.
std::string column(CPU *cpu, uint32_t entry, uint32_t field) {
    uint32_t args[] = {field, 1, 0, 0, 0};
    return copy_text(call(cpu, 0x48F450, entry, 5, args));
}

void append_stack(CPU *cpu, uint32_t player, uint32_t entry, int page, std::vector<Row> &rows) {
    uint32_t form = M32(entry + 8);
    if (!guest_range(form, 0x24)) return;
    uint32_t filter[] = {player, 0, 1, 1, 0};
    if (!(call(cpu, 0x4854F0, entry, 5, filter) & 0xFF) || (call(cpu, 0x469980, 0, 1, &form) & 0xFF)) return;
    uint32_t type = call(cpu, 0x485150, entry);
    if (page > 1 && type != (1u << (page - 2))) return;

    Row row;
    row.name = copy_text(call(cpu, 0x488DF0, entry));
    if (row.name.empty()) return;
    row.icon = copy_text(call(cpu, 0x5C0C50, 0, 1, &form));
    row.kind = item_kind(form);
    row.count = column(cpu, entry, 0);
    row.columns[3] = column(cpu, entry, 1);
    row.columns[2] = column(cpu, entry, 2);
    if (type == 1 || type == 2) {
        row.columns[type == 1 ? 1 : 0] = column(cpu, entry, 3);
        row.condition = column(cpu, entry, 4);
    }
    const uint32_t zero = 0;
    row.equipped = (call(cpu, 0x484E80, entry, 1, &zero) & 0xFF) != 0;
    if (type == 1) row.charge = oblivion_weapon_charge(entry, row.equipped);
    uint32_t status = call(cpu, 0x485C00, entry);
    row.stolen = (status & 1) != 0;
    if (row.stolen) row.status_icon = copy_text(call(cpu, 0x48F6A0, entry, 1, &status));
    rows.push_back(std::move(row));
}
}

MenuState container_menu() {
    uint32_t manager = M32(interface_manager);
    if (!guest_range(manager, 0x134)) return {};
    bool stacked = false;
    for (unsigned i = 0; i < 10; ++i) {
        uint32_t id = M32(manager + 0xE0 + 4*i);
        if (!id) break;
        if (id == container_id) { stacked = true; break; }
    }
    if (!stacked) return {};
    uint32_t root = menu_tile(container_id), menu = menu_object(root);
    if (!guest_range(menu, 0x68) || M32(menu) != container_vtable
            || !M32(menu + 0x44) || number(root, visible, 2) != 2) return {};
    MenuState state;
    state.manager = manager;
    state.menu = menu;
    state.root = root;
    state.section = Inventory;
    state.loot = !M8(menu + 0x61);
    return state;
}

MenuState loot_menu() {
    // The lower read-only inventory must never take ownership of barter.
    auto state = container_menu();
    return state.loot ? state : MenuState{};
}

std::string loot_weight(uint32_t root) {
    float weight = number(root, user + 13, -1), limit = number(root, user + 14, -1);
    if (weight < 0 || limit <= 0) return {};
    char result[48];
    std::snprintf(result, sizeof(result), "%.0f / %.0f", weight, limit);
    return result;
}

bool loot_rows(CPU *cpu, int page, std::vector<Row> &rows) {
    uint32_t player = M32(0xB333C4);
    if (page < 1 || page > 5 || !guest_range(player, 0x628) || M32(player) != player_vtable) return false;
    const uint32_t zero = 0;
    int32_t count = static_cast<int32_t>(call(cpu, 0x4D8950, player, 1, &zero));
    if (count < 1) return false;
    // Use the player's own inventory provider, never switch the native
    // container's active side or inject an InventoryMenu into its stack.
    for (uint32_t i = 0; i < std::min(max_entries, uint32_t(count)); ++i) {
        uint32_t args[] = {i, 0};
        uint32_t entry = call(cpu, 0x4D88F0, player, 2, args);
        if (!guest_range(entry, 12)) continue;
        append_stack(cpu, player, entry, page, rows);
        // GetInventoryItem returns a temporary EntryData, like in 5AADC0.
        call(cpu, 0x484470, entry);
        call(cpu, 0x401F20, 0, 1, &entry);
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) { return a.name < b.name; });
    return uint32_t(count) > max_entries;
}
}
#endif
