#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_perf_internal.h"
#include "oblivion_hud_target.h"
#include "oblivion_journal_policy.h"
#include <atomic>
#include <cmath>

namespace {
constexpr uint32_t playerSlot = 0xB333C4, playerVT = 0xA73A0C, processes = 0xB3BD00;
std::atomic<uint64_t> combatResult{0};

using oblivion_ui::guest_range;
void name(char (&out)[80], uint32_t form) {
    // TESFullName::name, bytes in the selected game's encoding.
    uint32_t data = M32(form + 0x1C);
    unsigned n = std::min<unsigned>(sizeof out - 1, M16(form + 0x20));
    if (n && guest_range(data, n)) memcpy(out, GSTR(data), n);
}
int actors(uint32_t node, int *npcs = nullptr) {
    int count = 0;
    for (unsigned i = 0; node && i < 256; ++i) {
        if (!guest_range(node, 8)) return -1;
        uint32_t ref = M32(node);
        if (guest_range(ref, 0x20)) {
            ++count;
            uint32_t base = M32(ref + 0x1C);
            if (npcs && guest_range(base, 5) && M8(base + 4) == 0x23) ++*npcs;
        }
        node = M32(node + 4);
    }
    return node ? -1 : count;
}
}

// The player's IsInCombat condition calls this helper with argument 0.
// Observe only existing calls. Running a second query can mutate the list.
extern "C" void __real_f_6605A0(CPU *);
extern "C" void __wrap_f_6605A0(CPU *c) {
    bool query = duo_enabled() && c->r[1] == M32(playerSlot) && M32(c->r[4]+4) == 0;
    __real_f_6605A0(c);
    if (query) combatResult.store((duo_clock(CLOCK_MONOTONIC) << 1) | !!(c->r[0] & 255), std::memory_order_relaxed);
}

namespace oblivion_perf {
Scene capture_scene(uint64_t now) {
    Scene s{};
    s.mode = int(journal_policy::mode());
    s.combat = -1;
    auto p = M32(playerSlot);
    if (!guest_range(p, 0x628) || M32(p) != playerVT) return s;
    auto cell = M32(p + 0x40);
    if (!guest_range(cell, 0x54)) return s;
    s.playing = oblivion_hud::world_input();
    s.cell = M32(cell + 0x0C);
    name(s.area, cell);
    auto world = M32(cell + 0x50);
    if (guest_range(world, 0x24)) {
        s.world = M32(world + 0x0C);
        name(s.region, world);
    }
    s.x = MF32(p+0x2C); s.y = MF32(p+0x30); s.z = MF32(p+0x34);
    if (!std::isfinite(s.x) || !std::isfinite(s.y) || !std::isfinite(s.z)) s.x = s.y = s.z = 0;
    s.high = actors(processes + 0x5C, &s.npc);
    s.middle = actors(processes);
    s.targets = actors(M32(p + 0x5AC));
    auto last = combatResult.load(std::memory_order_relaxed);
    if (last && now - (last >> 1) < 1000000) s.combat = int(last & 1);
    else if (!s.targets) s.combat = 0;
    return s;
}

void write_scene(FILE *f, uint64_t t, const Scene &s) {
    fprintf(f, "{\"scene\":%llu,\"mode\":%d,\"world_input\":%d,\"cell\":%u,\"world\":%u,"
        "\"pos\":[%.1f,%.1f,%.1f],\"high\":%d,\"middle_high\":%d,\"high_npc\":%d,"
        "\"hostile_candidates\":%d,\"combat\":%d,\"area\":", (unsigned long long)t,
        s.mode, s.playing, s.cell, s.world, s.x, s.y, s.z, s.high, s.middle, s.npc, s.targets, s.combat);
    write_text(f, s.area);
    fputs(",\"region\":", f);
    write_text(f, s.region);
    fputs("}\n", f);
}
}
#endif
