/* Walls that fade where they hide the leader: what bof4_smooth.cpp, which sees every person and every finished list, tells it. */
#pragma once
#include <cstdint>

struct CPUState;

bool bof4_walls_wanted(void);
void bof4_walls_person(uint32_t record, uint32_t first, uint32_t end);
void bof4_walls_step(CPUState *cpu);
void bof4_walls_send(CPUState *cpu, uint32_t list);
