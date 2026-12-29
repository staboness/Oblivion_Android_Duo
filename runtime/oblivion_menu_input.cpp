#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_menu_input.h"
#include "oblivion_submenus.h"
#include "oblivion_pad_editor.h"
#include "oblivion_journal_policy.h"
#include "oblivion_loot.h"
#include "oblivion_pad.h"

extern "C" int oblivion_journal_owns_pad(void);

namespace {
using namespace oblivion_ui;
using namespace oblivion_menu;
using namespace oblivion_journal;
constexpr uint32_t container = 0x3F0, dialogue = 0x3F1, generic = 0x3F3;
constexpr uint16_t locus = 0xFA6;
constexpr uint16_t confirm = 0x1000, back = 0x2000, secondary = 0x4000;
constexpr uint16_t keys[] = {confirm, back, secondary};

struct Controls {
    uint32_t root = 0;
    uint32_t buttons[3]{};
    bool navigate = false;
    bool horizontal = false;
    bool native_focus = false;
    uint32_t initial = 0;
    uint32_t gamepad = 0;
    Choices list;
};
struct Pending {
    uint32_t root = 0, tile = 0, navigation = 0;
    unsigned slot = 0;
};
Pending pending;
oblivion_pad::Editor editor;
uint16_t previous, consumed;
uint32_t pointer_root, last_root, repeat_at, last_direction;
bool hidden;
uint32_t selection_root, selected_row;

uint32_t top_menu() {
    uint32_t manager = M32(interface_manager), top = 0;
    if (!guest_range(manager, 0x134) || M8(0xB33415) || oblivion_journal_owns_pad()) return 0;
    for (unsigned i = 0; i < 10; ++i) {
        uint32_t entry = M32(manager + 0xE0 + i * 4);
        if (!entry) break;
        top = entry;
    }
    if (!top && number(menu_tile(title), visible) == 2) return title;
    return top;
}

// A single lookup defines both what we can click and which glyphs we draw.
Controls controls(uint32_t top) {
    Controls result;
    if (top == container) {
        auto loot = loot_menu();
        if (!loot) return {}; // also excludes the trade UI
        result.root = loot.root;
        result.buttons[1] = button(loot.root, "cont_button_exit", 33);
        if (number(loot.root, user + 7) == 2 && number(loot.root, user + 8) == 2)
            result.buttons[2] = button(loot.root, "cont_button_take_all", 32);
        result.navigate = true;
    } else if (top == dialogue) {
        auto root = menu_tile(top);
        // Only expose Goodbye while its actual button group is available.
        result.buttons[1] = button(root, "dialog_goodbye", 3);
        if (result.buttons[1]) {
            result.root = root;
            result.navigate = true;
        }
    } else if (top == generic) {
        auto root = menu_tile(top);
        result.buttons[0] = button(root, "qadd_button", 1);
        if (result.buttons[0]) {
            result.root = root;
            result.buttons[2] = button(root, "qadd_button_2", 2);
        }
    } else if (top == wait_menu) {
        auto root = menu_tile(top);
        result.buttons[1] = button(root, "sleep_button_cancel", 6);
        if (!result.buttons[1]) return {};
        result.root = root;
        if (number(find_tile(root, "sleep_scroll_disable"), target) != 2) {
            result.buttons[0] = button(root, "sleep_button_sleep_wait", 5);
            result.initial = button(root, "sleep_scroll_marker", 11);
            result.navigate = result.initial != 0;
        }
    } else if (const auto *page = submenu(top)) {
        auto root = menu_tile(top);
        result.buttons[1] = button(root, page->back, page->back_id);
        if (!result.buttons[1] && top == 0x3FD)
            result.buttons[1] = button(root, "controls_return_button_2", 1);
        if (!result.buttons[1]) return {};
        result.root = root;
        result.native_focus = result.navigate = true;
        result.buttons[0] = focus_in(root);
        if (!result.buttons[0]) result.initial = initial_focus(root, *page);
    } else if (top == title || top == pause || top == message_menu || top == options) {
        uint32_t root = menu_tile(top);
        result.list = choices(top, root);
        if (!result.list.count) return {};
        result.root = root;
        result.navigate = result.list.count > 1;
        result.horizontal = top == title;
        result.buttons[0] = result.list.select(selection_root == root ? selected_row : 0);
        if (top == pause) result.buttons[1] = button(root, "pause_return_button", 3);
        if (top == options) {
            result.buttons[1] = button(root, "options_return_button", 2);
            if (oblivion_pad_native_enabled())
                result.gamepad = button(root, "options_controls_button", 8);
        }
    }
    return result;
}

// XML positions are relative to the closest ancestor with locus=true.
// Use the game's normalized canvas, including ultrawide and 4:3 viewports.
oblivion_menu::Hints anchors(const Controls &ui) {
    oblivion_menu::Hints hints{};
    float w = M32(0xB06C4C), h = M32(0xB06C50);
    if (!w || !h) return hints;
    float scale = w > h ? MF32(0xA68D78) / h : MF32(0xA688A8) / w;
    if (!(scale > 0) || !std::isfinite(scale)) return hints;
    w *= scale;
    h *= scale;
    for (unsigned i = 0; i < 3; ++i) {
        uint32_t tile = ui.buttons[i];
        if (!tile) continue;
        float px = number(tile, x), py = number(tile, y);
        float tw = number(tile, width), th = number(tile, height);
        if (tw <= 0 || th <= 0) continue;
        for (int j = 0; j < 24 && tile != ui.root; ++j) {
            tile = M32(tile + 0x10);
            if (!guest_range(tile, 0x40)) break;
            if (number(tile, locus) == 2) {
                px += number(tile, x);
                py += number(tile, y);
            }
        }
        if (tile != ui.root) continue;
        // Put the badge just outside the original control and hit area.
        float cx = px - 27;
        if (px < 52 || (i == 1 && tw <= 65)) cx = px + tw + 27;
        float cy = py + th * .5f;
        if (ui.horizontal) { cx = px + tw*.5f; cy = py - 21; }
        if (i == 1 && (ui.buttons[0] == ui.buttons[1] || ui.list.count || ui.initial)) cx = px + tw + 27;
        if (cx > w - 20) cx = px - 26;
        if (cx < 20 || cy < 20 || cx > w - 20 || cy > h - 20) continue;
        hints[2*i] = cx / w;
        hints[2*i+1] = cy / h;
    }
    if (ui.gamepad) hints[6] = -1; // Options shortcut
    return hints;
}

uint32_t direction(const OblivionPad &pad) {
    if (pad.buttons & 1) return 1;
    if (pad.buttons & 2) return 2;
    if (pad.buttons & 4) return 4;
    if (pad.buttons & 8) return 3;
    int x = pad.lx, y = pad.ly;
    if (std::max(std::abs(x), std::abs(y)) < 16500) return 0;
    if (std::abs(x) > std::abs(y)) return x > 0 ? 3 : 4;
    return y > 0 ? 2 : 1;
}
}

