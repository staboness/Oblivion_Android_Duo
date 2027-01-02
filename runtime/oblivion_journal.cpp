#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_ui.h"
#include "oblivion_perf.h"
#include "oblivion_journal_policy.h"
#include "oblivion_pad_profile.h"
#include "oblivion_cheats.h"
#include "oblivion_journal_data.h"
#include "oblivion_menu_stack.h"
#include "oblivion_travel.h"
#include "oblivion_stock_map.h"
#include "oblivion_map_motion.h"
#include "oblivion_local_motion.h"
#include "oblivion_loot.h"
#include "oblivion_journal_map.h"
#include <SDL2/SDL.h>
#include <jni.h>
#include <array>
#include <atomic>
#include <cstdio>
#include <deque>
#include <mutex>
#include <string_view>
#include <vector>

extern "C" void bridge_view_rect(float *, float *, float *, float *);
using namespace oblivion_ui;
using namespace oblivion_journal;

extern "C" void platform_queue_key(int);
extern "C" int input_nintendo_layout(void);
extern "C" int input_oblivion_pad_id(void);
int oblivion_activate_layout();
void oblivion_journal_release_render_target();

void oblivion_close_native_journal() { platform_queue_key(SDL_SCANCODE_TAB); }

namespace {
enum Action { SectionAction = 1, PageAction, SelectRow, InspectRow, Close, Rotate, Answer, DropRow, Quantity };
enum Layout { Keyboard, Xbox, Switch, PlayStation, Touch };
constexpr std::array<const char *, 4> inventory_fields{"armor", "damage", "weight", "value"};
constexpr std::array<const char *, 4> magic_fields{"power", "duration", "magicka", nullptr};
struct Command {
    int op, arg, generation;
    bool touch = false;
};

std::atomic<bool> open{false}, owns_controls{false};
std::mutex shared;
std::deque<Command> commands;
std::string published;
jlong published_revision = 0;
MapMotion published_motion;

// The guest thread alone accesses tiles, row handles and preview transforms.
LocalMotion local_motion;
std::vector<Row> targets;
int target_generation = 0;
int selected = -1, inspected = -1;
std::string selected_tooltip;
int last_section = -1, last_page = -1;
uint32_t loot_root = 0;
uint32_t last_modal = 0;
uint32_t sampled_at = 0;
int layout = Keyboard, focus_row = -1;
float preview_angle = 0;
bool was_open = false;
TravelPrompt travel;
StockMapTouch stock_map;

bool travel_dialog(uint32_t manager) {
    return travel.pending && travel.observe(SDL_GetTicks(), oblivion_menu::Stack::read(manager),
                                             menu_tile(message_menu));
}

void prepare_selection(const MenuState &state) {
    const uint32_t next_loot = state.loot ? state.root : 0;
    if (state.section != last_section || state.page != last_page || next_loot != loot_root) {
        loot_root = next_loot;
        targets.clear();
        selected = inspected = focus_row = -1;
        selected_tooltip.clear();
        ++target_generation;
        last_section = state.section;
        last_page = state.page;
    }
    if (state.modal != last_modal) {
        ++target_generation;
        last_modal = state.modal;
    }
}

void publish(CPU *cpu, const MenuState &state) {
    if (!state) {
        std::lock_guard<std::mutex> lock(shared);
        published_motion = {};
        if (!published.empty() && published != "{}") { published = "{}"; ++published_revision; }
        return;
    }
    prepare_selection(state);
    std::vector<Row> rows;
    MapImage map;
    bool truncated = false;
    if (state.loot) {
        truncated = loot_rows(cpu, state.page, rows);
    } else if (state.section == Stats) {
        character_rows(cpu, state, rows);
    } else if (state.section == Map && state.page <= 2) {
        map = map_rows(state, rows);
        if (state.page == 1 && state.root == local_motion.root && !journal_policy::paused()) {
            for (auto &row : rows) if (row.player) {
                if (local_motion.pending) local_motion.anchor(row.x, row.y, map.width, map.height);
                // Touch/inspection also publishes a full snapshot between captures.
                // Keep the pin where the latest motion update placed it.
                LocalMotion::Point pin;
                if (local_motion.player_position(M32(0xB333C4), pin)) {
                    row.x = pin.x;
                    row.y = pin.y;
                }
                break;
            }
            local_motion.pending = false;
        }
    } else {
        truncated = list_rows(cpu, state, rows, inspected >= 0 && inspected < static_cast<int>(targets.size()) ? targets[inspected].tile : 0);
    }
    bool replaced = rows.size() != targets.size();
    if (!replaced) for (size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].tile != targets[i].tile || rows[i].name != targets[i].name) { replaced = true; break; }
    }
    if (replaced) { ++target_generation; selected = inspected = focus_row = -1; selected_tooltip.clear(); }
    if (state.section == Map && state.page == 4 && focus_row < 0) {
        for (size_t i = 0; i < rows.size(); ++i)
            if (rows[i].tracked) { focus_row = static_cast<int>(i); break; }
    }
    targets = std::move(rows);
    std::string json = "{\"section\":" + std::to_string(state.section) + ",\"page\":" + std::to_string(state.page)
            + ",\"layout\":" + std::to_string(layout)
            + ",\"generation\":" + std::to_string(target_generation) + ",\"selected\":" + std::to_string(selected);
    if (oblivion_pad_native_enabled()) {
        static oblivion_pad::Bindings last;
        static std::string bindings;
        const auto &current = oblivion_pad::profile().bindings;
        if (bindings.empty() || current.buttons != last.buttons) {
            last = current;
            bindings = last.json();
        }
        json += ",\"bindings\":";
        json += bindings;
    }
    json += ",\"padLayout\":" + std::to_string(oblivion_activate_layout())
            + ",\"inspected\":" + std::to_string(inspected) + ",\"focus\":" + std::to_string(focus_row) + ",\"rows\":[";
    MapMotion motion;
    bool first = true;
    for (const Row &row : targets) {
        if (!first) json += ',';
        first = false;
        json += "{\"name\":"; quote(json, row.name);
        json += ",\"detail\":"; quote(json, row.detail);
        json += ",\"icon\":"; quote(json, row.icon);
        if (!row.count.empty()) { json += ",\"count\":"; quote(json, row.count); }
        if (!row.condition.empty()) { json += ",\"condition\":"; quote(json, row.condition); }
        if (state.section == Inventory || state.section == Magic) {
            const auto &fields = state.section == Inventory ? inventory_fields : magic_fields;
            for (size_t i = 0; i < fields.size(); ++i) {
                if (!fields[i] || row.columns[i].empty()) continue;
                json += ",\""; json += fields[i]; json += "\":";
                quote(json, row.columns[i]);
            }
        }
        if (row.action) json += ",\"action\":true";
        if (row.equipped) json += ",\"equipped\":true";
        if (row.stolen) json += ",\"stolen\":true";
        if (!row.status_icon.empty()) { json += ",\"statusIcon\":"; quote(json, row.status_icon); }
        if (!row.kind.empty()) { json += ",\"kind\":"; quote(json, row.kind); }
        if (row.charge.maximum > 0) {
            json += ",\"charge\":{\"current\":" + std::to_string(row.charge.current)
                    + ",\"max\":" + std::to_string(static_cast<int>(row.charge.maximum)) + '}';
        }
        if (row.player) json += ",\"player\":true";
        if (row.objective) json += ",\"objective\":true";
        if (row.tracked) json += ",\"tracked\":true";
        if (state.section == Map && state.page >= 3) {
            json += ",\"questDate\":"; quote(json, row.quest_date);
        }
        if (row.marker) {
            if (row.player && !state.modal && !journal_policy::paused()) {
                motion.index = &row - targets.data();
                motion.start = json.size() + 1;
            }
            json += ",\"x\":" + std::to_string(row.x) + ",\"y\":" + std::to_string(row.y);
            if (row.player && motion.start) motion.xy_end = json.size();
            if (row.atlas) json += ",\"crop\":[" + std::to_string(row.crop_left) + ',' + std::to_string(row.crop_top) + ']';
            if (row.color != std::array<int, 3>{255, 255, 255}) {
                json += ",\"tint\":[" + std::to_string(row.color[0]) + ',' + std::to_string(row.color[1]) + ',' + std::to_string(row.color[2]) + ']';
            }
            if (row.angle != 0 || row.player) json += ",\"angle\":" + std::to_string(row.angle);
            if (row.player && motion.start) motion.end = json.size();
        }
        json += '}';
    }
    json += "]";
    if (state.loot) {
        json += ",\"loot\":true,\"weight\":";
        quote(json, loot_weight(state.root));
    }
    if (truncated) json += ",\"truncated\":true";
    json += ",\"map\":"; quote(json, map.path);
    json += ",\"mapRevision\":" + std::to_string(map.revision);
    json += ",\"mapCell\":" + std::to_string(map.cell);
    uint32_t player = M32(0xB333C4);
    uint32_t cell = guest_range(player, 0x44) ? M32(player + 0x40) : 0;
    json += ",\"localMapPreload\":" + std::to_string(oblivion_journal_cached_map(cell));
    if (state.section == Map && state.page <= 2) {
        json += ",\"mapAspect\":" + std::to_string(std::clamp(map.width / map.height, .5f, 2.f));
    }
    json += ",\"location\":"; quote(json, map.title);
    json += ",\"detail\":";
    quote(json, selected_tooltip);
    // Keep the modal payload last for suspend_snapshot().
    json += ",\"modal\":" + std::to_string(state.modal);
    if (state.modal == message_menu && state.section == Map && state.page == 2 && travel_dialog(state.manager))
        json += ",\"travel\":true";
    json += ",\"prompt\":"; quote(json, dialog_prompt(state));
    if (state.modal == quantity_menu) {
        uint32_t menu = menu_object(menu_tile(state.modal));
        if (guest_range(menu, 0x44)) {
            int amount = static_cast<int>(std::clamp(number(M32(menu + 0x30), user + 7, 1), 1.f, 1000000.f));
            json += ",\"amount\":" + std::to_string(amount);
        }
    }
    json += ",\"answers\":[";
    first = true;
    for (auto button : dialog_buttons(state)) {
        if (!first) json += ',';
        first = false;
        quote(json, flatten_text(button));
    }
    json += "]}";
    std::lock_guard<std::mutex> lock(shared);
    if (journal_policy::active() && json != published) {
        motion.compare(published_motion, published, json, published_revision + 1);
        published_motion = std::move(motion);
        published = std::move(json);
        ++published_revision;
    }
}

