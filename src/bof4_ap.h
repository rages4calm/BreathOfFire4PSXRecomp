/* Archipelago, the game's side. docs/ARCHIPELAGO.md is for players; the connection is bof4_ap_net.c. */
#pragma once
#include "bof4_guide.h"
#include <string>
#include <vector>

struct CPUState;

/* Before main(): connects, waits a moment for the name of the room, and says which folder its saves go to
 * ("ap/<room>-<slot>"). "" when Archipelago is off. */
std::string bof4_ap_start();
bool bof4_ap_on();
void bof4_ap_off();                                     /* the saves of the room cannot be used: play without it */
void bof4_ap_step();                                    /* every step of the game */
void bof4_ap_field();                                   /* every turn of the main loop */
bool bof4_ap_place(bool hidden, int number);            /* is this chest or hiding place one of the room's? */
int bof4_ap_open(CPUState *cpu, bool hidden, int number, uint32_t amount);      /* opens it; the randomizer's hook has made a plain item of what lies there. `amount`: where how many stands */
bool bof4_ap_keeps(CPUState *cpu);                      /* the bag is asked to take what lies in such a place: it gets nothing */
bool bof4_ap_fallen();                                  /* a DeathLink takes the party in this fight */
std::vector<Bof4GuideRow> bof4_ap_rows();               /* for the settings menu */
