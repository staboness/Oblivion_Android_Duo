#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_journal_data.h"
#include "oblivion_journal_map.h"
#include "oblivion_journal_policy.h"

using namespace oblivion_ui;
namespace oblivion_journal {
namespace {
constexpr uint16_t target = 0xFC9;
constexpr uint16_t red = 0xFCC;
constexpr uint16_t crop_y = 0xFD9, crop_x = 0xFDA;

}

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
    // The engine can append the player and direction arrows after hundreds
    // of discovered places. Never spend the pin budget before reaching them.
    constexpr size_t limit = 256;
    std::vector<Row> arrows;
    children(icons, [&](uint32_t entry) {
        int tag = tile_id(entry);
        if (tag != (world ? 43 : 49)) return false;
        float kind = number(entry, user + 5);
        if (number(entry, user, 2) == 1 || (kind < 90 && rows.size() >= limit)) return false;
        Row row;
        row.player = kind == 98;
        // The stock template tints type 99 using user11 for quest arrows
        // and user12 for the custom waypoint. Neither needs a place name.
        row.objective = kind == 99 && number(entry, user + 11,
                number(entry, user + 6, 1) == 1 ? 2 : 1) == 2 && number(entry, user + 12) != 2;
        row.name = row.player ? "You are here" : string(entry, user + 4, 180);
        if (row.name.empty() || row.name == "xxxx") {
            if (kind != 99) return false;
            row.name = row.objective ? "Quest target" : "Map marker";
        }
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
        row.action = world && row.atlas && number(entry, target) == 2 && number(entry, user + 6) == 2;
        row.marker = true;
        (row.atlas ? rows : arrows).push_back(std::move(row));
        return arrows.size() >= limit;
    });
    if (rows.size() + arrows.size() > limit) rows.resize(limit - arrows.size());
    for (auto &arrow : arrows) rows.push_back(std::move(arrow));
    return map;
}

} // namespace oblivion_journal
#endif
