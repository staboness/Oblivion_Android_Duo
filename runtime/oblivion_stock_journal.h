#pragma once
#include "oblivion_menu_anchors.h"

namespace oblivion_menu {
namespace stock {
using namespace oblivion_ui;
using namespace oblivion_journal;
constexpr uint32_t hud = 0x3EC;
constexpr const char *covers[] = {"hudmain_bars_cover", "hudmain_weapon_cover",
                                  "hudmain_magic_cover", "hudmain_compass_cover"};
constexpr const char *paper[] = {"stat_background", "inv_background", "magic_background", "map_background"};

// Use the same HUD click as a mouse. The HUD owns the transition between
// sections, including retiring the previous page and updating the brackets.
inline void switch_section(CPU *cpu, int section) {
    auto root = menu_tile(hud);
    auto tile = find_tile(root, covers[section], 6);
    auto menu = menu_object(root);
    if (menu && tile && tile_id(tile) == 9 + section && number(tile, target) == 2) {
        call_tile(cpu, menu, tile, 3);
    } else {
        // UI mods may replace the four stock cover tiles.
        call(cpu, show_section[section], 0);
    }
}

// Bridge only a brief gap while the menu stack still contains the journal.
// Never keep A, actionable tile pointers, or hints for another menu.
struct Navigation {
    Hints previous{};
    unsigned grace = 0;

    Hints transition() {
        if (!grace) return {};
        --grace;
        return previous;
    }

    Hints layout(const Controls &ui, const MenuState &page) {
        if (!page || page.modal || ui.root != page.root) { *this = {}; return {}; }
        auto labels = anchors(ui); // A stays anchored to native row focus.
        auto canvas = oblivion_prompt::Canvas::current();
        float w = canvas.w, h = canvas.h;
        if (w <= 0 || h <= 0) return {};
        auto incomplete = [&]() {
            auto out = transition();
            out[0] = labels[0];
            out[1] = labels[1];
            return out;
        };
        auto sheet = oblivion_prompt::bounds(find_tile(page.root, paper[page.section], 4), page.root);
        if (sheet.w <= 0 || sheet.h <= 0) return incomplete();
        auto strip = oblivion_prompt::bounds(find_tile(menu_tile(hud), "hudmain_frame", 4), menu_tile(hud));
        const float radius = h * .022f, gap = h * .009f;
        const float inset = radius * 1.65f + gap;
        if (sheet.w < 4 * inset || sheet.left >= w || sheet.left + sheet.w <= 0) return incomplete();
        auto place = [&](Slot slot, float x, float y, float half) {
            labels[hint_index(slot)] = std::clamp(x, half + gap, w - half - gap) / w;
            labels[hint_index(slot)+1] = std::clamp(y, radius + gap, h - radius - gap) / h;
        };
        // Flank the top binding, clear of the touch keyboard and list rows.
        float y = sheet.top - radius - gap;
        place(LeftShoulder, sheet.left + 2 * inset, y, radius * 1.65f);
        place(RightShoulder, sheet.left + sheet.w - 2 * inset, y, radius * 1.65f);
        float edge = strip.w > 0 ? strip.left + strip.w : sheet.left + sheet.w;
        float baseline = strip.h > 0 ? strip.top + strip.h / 2 : sheet.top + sheet.h - 2 * radius;
        place(Cancel, edge + radius + gap, baseline, radius);
        previous = labels;
        previous[0] = previous[1] = 0;
        grace = 3;
        return labels;
    }
};
} // namespace stock
} // namespace oblivion_menu
