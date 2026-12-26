/* Chests: which are open, and how many the map one stands on still has. */
#pragma once

bool bof4_chest_opened(int number);     /* 0 to 171, as in the map's data */
void bof4_chests_step();
