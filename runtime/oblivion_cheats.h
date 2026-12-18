#pragma once
#include "oblivion_ui.h"

struct WeaponCharge {
    float current = 0, maximum = 0;
    uint32_t extra = 0;
};
WeaponCharge oblivion_weapon_charge(uint32_t entry, bool equipped = true);
void oblivion_cheats_frame(CPU *cpu);
void oblivion_cheats_reset();
