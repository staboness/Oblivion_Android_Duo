#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_journal_policy.h"
#include "oblivion_ui.h"
#include "oblivion_pad.h"
#include <atomic>

namespace journal_policy {
static_assert(resolve(false, true, true) == Mode::Off);
static_assert(resolve(true, false, false) == Mode::Live);
static_assert(resolve(true, false, true) == Mode::LiveNoNative);
static_assert(resolve(true, true, true) == Mode::Paused);

namespace {
std::atomic<Mode> current{Mode::Off};
}

void configure(bool active, bool pause, bool disable_native) {
    current.store(resolve(active, pause, disable_native));
}
Mode mode() { return current.load(); }
} // namespace journal_policy

// Game input queries at the journal shortcut sites in InterfaceManager's
// input handler. Leave closing, dialogue, console and other bindings alone.
extern "C" void __real_f_403520(CPU *);
void oblivion_journal_warm_map(CPU *);
extern "C" void __real_f_4032D0(CPU *);
static bool block_journal_shortcut() {
    return journal_policy::mode() == journal_policy::Mode::LiveNoNative;
}

extern "C" void __wrap_f_403520(CPU *cpu) {
    uint32_t caller = M32(cpu->r[4]);
    unsigned action = M32(cpu->r[4]+4), query = M32(cpu->r[4]+8);
    __real_f_403520(cpu);
    if (oblivion_pad_action(action, query)) cpu->r[0] = 1;
    if (caller == 0x583AA0) {
        if (block_journal_shortcut()) cpu->r[0] = 0;
        oblivion_journal_warm_map(cpu);
    }
}

extern "C" void __wrap_f_4032D0(CPU *cpu) {
    uint32_t caller = M32(cpu->r[4]);
    __real_f_4032D0(cpu);
    if ((caller == 0x5839BB || caller == 0x5839D1
            || caller == 0x5839E7 || caller == 0x5839FD) && block_journal_shortcut()) cpu->r[0] = 0;
}

#endif