// Pointer ownership belongs to the current native menu only. Lower-screen
// WebView touches never enter the primary SDL mouse stream.
extern "C" void oblivion_menu_pointer_event(void) {
    if (journal_policy::paused() && !editor.root) pointer_root = menu_tile(top_menu());
}

extern "C" void oblivion_filter_menu_input(OblivionPad *pad, uint32_t now) {
    if (!journal_policy::paused()) return;
    uint16_t buttons = pad->buttons, down = buttons & ~previous;
    previous = buttons;
    consumed &= buttons;
    pad->buttons &= ~consumed;
    uint32_t top = top_menu();
    if (top != title && top != pause && top != options && top != wait_menu && !submenu(top)
            && top != container && top != dialogue && top != generic && top != message_menu) {
        last_direction = last_root = pointer_root = 0;
        return;
    }
    uint32_t root = menu_tile(top);
    bool pointer = std::hypot(float(pad->rx), float(pad->ry)) > 4915.f || pad->rt > 100 || pad->lt > 100;
    bool editing = root && editor.root == root && top == options;
    if (pointer && !editing) pointer_root = root;
    uint32_t dir = direction(*pad);
    if (last_root != root) {
        last_root = root;
        last_direction = dir; // opening the window while walking is not a selection
        repeat_at = now + 380;
    }
    bool fire = dir && (dir != last_direction || int32_t(now - repeat_at) >= 0);
    if (fire) repeat_at = now + (dir == last_direction ? 110 : 380);
    last_direction = dir;
    if (editing) {
        consumed |= buttons;
        *pad = {};
        if (down & back) pending = {root, 0, 0, 1};
        else if (down & confirm) pending = {root, 0, 0, 0};
        else if (down & secondary) pending = {root, 0, 0, 2};
        else if (fire && !pending.root) pending = {root, 0, dir};
        return;
    }
    if (!dir && !(down & (back | secondary | confirm))) return;
    Controls ui = controls(top);
    if (!ui.root) return;
    if (dir && ui.navigate) {
        pad->buttons &= ~0xF;
        if (fire && !pointer) {
            pointer_root = 0;
            if (top == wait_menu) dir = (dir == 1 || dir == 3) ? 3 : 4;
            if (!pending.root) pending = {ui.root, 0, dir};
        }
    }
    for (unsigned slot : {1u, 2u, 0u}) {
        auto key = keys[slot];
        if (!(down & key)) continue;
        if (key == confirm && (ui.list.count > 1 || ui.native_focus) && pointer_root == ui.root) continue;
        if (key == secondary && ui.gamepad) {
            pending = {ui.root, ui.gamepad, 0, slot};
        } else if (key == confirm && ui.native_focus) {
            if (ui.buttons[0]) pending = {ui.root, ui.buttons[0], 9};
        } else if (ui.buttons[slot]) {
            pending = {ui.root, ui.buttons[slot], 0, slot};
        } else if (key == confirm && ui.navigate && pointer_root != ui.root) {
            // Use keyboard/gamepad focus, never click underneath an invisible mouse.
            auto focus = M32(M32(interface_manager) + 0x88);
            if (visible_in(focus, ui.root)) pending = {ui.root, focus, 9};
        } else if (top != container || (key != secondary && key != back)) {
            continue;
        }
        consumed |= key; // also swallow X when Take All is disabled
        pad->buttons &= ~key;
        break;
    }
}

