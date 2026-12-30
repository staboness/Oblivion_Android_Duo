#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_cheats.h"
#include <SDL2/SDL.h>
#include <jni.h>
#include <atomic>
#include <cstdio>
#include <mutex>

bool oblivion_journal_open();
bool oblivion_journal_paused();
extern "C" void platform_queue_key(int);
namespace {
using namespace oblivion_ui;
// TES4 1.2.0.416. All guest pointers and engine calls stay on the game thread.
constexpr uint32_t kPlayer = 0xB333C4, kPlayerVtable = 0xA73A0C, kGodMode = 0xB3BB06;
constexpr uint32_t kCollisionOff = 0xB33A34;
constexpr uint8_t kContainerChanges = 0x1A, kWorn = 0x1B, kWornLeft = 0x1C,
                  kHealth = 0x2B, kCharge = 0x2E, kWeapon = 0x21, kArmor = 0x14;
uint32_t extra(uint32_t list, uint8_t type) {
    if (!guest_range(list, 8)) return 0;
    uint32_t node = M32(list + 4);
    for (unsigned i = 0; i < 256 && guest_range(node, 16); ++i, node = M32(node + 8))
        if (M8(node + 4) == type) return node;
    return 0;
}

template<class Visit>
void worn_instances(uint32_t entry, Visit visit) {
    if (!guest_range(entry, 12)) return;
    uint32_t node = M32(entry);
    for (unsigned i = 0; i < 4096 && guest_range(node, 8); ++i, node = M32(node + 4)) {
        uint32_t list = M32(node);
        if (extra(list, kWorn) || extra(list, kWornLeft)) visit(list);
    }
}

template<class Visit>
void inventory(uint32_t player, Visit visit) {
    uint32_t changes = extra(player + 0x44, kContainerChanges);
    if (!changes || !guest_range(M32(changes + 12), 4)) return;
    uint32_t node = M32(M32(changes + 12));
    for (unsigned i = 0; i < 65536 && guest_range(node, 8); ++i, node = M32(node + 4)) {
        uint32_t entry = M32(node);
        if (!guest_range(entry, 12)) continue;
        uint32_t form = M32(entry + 8);
        if (guest_range(form, 0x88)) visit(entry, form);
    }
}

int64_t item_delta(uint32_t player, uint32_t item) {
    int64_t total = 0;
    inventory(player, [&](uint32_t entry, uint32_t form) {
        if (form == item) total += static_cast<int32_t>(M32(entry + 4));
    });
    return total;
}

int repair(uint32_t player) {
    int count = 0;
    inventory(player, [&](uint32_t entry, uint32_t form) {
        uint8_t type = M8(form + 4);
        if (type != kArmor && type != kWeapon) return;
        float max = M32(form + (type == kArmor ? 0x60 : 0x84));
        worn_instances(entry, [&](uint32_t list) {
            uint32_t health = extra(list, kHealth);
            if (health && MF32(health + 12) < max) {
                MF32(health + 12) = max;
                ++count;
            }
        });
    });
    return count;
}

// Undo only lost points. Leave permanent, scripted and temporary bonuses alone.
bool restore(CPU *cpu, uint32_t player, uint32_t av) {
    const uint32_t args[] = {2, av}; // kAVModifier_Damage
    CPU saved = *cpu;
    cpu->r[1] = player;
    rt_invoke(cpu, 0x65D270, 2, args);
    float amount = -static_cast<float>(cpu->st[cpu->top & 7]);
    *cpu = saved;
    if (!std::isfinite(amount) || amount <= 0) return false;
    uint32_t damageArgs[] = {av, 0, 0};
    std::memcpy(&damageArgs[1], &amount, sizeof(amount));
    call(cpu, M32(kPlayerVtable + 0xA9 * 4), player, 3, damageArgs);
    return true;
}

// Same temporary Script lifecycle as Oblivion's console. No script text is
// accepted from WebView or JNI. Only the typed operations below build a line.
bool run_line(CPU *cpu, const char *line) {
    uint32_t state = call(cpu, 0x585C10, 0);
    if (!guest_range(state, 4) || !M32(state)) return false;
    size_t size = strlen(line) + 1;
    uint32_t script = gmalloc(0x100 + size);
    if (!script) return false;
    uint32_t textPtr = script + 0x100;
    memset(GPTR(script), 0, 0x100);
    memcpy(GPTR(textPtr), line, size);
    call(cpu, 0x4FBAA0, script); // Script::Constructor
    call(cpu, 0x46B590, script); // MarkAsTemporary
    call(cpu, 0x4F9E50, script, 1, &textPtr);
    const uint32_t args[] = {M32(state), 1, 0};
    bool ok = (call(cpu, 0x4FBF00, script, 3, args) & 0xFF) != 0;
    call(cpu, 0x4FC980, script);
    gfree(script);
    return ok;
}

std::string loaded_files() {
    uint32_t data = M32(0xB33A98);
    if (!guest_range(data, 0xCD0)) return {};
    uint32_t count = M32(data + 0x8D0);
    if (!count || count > 255) return {};
    std::string files;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t file = M32(data + 0x8D4 + 4 * i);
        if (i) files += '\n';
        if (guest_range(file, 0x120)) {
            const char *name = GSTR(file + 0x1C);
            files.append(name, strnlen(name, 0x104));
        }
    }
    return files;
}

