#pragma once
#include <cstdint>

// Guest-thread capture and revision lookup. JNI bitmap reads use a locked snapshot.
uint32_t oblivion_journal_local_map(uint32_t tile, uint32_t cell = 0, bool recentered = false);
uint32_t oblivion_journal_cached_map(uint32_t cell);
