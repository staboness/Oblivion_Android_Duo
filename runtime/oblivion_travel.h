#pragma once
#include "oblivion_menu_stack.h"

namespace oblivion_journal {
// Only a discovered location selected on the lower map can claim the next
// MessageMenu. Never infer ownership from a translated prompt or map page alone.
struct TravelPrompt {
    uint32_t started = 0, dialog = 0;
    bool pending = false, answered = false;

    void begin(uint32_t now) { *this = {now, 0, true, false}; }

    // The first cull can precede the next Present. The renderer must not
    // change dialog ownership or wait for the lower WebView to acknowledge it.
    bool covers(uint32_t now, const oblivion_menu::Stack &stack, uint32_t root) const {
        if (!pending || stack.parent_service) return false;
        if (dialog) return stack.top == message_menu && dialog == root;
        return now - started <= 750 && (stack.top <= 1 || stack.top == message_menu);
    }

    bool observe(uint32_t now, const oblivion_menu::Stack &stack, uint32_t root) {
        if (!covers(now, stack, root)) {
            *this = {};
            return false;
        }
        if (stack.top != message_menu || !root) return false;
        dialog = root;
        return true;
    }

    bool accept() {
        if (!dialog || answered) return false;
        answered = true;
        return true;
    }
};

// Modal fields are the final part of a live snapshot. A closing native
// dialog can leave the game in menu mode for several frames. Freeze the
// existing page in that interval, keeping its map, zoom and generation.
inline bool suspend_snapshot(std::string &json) {
    auto modal = json.rfind(",\"modal\":");
    if (modal == std::string::npos) return false;
    json.resize(modal);
    json += ",\"modal\":1,\"prompt\":\"\",\"answers\":[]}";
    return true;
}
}
