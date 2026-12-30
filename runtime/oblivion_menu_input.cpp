#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_menu_input.h"
#include "oblivion_menu_anchors.h"
#include "oblivion_pad_editor.h"
#include "oblivion_journal_policy.h"
#include "oblivion_pad.h"

extern "C" int oblivion_journal_owns_pad(void);

namespace {
using namespace oblivion_ui;
using namespace oblivion_menu;
using namespace oblivion_journal;
constexpr uint32_t generic = 0x3F3;
constexpr uint16_t confirm = 0x1000, back = 0x2000, secondary = 0x4000;
constexpr uint16_t keys[SlotCount] = {confirm, back, secondary, 0x0100, 0x0200, 0x8000};
constexpr uint16_t actions = 0xF300;

MenuCursor wheel_cursor;
unsigned wheel_direction = 1;
PickInput pick;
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
    uint32_t manager = M32(interface_manager);
    if (!guest_range(manager, 0x134) || M8(0xB33415) || oblivion_journal_owns_pad()) return 0;
    uint32_t top = Stack::read(manager).top;
    if (!top && number(menu_tile(title), visible) == 2) return title;
    return top;
}

// A single lookup defines both what we can click and which glyphs we draw.
Controls controls(uint32_t top) {
    Controls result;
    if (service(top)) return service_controls(top, wheel_direction);
    if (top == generic) {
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
            result.slider = result.navigate = result.initial != 0;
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
        if (top == message_menu) result.buttons[Cancel] = cancel_choice(result.list);
        if (top == pause) result.buttons[1] = button(root, "pause_return_button", 3);
        if (top == options) {
            result.buttons[1] = button(root, "options_return_button", 2);
            if (oblivion_pad_native_enabled())
                result.gamepad = button(root, "options_controls_button", 8);
        }
    }
    return result;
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
            && !service(top) && top != generic && top != message_menu) {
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
    bool repeat = top != lockpick || dir == 3 || dir == 4;
    bool fire = dir && (dir != last_direction || (repeat && int32_t(now - repeat_at) >= 0));
    if (fire) repeat_at = now + (dir == last_direction ? (top == lockpick ? 195 : 110) : 380);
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
    if (!dir && !(down & actions)) return;
    Controls ui = controls(top);
    if (!ui.root) return;
    if (dir && (ui.navigate || service(top))) {
        pad->buttons &= ~0xF;
        pad->lx = pad->ly = 0;
        if (fire && !pointer && ui.navigate) {
            pointer_root = 0;
            if (ui.slider) dir = (dir == 1 || dir == 3) ? 3 : 4;
            if (!pending.root) {
                if (top == book) {
                    unsigned slot = dir == 1 || dir == 4 ? LeftShoulder : RightShoulder;
                    pending = {ui.root, ui.buttons[slot], 0, slot};
                } else pending = {ui.root, 0, dir};
            }
        }
    }
    // Own the entire press, including unavailable actions and simultaneous
    // buttons. B cancels first and must never leak to the next window as Tab.
    uint16_t mask = service(top) ? actions : 0;
    for (unsigned slot : {Cancel, Extra, Other, LeftShoulder, RightShoulder, Accept}) {
        if (!(down & keys[slot])) continue;
        if (slot == Accept && pointer_root == ui.root && (ui.list.count > 1 || ui.native_focus
                || top == persuasion)) {
            mask &= ~confirm; // retain the explicit mouse path
            break;
        }
        auto tile = ui.buttons[slot];
        if (!tile && !service(top)) continue;
        if (tile) {
            pointer_root = 0;
            uint32_t nav = slot == Accept && ui.native_focus && !service(top) ? 9 : 0;
            pending = {ui.root, tile, nav, slot};
        }
        mask |= keys[slot];
        break;
    }
    consumed |= buttons & mask;
    pad->buttons &= ~consumed;
}

namespace oblivion_menu {
bool hide_cursor() {
    // The first native cull precedes Present, where we normally sample
    // controls. Do not wait for buttons or even a populated menu tree.
    if (!journal_policy::paused() || !input_oblivion_pad_connected() || M8(0xB33415)) return false;
    auto top = Stack::read(M32(interface_manager)).top;
    if (top == dialogue || top == container || top == lockpick) {
        return !pointer_root || pointer_root != menu_tile(top);
    }
    return hidden;
}

Hints frame(CPU *cpu) {
    hidden = false;
    if (!journal_policy::paused() || !input_oblivion_pad_connected()) {
        wheel_cursor.release();
        wheel_direction = 1;
        pick.release();
        previous = consumed = last_direction = last_root = pointer_root = 0;
        editor.root = selection_root = 0;
        pending = {};
        return {};
    }
    uint32_t top = top_menu();
    if (top != persuasion || pointer_root) {
        wheel_cursor.release(pointer_root != 0);
        wheel_direction = 1;
    }
    if (top != lockpick || pointer_root) pick.release(pointer_root != 0);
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
        } else if (ui.gamepad && request.slot == 0 && request.tile == ui.gamepad &&
                   request.tile == ui.buttons[0]) {
            pointer_root = 0;
            editor.open(ui.root);
        } else if (request.navigation && top == lockpick) {
            if (ui.lock.panel && pointer_root != ui.root) pick.update(ui.lock, request.navigation);
        } else if (request.navigation && top == persuasion) {
            if (ui.wheel.tile) wheel_direction = request.navigation;
        } else if (request.navigation && ui.list.count) {
            int step = request.navigation == 1 || request.navigation == 4 ? -1 : 1;
            selected_row = ui.list.select(ui.buttons[0], step);
        } else if (request.navigation) {
            uint32_t manager = M32(interface_manager);
            if (ui.navigate && (!request.tile || request.tile == M32(manager + 0x88)))
                call(cpu, 0x580BA0, manager, 1, &request.navigation);
        } else if (request.tile && ui.buttons[request.slot] == request.tile) {
            if (request.tile == ui.wheel.tile) wheel_cursor.aim(ui.wheel.x, ui.wheel.y);
            bool shoulder = request.slot == LeftShoulder || request.slot == RightShoulder;
            if (top == lockpick) {
                // LockPickMenu handles mouse-down (slot 2). Its normal
                // mouse-up method is empty, including for Close.
                call_tile(cpu, menu_object(ui.root), request.tile, 2);
            } else if ((shoulder && top != container) || (request.slot == Accept && ui.native_focus)) {
                // Use the XML clicked pulse. Book pages have no native ID,
                // and list rows can implement a custom click expression.
                const uint32_t args[] = {request.tile, 0xFE1, 0};
                call(cpu, 0x57F9F0, M32(interface_manager), 3, args);
            } else call_tile(cpu, menu_object(ui.root), request.tile, 3);
        }
        top = top_menu();
        ui = controls(top);
    }
    if (ui.lock.panel && pointer_root != ui.root) pick.update(ui.lock);
    else pick.release(pointer_root != 0);
    if (ui.wheel.tile && pointer_root != ui.root) wheel_cursor.aim(ui.wheel.x, ui.wheel.y);
    else wheel_cursor.release(pointer_root != 0);
    if (!ui.root) { pointer_root = 0; return {}; }
    hidden = pointer_root != ui.root;
    if (editor.root) return editor.hints();
    if (hidden && ui.initial && focus_in(ui.root) != ui.initial) {
        focus_tile(cpu, ui.initial);
        ui = controls(top_menu());
    }
    return hidden || (!service(top) && !ui.list.count && !ui.native_focus) ? anchors(ui) : Hints{};
}
}
#endif
