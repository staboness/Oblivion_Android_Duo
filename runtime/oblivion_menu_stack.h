#pragma once
#include "oblivion_journal_data.h"

namespace oblivion_menu {
constexpr uint32_t container = 0x3F0, dialogue = 0x3F1, negotiate = 0x401, book = 0x402;
constexpr uint32_t lockpick = 0x3F6;
constexpr uint32_t training = 0x404, skills = 0x408, persuasion = 0x40A, repair = 0x40B;
constexpr uint32_t spell_purchase = 0x40D, alchemy = 0x410, spellmaking = 0x411;
constexpr uint32_t enchant = 0x412, effect = 0x413, sigil = 0x418, recharge = 0x419, text_edit = 0x41B;

inline bool service(uint32_t top) {
    switch (top) {
        case lockpick: case book: case container: case dialogue: case negotiate: case oblivion_journal::quantity_menu:
        case training: case skills: case persuasion: case repair: case spell_purchase: case recharge:
        case alchemy: case spellmaking: case enchant: case effect: case sigil: case text_edit:
            return true;
        default: return false;
    }
}

// A message or a quantity picker can belong to a native service opened
// from Tab. Only dialogs directly owned by the journal move to the bottom.
struct Stack {
    uint32_t top = 0;
    uint32_t parent_service = 0;
    bool journal = false;

    static Stack read(uint32_t manager) {
        Stack result;
        if (!oblivion_ui::guest_range(manager, 0x134)) return result;
        for (unsigned i = 0; i < 10; ++i) {
            uint32_t entry = M32(manager + 0xE0 + 4*i);
            if (!entry) break;
            if (entry == 1) {
                result.journal = true;
                result.parent_service = 0;
            } else if (service(entry) && entry != oblivion_journal::quantity_menu) {
                result.parent_service = entry;
            }
            result.top = entry;
        }
        return result;
    }

    uint32_t journal_modal() const {
        if (top == 1) return 0;
        if (parent_service && (top == oblivion_journal::message_menu ||
                               top == oblivion_journal::quantity_menu)) return parent_service;
        return top;
    }
};
}
