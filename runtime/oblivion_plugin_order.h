#pragma once
#include <time.h>

// Process-local view of the active ESM/ESP files, set once before guest startup.
void oblivion_order_reset(void);
void oblivion_order_add(const char *name);
time_t oblivion_plugin_time(const char *game_dir, const char *path, time_t original);
