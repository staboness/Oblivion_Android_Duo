#pragma once
#include "oblivion_journal_data.h"

namespace oblivion_journal {
// A read-only view of the player. ContainerMenu and all transfers stay native.
MenuState container_menu();
MenuState loot_menu();
bool loot_rows(CPU *cpu, int page, std::vector<Row> &rows);
std::string loot_weight(uint32_t root);
}
