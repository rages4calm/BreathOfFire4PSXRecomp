#pragma once
#include <cstdint>
#include <vector>

struct CPUState;

struct Bof4Run { uint32_t tiles, where; };             /* a row of tiles, as the game lists it: the first one, how many and its place */

/* Draws these rows one tile at a time, so that each gets its name (see bof4_smooth.cpp). */
void bof4_smooth_tiles(CPUState *cpu, const std::vector<Bof4Run> &runs);
