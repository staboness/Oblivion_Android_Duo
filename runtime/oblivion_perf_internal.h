#pragma once
#include "oblivion_perf.h"
#include <cstdio>
#include <cstdint>

namespace oblivion_perf {
struct Scene {
    uint32_t cell, world;
    float x, y, z;
    int mode, playing, high, middle, npc, targets, combat;
    char area[80], region[80];
};
Scene capture_scene(uint64_t now);
void write_scene(FILE *, uint64_t, const Scene &);
void write_system(FILE *, uint64_t);
void write_cpu_samples(FILE *, uint64_t, bool);
void write_text(FILE *, const char *);
}