namespace oblivion_menu {
bool hide_cursor() { return hidden; }

Hints frame(CPU *cpu) {
    hidden = false;
    if (!journal_policy::paused() || !input_oblivion_pad_connected()) {
        previous = consumed = last_direction = last_root = pointer_root = 0;
        editor.root = selection_root = 0;
        pending = {};
        return {};
    }
    uint32_t top = top_menu();
    auto ui = controls(top);
    if (editor.root && (editor.root != ui.root || !ui.gamepad)) editor.root = 0;
    if (selection_root != ui.root) {
        selection_root = ui.root;
        selected_row = 0;
    }
    auto request = pending;
    pending = {};
    if (request.root && request.root == ui.root) {
        // Never carry a queued click into a different menu or a changed stack.
        if (editor.root) {
            if (request.navigation) editor.navigate(request.navigation);
            else if (request.slot == 0) editor.apply();
            else {
                editor.root = 0;
                if (request.slot == 2) call_tile(cpu, menu_object(ui.root), ui.gamepad, 3);
            }
        } else if (ui.gamepad && request.tile == ui.gamepad &&
                   (request.slot == 2 || (request.slot == 0 && request.tile == ui.buttons[0]))) {
            pointer_root = 0;
            editor.open(ui.root);
        } else if (request.navigation && ui.list.count) {
            int step = request.navigation == 1 || request.navigation == 4 ? -1 : 1;
            selected_row = ui.list.select(ui.buttons[0], step);
        } else if (request.navigation) {
            uint32_t manager = M32(interface_manager);
            if (ui.navigate && (!request.tile || request.tile == M32(manager + 0x88)))
                call(cpu, 0x580BA0, manager, 1, &request.navigation);
        } else if (request.tile && ui.buttons[request.slot] == request.tile) {
            call_tile(cpu, menu_object(ui.root), request.tile, 3);
        }
        top = top_menu();
        ui = controls(top);
    }
    if (!ui.root) { pointer_root = 0; return {}; }
    hidden = pointer_root != ui.root;
    if (editor.root) return editor.hints();
    if (hidden && ui.initial && focus_in(ui.root) != ui.initial) {
        focus_tile(cpu, ui.initial);
        ui = controls(top_menu());
    }
    return hidden || (!ui.list.count && !ui.native_focus) ? anchors(ui) : Hints{};
}
}
#endif
