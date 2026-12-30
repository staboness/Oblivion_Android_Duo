#pragma once
#include "oblivion_journal_data.h"
#include <array>

namespace oblivion_menu {
constexpr uint32_t title = 0x414, pause = 0x3F5, options = 0x3F7, wait_menu = 0x3F4;
constexpr uint16_t target = 0xFC9;

inline bool visible_in(uint32_t tile, uint32_t root) {
    using namespace oblivion_ui;
    for (int i = 0; i < 24 && guest_range(tile, 0x40); ++i, tile = M32(tile + 0x10)) {
        if (number(tile, visible, 2) == 1) return false;
        if (tile == root) return true;
    }
    return false;
}
inline uint32_t button(uint32_t root, const char *name, int expected_id) {
    auto tile = oblivion_ui::find_tile(root, name);
    return tile && oblivion_journal::tile_id(tile) == expected_id && visible_in(tile, root)
        && oblivion_ui::number(tile, target, 2) != 1 ? tile : 0;
}

// A menu-local selection for native rows that do not receive PC keyboard
// focus by default. Rebuild the eligible tiles whenever input is consumed.
struct Choices {
    std::array<uint32_t, 10> rows{};
    unsigned count = 0;
    void add(uint32_t row) {
        if (row && count < rows.size()) rows[count++] = row;
    }
    uint32_t select(uint32_t current, int step = 0) const {
        if (!count) return 0;
        int n = int(count), index = 0;
        for (int i = 0; i < n; ++i) if (rows[i] == current) index = i;
        return rows[(index + step + n) % n];
    }
};

// Match the installed game's localized sNo, sCancel and sBack. A numbered
// choice (including a quest decision) is never assumed to mean cancel.
inline uint32_t cancel_choice(const Choices &list) {
    using namespace oblivion_ui;
    for (unsigned i = 0; i < list.count; ++i) {
        auto label = string(list.rows[i], text, 96);
        if (label.empty()) continue;
        for (auto gmst : {0xB38D00u, 0xB38D08u, 0xB38D60u}) {
            auto ptr = M32(gmst);
            if (guest_range(ptr, 96) && label == std::string_view(GSTR(ptr), strnlen(GSTR(ptr), 96)))
                return list.rows[i];
        }
    }
    return 0;
}

inline Choices choices(uint32_t top, uint32_t root) {
    using namespace oblivion_ui;
    using namespace oblivion_journal;
    Choices list;
    if (!root) return list;
    if (top == title) {
        if (number(root, user + 1, 2) != 2) return list;
        const char *names[] = {"main_continue", "main_new", "main_load", "main_options", "main_credits", "main_exit"};
        int index = 2;
        for (auto name : names) list.add(button(root, name, index++));
    } else if (top == pause) {
        for (auto pair : {std::pair{"pause_return_button", 3}, {"pause_save_button", 4},
                {"pause_load_button", 5}, {"pause_options_button", 7}, {"pause_quit_button", 8}}) {
            uint32_t row = button(root, pair.first, pair.second);
            if (row && number(row, user + 1, 2) == 2) list.add(row);
        }
    } else if (top == options) {
        list.add(button(root, "options_return_button", 2));
        list.add(button(root, "options_gameplay_button", 5));
        list.add(button(root, "options_video_button", 6));
        list.add(button(root, "options_audio_button", 7));
        list.add(button(root, "options_controls_button", 8));
        list.add(button(root, "options_downloads_button", 9));
    } else if (top == message_menu) {
        MenuState message;
        message.modal = message_menu;
        for (auto row : dialog_buttons(message)) if (visible_in(row, root)) list.add(row);
    }
    return list;
}
}
