#pragma once
#include "oblivion_menu_input.h"
#include "oblivion_pad_profile.h"

extern "C" int oblivion_save_mouse_sensitivity(float gain);

namespace oblivion_pad {
// The PC options menu stays open behind this view. Only commit the draft
// after the new profile is on disk, so cancelling never changes gameplay.
struct Editor {
    enum Page { Settings, Mapping, Listening };
    uint32_t root = 0;
    Profile draft;
    int row = 0, original_percent = 0;
    Page page = Settings;
    bool error = false, released = false;
    uint32_t deadline = 0;

    void open(uint32_t menu) {
        *this = {};
        root = menu;
        draft = profile();
        original_percent = draft.values[Sensitivity] = sensitivity_percent(MF32(mouse_gain));
    }

    void navigate(unsigned dir) {
        int count = page == Settings ? Count + 1 : int(ActionCount);
        if (dir == 1 || dir == 2) row = (row + (dir == 1 ? -1 : 1) + count) % count;
        if (page == Settings && (dir == 3 || dir == 4)) draft.adjust(row, dir == 3 ? 1 : -1);
    }

    void listen(uint16_t buttons, uint32_t now) {
        // Wait for the initiating A press to be released. B is assignable
        // too, so timing out leaves the binding untouched.
        if (!released) {
            if (!buttons) { released = true; deadline = now + 5000; }
            return;
        }
        if (int32_t(now - deadline) >= 0) { page = Mapping; return; }
        if (!buttons) return;
        if (buttons & (buttons-1)) { released = false; return; }
        auto key = std::find(bits.begin(), bits.end(), buttons);
        if (key != bits.end()) draft.bindings.assign(row, unsigned(key - bits.begin()));
        page = Mapping;
    }

    void apply() {
        auto path = profile_path(), temp = path + ".tmp";
        error = true;
        if (!draft.write(temp)) return;
        bool changed = draft.values[Sensitivity] != original_percent;
        float gain = sensitivity_gain(draft.values[Sensitivity]);
        if (changed && !oblivion_save_mouse_sensitivity(gain)) {
            std::remove(temp.c_str());
            return;
        }
        if (std::rename(temp.c_str(), path.c_str()) != 0) {
            std::remove(temp.c_str());
            if (changed) oblivion_save_mouse_sensitivity(MF32(mouse_gain));
            return;
        }
        if (changed) MF32(mouse_gain) = gain;
        profile() = draft;
        error = false;
        root = 0;
    }

    // Only the PC controls shortcut needs an action from the parent menu.
    bool press(unsigned slot) {
        using namespace oblivion_menu;
        error = false;
        if (page == Mapping) {
            if (slot == Accept) { page = Listening; released = false; }
            else if (slot == Cancel) { page = Settings; row = 0; }
            else if (slot == Extra) draft.bindings = {};
            else if (slot == Other) apply();
        } else if (page == Settings) {
            if (slot == Accept && row == Count) { page = Mapping; row = 0; }
            else if (slot == Accept) apply();
            else if (slot == Cancel || slot == Extra) { root = 0; return slot == Extra; }
        }
        return false;
    }

    oblivion_menu::Hints hints() const {
        oblivion_menu::Hints result{};
        result[6] = float(row + 1);
        for (int i = 0; i < Count; ++i) result[i+7] = float(draft.values[i]);
        result[12] = error ? 1.f : 0.f;
        result[oblivion_menu::editor_page] = float(page);
        for (int i = 0; i < ActionCount; ++i)
            result[oblivion_menu::editor_page + 1 + i] = float(draft.bindings.buttons[i]);
        return result;
    }
};
}