bool valid_row(const MenuState &state, int row, int generation) {
    if (generation != target_generation || row < 0 || row >= static_cast<int>(targets.size())) return false;
    uint32_t parent = targets[row].tile;
    if (!guest_range(state.menu, 0x28)) return false;
    for (int i = 0; i < 16 && guest_range(parent, 0x40); ++i, parent = M32(parent + 0x10)) {
        if (parent == state.root) return true;
    }
    return false;
}

void clear_inspection() {
    inspected = -1;
    selected_tooltip.clear();
}

void select_row(CPU *cpu, const MenuState &state, int row, int generation, bool activate) {
    if (generation != target_generation) return;
    if (!activate && row == -1) { clear_inspection(); return; }
    if (!valid_row(state, row, generation)) return;
    const auto &target = targets[row];
    focus_row = row;
    if (activate) {
        selected = row;
        clear_inspection();
        if (state.section == Map && state.page == 3 && target.action) {
            // History entries belong to one quest. Open the list without
            // passing the history index to the native quest selector.
            set_page(cpu, state, 4);
        } else if (target.action) {
            if (state.section == Map && state.page == 2 && target.atlas) travel.begin(SDL_GetTicks());
            // Only the engine can change the active quest and its objectives.
            call_tile(cpu, state.menu, target.tile, 3);
            // The off-screen map can still be on the synthetic stack here.
            // Only claim an actual modal until LiveMenuScope has unwound.
            if (travel.pending && oblivion_menu::Stack::read(state.manager).top == message_menu &&
                    travel_dialog(state.manager)) owns_controls.store(true);
        }
        return;
    }
    if (state.section == Inventory || state.section == Magic || state.section == Map) {
        inspected = row;
        selected_tooltip.clear();
        if (state.section == Inventory || state.section == Magic) {
            call(cpu, 0x57BD80, 0);
            call_tile(cpu, state.menu, target.tile, 4);
            selected_tooltip = effect_card();
            if (state.section == Inventory) {
                std::string description = inventory_description(cpu, target.tile);
                if (!description.empty()) {
                    if (!selected_tooltip.empty()) selected_tooltip += '\n';
                    selected_tooltip += description;
                }
            }
        }
    }
}

