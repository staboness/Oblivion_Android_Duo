#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_ui.h"
#include "oblivion_perf.h"
#include "oblivion_hud_effects.h"
#include "oblivion_hud_compass.h"
#include "oblivion_journal_policy.h"
#include "oblivion_hud_snapshot.h"
#include "oblivion_hud_target.h"
#include "oblivion_menu_input.h"
#include "oblivion_pad_profile.h"
#include "oblivion_pad.h"
#include "oblivion_prompt_layout.h"
#include "oblivion_cheats.h"
#include <SDL2/SDL.h>
#include <jni.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

bool decode_dds_icon(const uint8_t *data, size_t size, std::vector<int32_t> &result);
extern "C" void __real_f_70E0A0(CPU *c);
extern "C" void bridge_view_rect(float *, float *, float *, float *);
int oblivion_activate_layout();
bool oblivion_journal_open();
bool oblivion_journal_paused();
bool oblivion_journal_hides_ui();
bool oblivion_travel_on_lower_screen();
bool oblivion_journal_hide(uint32_t menu);
void oblivion_journal_frame(CPU *c);

namespace {
using namespace oblivion_ui;

// Oblivion 1.2.0.416. The original HUD calls these same player methods.
constexpr uint32_t kPlayer = 0x00B333C4;
constexpr uint32_t kPlayerVtable = 0x00A73A0C;
constexpr uint32_t kHudVtable = 0x00A6BEE4;
constexpr uint32_t kHudUpdateSlot = kHudVtable + 0x0B * 4;
constexpr uint32_t kHudUpdate = 0x005A6DE0;
constexpr uint32_t kGetCurrentValue = 0x0065E110;
constexpr uint32_t kGetBaseValue = 0x005EAD00;
constexpr uint32_t kGetMaxModifier = 0x0065D270;
constexpr uint32_t kGetActiveMagic = 0x0065D4A0;
constexpr uint32_t kGetEquippedWeapon = 0x0064B240;
constexpr uint32_t kHighProcess = 0x00A71814;
constexpr uint32_t kMiddleHighProcess = 0x00A72684;
constexpr uint32_t kCompassTile = 0x40;
constexpr uint32_t kTitleMenuId = 0x414;
constexpr uint32_t kInterfaceReticle = 0x80;
constexpr uint32_t kConsoleOpen = 0x00B33415;
// Only the persistent HUD is replaced on the lower display. The game owns
// BreathMenu (0x415) and HUDSubtitleMenu (0x3F2), including their visibility.
constexpr uint32_t kHudMainMenu = 0x3EC;

using oblivion_hud::Snapshot;
oblivion_hud::Changes changes;

std::atomic<bool> observing{false};
std::mutex snapshot_lock;
Snapshot snapshot;
oblivion_menu::Hints menu_hints{};
using ViewRect = std::array<float, 4>;
ViewRect viewport{};
jlong revision;
bool ready;

std::string tile_icon(uint32_t tile) {
    return string(tile, filename, 320);
}

float read_guest_float(CPU *c, uint32_t fn, uint32_t self, int argc, const uint32_t *args) {
    CPU saved = *c;
    c->r[1] = self;
    rt_invoke(c, fn, argc, args);
    float result = static_cast<float>(c->st[c->top & 7]);
    *c = saved;
    return result;
}

bool in_main_menu() {
    return number(menu_tile(kTitleMenuId), visible) == 2;
}

// Reuse the game's lower-left text tile so it follows the actual menu
// canvas in every display mode, including when there is no secondary HUD.
std::string title_version;
void update_title_version(CPU *cpu, bool main) {
    static uint32_t last_check;
    if (!main) { last_check = 0; return; }
    uint32_t root = menu_tile(kTitleMenuId);
    if (title_version.empty() || number(root, user + 1) != 2) return;
    const uint32_t now = SDL_GetTicks();
    if (last_check && now - last_check < 500) return;
    last_check = now;
    uint32_t label = find_tile(root, "version", 2);
    if (!label || number(label, id) != 9 || !value(label, text)) return;
    // The title animation can reset the initial placeholder after creation.
    if (string(label, text, 64) == title_version) return;
    uint32_t size = static_cast<uint32_t>(title_version.size() + 1);
    uint32_t buffer = gmalloc(size);
    if (!buffer) return;
    std::memcpy(GPTR(buffer), title_version.c_str(), size);
    const uint32_t args[] = {text, buffer};
    call(cpu, 0x58CED0, label, 2, args); // Tile::UpdateString copies the value.
    gfree(buffer);
    auto set = [&](uint32_t trait, float val) {
        uint32_t update[] = {trait, 0};
        std::memcpy(&update[1], &val, sizeof(val));
        call(cpu, 0x58CEB0, label, 2, update);
    };
    // Keep the text above the bottom crop and readable on the leather strip.
    set(y, 916);
    set(0xFCC, 213); set(0xFCD, 183); set(0xFCE, 143);
    set(visible, 2); set(alpha, 230);
}

void read_equipment(CPU *c, uint32_t menu, uint32_t player, uint32_t process, Snapshot &next) {
    const uint32_t worn = 1;
    uint32_t entry = call(c, kGetEquippedWeapon, process, 1, &worn);
    uint32_t weapon = guest_range(entry, 12) ? M32(entry + 8) : 0;
    if (guest_range(weapon, 0x54) && M8(weapon + 4) == 0x21) {
        WeaponCharge charge = oblivion_weapon_charge(entry);
        next.values[7] = charge.current;
        next.values[8] = charge.maximum;
        next.fields[0] = read_bs_string(weapon + 0x28, 240);
        next.fields[1] = read_bs_string(weapon + 0x4C, 320);
        if (next.fields[1].empty()) next.fields[1] = tile_icon(M32(menu + 0x38));
    }

    uint32_t magic = call(c, kGetActiveMagic, player);
    if (guest_range(magic, 0x1C)) {
        next.fields[2] = read_bs_string(magic + 4, 240);
        next.fields[3] = tile_icon(M32(menu + 0x3C));
        if (next.fields[3].empty()) {
            uint32_t effect = M32(magic + 0x10);
            uint32_t setting = guest_range(effect, 0x20) ? M32(effect + 0x1C) : 0;
            if (guest_range(setting, 0x50)) next.fields[3] = read_bs_string(setting + 0x48, 320);
        }
    }
}

bool read_snapshot(CPU *c, uint32_t menu, Snapshot &next) {
    uint32_t player = M32(kPlayer);
    if (!guest_range(player, 0x628) || M32(player) != kPlayerVtable || !M32(player + 0x40)) return false;
    uint32_t process = M32(player + 0x58);
    if (!guest_range(process, 0xE8) || (M32(process) != kHighProcess && M32(process) != kMiddleHighProcess)) {
        return false;
    }
    for (uint32_t av = 8; av <= 10; ++av) {
        const uint32_t args[] = {0, av};
        float current = read_guest_float(c, kGetCurrentValue, player, 1, &av);
        float maximum = read_guest_float(c, kGetBaseValue, player, 1, &av)
                + read_guest_float(c, kGetMaxModifier, player, 2, args);
        if (!std::isfinite(current) || !std::isfinite(maximum)) return false;
        next.values[(av - 8) * 2] = current;
        next.values[(av - 8) * 2 + 1] = maximum;
    }

    // The HUD's own compass trait includes camera and cell north offsets.
    float bearing = number(M32(menu + kCompassTile), user, MF32(player + 0x28) * 57.29578f);
    next.values[6] = std::isfinite(bearing) ? std::fmod(std::fmod(bearing, 360.0f) + 360.0f, 360.0f) : -1;
    read_equipment(c, menu, player, process, next);
    if (oblivion_journal_paused()) next.fields[4] = oblivion_hud::positive_effects(player);
    if (journal_policy::active())
        next.fields[6] = oblivion_hud::quest_bearings(M32(menu + kCompassTile));
    if (oblivion_journal_paused() || input_oblivion_pad_connected()) {
        next.fields[5] = oblivion_hud::action_text();
        if (!next.fields[5].empty()) {
            next.values[9] = float(oblivion_activate_layout());
            if (oblivion_pad_native_enabled())
                next.values[10] = float(oblivion_pad::profile().bindings.buttons[oblivion_pad::Activate]);
            oblivion_prompt::reticle_anchor(menu_tile(oblivion_hud::hud_reticle),
                                            next.reticle[0], next.reticle[1]);
        }
    }
    return true;
}

void update_hud(CPU *c) {
    uint32_t menu = c->r[1];
    rt_call(c, kHudUpdate);
    if (!observing.load(std::memory_order_relaxed)) return;
    static Uint32 last_sample;
    Uint32 now = SDL_GetTicks();
    if (now - last_sample < 100) return;
    last_sample = now;
    auto capture = duo_start();
    Snapshot next;
    bool valid = guest_range(menu, 0x44) && M32(menu) == kHudVtable && read_snapshot(c, menu, next);
    std::lock_guard<std::mutex> lock(snapshot_lock);
    if (!observing.load(std::memory_order_relaxed)) return;
    if (!valid) {
        if (ready) ++revision;
        ready = false;
        return;
    }
    if (!ready) {
        LOG("duo HUD: live values HP %.1f/%.1f, magicka %.1f/%.1f, fatigue %.1f/%.1f",
            next.values[0], next.values[1], next.values[2], next.values[3], next.values[4], next.values[5]);
    }
    if (!ready || next.values != snapshot.values || next.fields != snapshot.fields ||
            next.reticle != snapshot.reticle) {
        changes.record(++revision, snapshot, next, !ready);
        snapshot = std::move(next);
    }
    ready = true;
    duo_elapsed(DUO_hud_capture, capture);
}
} // namespace

