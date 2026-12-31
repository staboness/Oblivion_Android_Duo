#pragma once
#include "oblivion_menu_choices.h"

namespace oblivion_menu {
constexpr uint16_t list_clip = 0xFA3;
// Keep scroll positions, slider increments and save row selection under
// the engine's own XML navigation. Only supply initial focus and badges.
struct Submenu {
    uint32_t id;
    const char *back;
    int back_id;
    const char *initial;
    bool list = false;
};

inline const Submenu *submenu(uint32_t top) {
    static constexpr Submenu pages[] = {
        {0x3F9, "audio_return_button", 12, "audio_master_slider_marker"},
        {0x3FA, "video_return_button", 1, "video_resolution_rect"},
        {0x3FB, "video_display_return_button", 3, "video_display_return_button"},
        {0x3FC, "gameplay_return_button", 10, "gameplay_difficulty_slider_marker"},
        {0x3FD, "controls_return_button", 1, "controls_sensitivity_slider_marker"},
        {0x40E, "load_return_button", 1, "load_list_pane", true},
        {0x40F, "save_button_return", 1, "save_list_pane", true},
    };
    for (const auto &page : pages) if (page.id == top) return &page;
    return nullptr;
}

inline bool save_list(uint32_t top) {
    const auto *page = submenu(top);
    return page && page->list;
}

inline uint32_t initial_focus(uint32_t root, const Submenu &page, uint32_t preferred = 0) {
    using namespace oblivion_ui;
    auto tile = find_tile(root, page.initial);
    if (!visible_in(tile, root)) return 0;
    if (!page.list) return tile;
    uint32_t first = 0;
    children(tile, [&](uint32_t row) {
        if (!value(row, list_index) || !visible_in(row, root) || number(row, target, 2) == 1
                || number(row, list_clip) == 2) return false;
        if (row == preferred) { first = row; return true; }
        if (!first || number(row, list_index) < number(first, list_index)) first = row;
        return false;
    });
    return first;
}

inline uint32_t focus_in(uint32_t root) {
    using namespace oblivion_ui;
    uint32_t manager = M32(interface_manager);
    if (!guest_range(manager, 0x9C)) return 0;
    auto focus = M32(manager + 0x88);
    return visible_in(focus, root) && number(focus, target, 2) != 1
        && number(focus, list_clip) != 2 ? focus : 0;
}

inline void focus_tile(CPU *cpu, uint32_t tile) {
    using namespace oblivion_ui;
    constexpr uint32_t mouseover = 0xFDD;
    const uint32_t args[] = {tile, mouseover, 0};
    call(cpu, 0x57F9F0, M32(interface_manager), 3, args);
}
}
