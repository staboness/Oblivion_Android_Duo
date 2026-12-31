#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_menu_input.h"
#include "oblivion_menu_anchors.h"
#include "oblivion_pad_editor.h"
#include "oblivion_pad.h"

extern "C" int oblivion_journal_owns_pad(void);
void oblivion_close_native_journal();

namespace {
using namespace oblivion_ui;
using namespace oblivion_menu;
using namespace oblivion_journal;
constexpr uint32_t generic = 0x3F3, native_tab = 1;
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
bool hide_world_arrow, wait_for_neutral;
uint32_t selection_root, selected_row;
uint32_t save_root, save_row;

uint32_t top_menu() {
    uint32_t manager = M32(interface_manager);
    if (!guest_range(manager, 0x134) || M8(0xB33415) || oblivion_journal_owns_pad()) return 0;
    uint32_t top = Stack::read(manager).top;
    if (!top && number(menu_tile(title), visible) == 2) return title;
    return top;
}

void update_lockpick(CPU *cpu) {
    MenuCursor cursor;
    if (pick.panel && input_oblivion_pad_connected() &&
            top_menu() == lockpick) {
        auto root = menu_tile(lockpick);
        if (pointer_root != root && Lockpick::supported(root) && menu_object(root) == cpu->r[1])
            pick.aim(cursor, cpu->r[1]);
    }
    rt_call(cpu, Lockpick::native_update);
    cursor.release();
}

// A single lookup defines both what we can click and which glyphs we draw.
Controls controls(uint32_t top) {
    Controls result;
    if (top == native_tab) {
        auto page = current_menu();
        if (!page || page.modal) return {};
        result.root = page.root;
        result.native_focus = result.navigate = true;
        result.buttons[Accept] = focus_in(page.root);
        // These are journal actions, not clickable menu tiles. Validate the
        // current page again before invoking them on the guest thread.
        for (auto slot : {Cancel, LeftShoulder, RightShoulder}) result.buttons[slot] = page.root;
        return result;
    }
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
        if (!result.buttons[0]) {
            if (page->list && save_root == root) {
                // Preview refresh may clear native mouseover. Keep drawing
                // the hint, but don't play the hover sound again every frame.
                result.buttons[0] = initial_focus(root, *page, save_row);
            } else result.initial = initial_focus(root, *page);
        }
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
    if (!editor.root) {
        auto top = top_menu();
        pointer_root = top == native_tab ? current_menu().root : menu_tile(top);
        if (!top) hide_world_arrow = false;
    }
}

extern "C" void oblivion_filter_menu_input(OblivionPad *pad, uint32_t now) {
    uint16_t buttons = oblivion_pad::pressed(*pad), down = buttons & ~previous;
    previous = buttons;
    consumed &= buttons;
    // The lower journal consumes SDL events. Retain ownership until release
    // even if its answer closes the dialogue before the next game poll.
    if (oblivion_journal_owns_pad()) {
        consumed |= buttons;
        pending = {};
        *pad = {};
        return;
    }
    pad->buttons &= ~consumed;
    if (consumed & oblivion_pad::bits[oblivion_pad::LT]) pad->lt = 0;
    if (consumed & oblivion_pad::bits[oblivion_pad::RT]) pad->rt = 0;
    uint32_t top = top_menu();
    if (top != title && top != pause && top != options && top != wait_menu && !submenu(top)
            && !service(top) && top != generic && top != message_menu && top != native_tab) {
        last_direction = last_root = pointer_root = 0;
        return;
    }
    uint32_t root = top == native_tab ? current_menu().root : menu_tile(top);
    // The native lock hides the mouse over its pins. Keep controller
    // prompts there instead of silently switching to an invisible pointer.
    bool picking = top == lockpick && Lockpick::supported(root);
    if (picking) pad->rx = pad->ry = 0;
    bool pointer = !picking && (std::hypot(float(pad->rx), float(pad->ry)) > 4915.f ||
                                pad->rt > 100 || pad->lt > 100);
    bool editing = root && editor.root == root && top == options;
    if (pointer && !editing) pointer_root = root;
    // Let held D-pad directions repeat inside Controls without forwarding
    // them to the options menu underneath.
    if (editing) pad->buttons |= buttons & 0xF;
    uint32_t dir = direction(*pad);
    if (last_root != root) {
        last_root = root;
        wait_for_neutral = (top == dialogue || save_list(top)) && dir != 0;
        last_direction = dir; // opening the window while walking is not a selection
        repeat_at = now + 380;
    }
    if (!dir) wait_for_neutral = false;
    if (wait_for_neutral) {
        pad->buttons &= ~0xF;
        pad->lx = pad->ly = 0;
        dir = 0;
    }
    bool repeat = top != lockpick || dir == 3 || dir == 4;
    bool fire = dir && (dir != last_direction || (repeat && int32_t(now - repeat_at) >= 0));
    if (fire) repeat_at = now + (dir == last_direction ? (top == lockpick ? 195 : 110) : 380);
    last_direction = dir;
    if (editing) {
        consumed |= buttons;
        *pad = {};
        if (editor.page == oblivion_pad::Editor::Listening) {
            editor.listen(buttons, now);
            if (editor.page != oblivion_pad::Editor::Listening && dir) wait_for_neutral = true;
        }
        else if (down & back) pending = {root, 0, 0, Cancel};
        else if (down & confirm) pending = {root, 0, 0, Accept};
        else if (down & secondary) pending = {root, 0, 0, Extra};
        else if (down & keys[Other]) pending = {root, 0, 0, Other};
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
    // A disabled Wait or an unrecognised answer must not fall through
    // to the legacy Enter/Esc or mouse path underneath.
    uint16_t mask = (service(top) || top == wait_menu || top == generic || top == message_menu) ? actions : 0;
    for (unsigned slot : {Cancel, Extra, Other, LeftShoulder, RightShoulder, Accept}) {
        if (!(down & keys[slot])) continue;
        if (slot == Accept && pointer_root == ui.root && (ui.list.count > 1 || ui.native_focus
                || top == persuasion)) {
            mask &= ~confirm; // retain the explicit mouse path
            break;
        }
        auto tile = ui.buttons[slot];
        if (!tile && !mask) continue;
        if (tile) {
            pointer_root = 0;
            uint32_t nav = slot == Accept && ui.native_focus && !service(top) ? 9 : 0;
            pending = {ui.root, tile, nav, slot};
        }
        mask |= actions;
        break;
    }
    consumed |= buttons & mask;
    pad->buttons &= ~consumed;
}

namespace oblivion_menu {
void install_lockpick_input() {
    if (M32(Lockpick::update_slot) == Lockpick::native_update)
        M32(Lockpick::update_slot) = rt_thunk(update_lockpick, "Duo lockpick input");
}

bool hide_cursor() {
    // The first native cull precedes Present, where we normally sample
    // controls. Do not wait for buttons or even a populated menu tree.
    if (!input_oblivion_pad_connected() || M8(0xB33415)) return false;
    auto top = Stack::read(M32(interface_manager)).top;
    if (top == dialogue || top == container || top == lockpick) {
        return !pointer_root || pointer_root != menu_tile(top);
    }
    // The dialogue can leave its arrow visible after it leaves the menu
    // stack. Cull that tile alone in the world until real pointer input.
    return hidden || (!top && hide_world_arrow);
}

Hints frame(CPU *cpu) {
    hidden = false;
    if (!input_oblivion_pad_connected()) {
        wheel_cursor.release();
        wheel_direction = 1;
        pick = {};
        hide_world_arrow = wait_for_neutral = false;
        previous = consumed = last_direction = last_root = pointer_root = 0;
        editor.root = selection_root = 0;
        save_root = save_row = 0;
        pending = {};
        return {};
    }
    uint32_t top = top_menu();
    // Remember the outgoing menu before a click can synchronously close it.
    // The mouse can be used in a conversation without leaving its arrow in
    // the world when the player resumes camera control.
    if (top) hide_world_arrow = top == dialogue;
    if (top != persuasion || pointer_root) {
        wheel_cursor.release(pointer_root != 0);
        wheel_direction = 1;
    }
    if (top != lockpick || pointer_root) pick = {};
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
        if (top == native_tab && (request.slot == Cancel || request.slot == LeftShoulder ||
                request.slot == RightShoulder || request.navigation == 3 || request.navigation == 4)) {
            const auto page = current_menu();
            if (page && page.root == request.root && !page.modal) {
                if (request.slot == Cancel) oblivion_close_native_journal();
                else if (request.navigation) {
                    set_page(cpu, page, (page.page + (request.navigation == 4 ? 3 : 0)) % 5 + 1);
                } else {
                    int section = (page.section + (request.slot == LeftShoulder ? 3 : 1)) % 4;
                    call(cpu, show_section[section], 0);
                }
            }
        } else if (editor.root) {
            if (request.navigation) editor.navigate(request.navigation);
            else if (editor.press(request.slot)) call_tile(cpu, menu_object(ui.root), ui.gamepad, 3);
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
            if (save_list(top) && !focus_in(ui.root) && ui.buttons[Accept] &&
                    (!request.tile || request.tile == ui.buttons[Accept]))
                focus_tile(cpu, ui.buttons[Accept]);
            if (ui.navigate && (!request.tile || request.tile == M32(manager + 0x88))) {
                if (top == dialogue && ui.buttons[Accept] && !focus_in(ui.root))
                    focus_tile(cpu, ui.buttons[Accept]);
                call(cpu, 0x580BA0, manager, 1, &request.navigation);
            }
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
    else pick = {};
    if (ui.wheel.tile && pointer_root != ui.root) wheel_cursor.aim(ui.wheel.x, ui.wheel.y);
    else wheel_cursor.release(pointer_root != 0);
    if (!save_list(top) || !ui.root || pointer_root == ui.root) save_root = save_row = 0;
    if (!ui.root) { pointer_root = 0; return {}; }
    hidden = pointer_root != ui.root;
    if (editor.root) return editor.hints();
    if (hidden && ui.initial && focus_in(ui.root) != ui.initial) {
        if (save_list(top)) { save_root = ui.root; save_row = ui.initial; }
        focus_tile(cpu, ui.initial);
        ui = controls(top_menu());
    }
    if (hidden && save_list(top) && ui.buttons[Accept]) {
        save_root = ui.root;
        save_row = ui.buttons[Accept];
    }
    if (hidden && top == native_tab) {
        // Keep the stock page and its native row focus, including on one screen.
        auto hints = anchors(ui);
        auto [w, h] = oblivion_prompt::Canvas::current();
        if (w && h) {
            float margin = .06f * h / w;
            hints[hint_index(LeftShoulder)] = margin;
            hints[hint_index(RightShoulder)] = 1 - margin;
            hints[hint_index(LeftShoulder)+1] = hints[hint_index(RightShoulder)+1] = .05f;
            hints[hint_index(Cancel)] = 1 - margin;
            hints[hint_index(Cancel)+1] = .945f;
        }
        return hints;
    }
    return hidden || (!service(top) && !ui.list.count && !ui.native_focus) ? anchors(ui) : Hints{};
}
}
#endif
