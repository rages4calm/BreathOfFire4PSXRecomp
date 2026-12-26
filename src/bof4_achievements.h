/* RetroAchievements, Casual mode only: this port has save states and rewind, so it can never offer Hardcore. */
#pragma once
#include "bof4_guide.h"

void bof4_achievements_step();                           /* every step of the game */
void bof4_achievements_idle();                           /* while the menu is open */
void bof4_achievements_close();
void bof4_achievements_sign_in(const std::string &user, std::string password);   /* the answer shows in the rows */
void bof4_achievements_sign_out();
bool bof4_achievements_signed_in();
std::vector<Bof4GuideRow> bof4_achievement_rows(int list);   /* 0: who and how many, 1: all of them */
