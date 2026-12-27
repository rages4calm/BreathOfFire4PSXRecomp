/* The Guide page of the settings menu: dragons, masters, game points and what can be lost, read from the player's own game. */
#pragma once
#include <string>
#include <vector>

constexpr int kGuidePlaces = 7, kGuidePlace = 1 << 24;      /* the list of places, and what a place in it opens: this and its number */

struct Bof4GuideRow {
    std::string label, value, help;
    bool live = true;
    int open = 0;                       /* the list behind this row, 0: none; below 0: something bof4_guide_do() does */
    std::string middle;                 /* a second value, left of the first */
};

bool bof4_guide_on();
std::vector<Bof4GuideRow> bof4_guide_rows(int list);    /* 0: the first page */
int bof4_guide_before(int list);        /* the list one comes from */
std::string bof4_guide_do(int what);    /* and says what happened */