// NiCullingProcess::Cull is called by InterfaceManager with the 2D scene as
// its second argument. Preserve the tiles and their traits for game updates.
extern "C" void __wrap_f_70E0A0(CPU *c) {
    uint32_t scene = M32(interface_scene);
    uint32_t active_scene = M32(c->r[4] + 8);
    if (!observing.load(std::memory_order_relaxed) || !scene) {
        __real_f_70E0A0(c);
        return;
    }
    uint32_t manager = M32(interface_manager);
    bool interface_layer = guest_range(manager, 0x134) &&
            (active_scene == scene || active_scene == M32(manager + 0x58));
    bool travel = interface_layer && oblivion_travel_on_lower_screen();
    bool cursor = interface_layer && (travel || oblivion_menu::hide_cursor());
    if (active_scene != scene && !cursor) {
        __real_f_70E0A0(c);
        return;
    }

    constexpr size_t menu_count = 0x41B - first_menu + 1;
    // Main HUD, travel prompt, three reticle/info nodes and cursor.
    std::array<uint32_t, menu_count + 6> hidden_nodes;
    size_t hidden_count = 0;
    auto hide_tile = [&](uint32_t tile) {
        if (!guest_range(tile, scene_node + 4)) return;
        uint32_t node = M32(tile + scene_node);
        if (!guest_range(node, node_flags + 2)) return;
        uint16_t &flags = M16(node + node_flags);
        if (flags & app_culled) return;
        flags |= app_culled;
        hidden_nodes[hidden_count++] = node;
    };

    if (active_scene == scene && oblivion_journal_paused()) {
        hide_tile(menu_tile(kHudMainMenu));
    }
    if (travel) hide_tile(menu_tile(0x3E9));
    bool journal = active_scene == scene && oblivion_journal_hides_ui();
    if (journal) for (uint32_t menu = first_menu; menu <= 0x41B; ++menu) {
        if (oblivion_journal_hide(menu)) hide_tile(menu_tile(menu));
    }
    // HUDReticle owns the crosshair, sneak eye and target health. In the
    // world let the game's own visibility rules control both attachment paths.
    if (journal) {
        hide_tile(menu_tile(oblivion_hud::hud_reticle));
        hide_tile(menu_tile(oblivion_hud::hud_info));
        if (guest_range(manager, kInterfaceReticle + 4)) hide_tile(M32(manager + kInterfaceReticle));
    }
    if (cursor || (journal && guest_range(manager, 0x134) && M32(manager + 0xE4) == 0)) {
        hide_tile(M32(manager + 0x1C));
    }

    __real_f_70E0A0(c);
    for (size_t i = 0; i < hidden_count; ++i) M16(hidden_nodes[i] + node_flags) &= ~app_culled;
}