enum Action { None, God, Health, Magicka, Fatigue, Recharge, Repair, Item, Cell, World, Marker, NoClip };
enum Result { Error = -1, Full = -2, Plain = -3, Busy = 0, Done = 1 };
struct Command {
    int op = None;
    uint32_t id = 0;
    int count = 0, x = 0, y = 0;
    std::string name;
};
std::mutex lock;
Command pending;
std::string plugins;
std::atomic<int> result{Done};
std::atomic<bool> god{false}, noclip{false};

void sample_toggles() {
    god = M8(kGodMode) != 0;
    noclip = M8(kCollisionOff) != 0;
}
std::atomic<unsigned> session{0};
unsigned generation = 0; // game thread only
Command travel;
int waitFrames = 0;
bool wasOpen = false;

bool inventory_type(uint8_t type) {
    switch (type) {
        case 0x13: case 0x14: case 0x15: case 0x16: case 0x19: case 0x1A: case 0x1B:
        case 0x21: case 0x22: case 0x26: case 0x27: case 0x28: case 0x2A: return true;
        default: return false;
    }
}

int execute(CPU *cpu, const Command &cmd, uint32_t player) {
    char line[256];
    switch (cmd.op) {
        case God: case NoClip: {
            uint32_t flag = cmd.op == God ? kGodMode : kCollisionOff;
            bool before = M8(flag);
            run_line(cpu, cmd.op == God ? "tgm" : "tcl");
            return before != bool(M8(flag)) ? Done : Error;
        }
        case Health: case Magicka: case Fatigue:
            return restore(cpu, player, 8 + cmd.op - Health) ? Done : Full;
        case Repair: return repair(player) ? Done : Full;
        case Recharge: {
            uint32_t process = M32(player + 0x58);
            if (!guest_range(process, 4) || !guest_range(M32(process), 0xF0)
                    || M32(M32(process) + 0xEC) != 0x64B240) return Error;
            uint32_t worn = 1;
            WeaponCharge charge = oblivion_weapon_charge(call(cpu, 0x64B240, process, 1, &worn));
            if (!charge.maximum) return Plain;
            if (!charge.extra || charge.current >= charge.maximum) return Full;
            MF32(charge.extra + 12) = charge.maximum;
            return Done;
        }
        case Item: {
            uint32_t form = call(cpu, 0x46B250, 0, 1, &cmd.id);
            if (!guest_range(form, 16) || !inventory_type(M8(form + 4)) || M32(form + 12) != cmd.id
                    || cmd.count < 1 || cmd.count > 100000) return Error;
            snprintf(line, sizeof(line), "player.additem %08X %d", cmd.id, cmd.count);
            // A console command can return false despite adding the item.
            // Compare actual inventory deltas, including stacks and gold.
            int64_t before = item_delta(player, form);
            run_line(cpu, line);
            return item_delta(player, form) - before == cmd.count ? Done : Error;
        }
        case Cell: snprintf(line, sizeof(line), "coc \"%s\"", cmd.name.c_str()); break;
        case World: snprintf(line, sizeof(line), "cow \"%s\" %d %d", cmd.name.c_str(), cmd.x, cmd.y); break;
        case Marker: snprintf(line, sizeof(line), "player.moveto %08X", cmd.id); break;
        default: return Error;
    }
    return run_line(cpu, line) ? Done : Error;
}
}

