#pragma once
#include "oblivion_loot.h"
#include "oblivion_lockpick.h"
#include "oblivion_menu_input.h"
#include "oblivion_menu_stack.h"
#include "oblivion_persuasion.h"
#include "oblivion_submenus.h"

namespace oblivion_menu {
struct Controls {
    uint32_t root = 0;
    std::array<uint32_t, SlotCount> buttons{};
    std::array<uint32_t, SlotCount> labels{};
    bool navigate = false;
    bool horizontal = false;
    bool native_focus = false;
    bool slider = false;
    bool scroll = false;
    uint32_t initial = 0;
    uint32_t gamepad = 0;
    Choices list;
    Wheel wheel;
    Lockpick lock;
};

// Named controls are outside the dynamic rows. Avoid walking every child
// of every merchant item just to find Exit on each render frame.
inline uint32_t control_tile(uint32_t root, const char *name, int depth = 14) {
    using namespace oblivion_ui;
    if (!depth || !guest_range(root, 0x40)) return 0;
    if (read_bs_string(root + 8, 96) == name) return root;
    if (number(root, 0xFF6) == 0x6C && number(root, id) > 0) return 0; // xlist pane
    uint32_t result = 0;
    children(root, [&](uint32_t t) { return (result = control_tile(t, name, depth-1)) != 0; });
    return result;
}

inline uint32_t action(uint32_t root, const char *name, int expected = -1) {
    auto t = control_tile(root, name);
    if (!visible_in(t, root) || oblivion_ui::number(t, target, 2) != 2) return 0;
    return expected < 0 || oblivion_journal::tile_id(t) == expected ? t : 0;
}

inline void focus_page(Controls &ui, const char *initial, bool list = false) {
    ui.navigate = ui.native_focus = true;
    ui.buttons[Accept] = focus_in(ui.root);
    if (!ui.buttons[Accept])
        ui.initial = list ? initial_focus(ui.root, {0, nullptr, 0, initial, true})
                          : action(ui.root, initial);
}

inline void reading(Controls &ui) {
    using namespace oblivion_ui;
    auto root = ui.root;
    ui.scroll = number(root, user) == 1;
    ui.buttons[Cancel] = action(root, ui.scroll ? "book_scroll_exit" : "book_exit", 31);
    if (number(root, user + 3) == 2)
        ui.buttons[Extra] = action(root, ui.scroll ? "book_scroll_take" : "book_take", 32);
    if (!ui.scroll) {
        ui.buttons[LeftShoulder] = action(root, "book_prev");
        ui.buttons[RightShoulder] = action(root, "book_next");
    } else {
        // Scroll clicks live on 5x5 proxy tiles. Anchor to the real bar.
        auto bar = control_tile(root, "book_scroll_bar");
        if (!visible_in(bar, root)) return;
        float pos = number(bar, user + 7);
        if (pos > number(bar, user + 1)) ui.buttons[LeftShoulder] = action(root, "book_scroll_up");
        if (pos < number(bar, user + 2)) ui.buttons[RightShoulder] = action(root, "book_scroll_down");
        ui.labels[LeftShoulder] = ui.labels[RightShoulder] = bar;
    }
    ui.navigate = true;
}

inline void exchange(Controls &ui, bool loot) {
    using namespace oblivion_ui;
    auto root = ui.root;
    bool other = number(root, user + 7) == 2;
    ui.buttons[Cancel] = action(root, "cont_button_exit", 33);
    if (loot && other && number(root, user + 8) == 2)
        ui.buttons[Extra] = action(root, "cont_button_take_all", 32);
    if (!loot && number(root, user + 9) == 2)
        ui.buttons[Extra] = action(root, "cont_button_haggle", 34);
    // The 'on' icon marks the current side. Only 'off' is clickable.
    if (other) ui.buttons[LeftShoulder] = action(root, "cont_icon_inv_off", 42);
    else ui.buttons[RightShoulder] = action(root, "cont_icon_cont_off", 43);
    auto active = control_tile(root, other ? "cont_icon_cont_on" : "cont_icon_inv_on");
    if (visible_in(active, root)) ui.labels[other ? RightShoulder : LeftShoulder] = active;
    focus_page(ui, "cont_list_contents", true);
}

inline void conversation(Controls &ui) {
    auto root = ui.root;
    if (auto line = action(root, "dialog_text_layout", 4)) {
        ui.buttons[Accept] = line;
        ui.labels[Accept] = control_tile(root, "dialog_text");
        return;
    }
    ui.buttons[Cancel] = action(root, "dialog_goodbye", 3);
    focus_page(ui, "dialog_topics_scroll_pane", true);
    if (!ui.buttons[Accept] && !ui.initial)
        ui.initial = initial_focus(root, {0, nullptr, 0, "dialog_button_layout", true});
    // The game can clear keyboard focus during the greeting. A synthetic
    // mouseover on each frame replays its topic sound. Show the A prompt
    // immediately and acquire native focus on intentional navigation only.
    if (ui.initial) {
        ui.buttons[Accept] = ui.initial;
        ui.initial = 0;
    }
}

inline void persuade(Controls &ui, unsigned direction) {
    auto root = ui.root;
    ui.navigate = true;
    if (Wheel::active(root)) {
        ui.wheel = Wheel::at(root, action(root, "Gradient_image", 1), direction);
        if (ui.wheel.available) ui.buttons[Accept] = ui.wheel.tile;
        ui.buttons[Extra] = action(root, "persuasion_rotate_button", 24);
        // No exit or bribe during an unfinished round.
    } else {
        ui.buttons[Accept] = action(root, "persuasion_start_button", 26);
        ui.buttons[Other] = action(root, "persuasion_bribe_button", 8);
        ui.buttons[Cancel] = action(root, "persuasion_exit_button", 9);
    }
}

inline void slider_steps(Controls &ui, uint32_t scope) {
    using namespace oblivion_ui;
    for (auto slot : {LeftShoulder, RightShoulder}) {
        bool left = slot == LeftShoulder;
        auto side = action(scope, left ? "horizontal_scroll_leftside" : "horizontal_scroll_rightside");
        if (!side || number(side, width) <= 0) continue;
        ui.buttons[slot] = side;
        ui.labels[slot] = control_tile(scope, left ? "horizontal_scroll_left" : "horizontal_scroll_right");
    }
}

inline void crafting(Controls &ui, const char *exit, const char *create, const char *first, bool list = false) {
    ui.buttons[Cancel] = action(ui.root, exit, 15);
    ui.buttons[Extra] = action(ui.root, create, 14);
    focus_page(ui, first, list);
    if (!ui.buttons[Accept] && !ui.initial) ui.initial = ui.buttons[Cancel];
}

inline Controls service_controls(uint32_t top, unsigned direction) {
    using namespace oblivion_ui;
    Controls ui;
    auto root = menu_tile(top);
    if (!root || number(root, visible, 2) != 2) return {};
    ui.root = root;
    auto &b = ui.buttons;
    auto key = [root](const char *name, int tag) { return action(root, name, tag); };
    switch (top) {
        case container: {
            auto state = oblivion_journal::container_menu();
            if (!state) return {};
            exchange(ui, state.loot);
            break;
        }
        case lockpick:
            if (!Lockpick::supported(root)) return {};
            ui.lock = Lockpick::read(root, key("lockpick_background", 1));
            b[Cancel] = key("lockpick_exit", 2);
            b[Extra] = key("lockpick_auto_attempt", 5);
            if (ui.lock.pin >= 0) b[Accept] = ui.lock.panel;
            ui.navigate = ui.lock.panel != 0;
            break;
        case book: reading(ui); break;
        case dialogue: conversation(ui); break;
        case persuasion: persuade(ui, direction); break;
        case negotiate: case oblivion_journal::quantity_menu: {
            bool price = top == negotiate;
            b[Accept] = key(price ? "negotiate_button_okay" : "quantity_button_okay", 6);
            b[Cancel] = key(price ? "negotiate_button_cancel" : "quantity_button_cancel", 7);
            ui.initial = action(root, price ? "negotiate_scroll_marker" : "quantity_scroll_marker");
            ui.navigate = ui.slider = ui.initial != 0;
            if (ui.slider) slider_steps(ui, root);
            break;
        }
        case training:
            b[Accept] = key("train_button_train", 6);
            b[Cancel] = key("train_button_exit", 7);
            break;
        case repair: // Also item, soul gem, sigil stone and ingredient pickers.
            b[Cancel] = key("rep_button_exit", 2);
            b[Extra] = key("rep_button_remove", 15);
            b[Other] = key("rep_button_repair_all", 16);
            if (!b[Other]) b[Other] = key("rep_button_filter", 17);
            focus_page(ui, "rep_list_pane", true);
            break;
        case recharge:
            b[Cancel] = key("recharge_button_exit", 3);
            focus_page(ui, "recharge_list_pane", true);
            break;
        case spell_purchase:
            b[Cancel] = key("spell_button_exit", 2);
            b[Extra] = key("spell_button_haggle", 6);
            focus_page(ui, "spell_buy_list", true);
            break;
        case enchant:
            crafting(ui, "ench_button_exit", "ench_button_create", "ench_item_rect");
            break;
        case sigil:
            crafting(ui, "sigil_button_exit", "sigil_button_create", "sigil_item_enchant_rect");
            break;
        case spellmaking:
            crafting(ui, "spell_button_exit", "spell_button_create", "spell_known_effects_pane", true);
            break;
        case alchemy:
            crafting(ui, "alchemy_button_exit", "alchemy_button_create", "ingredient_one");
            break;
        case effect:
            b[Cancel] = key("effset_button_cancel", 23);
            b[Extra] = key("effset_button_ok", 21);
            b[Other] = key("effset_button_delete", 22);
            focus_page(ui, "effset_attribute_layout");
            for (auto name : {"effset_skill_layout", "effset_range_layout", "effset_magnitude_layout",
                              "effset_area_layout", "effset_duration_layout", "effset_button_ok"}) {
                if (b[Accept] || ui.initial) break;
                ui.initial = action(root, name);
            }
            if (b[Accept]) {
                int id = oblivion_journal::tile_id(b[Accept]);
                if (id == 34 || id == 36 || id == 38) {
                    slider_steps(ui, b[Accept]);
                    // A slider itself has no click action. Keep its directional
                    // focus, and point A at the enabled OK button.
                    b[Accept] = b[Extra];
                    b[Extra] = 0;
                }
            }
            break;
        case skills:
            b[Cancel] = key("skills_button_back", 5);
            b[Extra] = key("skills_button_done", 4);
            focus_page(ui, "skills_list_pane", true);
            break;
        case text_edit:
            b[Accept] = key("textedit_button_ok", 2);
            b[Cancel] = key("textedit_button_back", 3);
            break;
        default: return {};
    }
    return ui;
}
}