bool oblivion_hud_hides_touch_overlay(void) {
    if (!oblivion_journal_paused() || !observing.load(std::memory_order_relaxed) || M8(kConsoleOpen)) return false;
    if (oblivion_journal_open()) return true;
    std::lock_guard<std::mutex> lock(snapshot_lock);
    return ready;
}

extern "C" void oblivion_hud_setup_guest(const char *version) {
    if (M32(kHudUpdateSlot) != kHudUpdate || M32(kPlayerVtable + 0xA2 * 4) != kGetCurrentValue
            || M32(kHighProcess + 0x3B * 4) != kGetEquippedWeapon) {
        LOG("duo HUD: unrecognized Oblivion layout");
        return;
    }
    if (version && *version) title_version = std::string("Oblivion Duo ") + version;
    M32(kHudUpdateSlot) = rt_thunk(update_hud, "Oblivion HUD update");
    oblivion_menu::install_lockpick_input();
    LOG("duo HUD: observing Oblivion's HUD update");
}

void oblivion_hud_frame(CPU *c) {
    auto hints = oblivion_menu::frame(c);
    auto journal_start = duo_start();
    oblivion_journal_frame(c);
    duo_elapsed(DUO_journal_frame, journal_start);
    if (oblivion_travel_on_lower_screen()) hints = {};
    oblivion_cheats_frame(c);
    bool main = in_main_menu();
    update_title_version(c, main);
    if (!observing.load(std::memory_order_relaxed)) return;
    bool modal = !oblivion_hud::world_input();
    // Sample on the render thread, using the same fitted rectangle as Present.
    ViewRect rect{};
    bridge_view_rect(&rect[0], &rect[1], &rect[2], &rect[3]);
    std::lock_guard<std::mutex> lock(snapshot_lock);
    if (main && ready) {
        ready = false;
        ++revision;
    }
    // HUDMainMenu can stop ticking during a native menu. Publish its
    // controls separately so they also disappear on the first world frame.
    bool show_buttons = hints != oblivion_menu::Hints{};
    int layout = show_buttons ? oblivion_activate_layout() : 0;
    if (viewport != rect || menu_hints != hints || (modal && !snapshot.fields[5].empty())
            || (show_buttons && snapshot.values[9] != layout)) {
        viewport = rect;
        menu_hints = hints;
        if (modal && !snapshot.fields[5].empty()) {
            snapshot.fields[5].clear();
            changes.fields[5] = revision + 1;
        }
        if (show_buttons) snapshot.values[9] = float(layout);
        ++revision;
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_tj_oblivion_OblivionHud_observe(JNIEnv *, jclass, jboolean active) {
    std::lock_guard<std::mutex> lock(snapshot_lock);
    ready = false;
    menu_hints = {};
    observing.store(active, std::memory_order_relaxed);
}

extern "C" JNIEXPORT jlong JNICALL
Java_com_tj_oblivion_OblivionHud_readSnapshot(JNIEnv *env, jclass, jfloatArray values, jobjectArray fields,
                                           jlong previous) {
    Snapshot copy;
    oblivion_menu::Hints hints;
    ViewRect rect;
    auto copy_start = duo_start();
    std::array<float, 2> flags{}; // player ready, WebView content changed
    unsigned changed = 0;
    jlong version;
    {
        std::lock_guard<std::mutex> lock(snapshot_lock);
        if (!ready && menu_hints == oblivion_menu::Hints{}) return 0;
        version = revision;
        if (version == previous) return version;
        copy.values = snapshot.values;
        copy.reticle = snapshot.reticle;
        if (ready) {
            flags[0] = 1.f;
            flags[1] = previous <= 0 || changes.web > previous ? 1.f : 0.f;
            changed = changes.copy_since(previous, snapshot, copy);
        }
        hints = menu_hints;
        rect = viewport;
    }
    env->SetFloatArrayRegion(values, 0, copy.values.size(), copy.values.data());
    env->SetFloatArrayRegion(values, copy.values.size(), hints.size(), hints.data());
    constexpr jsize offset = copy.values.size() + hints.size();
    env->SetFloatArrayRegion(values, offset, rect.size(), rect.data());
    env->SetFloatArrayRegion(values, offset + rect.size(), copy.reticle.size(), copy.reticle.data());
    env->SetFloatArrayRegion(values, offset + rect.size() + copy.reticle.size(), flags.size(), flags.data());
    size_t transferred = sizeof(float) * (offset + rect.size() + copy.reticle.size() + flags.size());
    for (size_t i = 0; i < copy.fields.size(); ++i) {
        if (!(changed & (1u << i))) continue;
        const std::string &text = copy.fields[i];
        transferred += text.size();
        jbyteArray bytes = env->NewByteArray(text.size());
        if (!bytes) return 0;
        env->SetByteArrayRegion(bytes, 0, text.size(), reinterpret_cast<const jbyte *>(text.data()));
        env->SetObjectArrayElement(fields, i, bytes);
        env->DeleteLocalRef(bytes);
    }
    duo_elapsed(DUO_hud_copy, copy_start);
    duo_value(DUO_hud_bytes, transferred);
    return version;
}

extern "C" JNIEXPORT jintArray JNICALL
Java_com_tj_oblivion_HudIconLoader_decodeDds(JNIEnv *env, jclass, jbyteArray encoded) {
    jsize size = env->GetArrayLength(encoded);
    if (size < 128 || size > 8 * 1024 * 1024) return nullptr;
    std::vector<uint8_t> data(size);
    env->GetByteArrayRegion(encoded, 0, size, reinterpret_cast<jbyte *>(data.data()));
    std::vector<int32_t> pixels;
    if (!decode_dds_icon(data.data(), data.size(), pixels)) return nullptr;
    jintArray result = env->NewIntArray(pixels.size());
    if (result) env->SetIntArrayRegion(result, 0, pixels.size(), pixels.data());
    return result;
}
#endif