void drop_row(CPU *cpu, const MenuState &state, int row, int generation) {
    if (row != inspected || !valid_row(state, row, generation)) return;
    if (drop_inventory_row(cpu, state, targets[row].tile)) clear_inspection();
}

void answer(CPU *cpu, const MenuState &state, int button) {
    auto options = dialog_buttons(state);
    if (button < 0 || button >= static_cast<int>(options.size())) return;
    if (state.modal == message_menu && travel.dialog && !travel.accept()) return;
    call_tile(cpu, menu_object(menu_tile(state.modal)), options[button], 3);
}

void execute(CPU *cpu, const MenuState &state, const Command &command) {
    if (command.op == Answer && command.generation == target_generation) {
        answer(cpu, state, command.arg);
        return;
    }
    if (command.op == Quantity && command.generation == target_generation && state.modal == quantity_menu) {
        platform_queue_key(command.arg < 0 ? SDL_SCANCODE_LEFT : SDL_SCANCODE_RIGHT);
        return;
    }
    if (state.modal) return;
    switch (command.op) {
    case SectionAction:
        if (command.arg >= 0 && command.arg < 4 && command.arg != state.section) {
            call(cpu, show_section[command.arg], 0);
        }
        break;
    case PageAction: set_page(cpu, state, command.arg); break;
    case SelectRow: select_row(cpu, state, command.arg, command.generation, true); break;
    case InspectRow: select_row(cpu, state, command.arg, command.generation, false); break;
    case DropRow: drop_row(cpu, state, command.arg, command.generation); break;
    case Close: oblivion_close_native_journal(); break;
    case Rotate: preview_angle = std::remainder(preview_angle + command.arg * .001f, 6.2831853f); break;
    }
}

int controller_layout(SDL_JoystickID device) {
    if (int layout = oblivion_pad_prompt_layout()) return layout;
    if (device < 0) return input_nintendo_layout() ? Switch : Xbox;
    SDL_GameController *pad = SDL_GameControllerFromInstanceID(device);
    if (!pad) return input_nintendo_layout() ? Switch : Xbox;
    switch (SDL_GameControllerGetType(pad)) {
    case SDL_CONTROLLER_TYPE_PS3: case SDL_CONTROLLER_TYPE_PS4: case SDL_CONTROLLER_TYPE_PS5: return PlayStation;
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return Switch;
    default:
        if (SDL_GameControllerGetVendor(pad) == 0x054C) return PlayStation;
        return input_nintendo_layout() || SDL_GameControllerGetVendor(pad) == 0x057E ? Switch : Xbox;
    }
}