WeaponCharge oblivion_weapon_charge(uint32_t entry, bool equipped) {
    if (!guest_range(entry, 12)) return {};
    uint32_t form = M32(entry + 8);
    if (!guest_range(form, 0x6C) || M8(form + 4) != kWeapon || !M32(form + 0x64)) return {};
    WeaponCharge charge;
    charge.maximum = M16(form + 0x68);
    charge.current = charge.maximum; // Full instances have no ExtraCharge.
    auto read = [&](uint32_t list) {
        uint32_t data = extra(list, kCharge);
        if (data && std::isfinite(MF32(data + 12))) {
            charge.extra = data;
            charge.current = std::clamp(MF32(data + 12), 0.f, charge.maximum);
        }
    };
    if (equipped) worn_instances(entry, read);
    else if (guest_range(M32(entry), 8)) read(M32(M32(entry)));
    return charge;
}

void oblivion_cheats_reset() {
    std::lock_guard<std::mutex> guard(lock);
    ++session;
    plugins.clear();
    god = false;
    noclip = false;
    pending = {};
    result = Done;
}

void oblivion_cheats_frame(CPU *cpu) {
    bool open = oblivion_journal_open();
    bool paused = oblivion_journal_paused();
    if (generation != session.load()) {
        generation = session.load();
        travel = {};
        wasOpen = false;
    }
    if (!open && !wasOpen && !travel.op && result != Busy) return;
    if (open && !wasOpen) {
        std::lock_guard<std::mutex> guard(lock);
        plugins = loaded_files();
    }
    wasOpen = open;
    sample_toggles();
    if (result != Busy) return;
    uint32_t player = M32(kPlayer), manager = M32(interface_manager);
    bool valid = guest_range(player, 0x628) && M32(player) == kPlayerVtable && M32(player + 0x40)
            && guest_range(manager, 0x134) && !M8(0xB33415);
    if (travel.op) {
        // Changing cells while the journal owns its tiles invalidates them.
        if (valid && --waitFrames > 0) {
            if (open || M8(manager + 8) == 4) return;
            if (!M32(manager + 0xE0)) {
                result = execute(cpu, travel, player);
                travel = {};
                return;
            }
        }
        travel = {};
        result = Error;
        return;
    }
    Command cmd;
    {
        std::lock_guard<std::mutex> guard(lock);
        cmd = std::move(pending);
        pending = {};
    }
    if (!valid || !open || (paused ? M32(manager + 0xE0) != 1 || M32(manager + 0xE4)
                                    : M32(manager + 0xE0) || M8(manager + 8) == 4)) {
        result = Error;
    } else if (paused && (cmd.op == Cell || cmd.op == World || cmd.op == Marker)) {
        travel = std::move(cmd);
        waitFrames = 240;
        platform_queue_key(SDL_SCANCODE_TAB);
    } else {
        int status = execute(cpu, cmd, player);
        sample_toggles();
        result = status;
    }
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_tj_oblivion_CheatMenu_submit(JNIEnv *env, jclass, jint op, jint id, jint count,
                                     jstring name, jint x, jint y) {
    if (!oblivion_journal_open() || op < God || op > NoClip) return false;
    Command cmd{op, static_cast<uint32_t>(id), count, x, y, {}};
    if (op == Cell || op == World) {
        if (!name || env->GetStringUTFLength(name) > 180) return false;
        const char *chars = env->GetStringUTFChars(name, nullptr);
        if (!chars) return false;
        cmd.name = chars;
        env->ReleaseStringUTFChars(name, chars);
        if (cmd.name.empty() || cmd.name.find_first_not_of(
                "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_ -'") != std::string::npos) return false;
    }
    std::lock_guard<std::mutex> guard(lock);
    if (result == Busy || !oblivion_journal_open()) return false;
    pending = std::move(cmd);
    result = Busy;
    return true;
}

extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_tj_oblivion_CheatMenu_loadedFiles(JNIEnv *env, jclass) {
    std::lock_guard<std::mutex> guard(lock);
    auto bytes = env->NewByteArray(plugins.size());
    if (bytes && !plugins.empty())
        env->SetByteArrayRegion(bytes, 0, plugins.size(), reinterpret_cast<const jbyte *>(plugins.data()));
    return bytes;
}
extern "C" JNIEXPORT jint JNICALL
Java_com_tj_oblivion_CheatMenu_status(JNIEnv *, jclass) { return result.load(); }
extern "C" JNIEXPORT jboolean JNICALL
Java_com_tj_oblivion_CheatMenu_godMode(JNIEnv *, jclass) { return god.load(); }
extern "C" JNIEXPORT jboolean JNICALL
Java_com_tj_oblivion_CheatMenu_noClip(JNIEnv *, jclass) { return noclip.load(); }
#endif
