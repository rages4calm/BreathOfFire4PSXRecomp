/* The randomizer in the game: bof4_rando.cpp. The shuffle itself is in bof4_rando_gen.h. */
#pragma once
#include <string>
#include "bof4_rando_gen.h"

void bof4_rando_start();                        /* before main() reads settings.toml: it says where the saves of this seed are */
void bof4_rando_step();                         /* once in every step of the game */
bool bof4_rando_on();
const std::string &bof4_rando_seed();
std::string bof4_rando_new_seed();              /* makes one up and keeps it in bof4.ini */
int bof4_rando_lesson(int skill);               /* what a master teaches in place of this skill */
bool bof4_rando_music();                        /* whether places play each other's songs */
int bof4_rando_track(int track);                /* what a place plays in place of this track */
std::string bof4_ini_row(const char *id);       /* one row of bof4.ini, also before main() */
