#pragma once
#include "oblivion_menu_input.h"
#include "oblivion_pad_profile.h"

namespace oblivion_pad {
// The PC options menu stays open behind this view. Only commit the draft
// after the new profile is on disk, so cancelling never changes gameplay.
struct Editor {
    uint32_t root = 0;
    Profile draft;
    int row = 0;
    bool error = false;

    void open(uint32_t menu) {
        root = menu;
        draft = profile();
        row = 0;
        error = false;
    }

    void navigate(unsigned dir) {
        if (dir == 1 || dir == 2) row = (row + (dir == 1 ? -1 : 1) + Count) % Count;
        if (dir == 3 || dir == 4) draft.adjust(row, dir == 3 ? 1 : -1);
    }

    void apply() {
        error = !draft.save(profile_path());
        if (!error) {
            profile() = draft;
            root = 0;
        }
    }

    oblivion_menu::Hints hints() const {
        oblivion_menu::Hints result{};
        result[6] = float(row + 1);
        for (int i = 0; i < Count; ++i) result[i+7] = float(draft.values[i]);
        result[12] = error ? 1.f : 0.f;
        return result;
    }
};
}
