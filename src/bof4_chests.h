/* Chests: which are open, and how many the map one stands on still has. */
#pragma once
#include <vector>

bool bof4_chest_opened(int number);     /* 0 to 171, as in the map's data */
struct Bof4Chest { int number, floor, x, z; };
std::vector<Bof4Chest> bof4_chests_of(int section);     /* what the map's own list puts into this part of it, opened or not */
void bof4_chests_step();