void enqueue(Command command) {
    std::lock_guard<std::mutex> lock(shared);
    if (journal_policy::active() && open.load() && commands.size() < 24) commands.push_back(command);
}

enum Navigation {
    PreviousSection = -1, NextSection = -2, PreviousPage = -3, NextPage = -4,
    PreviousRow = -5, NextRow = -6, Confirm = -7, Back = -8, Details = -9
};

void queue_pad(unsigned button) {
    if (input_nintendo_layout()) {
        if (button == SDL_CONTROLLER_BUTTON_A) button = SDL_CONTROLLER_BUTTON_B;
        else if (button == SDL_CONTROLLER_BUTTON_B) button = SDL_CONTROLLER_BUTTON_A;
        else if (button == SDL_CONTROLLER_BUTTON_X) button = SDL_CONTROLLER_BUTTON_Y;
        else if (button == SDL_CONTROLLER_BUTTON_Y) button = SDL_CONTROLLER_BUTTON_X;
    }
    switch (button) {
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: enqueue({PreviousSection, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: enqueue({NextSection, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: enqueue({PreviousPage, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: case SDL_CONTROLLER_BUTTON_Y: enqueue({NextPage, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_DPAD_UP: enqueue({PreviousRow, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: enqueue({NextRow, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_A: enqueue({Confirm, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_B: case SDL_CONTROLLER_BUTTON_START: enqueue({Back, 0, 0}); break;
    case SDL_CONTROLLER_BUTTON_X: enqueue({Details, 0, 0}); break;
    }
}

void execute_navigation(CPU *cpu, const MenuState &state, int command) {
    if (state.modal) {
        if (command == Confirm) answer(cpu, state, 0);
        else if (command == Back) answer(cpu, state, static_cast<int>(dialog_buttons(state).size()) - 1);
        else if (state.modal == quantity_menu && (command == PreviousPage || command == NextPage)) {
            execute(cpu, state, {Quantity, command == PreviousPage ? -1 : 1, target_generation});
        }
        return;
    }
    switch (command) {
    case PreviousSection: case NextSection:
        execute(cpu, state, {SectionAction, (state.section + (command == PreviousSection ? 3 : 1)) % 4, 0});
        break;
    case PreviousPage: case NextPage:
        set_page(cpu, state, (state.page + (command == PreviousPage ? 3 : 0)) % 5 + 1);
        break;
    case PreviousRow: case NextRow:
        if (!targets.empty()) {
            focus_row = std::clamp(focus_row + (command == PreviousRow ? -1 : 1), 0, static_cast<int>(targets.size()) - 1);
        }
        break;
    case Confirm:
        select_row(cpu, state, focus_row, target_generation, true);
        break;
    case Back: execute(cpu, state, {Close, 0, 0}); break;
    case Details: select_row(cpu, state, focus_row, target_generation, false); break;
    }
}

int navigation_key(int scancode) {
    switch (scancode) {
    case SDL_SCANCODE_UP: return PreviousSection;
    case SDL_SCANCODE_DOWN: return NextSection;
    case SDL_SCANCODE_LEFT: return PreviousPage;
    case SDL_SCANCODE_RIGHT: return NextPage;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return Confirm;
    case SDL_SCANCODE_ESCAPE: return Back;
    default: return 0;
    }
}
} // namespace

int oblivion_activate_layout() {
    return controller_layout(input_oblivion_pad_id());
}

bool oblivion_journal_open() { return journal_policy::active() && open.load(); }
bool oblivion_journal_paused() { return journal_policy::paused(); }
bool oblivion_travel_on_lower_screen() {
    return travel.pending && journal_policy::active() && !M8(0xB33415) &&
            travel.covers(SDL_GetTicks(), oblivion_menu::Stack::read(M32(interface_manager)),
                          menu_tile(message_menu));
}
bool oblivion_journal_rendering() { return oblivion_journal_paused() && static_cast<bool>(current_menu()); }
bool oblivion_journal_hides_ui() { return oblivion_journal_paused() && static_cast<bool>(current_menu(true)); }
float oblivion_journal_preview_angle() { return preview_angle; }

bool oblivion_journal_hide(uint32_t menu) {
    for (auto id : menu_ids) if (menu == id) return true;
    if (custom_dialog(menu))
        return !oblivion_menu::Stack::read(M32(interface_manager)).parent_service;
    return menu == magic_popup || menu == 0x3F3 || menu == 0x416;
}

extern "C" int oblivion_journal_input(const SDL_Event *event) {
    if (!journal_policy::active()) {
        if (event->type == SDL_WINDOWEVENT && event->window.event == SDL_WINDOWEVENT_FOCUS_LOST)
            stock_map = {};
        if (event->type != SDL_FINGERDOWN && event->type != SDL_FINGERMOTION && event->type != SDL_FINGERUP)
            return 0;
        if (!stock_map.root && event->type != SDL_FINGERDOWN) return 0;
        auto state = current_menu();
        if (!stock_map.root && state.section != Map) return 0;
        float x0, y0, x1, y1;
        bridge_view_rect(&x0, &y0, &x1, &y1);
        if (!(x1 > x0 && y1 > y0)) return 0;
        const auto &f = event->tfinger;
        auto phase = event->type == SDL_FINGERDOWN ? StockMapTouch::Down :
                     event->type == SDL_FINGERUP ? StockMapTouch::Up : StockMapTouch::Move;
        return stock_map.sample(phase, f.fingerId, (f.x - x0) / (x1 - x0), (f.y - y0) / (y1 - y0), state);
    }
    bool journal = owns_controls.load();
    if (event->type == SDL_CONTROLLERBUTTONDOWN) {
        layout = controller_layout(event->cbutton.which);
        if (journal) queue_pad(event->cbutton.button);
    } else if (event->type == SDL_CONTROLLERAXISMOTION && std::abs(event->caxis.value) > 16000) {
        layout = controller_layout(event->caxis.which);
        if (journal && event->caxis.axis == SDL_CONTROLLER_AXIS_RIGHTX) {
            enqueue({Rotate, event->caxis.value / 140, 0});
        }
    } else if (event->type == SDL_KEYDOWN || event->type == SDL_MOUSEBUTTONDOWN) {
        layout = Keyboard;
        if (journal && event->type == SDL_KEYDOWN) {
            int command = navigation_key(event->key.keysym.scancode);
            if (command) {
                if (!event->key.repeat) enqueue({command, 0, 0});
                return 1;
            }
        }
    } else if (journal && (event->type == SDL_FINGERDOWN || event->type == SDL_FINGERMOTION || event->type == SDL_FINGERUP)) {
        layout = Touch;
        if (event->type == SDL_FINGERMOTION) enqueue({Rotate, static_cast<int>(event->tfinger.dx * 6500), 0});
        return 1;
    }
    return 0;
}

extern "C" int oblivion_journal_owns_pad(void) { return journal_policy::active() && owns_controls.load(); }
extern "C" int oblivion_journal_is_open(void) { return oblivion_journal_paused() && oblivion_journal_open(); }

extern "C" void oblivion_journal_filter_keys(uint8_t *keys) {
    for (auto key : {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
                    SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER, SDL_SCANCODE_ESCAPE}) keys[key] = 0;
}

namespace {
// Use the original menu data providers, not the journal-opening functions.
// These four initializers create the XML data model without the character
// preview. All work happens on the guest render thread between game frames.
constexpr uint32_t create_menu[] = {0x5DCB70, 0x5AB5A0, 0x5B3760, 0x5BB6C0};
constexpr uint32_t refresh_menu[] = {0x5DCEF0, 0x5AADC0, 0x5B2B70, 0x5BB1B0};
int live_section = Stats;
int live_pages[4] = {1, 1, 1, 1};
uint32_t live_root = 0, live_player = 0, live_cell = 0;
bool suspended = false;

void set_visibility(CPU *cpu, uint32_t root, bool show) {
    if (!root) return;
    uint32_t args[] = {visible, show ? 0x40000000u : 0x3f800000u};
    call(cpu, 0x58CEB0, root, 2, args);
}

MenuState live_menu(uint32_t manager, int section) {
    MenuState state;
    state.manager = manager;
    state.root = menu_tile(menu_ids[section]);
    state.menu = menu_object(state.root);
    if (!guest_range(state.menu, 0x2C) || M32(state.menu) != menu_vtables[section]) return {};
    state.section = section;
    uint32_t page_tile = section == Map ? M32(state.menu + 0x28) : state.root;
    state.page = static_cast<int>(std::clamp(number(page_tile, user, 1), 1.f, 5.f));
    return state;
}

// A menu initializer may temporarily register a stack entry. Restore the
// gameplay interface state before returning to the engine. A real dialog
// caused by a user action (e.g. fast travel) keeps its own native stack entry.
struct LiveMenuScope {
    uint32_t manager, mode;
    uint8_t transition;
    uint32_t focus, active_tile, active_menu;
    LiveMenuScope(uint32_t m) : manager(m), mode(M32(m+8)),
        transition(M8(0xB42D54)), focus(M32(m+0x88)), active_tile(M32(m+0x98)), active_menu(M32(m+0x9C)) {}
    ~LiveMenuScope() {
        if (M32(interface_manager) != manager) return;
        uint32_t stack[10]{};
        int count = 0;
        for (int i = 0; i < 10; ++i) {
            uint32_t entry = M32(manager + 0xE0 + 4*i);
            if (!entry) break;
            bool auxiliary = entry == 1 || entry == magic_popup;
            for (auto menu : menu_ids) auxiliary |= entry == menu;
            if (!auxiliary) stack[count++] = entry;
        }
        for (int i = 0; i < 10; ++i) M32(manager + 0xE0 + 4*i) = stack[i];
        if (!count) {
            M32(manager+8) = mode;
            M8(0xB42D54) = transition;
            M32(manager+0x88) = focus;
            M32(manager+0x98) = active_tile;
            M32(manager+0x9C) = active_menu;
        }
    }
};

// In live mode the map is off the native stack. Forward only its own
// travel prompt to the same Answer path used by the paused journal.
bool live_travel_frame(CPU *cpu, uint32_t manager) {
    if (!travel_dialog(manager)) return false;
    auto state = live_menu(manager, Map);
    if (!state || state.page != 2 || M8(0xB33415)) { travel = {}; return false; }
    state.modal = message_menu;
    if (dialog_buttons(state).empty()) return false;
    suspended = false;
    open.store(true);
    owns_controls.store(true);
    std::deque<Command> pending;
    {
        std::lock_guard<std::mutex> lock(shared);
        commands.swap(pending);
    }
    if (last_modal != message_menu || SDL_GetTicks() - sampled_at >= 150) {
        publish(cpu, state);
        sampled_at = SDL_GetTicks();
    }
    for (const auto &command : pending) {
        if (command.op == Confirm || command.op == Back) execute_navigation(cpu, state, command.op);
        else if (command.op == Answer) execute(cpu, state, command);
        if (travel.answered) break;
    }
    return true;
}

void suspend_journal() {
    if (suspended) return;
    suspended = true;
    local_motion = {};
    std::lock_guard<std::mutex> lock(shared);
    published_motion = {};
    commands.clear();
    if (suspend_snapshot(published)) ++published_revision;
}
} // namespace

// Warm and update local-map render targets in the engine's gameplay input
// phase. Present is too late to generate their artwork: on that path DXVK
// can return successful readbacks of empty render targets.
void oblivion_journal_warm_map(CPU *cpu) {
    using journal_policy::Mode;
    if (journal_policy::mode() != Mode::Live && journal_policy::mode() != Mode::LiveNoNative) return;
    if (!was_open || suspended || !live_cell) return;
    uint32_t manager = M32(interface_manager), player = M32(0xB333C4);
    if (!guest_range(manager, 0x134) || !guest_range(player, 0x628) || player != live_player
            || M32(player + 0x40) != live_cell || M32(manager+0xE0)
            || M8(manager+8) == 4 || M8(0xB33415) || number(menu_tile(0x3EC), visible) != 2) return;
    const bool local_selected = live_section == Map && live_pages[Map] == 1;
    if (!local_selected && local_motion.root) local_motion = {};
    const bool cached = oblivion_journal_cached_map(live_cell) != 0;
    if (!local_selected && (cached || live_section == Map)) return;
    static uint32_t attempted_cell = 0, attempted_at = 0;
    static unsigned idle_misses = 0;
    uint32_t now = SDL_GetTicks();
    const float px = MF32(player + 0x2C), py = MF32(player + 0x30);
    if (!std::isfinite(px) || !std::isfinite(py)) return;
    bool recentered = false;
    if (local_selected && cached && local_motion.matches(live_root, live_cell)) {
        auto point = local_motion.rotate(px, py);
        recentered = local_motion.crossed(point);
        if (local_motion.ready && !local_motion.refresh(now, point)) return;
    }
    if (attempted_cell != live_cell || cached) idle_misses = 0;
    // Keep active map refresh responsive, but avoid repeatedly constructing
    // native render targets when a hidden map cannot yet be rendered.
    const uint32_t interval = local_selected ? 650u : std::min(15000u, 1500u << idle_misses);
    if (!recentered && attempted_cell == live_cell && now - attempted_at < interval) return;
    attempted_cell = live_cell;
    attempted_at = now;
    if (!local_selected) idle_misses = std::min(4u, idle_misses + 1);

    LiveMenuScope scope(manager);
    MenuState state = live_menu(manager, Map);
    if (!state) {
        call(cpu, create_menu[Map], 0);
        state = live_menu(manager, Map);
    }
    if (!state) return;
    // Never switch another visible Map & Quests page behind the user's back.
    if (live_section == Map && state.page != 1) return;
    const uint32_t old_flags = M32(state.menu+0x24);
    M32(state.menu+0x24) = 8;
    set_visibility(cpu, state.root, true);
    if (state.page != 1) set_page(cpu, state, 1);
    state = live_menu(manager, Map);
    if (state) {
        const uint32_t update = 1, force = 0;
        call(cpu, 0x58FBA0, state.root, 1, &update);
        call(cpu, 0x5BA4D0, 0, 1, &force);
        if (oblivion_journal_local_map(M32(state.menu+0x64), live_cell, recentered) && local_selected)
            local_motion.capture(now, state.root, live_cell, px, py);
        set_visibility(cpu, state.root, false);
        M32(state.menu+0x24) = old_flags;
    }
}

// Inventory while looting is an independent, read-only view. The upper
// container retains the pad, quantity dialogs and all transfer actions.
static void loot_frame(CPU *cpu, MenuState state) {
    owns_controls.store(false);
    open.store(true);
    bool entering = !was_open || loot_root != state.root;
    if (entering) {
        if (was_open) oblivion_journal_release_render_target();
        last_section = -1;
        preview_angle = 0;
    } else {
        state.page = last_page;
    }
    was_open = true;
    std::deque<Command> pending;
    {
        std::lock_guard<std::mutex> lock(shared);
        commands.swap(pending);
    }
    const uint32_t now = SDL_GetTicks();
    if (!entering && pending.empty() && now - sampled_at < 350) return;
    if (!entering) for (const Command &cmd : pending) {
        if (cmd.generation != target_generation) continue;
        if (cmd.op == PageAction && cmd.arg >= 1 && cmd.arg <= 5) {
            state.page = cmd.arg;
            break;
        }
        if ((cmd.op == InspectRow || cmd.op == SelectRow) && cmd.arg >= -1
                && cmd.arg < static_cast<int>(targets.size())) inspected = cmd.arg;
    }
    sampled_at = now;
    publish(cpu, state);
}

static void paused_journal_frame(CPU *cpu) {
    if (MenuState loot = loot_menu()) {
        loot_frame(cpu, loot);
        return;
    }
    if (loot_root) {
        // Never replay a tap against a different, actionable inventory.
        loot_root = 0;
        last_section = -1;
        sampled_at = 0;
        std::lock_guard<std::mutex> lock(shared);
        commands.clear();
    }
    MenuState state = journal_policy::active() ? current_menu() : MenuState{};
    open.store(static_cast<bool>(state));
    owns_controls.store(state && (!state.modal || custom_dialog(state.modal)) && !M8(0xB33415)); // Console open.
    if (!state) {
        if (was_open) {
            publish(cpu, state);
            oblivion_journal_release_render_target();
            std::lock_guard<std::mutex> lock(shared);
            commands.clear();
        }
        was_open = false;
        last_section = -1;
        preview_angle = 0;
        return;
    }
    was_open = true;
    std::deque<Command> pending;
    {
        std::lock_guard<std::mutex> lock(shared);
        commands.swap(pending);
    }
    prepare_selection(state);
    for (const auto &command : pending) {
        if (command.touch) layout = Touch;
        if (command.op < 0) execute_navigation(cpu, state, command.op);
        else execute(cpu, state, command);
        MenuState after = current_menu();
        if (!after || after.section != state.section || after.page != state.page || after.modal != state.modal) break;
    }
    uint32_t now = SDL_GetTicks();
    if (!pending.empty() || now - sampled_at >= 90) {
        sampled_at = now;
        publish(cpu, current_menu());
    }
}

void oblivion_journal_frame(CPU *cpu) {
    // Mode changes are applied on the guest thread. Discard handles belonging
    // to the previous native menu before starting the other provider.
    using journal_policy::Mode;
    static Mode previous_mode = Mode::Off;
    const Mode mode = journal_policy::mode();
    if (mode != previous_mode) {
        previous_mode = mode;
        stock_map = {};
        travel = {};
        loot_root = 0;
        was_open = false;
        last_section = -1;
        preview_angle = 0;
        local_motion = {};
        live_root = live_player = live_cell = 0;
        suspended = false;
        oblivion_journal_local_map(0);
        oblivion_journal_release_render_target();
    }
    if (mode == Mode::Off && stock_map.root) stock_map.apply(cpu, current_menu());
    if (mode == Mode::Paused) {
        if (travel.pending) travel_dialog(M32(interface_manager));
        paused_journal_frame(cpu);
        return;
    }
    uint32_t manager = M32(interface_manager);
    uint32_t player = M32(0xB333C4);
    bool in_world = journal_policy::active() && guest_range(manager, 0x134)
        && guest_range(player, 0x628) && M32(player) == 0xA73A0C && M32(player+0x40)
        && number(menu_tile(0x414), visible) != 2;
    if (in_world && live_player == player && live_section == Map && live_travel_frame(cpu, manager)) return;
    // A native message can already be visible while its answer tiles are
    // being built. Do not send the same press to the upper menu in that gap.
    owns_controls.store(in_world && travel.dialog && oblivion_travel_on_lower_screen());
    if (!in_world) {
        travel = {};
        open.store(false);
        if (was_open) {
            publish(cpu, {});
            oblivion_journal_local_map(0);
            std::lock_guard<std::mutex> lock(shared);
            commands.clear();
        }
        was_open = false;
        last_section = -1;
        local_motion = {};
        live_root = live_player = live_cell = 0;
        return;
    }
    // Ordinary pause, loading, dialogue, console and native Tab are owned by
    // the game. Keep the last lower-screen page but don't accept actions.
    if (M32(manager+0xE0) || M8(manager+8) == 4 || M8(0xB33415)
            || number(menu_tile(0x3EC), visible) != 2) {
        open.store(false);
        live_root = 0;
        suspend_journal();
        return;
    }
    if (!was_open || live_player != player) {
        live_section = Stats;
        std::fill(std::begin(live_pages), std::end(live_pages), 1);
        live_root = 0;
        last_section = -1;
        live_player = player;
    }
    uint32_t cell = M32(player+0x40);
    if (cell != live_cell) {
        local_motion = {};
        live_cell = cell;
        if (live_section == Map) live_root = 0;
        oblivion_journal_local_map(0);
    }
    was_open = true;
    open.store(true);
    std::deque<Command> pending;
    {
        std::lock_guard<std::mutex> lock(shared);
        commands.swap(pending);
    }
    uint32_t now = SDL_GetTicks();
    bool periodic = pending.empty() && !suspended && live_root && !last_modal;
    if (local_motion.root && (live_section != Map || live_pages[Map] != 1)) local_motion = {};
    if (periodic && local_motion.matches(live_root, cell) && menu_tile(menu_ids[Map]) == live_root) {
        if (local_motion.pending) {
            periodic = false; // Publish a newly captured grid and anchor its player once.
        } else if (local_motion.ready) {
            if (now - local_motion.sent < 80) return;
            local_motion.sent = now;
            LocalMotion::Point pin;
            if (!local_motion.player_position(player, pin)) return;
            std::lock_guard<std::mutex> lock(shared);
            if (published_motion.move(published, pin.x, pin.y)) ++published_revision;
            return;
        }
    }
    if (periodic && now - sampled_at < 650) return;
    if (live_section == Map && live_pages[Map] <= 2) {
        static MapSampler sample;
        if (!sample.due(now, MF32(player + 0x2C), MF32(player + 0x30), !periodic)) return;
    }
    suspended = false;
    LiveMenuScope scope(manager);
    MenuState state = live_menu(manager, live_section);
    // Initializers replace native roots. Never keep a row handle across a
    // replacement or native menu session.
    bool created = !state || state.root != live_root;
    if (created) {
        if (live_section != Map || !state || !oblivion_journal_cached_map(cell)) {
            call(cpu, create_menu[live_section], 0);
            state = live_menu(manager, live_section);
        }
        if (!state) { open.store(false); return; }
        live_root = state.root;
        last_section = -1;
    }
    const uint32_t old_flags = M32(state.menu+0x24);
    M32(state.menu+0x24) = 8;
    set_visibility(cpu, state.root, true);
    if (created) {
        set_page(cpu, state, live_pages[live_section]);
        state = live_menu(manager, live_section);
        if (!state) { open.store(false); live_root = 0; return; }
    }
    // Revalidate currently displayed row handles before performing an action.
    // Periodic updates also reflect loot, skill changes and equipped items.
    if (!created && pending.empty() && !(state.section == Map && state.page == 1)) call(cpu, refresh_menu[live_section], state.section == Stats ? state.menu : 0);
    state = live_menu(manager, live_section);
    publish(cpu, state);
    for (const auto &command : pending) {
        if (command.touch) layout = Touch;
        if (command.op == SectionAction && command.arg >= 0 && command.arg < 4) {
            if (live_section != command.arg) {
                live_section = command.arg;
                live_root = 0;
                break;
            }
        } else if (command.op == PageAction) {
            set_page(cpu, state, command.arg);
            state = live_menu(manager, live_section);
            live_pages[live_section] = state.page;
            publish(cpu, state);
            break;
        } else if (command.op == SelectRow || command.op == InspectRow || command.op == DropRow) {
            execute(cpu, state, command);
            // The engine may recreate the root as part of a native action.
            state = live_menu(manager, live_section);
            if (state) {
                if (state.section == Map) live_pages[Map] = state.page;
                publish(cpu, state);
            }
            break;
        }
    }
    sampled_at = now;
    if (state) {
        set_visibility(cpu, state.root, false);
        M32(state.menu+0x24) = old_flags;
    }
    // Hover populates the original effect card. Don't leave that popup visible
    // on the main screen once the text has been copied.
    call(cpu, 0x57BD80, 0);
}

extern "C" JNIEXPORT void JNICALL
Java_com_tj_oblivion_DuoJournal_enable(JNIEnv *, jclass, jboolean active, jboolean paused, jboolean disabled) {
    oblivion_cheats_reset();
    std::lock_guard<std::mutex> lock(shared);
    journal_policy::configure(active, paused, disabled);
    open.store(false);
    owns_controls.store(false);
    commands.clear();
    published_motion = {};
    published.clear();
    ++published_revision;
}

extern "C" JNIEXPORT void JNICALL
Java_com_tj_oblivion_DuoJournal_request(JNIEnv *, jclass, jint op, jint arg, jint generation, jboolean touch) {
    if (op < SectionAction || op > Quantity) return;
    enqueue({op, arg, generation, touch == JNI_TRUE});
}

extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_tj_oblivion_DuoJournal_read(JNIEnv *env, jclass, jlongArray version, jlong previous, jboolean incremental) {
    std::lock_guard<std::mutex> lock(shared);
    if (previous == published_revision || published.empty()) return nullptr;
    const auto &packet = incremental && published_motion.usable(previous) ? published_motion.delta : published;
    auto transfer = duo_start();
    auto bytes = env->NewByteArray(packet.size());
    if (!bytes) return nullptr;
    env->SetByteArrayRegion(bytes, 0, packet.size(), reinterpret_cast<const jbyte *>(packet.data()));
    env->SetLongArrayRegion(version, 0, 1, &published_revision);
    duo_elapsed(DUO_journal_copy, transfer);
    duo_value(DUO_journal_bytes, packet.size());
    return bytes;
}
#endif
