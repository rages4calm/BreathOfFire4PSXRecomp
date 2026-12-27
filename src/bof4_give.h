/* Into the bag from outside the game: the option "Add items and skills" on the page Cheats, and what arrives from an Archipelago room. */
#pragma once
#include <string>
#include <vector>

inline constexpr int kGiveKinds = 5;    /* items, weapons, armor, accessories, skills: the game's own numbers for them */
struct Bof4Gift { int number; std::string name; int has; };

bool bof4_give_on();
bool bof4_give_ready();                 /* the party walks around */
const char *bof4_give_label(int kind);
std::vector<Bof4Gift> bof4_gifts(int kind);
std::string bof4_give(int kind, int number);            /* and says what happened */

bool bof4_bag_add(bool foulu, int kind, int which, int many);        /* false: it is full */
