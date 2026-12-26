/* Lifetime numbers and what happens in the game, for the Stats page and the speedrun timer. */
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "bof4_guide.h"

void bof4_lifetime_step();              /* whenever the game waits for the next picture */
void bof4_lifetime_close();             /* the window goes away: write the file */
bool bof4_stats_page_on();
std::vector<Bof4GuideRow> bof4_stats_rows(int list);    /* 0: the first page, 1: the enemies, 2: the run */
bool bof4_write_file(const std::string &name, const std::string &text);     /* beside the game; the last one becomes .bak */

/* what the timer hears (bof4_timer.cpp) */
void bof4_timer_started(bool new_game);
void bof4_timer_event(const char *event);               /* "boss:25", "map:48F", "flag:22.7" */
void bof4_timer_frames(uint32_t frames);
void bof4_timer_jump();                                 /* a save state, rewinding, or a helper that makes the game easier */
void bof4_timer_apply();
void bof4_timer_close();
bool bof4_timer_on();
std::string bof4_timer_state();
std::vector<Bof4GuideRow> bof4_timer_rows();

struct Bof4TimerLine { std::string text; int tone; };   /* 0 plain, 1 dim, 2 gold, 3 ahead, 4 behind */
std::vector<Bof4TimerLine> bof4_timer_lines();          /* empty: nothing to show */
int bof4_timer_corner();                                /* 0 top right, 1 top left, 2 bottom right, 3 bottom left */
