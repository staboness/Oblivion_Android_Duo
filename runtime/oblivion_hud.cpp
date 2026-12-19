#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_ui.h"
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
bool oblivion_journal_open();
bool oblivion_journal_paused();
bool oblivion_journal_hides_ui();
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
constexpr std::array<uint32_t, 5> kHudMenuIds = {
    0x3EC, // HUDMainMenu
    0x3ED, // HUDInfoMenu
    0x3EE, // HUDReticle
    0x3F2, // HUDSubtitleMenu
    0x415, // BreathMenu
};

struct Snapshot {
    // Current and maximum health, magicka, fatigue, followed by compass degrees.
    std::array<float, 9> values{};
    // Weapon name and icon path, then magic name and icon path.
    std::array<std::string, 4> equipment;
};

std::atomic<bool> observing{false};
std::mutex snapshot_lock;
Snapshot snapshot;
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

void read_equipment(CPU *c, uint32_t menu, uint32_t player, uint32_t process, Snapshot &next) {
    const uint32_t worn = 1;
    uint32_t entry = call(c, kGetEquippedWeapon, process, 1, &worn);
    uint32_t weapon = guest_range(entry, 12) ? M32(entry + 8) : 0;
    if (guest_range(weapon, 0x54) && M8(weapon + 4) == 0x21) {
        WeaponCharge charge = oblivion_weapon_charge(entry);
        next.values[7] = charge.current;
        next.values[8] = charge.maximum;
        next.equipment[0] = read_bs_string(weapon + 0x28, 240);
        next.equipment[1] = read_bs_string(weapon + 0x4C, 320);
        if (next.equipment[1].empty()) next.equipment[1] = tile_icon(M32(menu + 0x38));
    }

    uint32_t magic = call(c, kGetActiveMagic, player);
    if (guest_range(magic, 0x1C)) {
        next.equipment[2] = read_bs_string(magic + 4, 240);
        next.equipment[3] = tile_icon(M32(menu + 0x3C));
        if (next.equipment[3].empty()) {
            uint32_t effect = M32(magic + 0x10);
            uint32_t setting = guest_range(effect, 0x20) ? M32(effect + 0x1C) : 0;
            if (guest_range(setting, 0x50)) next.equipment[3] = read_bs_string(setting + 0x48, 320);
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
    Snapshot next;
    bool valid = guest_range(menu, 0x44) && M32(menu) == kHudVtable && read_snapshot(c, menu, next);
    std::lock_guard<std::mutex> lock(snapshot_lock);
    if (!observing.load(std::memory_order_relaxed)) return;
    if (!valid) {
        ready = false;
        return;
    }
    if (!ready) {
        LOG("duo HUD: live values HP %.1f/%.1f, magicka %.1f/%.1f, fatigue %.1f/%.1f",
            next.values[0], next.values[1], next.values[2], next.values[3], next.values[4], next.values[5]);
    }
    if (!ready || next.values != snapshot.values || next.equipment != snapshot.equipment) {
        snapshot = std::move(next);
        ++revision;
    }
    ready = true;
}
} // namespace

// NiCullingProcess::Cull is called by InterfaceManager with the 2D scene as
// its second argument. Preserve the tiles and their traits for game updates.
extern "C" void __wrap_f_70E0A0(CPU *c) {
    uint32_t scene = M32(interface_scene);
    uint32_t active_scene = M32(c->r[4] + 8);
    if (!oblivion_journal_paused() || !observing.load(std::memory_order_relaxed) || !scene || active_scene != scene) {
        __real_f_70E0A0(c);
        return;
    }

    std::array<uint32_t, 24> hidden_nodes;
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

    for (uint32_t menu_id : kHudMenuIds) hide_tile(menu_tile(menu_id));
    bool journal = oblivion_journal_hides_ui();
    if (journal) for (uint32_t menu = first_menu; menu <= 0x41B; ++menu) {
        if (oblivion_journal_hide(menu)) hide_tile(menu_tile(menu));
    }
    // The crosshair can also be attached directly to InterfaceManager.
    uint32_t manager = M32(interface_manager);
    if (guest_range(manager, kInterfaceReticle + 4)) hide_tile(M32(manager + kInterfaceReticle));
    if (journal && guest_range(manager, 0x134) && M32(manager + 0xE4) == 0) {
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

extern "C" void oblivion_hud_setup_guest(void) {
    if (M32(kHudUpdateSlot) != kHudUpdate || M32(kPlayerVtable + 0xA2 * 4) != kGetCurrentValue
            || M32(kHighProcess + 0x3B * 4) != kGetEquippedWeapon) {
        LOG("duo HUD: unrecognized Oblivion layout");
        return;
    }
    M32(kHudUpdateSlot) = rt_thunk(update_hud, "Oblivion HUD update");
    LOG("duo HUD: observing Oblivion's HUD update");
}

void oblivion_hud_frame(CPU *c) {
    oblivion_journal_frame(c);
    oblivion_cheats_frame(c);
    if (!observing.load(std::memory_order_relaxed) || !in_main_menu()) return;
    std::lock_guard<std::mutex> lock(snapshot_lock);
    ready = false;
}

extern "C" JNIEXPORT void JNICALL
Java_com_tj_oblivion_OblivionHud_observe(JNIEnv *, jclass, jboolean active) {
    std::lock_guard<std::mutex> lock(snapshot_lock);
    ready = false;
    observing.store(active, std::memory_order_relaxed);
}

extern "C" JNIEXPORT jlong JNICALL
Java_com_tj_oblivion_OblivionHud_readSnapshot(JNIEnv *env, jclass, jfloatArray values, jobjectArray equipment,
                                           jlong previous) {
    Snapshot copy;
    jlong version;
    {
        std::lock_guard<std::mutex> lock(snapshot_lock);
        if (!ready) return 0;
        version = revision;
        if (version == previous) return version;
        copy = snapshot;
    }
    env->SetFloatArrayRegion(values, 0, copy.values.size(), copy.values.data());
    for (size_t i = 0; i < copy.equipment.size(); ++i) {
        const std::string &text = copy.equipment[i];
        jbyteArray bytes = env->NewByteArray(text.size());
        if (!bytes) return 0;
        env->SetByteArrayRegion(bytes, 0, text.size(), reinterpret_cast<const jbyte *>(text.data()));
        env->SetObjectArrayElement(equipment, i, bytes);
        env->DeleteLocalRef(bytes);
    }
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
